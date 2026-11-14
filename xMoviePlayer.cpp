/*
 * This file is part of xPlay.
 *
 * xPlay is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * xPlay is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "xMoviePlayer.h"
#include "xPlayerUI.h"
#include "xPlayerConfiguration.h"
#include "xPlayerDatabase.h"

#include <QOpenGLContext>
#include <QEvent>
#include <QMouseEvent>
#include <QCheckBox>
#include <QTimer>
#include <QDebug>
#include <clocale>
#include <cmath>

#include <mpv/client.h>
#include <mpv/render_gl.h>

namespace {
// Reply user data used to distinguish our asynchronous commands in the event queue.
constexpr uint64_t MovieCommandReply = 1;
// Observe IDs for the properties we are interested in.
constexpr uint64_t MoviePropertyTimePos = 1;
constexpr uint64_t MoviePropertyDuration = 2;

/**
 * Resolve an OpenGL entry point for libmpv out of the widget's OpenGL context.
 */
void* moviePlayerProcAddress(void* context, const char* name) {
    Q_UNUSED(context)
    auto glContext = QOpenGLContext::currentContext();
    if (glContext == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<void*>(glContext->getProcAddress(QByteArray(name)));
}

/**
 * Called by libmpv (from an arbitrary thread) whenever events are pending.
 */
void moviePlayerWakeup(void* context) {
    QMetaObject::invokeMethod(static_cast<xMoviePlayer*>(context), "processMpvEvents", Qt::QueuedConnection);
}

/**
 * Called by libmpv (from an arbitrary thread) whenever a new frame should be rendered.
 */
void moviePlayerRenderUpdate(void* context) {
    QMetaObject::invokeMethod(static_cast<xMoviePlayer*>(context), "updateVideoFrame", Qt::QueuedConnection);
}

/**
 * Convert a position in seconds as used by libmpv into milliseconds.
 */
qint64 moviePlayerToMilliseconds(double seconds) {
    return static_cast<qint64>(std::llround(seconds * 1000.0));
}
}

std::list<std::pair<QString,xMoviePlayer::AspectRatio>> xMoviePlayer::supportedAspectRatio() {
    return {
        {"Keep", xMoviePlayer::RatioKeep},
        {"Fit", xMoviePlayer::RatioIgnore},
        {"Expand", xMoviePlayer::RatioExpanding}
    };
}

xMoviePlayer::xMoviePlayer(QWidget *parent):
        QOpenGLWidget(parent),
        moviePlayer(nullptr),
        moviePlayerRender(nullptr),
        moviePlayerState(xMoviePlayer::StopState),
        movieMediaLength(0),
        movieMediaChapter(0),
        movieMediaAspectRatio(xMoviePlayer::RatioKeep),
        movieMediaFullWindow(false),
        movieMediaPosition(0),
        movieCurrentPosition(0),
        movieCurrentPlayed(0),
        moviePlayed(-1),
        movieCurrentSkip(false),
        moviePlayedRecorded(false) {

    // The video output needs to receive the key events of the movie view.
    setFocusPolicy(Qt::StrongFocus);
    // Setup pulseAudio controls.
    pulseAudioControls = xPlayerPulseAudioControls::controls();
    // libmpv refuses to be created if the numeric locale is not "C". QApplication sets the locale
    // from the environment, so this has to be reverted here (after QApplication has been created).
    // xPlay does not rely on the locale of the C numeric formatting anywhere else.
    std::setlocale(LC_NUMERIC, "C");
    // Setup the media player.
    moviePlayer = mpv_create();
    if (moviePlayer == nullptr) {
        qCritical() << "xMoviePlayer: unable to create the mpv instance.";
        reportError(tr("Unable to create the movie player."));
        return;
    }
    // Render into our own OpenGL widget instead of letting mpv create a window.
    mpv_set_option_string(moviePlayer, "vo", "libmpv");
    // Use explicit GL options for better Wayland compatibility
    mpv_set_option_string(moviePlayer, "gl-backend", "opengl");
    // We are not a general purpose player. Do not pick up any user configuration or bindings.
    mpv_set_option_string(moviePlayer, "config", "no");
    mpv_set_option_string(moviePlayer, "terminal", "no");
    mpv_set_option_string(moviePlayer, "osc", "no");
    mpv_set_option_string(moviePlayer, "osd-level", "0");
    mpv_set_option_string(moviePlayer, "input-default-bindings", "no");
    mpv_set_option_string(moviePlayer, "input-vo-keyboard", "no");
    // Stay alive in between movies and signal the end of a movie instead of pausing on the last frame.
    mpv_set_option_string(moviePlayer, "idle", "yes");
    mpv_set_option_string(moviePlayer, "keep-open", "no");
    // Do not visualize audio only files.
    mpv_set_option_string(moviePlayer, "audio-display", "no");
    mpv_set_option_string(moviePlayer, "hwdec", "auto-safe");
    // Use software subtitle rendering to avoid OpenGL context issues on Wayland
    mpv_set_option_string(moviePlayer, "sub-ass", "no");
    mpv_set_option_string(moviePlayer, "sub-lavf-sub-csp", "auto");
    // The volume is controlled through the pulseaudio sink. Keep the stream itself at full volume.
    mpv_set_option_string(moviePlayer, "ao", "pulse");
    mpv_set_option_string(moviePlayer, "volume", "100");


    auto initialized = mpv_initialize(moviePlayer);
    if (initialized < 0) {
        qCritical() << "xMoviePlayer: unable to initialize mpv: " << mpv_error_string(initialized);
        reportError(tr("Unable to initialize the movie player: %1").arg(mpv_error_string(initialized)));
        mpv_destroy(moviePlayer);
        moviePlayer = nullptr;
        return;
    }
    // Observe the properties driving the position and length of the current movie.
    mpv_observe_property(moviePlayer, MoviePropertyTimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(moviePlayer, MoviePropertyDuration, "duration", MPV_FORMAT_DOUBLE);
    // Route the diagnostics of libmpv into the log of xPlay.
    mpv_request_log_messages(moviePlayer, "info");
    qDebug() << "xMoviePlayer: using " << mpvStringProperty("mpv-version")
             << " with " << mpvStringProperty("ffmpeg-version");
    mpv_set_wakeup_callback(moviePlayer, moviePlayerWakeup, this);
    applyAspectRatio();

    // Connect to configuration.
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedMovieDefaultAudioLanguage,
        this, &xMoviePlayer::updatedDefaultAudioLanguage);
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedMovieDefaultSubtitleLanguage,
        this, &xMoviePlayer::updatedDefaultSubtitleLanguage);
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedMovieAudioDeviceId,
        this, &xMoviePlayer::updatedAudioDeviceId);
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedDatabaseMoviePlayed, [=]() {
        moviePlayed = xPlayerConfiguration::configuration()->getDatabaseMoviePlayed();
    });
}

xMoviePlayer::~xMoviePlayer() noexcept {
    if (moviePlayer != nullptr) {
        mpv_set_wakeup_callback(moviePlayer, nullptr, nullptr);
    }
    releaseRenderContext();
    if (moviePlayer != nullptr) {
        mpv_terminate_destroy(moviePlayer);
        moviePlayer = nullptr;
    }
}

void xMoviePlayer::initializeGL() {
    initializeOpenGLFunctions();
    if ((moviePlayer == nullptr) || (moviePlayerRender != nullptr)) {
        return;
    }
    // The full window mode reparents the video output which may recreate the OpenGL context.
    // Tear the render context down before the OpenGL context it is bound to disappears.
    connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, &xMoviePlayer::releaseRenderContext,
        static_cast<Qt::ConnectionType>(Qt::DirectConnection | Qt::UniqueConnection));

    int advanced_control = 1;
    mpv_opengl_init_params glInitParams { moviePlayerProcAddress, nullptr };
    mpv_render_param renderParams[] {
        { MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL) },
        { MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInitParams },
        { MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced_control },
        { MPV_RENDER_PARAM_INVALID, nullptr }
    };
    auto created = mpv_render_context_create(&moviePlayerRender, moviePlayer, renderParams);
    if (created < 0) {
        moviePlayerRender = nullptr;
        qCritical() << "xMoviePlayer: unable to create the mpv render context: " << mpv_error_string(created);
        emit moviePlayerError(tr("Unable to initialize the video output: %1").arg(mpv_error_string(created)));
        // Fall through and play the movie without video rather than not playing it at all.
    } else {
        mpv_render_context_set_update_callback(moviePlayerRender, moviePlayerRenderUpdate, this);
    }
    // Play the movie that has been selected before the video output was ready.
    if (!moviePendingPath.isEmpty()) {
        loadMovieFile(moviePendingPath);
    }
}

void xMoviePlayer::releaseRenderContext() {
    if (moviePlayerRender == nullptr) {
        return;
    }
    qDebug() << "xMoviePlayer: releasing the mpv render context";
    // The render context must be freed with the OpenGL context it was created for being current.
    mpv_render_context_set_update_callback(moviePlayerRender, nullptr, nullptr);
    auto renderContext = moviePlayerRender;
    moviePlayerRender = nullptr;
    if (QOpenGLContext::currentContext() == context()) {
        mpv_render_context_free(renderContext);
    } else {
        makeCurrent();
        mpv_render_context_free(renderContext);
        doneCurrent();
    }
}

void xMoviePlayer::paintGL() {
    if (moviePlayerRender == nullptr) {
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    auto pixelRatio = devicePixelRatioF();
    mpv_opengl_fbo movieFbo {
        static_cast<int>(defaultFramebufferObject()),
        static_cast<int>(std::lrint(width() * pixelRatio)),
        static_cast<int>(std::lrint(height() * pixelRatio)),
        0
    };
    // Qt renders into a framebuffer with an inverted y-axis.
    int movieFlipY { 1 };
    mpv_render_param renderParams[] {
        { MPV_RENDER_PARAM_OPENGL_FBO, &movieFbo },
        { MPV_RENDER_PARAM_FLIP_Y, &movieFlipY },
        { MPV_RENDER_PARAM_INVALID, nullptr }
    };
    mpv_render_context_render(moviePlayerRender, renderParams);
}

void xMoviePlayer::updateVideoFrame() {
    if (moviePlayerRender == nullptr) {
        return;
    }
    // Only repaint if mpv actually has a new frame for us.
    if (mpv_render_context_update(moviePlayerRender) & MPV_RENDER_UPDATE_FRAME) {
        update();
    }
}

void xMoviePlayer::setFullWindowMode(bool enabled) {
    if (movieMediaFullWindow != enabled) {
        movieMediaFullWindow = enabled;
        emit fullWindowMode(movieMediaFullWindow);
    }
}

bool xMoviePlayer::getFullWindowMode() const {
    return movieMediaFullWindow;
}

void xMoviePlayer::setMuted(bool mute) {
    // Mute/unmute the stream and the pulseaudio sink
    queueMpvSetFlag("mute", mute);
    pulseAudioControls->setMuted(mute);
}

bool xMoviePlayer::isMuted() const {
    return mpvFlagProperty("mute");
}

void xMoviePlayer::setVolume(int vol) {
    vol = std::clamp(vol, 0, 100);
    pulseAudioControls->setVolume(vol);
}

int xMoviePlayer::getVolume() const {
    return pulseAudioControls->getVolume();
}

void xMoviePlayer::playPause() {
    // Pause if the media player is in playing state, resume play.
    if (moviePlayerState == State::PlayingState) {
        queueMpvSetFlag("pause", true);
        moviePlayerState = State::PauseState;
    } else {
        queueMpvSetFlag("pause", false);
        moviePlayerState = State::PlayingState;
    }
    emit currentState(moviePlayerState);
}

void xMoviePlayer::playChapter(int chapter) {
    if ((chapter >= 0) && (chapter < movieMediaChapterBegin.count())) {
        qDebug() << "xMoviePlayer: playChapter:: " << chapter;
        seek(movieMediaChapterBegin[chapter]);
        mpvSetFlag("pause", false);
        movieCurrentSkip = true;
        emit currentState(moviePlayerState = State::PlayingState);
    }
    updateCurrentChapter();
}

void xMoviePlayer::previousChapter() {
    // Indicate skip in order to correctly current position.
    if (movieMediaChapter > 0) {
        --movieMediaChapter;
        qDebug() << "xMoviePlayer: previousChapter:: " << movieMediaChapter;
        seek(movieMediaChapterBegin[movieMediaChapter]);
        mpvSetFlag("pause", false);
        movieCurrentSkip = true;
        emit currentState(moviePlayerState = State::PlayingState);
    }
    updateCurrentChapter();
}

void xMoviePlayer::nextChapter() {
    // Indicate skip to correctly current position.
    if (movieMediaChapter < movieMediaChapterBegin.size() - 1 ) {
        ++movieMediaChapter;
        qDebug() << "xMoviePlayer: nextChapter:: " << movieMediaChapter;
        seek(movieMediaChapterBegin[movieMediaChapter]);
        mpvSetFlag("pause", false);
        movieCurrentSkip = true;
        emit currentState(moviePlayerState = State::PlayingState);
    }
    updateCurrentChapter();
}

void xMoviePlayer::seek(qint64 position) {
    // Seeking is only possible once the movie has been loaded. Repopulating the chapter box
    // triggers a seek to the first chapter while the movie is still being opened.
    // if (!movieFileLoaded) {
    //     qDebug() << "xMoviePlayer: ignoring seek before the movie has been loaded: " << position;
    //     return;
    // }
    movieCurrentSkip = true;
    // Track the new position right away. The time-pos property is only updated once the seek completed.
    movieMediaPosition = position;
    queueMpvCommand({ "seek", QString::number(position/1000.0, 'f', 3), "absolute" });
    updateCurrentChapter();
}

void xMoviePlayer::jump(qint64 delta) {
    // Jump to current position + delta (in milliseconds) in the current track.
    qint64 currentPosition = movieMediaPosition + delta;
    // Do not jump past the end (minus 100ms).
    qint64 currentLength = movieMediaLength - 100;
    queueMpvSetFlag("pause", false);
    seek(std::clamp(currentPosition, static_cast<qint64>(0), std::max(currentLength, static_cast<qint64>(0))));
    emit currentState(moviePlayerState = State::PlayingState);
}

void xMoviePlayer::stop() {
    qDebug() << "xMoviePlayer: stop";
    queueMpvCommand({ "stop" });
    // Reset the current position.
    movieCurrentPosition = 0;
    movieMediaPosition = 0;
    // Update states.
    emit currentState(moviePlayerState = State::StopState);
    emit currentMoviePlayed(0);
    emit currentChapter(0);
}

void xMoviePlayer::setMovie(xMovieLibraryEntry* movieEntry) {
    QString filePath = QString::fromStdString( movieEntry->getPath().string() );
    // Reset movie played.
    movieCurrentPosition = 0;
    movieMediaPosition = 0;
    movieCurrentPlayed = 0;
    movieCurrentSkip = false;
    moviePlayedRecorded = false;
    // Update current.
    movieCurrentName = movieEntry->getMovieName();
    movieCurrentTag = movieEntry->getTagName();
    movieCurrentDirectory = movieEntry->getDirectoryName();
    // Analyze movie file.
    movieMediaChapterBegin = movieEntry->getChapterBegin();
    // Set current movie. The video output of libmpv requires the render context to be present
    // before the movie is loaded. It is only created once the video output widget becomes
    // visible, which in turn is triggered by the state change emitted below. Therefore the
    // first movie has to be deferred until the render context has been set up.
    if (moviePlayerRender != nullptr) {
        loadMovieFile(filePath);
    } else {
        moviePendingPath = filePath;
        qDebug() << "xMoviePlayer: deferring play until the video output is ready: " << filePath;
    }
    emit currentMovie(movieEntry->getPath(), movieCurrentName, movieCurrentTag, movieCurrentDirectory);
    emit currentState(moviePlayerState = xMoviePlayer::PlayingState);
    availableChapters(static_cast<int>(movieMediaChapterBegin.size()));
}

void xMoviePlayer::setMovieQueue(const QList<xMovieLibraryEntry*>& queue) {
    movieQueue = queue;
}

void xMoviePlayer::clearMovieQueue() {
    movieQueue.clear();
}

void xMoviePlayer::setAspectRatio(xMoviePlayer::AspectRatio aspectRatio) {
    movieMediaAspectRatio = aspectRatio;
    applyAspectRatio();
}

void xMoviePlayer::applyAspectRatio() {
    switch (movieMediaAspectRatio) {
        case xMoviePlayer::RatioIgnore: {
            // Stretch the video over the entire widget.
            queueMpvSetFlag("keepaspect", false);
            queueMpvSetProperty("panscan", "0.0");
        } break;
        case xMoviePlayer::RatioExpanding: {
            // Scale up until the widget is filled and crop the overlapping parts.
            queueMpvSetFlag("keepaspect", true);
            queueMpvSetProperty("panscan", "1.0");
        } break;
        case xMoviePlayer::RatioAuto:
        case xMoviePlayer::RatioKeep:
        default: {
            // Keep the aspect ratio of the movie and letterbox the remainder.
            queueMpvSetFlag("keepaspect", true);
            queueMpvSetProperty("panscan", "0.0");
        } break;
    }
}

void xMoviePlayer::updatedTracks() {
    audioChannelTrackIds.clear();
    subtitleTrackIds.clear();
    availableAudioChannels();
    availableSubtitles();
}

void xMoviePlayer::availableAudioChannels() {
    QStringList audioChannels;
    // Process audio channels
    auto tracks = mpvIntProperty("track-list/count");
    for (qint64 track = 0; track < tracks; ++track) {
        if (mpvStringProperty(QString("track-list/%1/type").arg(track)) != "audio") {
            continue;
        }
        auto audioChannelDescription = mpvStringProperty(QString("track-list/%1/lang").arg(track));
        if (audioChannelDescription.isEmpty()) {
            audioChannelDescription = mpvStringProperty(QString("track-list/%1/title").arg(track));
        }
        if (audioChannelDescription.isEmpty()) {
            audioChannelDescription = "Unknown";
        }
        auto audioCodec = mpvStringProperty(QString("track-list/%1/codec").arg(track));
        if (!audioCodec.isEmpty()) {
            audioChannelDescription.append(QString(" (%1)").arg(audioCodec));
        }
        qDebug() << "Audio channel:" << audioChannelDescription;
        audioChannelTrackIds.push_back(mpvIntProperty(QString("track-list/%1/id").arg(track)));
        audioChannels.push_back(audioChannelDescription);
    }
    // Determine default audio track.
    int defaultAudioIndex = 0; // Choose the first audio track if the default does not match.
    for (const auto& audioChannel : audioChannels ) {
        if (audioChannel.contains(movieDefaultAudioLanguage, Qt::CaseInsensitive)) {
            break;
        }
        ++defaultAudioIndex;
    }
    // Do we have a default audio channel?
    if (defaultAudioIndex >= audioChannels.count()) {
        defaultAudioIndex = 0;
    }

    emit currentAudioChannels(audioChannels, QStringList());
    emit currentAudioChannel(defaultAudioIndex);
    selectAudioChannel(defaultAudioIndex);
}

void xMoviePlayer::availableSubtitles() {
    QStringList subtitles;
    // Process subtitles.
    auto tracks = mpvIntProperty("track-list/count");
    for (qint64 track = 0; track < tracks; ++track) {
        if (mpvStringProperty(QString("track-list/%1/type").arg(track)) != "sub") {
            continue;
        }
        auto subtitleDescription = mpvStringProperty(QString("track-list/%1/lang").arg(track));
        if (subtitleDescription.isEmpty()) {
            subtitleDescription = mpvStringProperty(QString("track-list/%1/title").arg(track));
        }
        if (subtitleDescription.isEmpty()) {
            subtitleDescription = "Unknown";
        }
        qDebug() << "Subtitle:" << subtitleDescription;
        subtitleTrackIds.push_back(mpvIntProperty(QString("track-list/%1/id").arg(track)));
        subtitles.push_back(subtitleDescription);
    }
    if (!subtitles.isEmpty()) {
        subtitles.push_back("Disable");
    }
    // Determine the default subtitle. Disable the subtitles if the default language does not match.
    int defaultSubtitleIndex = static_cast<int>(subtitleTrackIds.count());
    if (!movieDefaultSubtitleLanguage.isEmpty()) {
        for (auto subtitle = 0; subtitle < subtitleTrackIds.count(); ++subtitle) {
            if (subtitles[subtitle].contains(movieDefaultSubtitleLanguage, Qt::CaseInsensitive)) {
                defaultSubtitleIndex = subtitle;
                break;
            }
        }
    }
    emit currentSubtitles(subtitles);
    if (!subtitles.isEmpty()) {
        emit currentSubtitle(defaultSubtitleIndex);
    }
    selectSubtitle(defaultSubtitleIndex);
}

void xMoviePlayer::availableChapters(int chapters) {
    qDebug() << "xMoviePlayer: number of chapters: " << chapters;
    currentChapterDescriptions.clear();
    for (int i = 1; i <= chapters; ++i) {
        currentChapterDescriptions.push_back(QString("Chapter %1").arg(i));
    }
    emit currentChapters(currentChapterDescriptions);
}

void xMoviePlayer::selectAudioChannel(int index) {
    if ((index >= 0) && (index < audioChannelTrackIds.size())) {
        qDebug() << "xMovie: selectAudioChannel:: " << index;
        mpvSetProperty("aid", QString::number(audioChannelTrackIds[index]));
    }
}

void xMoviePlayer::selectSubtitle(int index) {
    qDebug() << "xMovie: selectSubtitle:: " << index;
    if (subtitleTrackIds.isEmpty()) {
        return;
    }
    if ((index >= 0) && (index < subtitleTrackIds.count())) {
        // Ensure proper subtitle selection with context refresh if needed
        mpvSetProperty("sid", QString::number(subtitleTrackIds[index]));
    } else {
        /* Disable subtitles */
        mpvSetProperty("sid", "no");
    }
    // Force a complete render context synchronization after subtitle change to prevent corruption on Wayland
    if (moviePlayerRender != nullptr) {
        // Ensure OpenGL context is properly synchronized
        makeCurrent();
        updateVideoFrame();
        doneCurrent();
    }
}

void xMoviePlayer::updatedPosition(qint64 movieMediaPos) {
    // The phonon-kde and libmpv may produce way to many tick/position updates. Ignore most of them.
    if (std::abs(movieMediaPos - movieCurrentPosition) < xPlayer::MovieTickDeltaIgnore) {
        return;
    }
    qDebug() << "xMovie: updatedPosition:: " << movieMediaPos << ", currentPlayed: " << movieCurrentPlayed << ", currentPos: " << movieCurrentPosition;

    // Update played time and current position.
    if (movieCurrentSkip) {
        // Update the current position if we skipped.
        movieCurrentPosition = movieMediaPos;
        movieCurrentSkip = false;
    }
    // Do we need to check for database update.
    if (!moviePlayedRecorded) {
        if (movieCurrentPosition <= movieMediaPos) {
            movieCurrentPlayed += (movieMediaPos - movieCurrentPosition);
            // Determine if we need to update the database.
            auto update = false;
            if ((movieMediaLength - 10000) <= moviePlayed) {
                // Update if we are close to the end (within 10 seconds towards the end)
                update = (movieMediaPos >= movieMediaLength - 10000) && (movieMediaPos <= movieCurrentPlayed);
            } else {
                // Update if we played enough of the song.
                update = (movieCurrentPlayed >= moviePlayed);
            }
            if (update) {
                // Update database.
                auto result = xPlayerDatabase::database()->updateMovieFile(
                    movieCurrentTag, movieCurrentDirectory, movieCurrentName);

                qDebug() << "xMovie: updatedPosition: db: " << movieCurrentTag << "," << movieCurrentDirectory << "," << movieCurrentName;
                qDebug() << "xMovie: updatedPosition: db: " << result;
                if (result.second > 0) {
                    // Update database overlay.
                    emit updatePlayedMovie(movieCurrentTag, movieCurrentDirectory,
                                           movieCurrentName, result.first, result.second);
                    moviePlayedRecorded = true;
                }
            }
        } else {
            qCritical() << "xMoviePlayer::updatedPosition: illegal movie positions: "
                << movieCurrentPosition << "," << movieMediaPos;
        }
    }
    emit currentMoviePlayed(movieCurrentPosition = movieMediaPos);
    updateCurrentChapter();
}

void xMoviePlayer::processMpvEvents() {
    if (moviePlayer == nullptr) {
        return;
    }
    // Drain the event queue. A zero timeout returns MPV_EVENT_NONE once the queue is empty.
    for (;;) {
        auto event = mpv_wait_event(moviePlayer, 0.0);
        if (event->event_id == MPV_EVENT_NONE) {
            break;
        }
        handleMpvEvent(event);
        // Terminating the player invalidates the event we are iterating over.
        if (moviePlayer == nullptr) {
            break;
        }
    }
}

void xMoviePlayer::handleMpvEvent(mpv_event* event) {
    switch (event->event_id) {
        case MPV_EVENT_PROPERTY_CHANGE: {
            auto property = static_cast<mpv_event_property*>(event->data);
            // A property becomes unavailable (format MPV_FORMAT_NONE) while the player is idle.
            // Ignore those updates in order to retain the length and position of the current movie.
            if (property->format != MPV_FORMAT_DOUBLE) {
                break;
            }
            auto value = *static_cast<double*>(property->data);
            if (event->reply_userdata == MoviePropertyTimePos) {
                movieMediaPosition = moviePlayerToMilliseconds(value);
                updatedPosition(movieMediaPosition);
            } else if (event->reply_userdata == MoviePropertyDuration) {
                movieMediaLength = moviePlayerToMilliseconds(value);
                qDebug() << "xMoviePlayer: totalTime: " << movieMediaLength;
                emit currentMovieLength(movieMediaLength);
            }
        } break;
        case MPV_EVENT_FILE_LOADED: {
            qDebug() << "xMoviePlayer: file loaded";
            // The track list is only complete once the file has been loaded.
            updatedTracks();
        } break;
        case MPV_EVENT_END_FILE: {
            auto endFile = static_cast<mpv_event_end_file*>(event->data);
            qDebug() << "xMoviePlayer: end of file: " << endFile->reason;
            if (endFile->reason == MPV_END_FILE_REASON_ERROR) {
                qCritical() << "xMoviePlayer: playback error: " << mpv_error_string(endFile->error);
                emit moviePlayerError(tr("Unable to play the movie: %1").arg(mpv_error_string(endFile->error)));
                emit currentState(moviePlayerState = xMoviePlayer::StoppingState);
                stop();
            } else if (endFile->reason == MPV_END_FILE_REASON_EOF) {
                if (movieQueue.isEmpty()) {
                    emit currentState(moviePlayerState = xMoviePlayer::StoppingState);
                    stop();
                } else {
                    // Take the next movie out of the queue and directly play it.
                    auto nextMovie = movieQueue.takeFirst();
                    setMovie(nextMovie);
                }
            }
            // A reason of MPV_END_FILE_REASON_STOP is caused by our own stop or by loading
            // the next movie. Both already updated the state of the movie player.
        } break;
        case MPV_EVENT_LOG_MESSAGE: {
            auto logMessage = static_cast<mpv_event_log_message*>(event->data);
            auto logText = QString::fromUtf8(logMessage->text).trimmed();
            if (logMessage->log_level <= MPV_LOG_LEVEL_ERROR) {
                qCritical() << "xMoviePlayer: mpv [" << logMessage->prefix << "] " << logText;
            } else if (logMessage->log_level <= MPV_LOG_LEVEL_WARN) {
                qWarning() << "xMoviePlayer: mpv [" << logMessage->prefix << "] " << logText;
            } else {
                qDebug() << "xMoviePlayer: mpv [" << logMessage->prefix << "] " << logText;
            }
        } break;
        case MPV_EVENT_COMMAND_REPLY: {
            if ((event->reply_userdata == MovieCommandReply) && (event->error < 0)) {
                qCritical() << "xMoviePlayer: command failed: " << mpv_error_string(event->error);
            }
        } break;
        default: break;
    }
}

void xMoviePlayer::updatedDefaultAudioLanguage() {
    movieDefaultAudioLanguage = xPlayerConfiguration::configuration()->getMovieDefaultAudioLanguage();
}

void xMoviePlayer::updatedDefaultSubtitleLanguage() {
    movieDefaultSubtitleLanguage = xPlayerConfiguration::configuration()->getMovieDefaultSubtitleLanguage();
}

void xMoviePlayer::updatedAudioDeviceId() {
    auto audioDeviceId = QString::fromUtf8(xPlayerConfiguration::configuration()->getMovieAudioDeviceId());
    // The configuration stores the QAudioDevice ID which corresponds to the name of the pulseaudio
    // sink. Translate it into the "<ao>/<device>" notation understood by mpv.
    QString movieAudioDevice;
    if (audioDeviceId.isEmpty() || (audioDeviceId == "pulse") || (audioDeviceId == "default")) {
        movieAudioDevice = "auto";
    } else if (audioDeviceId.contains('/')) {
        movieAudioDevice = audioDeviceId;
    } else {
        movieAudioDevice = QString("pulse/%1").arg(audioDeviceId);
    }
    qDebug() << "Selecting Audio Device: " << movieAudioDevice;
    mpvSetProperty("audio-device", movieAudioDevice);
}

void xMoviePlayer::updateCurrentChapter() {
    if (movieMediaChapterBegin.count() > 0) {
        qint64 currentPosition = movieMediaPosition;
        int chapter = static_cast<int>(movieMediaChapterBegin.count())-1;
        while (chapter >= 0) {
            if (movieMediaChapterBegin[chapter] < currentPosition) {
                break;
            }
            --chapter;
        }
        
        // Ensure we don't go below zero - this can happen when currentPosition 
        // is before the first chapter
        if (chapter < 0) {
            chapter = 0;
        }
        
        if (movieMediaChapter != chapter) {
            // Update current chapter.
            movieMediaChapter = chapter;
            // Emit new chapter index.
            emit currentChapter(chapter);
        }
    }
}

void xMoviePlayer::loadMovieFile(QString filePath) {
    // Taken by value as the pending path itself is handed in when a deferred movie is started.
    moviePendingPath.clear();
    queueMpvSetFlag("pause", false);
    queueMpvCommand({ "loadfile", filePath, "replace" });
    qDebug() << "xMoviePlayer: play: " << filePath;
}

void xMoviePlayer::reportError(const QString& msg) {
    QTimer::singleShot(0, this, [=]() {
        emit moviePlayerError(msg);
    });
}

void xMoviePlayer::queueMpvCommand(const QStringList& arguments) {
    // Make a copy of mpvCommand that can be safely invoked from any thread
    QMetaObject::invokeMethod(this, [this, arguments]() {
        mpvCommand(arguments);
    }, Qt::QueuedConnection);
}

void xMoviePlayer::queueMpvSetProperty(const char* name, const QString& value) {
    // Make a copy of mpvSetProperty that can be safely invoked from any thread
    QMetaObject::invokeMethod(this, [this, name, value]() {
        mpvSetProperty(name, value);
    }, Qt::QueuedConnection);
}

void xMoviePlayer::queueMpvSetFlag(const char* name, bool value) {
    // Make a copy of mpvSetFlag that can be safely invoked from any thread
    QMetaObject::invokeMethod(this, [this, name, value]() {
        mpvSetFlag(name, value);
    }, Qt::QueuedConnection);
}

void xMoviePlayer::mpvCommand(const QStringList& arguments) {
    if (moviePlayer == nullptr) {
        return;
    }
    // The argument vector handed to mpv must outlive the call. Keep the UTF-8 buffers around.
    QVector<QByteArray> argumentsUtf8;
    argumentsUtf8.reserve(arguments.size());
    for (const auto& argument : arguments) {
        argumentsUtf8.push_back(argument.toUtf8());
    }
    QVector<const char*> argumentsRaw;
    argumentsRaw.reserve(arguments.size()+1);
    for (const auto& argument : argumentsUtf8) {
        argumentsRaw.push_back(argument.constData());
    }
    argumentsRaw.push_back(nullptr);
    auto result = mpv_command_async(moviePlayer, MovieCommandReply, argumentsRaw.data());
    if (result < 0) {
        qCritical() << "xMoviePlayer: unable to issue command " << arguments << ": " << mpv_error_string(result);
        // Report the failure immediately for better debugging
        emit moviePlayerError(tr("Failed to execute command: %1").arg(arguments.join(" ")));
    }
}

void xMoviePlayer::mpvSetProperty(const char* name, const QString& value) {
    if (moviePlayer == nullptr) {
        return;
    }
    auto result = mpv_set_property_string(moviePlayer, name, value.toUtf8().constData());
    if (result < 0) {
        qCritical() << "xMoviePlayer: unable to set property " << name << ": " << mpv_error_string(result);
    }
}

void xMoviePlayer::mpvSetFlag(const char* name, bool value) {
    if (moviePlayer == nullptr) {
        return;
    }
    int flag = value ? 1 : 0;
    auto result = mpv_set_property(moviePlayer, name, MPV_FORMAT_FLAG, &flag);
    if (result < 0) {
        qCritical() << "xMoviePlayer: unable to set property " << name << ": " << mpv_error_string(result);
    }
}

QString xMoviePlayer::mpvStringProperty(const QString& name) const {
    if (moviePlayer == nullptr) {
        return {};
    }
    char* value = nullptr;
    if (mpv_get_property(moviePlayer, name.toUtf8().constData(), MPV_FORMAT_STRING, &value) < 0) {
        return {};
    }
    auto property = QString::fromUtf8(value);
    mpv_free(value);
    return property;
}

qint64 xMoviePlayer::mpvIntProperty(const QString& name, qint64 defaultValue) const {
    if (moviePlayer == nullptr) {
        return defaultValue;
    }
    int64_t value = 0;
    if (mpv_get_property(moviePlayer, name.toUtf8().constData(), MPV_FORMAT_INT64, &value) < 0) {
        return defaultValue;
    }
    return static_cast<qint64>(value);
}

bool xMoviePlayer::mpvFlagProperty(const char* name, bool defaultValue) const {
    if (moviePlayer == nullptr) {
        return defaultValue;
    }
    int value = 0;
    if (mpv_get_property(moviePlayer, name, MPV_FORMAT_FLAG, &value) < 0) {
        return defaultValue;
    }
    return value != 0;
}

void xMoviePlayer::keyPressEvent(QKeyEvent *keyEvent) {
    switch (keyEvent->key()) {
        case Qt::Key_Escape: {
            setFullWindowMode(false);
        } break;
        case Qt::Key_Right: {
            if (keyEvent->modifiers().testFlag(Qt::ControlModifier)) {
                nextChapter();
            } else {
                // Seek +1 min
                jump(xPlayer::MovieForwardRewindDelta);
            }
        } break;
        case Qt::Key_Left: {
            if (keyEvent->modifiers().testFlag(Qt::ControlModifier)) {
                previousChapter();
            } else {
                // Seek -1 min
                jump(-xPlayer::MovieForwardRewindDelta);
            }
        } break;
        case Qt::Key_Up: {
            // Increase Volume by 1.
            setVolume(getVolume()+1);
            emit currentVolume(getVolume());
        } break;
        case Qt::Key_Down: {
            // Decrease Volume by 1.
            setVolume(getVolume()-1);
            emit currentVolume(getVolume());
        } break;
        case Qt::Key_Space: {
            playPause();
        } break;
        default: {
            QOpenGLWidget::keyPressEvent(keyEvent);
            // Do not accept key event.
            return;
        }
    }
    keyEvent->accept();
}

void xMoviePlayer::mouseDoubleClickEvent(QMouseEvent* mouseEvent) {
    setFullWindowMode(!movieMediaFullWindow);
    mouseEvent->accept();
}

void xMoviePlayer::mousePressEvent(QMouseEvent* mouseEvent) {
    QOpenGLWidget::mousePressEvent(mouseEvent);
}

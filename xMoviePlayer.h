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

#ifndef __XMOVIEPLAYER_H__
#define __XMOVIEPLAYER_H__

#include "xPlayerPulseAudioControls.h"
#include "xMovieLibraryEntry.h"

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QList>
#include <QStringList>
#include <QVector>
#include <filesystem>

struct mpv_handle;
struct mpv_render_context;
struct mpv_event;
struct mpv_node;

class xMoviePlayer:public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT

private:
    // Thread safety helpers for libmpv operations
    void queueMpvCommand(const QStringList& arguments);
    void queueMpvSetProperty(const char* name, const QString& value);
    void queueMpvSetFlag(const char* name, bool value);

public:
    /**
     * State of the movie player.
     */
    enum State {
        PlayingState,
        PauseState,
        StoppingState,
        StopState,
        ResetState,
    };

    enum AspectRatio {
        RatioAuto,
        RatioKeep,
        RatioIgnore,
        RatioExpanding,
    };

    enum VideoRotation {
        Rotation0 = 0,
        Rotation90 = 90,
        Rotation180 = 180,
        Rotation270 = 270,
    };

    explicit xMoviePlayer(QWidget* parent=nullptr);
    ~xMoviePlayer() noexcept override;
    /**
     * Set the full window mode.
     *
     * @param enabled enable full window mode if true, disable otherwise.
     */
    void setFullWindowMode(bool enabled);
    /**
     * Return the state of the full window mode.
     *
     * @return true if full window mode is enabled, false otherwise.
     */
    [[nodiscard]] bool getFullWindowMode() const;
    /**
     * Return the volume for the movie player
     *
     * @return integer value in between 0 and 100.
     */
    [[nodiscard]] int getVolume() const;
    /**
     * Return the mute state for the movie player
     *
     * @return true if music player is muted, false otherwise.
     */
    [[nodiscard]] bool isMuted() const;
    /**
     * Return the supported aspect ratio.
     *
     * @return a list of pairs (label, mode) of aspect ratio.
     */
    [[nodiscard]] static std::list<std::pair<QString,xMoviePlayer::AspectRatio>> supportedAspectRatio();

signals:
    /**
     * Signal any error in the movie player.
     *
     * @param msg the error message to be shown.
     */
    void moviePlayerError(QString msg);
    /**
     * Signal the audio channel for the current movie.
     *
     * @param audioChannel the index of the audio channel.
     */
    void currentAudioChannel(int audioChannel);
    /**
     * Signal the audio channels available in the current movie.
     *
     * @param audioChannels the audio channels as list of strings.
     * @param audioCodecs the corresponding audio codecs as list of strings.
     */
    void currentAudioChannels(const QStringList& audioChannels, const QStringList& audioCodecs);
    /**
     * Signal the subtitle for the current movie.
     *
     * @param subtitle the index of the subtitle.
     */
    void currentSubtitle(int subtitle);
    /**
     * Signal the subtitles available in the current movie.
     *
     * @param subtitles the subtitles as list of strings.
     */
    void currentSubtitles(const QStringList& subtitles);
    /**
     * Signal the chapter the current movie.
     *
     * @param chapter the chapter number as integer.
     */
    void currentChapter(int chapter);
    /**
     * Signal the number of chapters for the current movie.
     *
     * @param chapters number of chapters as integer.
     */
    void currentChapters(const QStringList& chapters);
    /**
     * Signal the number of titles for the current movie.
     *
     * @param titles number of titles as integer.
     */
    void currentTitles(int titles);
    /**
     * Signal the current volume of the movie player.
     *
     * @param vol the volume as integer in between 0 and 100.
     */
    void currentVolume(int vol);
    /**
     * Signal a toggle in between enable/disable of the full screen mode.
     */
    void fullWindowMode(bool enabled);
    /**
     * Signal the rotation of the video.
     *
     * @param degrees the rotation in degrees.
     */
    void videoRotationChanged(int degrees);
    /**
     * Signal a toggle in between enable/disable of the deinterlace mode.
     */
    void deinterlaceChanged(bool enabled);
    /**
     * Signal that the video adjustments have been reset.
     */
    void videoAdjustmentsReset();
    /**
     * Signal the name of the currently played movie.
     *
     * @param path the absolute path of the currently played movie.
     * @param name the name of the currently played movie.
     * @param tag the tag for the currently played movie.
     * @param directory the directory for the currently played movie.
     */
    void currentMovie(const std::filesystem::path& path, const QString& name, const QString& tag, const QString& directory);
    /**
     * Signal the amount played for the current movie.
     *
     * @param played the amount played in milliseconds.
     */
    void currentMoviePlayed(qint64 played);
    /**
     * Signal the length of the current movie
     *
     * @param length the length in milliseconds.
     */
    void currentMovieLength(qint64 length);
    /**
     * Signal the current state of the movie player
     *
     * @param state the current state
     */
    void currentState(xMoviePlayer::State state);
    /**
     * Update the database overlay for the currently played movie and add tooltips.
     *
     * @param tag the tag for the currently played movie.
     * @param directory the directory for the currently played movie.
     * @param movie the name of the currently played movie.
     * @param playCount the play count for the currently played movie.
     * @param timeStamp the last played time stamp in milliseconds for the currently played movie.
     */
    void updatePlayedMovie(const QString& tag, const QString& directory, const QString& movie, int playCount, qint64 timeStamp);

public slots:
    /**
     * Play or pause the current movie depending on the current state.
     */
    void playPause();
    /**
     * Play starting with the given chapter index (starting from 0).
     *
     * @param chapter the chapter number as integer.
     */
    void playChapter(int chapter);
    /**
     * Play the previous chapter.
     */
    void previousChapter();
    /**
     * Play the next chapter.
     */
    void nextChapter();
    /**
     * Seek to a given position within the current movie.
     *
     * @param position the position in the movie in ms.
     */
    void seek(qint64 position);
    /**
     * Jump relative from the current position within the movie.
     *
     * @param delta the offset to the current position in ms (can be negative).
     */
    void jump(qint64 delta);
    /**
     * Stop the playback of the current movie.
     */
    void stop();
    /**
     * Set the mute mode.
     *
     * @param mute enable mute if true, disable otherwise.
     */
    void setMuted(bool mute);
    /**
     * Set the volume for the movie player.
     *
     * @param vol the new volume as integer (in between 0 and 100).
     */
    void setVolume(int vol);
    /**
     * Set the movie to be played.
     *
     * @param path absolute path to the movie to be played.
     * @param name the name of the movie displayed.
     * @param tag the tag for the movie played.
     * @param directory the directory for the movie played.
     */
    void setMovie(xMovieLibraryEntry* movieEntry);
    /**
     * Set up the queue of movies to be played after the current one.
     *
     * @param queue list of movie entries to be displayed.
     */
    void setMovieQueue(const QList<xMovieLibraryEntry*>& queue);
    /**
     * Clear the queue of movies.
     */
    void clearMovieQueue();
    /**
     * Set the aspect ratio used for the video output crop.
     *
     * @param aspectRatio the aspect ratio.
     */
    void setAspectRatio(xMoviePlayer::AspectRatio aspectRatio);
    /**
     * Select an audio channel for the current movie.
     *
     * @param index the index of the audio channel.
     */
    void selectAudioChannel(int index);
    /**
     * Select a subtitle for the current movie.
     *
     * @param index the index of the subtitle.
     */
    void selectSubtitle(int index);
    /**
     * Rotate the video of the current movie.
     *
     * @param degrees the rotation in degrees (one of 0, 90, 180, 270).
     */
    void setVideoRotation(int degrees);
    /**
     * Set the zoom of the video of the current movie.
     *
     * @param zoom the zoom (0 is the default size, positive values zoom in).
     */
    void setVideoZoom(double zoom);
    /**
     * Set the pan of the video of the current movie.
     *
     * @param panX the pan for x (in between -1 and 1).
     * @param panY the pan for y (in between -1 and 1).
     */
    void setVideoPan(double panX, double panY);
    /**
     * Set the deinterlace mode for the current movie.
     *
     * @param enabled enable deinterlacing if true, disable otherwise.
     */
    void setDeinterlace(bool enabled);
    /**
     * Reset the video adjustments (rotation, zoom, pan and deinterlace) to their defaults.
     */
    void resetVideoAdjustments();

private slots:
    /**
     * Get the number of chapters for the current movie.
     *
     * @param chapters number of chapters as integer.
     */
    void availableChapters(int chapters);
    /**
     * The audio channels for the current movie have been determined.
     */
    void availableAudioChannels();
    /**
     * The subtitles for the current movie have been determined.
     */
    void availableSubtitles();
    /**
     * Called if tick has been changed.
     */
    void updatedPosition(qint64 position);
    /**
     * Called if the default audio language has been changed.
     */
    void updatedDefaultAudioLanguage();
    /**
     * Called if the default subtitle language has been changed.
     */
    void updatedDefaultSubtitleLanguage();
    /**
     * Called if the audio device ID has been changed.
     */
    void updatedAudioDeviceId();
    /**
     * Drain and dispatch the events queued by libmpv.
     *
     * Invoked through a queued connection out of the libmpv wakeup callback.
     */
    void processMpvEvents();
    /**
     * Schedule a repaint of the video frame.
     *
     * Invoked through a queued connection out of the libmpv render update callback.
     */
    void updateVideoFrame();
    /**
     * Release the libmpv render context before the OpenGL context is destroyed.
     */
    void releaseRenderContext();

protected:
    /**
     * Create the libmpv render context on top of the widget's OpenGL context.
     */
    void initializeGL() override;
    /**
     * Render the current video frame into the widget's framebuffer.
     */
    void paintGL() override;
    /**
     * Receive the pressed keys within the video output.
     *
     * @param keyEvent the key event observed.
     */
    void keyPressEvent(QKeyEvent* keyEvent) override;
    /**
     * Receive any double-click within the video output.
     *
     * @param mouseEvent the mouse event observed.
     */
    void mouseDoubleClickEvent(QMouseEvent* mouseEvent) override;
    /**
     * Receive any mouse press within the video output.
     *
     * @param mouseEvent the mouse event observed.
     */
    void mousePressEvent(QMouseEvent* mouseEvent) override;

private:
    /**
     * Update the current chapter index.
     */
    void updateCurrentChapter();
    /**
     * Signal an error of the movie player once the event loop is running.
     *
     * Errors detected in the constructor cannot be emitted directly as the receivers
     * are only connected after the movie player has been created.
     *
     * @param msg the error message to be shown.
     */
    void reportError(const QString& msg);
    /**
     * Hand the given movie file over to libmpv for playback.
     *
     * @param filePath the absolute path to the movie file.
     */
    void loadMovieFile(QString filePath);
    /**
     * Handle a single event emitted by libmpv.
     *
     * @param event the event as retrieved from the libmpv event queue.
     */
    void handleMpvEvent(mpv_event* event);
    struct MovieTrack {
        QString type;
        QString language;
        QString title;
        QString codec;
        qint64 id = 0;
    };
    /**
     * Request the track list of the current movie asynchronously.
     */
    void updatedTracks();
    /**
     * Update audio channels and subtitles from an asynchronous track-list reply.
     *
     * @param tracks the track list node, or nullptr if unavailable.
     */
    void updateTracks(const mpv_node* tracks);
    /**
     * Transfer the currently selected aspect ratio to libmpv.
     */
    void applyAspectRatio();
    /**
     * Issue an asynchronous command to libmpv.
     *
     * @param arguments the command and its arguments as list of strings.
     */
    void mpvCommand(const QStringList& arguments);
    /**
     * Set a libmpv property from its string representation.
     *
     * @param name the name of the property.
     * @param value the new value of the property.
     */
    void mpvSetProperty(const char* name, const QString& value);
    /**
     * Set a boolean libmpv property.
     *
     * @param name the name of the property.
     * @param value the new value of the property.
     */
    void mpvSetFlag(const char* name, bool value);

    xPlayerPulseAudioControls* pulseAudioControls;
    mpv_handle* moviePlayer;
    mpv_render_context* moviePlayerRender;
    xMoviePlayer::State moviePlayerState;
    QList<qint64> subtitleTrackIds;
    QList<qint64> audioChannelTrackIds;
    QList<MovieTrack> movieTracks;
    QList<xMovieLibraryEntry*> movieQueue;
    qint64 movieMediaLength;
    QVector<qint64> movieMediaChapterBegin;
    int movieMediaChapter;
    xMoviePlayer::AspectRatio movieMediaAspectRatio;
    xMoviePlayer::VideoRotation movieMediaVideoRotation;
    bool movieMediaDeinterlace;
    bool movieMediaMuted;
    bool movieMediaFullWindow;
    qint64 movieMediaPosition;
    qint64 movieCurrentPosition;
    qint64 movieCurrentPlayed;
    qint64 moviePlayed;
    bool movieFileLoaded;
    bool movieCurrentSkip;
    bool moviePlayedRecorded;
    QStringList currentChapterDescriptions;
    QString moviePendingPath;
    QString movieCurrentName;
    QString movieCurrentTag;
    QString movieCurrentDirectory;
    QString movieDefaultAudioLanguage;
    QString movieDefaultSubtitleLanguage;
    // Incremented for each track-list request so stale replies can be ignored.
    quint64 movieTrackRequest = 0;
};

Q_DECLARE_METATYPE(std::filesystem::path)

#endif

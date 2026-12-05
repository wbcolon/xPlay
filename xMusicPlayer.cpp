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
#include "xMusicPlayer.h"
#include "xMusicLibrary.h"
#include "xMusicLibraryTrackEntry.h"
#include "xPlayerUI.h"
#include "xPlayerConfiguration.h"
#include "xPlayerDatabase.h"
#include "xPlayerBluOSControl.h"

#include <QRandomGenerator>
#include <QTimer>
#include <QUrl>
#include <cmath>

xMusicPlayer::xMusicPlayer(xMusicLibrary* library, QObject* parent):
        QObject(parent),
        pulseAudioControls(xPlayerPulseAudioControls::controls()),
        musicLibrary(library),
        musicPlaylistPermutation(),
        musicPlaylistFinished(false),
        musicPlayer(nullptr),
        musicPlayerState(State::StopState),
        useShuffleMode(false),
        musicCurrentPosition(-1),
        musicCurrentPlayed(0),
        musicCurrentDuration(-1),
        musicCurrentIndex(-1),
        musicNextIndex(-1),
        musicPlayedArtist(),
        musicPlayedAlbum(),
        musicPlayedIndex(-1),
        musicPlayed(-1),
        musicPlayedRecorded(false),
        musicDiscoverer(nullptr),
        musicTimer(nullptr) {
    // Initialize GStreamer.
    gst_init(nullptr, nullptr);

    // Set up the media player.
    musicPlayer = gst_element_factory_make("playbin3", "playbin3");
    if (!musicPlayer) {
        qCritical() << "Failed to create playbin3 element. Playback not available.";
    }

    // Use PipeWire for audio output. PipeWire negotiates the stream format,
    // including the sample rate, with the configured output device.
    GstElement* pipewireSink = gst_element_factory_make("pipewiresink", "pipewire-audio-sink");
    if (pipewireSink) {
        if (musicPlayer) {
            g_object_set(musicPlayer, "audio-sink", pipewireSink, nullptr);
        }
        gst_object_unref(pipewireSink);
    } else {
        qCritical() << "Failed to create pipewiresink element. Audio output not possible.";
    }

    // Set up GStreamer discoverer.
    GError* error = nullptr;
    musicDiscoverer = gst_discoverer_new(5 * GST_SECOND, &error);
    if (error) {
        qCritical() << "Failed to create discoverer: " << error->message;
        g_error_free(error);
    }

    // Set up timer for position updates.
    musicTimer = new QTimer(this);
    musicTimer->setInterval(xPlayer::MusicTickDelta);
    connect(musicTimer, &QTimer::timeout, this, [this]() {
        if (musicPlayerState == State::PlayingState) {
            gint64 pos;
            if (gst_element_query_position(musicPlayer, GST_FORMAT_TIME, &pos)) {
                updatePlayed(pos / GST_MSECOND);
            }
        }
    });

    // Handle bus messages.
    GstBus* bus = gst_element_get_bus(musicPlayer);
    gst_bus_add_watch(bus, xMusicPlayer::gst_BusWatchCallback, this);
    gst_object_unref(bus);

    // Connect about-to-finish for gapless playback.
    g_signal_connect(musicPlayer, "about-to-finish", G_CALLBACK(xMusicPlayer::gst_AboutToFinishCallback), this);

    connect(musicLibrary, &xMusicLibrary::scanningInitialized, this, &xMusicPlayer::reInitialize);
    // Connect configuration.
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedDatabaseMusicPlayed, this, [this]() {
        musicPlayed = xPlayerConfiguration::configuration()->getDatabaseMusicPlayed();
    });
}

xMusicPlayer::~xMusicPlayer() {
    if (musicPlayer) {
        gst_element_set_state(musicPlayer, GST_STATE_NULL);
        gst_object_unref(musicPlayer);
    }
    if (musicDiscoverer) {
        g_object_unref(musicDiscoverer);
    }
}









void xMusicPlayer::reInitialize() {
    if (musicLibrary->isLocal()) {
        emit allowShuffleMode(true);
        emit currentVolume(xPlayerPulseAudioControls::controls()->getVolume());
    } else {
        emit allowShuffleMode(false);
        emit currentVolume(xPlayerBluOSControls::controls()->getVolume());
    }
}

void xMusicPlayer::currentTrackDuration(qint64 duration) {
    emit currentTrackLength(duration);
    // Update current duration.
    musicCurrentDuration = duration;
}

void xMusicPlayer::updatePlayed(qint64 pos) {
    /* The VLC backend for phonon-kde produces way to many tick updates. Ignore most of them. */
    if (std::abs(pos - musicCurrentPosition) < xPlayer::MusicTickDeltaIgnore) {
        return;
    }
    // qDebug() << "xMusicPlayer::updatePlayed: pos:" << pos << ", currentPos: " << musicCurrentPosition
    //     << ", currentPlayed: " << musicCurrentPlayed << ", currentDuration: " << musicCurrentDuration
    //     << ", playedIndex: " << musicPlayedIndex << ", played: " << musicPlayed;
    if (pos < musicCurrentPosition) {
        qCritical() << "xMusicPlayer::updatePlayed: illegal positions: " << pos << "," << musicCurrentPosition;
        musicCurrentPosition = pos; // correct position.
    }
    musicCurrentPlayed += (pos - musicCurrentPosition);
    musicCurrentPosition = pos;
    // Have we recorded the track already.
    if ((!musicPlayedRecorded) && (musicCurrentDuration >= 0)) {
        // Need to keep track of the played index. The current source may change earlier due to gapless playback.
        if (musicPlayedIndex < 0) {
            musicPlayedIndex = musicCurrentIndex;
        }
        // Determine if we need to update the database.
        auto update = false;
        if ((musicCurrentDuration - 2000) <= musicPlayed) {
            // Update if we are close to the end (within 2 seconds towards the end)
            update = (musicCurrentPosition >= musicCurrentDuration - 2000) && (musicCurrentPosition <= musicCurrentPlayed);
        } else {
            // Update if we played enough of the song.
            update = (musicCurrentPlayed >= musicPlayed);
        }
        if (update) {
            updateDatabase(musicPlayedIndex);
            musicPlayedRecorded = true;
            musicPlayedIndex = -1;
        }
    }
    emit currentTrackPlayed(musicCurrentPosition);
}

void xMusicPlayer::updateDatabase(qsizetype index) {
    // Retrieve info for the currently played track and emit the information.
    if ((index >= 0) && (index < static_cast<qsizetype>(musicPlaylistEntries.size()))) {
        auto [artist, album, entryObject] = musicPlaylistEntries[index];
        auto trackName = entryObject->getTrackName();
        // Update database.
        auto result = xPlayerDatabase::database()->updateMusicFile(artist, album, trackName,
                                                                   entryObject->getSampleRate(),
                                                                   entryObject->getBitsPerSample());
        if (result.second > 0) {
            // Update database overlay.
            emit updatePlayedTrack(artist, album, trackName, result.first, result.second);
        }
        // Update transitions
        if (((!musicPlayedArtist.isEmpty()) && (!musicPlayedAlbum.isEmpty())) &&
            ((musicPlayedArtist != artist) || (musicPlayedAlbum != album))) {
            auto transition = xPlayerDatabase::database()->updateTransition(musicPlayedArtist, musicPlayedAlbum,
                                                                            artist, album, useShuffleMode);
            // Currently unused.
            Q_UNUSED(transition)
        }
    }

}

void xMusicPlayer::currentTrackSource(const QUrl& current) {
    // Check in the index is valid.
    auto index = musicPlaylist.indexOf(current);
    if ((index >= 0) && (index < static_cast<qsizetype>(musicPlaylistEntries.size()))) {
        // Retrieve info for the currently played track and emit the information.
        auto [artist, album, entryObject] = musicPlaylistEntries[index];

        emit currentTrack(index, artist, album, entryObject->getTrackName(), entryObject->getBitrate(),
                          entryObject->getSampleRate(), entryObject->getBitsPerSample(), {});

        // Reset played as we have a new track.
        resetPlayed();

        // Use GStreamer discoverer to determine proper duration.
        GError* gstError = nullptr;
        GstDiscovererInfo* gstInfo = nullptr;

        gstInfo = gst_discoverer_discover_uri(musicDiscoverer, current.toEncoded().constData(), &gstError);
        if (gstInfo) {
            currentTrackDuration(static_cast<qint64>(gst_discoverer_info_get_duration(gstInfo) / GST_MSECOND));
            gst_discoverer_info_unref(gstInfo);
        } else if (gstError) {
            qCritical() << "Discoverer error: " << gstError->message;
            g_error_free(gstError);
        }

        // Update current index.
        musicCurrentIndex = index;
    }
}

void xMusicPlayer::aboutToFinish() {
    if (musicLibrary->isLocal()) {
        auto position = musicCurrentIndex;
        if (useShuffleMode) {
            position = musicPlaylistPermutation.indexOf(position);
        }
        if (position < musicPlaylist.size() - 1) {
            if (useShuffleMode) {
                musicNextIndex = musicPlaylistPermutation[position + 1];
            } else {
                musicNextIndex = position + 1;
            }
            auto currentEntry = std::get<2>(musicPlaylistEntries[musicCurrentIndex]);
            auto nextEntry = std::get<2>(musicPlaylistEntries[musicNextIndex]);
            if ((nextEntry->getSampleRate() == currentEntry->getSampleRate()) &&
                (nextEntry->getBitsPerSample() == currentEntry->getBitsPerSample())) {
                // Use GStreamer's about-to-finish to set the next URI for gapless playback.
                // - Gapless playback only works if there is no change in the sample rate or bits per sample.
                //   It will otherwise result in audio distortion.
                g_object_set(musicPlayer, "uri", musicPlaylist[musicNextIndex].toEncoded().constData(), NULL);
            }
            // The actual update of current track source will happen when the stream starts.
        }
    }
}


void xMusicPlayer::resetPlayed() {
    musicCurrentPosition = 0;
    musicCurrentPlayed = 0;
    musicCurrentDuration = -1;
    musicPlayedRecorded = false;
    musicPlayedIndex = -1;
}

void xMusicPlayer::gst_AboutToFinishCallback(GstElement*, gpointer user_data) {
    auto player = static_cast<xMusicPlayer*>(user_data);
    player->aboutToFinish();
}

gboolean xMusicPlayer::gst_BusWatchCallback(GstBus*, GstMessage* msg, gpointer user_data) {
    auto player = static_cast<xMusicPlayer*>(user_data);
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            // Handle EOS by moving to the next track if not already handled by about-to-finish.
            // - EOS used in cases where the sample rate and/or bits per sample has changed.
            player->musicNextIndex = player->musicCurrentIndex;
            player->next();
            break;
        case GST_MESSAGE_ERROR: {
            GError* err;
            gchar* debug;
            gst_message_parse_error(msg, &err, &debug);
            qCritical() << "GStreamer error: " << err->message;
            g_error_free(err);
            g_free(debug);
            player->stop();
            break;
        }
        case GST_MESSAGE_STREAM_START: {
            // Update current track index only when the stream starts.
            player->musicCurrentIndex = player->musicNextIndex;
            player->currentTrackSource(player->musicPlaylist[player->musicCurrentIndex]);
            break;
        }
        case GST_MESSAGE_STATE_CHANGED: {
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(player->musicPlayer)) {
                GstState old_state, new_state, pending_state;
                gst_message_parse_state_changed(msg, &old_state, &new_state, &pending_state);
                if (new_state == GST_STATE_PLAYING) {
                    emit player->currentState(player->musicPlayerState = State::PlayingState);
                } else if (new_state == GST_STATE_PAUSED && pending_state == GST_STATE_VOID_PENDING) {
                    emit player->currentState(player->musicPlayerState = State::PauseState);
                }
            }
            break;
        }
        default:
            break;
    }
    return TRUE;
}

QVector<qsizetype> xMusicPlayer::computePermutation(qsizetype elements, qsizetype startIndex) {
    QList<qsizetype> input;
    QVector<qsizetype> permutation;
    // Set up the input with all indices.
    for (auto i = 0; i < elements; ++i) {
        input.push_back(i);
    }
    // Remove the start index if we have a valid one.
    if ((startIndex >= 0) && (startIndex < elements)) {
        // Add startIndex to the permutation as first element.
        permutation.push_back(startIndex);
        input.removeOne(startIndex);
        --elements;
    }
    // Choose the remaining elements at random.
    for (auto i = 0; i < elements; ++i) {
        auto index = QRandomGenerator::global()->bounded(input.count());
        permutation.push_back(input[index]);
        input.removeAt(index);
    }
    return permutation;
}

QVector<qsizetype> xMusicPlayer::extendPermutation(const QVector<qsizetype>& permutation, qsizetype elements, qsizetype extendIndex) {
    // Return an empty permutation if we do not extend.
    if (elements < permutation.count()) {
        return QVector<qsizetype>{};
    }
    QList<qsizetype> input;
    QVector<qsizetype> ePermutation;
    // Set up the input with all indices.
    for (auto i = 0; i < elements; ++i) {
        input.push_back(i);
    }
    if ((extendIndex >= 0) && (extendIndex < elements)) {
        for (auto i = 0; i < permutation.count(); ++i) {
            // Remove the index from the input that are in the permutation.
            input.removeOne(permutation[i]);
            // Add the removed index to the extended permutation.
            ePermutation.push_back(permutation[i]);
            // We have one less element o choose.
            --elements;
            // End loop if we reached the extendIndex value.
            if (permutation[i] == extendIndex) {
                break;
            }
        }
    }
    // Choose the remaining elements at random.
    for (auto i = 0; i < elements; ++i) {
        auto index = QRandomGenerator::global()->bounded(input.count());
        ePermutation.push_back(input[index]);
        input.removeAt(index);
    }
    return ePermutation;
}

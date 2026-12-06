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
        musicPlayedRecorded(false) {
    connect(musicLibrary, &xMusicLibrary::scanningInitialized, this, &xMusicPlayer::reInitialize);
    // Connect configuration.
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedDatabaseMusicPlayed, this, [this]() {
        musicPlayed = xPlayerConfiguration::configuration()->getDatabaseMusicPlayed();
    });
}

xMusicPlayer::~xMusicPlayer() {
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
    // The GStreamer discoverer duration lookup happens in xMusicPlayerLocal.
    auto index = musicPlaylist.indexOf(current);
    if ((index >= 0) && (index < static_cast<qsizetype>(musicPlaylistEntries.size()))) {
        // Retrieve info for the currently played track and emit the information.
        auto [artist, album, entryObject] = musicPlaylistEntries[index];

        emit currentTrack(index, artist, album, entryObject->getTrackName(), entryObject->getBitrate(),
                          entryObject->getSampleRate(), entryObject->getBitsPerSample(), {});

        // Reset played as we have a new track.
        resetPlayed();

        // Update current index.
        musicCurrentIndex = index;
    }
}

void xMusicPlayer::aboutToFinish() {
    // The base implementation is empty; the local pipeline handles about-to-finish in
    // xMusicPlayerLocal via its own callback.
}


void xMusicPlayer::resetPlayed() {
    musicCurrentPosition = 0;
    musicCurrentPlayed = 0;
    musicCurrentDuration = -1;
    musicPlayedRecorded = false;
    musicPlayedIndex = -1;
}



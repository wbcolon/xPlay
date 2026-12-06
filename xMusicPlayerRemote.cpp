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
#include "xMusicPlayerRemote.h"
#include "xMusicLibrary.h"
#include "xMusicLibraryTrackEntry.h"
#include "xPlayerBluOSControl.h"
#include "xPlayerDatabase.h"

xMusicPlayerRemote::xMusicPlayerRemote(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent) {
    // Connect status update from BluOS player.
    connect(xPlayerBluOSControls::controls(), &xPlayerBluOSControls::playerStatus, this, &xMusicPlayerRemote::playerStatus);
    connect(xPlayerBluOSControls::controls(), &xPlayerBluOSControls::playerStopped, this, &xMusicPlayerRemote::stop);
}

xMusicPlayerRemote::~xMusicPlayerRemote() {
    // Stop the BluOS player and its status polling timer when switching away
    // from the remote player (e.g. when the proxy installs the local implementation).
    xPlayerBluOSControls::controls()->stop();
}

qsizetype xMusicPlayerRemote::getVolume() const {
    // Remote playback: the volume is provided by the BluOS player.
    return xPlayerBluOSControls::controls()->getVolume();
}

bool xMusicPlayerRemote::isMuted() const {
    return xPlayerBluOSControls::controls()->isMuted();
}

bool xMusicPlayerRemote::isPlaying() const {
    return xPlayerBluOSControls::controls()->state() == "play";
}

bool xMusicPlayerRemote::getShuffleMode() const {
    return useShuffleMode;
}

bool xMusicPlayerRemote::isQueueEmpty() const {
    return musicPlaylistEntries.empty();
}

bool xMusicPlayerRemote::isQueueTracksAllowed() const {
    // For the remote player queueing is not allowed in shuffle mode.
    return (!useShuffleMode);
}

void xMusicPlayerRemote::queueTracks(const QString& artist, const QString& album, const std::vector<xMusicLibraryTrackEntry*>& tracks) {
    musicRemoteAutoNext |= (!musicPlaylistRemote.empty()) &&
            (musicPlaylistRemote.constLast() == musicCurrentRemote) &&
            (musicPlayerState == State::StopState);
    // Add given tracks to the playlist and to the musicPlaylistEntries data structure.
    for (const auto& track : tracks) {
        auto queueEntry = std::make_tuple(artist, album, track);
        musicPlaylistEntries.push_back(queueEntry);
        musicPlaylistRemote.push_back(track->getTrackPath());
    }
}

void xMusicPlayerRemote::finishedQueueTracks(bool autoPlay) {
    auto queue = xPlayerBluOSControls::controls()->queue();
    // Do we autoplay.
    autoPlay = autoPlay && ((queue.empty()) && (musicPlayerState == State::StopState));
    // Add tracks to queue.
    for (auto i = queue.size(); i < musicPlaylistRemote.size(); ++i) {
        xPlayerBluOSControls::controls()->addQueue(musicPlaylistRemote[i]);
    }
    // Play if autoplay is enabled.
    if (musicRemoteAutoNext) {
        emit currentState(musicPlayerState = xMusicPlayer::PlayingState);
        xPlayerBluOSControls::controls()->next();
        musicRemoteAutoNext = false;
    } else if (autoPlay) {
        emit currentState(musicPlayerState = xMusicPlayer::PlayingState);
        xPlayerBluOSControls::controls()->play();
    }
    // Allow shuffle mode to be enabled.
    emit allowShuffleMode(true);
}

void xMusicPlayerRemote::moveQueueTracks(qsizetype fromIndex, qsizetype toIndex) {
    if (useShuffleMode) {
        return;
    }
    if (fromIndex == toIndex) {
        return;
    }
    qDebug() << "xMusicPlayerRemote::moveQueueTracks: from " << fromIndex << " to " << toIndex;
    // Move the elements in our list.
    if (fromIndex < toIndex) {
        for (auto index = fromIndex+1; index < toIndex; ++index) {
            std::swap(musicPlaylistEntries[index-1], musicPlaylistEntries[index]);
        }
        // Adjust toIndex since element removed changes to toIndex position.
        musicPlaylistRemote.move(fromIndex, toIndex-1);
    } else {
        for (auto index = fromIndex; index > toIndex; --index) {
            std::swap(musicPlaylistEntries[index], musicPlaylistEntries[index-1]);
        }
        musicPlaylistRemote.move(fromIndex, toIndex);
    }
    // Update playlist.
    if ((fromIndex >= musicCurrentIndex) || (toIndex >= musicCurrentIndex)) {
        // No action needed for the BluOS player, it will just continue playing.
    }
    // Update queue list.
    auto entryObject = std::get<2>(musicPlaylistEntries[musicCurrentIndex]);
    emit currentTrack(musicCurrentIndex, entryObject->getArtistName(), entryObject->getAlbumName(), entryObject->getTrackName(),
                      entryObject->getBitrate(), entryObject->getSampleRate(), entryObject->getBitsPerSample(), {});
}

void xMusicPlayerRemote::dequeueTrack(qsizetype index) {
    // We do not allow deque tracks if in shuffle mode.
    if (useShuffleMode) {
        return;
    }
    // Remove the selected track from the remote playlist and entries.
    musicPlaylistRemote.removeAt(index);
    musicPlaylistEntries.erase(musicPlaylistEntries.begin()+index);
    xPlayerBluOSControls::controls()->removeQueue(index);
}

void xMusicPlayerRemote::clearQueue() {
    // Stop the music player and clear its state.
    emit currentState(musicPlayerState = State::StopState);
    xPlayerBluOSControls::controls()->clearQueue();
    xPlayerBluOSControls::controls()->stop();
    emit allowShuffleMode(false);
    // Remove entries from the playlists.
    musicPlaylistEntries.clear();
    musicPlaylistRemote.clear();
    musicCurrentRemote.clear();
    // Reset played.
    resetPlayed();
    // Reset current and next index.
    musicCurrentIndex = -1;
    musicNextIndex = -1;
}

void xMusicPlayerRemote::loadQueueFromPlaylist(const QString& name) {
    // Load the playlist from the database.
    auto playlistEntries = xPlayerDatabase::database()->getMusicPlaylist(name);
    clearQueue();
    // Add given tracks to the playlist and to the musicPlaylistEntries data structure.
    for (auto entry = playlistEntries.begin(); entry != playlistEntries.end(); ++entry) {
        // Split up tuple
        const auto& [entryArtist, entryAlbum, entryTrackName] = *entry;
        auto entryObject = musicLibrary->getTrackEntry(entryArtist, entryAlbum, entryTrackName);
        if (entryObject == nullptr) {
            // Remove invalid entries from the list.
            playlistEntries.erase(entry);
            continue;
        }
        musicPlaylistEntries.emplace_back(entryArtist, entryAlbum, entryObject);
        musicPlaylistRemote.push_back(entryObject->getTrackPath());
    }
    emit playlist(playlistEntries);
    finishedQueueTracks(false);
}

void xMusicPlayerRemote::saveQueueToPlaylist(const QString& name) {
    // Store the current queue to the database.
    // First convert to database format.
    std::vector<std::tuple<QString,QString,QString>> databasePlaylistEntries;
    for (const auto& [artist, album, trackEntry] : musicPlaylistEntries) {
        databasePlaylistEntries.emplace_back(artist, album, trackEntry->getTrackName());
    }
    auto saved = xPlayerDatabase::database()->updateMusicPlaylist(name, databasePlaylistEntries);
    emit playlistState(name, saved);
}

void xMusicPlayerRemote::loadQueueFromTag(const QString& tag, bool extend) {
    // Load the playlist from the database.
    auto taggedEntries = xPlayerDatabase::database()->getAllForTag(tag);
    if (!extend) {
        clearQueue();
    }
    // Add given tracks to the playlist and to the musicPlaylistEntries data structure.
    for (auto entry = taggedEntries.begin(); entry != taggedEntries.end(); ++entry) {
        // Split up tuple
        const auto& [entryArtist, entryAlbum, entryTrackName] = *entry;
        auto entryObject = musicLibrary->getTrackEntry(entryArtist, entryAlbum, entryTrackName);
        if (entryObject == nullptr) {
            // Remove invalid entries from the list.
            taggedEntries.erase(entry);
            continue;
        }
        if ((extend) && (std::find_if(musicPlaylistEntries.begin(), musicPlaylistEntries.end(),
                                      [entryObject](const std::tuple<QString,QString,xMusicLibraryTrackEntry*>& entry) {
                                          return (std::get<2>(entry) == entryObject);
                                      }) != musicPlaylistEntries.end())) {
            continue;
        }
        musicPlaylistEntries.emplace_back(entryArtist, entryAlbum, entryObject);
        musicPlaylistRemote.push_back(entryObject->getTrackPath());
    }
    // Update tagged entries if we extend.
    if (extend) {
        taggedEntries.clear();
        for (const auto& entry : musicPlaylistEntries) {
            auto entryObject = std::get<2>(entry);
            taggedEntries.emplace_back(entryObject->getArtistName(),
                                                       entryObject->getAlbumName(),
                                                       entryObject->getTrackName());
        }
    }
    emit playlist(taggedEntries);
    finishedQueueTracks(false);
}

void xMusicPlayerRemote::playPause() {
    // Pause if the media player is in playing state, resume play.
    auto state = xPlayerBluOSControls::controls()->state();
    if (state == "play") {
        emit currentState(musicPlayerState = State::PauseState);
        xPlayerBluOSControls::controls()->pause();
    } else {
        emit currentState(musicPlayerState = State::PlayingState);
        xPlayerBluOSControls::controls()->play();
    }
}

void xMusicPlayerRemote::play(qsizetype index) {
    resetPlayed();
    if ((index >= 0) && (index < musicPlaylistRemote.size())) {
        emit currentState(musicPlayerState = State::PlayingState);
        xPlayerBluOSControls::controls()->play(index);
    }
}

void xMusicPlayerRemote::seek(qint64 position) {
    // Update current position.
    musicCurrentPosition = position;
    // Jump to position (in milliseconds) in the current track.
    xPlayerBluOSControls::controls()->seek(position);
    // Seeking will start the BluOS player.
    emit currentState(musicPlayerState = State::PlayingState);
}

void xMusicPlayerRemote::jump(qint64 delta) {
    // Update current position.
    musicCurrentPosition = std::clamp(musicCurrentPosition+delta,static_cast<qint64>(0), musicCurrentDuration);
    // Jump to the current position plus delta (in milliseconds) in the current track.
    xPlayerBluOSControls::controls()->seek(musicCurrentPosition);
    // Seeking will start the BluOS player.
    emit currentState(musicPlayerState = State::PlayingState);
}

void xMusicPlayerRemote::stop() {
    // Stop the media player.
    emit currentState(musicPlayerState = State::StopState);
    xPlayerBluOSControls::controls()->stop();
    // Update current position.
    musicCurrentPosition = 0;
    emit currentTrackPlayed(musicCurrentPosition);
}

void xMusicPlayerRemote::prev() {
    // Reset played. We skip to the previous track.
    resetPlayed();
    xPlayerBluOSControls::controls()->prev();
    emit currentState(musicPlayerState = State::PlayingState);
}

void xMusicPlayerRemote::next() {
    // Reset played. We skip to the next track.
    resetPlayed();
    xPlayerBluOSControls::controls()->next();
}

void xMusicPlayerRemote::setMuted(bool mute) {
    // Mute/Unmute the BluOS player.
    xPlayerBluOSControls::controls()->setMuted(mute);
}

void xMusicPlayerRemote::setShuffleMode(bool shuffle) {
    useShuffleMode = shuffle;
    xPlayerBluOSControls::controls()->setShuffle(useShuffleMode);
}

void xMusicPlayerRemote::setVolume(int vol) {
    vol = qBound(vol, 0, 100);
    xPlayerBluOSControls::controls()->setVolume(vol);
}

void xMusicPlayerRemote::reInitialize() {
    // Remote playback uses the BluOS player: shuffle mode is disabled for the local queue.
    emit allowShuffleMode(false);
    emit currentVolume(xPlayerBluOSControls::controls()->getVolume());
}

void xMusicPlayerRemote::playerStatus(const QString& path, qsizetype index, qint64 position, const QString& quality) {
    // Translate updates from the BluOS player. Index will be incorrect for shuffle mode.
    if (musicPlaylistRemote.value(index) != path) {
        index = musicPlaylistRemote.indexOf(path);
    }
    if ((index >= 0) && (index < static_cast<qsizetype>(musicPlaylistEntries.size()))) {
        if ((musicCurrentRemote != path) || (musicCurrentIndex != index)) {
            // Update currently played remote track.
            musicCurrentRemote = path;
            auto [artist, album, entryObject] = musicPlaylistEntries[index];
            // Reset played. We have a new track.
            resetPlayed();
            musicCurrentDuration = entryObject->getLength();
            emit currentTrackLength(musicCurrentDuration);
            emit currentTrack(index, artist, album, entryObject->getTrackName(), entryObject->getBitrate(),
                              entryObject->getSampleRate(), entryObject->getBitsPerSample(), quality);
            // Update current index.
            musicCurrentIndex = index;
        }
        if (!musicPlayedRecorded) {
            // Update played.
            updatePlayed(position);
        }
        emit currentTrackPlayed(position);
    }
}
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
#include "xPlayerBluOSControl.h"

xMusicPlayerRemote::xMusicPlayerRemote(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent) {
    // Connect status update from BluOS player.
    connect(xPlayerBluOSControls::controls(), &xPlayerBluOSControls::playerStatus, this,
            static_cast<void (xMusicPlayerRemote::*)(const QString&, qsizetype, qint64, const QString&)>(&xMusicPlayerRemote::playerStatus));
    connect(xPlayerBluOSControls::controls(), &xPlayerBluOSControls::playerStopped, this, &xMusicPlayer::stop);
}

xMusicPlayerRemote::~xMusicPlayerRemote() {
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
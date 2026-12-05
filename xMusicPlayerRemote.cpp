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

xMusicPlayerRemote::xMusicPlayerRemote(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent) {
}

xMusicPlayerRemote::~xMusicPlayerRemote() {
}

qsizetype xMusicPlayerRemote::getVolume() const {
    // TODO: implement the remote volume handling.
    return xMusicPlayer::getVolume();
}

bool xMusicPlayerRemote::isMuted() const {
    // TODO: implement the remote mute state handling.
    return xMusicPlayer::isMuted();
}

bool xMusicPlayerRemote::isPlaying() const {
    // TODO: implement the remote playing state handling.
    return xMusicPlayer::isPlaying();
}

bool xMusicPlayerRemote::getShuffleMode() const {
    // TODO: implement the remote shuffle mode handling.
    return xMusicPlayer::getShuffleMode();
}

bool xMusicPlayerRemote::isQueueEmpty() const {
    // TODO: implement the remote queue state handling.
    return xMusicPlayer::isQueueEmpty();
}

bool xMusicPlayerRemote::isQueueTracksAllowed() const {
    // TODO: implement the remote queue tracks allowed handling.
    return xMusicPlayer::isQueueTracksAllowed();
}
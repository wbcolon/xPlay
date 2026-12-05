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
#include "xMusicPlayerLocal.h"
#include "xMusicLibrary.h"

xMusicPlayerLocal::xMusicPlayerLocal(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent) {
}

xMusicPlayerLocal::~xMusicPlayerLocal() {
}

qsizetype xMusicPlayerLocal::getVolume() const {
    // TODO: implement the local volume handling.
    return xMusicPlayer::getVolume();
}

bool xMusicPlayerLocal::isMuted() const {
    // TODO: implement the local mute state handling.
    return xMusicPlayer::isMuted();
}

bool xMusicPlayerLocal::isPlaying() const {
    // TODO: implement the local playing state handling.
    return xMusicPlayer::isPlaying();
}

bool xMusicPlayerLocal::getShuffleMode() const {
    // TODO: implement the local shuffle mode handling.
    return xMusicPlayer::getShuffleMode();
}

bool xMusicPlayerLocal::isQueueEmpty() const {
    // TODO: implement the local queue state handling.
    return xMusicPlayer::isQueueEmpty();
}

bool xMusicPlayerLocal::isQueueTracksAllowed() const {
    // TODO: implement the local queue tracks allowed handling.
    return xMusicPlayer::isQueueTracksAllowed();
}
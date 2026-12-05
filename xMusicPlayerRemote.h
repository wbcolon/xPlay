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
#ifndef __XMUSICPLAYERREMOTE_H__
#define __XMUSICPLAYERREMOTE_H__

#include "xMusicPlayer.h"

class xMusicPlayerRemote: public xMusicPlayer {
    Q_OBJECT

public:
    explicit xMusicPlayerRemote(xMusicLibrary* library, QObject* parent = nullptr);
    ~xMusicPlayerRemote() override;
    /**
     * Return the volume for the music player
     *
     * @return integer value in between 0 and 100.
     */
    [[nodiscard]] qsizetype getVolume() const override;
    /**
     * Return the mute state for the music player
     *
     * @return true if the music player is muted, false otherwise.
     */
    [[nodiscard]] bool isMuted() const override;
    /**
     * Return the playing state for the music player.
     *
     * @return true if the music player is currently playing a track, false otherwise.
     */
    [[nodiscard]] bool isPlaying() const override;
    /**
     * Return the shuffle mode for the music player
     *
     * @return true if the shuffle mode is enabled.
     */
    [[nodiscard]] bool getShuffleMode() const override;
    /**
     * Return the state of the queue.
     *
     * @return true if the queue is empty, false otherwise.
     */
    [[nodiscard]] bool isQueueEmpty() const override;
    /**
     * Return if it is allowed to queue tracks.
     *
     * @return true if it is allowed queueing tracks, false if no tracks should be queued.
     */
    [[nodiscard]] bool isQueueTracksAllowed() const override;

protected slots:
    /**
     * Handle the status of the BluOS player.
     *
     * @param path the path of the currently played track.
     * @param index the index in the playlist.
     * @param position the currently play portion of the song in ms.
     * @param quality the quality of track as string.
     */
    void playerStatus(const QString& path, qsizetype index, qint64 position, const QString& quality) override;
};

#endif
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
#ifndef __XMUSICPLAYERLOCAL_H__
#define __XMUSICPLAYERLOCAL_H__

#include "xMusicPlayer.h"

#include <gst/gst.h>
#include <gst/pbutils/pbutils.h>

class xMusicPlayerLocal: public xMusicPlayer {
    Q_OBJECT

public:
    explicit xMusicPlayerLocal(xMusicLibrary* library, QObject* parent = nullptr);
    ~xMusicPlayerLocal() override;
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

public slots:
    /**
     * Append the given tracks to the current playlist.
     *
     * Each of the tracks will be added to the playlist as a file.
     * In addition, the information is cached in the musicPlaylistEntries data structure
     * to allow for GUI updates of the player widget.
     *
     * @param artist the artist name for all queued tracks.
     * @param album the album name for all queued tracks.
     * @param tracks vector of music file objects.
     */
    void queueTracks(const QString& artist, const QString& album, const std::vector<xMusicLibraryTrackEntry*>& tracks) override;
    /**
     * Indicate the end of queueing tracks and hand over to the actual player.
     *
     * Called after the one or more queueTracks. The permutation for shuffle mode is computed,
     * and the state of autoplay is determined and acted on.
     */
    void finishedQueueTracks(bool autoPlay) override;
    /**
     * Move the queue track after the drag-drop action.
     *
     * @param fromIndex start the index of the queued track that is moved.
     * @param toIndex destination index the queued track is inserted before.
     */
    void moveQueueTracks(qsizetype fromIndex, qsizetype toIndex) override;
    /**
     * Remove the track from the queue.
     *
     * @param index the position of the track in the queue.
     */
    void dequeueTrack(qsizetype index) override;
    /**
     * Clear the playlist and stop the player.
     */
    void clearQueue() override;
    /**
     * Play or pause depending on the current media player state.
     */
    void playPause() override;
    /**
     * Play a given entry of the current playlist.
     *
     * @param index the position of the track in the playlist.
     */
    void play(qsizetype index) override;
    /**
     * Move to the given position in the current track.
     *
     * @param position the position given in millisecond.
     */
    void seek(qint64 position) override;
    /**
     * Jump relative to the actual position in the current track.
     *
     * @param delta the delta to the current position in milliseconds.
     */
    void jump(qint64 delta) override;
    /**
     * Stop the media player.
     */
    void stop() override;
    /**
     * Jump to the previous track in the playlist.
     */
    void prev() override;
    /**
     * Jump to the next track in the playlist.
     */
    void next() override;
    /**
     * Set the mute mode.
     *
     * @param mute enable mute if true, disable otherwise.
     */
    void setMuted(bool mute) override;
    /**
     * Set the shuffle mode.
     *
     * @param shuffle enabled shuffle mode if true disable otherwise.
     */
    void setShuffleMode(bool shuffle) override;
    /**
     * Set the volume
     *
     * @param vol integer value between 0 (silence) and 100 (full volume)
     */
    void setVolume(int vol) override;

protected slots:
    /**
     * Handle the status of the BluOS player.
     *
     * BluOS status updates are not applicable for local playback.
     *
     * @param path the path of the currently played track.
     * @param index the index in the playlist.
     * @param position the currently play portion of the song in ms.
     * @param quality the quality of track as string.
     */
    void playerStatus(const QString& path, qsizetype index, qint64 position, const QString& quality) override;
    /**
     * Possibly reinitialize the music player when we switch music libraries.
     */
    void reInitialize() override;
    /**
     * Update the player widget for the track the given source belongs to.
     *
     * Called when the stream for a new track starts. Determines the duration of the track
     * using the GStreamer discoverer and resets the played indicators.
     *
     * @param current the URL of the track the player switched to.
     */
    void currentTrackSource(const QUrl& current) override;
    /**
     * Update the amount played for the currently played track.
     *
     * Records the track in the database as soon as enough of it has been played.
     *
     * @param pos the current position within the track in milliseconds.
     */
    void updatePlayed(qint64 pos) override;
    /**
     * Record the queued track at the given index as played in the database.
     *
     * @param index the position of the track in the queue.
     */
    void updateDatabase(qsizetype index) override;
    /**
     * Hand the URL of the next track to the player for gapless playback.
     *
     * Triggered by the "about-to-finish" signal of the GStreamer pipeline. The next URL is
     * only handed over if the sample rate and the bits per sample do not change.
     */
    void aboutToFinish();

protected:
    /**
     * Add the given track to the local queue data structures.
     *
     * Called by the shared queue loading functions in xMusicPlayer for every resolved track.
     *
     * @param artist the artist name for the track.
     * @param album the album name for the track.
     * @param trackEntry the track entry to add to the queue.
     * @return true if the track was added to the queue, false otherwise.
     */
    bool addTrackToQueue(const QString& artist, const QString& album, xMusicLibraryTrackEntry* trackEntry) override;
    /**
     * Reset played indicator variables.
     */
    void resetPlayed() override;
    /**
     * Compute a permutation for 0...elements-1. Allow for a fixed starting index.
     *
     * @param elements the number of elements for the permutation.
     * @param startIndex the fixed starting index if >= 0.
     * @return a vector containing a random permutation of 0...elements-1.
     */
    static QVector<qsizetype> computePermutation(qsizetype elements, qsizetype startIndex);
    /**
     * Extend a given permutation by keeping the initial permutation to extendIndex.
     *
     * @param permutation The current permutation used. Contains extendIndex.
     * @param elements the new number of elements for the permutation.
     * @param extendIndex the index up to the permutation is used in the extended permutation.
     * @return a vector containing an extended random permutation of 0...elements-1.
     */
    static QVector<qsizetype> extendPermutation(const QVector<qsizetype>& permutation, qsizetype elements, qsizetype extendIndex);
    /**
     * Callback function triggered when the "about-to-finish" signal is emitted by a GStreamer element.
     *
     * @param user_data A pointer to user-defined data, expected to be an instance of xMusicPlayerLocal.
     */
    static void gst_AboutToFinishCallback(GstElement*, gpointer user_data);
    /**
     * Callback function invoked by GStreamer for handling various bus messages.
     *
     * @param bus The GStreamer bus that delivered the message.
     * @param msg The GStreamer message being processed.
     * @param userData A pointer to user-defined data, expected to be a pointer
     *                 to the xMusicPlayerLocal instance.
     * @return gboolean Returns TRUE to indicate successful processing of the message.
     */
    static gboolean gst_BusWatchCallback(GstBus*, GstMessage*, gpointer userData);
    /**
     * Callback function invoked by the GStreamer pad probe for every audio buffer
     * that is handed to the audio sink.
     *
     * @param pad the pad the probe is attached to.
     * @param info the probe info carrying the audio buffer.
     * @param user_data a pointer to the xMusicPlayerLocal instance.
     * @return GST_PAD_PROBE_OK to let the buffer continue to the sink.
     */
    static GstPadProbeReturn gst_AudioBufferProbeCallback(GstPad*, GstPadProbeInfo*, gpointer user_data);

    // Local-only members, moved from the base class during the cleanup iteration.
    GstElement* musicPlayer;
    GstDiscoverer* musicDiscoverer;
    QTimer* musicTimer;
    GstPad* audioTapPad;
};

#endif

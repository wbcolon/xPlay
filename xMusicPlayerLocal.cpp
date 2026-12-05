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
#include "xMusicPlayer.h"
#include "xPlayerPulseAudioControls.h"
#include "xPlayerUI.h"

#include <gst/gst.h>
#include <gst/pbutils/pbutils.h>
#include <QTimer>

xMusicPlayerLocal::xMusicPlayerLocal(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent) {
    // Set up the GStreamer media player.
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
}

xMusicPlayerLocal::~xMusicPlayerLocal() {
    if (musicPlayer) {
        gst_element_set_state(musicPlayer, GST_STATE_NULL);
        gst_object_unref(musicPlayer);
    }
    if (musicDiscoverer) {
        g_object_unref(musicDiscoverer);
    }
}

qsizetype xMusicPlayerLocal::getVolume() const {
    // Local playback: the volume is provided by the PulseAudio sink.
    return xPlayerPulseAudioControls::controls()->getVolume();
}

bool xMusicPlayerLocal::isMuted() const {
    // The stream is muted. Use stream state to check.
    gboolean mute;
    g_object_get(musicPlayer, "mute", &mute, NULL);
    return mute;
}

bool xMusicPlayerLocal::isPlaying() const {
    return musicPlayerState == State::PlayingState;
}

bool xMusicPlayerLocal::getShuffleMode() const {
    return useShuffleMode;
}

bool xMusicPlayerLocal::isQueueEmpty() const {
    return musicPlaylistEntries.empty();
}

bool xMusicPlayerLocal::isQueueTracksAllowed() const {
    // For the local player queueing is always allowed, even in shuffle mode.
    return true;
}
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

#include <QtTest>

class xMusicPlayerLocal;
class xMusicLibrary;

/**
 * Test the audio tap of the local music player.
 *
 * The tap attaches a GStreamer pad probe to the audio sink and signals the
 * decoded samples. The test verifies that samples are delivered while a track
 * is played and that the player shuts down cleanly afterwards.
 */
class test_xMusicPlayerLocalTap:public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void testTapDeliversSamples();
    void testVisualizationProcessesSamples();
};
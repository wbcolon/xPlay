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

#include "test_xMusicPlayerLocalTap.h"
#include "xMusicPlayerLocal.h"
#include "xPlayerVisualizationWidget.h"
#include "xMusicLibrary.h"
#include "xMusicLibraryArtistEntry.h"
#include "xMusicLibraryAlbumEntry.h"
#include "xMusicLibraryTrackEntry.h"
#include "xPlayerConfiguration.h"

#include <QtTest/QSignalSpy>

void test_xMusicPlayerLocalTap::initTestCase() {
    // Load extensions.
    xPlayerConfiguration::configuration()->updatedConfiguration();
}

void test_xMusicPlayerLocalTap::init() {
}

void test_xMusicPlayerLocalTap::cleanup() {
}

void test_xMusicPlayerLocalTap::testTapDeliversSamples() {
    // The files in the checked-in test library are 0 byte placeholders, so a
    // temporary library with a real copy of a test file is created. The tests
    // run from the 'tests' directory, so the relative input path is used.
    QTemporaryDir libraryDir;
    QVERIFY(libraryDir.isValid());
    QVERIFY(QDir::current().mkpath(libraryDir.path() + "/testartist/testalbum"));
    // The copy must succeed for the test to be meaningful.
    QVERIFY(QFile::copy("../tests/input/test_file.flac",
                        libraryDir.path() + "/testartist/testalbum/01 testtrack.flac"));

    xMusicLibrary library;
    library.setUrl(QUrl::fromLocalFile(QDir::current().absoluteFilePath(libraryDir.path())));

    // Wait for the scanning thread to report the artists.
    QSignalSpy artistsSpy(&library, &xMusicLibrary::scannedArtists);
    QVERIFY(artistsSpy.wait(10000));
    QVERIFY(artistsSpy.count() == 1);
    auto artists = qvariant_cast<std::vector<xMusicLibraryArtistEntry*>>(artistsSpy.at(0).at(0));
    QVERIFY(!artists.empty());

    xMusicPlayerLocal player(&library);

    QSignalSpy spy(&player, &xMusicPlayerLocal::audioSamples);
    QVERIFY(spy.isValid());

    // Queue the tracks of the first artist's first album and play them.
    auto albums = artists.front()->getAlbums();
    QVERIFY(!albums.empty());
    auto tracks = albums.front()->getTracks();
    QVERIFY(!tracks.empty());
    player.queueTracks(artists.front()->getArtistName(), albums.front()->getAlbumName(), tracks);
    player.play(0);

    // Wait until the tap probe delivered at least one sample block.
    QVERIFY(spy.wait(10000));
    QVERIFY(spy.count() > 0);

    player.stop();
}

void test_xMusicPlayerLocalTap::testVisualizationProcessesSamples() {
    // Build a temporary library with a real copy of a test file. The checked-in
    // test library files are 0 byte placeholders.
    QTemporaryDir libraryDir;
    QVERIFY(libraryDir.isValid());
    QVERIFY(QDir::current().mkpath(libraryDir.path() + "/testartist/testalbum"));
    QVERIFY(QFile::copy("../tests/input/test_file.flac",
                        libraryDir.path() + "/testartist/testalbum/01 testtrack.flac"));

    xMusicLibrary library;
    library.setUrl(QUrl::fromLocalFile(QDir::current().absoluteFilePath(libraryDir.path())));

    // Wait for the scanning thread to report the artists.
    QSignalSpy artistsSpy(&library, &xMusicLibrary::scannedArtists);
    QVERIFY(artistsSpy.wait(10000));
    QVERIFY(artistsSpy.count() == 1);
    auto artists = qvariant_cast<std::vector<xMusicLibraryArtistEntry*>>(artistsSpy.at(0).at(0));
    QVERIFY(!artists.empty());

    xMusicPlayerLocal player(&library);

    // Create the visualization widget and wire it up exactly like the music
    // widget does: tap samples -> widget, and show the widget while playing.
    xPlayerVisualizationWidget widget;
    widget.resize(640, 480);
    widget.show();
    connect(&player, &xMusicPlayerLocal::audioSamples, &widget,
            &xPlayerVisualizationWidget::visualizationInterleaved);
    connect(&player, &xMusicPlayerLocal::currentState, [&](xMusicPlayerLocal::State state) {
        widget.setVisible(state == xMusicPlayerLocal::State::PlayingState);
    });

    // Verify the widget initialized projectM and received at least one sample
    // block. firstSamplesReceived is emitted once the widget processed samples.
    QSignalSpy samplesSpy(&widget, &xPlayerVisualizationWidget::firstSamplesReceived);
    QVERIFY(samplesSpy.isValid());

    auto albums = artists.front()->getAlbums();
    QVERIFY(!albums.empty());
    auto tracks = albums.front()->getTracks();
    QVERIFY(!tracks.empty());
    player.queueTracks(artists.front()->getArtistName(), albums.front()->getAlbumName(), tracks);
    player.play(0);

    // The widget must process at least one sample block without crashing.
    QVERIFY(samplesSpy.wait(10000));
    QVERIFY(samplesSpy.count() > 0);

    // Let the widget render a few frames before stopping.
    QTest::qWait(200);

    player.stop();
}
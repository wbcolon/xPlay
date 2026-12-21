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

#include "test_xMusicLibraryEntry.h"

#include "xMusicLibraryArtistEntry.h"
#include "xMusicLibraryAlbumEntry.h"

#include <filesystem>

#include <QFile>
#include <QTemporaryDir>

void test_xMusicLibraryEntry::testSimpleAccessFunctions() {
    xMusicLibraryAlbumEntry albumEntry("album", QUrl(), nullptr);
    QVERIFY(albumEntry.getAlbumName() == QString("album"));
}

void test_xMusicLibraryEntry::testAccessFunctions() {
    xMusicLibraryArtistEntry artistEntry("ac-dc", QUrl::fromLocalFile("../tests/input/musiclibrary/ac-dc"), nullptr);
    xMusicLibraryAlbumEntry albumEntry("back in black [hd]", QUrl::fromLocalFile("../tests/input/musiclibrary/ac-dc/back in black [hd]"), &artistEntry);
    QVERIFY(artistEntry.getArtistName() == QString("ac-dc"));
    QVERIFY(artistEntry.getUrl() == QUrl::fromLocalFile("../tests/input/musiclibrary/ac-dc"));
    QVERIFY(albumEntry.getArtistName() == QString("ac-dc"));
    QVERIFY(albumEntry.getAlbumName() == QString("back in black [hd]"));
    QVERIFY(albumEntry.getUrl() == QUrl::fromLocalFile("../tests/input/musiclibrary/ac-dc/back in black [hd]"));
    QVERIFY(albumEntry.getLastWritten() >= artistEntry.getLastWritten());
    QVERIFY(artistEntry < albumEntry);
}

void test_xMusicLibraryEntry::testRenameRejectsExistingDestination() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const auto oldPath = tempDir.filePath("old");
    const auto newPath = tempDir.filePath("new");
    auto writeFile = [](const QString& path, const QByteArray& contents) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && (file.write(contents) == contents.size());
    };
    auto readFile = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QVERIFY(writeFile(oldPath, "old"));
    QVERIFY(writeFile(newPath, "new"));

    xMusicLibraryArtistEntry artistEntry("artist", QUrl::fromLocalFile(tempDir.path()), nullptr);
    xMusicLibraryAlbumEntry albumEntry("old", QUrl::fromLocalFile(oldPath), &artistEntry);
    QVERIFY(!albumEntry.rename("new"));
    QCOMPARE(albumEntry.getName(), QString("old"));
    QCOMPARE(readFile(oldPath), QByteArray("old"));
    QCOMPARE(readFile(newPath), QByteArray("new"));
}


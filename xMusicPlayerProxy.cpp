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
#include "xMusicPlayerProxy.h"
#include "xMusicLibrary.h"
#include "xMusicPlayerLocal.h"
#include "xMusicPlayerRemote.h"
#include "xPlayerConfiguration.h"

xMusicPlayerProxy::xMusicPlayerProxy(xMusicLibrary* library, QObject* parent):
        xMusicPlayer(library, parent),
        musicPlayerImpl(nullptr) {
    // The proxy itself must not create a GStreamer pipeline. Prevent the base setup by
    // installing no implementation; all functionality is forwarded to the current
    // implementation object.
    // Default implementation is the local player; the implementation is updated when the
    // BluOS usage changes (updatedUseMusicLibraryBluOS / updatedMusicLibraryBluOS).
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedUseMusicLibraryBluOS, this, [this]() {
        setImplementation(nullptr);
    });
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedMusicLibraryBluOS, this, [this]() {
        setImplementation(nullptr);
    });
    // Install the initial implementation.
    setImplementation(nullptr);
}

xMusicPlayerProxy::~xMusicPlayerProxy() {
    if (musicPlayerImpl) {
        musicPlayerImpl->deleteLater();
    }
}

void xMusicPlayerProxy::setImplementation(xMusicPlayer* impl) {
    Q_UNUSED(impl);
    // Determine the implementation from the configuration.
    auto useBluOS = xPlayerConfiguration::configuration()->useMusicLibraryBluOS();
    xMusicPlayer* newImpl = useBluOS ? static_cast<xMusicPlayer*>(new xMusicPlayerRemote(musicLibrary, this))
                                      : static_cast<xMusicPlayer*>(new xMusicPlayerLocal(musicLibrary, this));
    // Forward the signals of the old implementation.
    if (musicPlayerImpl) {
        newImpl->disconnect(this);
        musicPlayerImpl->deleteLater();
    }
    musicPlayerImpl = newImpl;
    // Forward the state updates of the implementation to the proxy.
    connect(musicPlayerImpl, &xMusicPlayer::currentTrack, this, &xMusicPlayer::currentTrack);
    connect(musicPlayerImpl, &xMusicPlayer::updatePlayedTrack, this, &xMusicPlayer::updatePlayedTrack);
    connect(musicPlayerImpl, &xMusicPlayer::currentTrackPlayed, this, &xMusicPlayer::currentTrackPlayed);
    connect(musicPlayerImpl, &xMusicPlayer::currentTrackLength, this, &xMusicPlayer::currentTrackLength);
    connect(musicPlayerImpl, &xMusicPlayer::currentVolume, this, &xMusicPlayer::currentVolume);
    connect(musicPlayerImpl, &xMusicPlayer::currentState, this, &xMusicPlayer::currentState);
    connect(musicPlayerImpl, &xMusicPlayer::allowShuffleMode, this, &xMusicPlayer::allowShuffleMode);
    connect(musicPlayerImpl, &xMusicPlayer::playlist, this, &xMusicPlayer::playlist);
    connect(musicPlayerImpl, &xMusicPlayer::playlistState, this, &xMusicPlayer::playlistState);
}

qsizetype xMusicPlayerProxy::getVolume() const {
    return musicPlayerImpl->getVolume();
}

bool xMusicPlayerProxy::isMuted() const {
    return musicPlayerImpl->isMuted();
}

bool xMusicPlayerProxy::isPlaying() const {
    return musicPlayerImpl->isPlaying();
}

bool xMusicPlayerProxy::getShuffleMode() const {
    return musicPlayerImpl->getShuffleMode();
}

bool xMusicPlayerProxy::isQueueEmpty() const {
    return musicPlayerImpl->isQueueEmpty();
}

bool xMusicPlayerProxy::isQueueTracksAllowed() const {
    return musicPlayerImpl->isQueueTracksAllowed();
}

void xMusicPlayerProxy::queueTracks(const QString& artist, const QString& album, const std::vector<xMusicLibraryTrackEntry*>& tracks) {
    musicPlayerImpl->queueTracks(artist, album, tracks);
}

void xMusicPlayerProxy::finishedQueueTracks(bool autoPlay) {
    musicPlayerImpl->finishedQueueTracks(autoPlay);
}

void xMusicPlayerProxy::moveQueueTracks(qsizetype fromIndex, qsizetype toIndex) {
    musicPlayerImpl->moveQueueTracks(fromIndex, toIndex);
}

void xMusicPlayerProxy::dequeueTrack(qsizetype index) {
    musicPlayerImpl->dequeueTrack(index);
}

void xMusicPlayerProxy::clearQueue() {
    musicPlayerImpl->clearQueue();
}

void xMusicPlayerProxy::loadQueueFromPlaylist(const QString& name) {
    musicPlayerImpl->loadQueueFromPlaylist(name);
}

void xMusicPlayerProxy::saveQueueToPlaylist(const QString& name) {
    musicPlayerImpl->saveQueueToPlaylist(name);
}

void xMusicPlayerProxy::loadQueueFromTag(const QString& tag, bool extend) {
    musicPlayerImpl->loadQueueFromTag(tag, extend);
}

void xMusicPlayerProxy::playPause() {
    musicPlayerImpl->playPause();
}

void xMusicPlayerProxy::play(qsizetype index) {
    musicPlayerImpl->play(index);
}

void xMusicPlayerProxy::seek(qint64 position) {
    musicPlayerImpl->seek(position);
}

void xMusicPlayerProxy::jump(qint64 delta) {
    musicPlayerImpl->jump(delta);
}

void xMusicPlayerProxy::stop() {
    musicPlayerImpl->stop();
}

void xMusicPlayerProxy::prev() {
    musicPlayerImpl->prev();
}

void xMusicPlayerProxy::next() {
    musicPlayerImpl->next();
}

void xMusicPlayerProxy::setMuted(bool mute) {
    musicPlayerImpl->setMuted(mute);
}

void xMusicPlayerProxy::setShuffleMode(bool shuffle) {
    musicPlayerImpl->setShuffleMode(shuffle);
}

void xMusicPlayerProxy::setVolume(int vol) {
    musicPlayerImpl->setVolume(vol);
}

void xMusicPlayerProxy::playerStatus(const QString& path, qsizetype index, qint64 position, const QString& quality) {
    musicPlayerImpl->playerStatus(path, index, position, quality);
}

void xMusicPlayerProxy::reInitialize() {
    musicPlayerImpl->reInitialize();
}

void xMusicPlayerProxy::currentTrackSource(const QUrl& current) {
    musicPlayerImpl->currentTrackSource(current);
}

void xMusicPlayerProxy::updatePlayed(qint64 pos) {
    musicPlayerImpl->updatePlayed(pos);
}

void xMusicPlayerProxy::updateDatabase(qsizetype index) {
    musicPlayerImpl->updateDatabase(index);
}

void xMusicPlayerProxy::aboutToFinish() {
    musicPlayerImpl->aboutToFinish();
}

void xMusicPlayerProxy::resetPlayed() {
    musicPlayerImpl->resetPlayed();
}
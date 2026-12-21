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

#include "xPlayerMovieWidget.h"
#include "xPlayerVolumeWidget.h"
#include "xPlayerPulseAudioControls.h"
#include "xPlayerUI.h"
#include "xPlayerConfiguration.h"

#include <QGroupBox>
#include <QComboBox>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QMenu>
#include <QPushButton>
#include <QActionGroup>
#include <QApplication>

xPlayerMovieWidget::xPlayerMovieWidget(xMoviePlayer* player, QWidget *parent, Qt::WindowFlags flags):
        QWidget(parent, flags),
        moviePlayer(player),
        moviePlayerState(xMoviePlayer::StopState) {

    // Slider widget for showing movie length and played time.
    sliderWidget = new xPlayerSliderWidget(this);
    sliderWidget->useHourScale(true);
    // Name of the movie (filename).
    movieLabel = new QLabel(this);
    movieLabel->setAlignment(Qt::AlignCenter);
    movieLabel->setWordWrap(true);
    movieLabel->setStyleSheet("font-weight: bold");
    // Control Tab
    auto controlTab = new QTabWidget(this);
    auto controlTabPlayer = new QWidget(this);
    controlTabRotel = new xPlayerRotelWidget(this);
    controlTab->setTabPosition(QTabWidget::West);
    controlTab->addTab(controlTabPlayer, "xPlay");
    controlTab->addTab(controlTabRotel, "Rotel");
    controlTab->setTabEnabled(1, xPlayerConfiguration::configuration()->rotelWidget());
    // Create control buttons widget.
    controlButtonWidget = new xPlayerControlButtonWidget(xPlayerControlButtonWidget::MoviePlayerMode, controlTabPlayer);
    // Control Box.
    auto controlBox = new QWidget(controlTabPlayer);
    // Chapters.
    chapterLabel = new QLabel(tr("Chapter"), controlBox);
    chapterLabel->setContentsMargins(xPlayerLayout::SmallSpace, 0, 0, 0);
    chapterLabel->setAlignment(Qt::AlignLeft|Qt::AlignBottom);
    // Audio Tracks.
    chapterBox = new QComboBox(controlBox);
    audioChannelBox = new QComboBox(controlBox);
    auto audioChannelLabel = new QLabel(tr("Audio"), controlBox);
    audioChannelLabel->setContentsMargins(xPlayerLayout::SmallSpace, 0, 0, 0);
    audioChannelLabel->setAlignment(Qt::AlignLeft|Qt::AlignBottom);
    // Subtitles.
    subtitleBox = new QComboBox(controlBox);
    subtitleLabel = new QLabel(tr("Subtitle"), controlBox);
    subtitleLabel->setAlignment(Qt::AlignLeft|Qt::AlignBottom);
    subtitleLabel->setContentsMargins(xPlayerLayout::SmallSpace, 0, 0, 0);
    // Video options menu.
    optionsMenuButton = new QPushButton(tr("Options"), controlBox);
    // Zoom and pan dialog for the video adjustments.
    videoAdjustWidget = new xPlayerVideoAdjustWidget(this);
    createOptionsMenu();
    // Control Box Layout.
    auto controlBoxLayout = new xPlayerLayout(controlBox);
    controlBoxLayout->setContentsMargins(xPlayerLayout::LargeSpace, xPlayerLayout::LargeSpace, xPlayerLayout::LargeSpace, 0);
    controlBoxLayout->setSpacing(0);
    controlBoxLayout->addWidget(optionsMenuButton, 1, 0);
    controlBoxLayout->addColumnSpacer(1, xPlayerLayout::SeparatorSpace);
    controlBoxLayout->addWidget(audioChannelLabel, 0, 2, 1, 2);
    controlBoxLayout->addWidget(audioChannelBox, 1, 2, 1, 2);
    controlBoxLayout->addWidget(subtitleLabel, 0, 4, 1, 2);
    controlBoxLayout->addWidget(subtitleBox, 1, 4, 1, 2);
    controlBoxLayout->addColumnSpacer(6, xPlayerLayout::LargeSpace);
    controlBoxLayout->addWidget(chapterLabel, 0, 7, 1, 2);
    controlBoxLayout->addWidget(chapterBox, 1, 7, 1, 2);
    // Volume widget.
    auto volumeWidget = new xPlayerVolumeWidget(controlTabPlayer);
    // Connect the volume knob and track slider to the music player.
    connect(volumeWidget, &xPlayerVolumeWidget::volume, moviePlayer, &xMoviePlayer::setVolume);
    connect(volumeWidget, &xPlayerVolumeWidget::muted, moviePlayer, &xMoviePlayer::setMuted);
    connect(moviePlayer, &xMoviePlayer::currentMoviePlayed, sliderWidget, &xPlayerSliderWidget::setPlayed);
    connect(moviePlayer, &xMoviePlayer::currentMovieLength, sliderWidget, &xPlayerSliderWidget::setLength);
    // Layout
    auto controlLayout = new xPlayerLayout(controlTabPlayer);
    controlLayout->setSpacing(xPlayerLayout::NoSpace);
    controlLayout->addWidget(volumeWidget, 0, 0);
    controlLayout->addColumnSpacer(1, xPlayerLayout::MediumSpace);
    controlLayout->addWidget(controlButtonWidget, 0, 2);
    // Fix sizes of the control tab
    controlTabPlayer->setFixedWidth(controlTabPlayer->sizeHint().width());
    controlTabRotel->setFixedWidth(controlTabPlayer->sizeHint().width());
    controlTab->setFixedWidth(controlTab->sizeHint().width());
    // Layout
    auto movieLayout = new xPlayerLayout(this);
    movieLayout->setSpacing(xPlayerLayout::NoSpace);
    movieLayout->addWidget(movieLabel, 0, 0, 1, 9);
    movieLayout->addWidget(sliderWidget, 1, 0, 1, 9);
    movieLayout->addWidget(controlBox, 2, 0, 2, 9);
    movieLayout->addWidget(controlTab, 0, 10, 4, 1);
    movieLabel->setText("no movie");
    // Connect Rotel amp widget configuration.
    connect(xPlayerConfiguration::configuration(), &xPlayerConfiguration::updatedRotelWidget, [=]() {
        controlTab->setTabEnabled(1, xPlayerConfiguration::configuration()->rotelWidget());
    } );
    // Connect the buttons to player widget and/or to the music player.
    connect(controlButtonWidget, &xPlayerControlButtonWidget::playPausePressed, moviePlayer, &xMoviePlayer::playPause);
    connect(controlButtonWidget, &xPlayerControlButtonWidget::stopPressed, moviePlayer, &xMoviePlayer::stop);
    connect(controlButtonWidget, &xPlayerControlButtonWidget::previousPressed, moviePlayer, &xMoviePlayer::previousChapter);
    connect(controlButtonWidget, &xPlayerControlButtonWidget::nextPressed, moviePlayer, &xMoviePlayer::nextChapter);
    connect(controlButtonWidget, &xPlayerControlButtonWidget::rewindPressed, [=]() {
        moviePlayer->jump(-xPlayer::MovieForwardRewindDelta);
    });
    connect(controlButtonWidget, &xPlayerControlButtonWidget::forwardPressed, [=]() {
        moviePlayer->jump(xPlayer::MovieForwardRewindDelta);
    });
    connect(controlButtonWidget, &xPlayerControlButtonWidget::fullWindowPressed, this, &xPlayerMovieWidget::fullWindowPressed);
    // Connect combo boxes.
    connect(audioChannelBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(selectAudioChannel(int)));
    connect(subtitleBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(selectSubtitle(int)));
    connect(chapterBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(playChapter(int)));
    // Following change in combobox will also trigger a selection of the audio channel, subtitle of chapter.
    // Block or disconnect the corresponding signals before setting and restore them afterward.
    connect(moviePlayer, &xMoviePlayer::currentAudioChannel, [=](int index) {
        const QSignalBlocker blocker(audioChannelBox);
        audioChannelBox->setCurrentIndex(index);
    });
    connect(moviePlayer, &xMoviePlayer::currentSubtitle, [=](int index) {
        disconnect(subtitleBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(selectSubtitle(int)));
        subtitleBox->setCurrentIndex(index);
        connect(subtitleBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(selectSubtitle(int)));
    });
    connect(moviePlayer, &xMoviePlayer::currentChapter, [=](int chapter) {
        // Disconnect the playChapter signal.
        disconnect(chapterBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(playChapter(int)));
        chapterBox->setCurrentIndex(chapter);
        connect(chapterBox, SIGNAL(currentIndexChanged(int)), moviePlayer, SLOT(playChapter(int)));
    });
    // Seek.
    connect(sliderWidget, &xPlayerSliderWidget::seek, moviePlayer, &xMoviePlayer::seek);
    // Movie player volume updates.
    connect(moviePlayer, &xMoviePlayer::currentVolume, volumeWidget, &xPlayerVolumeWidget::setVolume);
    // Setup volume
    volumeWidget->setVolume(moviePlayer->getVolume());
}

void xPlayerMovieWidget::createOptionsMenu() {
    auto optionsMenu = new QMenu(optionsMenuButton);
    // Autoplay next.
    auto optionsAutoplayNext = new QAction(tr("Autoplay Next"), optionsMenu);
    optionsAutoplayNext->setCheckable(true);
    optionsAutoplayNext->setChecked(false);
    connect(optionsAutoplayNext, &QAction::triggered, this, &xPlayerMovieWidget::autoPlayNextMovie);
    // Aspect ration submenu.
    auto aspectRatioSubmenu = new QMenu(tr("Aspect Ratio"), optionsMenu);
    auto aspectRatioActions = new QActionGroup(aspectRatioSubmenu);
    aspectRatioActions->setExclusive(true);
    auto aspectRatioAuto = aspectRatioActions->addAction(tr("Auto"));
    aspectRatioAuto->setCheckable(true);
    aspectRatioAuto->setChecked(true);
    connect(aspectRatioAuto, &QAction::triggered, [=](bool) {
        moviePlayer->setAspectRatio(xMoviePlayer::RatioAuto);
    });
    aspectRatioSubmenu->addAction(aspectRatioAuto);
    aspectRatioSubmenu->addSeparator();
    for (auto&& supported : xMoviePlayer::supportedAspectRatio()) {
        auto aspectRatioSupported = aspectRatioActions->addAction(supported.first);
        aspectRatioSupported->setCheckable(true);
        connect(aspectRatioSupported, &QAction::triggered, [=](bool) {
            moviePlayer->setAspectRatio(supported.second);
        });
        aspectRatioSubmenu->addAction(aspectRatioSupported);
    }
    // Video submenu.
    auto videoSubmenu = new QMenu(tr("Video"), optionsMenu);
    // Rotation. The entries are added directly to the submenu to keep them visible.
    auto rotationActions = new QActionGroup(videoSubmenu);
    rotationActions->setExclusive(true);
    optionsVideoRotate0 = rotationActions->addAction(tr("No Rotation"));
    optionsVideoRotate0->setCheckable(true);
    optionsVideoRotate0->setChecked(true);
    optionsVideoRotate90 = rotationActions->addAction(QString::fromUtf8("Rotate 90\u00B0"));
    optionsVideoRotate90->setCheckable(true);
    optionsVideoRotate180 = rotationActions->addAction(QString::fromUtf8("Rotate 180\u00B0"));
    optionsVideoRotate180->setCheckable(true);
    optionsVideoRotate270 = rotationActions->addAction(QString::fromUtf8("Rotate 270\u00B0"));
    optionsVideoRotate270->setCheckable(true);
    connect(optionsVideoRotate0, &QAction::triggered, this, [=]() { moviePlayer->setVideoRotation(0); });
    connect(optionsVideoRotate90, &QAction::triggered, this, [=]() { moviePlayer->setVideoRotation(90); });
    connect(optionsVideoRotate180, &QAction::triggered, this, [=]() { moviePlayer->setVideoRotation(180); });
    connect(optionsVideoRotate270, &QAction::triggered, this, [=]() { moviePlayer->setVideoRotation(270); });
    // The actions must be added to the submenu explicitly. Membership in the QActionGroup
    // and the QObject parenthood of the menu are not enough to make them visible.
    videoSubmenu->addAction(optionsVideoRotate0);
    videoSubmenu->addAction(optionsVideoRotate90);
    videoSubmenu->addAction(optionsVideoRotate180);
    videoSubmenu->addAction(optionsVideoRotate270);
    videoSubmenu->addSeparator();
    // Deinterlace.
    optionsDeinterlace = new QAction(tr("Deinterlace"), videoSubmenu);
    optionsDeinterlace->setCheckable(true);
    optionsDeinterlace->setChecked(false);
    connect(optionsDeinterlace, &QAction::toggled, moviePlayer, &xMoviePlayer::setDeinterlace);
    videoSubmenu->addAction(optionsDeinterlace);
    // Zoom and pan dialog. The action opens the dialog, which is closed by the user separately.
    // Avoid "&" in the label, it would be interpreted as a mnemonic marker.
    auto videoAdjustAction = new QAction(tr("Zoom and Pan..."), videoSubmenu);
    connect(videoAdjustAction, &QAction::triggered, videoAdjustWidget, &QWidget::show);
    videoSubmenu->addAction(videoAdjustAction);
    // Keep the menu actions in sync with the movie player. The adjustments are reset for
    // every new movie, so the menu has to follow the corresponding signals.
    connect(moviePlayer, &xMoviePlayer::videoRotationChanged, this, [=](int degrees) {
        optionsVideoRotate0->blockSignals(true);
        optionsVideoRotate90->blockSignals(true);
        optionsVideoRotate180->blockSignals(true);
        optionsVideoRotate270->blockSignals(true);
        optionsVideoRotate0->setChecked(degrees == 0);
        optionsVideoRotate90->setChecked(degrees == 90);
        optionsVideoRotate180->setChecked(degrees == 180);
        optionsVideoRotate270->setChecked(degrees == 270);
        optionsVideoRotate0->blockSignals(false);
        optionsVideoRotate90->blockSignals(false);
        optionsVideoRotate180->blockSignals(false);
        optionsVideoRotate270->blockSignals(false);
    });
    connect(moviePlayer, &xMoviePlayer::deinterlaceChanged, this, [=](bool enabled) {
        optionsDeinterlace->blockSignals(true);
        optionsDeinterlace->setChecked(enabled);
        optionsDeinterlace->blockSignals(false);
    });
    // The reset handler re-syncs the zoom and pan sliders itself.
    connect(moviePlayer, &xMoviePlayer::videoAdjustmentsReset, videoAdjustWidget,
            &xPlayerVideoAdjustWidget::resetAdjustments);
    // Write the slider values through to the movie player.
    connect(videoAdjustWidget, &xPlayerVideoAdjustWidget::zoomChanged, this, [=](int zoom) {
        moviePlayer->setVideoZoom(zoom / 10.0);
    });
    connect(videoAdjustWidget, &xPlayerVideoAdjustWidget::panChanged, this, [=](int panX, int panY) {
        moviePlayer->setVideoPan(panX / 100.0, panY / 100.0);
    });
    // Compose menu.
    optionsMenu->addAction(optionsAutoplayNext);
    optionsMenu->addSeparator();
    optionsMenu->addMenu(aspectRatioSubmenu);
    optionsMenu->addMenu(videoSubmenu);
    optionsMenuButton->setMenu(optionsMenu);
}

void xPlayerMovieWidget::clear() {
    // Clear the audio/subtitle/chapter combo box and reset the movie label.
    audioChannelBox->clear();
    subtitleBox->clear();
    movieLabel->setText("no movie");
    sliderWidget->clear();
    chapterBox->clear();
}

void xPlayerMovieWidget::currentMovie(const std::filesystem::path& path, const QString& movie, const QString& tag, const QString& directory) {
    Q_UNUSED(path)
    Q_UNUSED(tag)
    Q_UNUSED(directory)
    audioChannelBox->clear();
    subtitleBox->clear();
    chapterBox->clear();
    movieLabel->setText(movie);
}

void xPlayerMovieWidget::currentAudioChannels(const QStringList& audioChannels, const QStringList& audioCodecs) {
    // Repopulating the combo box must not select a track while the list is changing.
    const QSignalBlocker blocker(audioChannelBox);
    if (updateComboBoxEntries(audioChannelBox, audioChannels)) {
        if (audioChannels.count() == audioCodecs.count()) {
            for (auto codec = 0; codec < audioCodecs.count(); ++codec) {
                audioChannelBox->setItemData(codec, audioCodecs[codec], Qt::ToolTipRole);
            }
        }
    }
}

void xPlayerMovieWidget::currentSubtitles(const QStringList& subtitles) {
    if (subtitles.count() > 0) {
        // Enable the subtitle section and update entries.
        subtitleLabel->setEnabled(true);
        subtitleBox->setEnabled(true);
        updateComboBoxEntries(subtitleBox, subtitles);
    } else {
        // Disable the subtitle section and clear entries.
        subtitleLabel->setEnabled(false);
        subtitleBox->setEnabled(false);
        subtitleBox->clear();
    }
    updateComboBoxEntries(subtitleBox, subtitles);
}

void xPlayerMovieWidget::currentChapters(const QStringList& chapters) {
    if (chapters.count() > 0) {
        // Enable the chapter section and update entries.
        chapterLabel->setEnabled(true);
        chapterBox->setEnabled(true);
        updateComboBoxEntries(chapterBox, chapters);
    } else {
        // Disable the chapter section and clear entries.
        chapterLabel->setEnabled(false);
        chapterBox->setEnabled(false);
        chapterBox->clear();
    }
}

void xPlayerMovieWidget::currentMoviePlayed(qint64 played) {
    sliderWidget->setPlayed(played);
}

void xPlayerMovieWidget::currentMovieLength(qint64 length) {
    sliderWidget->setLength(length);
}

void xPlayerMovieWidget::currentState(xMoviePlayer::State state) {
    // Update the play/pause button based on the state of the music player.
    moviePlayerState = state;
    switch (moviePlayerState) {
        case xMoviePlayer::PlayingState: {
            controlButtonWidget->setPlayPauseState(false);
        } break;
        case xMoviePlayer::PauseState:
        case xMoviePlayer::StopState:
        case xMoviePlayer::ResetState: {
            controlButtonWidget->setPlayPauseState(true);
        } break;
        default: break;
    }
}

void xPlayerMovieWidget::fullWindowPressed() {
    if ((moviePlayerState == xMoviePlayer::PlayingState) ||
        (moviePlayerState == xMoviePlayer::PauseState)) {
        moviePlayer->setFullWindowMode(true);
    }
}

bool xPlayerMovieWidget::updateComboBoxEntries(QComboBox* comboBox, const QStringList& entries) {
    // Avoid constant updates
    qDebug() << "xPlayerMovieWidget: updateComboBoxEntries(0): " << comboBox->count() << ", " << entries.size();
    if (comboBox->count() == entries.size()) {
        for (auto i = 0; i < comboBox->count(); ++i) {
            qDebug() << "xPlayerMovieWidget: updateComboBoxEntries(1): " << comboBox->itemText(i) << ", " << entries[i];
            // Refresh if we find unmatched items.
            if (comboBox->itemText(i) != entries[i]) {
                comboBox->clear();
                comboBox->addItems(entries);
                return true;
            }
        }
        return false;
    } else {
        comboBox->clear();
        comboBox->addItems(entries);
        return true;
    }
}

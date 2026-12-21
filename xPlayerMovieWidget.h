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

#ifndef __XPLAYERMOVIEWIDGET_H__
#define __XPLAYERMOVIEWIDGET_H__

#include "xMoviePlayer.h"
#include "xPlayerSliderWidget.h"
#include "xPlayerControlButtonWidget.h"
#include "xPlayerRotelWidget.h"
#include "xPlayerVideoAdjustWidget.h"

#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QAction>

class xPlayerMovieWidget:public QWidget {
    Q_OBJECT

public:
    explicit xPlayerMovieWidget(xMoviePlayer* player, QWidget* parent=nullptr, Qt::WindowFlags flags=Qt::WindowFlags());
    ~xPlayerMovieWidget() override = default;

signals:
    /**
     * Signal a change in the autoplay next setting.
     *
     * @param mode the current state of autoplay.
     */
    void autoPlayNextMovie(bool mode);

public slots:
    /**
     * Display the currently played movie.
     *
     * @param path the path of the movie played.
     * @param movie the filename of the movie played.
     * @param tag the tag for the movie played.
     * @param directory the directory for the movie played.
     */
    void currentMovie(const std::filesystem::path& path, const QString& movie, const QString& tag, const QString& directory);
    /**
     * Retrieve the audio channels for the current movie.
     *
     * @param audioChannels the list of strings of audio channels.
     * @param audioCodecs the list of strings of corresponding audio codecs.
     */
    void currentAudioChannels(const QStringList& audioChannels, const QStringList& audioCodecs);
    /**
     * Retrieve the subtitles for the current movie.
     *
     * @param subtitles the list of strings of subtitles.
     */
    void currentSubtitles(const QStringList& subtitles);
    /**
     * Retrieve the chapters for the current movie.
     *
     * @param chapters the list of chapter names as strings.
     */
    void currentChapters(const QStringList& chapters);
    /**
     * Retrieve the state of the movie player.
     *
     * @param state the current state of the movie player.
     */
    void currentState(xMoviePlayer::State state);
    /**
     * Retrieve the time played for the current movie.
     *
     * @param played the time played in ms.
     */
    void currentMoviePlayed(qint64 played);
    /**
     * Retrieve the length of the current movie.
     *
     * @param length the length of the movie in ms.
     */
    void currentMovieLength(qint64 length);
    /**
     * Reset the the movie/audio/subtitle/chapter.
     */
    void clear();


private slots:
    /**
     * The full window button is pressed.
     */
    void fullWindowPressed();

private:
    /**
     * Create the options menu for the movie player.
     */
    void createOptionsMenu();
    /**
     * Only update combo box if entries have changed.
     *
     * @param comboBox an existing combo box widget with entries.
     * @param entries list of new entries to update combo box.
     *
     * @return true if the combobox was updated, false otherwise.
     */
    static bool updateComboBoxEntries(QComboBox* comboBox, const QStringList& entries);

    QComboBox* subtitleBox;
    QLabel* subtitleLabel;
    QComboBox* audioChannelBox;
    QLabel* chapterLabel;
    QComboBox* chapterBox;
    QLabel* movieLabel;
    QPushButton* optionsMenuButton;
    QAction* optionsAudioCompression;
    QAction* optionsVideoRotate0;
    QAction* optionsVideoRotate90;
    QAction* optionsVideoRotate180;
    QAction* optionsVideoRotate270;
    QAction* optionsDeinterlace;
    xPlayerVideoAdjustWidget* videoAdjustWidget;
    xPlayerSliderWidget* sliderWidget;
    xMoviePlayer* moviePlayer;
    xMoviePlayer::State moviePlayerState;
    xPlayerControlButtonWidget* controlButtonWidget;
    xPlayerRotelWidget* controlTabRotel;
};

#endif

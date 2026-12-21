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

#ifndef __XPLAYERVIDEOADJUSTWIDGET_H__
#define __XPLAYERVIDEOADJUSTWIDGET_H__

#include <QDialog>
#include <QSlider>
#include <QLabel>

class xPlayerVideoAdjustWidget:public QDialog {
    Q_OBJECT

public:
    explicit xPlayerVideoAdjustWidget(QWidget* parent=nullptr, Qt::WindowFlags flags=Qt::WindowFlags());
    ~xPlayerVideoAdjustWidget() override = default;
    /**
     * Retrieve the current zoom as integer (mapped into the libmpv range).
     *
     * @return the current zoom as integer.
     */
    [[nodiscard]] int getZoom() const;
    /**
     * Retrieve the current pan as integer pair (mapped into the libmpv range).
     *
     * @return the current pan for x and y as integer.
     */
    [[nodiscard]] std::pair<int,int> getPan() const;
    /**
     * Reset the sliders to their defaults and hand the new values over to the movie player.
     *
     * Invoked by the reset button as well as by the movie player when a new movie starts.
     */
    void resetAdjustments();

signals:
    /**
     * Signal the zoom changed by the user.
     *
     * @param zoom the new zoom as integer.
     */
    void zoomChanged(int zoom);
    /**
     * Signal the pan changed by the user.
     *
     * @param panX the new pan for x as integer.
     * @param panY the new pan for y as integer.
     */
    void panChanged(int panX, int panY);

private slots:
    /**
     * Update the zoom of the movie.
     *
     * @param zoom the new zoom as integer.
     */
    void updatedZoom(int zoom);
    /**
     * Update the pan for x of the movie.
     *
     * @param panX the new pan for x as integer.
     */
    void updatedPanX(int panX);
    /**
     * Update the pan for y of the movie.
     *
     * @param panY the new pan for y as integer.
     */
    void updatedPanY(int panY);

private:
    /**
     * Update the sliders and labels without re-emitting the change signals.
     *
     * @param zoom the zoom as integer.
     * @param panX the pan for x as integer.
     * @param panY the pan for y as integer.
     */
    void updateSliders(int zoom, int panX, int panY);
    /**
     * Enable or disable the pan sliders based on the current zoom.
     *
     * @param zoom the current zoom as integer.
     */
    void updatePanEnabled(int zoom);

    QSlider* zoomSlider;
    QSlider* panXSlider;
    QSlider* panYSlider;
    QLabel* zoomLabel;
    QLabel* panXLabel;
    QLabel* panYLabel;
    int zoomValue;
    int panXValue;
    int panYValue;
};

#endif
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

#include "xPlayerVideoAdjustWidget.h"
#include "xPlayerUI.h"

#include <QPushButton>
#include <QDialogButtonBox>

namespace {
// The sliders use an integer resolution. The zoom covers the libmpv range of [-1.0, 8.0]
// in steps of 0.1, the pan covers the libmpv range of [-1.0, 1.0] in steps of 0.01.
constexpr int ZoomMinimum = -10;
constexpr int ZoomMaximum = 80;
constexpr int PanMinimum = -100;
constexpr int PanMaximum = 100;
}

xPlayerVideoAdjustWidget::xPlayerVideoAdjustWidget(QWidget *parent, Qt::WindowFlags flags):
        QDialog(parent, flags),
        zoomValue(0),
        panXValue(0),
        panYValue(0) {

    setWindowTitle(tr("Zoom and Pan"));
    // Keep the dialog non-modal so that the movie stays visible while the sliders are adjusted.
    setModal(false);
    // Label
    auto titleLabel = new QLabel(tr("Zoom"), this);
    titleLabel->setAlignment(Qt::AlignLeft);
    zoomLabel = new QLabel(this);
    zoomLabel->setAlignment(Qt::AlignRight);
    zoomSlider = new QSlider(Qt::Horizontal, this);
    zoomSlider->setMinimum(ZoomMinimum);
    zoomSlider->setMaximum(ZoomMaximum);
    zoomSlider->setValue(zoomValue);
    zoomSlider->setTickPosition(QSlider::NoTicks);
    // Pan x
    auto panXTitleLabel = new QLabel(tr("Pan X"), this);
    panXTitleLabel->setAlignment(Qt::AlignLeft);
    panXLabel = new QLabel(this);
    panXLabel->setAlignment(Qt::AlignRight);
    panXSlider = new QSlider(Qt::Horizontal, this);
    panXSlider->setMinimum(PanMinimum);
    panXSlider->setMaximum(PanMaximum);
    panXSlider->setValue(panXValue);
    panXSlider->setTickPosition(QSlider::NoTicks);
    // Pan y
    auto panYTitleLabel = new QLabel(tr("Pan Y"), this);
    panYTitleLabel->setAlignment(Qt::AlignLeft);
    panYLabel = new QLabel(this);
    panYLabel->setAlignment(Qt::AlignRight);
    panYSlider = new QSlider(Qt::Horizontal, this);
    panYSlider->setMinimum(PanMinimum);
    panYSlider->setMaximum(PanMaximum);
    panYSlider->setValue(panYValue);
    panYSlider->setTickPosition(QSlider::NoTicks);
    // Reset button.
    auto buttons = new QDialogButtonBox(this);
    auto resetButton = buttons->addButton(tr("Reset"), QDialogButtonBox::ResetRole);
    // Layout. The sliders are placed in the last column so that they stretch with the
    // width of the dialog. The titles and values keep their preferred size.
    auto adjustLayout = new xPlayerLayout(this);
    adjustLayout->setContentsMargins(xPlayerLayout::LargeSpace, xPlayerLayout::LargeSpace,
                                     xPlayerLayout::LargeSpace, xPlayerLayout::LargeSpace);
    adjustLayout->addWidget(titleLabel, 0, 0, 1, 1);
    adjustLayout->addWidget(zoomLabel, 0, 1, 1, 1);
    adjustLayout->addWidget(zoomSlider, 0, 2, 1, 1);
    adjustLayout->addWidget(panXTitleLabel, 1, 0, 1, 1);
    adjustLayout->addWidget(panXLabel, 1, 1, 1, 1);
    adjustLayout->addWidget(panXSlider, 1, 2, 1, 1);
    adjustLayout->addWidget(panYTitleLabel, 2, 0, 1, 1);
    adjustLayout->addWidget(panYLabel, 2, 1, 1, 1);
    adjustLayout->addWidget(panYSlider, 2, 2, 1, 1);
    adjustLayout->addWidget(buttons, 3, 0, 1, 3);
    adjustLayout->setColumnStretch(0, 0);
    adjustLayout->setColumnStretch(1, 0);
    adjustLayout->setColumnStretch(2, 1);
    adjustLayout->setColumnMinimumWidth(1, 72);
    // The dialog is much wider than the sliders require. Enforce a generous minimum width
    // so that the sliders are easy to use.
    setMinimumWidth(600);
    // The pan is only meaningful when the movie is zoomed in.
    updatePanEnabled(zoomValue);
    updateSliders(zoomValue, panXValue, panYValue);
    // Connect slider movements to the update slots.
    connect(zoomSlider, &QSlider::valueChanged, this, &xPlayerVideoAdjustWidget::updatedZoom);
    connect(panXSlider, &QSlider::valueChanged, this, &xPlayerVideoAdjustWidget::updatedPanX);
    connect(panYSlider, &QSlider::valueChanged, this, &xPlayerVideoAdjustWidget::updatedPanY);
    connect(resetButton, &QPushButton::pressed, this, &xPlayerVideoAdjustWidget::resetAdjustments);
}

int xPlayerVideoAdjustWidget::getZoom() const {
    return zoomValue;
}

std::pair<int,int> xPlayerVideoAdjustWidget::getPan() const {
    return std::make_pair(panXValue, panYValue);
}

void xPlayerVideoAdjustWidget::updatedZoom(int zoom) {
    zoomValue = std::clamp(zoom, ZoomMinimum, ZoomMaximum);
    updatePanEnabled(zoomValue);
    updateSliders(zoomValue, panXValue, panYValue);
    emit zoomChanged(zoomValue);
}

void xPlayerVideoAdjustWidget::updatedPanX(int panX) {
    panXValue = std::clamp(panX, PanMinimum, PanMaximum);
    updateSliders(zoomValue, panXValue, panYValue);
    emit panChanged(panXValue, panYValue);
}

void xPlayerVideoAdjustWidget::updatedPanY(int panY) {
    panYValue = std::clamp(panY, PanMinimum, PanMaximum);
    updateSliders(zoomValue, panXValue, panYValue);
    emit panChanged(panXValue, panYValue);
}

void xPlayerVideoAdjustWidget::resetAdjustments() {
    // Update the sliders and hand the new defaults over to the movie player. The reset is
    // triggered either by the reset button or by the movie player itself (new movie).
    updateSliders(0, 0, 0);
    emit zoomChanged(zoomValue);
    emit panChanged(panXValue, panYValue);
}

void xPlayerVideoAdjustWidget::updateSliders(int zoom, int panX, int panY) {
    zoomValue = std::clamp(zoom, ZoomMinimum, ZoomMaximum);
    panXValue = std::clamp(panX, PanMinimum, PanMaximum);
    panYValue = std::clamp(panY, PanMinimum, PanMaximum);
    // Block the slider signals to avoid re-emitting the change signals on programmatic updates.
    zoomSlider->blockSignals(true);
    panXSlider->blockSignals(true);
    panYSlider->blockSignals(true);
    zoomSlider->setValue(zoomValue);
    panXSlider->setValue(panXValue);
    panYSlider->setValue(panYValue);
    zoomSlider->blockSignals(false);
    panXSlider->blockSignals(false);
    panYSlider->blockSignals(false);
    zoomLabel->setText(QString::number(zoomValue / 10.0, 'f', 1));
    panXLabel->setText(QString::number(panXValue / 100.0, 'f', 2));
    panYLabel->setText(QString::number(panYValue / 100.0, 'f', 2));
}

void xPlayerVideoAdjustWidget::updatePanEnabled(int zoom) {
    // The pan has no effect as long as the movie is displayed at its default size.
    panXSlider->setEnabled(zoom > 0);
    panYSlider->setEnabled(zoom > 0);
    panXLabel->setEnabled(zoom > 0);
    panYLabel->setEnabled(zoom > 0);
}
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
#ifndef __XPLAYERVISUALIZATIONWIDGET_H__
#define __XPLAYERVISUALIZATIONWIDGET_H__

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QTimer>
#include <projectM-4/projectM.h>

#include <QDialog>

class QLineEdit;
class QListWidget;

class xPlayerVisualizationWidget:public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT

public:
    /**
     * Construct the visualization widget.
     *
     * @param presetPath the path to the projectM preset directory; defaults
     *        to the packaged presets when empty.
     * @param parent the parent widget.
     */
    explicit xPlayerVisualizationWidget(const QString& presetPath = QString(), QWidget* parent = nullptr);
    ~xPlayerVisualizationWidget() override;

public slots:
    /**
     * Show the title as part of the visualization.
     *
     * @param title the title shown as string.
     */
    void showTitle(const QString& title);
    /**
     * Update current visualization with the given stereo data.
     *
     * The function always expects a multiple of 512 samples for the left and right channel.
     *
     * @param left the data for the left channel.
     * @param right the data for the right channel.
     */
    void visualizationStereo(const QVector<qint16>& left, const QVector<qint16>& right);
    /**
     * Update current visualization with interleaved stereo data.
     *
     * The function expects a multiple of 1024 samples (512 frames per channel).
     * Any remainder below a complete frame is ignored.
     *
     * @param samples the interleaved 16-bit stereo samples (L, R, L, R, ...).
     */
    void visualizationInterleaved(const QVector<qint16>& samples);
    /**
     * Configure or disable the reduced framerate mode
     *
     * The reduced framerate mode is necessary if displayed together with QWebEngineView widget.
     *
     * @param rate drop every paint event at the given rate. Disable drop if <= 1.
     */
    void setReducedFrameRate(int rate);

signals:
    /**
     * Signal for enable/disable the full window mode.
     */
    void visualizationFullWindow(bool enabled);
    /**
     * Emitted when the first audio samples reach the visualization.
     */
    void firstSamplesReceived();
    /**
     * Signal for exiting visualization.
     */
    void visualizationExiting();
    /**
     * Emitted if we are unable to create a projectM instance.
     */
    void visualizationError();

protected:
    /**
     * Initialize OpenGL and projectM object.
     */
    void initializeGL() override;
    /**
     * Load the selected preset of the picker. The load is deferred to
     * paintGL() where the OpenGL context is guaranteed to be current.
     *
     * @param result the preset index as selected in the picker list.
     */
    void onPresetPickerFinished(int result);
    /**
     * Called upon resize of OpenGL widget.
     *
     * @param glWidth the new width as integer.
     * @param glHeight the new height as integer.
     */
    void resizeGL(int glWidth, int glHeight) override;
    /**
     * Paint the OpenGL widget.
     */
    void paintGL() override;
    /**
     * Called whenever an event is relevant for the widget.
     *
     * @param e the event triggered.
     * @return true if event was recognized, false otherwise.
     */
    bool event(QEvent* e) override;

private:
    /**
     * Collect the available presets from the preset directory.
     *
     * @return the list of preset file names.
     */
    QStringList collectPresets();
    /**
     * Filter the preset list of the picker with the given search text.
     *
     * @param text the search text matched against the preset name.
     */
    void filterPresets(const QString& text);
    /**
     * Open the searchable preset picker.
     */
    void openPresetPicker();

    projectm_handle visualization;
    int visualizationRate;
    QString visualizationPresetPath;
    QString defaultPresetPath;
    QTimer* repaintTimer;
    unsigned visualizationPresetIndex;
    QDialog* visualizationPresetPicker;
    QLineEdit* visualizationPresetSearch;
    QListWidget* visualizationPresetList;
    QStringList visualizationPresetFiles;
    int pendingPresetIndex;
    bool visualizationEnabled;
    bool visualizationFullWindowMode;
};

#endif

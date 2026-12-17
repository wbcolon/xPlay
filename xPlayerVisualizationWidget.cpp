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
/*
 * Some code borrowed form qmmp project
 * https://sourceforge.net/projects/qmmp-dev/
 */
#include "xPlayerVisualizationWidget.h"
#include "xPlayerConfiguration.h"
#include "xPlayerUI.h"

#include <QDialog>
#include <QComboBox>
#include <QMouseEvent>
#include <QEvent>
#include <QDebug>
#include <QOpenGLContext>
#include <QDir>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QDialogButtonBox>
#include <QVBoxLayout>

#include <cstring>

// Preset used as default when none is configured. The value is the file name
// (without directory) inside the projectM preset directory.
static const QString defaultVisualizationPreset{"Geiss - Blasto.milk"}; // NOLINT

xPlayerVisualizationWidget::xPlayerVisualizationWidget(const QString& presetPath, QWidget* parent):
        QOpenGLWidget(parent),
        visualization(nullptr),
        visualizationRate(0),
        defaultPresetPath(presetPath),
        visualizationPresetIndex(0),
        visualizationPresetPicker(nullptr),
        visualizationPresetSearch(nullptr),
        visualizationPresetList(nullptr),
        visualizationPresetFiles(),
        pendingPresetIndex(-1),
        visualizationEnabled(true),
        visualizationFullWindowMode(false) {
    // projectM 4 renders into a floating-point framebuffer and does not clear
    // the default framebuffer itself, so the window background would shine
    // through. Paint an opaque black background before the visualization.
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, Qt::black);
    setAutoFillBackground(true);
    setPalette(palette);
    // Set up a repaint timer to drive paintGL() at a regular frame rate.
    // Without this, QOpenGLWidget only repaints on window manager events,
    // resulting in very low frame rates (1-2 fps) under XWayland.
    repaintTimer = new QTimer(this);
    connect(repaintTimer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
    repaintTimer->start(32); // ~30 fps
}

xPlayerVisualizationWidget::~xPlayerVisualizationWidget() {
    if (visualization != nullptr) {
        projectm_destroy(visualization);
    }
}

void xPlayerVisualizationWidget::initializeGL() {
    if (!visualizationEnabled) {
        qWarning() << "Problems with projectM. Visualization disabled.";
        return;
    }
    // projectM 4 resolves the OpenGL functions internally through its GL
    // resolver. It requires a current OpenGL context; make the widget context
    // current and initialize the Qt OpenGL functions before creating the
    // projectM instance.
    makeCurrent();
    initializeOpenGLFunctions();
    // Create projectM object if necessary.
    if (visualization == nullptr) {
        visualization = projectm_create();
        if (visualization == nullptr) {
            visualizationEnabled = false;
            qCritical() << "Unable to initialize projectM.";
            emit visualizationError();
            return;
        }
        // Determine the preset directory. projectM 4 has no configuration
        // file; the presets are located through the preset directory.
        if (!defaultPresetPath.isEmpty()) {
            visualizationPresetPath = defaultPresetPath;
        } else {
            // Fall back to the packaged projectM presets if none is configured.
            visualizationPresetPath = xPlayerConfiguration::configuration()->getVisualizationPresetPath();
            if (visualizationPresetPath.isEmpty()) {
                // The configured directory was cleared explicitly; disable the
                // visualization instead of scanning an invalid path.
                qWarning() << "No visualization preset directory configured; visualization disabled.";
                visualizationEnabled = false;
                emit visualizationError();
                return;
            }
        }
        // Set the window size before the first render so projectM 4 allocates
        // correctly sized internal framebuffers. The size must be given in
        // physical pixels, matching the physical viewport set in paintGL.
        const qreal dpr = devicePixelRatio();
        projectm_set_window_size(visualization,
                                 static_cast<size_t>(qMax(1, qRound(width() * dpr))),
                                 static_cast<size_t>(qMax(1, qRound(height() * dpr))));
        // Keep the currently selected preset. Do not switch after a certain time.
        projectm_set_preset_locked(visualization, true);
        // Process the presets.
        visualizationPresetFiles = collectPresets();
        auto configPreset = xPlayerConfiguration::configuration()->getVisualizationPreset();
        for (int i = 0; i < visualizationPresetFiles.count(); ++i) {
            if (visualizationPresetFiles.at(i) == configPreset) {
                visualizationPresetIndex = i;
            }
        }
        // Select the saved preset.
        if (!visualizationPresetFiles.isEmpty()) {
            auto presetFile = QDir(visualizationPresetPath).filePath(
                    visualizationPresetFiles.at(visualizationPresetIndex));
            projectm_load_preset_file(visualization, presetFile.toStdString().c_str(), false);
        }
    }
    QOpenGLWidget::initializeGL();
}

void xPlayerVisualizationWidget::resizeGL(int glWidth, int glHeight) {
    // The projectM object may not exist yet, e.g. when the widget is resized
    // before the first paint initialized it.
    if (visualizationEnabled && (visualization != nullptr)) {
        // projectM 4 manages the viewport internally; only update its window
        // size so the internal framebuffers are reallocated. The size must be
        // given in physical pixels, matching the physical viewport set in
        // paintGL, otherwise unpainted bands appear on HiDPI/Wayland displays.
        const qreal dpr = devicePixelRatio();
        const int physicalWidth = qMax(1, qRound(glWidth * dpr));
        const int physicalHeight = qMax(1, qRound(glHeight * dpr));
        projectm_set_window_size(visualization,
                                 static_cast<size_t>(physicalWidth),
                                 static_cast<size_t>(physicalHeight));
    }
}

void xPlayerVisualizationWidget::paintGL() {
    // The projectM object may not exist yet, e.g. when the widget is shown
    // before the audio samples arrive. Skip the frame in that case.
    if (visualizationEnabled && (visualization != nullptr)) {
        // The widget context is only current when paintGL is entered through
        // the normal Qt paint cycle; during synthetic paint events (e.g.
        // triggered from the playback start) no context may be current.
        if (context() != QOpenGLContext::currentContext()) {
            makeCurrent();
        }
        // Apply a preset request coming from the preset menu or the keyboard
        // shortcut. The load must happen here because the widget context is
        // current at this point, which projectM requires for loading presets.
        if ((pendingPresetIndex >= 0) && (pendingPresetIndex < visualizationPresetFiles.count())) {
            visualizationPresetIndex = static_cast<unsigned>(pendingPresetIndex);
            pendingPresetIndex = -1;
            auto presetFile = QDir(visualizationPresetPath).filePath(
                    visualizationPresetFiles.at(visualizationPresetIndex));
            projectm_load_preset_file(visualization, presetFile.toStdString().c_str(), true);
        }
        // projectM 4 renders into its own floating-point framebuffer and does
        // not clear the default framebuffer. Clear it to opaque black so the
        // window background does not shine through behind the visualization.
        // The viewport must cover the whole surface in physical pixels; using
        // logical pixels leaves unpainted bands on HiDPI/Wayland displays.
        const qreal dpr = devicePixelRatio();
        const int physicalWidth = qMax(1, qRound(width() * dpr));
        const int physicalHeight = qMax(1, qRound(height() * dpr));
        glViewport(0, 0, physicalWidth, physicalHeight);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        projectm_opengl_render_frame_fbo(visualization, defaultFramebufferObject());
    }
}

bool xPlayerVisualizationWidget::event(QEvent* e) {
    // counter for incoming paint events.
    static int paintEventCounter = 0;

    if (visualizationEnabled) {
        switch (e->type()) {
            case QEvent::Show: {
                makeCurrent();
                emit visualizationFullWindow(visualizationFullWindowMode);
            } break;
            case QEvent::Hide: {
                doneCurrent();
            } break;
            case QEvent::KeyRelease: {
                auto keyEvent = reinterpret_cast<QKeyEvent *>(e);
                if (keyEvent->key() == Qt::Key_Escape) {
                    qDebug() << "ESC pressed. Exiting visualization.";
                    emit visualizationExiting();
                }
            } break;
            case QEvent::MouseButtonRelease: {
                auto mouseEvent = reinterpret_cast<QMouseEvent *>(e);
                if (mouseEvent->button() == Qt::RightButton) {
                    openPresetPicker();
                }
                if (mouseEvent->button() == Qt::LeftButton) {
                    if (mouseEvent->modifiers() & Qt::ControlModifier) {
                        if (mouseEvent->modifiers() & Qt::ShiftModifier) {
                            // Load the next preset in paintGL() where the OpenGL
                            // context is guaranteed to be current.
                            if (!visualizationPresetFiles.isEmpty() && (visualization != nullptr)) {
                                pendingPresetIndex = (visualizationPresetIndex + 1) % visualizationPresetFiles.count();
                                update();
                            }
                        }
                        showTitle(QString());
                        if (!visualizationPresetFiles.isEmpty()) {
                            showTitle(visualizationPresetFiles.at(visualizationPresetIndex));
                        }
                    }
                }
            } break;
            case QEvent::MouseButtonDblClick: {
                auto mouseEvent = reinterpret_cast<QMouseEvent *>(e);
                if (mouseEvent->button() == Qt::LeftButton) {
                    visualizationFullWindowMode = !visualizationFullWindowMode;
                    emit visualizationFullWindow(visualizationFullWindowMode);
                }
            } break;
            default: break;
        }
    }
    if ((e->type() == QEvent::Paint) && (visualizationRate > 1)) {
        if ((++paintEventCounter % visualizationRate) == 0) {
            return true;
        }
    }

    return QOpenGLWidget::event(e);
}

void xPlayerVisualizationWidget::showTitle(const QString& title) {
    // projectM 4 has no title API. The title is not rendered.
    Q_UNUSED(title);
}

void xPlayerVisualizationWidget::setReducedFrameRate(int rate) {
    visualizationRate = rate;
}

void xPlayerVisualizationWidget::visualizationStereo(const QVector<qint16>& left, const QVector<qint16>& right) {
    // Did we configure the visualization. The projectM object may still be
    // null when the first audio samples arrive before initializeGL() ran.
    if ((visualizationEnabled) && (visualization != nullptr) && (isVisible())) {
        // Interleave the stereo samples and hand them to projectM.
        const qsizetype frameCount = left.count();
        QVector<qint16> interleaved;
        interleaved.reserve(frameCount * 2);
        for (qsizetype i = 0; i < frameCount; ++i) {
            interleaved.push_back(left.at(i));
            interleaved.push_back(right.at(i));
        }
        projectm_pcm_add_int16(visualization, interleaved.data(),
                               static_cast<unsigned int>(frameCount), PROJECTM_STEREO);
    }
}

void xPlayerVisualizationWidget::visualizationInterleaved(const QVector<qint16>& samples) {
    // The samples are already interleaved stereo. Hand them to projectM.
    if ((visualizationEnabled) && (visualization != nullptr) && (isVisible())) {
        projectm_pcm_add_int16(visualization, samples.data(),
                               static_cast<unsigned int>(samples.count() / 2), PROJECTM_STEREO);
    }
    emit firstSamplesReceived();
}

void xPlayerVisualizationWidget::openPresetPicker() {
    // Guard against projectM not being available.
    if (!visualizationEnabled || (visualization == nullptr) || visualizationPresetFiles.isEmpty()) {
        return;
    }
    // Reuse the picker window if it is still open.
    if ((visualizationPresetPicker != nullptr) && visualizationPresetPicker->isVisible()) {
        visualizationPresetPicker->activateWindow();
        return;
    }
    // Create the picker on first use: real dialog window with a search field
    // on top and a filtered preset list below. The search field filters the
    // list entries by substring. The dialog is intentionally large (about
    // double the size of a compact popup) so many presets are visible at
    // once.
    if (visualizationPresetPicker == nullptr) {
        visualizationPresetPicker = new QDialog(window(), Qt::Window);
        visualizationPresetPicker->setWindowTitle(tr("Presets"));
        auto layout = new QVBoxLayout(visualizationPresetPicker);
        layout->setContentsMargins(6, 6, 6, 6);
        visualizationPresetSearch = new QLineEdit(visualizationPresetPicker);
        visualizationPresetSearch->setPlaceholderText(tr("Search presets"));
        visualizationPresetSearch->setClearButtonEnabled(true);
        layout->addWidget(visualizationPresetSearch);
        visualizationPresetList = new QListWidget(visualizationPresetPicker);
        layout->addWidget(visualizationPresetList);
        // Predefined buttons below the preset list. The apply button loads
        // the currently selected preset without closing the dialog, the
        // close button just closes it.
        layout->addSpacing(12);
        auto presetDialogButtons = new QDialogButtonBox(Qt::Horizontal, visualizationPresetPicker);
        presetDialogButtons->addButton(QDialogButtonBox::Apply);
        presetDialogButtons->addButton(QDialogButtonBox::Close);
        layout->addWidget(presetDialogButtons);
        // Double width and height compared to the compact popup picker.
        visualizationPresetPicker->resize(800, 800);
        visualizationPresetPicker->setMinimumSize(600, 600);
        connect(visualizationPresetSearch, &QLineEdit::textChanged,
                this, &xPlayerVisualizationWidget::filterPresets);
        // Apply with the apply button and with a double click loads the
        // selected preset without closing the dialog; Enter applies and
        // closes; the close button and Escape just close the dialog.
        connect(visualizationPresetSearch, &QLineEdit::returnPressed,
                visualizationPresetList, [this]() {
            auto item = visualizationPresetList->currentItem();
            if (item != nullptr) {
                onPresetPickerFinished(item->data(Qt::UserRole).toInt());
                visualizationPresetPicker->hide();
            }
        });
        connect(presetDialogButtons, &QDialogButtonBox::accepted, this, [this]() {
            auto item = visualizationPresetList->currentItem();
            if (item != nullptr) {
                onPresetPickerFinished(item->data(Qt::UserRole).toInt());
            }
        });
        // The close button and Escape just close the dialog without
        // changing the preset.
        connect(presetDialogButtons, &QDialogButtonBox::rejected, visualizationPresetPicker,
                &QWidget::hide);
        connect(visualizationPresetList, &QListWidget::itemDoubleClicked,
                this, [this](QListWidgetItem* item) {
            onPresetPickerFinished(item->data(Qt::UserRole).toInt());
        });
        connect(visualizationPresetPicker, &QObject::destroyed, this, [this]() {
            visualizationPresetPicker = nullptr;
            visualizationPresetSearch = nullptr;
            visualizationPresetList = nullptr;
        });
    }
    filterPresets(QString());
    // Start the search field with the current preset as the selection.
    if ((visualizationPresetIndex < static_cast<unsigned>(visualizationPresetFiles.count())) &&
        (visualizationPresetList->count() > 0)) {
        visualizationPresetList->setCurrentRow(static_cast<int>(visualizationPresetIndex));
    }
    visualizationPresetSearch->setText(QString());
    visualizationPresetSearch->setFocus();
    // Position the picker next to the mouse click position and keep it fully
    // on screen.
    visualizationPresetPicker->move(mapToGlobal(pos()));
    if (visualizationPresetPicker->pos().x() + visualizationPresetPicker->width() > screen()->availableGeometry().right()) {
        visualizationPresetPicker->move(screen()->availableGeometry().right() - visualizationPresetPicker->width(),
                                       visualizationPresetPicker->pos().y());
    }
    if (visualizationPresetPicker->pos().y() + visualizationPresetPicker->height() > screen()->availableGeometry().bottom()) {
        visualizationPresetPicker->move(visualizationPresetPicker->pos().x(),
                                        screen()->availableGeometry().bottom() - visualizationPresetPicker->height());
    }
    visualizationPresetPicker->show();
}

void xPlayerVisualizationWidget::filterPresets(const QString& text) {
    if (visualizationPresetList == nullptr) {
        return;
    }
    visualizationPresetList->clear();
    const QString search = text.trimmed();
    for (int i = 0; i < visualizationPresetFiles.count(); ++i) {
        // Match the search text case-insensitively against the preset name.
        if (search.isEmpty() || visualizationPresetFiles.at(i).contains(search, Qt::CaseInsensitive)) {
            auto item = new QListWidgetItem(visualizationPresetFiles.at(i), visualizationPresetList);
            item->setData(Qt::UserRole, i);
        }
    }
    visualizationPresetList->setCurrentRow(0);
}

void xPlayerVisualizationWidget::onPresetPickerFinished(int result) {
    if ((result < 0) || (result >= visualizationPresetFiles.count())) {
        return;
    }
    // Loading a preset performs OpenGL operations (shader compilation,
    // initial image rendering) and requires a current OpenGL context. Defer
    // the load to paintGL().
    pendingPresetIndex = result;
    update();
    xPlayerConfiguration::configuration()->setVisualizationPreset(visualizationPresetFiles.at(result));
}

QStringList xPlayerVisualizationWidget::collectPresets() {
    QStringList presets;
    QDir directory(visualizationPresetPath);
    if (directory.exists()) {
        auto files = directory.entryList(QStringList() << "*.milk" << "*.milk2", QDir::Files, QDir::Name);
        presets = files;
    } else {
        qWarning() << "projectM preset directory does not exist:" << visualizationPresetPath;
    }
    return presets;
}

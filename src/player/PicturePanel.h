// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "player/FloatingPanel.h"
class VideoSurface;
class QSlider;
class QLabel;

/// Zoom, position and colors of the picture, over the video.
class PicturePanel : public FloatingPanel
{
    Q_OBJECT
public:
    PicturePanel(VideoSurface *video, QWidget *overlay);
    void open();
    void sync(); // the sliders follow what the wheel and the mouse did
    QSlider *slider(const QString &name) const; // "zoom", "x", "y", "contrast", …

private:
    void addHeader(class QVBoxLayout *col);
    void addSliders(class QVBoxLayout *col);
    QSlider *row(const QString &name, const QString &text, int from, int to);
    void change();
    VideoSurface *m_video;
    QList<QLabel *> m_values;
    QList<QSlider *> m_sliders;
    bool m_syncing = false;
};

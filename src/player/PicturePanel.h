// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>
class VideoSurface;
class QSlider;
class QLabel;

/// Zoom, position and colors of the picture, over the video.
class PicturePanel : public QWidget
{
    Q_OBJECT
public:
    PicturePanel(VideoSurface *video, QWidget *overlay);
    void open();
    void sync(); // the sliders follow what the wheel and the mouse did
    QSlider *slider(const QString &name) const; // "zoom", "x", "y", "contrast", …

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *) override { }
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *) override { }

private:
    QSlider *row(const QString &name, const QString &text, int from, int to);
    void change();
    VideoSurface *m_video;
    QList<QLabel *> m_values;
    QList<QSlider *> m_sliders;
    QPoint m_from;
    bool m_syncing = false;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

/// A card that floats over the video, such as the zoom and color controls. It can be dragged anywhere
/// over the picture, and it keeps clicks, scrolling and right clicks from reaching the video below.
class FloatingPanel : public QWidget
{
public:
    enum Look {
        Dark, // white words on a shade, like the rest of the player's controls
        Window, // the window's own colors, for panels with text fields that must look as they do everywhere
    };
    FloatingPanel(Look look, QWidget *overParent);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *) override { }
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *) override { }

private:
    Look m_look;
    QPoint m_grabbedAt;
};

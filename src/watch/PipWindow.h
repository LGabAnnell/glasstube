// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>
class PlayerOverlay;
class VideoSurface;

/// Small floating player. Holds the tab's own video surface while open.
class PipWindow : public QWidget
{
    Q_OBJECT
public:
    /// `quiet`: it appears by itself, so it does not take the keyboard.
    PipWindow(VideoSurface *video, PlayerOverlay *overlay, bool quiet = false);
    static constexpr int edge = 10;
    static Qt::Edges edgesAt(const QPoint &p, const QSize &s);

Q_SIGNALS:
    void closed();

protected:
    void resizeEvent(QResizeEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    void keepAbove();
    VideoSurface *m_video;
    PlayerOverlay *m_overlay;
    bool m_quiet;
};

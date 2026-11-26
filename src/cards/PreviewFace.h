// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class VideoSurface;

/// Poster until the first picture, then the progress line and the speaker.
class PreviewFace : public QWidget
{
public:
    explicit PreviewFace(QWidget *parent);
    QPixmap poster;
    double veil = 1;
    const VideoSurface *video = nullptr;
    QRect speaker() const { return {width() - 34, 4, 30, 30}; }

protected:
    void paintEvent(QPaintEvent *) override;
};

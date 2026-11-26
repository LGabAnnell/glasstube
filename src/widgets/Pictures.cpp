// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Pictures.h"

#include <QPainter>
#include <QPainterPath>

QPixmap Pictures::rounded(const QPixmap &pm, const QSize &size, qreal dpr)
{
    QPixmap out(size * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter g(&out);
    g.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRect(QPoint(), size), 8, 8);
    g.setClipPath(clip);
    g.drawPixmap(0, 0, pm);
    return out;
}

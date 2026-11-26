// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Pictures.h"

#include <QPainter>
#include <QPainterPath>

QPixmap Pictures::rounded(const QPixmap &pm, const QSize &size, qreal dpr, qreal radius)
{
    QPixmap out(size * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter g(&out);
    g.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(QPointF(), size), radius, radius);
    g.setClipPath(clip);
    g.drawPixmap(QRect(QPoint(), size), pm);
    return out;
}

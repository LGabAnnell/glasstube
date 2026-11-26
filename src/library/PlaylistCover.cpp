// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "library/PlaylistCover.h"

#include "media/Thumbnails.h"

#include <QPainter>
#include <QPainterPath>
#include <QPalette>

QPixmap playlistCover(const Playlist &p, QSize s, qreal dpr, const QPalette &pal)
{
    QPixmap pm(s * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    QColor back = pal.color(QPalette::WindowText);
    for (int i = 2; i > 0; --i) { // the sheets behind
        back.setAlpha(i == 2 ? 40 : 75);
        g.setBrush(back);
        g.drawRoundedRect(QRectF(i * 9, 8 - i * 4, s.width() - i * 18, 20), 7, 7);
    }
    const QRect top(0, 8, s.width(), s.height() - 8);
    QPainterPath clip;
    clip.addRoundedRect(top, 9, 9);
    g.setClipPath(clip);
    if (p.videos.isEmpty())
        g.fillRect(top, pal.color(QPalette::AlternateBase));
    else
        g.drawPixmap(top, Thumbnails::self().get(p.videos.first().id, top.size(), dpr));
    g.fillRect(QRect(0, s.height() - 26, s.width(), 26), QColor(0, 0, 0, 160));
    g.setPen(Qt::white);
    g.drawText(QRect(10, s.height() - 26, s.width() - 20, 26), Qt::AlignVCenter | Qt::AlignRight, QObject::tr("%1 videos").arg(p.videos.size()));
    return pm;
}

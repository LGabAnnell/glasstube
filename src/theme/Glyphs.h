// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QIcon>
class QPainter;

/// Line glyphs no installed icon theme provides. Icons follow the palette live.
namespace Glyphs
{
enum Kind { ThumbUp, ThumbDown, Theater, TheaterExit, Pip, PipExit, Captions };
void paint(QPainter *p, Kind k, const QRectF &r, const QColor &c, bool filled);
QIcon icon(Kind k);
/// A theme icon flattened to one color, for use over video.
QPixmap tinted(const QIcon &icon, int size, qreal dpr, const QColor &c);
QIcon theme(const char *name, const char *fallback = nullptr);
}

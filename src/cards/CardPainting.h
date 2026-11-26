// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QColor>
#include <QPalette>
#include <QPixmap>
#include <QString>

class QPainter;
class QWidget;

/// Drawing shared by the card delegate and the views around it.
namespace CardPainting
{
int thumbWidth(int rowWidth);
QColor faded(const QPalette &p);
int drawLines(QPainter *p, const QRectF &r, const QString &text, const QFont &f, int lines);
void drawThumb(QPainter *p, const QRect &r, const QPixmap &pm, bool hover, const QString &badge, bool live, double watched, const QPalette &pal,
               const QWidget *widget = nullptr);
}

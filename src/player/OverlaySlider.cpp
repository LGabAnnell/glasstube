// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/OverlaySlider.h"

#include "player/OverlayButton.h"
#include "player/OverlayStyle.h"
#include "theme/Glyphs.h"

#include <QActionGroup>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QToolTip>
#include <QWindow>

using namespace Qt::StringLiterals;
using OverlayStyle::ink;
using OverlayStyle::pill;

OverlaySlider::OverlaySlider(const qreal *fade, QWidget *parent)
    : QWidget(parent)
    , m_fade(fade)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
}

void OverlaySlider::paintEvent(QPaintEvent *)
{
    if (width() < 14)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(*m_fade);
    p.setPen(Qt::NoPen);
    const double y = height() / 2.0, w = width() - 14.0, x = 7 + w * m_value / 100.0;
    p.setBrush(QColor(255, 255, 255, 80));
    p.drawRoundedRect(QRectF(7, y - 1.5, w, 3), 1.5, 1.5);
    p.setBrush(ink);
    p.drawRoundedRect(QRectF(7, y - 1.5, x - 7, 3), 1.5, 1.5);
    p.drawEllipse(QPointF(x, y), 6, 6);
}

void OverlaySlider::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
        apply(e);
}

void OverlaySlider::apply(QMouseEvent *e)
{
    Q_EMIT moved(qBound(0, qRound((e->position().x() - 7) * 100 / qMax(1, width() - 14)), 100));
}

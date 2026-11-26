// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/OverlayButton.h"

#include "player/OverlaySlider.h"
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

#include <utility>

using namespace Qt::StringLiterals;
using OverlayStyle::ink;
using OverlayStyle::pill;

OverlayButton::Paint OverlayButton::themed(std::function<QIcon()> icon)
{
    return [icon](QPainter *p, const QRectF &r) {
        const int s = 22;
        p->drawPixmap(r.center() - QPointF(s / 2.0, s / 2.0), Glyphs::tinted(icon(), s, p->device()->devicePixelRatioF(), ink));
    };
}

OverlayButton::OverlayButton(const qreal *fade, const QString &tip, Paint glyph, QWidget *parent)
    : QAbstractButton(parent)
    , m_fade(fade)
    , m_glyph(std::move(glyph))
{
    setToolTip(tip);
    setAccessibleName(tip);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setMouseTracking(true);
}

void OverlayButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(*m_fade * (isEnabled() ? 1 : 0.35));
    if (underMouse() && isEnabled()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, isDown() ? 60 : 36));
        p.drawRoundedRect(QRectF(rect()).adjusted(3, 3, -3, -3), 17, 17);
    }
    if (hasFocus()) {
        p.setPen(QPen(ink, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(4, 4, -4, -4), 16, 16);
    }
    m_glyph(&p, rect());
}

void OverlayButton::enterEvent(QEnterEvent *e)
{
    QAbstractButton::enterEvent(e);
    update();
}

void OverlayButton::leaveEvent(QEvent *e)
{
    QAbstractButton::leaveEvent(e);
    update();
}

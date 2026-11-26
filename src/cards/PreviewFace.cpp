// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/PreviewFace.h"

#include "media/VideoSurface.h"
#include "shorts/ShortsView.h"

#include <QNetworkInformation>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTimer>

using namespace Qt::StringLiterals;

PreviewFace::PreviewFace(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
}

void PreviewFace::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath round;
    round.addRoundedRect(rect(), 8, 8);
    p.setClipPath(round);
    if (veil > 0.01) {
        p.setOpacity(veil);
        p.drawPixmap(rect(), poster, poster.rect());
        p.setOpacity(1);
    }
    if (veil > 0.5 || !video)
        return;
    const double k = video->duration() > 0 ? video->position() / video->duration() : 0;
    p.fillRect(QRectF(0, height() - 4, width(), 4), QColor(0, 0, 0, 130));
    p.fillRect(QRectF(0, height() - 4, width() * k, 4), palette().color(QPalette::Highlight));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 150));
    p.drawEllipse(speaker());
    p.setBrush(Qt::white);
    const QPointF c = QRectF(speaker()).center();
    QPainterPath horn;
    horn.moveTo(c + QPointF(-7, -3));
    horn.lineTo(c + QPointF(-4, -3));
    horn.lineTo(c + QPointF(0, -7));
    horn.lineTo(c + QPointF(0, 7));
    horn.lineTo(c + QPointF(-4, 3));
    horn.lineTo(c + QPointF(-7, 3));
    horn.closeSubpath();
    p.drawPath(horn);
    p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
    if (video->muted()) {
        p.drawLine(c + QPointF(3, -3), c + QPointF(8, 3));
        p.drawLine(c + QPointF(8, -3), c + QPointF(3, 3));
    } else {
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(c.x() - 3, c.y() - 5, 10, 10), -60 * 16, 120 * 16);
    }
}

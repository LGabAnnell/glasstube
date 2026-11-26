// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/FloatingPanel.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

FloatingPanel::FloatingPanel(Look look, QWidget *overParent)
    : QWidget(overParent)
    , m_look(look)
{
    setCursor(Qt::ArrowCursor);
    setAutoFillBackground(false);
}

void FloatingPanel::mousePressEvent(QMouseEvent *e)
{
    m_grabbedAt = e->position().toPoint();
    e->accept();
}

void FloatingPanel::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton))
        return;
    const QPoint to = pos() + e->position().toPoint() - m_grabbedAt;
    const QSize room = parentWidget()->size() - size();
    move(qBound(0, to.x(), qMax(0, room.width())), qBound(0, to.y(), qMax(0, room.height())));
}

void FloatingPanel::wheelEvent(QWheelEvent *e)
{
    e->accept();
}

void FloatingPanel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_look == Dark) {
        p.setPen(QColor(255, 255, 255, 40));
        p.setBrush(QColor(16, 16, 18, 215));
    } else {
        QColor back = palette().color(QPalette::Window);
        back.setAlpha(242);
        QColor edge = palette().color(QPalette::WindowText);
        edge.setAlpha(50);
        p.setPen(edge);
        p.setBrush(back);
    }
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Toast.h"

#include "theme/Glyphs.h"
#include "widgets/EmptyState.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

Toast::Toast(QWidget *window)
    : QWidget(window)
{
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(16, 8, 8, 8);
    m_text = new QLabel;
    row->addWidget(m_text);
    m_undo = new QToolButton;
    m_undo->setAutoRaise(true);
    m_undo->setText(tr("Undo"));
    row->addWidget(m_undo);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &QWidget::hide);
    connect(m_undo, &QToolButton::clicked, this, [this] {
        hide();
        if (const auto f = std::exchange(m_action, {}))
            f();
    });
    hide();
}

void Toast::show(const QString &text, const std::function<void()> &undo)
{
    m_text->setText(text);
    m_action = undo;
    m_undo->setVisible(bool(undo));
    settle();
    raise();
    QWidget::show();
    m_timer->start(undo ? 5000 : 2500);
}

void Toast::settle()
{
    m_text->setWordWrap(false);
    const int room = parentWidget()->width() - 40;
    if (m_text->sizeHint().width() + 130 > room)
        m_text->setWordWrap(true);
    m_text->setMaximumWidth(qMax(120, room - 110));
    adjustSize();
    move(20, parentWidget()->height() - height() - 20);
}

void Toast::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = palette().color(QPalette::ToolTipBase);
    c.setAlpha(245);
    QColor edge = palette().color(QPalette::Highlight);
    edge.setAlpha(120);
    p.setPen(edge);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
}

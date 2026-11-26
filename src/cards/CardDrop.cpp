// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/CardDrop.h"

#include "cards/CardMenu.h"
#include "cards/DropEntry.h"
#include "theme/Glyphs.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

CardDrop::CardDrop(QWidget *window, QWidget *from)
    : QWidget(window)
    , m_from(from)
{
    setAttribute(Qt::WA_DeleteOnClose);
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(5, 5, 5, 5);
    col->setSpacing(1);
    hide();
}

QToolButton *CardDrop::add(const char *icon, const QString &text)
{
    auto *b = new DropEntry;
    b->setIcon(Glyphs::theme(icon));
    b->setText(text);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setFocusPolicy(Qt::NoFocus);
    layout()->addWidget(b);
    m_entries << b;
    connect(b, &QToolButton::clicked, this, &QWidget::close, Qt::QueuedConnection);
    return b;
}

void CardDrop::openAt(const QPoint &below, int above)
{
    adjustSize();
    QWidget *w = parentWidget();
    QPoint at(qBound(4, below.x(), qMax(4, w->width() - width() - 4)), below.y());
    if (at.y() + height() > w->height() - 4)
        at.setY(qMax(4, above - height()));
    move(at);
    // What lies behind it, very soft, under a layer of the window's color.
    const QPixmap there = w->grab(geometry());
    m_behind = there.scaled(qMax(1, width() / 12), qMax(1, height() / 12), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_behind.setDevicePixelRatio(1);
    qApp->installEventFilter(this);
    show();
    raise();
}

void CardDrop::hideEvent(QHideEvent *)
{
    qApp->removeEventFilter(this);
    Q_EMIT closed();
}

bool CardDrop::eventFilter(QObject *o, QEvent *e)
{
    auto *w = qobject_cast<QWidget *>(o);
    if (e->type() == QEvent::MouseButtonPress && w && w != this && !isAncestorOf(w) && w != m_from)
        close();
    else if (e->type() == QEvent::Wheel && w && w != this && !isAncestorOf(w))
        close();
    else if ((e->type() == QEvent::Resize || e->type() == QEvent::WindowDeactivate) && o == parentWidget())
        close();
    else if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
        close();
        e->accept(); // only this
        return true;
    }
    return QWidget::eventFilter(o, e);
}

void CardDrop::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath round;
    round.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    p.setClipPath(round);
    p.fillPath(round, palette().color(QPalette::Window));
    if (!m_behind.isNull())
        p.drawPixmap(QRectF(rect()), m_behind, QRectF(m_behind.rect()));
    QColor c = palette().color(QPalette::Window);
    c.setAlphaF(0.82f);
    p.fillPath(round, c);
    p.setClipping(false);
    QColor line = palette().color(QPalette::WindowText);
    line.setAlpha(55);
    p.setPen(line);
    p.drawPath(round);
}

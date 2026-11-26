// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/FlowLayout.h"

#include <QStyle>
#include <QWidget>

FlowLayout::FlowLayout(QWidget *parent, int spacing, Qt::Alignment align)
    : QLayout(parent)
    , m_align(align)
{
    setSpacing(spacing);
    setContentsMargins(0, 0, 0, 0);
}

FlowLayout::~FlowLayout()
{
    qDeleteAll(m_items);
}

QSize FlowLayout::sizeHint() const // all in one row, if there is room
{
    QSize s;
    for (const auto *i : m_items)
        if (!i->isEmpty()) {
            s.rwidth() += i->sizeHint().width() + (s.width() ? spacing() : 0);
            s.setHeight(qMax(s.height(), i->sizeHint().height()));
        }
    return s;
}

QSize FlowLayout::minimumSize() const
{
    QSize s;
    for (const auto *i : m_items)
        if (!i->isEmpty())
            s = s.expandedTo(i->minimumSize());
    return s;
}

void FlowLayout::setGeometry(const QRect &r)
{
    QLayout::setGeometry(r);
    arrange(r, false);
}

int FlowLayout::arrange(const QRect &r, bool dry) const
{
    int y = r.top();
    QList<QLayoutItem *> row;
    int w = 0, h = 0;
    const auto flush = [&] {
        if (!dry) {
            int x = m_align & Qt::AlignRight ? r.right() + 1 - w : r.left();
            for (auto *i : std::as_const(row)) {
                const QSize s = i->sizeHint().boundedTo(QSize(qMax(1, r.width()), 100000));
                const QRect at(x, y + (h - s.height()) / 2, s.width(), s.height());
                i->setGeometry(QStyle::visualRect(parentWidget() ? parentWidget()->layoutDirection() : Qt::LeftToRight, r, at));
                x += s.width() + spacing();
            }
        }
        if (!row.isEmpty())
            y += h + spacing();
        row.clear();
        w = h = 0;
    };
    for (auto *i : m_items) {
        if (i->isEmpty())
            continue;
        const QSize s = i->sizeHint();
        if (!row.isEmpty() && w + spacing() + s.width() > r.width())
            flush();
        w += s.width() + (row.isEmpty() ? 0 : spacing());
        h = qMax(h, s.height());
        row << i;
    }
    flush();
    return qMax(0, y - spacing() - r.top());
}

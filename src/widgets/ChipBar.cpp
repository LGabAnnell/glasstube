// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/ChipBar.h"

#include "widgets/SeeThrough.h"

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

ChipBar::ChipBar(const QStringList &names, QWidget *parent)
    : QWidget(parent)
{
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setFocusPolicy(Qt::NoFocus);
    lay->addWidget(m_area);
    setNames(names);
}

void ChipBar::setNames(const QStringList &names)
{
    auto *box = new QWidget;
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(0, 2, 0, 2);
    auto *group = new QButtonGroup(box);
    m_current = names.value(0);
    for (const QString &n : names) {
        auto *b = new QToolButton;
        b->setText(QString(n).replace(QLatin1Char('&'), QLatin1String("&&")));
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setChecked(n == m_current);
        group->addButton(b);
        row->addWidget(b);
        connect(b, &QToolButton::clicked, this, [this, n, b] {
            m_area->ensureWidgetVisible(b);
            if (m_current == n)
                return;
            m_current = n;
            Q_EMIT picked(n);
        });
    }
    row->addStretch();
    m_area->setWidget(box);
    box->setAutoFillBackground(false);
    setFixedHeight(box->sizeHint().height() + 2);
}

void ChipBar::pick(const QString &name)
{
    const auto all = findChildren<QToolButton *>();
    for (auto *b : all)
        if (QString(b->text()).replace(QLatin1String("&&"), QLatin1String("&")) == name) {
            b->setChecked(true);
            m_current = name;
        }
}

void ChipBar::wheelEvent(QWheelEvent *e)
{
    auto *bar = m_area->horizontalScrollBar();
    if (bar->maximum() == 0) {
        e->ignore();
        return;
    }
    bar->setValue(bar->value() - (e->angleDelta().y() + e->angleDelta().x()) / 2);
}

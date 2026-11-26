// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/TabStrip.h"

#include "theme/Glyphs.h"
#include "widgets/TabBar.h"
#include "widgets/TabEnd.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QToolButton>
#include <QVariantAnimation>

TabStrip::TabStrip(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(2);
    m_bar = new TabBar;
    m_bar->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    row->addWidget(m_bar);
    m_add = new QToolButton;
    m_add->setAutoRaise(true);
    m_add->setIcon(Glyphs::theme("list-add", "tab-new"));
    m_add->setToolTip(tr("New tab (Ctrl+T)"));
    connect(m_add, &QToolButton::clicked, m_bar, &TabBar::newTabRequested);
    row->addWidget(m_add);
    row->addStretch();
}

void TabStrip::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_bar->setAvailable(width() - m_add->sizeHint().width() - 8);
}

void TabStrip::mouseDoubleClickEvent(QMouseEvent *)
{
    Q_EMIT m_bar->newTabRequested();
}

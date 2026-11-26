// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/GlassPane.h"

#include "theme/Glass.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <QWindow>

#include <KWindowEffects>

GlassPane::GlassPane(QPalette::ColorRole role, qreal density, QWidget *parent)
    : QWidget(parent)
    , m_role(role)
    , m_density(density)
{
}

void GlassPane::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (const Glass *g = Glass::of(this))
        p.fillRect(rect(), g->layer(palette(), m_role, m_density));
    else
        p.fillRect(rect(), palette().color(m_role));
}

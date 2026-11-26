// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/GlyphIconEngine.h"

#include "theme/Glyphs.h"

#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

using namespace Qt::StringLiterals;

GlyphIconEngine::GlyphIconEngine(Glyphs::Kind k)
    : m_kind(k)
{
}

void GlyphIconEngine::paint(QPainter *p, const QRect &r, QIcon::Mode mode, QIcon::State state)
{
    const auto group = mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active;
    const QColor c = QGuiApplication::palette().color(group, QPalette::ButtonText);
    Glyphs::paint(p, m_kind, r, c, state == QIcon::On);
}

QPixmap GlyphIconEngine::pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state)
{
    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paint(&p, QRect(QPoint(), size), mode, state);
    return pm;
}

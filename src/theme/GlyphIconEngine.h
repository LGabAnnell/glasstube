// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "theme/Glyphs.h"

#include <QIconEngine>

/// Draws a Glyphs::Kind at any size, in the palette's current text color.
class GlyphIconEngine : public QIconEngine
{
public:
    explicit GlyphIconEngine(Glyphs::Kind k);
    void paint(QPainter *p, const QRect &r, QIcon::Mode mode, QIcon::State state) override;
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override;
    QIconEngine *clone() const override { return new GlyphIconEngine(m_kind); }

private:
    Glyphs::Kind m_kind;
};

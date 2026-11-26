// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/CardSize.h"

#include "theme/Metrics.h"

#include <QClipboard>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>

using namespace Qt::StringLiterals;

CardSize &CardSize::self()
{
    static auto *c = new CardSize;
    return *c;
}

void CardSize::change(double factor)
{
    Metrics::setCardScale(factor == 0 ? 1 : Metrics::cardScale() * factor);
    Q_EMIT changed();
}

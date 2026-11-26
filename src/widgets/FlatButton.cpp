// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/FlatButton.h"

#include "theme/Glyphs.h"
#include "widgets/Toast.h"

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

QToolButton *flatButton(const char *icon, const QString &text, const QString &tip)
{
    auto *b = new QToolButton;
    b->setAutoRaise(true);
    if (icon)
        b->setIcon(Glyphs::theme(icon));
    if (!text.isEmpty()) {
        b->setText(text);
        b->setToolButtonStyle(icon ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonTextOnly);
    }
    b->setToolTip(tip);
    return b;
}

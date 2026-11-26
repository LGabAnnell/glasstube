// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/TabEnd.h"

#include "theme/Glyphs.h"
#include "widgets/TabBar.h"
#include "widgets/TabStrip.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QToolButton>
#include <QVariantAnimation>

using namespace Qt::StringLiterals;

TabEnd::TabEnd(TabBar *bar, int id)
    : QWidget(bar)
{
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    speaker = new QToolButton;
    speaker->setAutoRaise(true);
    speaker->setIconSize({14, 14});
    speaker->setFixedSize(22, 22);
    speaker->setFocusPolicy(Qt::NoFocus);
    speaker->hide();
    row->addWidget(speaker);
    auto *close = new QToolButton;
    close->setAutoRaise(true);
    close->setIcon(Glyphs::theme("window-close-symbolic", "tab-close"));
    close->setIconSize({14, 14});
    close->setFixedSize(22, 22);
    close->setFocusPolicy(Qt::NoFocus);
    close->setToolTip(QObject::tr("Close tab (Ctrl+W)"));
    row->addWidget(close);
    QObject::connect(speaker, &QToolButton::clicked, bar, [bar, id] { Q_EMIT bar->muteRequested(id); });
    QObject::connect(close, &QToolButton::clicked, bar, [bar, id] { Q_EMIT bar->closeRequested(id); });
    adjustSize();
}

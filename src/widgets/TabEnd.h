// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class TabBar;

class QToolButton;

/// Speaker and close button together, at the end of the tab.
class TabEnd : public QWidget
{
public:
    TabEnd(TabBar *bar, int id);
    QToolButton *speaker;
};

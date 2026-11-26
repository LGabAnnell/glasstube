// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>

/// Ctrl+wheel and Ctrl+0 change the size of every card at once.
class CardSize : public QObject
{
    Q_OBJECT
public:
    static CardSize &self();
    void change(double factor); // 0 resets
Q_SIGNALS:
    void changed();
};

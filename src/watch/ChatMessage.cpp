// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/ChatMessage.h"

using namespace Qt::StringLiterals;

QColor roleColor(const QString &role, const QPalette &pal)
{
    const bool dark = pal.color(QPalette::Window).lightness() < 128;
    if (role == "owner"_L1)
        return dark ? QColor(255, 214, 0) : QColor(150, 110, 0);
    if (role == "moderator"_L1)
        return dark ? QColor(110, 160, 255) : QColor(40, 90, 220);
    if (role == "member"_L1)
        return dark ? QColor(80, 200, 120) : QColor(15, 130, 60);
    QColor c = pal.color(QPalette::Text);
    c.setAlphaF(0.72f);
    return c;
}

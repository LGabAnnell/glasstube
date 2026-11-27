// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "settings/Settings.h"

#include <KConfigGroup>
#include <KSharedConfig>

/// How long animations take; all of them follow the desktop's animation speed, and none run when it is set to
/// instant or when Animations is turned off in GlassTube's settings.
namespace Motion
{
/// Scales a duration by Plasma's animation speed (0 turns motion off).
inline int ms(int base)
{
    if (!Settings::Look::animations.get())
        return 0;
    const auto cfg = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
    return int(base * qBound(0.0, cfg->group(QStringLiteral("KDE")).readEntry("AnimationDurationFactor", 1.0), 10.0));
}
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QColor>

/// Everything over the video sits on a picture, so it is white on a dark shade whatever the theme.
namespace OverlayStyle
{
inline const QColor ink {255, 255, 255};
inline const QColor pill {0, 0, 0, 120};
}

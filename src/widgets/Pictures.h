// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QPixmap>

/// Small picture treatments shared by lists and headers.
namespace Pictures
{
/// The picture inside a rectangle with rounded corners, the size given.
QPixmap rounded(const QPixmap &picture, const QSize &size, qreal dpr, qreal radius = 8);
}

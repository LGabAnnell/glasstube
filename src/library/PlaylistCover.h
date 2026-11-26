// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "library/Library.h"

#include <QPixmap>

/// A playlist's picture: its first video on a small stack of sheets, with how many videos it holds.
QPixmap playlistCover(const Playlist &p, QSize size, qreal dpr, const QPalette &palette);

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"
class QMenu;

/// "Save to" entries: the account's playlists when signed in, local ones otherwise.
namespace SaveMenu
{
void fill(QMenu *menu, const Video &v);
}

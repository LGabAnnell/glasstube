#pragma once
#include "data/Sample.h"
class QMenu;

/// "Save to" entries: the account's playlists when signed in, local ones otherwise.
namespace SaveMenu
{
void fill(QMenu *menu, const Video &v);
}

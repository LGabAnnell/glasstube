// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class QListWidget;

/// The playlists kept on this computer; one opens over the page as a folder.
class PlaylistsPage : public Page
{
public:
    PlaylistsPage();

private:
    void fill();
    QListWidget *m_list;
};

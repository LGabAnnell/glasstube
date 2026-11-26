// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class QListWidget;

class PlaylistsPage : public Page
{
public:
    PlaylistsPage();

private:
    void fill();
    QListWidget *m_list;
};

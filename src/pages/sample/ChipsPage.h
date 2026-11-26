// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

/// Home and Explore with made-up videos: chips at the top, a grid below.
class ChipsPage : public Page
{
public:
    ChipsPage(const QString &title, const QStringList &chips, int layout, const QString &key);
};

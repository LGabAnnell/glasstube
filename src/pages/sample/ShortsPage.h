// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

/// Shorts, one at a time, from the feed or from a list a page handed over.
class ShortsPage : public Page
{
public:
    explicit ShortsPage(bool feed);
};

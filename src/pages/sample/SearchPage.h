// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

/// Search results among made-up videos.
class SearchPage : public Page
{
public:
    explicit SearchPage(const QString &query);
};

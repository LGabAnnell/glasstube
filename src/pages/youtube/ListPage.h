// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

/// A YouTube playlist or mix opened as a page.
class ListPage : public Page
{
public:
    ListPage(const QString &handle, const QString &title);
};

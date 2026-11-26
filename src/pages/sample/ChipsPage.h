// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class ChipsPage : public Page
{
public:
    ChipsPage(const QString &title, const QStringList &chips, int layout, const QString &key);
};

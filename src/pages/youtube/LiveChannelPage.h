// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

/// A YouTube channel: its header and its tabs.
class LiveChannelPage : public Page
{
public:
    LiveChannelPage(const QString &id, const QString &name);
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class QListWidget;

class LiveSubscriptionsPage : public Page
{
public:
    LiveSubscriptionsPage();

private:
    void icons();
    QListWidget *m_strip;
};

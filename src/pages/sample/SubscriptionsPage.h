// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/GroupList.h"
#include "pages/Page.h"

class ChipBar;
class GroupList;
class QListWidget;
class QStackedWidget;

/// New videos from made-up subscriptions.
class SubscriptionsPage : public Page
{
public:
    SubscriptionsPage();

private:
    void channels();
    void fill();
    QListWidget *m_strip;
    ChipBar *m_chips;
    GroupList *m_list;
    QStackedWidget *m_stack;
    QString m_channel;
};

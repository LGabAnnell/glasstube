// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/GroupList.h"
#include "pages/Page.h"

class GroupList;
class QLineEdit;
class QStackedWidget;
class QToolButton;

/// What was watched on this computer, by day. Signed in, AccountHistoryPage shows the account's instead.
class HistoryPage : public Page
{
public:
    HistoryPage();

private:
    void fill();
    QLineEdit *m_search;
    QToolButton *m_pause;
    GroupList *m_list;
    QStackedWidget *m_stack;
};

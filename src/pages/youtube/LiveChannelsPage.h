// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class ChannelFeed;
class EmptyState;
class QComboBox;
class QLineEdit;
class QListWidget;
class QStackedWidget;

/// The channels the account subscribes to, sorted and searchable.
class LiveChannelsPage : public Page
{
public:
    LiveChannelsPage();

private:
    void load();
    void icons();
    QLineEdit *m_filter;
    QComboBox *m_sort;
    QListWidget *m_list;
    ChannelFeed *m_view;
    QStackedWidget *m_stack;
    EmptyState *m_empty;
};

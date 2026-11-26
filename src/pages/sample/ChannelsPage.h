// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class ChannelView;
class QComboBox;
class QLineEdit;
class QListWidget;
class QStackedWidget;

class ChannelsPage : public Page
{
public:
    ChannelsPage();

private:
    void fill();
    QLineEdit *m_filter;
    QComboBox *m_sort;
    QListWidget *m_list;
    ChannelView *m_view;
    QStackedWidget *m_stack;
};

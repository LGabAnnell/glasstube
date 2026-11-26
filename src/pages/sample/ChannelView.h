// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class ChannelHeader;
class Page;
class QComboBox;
class QLabel;
class QStackedWidget;
class QTabBar;

/// A made-up channel's header and videos, used by the sample Channels and Subscriptions pages.
class ChannelView : public QWidget
{
public:
    explicit ChannelView(Page *page);
    void show(const QString &channel);

private:
    void subscribed();
    void fill();
    QString m_channel;
    ChannelHeader *m_head;
    QLabel *m_about;
    QTabBar *m_tabs;
    QComboBox *m_sort;
    QStackedWidget *m_stack;
};

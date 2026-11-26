// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/VideoView.h"
#include "model/Video.h"
#include "pages/youtube/FeedView.h"
#include "youtube/ChannelIndex.h"
#include "youtube/ChannelInfo.h"
#include "youtube/Engine.h"

#include <QWidget>

class ChannelHeader;
class ChannelVideos;
class ChipBar;
class Page;
class QComboBox;
class QLabel;
class QLineEdit;
class QMenu;
class QScrollBar;
class QStackedWidget;
class QToolButton;

/// A channel: banner and picture on top, and its tabs.
class ChannelFeed : public QWidget
{
public:
    explicit ChannelFeed(Page *page);

    void show(const QString &id, const QString &name, const QString &image = {}, bool isSubscribed = false);
    ChannelHeader *header() const { return m_head; }

private:
    QWidget *createTools();
    void createPages();
    void connectSearch();
    void subscribe(bool on);
    void setNotified(bool on);
    FeedView *feed(VideoView::Layout layout, FeedView::Mode mode);
    void drop(const QString &tab);
    void fold(QScrollBar *bar, QWidget *of);
    void go(const QString &tab);
    /// Newest and best come as YouTube lists them, at once; anything else needs the whole list.
    void sorted();
    void counted(ChannelVideos *of, int shown, int known, bool reading);
    void search();
    void resetTools();
    void setFilter(const ChannelIndex::Filter &f);
    QMenu *filterMenu();
    void about();
    void bell();
    void menu();
    void details(const QList<FeedGroup> &groups);
    Page *m_page;
    ChannelInfo m_info;
    QString m_id, m_tab, m_playlistsMore;
    QList<Video> m_playlists;
    bool m_asked = false;
    ChannelHeader *m_head;
    ChipBar *m_tabs;
    QComboBox *m_sort;
    QLineEdit *m_search;
    QStackedWidget *m_stack;
    FeedView *m_home;
    ChannelVideos *m_found = nullptr;
    QWidget *m_tools;
    QToolButton *m_filterButton, *m_reset;
    QLabel *m_count;
    QString m_asked_;
    bool m_searching = false;
    ChannelIndex::Filter m_filter;
    QHash<QString, QWidget *> m_made;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "youtube/ChannelIndex.h"
#include "youtube/Engine.h"

#include <QWidget>
class Page;
class EmptyState;
class BusyBar;
class QLabel;
class QProgressBar;
class QScrollBar;
class QStackedWidget;
class VideoModel;
class VideoView;

/// A channel's videos, sorted and filtered; all of them, read as needed.
class ChannelVideos : public QWidget
{
    Q_OBJECT
public:
    ChannelVideos(Page *page, int layout, QWidget *parent = nullptr);
    /// One of the channel's own lists. `each` finishes every video.
    void setList(const QString &listId, std::function<void(Video &)> each);
    /// What YouTube finds in the channel.
    void search(const QString &channelId, const QString &query);
    void arrange(ChannelIndex::Sort sort, const ChannelIndex::Filter &filter);
    QScrollBar *bar() const;
    QList<Video> videos() const;

Q_SIGNALS:
    void counted(int shown, int known, bool reading);

private:
    void fill();
    void more(const QString &handle);
    void take(const Video &v);
    QString m_query;
    QList<ChannelIndex::Entry> m_all, m_late;
    ChannelIndex::Sort m_sort = ChannelIndex::Latest;
    ChannelIndex::Filter m_filter;
    std::function<void(Video &)> m_each;
    bool m_reading = false;
    int m_round = 0, m_request = 0;
    QString m_error;
    BusyBar *m_busy;
    QStackedWidget *m_stack;
    EmptyState *m_state;
    VideoModel *m_model;
    VideoView *m_view;
};

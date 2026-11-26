// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/ChannelVideos.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "pages/Page.h"
#include "widgets/EmptyState.h"

#include <QProgressBar>
#include <QScrollBar>
#include <QStackedWidget>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

ChannelVideos::ChannelVideos(Page *page, int layout, QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);
    m_busy = new QProgressBar;
    m_busy->setRange(0, 0);
    m_busy->setTextVisible(false);
    m_busy->setFixedHeight(4);
    QSizePolicy keep = m_busy->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    m_busy->setSizePolicy(keep);
    m_busy->hide();
    col->addWidget(m_busy);
    m_stack = new QStackedWidget;
    m_model = new VideoModel(this);
    m_view = new VideoView(VideoView::Layout(layout));
    m_view->setModel(m_model);
    page->addVideoView(m_view);
    m_stack->addWidget(m_view);
    m_state = new EmptyState(u"view-filter"_s, {}, {});
    m_stack->addWidget(m_state);
    col->addWidget(m_stack, 1);
}

QScrollBar *ChannelVideos::bar() const
{
    return m_view->verticalScrollBar();
}

QList<Video> ChannelVideos::videos() const
{
    return m_model->videos();
}

void ChannelVideos::setList(const QString &listId, std::function<void(Video &)> each)
{
    m_each = std::move(each);
    m_all.clear();
    m_error.clear();
    m_reading = true;
    const int round = ++m_round;
    m_busy->show();
    fill();
    ChannelIndex::self().get(
        listId, this,
        [this, round](const QList<ChannelIndex::Entry> &list) {
            if (round != m_round)
                return;
            m_all = list;
            if (m_each)
                for (auto &e : m_all)
                    m_each(e.video);
            if (bar()->value() <= 2 || m_model->rowCount() == 0) // not under one's eyes
                fill();
            else
                Q_EMIT counted(m_model->rowCount(), int(m_all.size()), m_reading);
        },
        [this, round](const QString &error) {
            if (round != m_round)
                return;
            m_reading = false;
            m_error = error;
            m_busy->hide();
            fill();
        });
}

void ChannelVideos::search(const QString &channelId, const QString &query)
{
    Engine::self().cancel(m_request);
    m_each = nullptr;
    m_query = query.simplified();
    m_late.clear();
    m_all.clear();
    m_error.clear();
    m_reading = true;
    const int round = ++m_round;
    m_busy->show();
    fill();
    auto handle = std::make_shared<QString>();
    m_request = Engine::self().groups(
        u"channelSearch"_s, {{u"channelId"_s, channelId}, {u"query"_s, query}}, this,
        [this, round, handle](const QList<FeedGroup> &groups) {
            if (round != m_round)
                return;
            for (const FeedGroup &g : groups) {
                for (const Video &v : g.items)
                    take(v);
                *handle = g.more ? g.handle : QString();
            }
            fill();
        },
        [this, round, handle](const QString &error) {
            if (round != m_round)
                return;
            if (!error.isEmpty() && error != "Nothing here."_L1)
                m_error = error;
            more(*handle);
        });
}

/// Lists that do not name what was looked for come after the videos that do.
void ChannelVideos::take(const Video &v)
{
    if (v.kind == Video::Channel)
        return;
    const auto words = m_query.split(' '_L1, Qt::SkipEmptyParts);
    const bool late
        = v.kind == Video::List && std::none_of(words.begin(), words.end(), [&](const QString &w) { return v.title.contains(w, Qt::CaseInsensitive); });
    (late ? m_late : m_all) << ChannelIndex::from(v);
}

/// Enough of what is found that sorting it means something.
void ChannelVideos::more(const QString &handle)
{
    const int round = m_round;
    if (handle.isEmpty() || m_all.size() >= 240) {
        m_all += std::exchange(m_late, {});
        m_reading = false;
        m_busy->hide();
        fill();
        return;
    }
    const auto before = m_all.size() + m_late.size();
    auto next = std::make_shared<QString>();
    m_request = Engine::self().groups(
        u"more"_s, {{u"group"_s, handle}}, this,
        [this, round, next](const QList<FeedGroup> &groups) {
            if (round != m_round)
                return;
            for (const FeedGroup &g : groups) {
                for (const Video &v : g.items)
                    take(v);
                *next = g.more ? g.handle : QString();
            }
            if (bar()->value() <= 2 || m_sort == ChannelIndex::Latest)
                fill();
        },
        [this, round, next, before](const QString &) {
            if (round == m_round)
                more(m_all.size() + m_late.size() > before ? *next : QString());
        });
}

void ChannelVideos::arrange(ChannelIndex::Sort sort, const ChannelIndex::Filter &filter)
{
    m_sort = sort;
    m_filter = filter;
    m_view->scrollToTop();
    fill();
}

void ChannelVideos::fill()
{
    const auto list = ChannelIndex::arrange(m_all, m_sort, m_filter);
    const auto &now = m_model->videos();
    bool starts = list.size() >= now.size() && !now.isEmpty();
    for (qsizetype i = 0; i < now.size() && starts; ++i)
        starts = now[i].id == list[i].id && now[i].title == list[i].title;
    if (starts) // only longer: nothing moves
        m_model->append(list.mid(now.size()));
    else
        m_model->setVideos(list);
    if (list.isEmpty()) {
        if (m_reading)
            m_state->set(u"view-filter"_s, m_all.isEmpty() ? tr("Looking…") : tr("Nothing so far"),
                         m_all.isEmpty() ? QString() : tr("%1 looked through").arg(m_all.size()));
        else if (!m_error.isEmpty())
            m_state->set(u"dialog-warning"_s, tr("Could not load this"), m_error);
        else
            m_state->set(u"view-filter"_s, tr("Nothing found"), m_filter.active() ? tr("Try a wider filter.") : QString());
    }
    m_stack->setCurrentIndex(list.isEmpty());
    Q_EMIT counted(int(list.size()), int(m_all.size()), m_reading);
}

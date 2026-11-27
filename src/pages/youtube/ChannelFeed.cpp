// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/ChannelFeed.h"

#include "cards/Shelf.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "notifications/Notifier.h"
#include "pages/ChannelVideos.h"
#include "pages/GroupList.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveHomePage.h"
#include "pages/youtube/LiveSearchPage.h"
#include "shorts/ShortsPool.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "widgets/ChannelHeader.h"
#include "widgets/ChipBar.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "widgets/RichText.h"
#include "widgets/SeeThrough.h"
#include "youtube/ChannelIndex.h"
#include "youtube/ChannelInfo.h"
#include "youtube/Engine.h"

#include <QActionGroup>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

ChannelFeed::ChannelFeed(Page *page)
    : m_page(page)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(4, 2, 0, 0);
    col->setSpacing(4);
    m_head = new ChannelHeader;
    col->addWidget(m_head);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(6, 0, 8, 0);
    m_tabs = new ChipBar({tr("Home")});
    row->addWidget(m_tabs, 1);
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search this channel"));
    m_search->addAction(Glyphs::theme("search"), QLineEdit::LeadingPosition);
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(80);
    m_search->setMaximumWidth(Metrics::px(240));
    row->addWidget(m_search);
    col->addLayout(row);
    auto *find = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_F), this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    col->addWidget(createTools());
    m_stack = new QStackedWidget;
    col->addWidget(m_stack, 1);
    createPages();
    connectSearch();
}

/// Sorting and filters, shown on tabs that list videos.
QWidget *ChannelFeed::createTools()
{
    m_tools = new QWidget;
    auto *flow = new FlowLayout(m_tools, 4);
    m_sort = new QComboBox;
    m_sort->addItems({tr("Latest"), tr("Popular"), tr("Oldest"), tr("Longest"), tr("Shortest"), tr("A–Z")});
    m_sort->setToolTip(tr("Sort"));
    m_sort->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    flow->addWidget(m_sort);
    m_filterButton = flatButton("view-filter", tr("Filter"));
    m_filterButton->setPopupMode(QToolButton::InstantPopup);
    m_filterButton->setMenu(filterMenu());
    flow->addWidget(m_filterButton);
    m_reset = flatButton("edit-clear", tr("Clear filters"));
    connect(m_reset, &QToolButton::clicked, this, [this] { setFilter({}); });
    flow->addWidget(m_reset);
    m_count = new QLabel;
    m_count->setForegroundRole(QPalette::PlaceholderText);
    m_count->setMargin(6);
    flow->addWidget(m_count);
    m_reset->hide();
    m_tools->hide();
    return m_tools;
}

void ChannelFeed::createPages()
{
    m_home = feed(VideoView::Grid, FeedView::Rows);
    m_home->onGroups = [this](const QList<FeedGroup> &groups) { details(groups); };
    m_stack->addWidget(m_home);
    connect(m_tabs, &ChipBar::picked, this, [this](const QString &n) { go(n); });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { sorted(); });
}

/// Searching waits for a pause in typing; an emptied field goes back to the tab.
void ChannelFeed::connectSearch()
{
    auto *typing = new QTimer(this);
    typing->setSingleShot(true);
    typing->setInterval(450);
    connect(typing, &QTimer::timeout, this, [this] { search(); });
    connect(m_search, &QLineEdit::textEdited, this, [typing](const QString &t) {
        if (t.trimmed().size() >= 2)
            typing->start();
        else
            typing->stop();
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this, typing] {
        typing->stop();
        search();
    });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (t.isEmpty() && m_found && m_stack->currentWidget() == m_found)
            go(m_tab);
    });
    connect(m_head, &ChannelHeader::aboutWanted, this, [this] {
        m_tabs->pick(tr("About"));
        go(tr("About"));
    });
    connect(m_head, &ChannelHeader::subscribeClicked, this, &ChannelFeed::subscribe);

    connect(m_head->bell(), &QToolButton::clicked, this, &ChannelFeed::setNotified);

    connect(m_head->more(), &QToolButton::clicked, this, [this] { menu(); });
}

/// Signed out, subscribing asks to sign in first.
void ChannelFeed::subscribe(bool on)
{
    if (!Engine::self().signedIn()) { // a local profile: kept on this computer
        Library::self().setSubscribed(m_id, on, m_info.name);
        m_head->setSubscribed(on);
        if (on)
            Hero::burst(m_head->subscribe(), palette().color(QPalette::Highlight));
        return;
    }
    m_head->setSubscribed(on);
    if (on)
        Hero::burst(m_head->subscribe(), palette().color(QPalette::Highlight));
    Engine::self().act(u"subscribe"_s, {{u"channelId"_s, m_id}, {u"on"_s, on}}, [self = QPointer(this), on, id = m_id](const QString &error) {
        ShortsPool::self().forgetChannels();
        if (self && !error.isEmpty() && self->m_id == id)
            self->m_head->setSubscribed(!on);
    });
}

/// The bell: notifications about this channel, or none.
void ChannelFeed::setNotified(bool on)
{
    auto o = NotifyOptions::load();
    o.muted.removeAll(m_info.name);
    if (!on)
        o.muted << m_info.name;
    o.save();
    bell();
}

void ChannelFeed::show(const QString &id, const QString &name, const QString &image, bool isSubscribed)
{
    m_id = id;
    m_asked = false;
    m_playlists.clear();
    m_playlistsMore.clear();
    m_info = {};
    m_info.id = id;
    m_info.name = name;
    m_info.avatar = image.isEmpty() ? Thumbnails::self().channelPicture(id) : image;
    const QSignalBlocker b(m_search);
    m_search->clear();
    const auto all = m_made.keys();
    for (const QString &k : all)
        drop(k);
    m_head->setCompact(false);
    m_head->setInfo(m_info);
    m_head->setSubscribed(isSubscribed || (!Engine::self().signedIn() && Library::self().subscribed(id)));
    bell();
    const QStringList tabs {tr("Home"), tr("Videos"), tr("Shorts"), tr("Live"), tr("Playlists"), tr("About")};
    m_tabs->setNames(id.startsWith("UC"_L1) ? tabs : QStringList {tr("Home")});
    m_tab = tr("Home");
    m_asked_.clear();
    m_searching = false;
    resetTools();
    m_stack->setCurrentWidget(m_home);
    if (id.startsWith("item:"_L1)) // known only by how to open it
        m_home->load(u"open"_s, {{u"item"_s, id.mid(5)}});
    else
        m_home->load(u"channel"_s, {{u"channelId"_s, id}});
    if (id.startsWith("UC"_L1))
        ChannelInfo::get(id, this, [this, id](const ChannelInfo &c, const QString &error) {
            if (id != m_id || !error.isEmpty())
                return;
            m_info = c;
            if (!c.avatar.isEmpty())
                Thumbnails::self().rememberChannel(id, c.avatar);
            m_head->setInfo(c);
            bell();
            if (c.tabs.isEmpty())
                return;
            QStringList have {tr("Home")}; // only what this channel has
            const QList<QPair<QString, QString>> known {
                {u"Videos"_s, tr("Videos")}, {u"Shorts"_s, tr("Shorts")}, {u"Live"_s, tr("Live")}, {u"Playlists"_s, tr("Playlists")}};
            for (const auto &[theirs, ours] : known)
                if (c.tabs.contains(theirs))
                    have << ours;
            have << tr("About");
            m_tabs->setNames(have);
            m_tabs->pick(have.contains(m_tab) ? m_tab : tr("Home"));
        });
}

FeedView *ChannelFeed::feed(VideoView::Layout layout, FeedView::Mode mode)
{
    auto *f = new FeedView(m_page, layout, mode);
    fold(f->list()->area()->verticalScrollBar(), f);
    return f;
}

void ChannelFeed::drop(const QString &tab)
{
    if (QWidget *w = m_made.take(tab)) {
        m_stack->removeWidget(w);
        w->deleteLater();
    }
}

void ChannelFeed::fold(QScrollBar *bar, QWidget *of)
{
    connect(bar, &QScrollBar::valueChanged, this, [this, of, bar](int v) {
        if (m_stack->currentWidget() != of)
            return;
        if (v <= 1)
            m_head->setCompact(false);
        else if (v > 40 && bar->maximum() > m_head->foldable() + 120) // or folding would scroll it back up
            m_head->setCompact(true);
    });
}

void ChannelFeed::go(const QString &tab)
{
    m_tab = tab;
    m_searching = false;
    m_asked_.clear();
    m_head->setCompact(false);
    const bool many = tab == tr("Videos") || tab == tr("Shorts") || tab == tr("Live");
    m_sort->setItemText(0, tr("Latest"));
    m_tools->setVisible(many);
    if (tab == tr("Home")) {
        m_stack->setCurrentWidget(m_home);
    } else if (tab == tr("About")) {
        about();
    } else if (many) {
        sorted();
    } else {
        if (!m_made.contains(tab)) {
            auto *f = feed(VideoView::Grid, FeedView::Flat);
            m_made[tab] = f;
            m_stack->addWidget(f);
            f->emptyTitle = tr("No playlists");
            FeedGroup g;
            g.items = m_playlists;
            g.handle = m_playlistsMore;
            g.more = !m_playlistsMore.isEmpty();
            f->put({g});
        }
        m_stack->setCurrentWidget(m_made[tab]);
    }
}

void ChannelFeed::sorted()
{
    const auto sort = ChannelIndex::Sort(m_sort->currentIndex());
    if (m_searching) {
        m_found->arrange(sort, m_filter);
        return;
    }
    const bool shorts = m_tab == tr("Shorts"), live = m_tab == tr("Live");
    const auto each = [shorts, name = m_info.name, id = m_id](Video &v) {
        if (!v.id.isEmpty())
            v.kind = Video::Video_;
        v.listId.clear();
        v.shorts = shorts;
        if (v.channel.isEmpty())
            v.channel = name;
        if (v.channelId.isEmpty())
            v.channelId = id;
    };
    if (sort <= ChannelIndex::Popular && !m_filter.active()) {
        const bool best = sort == ChannelIndex::Popular;
        const QString kind = live ? (best ? u"UUPV"_s : u"UULV"_s) : shorts ? (best ? u"UUPS"_s : u"UUSH"_s) : best ? u"UULP"_s : u"UULF"_s;
        const QString key = m_tab + '/'_L1 + kind;
        if (!m_made.contains(key)) {
            auto *f = feed(shorts ? VideoView::Portrait : VideoView::Grid, FeedView::Flat);
            m_made[key] = f;
            m_stack->addWidget(f);
            f->each = each;
            f->emptyTitle = tr("Nothing here yet");
            f->load(u"channel"_s, {{u"channelId"_s, u"VL"_s + kind + m_id.mid(2)}});
        }
        m_count->clear();
        m_stack->setCurrentWidget(m_made[key]);
        return;
    }
    const QString key = m_tab + u"/all"_s;
    if (!m_made.contains(key)) {
        auto *v = new ChannelVideos(m_page, shorts ? VideoView::Portrait : VideoView::Grid);
        m_made[key] = v;
        m_stack->addWidget(v);
        fold(v->bar(), v);
        connect(v, &ChannelVideos::counted, this, [this, v](int shown, int known, bool reading) { counted(v, shown, known, reading); });
        v->arrange(sort, m_filter);
        v->setList((live ? u"UULV"_s : shorts ? u"UUSH"_s : u"UULF"_s) + m_id.mid(2), each);
    }
    auto *v = static_cast<ChannelVideos *>(m_made[key]);
    m_stack->setCurrentWidget(v);
    v->arrange(sort, m_filter);
}

void ChannelFeed::counted(ChannelVideos *of, int shown, int known, bool reading)
{
    if (m_stack->currentWidget() != of)
        return;
    m_count->setText(reading              ? tr("%1 of %2 so far…").arg(shown).arg(known)
                         : shown == known ? tr("%1 videos").arg(shown)
                                          : tr("%1 of %2 videos").arg(shown).arg(known));
    m_count->adjustSize();
    m_tools->updateGeometry();
}

void ChannelFeed::search()
{
    const QString q = m_search->text().trimmed();
    if (q.isEmpty() || m_id.isEmpty())
        return;
    if (!m_found) {
        m_found = new ChannelVideos(m_page, VideoView::Compact);
        m_stack->addWidget(m_found);
        fold(m_found->bar(), m_found);
        connect(m_found, &ChannelVideos::counted, this, [this](int shown, int known, bool reading) { counted(m_found, shown, known, reading); });
    }
    if (m_asked_ == q && m_stack->currentWidget() == m_found)
        return;
    m_asked_ = q;
    m_searching = true;
    m_sort->setItemText(0, tr("Relevance"));
    if (m_stack->currentWidget() != m_found) {
        const QSignalBlocker b(m_sort);
        m_sort->setCurrentIndex(0);
    }
    m_stack->setCurrentWidget(m_found);
    m_tools->show();
    m_found->arrange(ChannelIndex::Sort(m_sort->currentIndex()), m_filter);
    m_found->search(m_id, q);
}

void ChannelFeed::resetTools()
{
    const QSignalBlocker b(m_sort);
    m_sort->setCurrentIndex(0);
    m_sort->setItemText(0, tr("Latest"));
    m_filter = {};
    m_reset->hide();
    m_filterButton->setText(tr("Filter"));
    m_count->clear();
    m_tools->hide();
}

void ChannelFeed::setFilter(const ChannelIndex::Filter &f)
{
    m_filter = f;
    const int n = (f.shortest || f.longest) + (f.youngest || f.oldest) + (f.views > 0) + (f.watched != ChannelIndex::Filter::Any);
    m_filterButton->setText(n ? tr("Filter (%1)").arg(n) : tr("Filter"));
    m_reset->setVisible(n > 0);
    sorted();
}

QMenu *ChannelFeed::filterMenu()
{
    auto *m = new QMenu(this);
    connect(m, &QMenu::aboutToShow, this, [this, m] {
        m->clear();
        using F = ChannelIndex::Filter;
        const auto choice = [&](const QString &title, const QList<QPair<QString, std::function<void(F &)>>> &items, auto same) {
            m->addSection(title);
            auto *group = new QActionGroup(m);
            for (const auto &[text, set] : items) {
                F with = m_filter;
                set(with);
                auto *a = m->addAction(text);
                a->setCheckable(true);
                group->addAction(a);
                a->setChecked(same(with, m_filter));
                connect(a, &QAction::triggered, this, [this, with] { setFilter(with); });
            }
        };
        const auto length = [](int from, int to) {
            return [from, to](F &f) {
                f.shortest = from;
                f.longest = to;
            };
        };
        const auto age = [](int from, int to) {
            return [from, to](F &f) {
                f.youngest = from;
                f.oldest = to;
            };
        };
        if (m_tab != tr("Shorts"))
            choice(tr("Length"),
                   {{tr("Any length"), length(0, 0)},
                    {tr("Under 4 minutes"), length(0, 239)},
                    {tr("4–20 minutes"), length(240, 1200)},
                    {tr("20–60 minutes"), length(1200, 3600)},
                    {tr("Over an hour"), length(3601, 0)}},
                   [](const F &a, const F &b) { return a.shortest == b.shortest && a.longest == b.longest; });
        choice(tr("Uploaded"),
               {{tr("Any time"), age(0, 0)},
                {tr("This week"), age(0, 7)},
                {tr("This month"), age(0, 31)},
                {tr("This year"), age(0, 365)},
                {tr("1–5 years ago"), age(365, 5 * 365)},
                {tr("Over 5 years ago"), age(5 * 365, 0)}},
               [](const F &a, const F &b) { return a.youngest == b.youngest && a.oldest == b.oldest; });
        const auto views = [](qint64 n) { return [n](F &f) { f.views = n; }; };
        choice(tr("Views"), {{tr("Any number"), views(0)}, {tr("Over 10K"), views(10000)}, {tr("Over 100K"), views(100000)}, {tr("Over 1M"), views(1000000)}},
               [](const F &a, const F &b) { return a.views == b.views; });
        const auto seen = [](F::Watched w) { return [w](F &f) { f.watched = w; }; };
        choice(tr("Watched here"),
               {{tr("All"), seen(F::Any)}, {tr("Not watched"), seen(F::Not)}, {tr("Started"), seen(F::Started)}, {tr("Watched"), seen(F::Done)}},
               [](const F &a, const F &b) { return a.watched == b.watched; });
    });
    return m;
}

void ChannelFeed::about()
{
    const QString tab = tr("About");
    drop(tab);
    auto *area = new QScrollArea;
    seeThrough(area);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *box = new QWidget;
    auto *col = new QVBoxLayout(box);
    col->setContentsMargins(14, 8, 14, 14);
    col->setSpacing(10);
    auto *text = new RichText;
    col->addWidget(text);
    auto *links = new QWidget;
    auto *lc = new QVBoxLayout(links);
    lc->setContentsMargins(0, 0, 0, 0);
    col->addWidget(links);
    auto *facts = new QLabel;
    facts->setWordWrap(true);
    facts->setTextFormat(Qt::PlainText);
    facts->setTextInteractionFlags(Qt::TextSelectableByMouse);
    col->addWidget(facts);
    col->addStretch();
    area->setWidget(box);
    box->setAutoFillBackground(false);
    m_made[tab] = area;
    m_stack->addWidget(area);
    m_stack->setCurrentWidget(area);
    const auto fill = [text, links, lc, facts](const ChannelInfo &c) {
        text->setPlain(c.description.trimmed());
        text->setVisible(!c.description.trimmed().isEmpty());
        for (const auto &[title, url] : c.links) {
            auto *l = new RichText;
            l->setPlain((title.isEmpty() ? QString() : title + u"\n"_s) + url);
            lc->addWidget(l);
        }
        links->setVisible(!c.links.isEmpty());
        QStringList lines;
        for (const QString &s : {c.handle.isEmpty() ? QString() : u"youtube.com/"_s + c.handle, c.country, c.joined, c.subscribers, c.videos, c.views})
            if (!s.isEmpty())
                lines << s;
        facts->setText(lines.join('\n'_L1));
    };
    fill(m_info);
    if (!m_info.whole)
        ChannelInfo::about(m_info, area, [this, fill, id = m_id](const ChannelInfo &c, const QString &error) {
            if (id != m_id || !error.isEmpty())
                return;
            m_info = c;
            fill(c);
        });
}

void ChannelFeed::bell()
{
    const bool on = !NotifyOptions::load().muted.contains(m_info.name);
    m_head->bell()->setChecked(on);
    m_head->bell()->setIcon(Glyphs::theme(on ? "notifications" : "notifications-disabled", "notifications"));
    m_head->bell()->setToolTip(on ? tr("You are notified about this channel") : tr("Not notified about this channel"));
}

void ChannelFeed::menu()
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    if (m_id.startsWith("UC"_L1)) {
        Video all;
        all.kind = Video::List;
        all.listId = u"UULF"_s + m_id.mid(2);
        all.title = tr("%1: Videos").arg(m_info.name);
        all.channel = m_info.name;
        connect(m->addAction(Glyphs::theme("media-playback-start"), tr("All videos as a playlist")), &QAction::triggered, this,
                [this, all] { PlaylistFolder::open(this, all); });
        connect(m->addAction(Glyphs::theme("view-list-text"), tr("Save transcripts of the videos shown…")), &QAction::triggered, this, [this] {
            QList<Video> v;
            QList<Video> shown;
            if (const auto *f = dynamic_cast<FeedView *>(m_stack->currentWidget()))
                shown = f->videos();
            else if (const auto *c = qobject_cast<ChannelVideos *>(m_stack->currentWidget()))
                shown = c->videos();
            for (const Video &x : std::as_const(shown))
                if (x.kind == Video::Video_ && !x.id.isEmpty() && !x.live && !x.upcoming)
                    v << x;
            if (!v.isEmpty())
                TranscriptMenu::askAll(window(), v, m_info.name);
        });
        m->addSeparator();
    }
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy link")), &QAction::triggered, this, [this] {
        QGuiApplication::clipboard()->setText(m_info.handle.isEmpty() ? u"https://www.youtube.com/channel/"_s + m_id
                                                                      : u"https://www.youtube.com/"_s + m_info.handle);
    });
    m->popup(m_head->more()->mapToGlobal(QPoint(0, m_head->more()->height())));
}

void ChannelFeed::details(const QList<FeedGroup> &groups)
{
    for (const FeedGroup &g : groups) {
        for (const Video &v : g.items)
            if (v.kind == Video::List && !v.listId.isEmpty()
                && std::none_of(m_playlists.begin(), m_playlists.end(), [&](const Video &x) { return x.listId == v.listId; }))
                m_playlists << v;
        if (g.more && !g.items.isEmpty() && std::all_of(g.items.begin(), g.items.end(), [](const Video &v) { return v.kind == Video::List; }))
            m_playlistsMore = g.handle;
    }
    if (m_asked || !Engine::self().signedIn())
        return;
    for (const FeedGroup &g : groups) // whether one is subscribed is known to its videos
        for (const Video &v : g.items)
            if (v.kind == Video::Video_) {
                m_asked = true;
                Engine::self().call(u"metadata"_s, {{u"videoId"_s, v.id}}, this, [this, id = m_id](const QJsonObject &o, const QString &error) {
                    if (error.isEmpty() && id == m_id && o["channelId"_L1].toString() == id)
                        m_head->setSubscribed(Engine::self().signedIn() ? o["subscribed"_L1].toBool() : Library::self().subscribed(id));
                });
                return;
            }
}

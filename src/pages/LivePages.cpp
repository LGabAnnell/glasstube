// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// Pages fed by SmartTube's engine.
#include "app/PlaylistFolder.h"
#include "data/Library.h"
#include "data/Settings.h"
#include "dialogs/SignInDialog.h"
#include "dialogs/TranscriptMenu.h"
#include "pages/ChannelVideos.h"
#include "pages/Pages.h"
#include "services/ChannelIndex.h"
#include "services/ChannelInfo.h"
#include "services/Engine.h"
#include "services/Notifier.h"
#include "services/Recommender.h"
#include "services/ShortsPool.h"
#include "services/Subscribed.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "theme/Metrics.h"
#include "widgets/ChannelHeader.h"
#include "widgets/Common.h"
#include "widgets/FlowLayout.h"
#include "widgets/RichText.h"
#include "widgets/Shelf.h"
#include "widgets/VideoCards.h"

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

#include <memory>
using namespace Qt::StringLiterals;

namespace
{
/// Loads a section, shows it as it arrives, continues while scrolling, and handles
/// loading, empty, error and signed-out states.
class FeedView : public QWidget
{
public:
    enum Mode { Flat, Titles, Days, Rows }; // Rows: each group sideways
    FeedView(Page *page, VideoView::Layout layout, Mode mode)
        : m_page(page)
        , m_layout(layout)
        , m_mode(mode)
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
        m_list = new GroupList;
        m_state = new EmptyState({}, {}, {});
        m_stack->addWidget(m_list);
        m_stack->addWidget(m_state);
        col->addWidget(m_stack, 1);
        auto *bar = m_list->area()->verticalScrollBar();
        const auto more = [this, bar] {
            if (bar->maximum() - bar->value() < 600)
                loadMore();
        };
        connect(bar, &QScrollBar::valueChanged, this, more);
        connect(bar, &QScrollBar::rangeChanged, this, more);
    }

    bool needsAccount = false, removable = false;
    QString emptyTitle = tr("Nothing here"), emptyHint;
    std::function<void(const QList<FeedGroup> &)> onGroups;
    std::function<void(VideoView *, int)> onRemove;

    void load(const QString &method, const QJsonObject &params)
    {
        m_method = method;
        m_params = params;
        reload();
    }

    void reload()
    {
        auto &e = Engine::self();
        e.cancel(m_request);
        m_list->clear();
        m_views.clear();
        m_tail.clear();
        m_videos.clear();
        m_loadingMore = false;
        m_stack->setCurrentIndex(0);
        if (onStart)
            onStart();
        m_busy->show();
        if (!e.known()) { // accounts are still being read
            connect(&e, &Engine::accountsChanged, this, [this] { reload(); }, Qt::SingleShotConnection);
            return;
        }
        if (needsAccount && !e.signedIn()) {
            m_busy->hide();
            askToSignIn(tr("Sign in to see this"), tr("This page comes from your YouTube account."));
            return;
        }
        m_request = e.groups(
            m_method, m_params, this, [this](const QList<FeedGroup> &g) { add(g); },
            [this](const QString &error) {
                m_busy->hide();
                if (!m_videos.isEmpty())
                    return;
                if (afterFailure) {
                    std::exchange(afterFailure, nullptr)();
                    afterFirst = nullptr;
                    if (!Engine::self().signedIn()) { // a word about signing in, above what there is without it
                        auto *b = flatButton("user-identity", tr("Sign in for YouTube’s own recommendations"));
                        connect(b, &QToolButton::clicked, this, [this] { (new SignInDialog(window()))->open(); });
                        m_list->addWidget(b);
                    }
                    return;
                }
                if (!error.isEmpty() && error != "Nothing here."_L1) {
                    m_state->set(u"dialog-warning"_s, tr("Could not load this"), error);
                    m_state->setAction(tr("Try again"), [this] { reload(); });
                } else {
                    m_state->set(u"view-media-playlist"_s, emptyTitle, emptyHint);
                    m_state->setAction({}, {});
                    if (m_method == "section"_L1 && m_params["name"_L1] == "home"_L1 && !Engine::self().signedIn()) {
                        askToSignIn(tr("No recommendations yet"),
                                    tr("YouTube only recommends videos here when you are signed in. Explore and search work without an account."));
                        return;
                    }
                }
                m_stack->setCurrentIndex(1);
            });
    }

    const QList<Video> &videos() const { return m_videos; }
    /// Shows these instead of asking; more of the last one comes while scrolling.
    void put(const QList<FeedGroup> &groups)
    {
        if (std::all_of(groups.begin(), groups.end(), [](const FeedGroup &g) { return g.items.isEmpty(); })) {
            m_state->set(u"view-media-playlist"_s, emptyTitle, emptyHint);
            m_stack->setCurrentIndex(1);
            return;
        }
        add(groups);
    }
    std::function<void(Video &)> each; // looks at every one before it is shown
    GroupList *list() const { return m_list; }
    /// Called with an emptied list, before anything is asked for.
    std::function<void()> onStart;
    std::function<void()> afterFirst; // once, when the first rows are there
    std::function<void()> afterFailure; // once, when there will be none
    std::function<bool(const FeedGroup &)> onShorts; // true: taken care of

    Shelf *shelf(const QString &title, VideoView::Layout layout)
    {
        auto *s = new Shelf(title, layout);
        m_page->addVideoView(s->view());
        m_list->addWidget(s);
        return s;
    }

private:
    void askToSignIn(const QString &title, const QString &hint)
    {
        m_state->set(u"user-identity"_s, title, hint);
        m_state->setAction(tr("Sign in…"), [this] { (new SignInDialog(window()))->open(); });
        m_stack->setCurrentIndex(1);
    }

    VideoView *view(const QString &title)
    {
        if (m_views.contains(title))
            return m_views[title];
        VideoView *v = m_list->add(title, {}, m_layout, removable);
        m_page->addVideoView(v);
        if (removable)
            connect(v, &VideoView::removeRequested, this, [this, v](int row) {
                if (onRemove)
                    onRemove(v, row);
            });
        m_views[title] = v;
        return v;
    }

    static QString day(const Video &v)
    {
        // The engine only gives words ("3 hours ago"); anything unrecognized stays in one group.
        static const QRegularExpression today(u"\\b(second|minute|hour)s?\\b"_s), one(u"\\b1 day\\b"_s), days(u"\\bdays\\b"_s),
            older(u"\\b(week|month|year)s?\\b"_s);
        const QString t = v.age + ' '_L1 + v.views;
        return v.live || v.upcoming || t.contains(today) ? tr("Today")
            : t.contains(one)                            ? tr("Yesterday")
            : t.contains(days)                           ? tr("This week")
            : t.contains(older)                          ? tr("Earlier")
                                                         : QString();
    }

    void row(const FeedGroup &g)
    {
        const auto all = [&](auto f) { return std::all_of(g.items.begin(), g.items.end(), f); };
        if (g.title.isEmpty() && std::none_of(g.items.begin(), g.items.end(), [](const Video &v) { return v.kind == Video::Video_; }))
            return; // links to the channel's own pages
        const auto layout = all([](const Video &x) { return x.shorts; })   ? VideoView::Portrait
            : all([](const Video &x) { return x.kind == Video::Channel; }) ? VideoView::People
                                                                           : m_layout;
        auto *s = shelf(g.title, layout);
        s->setVideos(g.items);
        if (!g.more)
            return;
        auto handle = std::make_shared<QString>(g.handle);
        connect(s, &Shelf::nearEnd, s, [this, s, handle] {
            if (handle->isEmpty() || s->count() > 300)
                return;
            const int before = s->count();
            Engine::self().groups(
                u"more"_s, {{u"group"_s, std::exchange(*handle, QString())}}, s,
                [this, s, handle](const QList<FeedGroup> &more) {
                    for (const FeedGroup &m : more) {
                        s->append(m.items);
                        m_videos += m.items;
                        *handle = m.more ? m.handle : QString();
                    }
                },
                [s, handle, before](const QString &error) {
                    if (!error.isEmpty() || s->count() == before)
                        handle->clear();
                });
        });
    }

    void add(QList<FeedGroup> groups)
    {
        if (each)
            for (FeedGroup &g : groups)
                for (Video &v : g.items)
                    each(v);
        for (const FeedGroup &g : std::as_const(groups)) {
            m_videos += g.items;
            if (m_mode == Rows) {
                if (!g.items.isEmpty())
                    row(g);
                continue;
            }
            if (m_mode == Titles) {
                if (g.items.isEmpty())
                    continue;
                const auto all = [&](auto f) { return std::all_of(g.items.begin(), g.items.end(), f); };
                if (all([](const Video &x) { return x.shorts; })) {
                    if (!onShorts || !onShorts(g))
                        shelf(g.title.isEmpty() ? tr("Shorts") : g.title, VideoView::Portrait)->setVideos(g.items);
                    continue;
                }
                const auto layout = all([](const Video &x) { return x.kind == Video::Channel; }) ? VideoView::People : m_layout;
                VideoView *v = m_list->add(g.title, g.items, layout, removable);
                m_page->addVideoView(v);
                if (g.more) {
                    auto *b = flatButton("arrow-down", tr("Show more"));
                    m_list->addWidget(b);
                    connect(b, &QToolButton::clicked, this, [this, v, b, handle = std::make_shared<QString>(g.handle)] {
                        b->setEnabled(false);
                        Engine::self().groups(
                            u"more"_s, {{u"group"_s, *handle}}, b,
                            [this, v, b, handle](const QList<FeedGroup> &more) {
                                for (const FeedGroup &m : more) {
                                    static_cast<VideoModel *>(v->model())->append(m.items);
                                    m_videos += m.items;
                                    *handle = m.handle;
                                    b->setVisible(m.more && !m.items.isEmpty());
                                }
                            },
                            [b](const QString &error) {
                                b->setEnabled(true);
                                if (!error.isEmpty())
                                    b->hide();
                            });
                    });
                }
            } else {
                m_tail = g.more ? g.handle : QString();
                for (const Video &x : g.items)
                    static_cast<VideoModel *>(view(m_mode == Days ? day(x) : QString())->model())->append({x});
            }
        }
        if (onGroups)
            onGroups(groups);
        if (afterFirst && !m_videos.isEmpty())
            std::exchange(afterFirst, nullptr)(), afterFailure = nullptr;
    }

    void loadMore()
    {
        if (m_tail.isEmpty() || m_loadingMore || m_videos.size() > 2000)
            return;
        m_loadingMore = true;
        m_busy->show();
        const QString from = std::exchange(m_tail, QString());
        const qsizetype before = m_videos.size();
        m_request = Engine::self().groups(
            u"more"_s, {{u"group"_s, from}}, this, [this](const QList<FeedGroup> &g) { add(g); },
            [this, before](const QString &error) {
                m_loadingMore = false;
                m_busy->hide();
                if (!error.isEmpty() || m_videos.size() == before)
                    m_tail.clear(); // the end
            });
    }

    Page *m_page;
    VideoView::Layout m_layout;
    Mode m_mode;
    QString m_method, m_tail;
    QJsonObject m_params;
    QProgressBar *m_busy;
    QStackedWidget *m_stack;
    GroupList *m_list;
    EmptyState *m_state;
    QHash<QString, VideoView *> m_views;
    QList<Video> m_videos;
    int m_request = 0;
    bool m_loadingMore = false;
};

class FeedPage : public Page
{
public:
    FeedPage(const QString &title, const QString &name, VideoView::Layout layout, FeedView::Mode mode, bool account = false)
        : Page(title)
    {
        feed = new FeedView(this, layout, mode);
        feed->needsAccount = account;
        body()->addWidget(feed, 1);
        feed->load(u"section"_s, {{u"name"_s, name}});
    }
    using Page::addHeader;
    FeedView *feed;
};

/// YouTube's own rows, and around them what can be picked up again, Shorts, and picks from what was watched here.
class LiveHomePage : public Page
{
public:
    LiveHomePage()
        : Page(tr("Home"))
    {
        m_feed = new FeedView(this, VideoView::Grid, FeedView::Titles);
        body()->addWidget(m_feed, 1);
        m_feed->onStart = [this] { begin(); };
        m_feed->onShorts = [this](const FeedGroup &g) { // YouTube's Shorts join the row that is there
            ShortsPool::self().offer(g.items, true); // chosen for this person: the player begins with them
            if (!m_shorts)
                return false;
            add(m_shorts, g.items);
            return true;
        };
        m_feed->load(u"section"_s, {{u"name"_s, u"home"_s}});
        connect(&Library::self(), &Library::progressChanged, this, [this] { m_stale = true; });
    }

protected:
    void showEvent(QShowEvent *e) override
    {
        Page::showEvent(e);
        if (std::exchange(m_stale, false) && m_continue)
            refreshContinue();
    }

private:
    static bool on(const char *key) { return appSettings().value(QLatin1String(key), true).toBool(); }
    Shelf *shelf(const QString &title, VideoView::Layout layout)
    {
        auto *s = m_feed->shelf(title, layout);
        s->hide(); // until there is something in it
        return s;
    }
    static void add(Shelf *s, const QList<Video> &v)
    {
        QSet<QString> have;
        for (const Video &x : s->model()->videos())
            have.insert(x.id);
        QList<Video> more;
        for (const Video &x : v)
            if (!x.id.isEmpty() && !have.contains(x.id)) {
                have.insert(x.id);
                more << x;
            }
        if (!more.isEmpty())
            s->append(more);
        s->setVisible(s->count() > 0);
    }
    void refreshContinue()
    {
        const auto list = Library::self().continueWatching();
        m_continue->setVideos(list);
        m_continue->setVisible(!list.isEmpty());
    }
    void begin()
    {
        m_continue = m_shorts = m_next = nullptr;
        m_token.clear();
        if (on("home/continue")) {
            m_continue = shelf(tr("Continue watching"), VideoView::Grid);
            connect(m_continue->view(), &VideoView::removeRequested, this,
                    [this](int row) { Library::self().forgetProgress(m_continue->model()->videos().value(row).id); });
            refreshContinue();
        }
        const auto &lib = Library::self();
        if (lib.queueAt() + 1 < lib.queue().size()) {
            m_next = shelf(tr("Next in your queue"), VideoView::Grid);
            add(m_next, lib.queue().mid(lib.queueAt() + 1, 20));
        }
        const auto rest = [this] {
            if (on("home/shorts")) {
                m_shorts = shelf(tr("Shorts"), VideoView::Portrait);
                connect(m_shorts->more(tr("See all")), &QToolButton::clicked, this, [this] { Q_EMIT openSection(u"Shorts"_s); });
                connect(m_shorts, &Shelf::nearEnd, this, [this] { moreShorts(); });
                moreShorts();
            }
            if (on("home/picks"))
                picks();
            if (on("home/different"))
                different();
        };
        m_feed->afterFirst = rest; // below YouTube's first rows
        m_feed->afterFailure = rest;
    }
    void moreShorts()
    {
        if (m_asking || !m_shorts || m_shorts->count() > 120)
            return;
        m_asking = true;
        QJsonObject p;
        if (!m_token.isEmpty())
            p[u"token"_s] = m_token;
        Engine::self().call(
            u"shortsFeed"_s, p, m_shorts,
            [this](const QJsonObject &o, const QString &) {
                m_asking = false;
                m_token = o["next"_L1].toString();
            },
            [this](const QJsonValue &part) {
                QList<Video> list;
                for (const auto &x : part.toArray()) {
                    Video v = Engine::parseVideo(x.toObject());
                    v.kind = Video::Video_;
                    v.shorts = true;
                    list << v;
                }
                ShortsPool::self().offer(list, false);
                add(m_shorts, list);
            });
    }
    /// "Because you watched X", and the best of the channels watched most.
    void picks()
    {
        const auto seen = Library::self().seen();
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        int rows = 0;
        QSet<QString> channels;
        for (const auto &s : seen) {
            if (s.fraction < 0.6 || channels.contains(s.video.channel) || rows >= 2)
                continue;
            channels.insert(s.video.channel);
            ++rows;
            auto *row = shelf(tr("Because you watched “%1”").arg(s.video.title.left(60)), VideoView::Grid);
            Engine::self().call(u"metadata"_s, {{u"videoId"_s, s.video.id}}, row, [row, seen, now](const QJsonObject &o, const QString &error) {
                if (!error.isEmpty())
                    return;
                QList<Video> all;
                for (const FeedGroup &g : Engine::parseGroups(o["suggestions"_L1]))
                    all += g.items;
                add(row, Recommender::rank(all, seen, now, 18));
            });
        }
        if (Engine::self().signedIn()) {
            auto *row = shelf(tr("New from channels you watch"), VideoView::Grid);
            Engine::self().groups(
                u"section"_s, {{u"name"_s, u"subscriptions"_s}}, row,
                [row, seen, now](const QList<FeedGroup> &groups) {
                    QList<Video> all;
                    for (const FeedGroup &g : groups)
                        all += g.items;
                    add(row, Recommender::rank(all, seen, now, 18));
                },
                [](const QString &) { });
        }
    }
    void different()
    {
        static const char *const places[] = {"gaming", "music", "news", "sports"};
        auto *row = shelf(tr("Something different"), VideoView::Grid);
        const auto seen = Library::self().seen();
        Engine::self().groups(
            u"section"_s, {{u"name"_s, QLatin1String(places[QDate::currentDate().dayOfYear() % 4])}}, row,
            [row, seen](const QList<FeedGroup> &groups) {
                QList<Video> all;
                for (const FeedGroup &g : groups)
                    all += g.items;
                if (row->count() < 18)
                    add(row, Recommender::different(all, seen, 18));
            },
            [](const QString &) { });
    }
    FeedView *m_feed;
    QPointer<Shelf> m_continue, m_shorts, m_next;
    QString m_token;
    bool m_asking = false, m_stale = false;
};

class ExplorePage : public Page
{
public:
    ExplorePage()
        : Page(tr("Explore"))
    {
        const QStringList names {tr("Music"), tr("Gaming"), tr("Live"), tr("News"), tr("Sports"), tr("Kids")};
        const QStringList keys {u"music"_s, u"gaming"_s, u"live"_s, u"news"_s, u"sports"_s, u"kids"_s};
        auto *chips = new ChipBar(names);
        body()->addWidget(chips);
        auto *feed = new FeedView(this, VideoView::Grid, FeedView::Titles);
        body()->addWidget(feed, 1);
        connect(chips, &ChipBar::picked, this, [=](const QString &n) { feed->load(u"section"_s, {{u"name"_s, keys.value(names.indexOf(n))}}); });
        feed->load(u"section"_s, {{u"name"_s, keys.first()}});
    }
};

class LiveSearchPage : public Page
{
public:
    explicit LiveSearchPage(const QString &query)
        : Page(tr("Results for “%1”").arg(query))
    {
        // Bits from SearchOptions in SmartTube's MediaServiceCore.
        auto *filters = new QWidget;
        auto *row = new FlowLayout(filters, 4);
        const auto combo = [&](std::initializer_list<std::pair<QString, int>> items) {
            auto *c = new QComboBox;
            for (const auto &[text, bit] : items)
                c->addItem(text, bit);
            row->addWidget(c);
            m_filters << c;
        };
        combo({{tr("Everything"), 0}, {tr("Videos"), 1 << 8}, {tr("Channels"), 1 << 9}, {tr("Playlists"), 1 << 10}, {tr("Movies"), 1 << 11}});
        combo({{tr("Any date"), 0}, {tr("Last hour"), 1}, {tr("Today"), 2}, {tr("This week"), 4}, {tr("This month"), 8}, {tr("This year"), 16}});
        combo({{tr("Any length"), 0}, {tr("Under 4 minutes"), 32}, {tr("4–20 minutes"), 64}, {tr("Over 20 minutes"), 128}});
        combo({{tr("Any feature"), 0}, {tr("Live"), 1 << 12}, {u"4K"_s, 1 << 13}, {u"HDR"_s, 1 << 14}});
        combo({{tr("Relevance"), 0}, {tr("Upload date"), 1 << 16}, {tr("View count"), 1 << 17}, {tr("Rating"), 1 << 18}});
        body()->addWidget(filters);
        m_feed = new FeedView(this, VideoView::Compact, FeedView::Flat);
        m_feed->emptyTitle = tr("Nothing found");
        m_feed->emptyHint = tr("Try other words or wider filters.");
        body()->addWidget(m_feed, 1);
        const auto go = [this, query] {
            int options = 0;
            for (auto *c : std::as_const(m_filters))
                options |= c->currentData().toInt();
            m_feed->load(u"search"_s, {{u"query"_s, query}, {u"options"_s, options}});
            if (options == 0)
                playlists(query);
        };
        for (auto *c : std::as_const(m_filters))
            connect(c, &QComboBox::currentIndexChanged, this, go);
        go();
    }

private:
    /// YouTube puts few or none among the first results; some always belong there.
    void playlists(const QString &query)
    {
        const int round = ++m_round;
        Engine::self().groups(
            u"search"_s, {{u"query"_s, query}, {u"options"_s, 1 << 10}}, this,
            [this, round](const QList<FeedGroup> &groups) {
                if (round != m_round || !m_lists.isEmpty())
                    return;
                for (const FeedGroup &g : groups)
                    for (const Video &v : g.items)
                        if (v.kind == Video::List && !v.listId.isEmpty() && m_lists.size() < 12)
                            m_lists << v;
                mixIn();
            },
            [](const QString &) { });
        m_lists.clear();
        m_feed->onGroups = [this](const QList<FeedGroup> &) { mixIn(); };
    }
    void mixIn()
    {
        VideoView *view = m_feed->findChild<VideoView *>();
        auto *model = view ? qobject_cast<VideoModel *>(view->model()) : nullptr;
        if (m_lists.isEmpty() || !model || model->rowCount() < 4)
            return;
        QSet<QString> have;
        for (const Video &v : model->videos())
            if (v.kind == Video::List)
                have.insert(v.listId);
        int row = 2,
            added = int(std::count_if(model->videos().begin(), model->videos().begin() + qMin<qsizetype>(14, model->videos().size()),
                                      [](const Video &v) { return v.kind == Video::List; }));
        for (const Video &v : std::exchange(m_lists, {})) {
            if (added >= 4 || row > model->rowCount())
                break;
            if (have.contains(v.listId))
                continue;
            model->insert(row, {v});
            ++added;
            row += 4;
        }
        m_feed->onGroups = nullptr;
    }
    int m_round = 0;
    QList<Video> m_lists;
    QList<QComboBox *> m_filters;
    FeedView *m_feed;
};

class LiveSubscriptionsPage : public Page
{
public:
    LiveSubscriptionsPage()
        : Page(tr("Subscriptions"))
    {
        m_strip = new QListWidget;
        seeThrough(m_strip);
        m_strip->setViewMode(QListView::IconMode);
        m_strip->setFlow(QListView::LeftToRight);
        m_strip->setWrapping(false);
        m_strip->setMovement(QListView::Static);
        m_strip->setIconSize({52, 52});
        m_strip->setGridSize({104, 88});
        m_strip->setFixedHeight(94);
        m_strip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_strip->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_strip->setTextElideMode(Qt::ElideRight);
        m_strip->hide();
        body()->addWidget(m_strip);
        auto *feed = new FeedView(this, VideoView::Grid, FeedView::Days);
        feed->needsAccount = true;
        feed->emptyTitle = tr("No subscriptions yet");
        feed->emptyHint = tr("Subscribe to a channel and its videos show up here.");
        body()->addWidget(feed, 1);
        feed->load(u"section"_s, {{u"name"_s, u"subscriptions"_s}});
        connect(m_strip, &QListWidget::itemClicked, this,
                [this](QListWidgetItem *i) { Q_EMIT openSection(u"Channel:%1|%2"_s.arg(i->data(Qt::UserRole).toString(), i->text())); });
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this] { icons(); });
        if (Engine::self().signedIn())
            Subscribed::self().get(false, this, [this](const QList<Video> &list, const QString &) {
                for (const Video &c : list)
                    if (c.kind == Video::Channel && m_strip->count() < 60) {
                        auto *i = new QListWidgetItem(c.title, m_strip);
                        i->setData(Qt::UserRole, c.channelId);
                        i->setData(Qt::UserRole + 1, c.image);
                        i->setToolTip(c.title);
                        i->setTextAlignment(Qt::AlignHCenter);
                    }
                m_strip->setVisible(m_strip->count() > 0);
                icons();
            });
    }

private:
    void icons()
    {
        for (int i = 0; i < m_strip->count(); ++i) {
            auto *it = m_strip->item(i);
            it->setIcon(QIcon(Thumbs::self().avatar(it->data(Qt::UserRole + 1).toString(), it->text(), 52, devicePixelRatioF())));
        }
    }
    QListWidget *m_strip;
};

/// A channel: banner and picture on top, and its tabs.
class ChannelFeed : public QWidget
{
public:
    explicit ChannelFeed(Page *page)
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
        col->addWidget(m_tools);
        m_stack = new QStackedWidget;
        col->addWidget(m_stack, 1);
        m_home = feed(VideoView::Grid, FeedView::Rows);
        m_home->onGroups = [this](const QList<FeedGroup> &groups) { details(groups); };
        m_stack->addWidget(m_home);
        connect(m_tabs, &ChipBar::picked, this, [this](const QString &n) { go(n); });
        connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { sorted(); });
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
        connect(m_head, &ChannelHeader::subscribeClicked, this, [this](bool on) {
            if (!Engine::self().signedIn()) {
                m_head->setSubscribed(false);
                (new SignInDialog(window()))->open();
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
        });
        connect(m_head->bell(), &QToolButton::clicked, this, [this](bool on) {
            auto o = NotifyOptions::load();
            o.muted.removeAll(m_info.name);
            if (!on)
                o.muted << m_info.name;
            o.save();
            bell();
        });
        connect(m_head->more(), &QToolButton::clicked, this, [this] { menu(); });
    }

    void show(const QString &id, const QString &name, const QString &image = {}, bool isSubscribed = false)
    {
        m_id = id;
        m_asked = false;
        m_playlists.clear();
        m_playlistsMore.clear();
        m_info = {};
        m_info.id = id;
        m_info.name = name;
        m_info.avatar = image.isEmpty() ? Thumbs::self().channelPicture(id) : image;
        const QSignalBlocker b(m_search);
        m_search->clear();
        const auto all = m_made.keys();
        for (const QString &k : all)
            drop(k);
        m_head->setCompact(false);
        m_head->setInfo(m_info);
        m_head->setSubscribed(isSubscribed);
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
                    Thumbs::self().rememberChannel(id, c.avatar);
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
    ChannelHeader *header() const { return m_head; }

private:
    FeedView *feed(VideoView::Layout layout, FeedView::Mode mode)
    {
        auto *f = new FeedView(m_page, layout, mode);
        fold(f->list()->area()->verticalScrollBar(), f);
        return f;
    }
    void drop(const QString &tab)
    {
        if (QWidget *w = m_made.take(tab)) {
            m_stack->removeWidget(w);
            w->deleteLater();
        }
    }
    void fold(QScrollBar *bar, QWidget *of)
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
    void go(const QString &tab)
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
    /// Newest and best come as YouTube lists them, at once; anything else needs the whole list.
    void sorted()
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
    void counted(ChannelVideos *of, int shown, int known, bool reading)
    {
        if (m_stack->currentWidget() != of)
            return;
        m_count->setText(reading              ? tr("%1 of %2 so far…").arg(shown).arg(known)
                             : shown == known ? tr("%1 videos").arg(shown)
                                              : tr("%1 of %2 videos").arg(shown).arg(known));
        m_count->adjustSize();
        m_tools->updateGeometry();
    }
    void search()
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
    void resetTools()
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
    void setFilter(const ChannelIndex::Filter &f)
    {
        m_filter = f;
        const int n = (f.shortest || f.longest) + (f.youngest || f.oldest) + (f.views > 0) + (f.watched != ChannelIndex::Filter::Any);
        m_filterButton->setText(n ? tr("Filter (%1)").arg(n) : tr("Filter"));
        m_reset->setVisible(n > 0);
        sorted();
    }
    QMenu *filterMenu()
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
            choice(tr("Views"),
                   {{tr("Any number"), views(0)}, {tr("Over 10K"), views(10000)}, {tr("Over 100K"), views(100000)}, {tr("Over 1M"), views(1000000)}},
                   [](const F &a, const F &b) { return a.views == b.views; });
            const auto seen = [](F::Watched w) { return [w](F &f) { f.watched = w; }; };
            choice(tr("Watched here"),
                   {{tr("All"), seen(F::Any)}, {tr("Not watched"), seen(F::Not)}, {tr("Started"), seen(F::Started)}, {tr("Watched"), seen(F::Done)}},
                   [](const F &a, const F &b) { return a.watched == b.watched; });
        });
        return m;
    }
    void about()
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
    void bell()
    {
        const bool on = !NotifyOptions::load().muted.contains(m_info.name);
        m_head->bell()->setChecked(on);
        m_head->bell()->setIcon(Glyphs::theme(on ? "notifications" : "notifications-disabled", "notifications"));
        m_head->bell()->setToolTip(on ? tr("You are notified about this channel") : tr("Not notified about this channel"));
    }
    void menu()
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
    void details(const QList<FeedGroup> &groups)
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
                            m_head->setSubscribed(o["subscribed"_L1].toBool());
                    });
                    return;
                }
    }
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

class LiveChannelPage : public Page
{
public:
    LiveChannelPage(const QString &id, const QString &name)
        : Page({})
    {
        auto *v = new ChannelFeed(this);
        body()->addWidget(v, 1);
        v->show(id, name);
    }
};

class LiveChannelsPage : public Page
{
public:
    LiveChannelsPage()
        : Page(tr("Channels"))
    {
        auto *split = new QSplitter;
        split->setChildrenCollapsible(false);
        auto *left = new QWidget;
        auto *col = new QVBoxLayout(left);
        col->setContentsMargins(0, 0, 4, 6);
        m_filter = new QLineEdit;
        m_filter->setPlaceholderText(tr("Filter channels"));
        m_filter->setClearButtonEnabled(true);
        col->addWidget(m_filter);
        m_sort = new QComboBox;
        m_sort->addItem(tr("New content first"), u"new"_s);
        m_sort->addItem(tr("A–Z"), u"name"_s);
        col->addWidget(m_sort);
        m_list = new QListWidget;
        seeThrough(m_list);
        m_list->setIconSize({36, 36});
        col->addWidget(m_list);
        split->addWidget(left);
        m_view = new ChannelFeed(this);
        m_stack = new QStackedWidget;
        m_empty = new EmptyState(u"im-user"_s, tr("Loading…"), {});
        m_stack->addWidget(m_view);
        m_stack->addWidget(m_empty);
        m_stack->setCurrentIndex(1);
        split->addWidget(m_stack);
        split->setStretchFactor(1, 1);
        split->setSizes({240, 800});
        adaptSplit(split, 190);
        body()->addWidget(split, 1);
        connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { load(); });
        connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
            for (int i = 0; i < m_list->count(); ++i)
                m_list->item(i)->setHidden(!m_list->item(i)->text().contains(t, Qt::CaseInsensitive));
        });
        connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *i) {
            if (i) {
                m_stack->setCurrentIndex(0);
                m_view->show(i->data(Qt::UserRole).toString(), i->data(Qt::UserRole + 2).toString(), i->data(Qt::UserRole + 1).toString(), true);
            }
        });
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this] { icons(); });
        if (Engine::self().known())
            load();
        else
            connect(&Engine::self(), &Engine::accountsChanged, this, [this] { load(); }, Qt::SingleShotConnection);
    }

private:
    void load()
    {
        m_list->clear();
        m_stack->setCurrentIndex(1);
        if (!Engine::self().signedIn()) {
            m_empty->set(u"user-identity"_s, tr("Sign in to see your channels"), {});
            m_empty->setAction(tr("Sign in…"), [this] { (new SignInDialog(window()))->open(); });
            return;
        }
        Subscribed::self().get(m_sort->currentIndex() == 1, this, [this](const QList<Video> &list, const QString &error) {
            m_list->clear();
            for (const Video &c : list) {
                auto *i = new QListWidgetItem(c.fresh ? c.title + u"  •"_s : c.title, m_list);
                i->setData(Qt::UserRole, c.channelId.isEmpty() ? u"item:"_s + c.handle : c.channelId);
                i->setData(Qt::UserRole + 1, c.image);
                i->setData(Qt::UserRole + 2, c.title);
                i->setSizeHint({0, 46});
            }
            icons();
            if (m_list->count())
                m_list->setCurrentRow(0);
            else
                m_empty->set(u"im-user"_s, tr("No channels"), error.isEmpty() ? tr("Channels you subscribe to are listed here.") : error);
        });
    }
    void icons()
    {
        for (int i = 0; i < m_list->count(); ++i) {
            auto *it = m_list->item(i);
            it->setIcon(QIcon(Thumbs::self().avatar(it->data(Qt::UserRole + 1).toString(), it->data(Qt::UserRole + 2).toString(), 36, devicePixelRatioF())));
        }
    }
    QLineEdit *m_filter;
    QComboBox *m_sort;
    QListWidget *m_list;
    ChannelFeed *m_view;
    QStackedWidget *m_stack;
    EmptyState *m_empty;
};

class ListPage : public Page
{
public:
    ListPage(const QString &handle, const QString &title)
        : Page(title)
    {
        auto *play = flatButton("media-playback-start", tr("Play all"));
        auto *shuffle = flatButton("media-playlist-shuffle", tr("Shuffle"));
        addHeader(play);
        addHeader(shuffle);
        auto *feed = new FeedView(this, VideoView::Compact, FeedView::Flat);
        body()->addWidget(feed, 1);
        feed->load(u"open"_s, {{u"item"_s, handle}});
        const auto start = [this, feed](bool mix) {
            QList<Video> v;
            for (const Video &x : feed->videos())
                if (x.kind == Video::Video_)
                    v << x;
            if (v.isEmpty())
                return;
            Library::self().playAll(v, mix);
            Q_EMIT openVideo(Library::self().queue().first(), false);
        };
        connect(play, &QToolButton::clicked, this, [start] { start(false); });
        connect(shuffle, &QToolButton::clicked, this, [start] { start(true); });
    }
};
}

Page *Page::createLive(const QString &s)
{
    const QString arg = s.mid(s.indexOf(':'_L1) + 1);
    if (s == "Home"_L1) {
        return new LiveHomePage;
    }
    if (s == "Explore"_L1)
        return new ExplorePage;
    if (s == "Subscriptions"_L1)
        return new LiveSubscriptionsPage;
    if (s == "Channels"_L1)
        return new LiveChannelsPage;
    if (s.startsWith("Channel:"_L1) && arg.contains('|'_L1))
        return new LiveChannelPage(arg.section('|'_L1, 0, 0), arg.section('|'_L1, 1));
    if (s.startsWith("List:"_L1))
        return new ListPage(arg.section('|'_L1, 0, 0), arg.section('|'_L1, 1));
    if (s.startsWith("Search:"_L1))
        return new LiveSearchPage(arg);
    if (s == "Notifications"_L1) {
        auto *p = new FeedPage(tr("Notifications"), u"notifications"_s, VideoView::Compact, FeedView::Flat, true);
        p->feed->emptyTitle = tr("No notifications");
        return p;
    }
    if (s == "Playlists"_L1 && Engine::self().signedIn()) {
        auto *p = new FeedPage(tr("Playlists"), u"playlists"_s, VideoView::Grid, FeedView::Flat, true);
        auto *add = flatButton("list-add", tr("New playlist"));
        p->addHeader(add);
        connect(add, &QToolButton::clicked, p, [p] {
            bool ok = false;
            const QString n = QInputDialog::getText(p, tr("New playlist"), tr("Name:"), QLineEdit::Normal, {}, &ok).trimmed();
            if (ok && !n.isEmpty())
                Engine::self().act(u"playlistCreate"_s, {{u"name"_s, n}}, [f = QPointer<QWidget>(p->feed), feed = p->feed](const QString &e) {
                    if (f && e.isEmpty())
                        feed->reload();
                });
        });
        return p;
    }
    if (s == "History"_L1 && Engine::self().signedIn()) {
        auto *p = new FeedPage(tr("History"), u"history"_s, VideoView::Compact, FeedView::Flat, true);
        p->feed->removable = true;
        p->feed->onRemove = [](VideoView *v, int row) {
            auto *m = static_cast<VideoModel *>(v->model());
            const Video x = m->videos().value(row);
            Engine::self().act(u"notInterested"_s, {{u"item"_s, x.handle}}, [v = QPointer(v), m, row, id = x.id](const QString &error) {
                if (v && error.isEmpty() && m->videos().value(row).id == id)
                    m->removeAt(row);
            });
        };
        auto *pause = flatButton("media-playback-pause", Library::self().historyPaused() ? tr("Paused") : tr("Pause"),
                                 tr("Stop recording what you watch, on all your devices"));
        pause->setCheckable(true);
        pause->setChecked(Library::self().historyPaused());
        p->addHeader(pause);
        connect(pause, &QToolButton::toggled, p, [pause](bool on) {
            pause->setText(on ? tr("Paused") : tr("Pause"));
            Library::self().setHistoryPaused(on);
            Engine::self().act(u"historyEnable"_s, {{u"on"_s, !on}});
        });
        auto *clear = flatButton("edit-clear-history", tr("Clear…"));
        p->addHeader(clear);
        connect(clear, &QToolButton::clicked, p, [p] {
            auto *q
                = new QMessageBox(QMessageBox::Warning, tr("Clear watch history?"),
                                  tr("This clears the watch history of your YouTube account on every device. It cannot be undone."), QMessageBox::Cancel, p);
            q->setAttribute(Qt::WA_DeleteOnClose);
            QPushButton *go = q->addButton(tr("Clear history"), QMessageBox::DestructiveRole);
            q->setDefaultButton(QMessageBox::Cancel);
            connect(go, &QPushButton::clicked, p, [p] {
                Engine::self().act(u"historyClear"_s, {}, [f = QPointer<QWidget>(p->feed), feed = p->feed](const QString &) {
                    if (f)
                        feed->reload();
                });
            });
            q->open();
        });
        return p;
    }
    return nullptr; // Queue and Downloads are the same; signed out, so are local playlists and history
}

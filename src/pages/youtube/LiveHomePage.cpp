// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/LiveHomePage.h"

#include "cards/Shelf.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"
#include "settings/Settings.h"
#include "shorts/ShortsPool.h"
#include "widgets/ChannelHeader.h"
#include "youtube/Engine.h"
#include "youtube/Recommender.h"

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

LiveHomePage::LiveHomePage()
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

void LiveHomePage::showEvent(QShowEvent *e)
{
    Page::showEvent(e);
    if (std::exchange(m_stale, false) && m_continue)
        refreshContinue();
}

bool LiveHomePage::on(const char *key)
{
    return appSettings().value(QLatin1String(key), true).toBool();
}

Shelf *LiveHomePage::shelf(const QString &title, VideoView::Layout layout)
{
    auto *s = m_feed->shelf(title, layout);
    s->hide(); // until there is something in it
    return s;
}

void LiveHomePage::add(Shelf *s, const QList<Video> &v)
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

void LiveHomePage::refreshContinue()
{
    const auto list = Library::self().continueWatching();
    m_continue->setVideos(list);
    m_continue->setVisible(!list.isEmpty());
}

void LiveHomePage::begin()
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

void LiveHomePage::moreShorts()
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

void LiveHomePage::picks()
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

void LiveHomePage::different()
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

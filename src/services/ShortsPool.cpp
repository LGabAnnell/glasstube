// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "services/ShortsPool.h"

#include "data/Library.h"
#include "data/Settings.h"
#include "services/Engine.h"
#include "services/StreamResolver.h"
#include "services/Subscribed.h"
#include "services/YouTube.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkInformation>
#include <QNetworkReply>
#include <QPointer>
#include <QXmlStreamReader>

#include <algorithm>
#include <memory>
using namespace Qt::StringLiterals;

static int s_width = 520;

ShortsPool &ShortsPool::self()
{
    static auto *p = new ShortsPool;
    return *p;
}

ShortsPool::ShortsPool()
    : m_net(new QNetworkAccessManager(this))
{
    connect(&Engine::self(), &Engine::accountsChanged, this, &ShortsPool::forgetChannels);
}

ShortsPool::Source ShortsPool::source()
{
    return appSettings().value("shorts/source").toString() == "subscriptions"_L1 ? Subscriptions : Recommended;
}

void ShortsPool::setSource(Source s)
{
    appSettings().setValue("shorts/source", s == Subscriptions ? u"subscriptions"_s : u"recommended"_s);
}

bool ShortsPool::ahead()
{
    if (!Engine::live() || !appSettings().value("shorts/ahead", true).toBool())
        return false;
    static const bool known = QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Metered);
    return !known || !QNetworkInformation::instance()->isMetered();
}

int ShortsPool::width()
{
    return s_width;
}

void ShortsPool::setWidth(int px)
{
    s_width = qBound(240, px, 2160);
}

void ShortsPool::warm()
{
    if (!ahead() || m_asking || source() != Recommended)
        return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (m_at && now - m_at > 2 * 3600) { // addresses and handles go stale
        m_general.clear();
        m_personal.clear();
        m_token.clear();
        m_prepared.clear();
    }
    if (count() >= 4) {
        prepare();
        return;
    }
    m_asking = true;
    m_at = now;
    QJsonObject p;
    if (!m_token.isEmpty())
        p[u"token"_s] = m_token;
    Engine::self().call(
        u"shortsFeed"_s, p, this,
        [this](const QJsonObject &o, const QString &error) {
            m_asking = false;
            if (error.isEmpty())
                m_token = o["next"_L1].toString();
            prepare();
        },
        [this](const QJsonValue &part) {
            QList<Video> list;
            for (const auto &x : part.toArray()) {
                Video v = Engine::parseVideo(x.toObject());
                v.kind = Video::Video_;
                v.shorts = true;
                list << v;
            }
            offer(list, false);
        });
}

void ShortsPool::offer(const QList<Video> &list, bool personal)
{
    for (const Video &v : list) {
        if (!v.shorts || !YouTube::isReal(v.id) || m_given.contains(v.id))
            continue;
        const auto same = [&](const Video &x) { return x.id == v.id; };
        if (std::any_of(m_personal.begin(), m_personal.end(), same))
            continue;
        if (personal) {
            m_general.removeIf(same);
            if (m_personal.size() < 60)
                m_personal << v;
        } else if (m_general.size() < 60 && std::none_of(m_general.begin(), m_general.end(), same)) {
            m_general << v;
        }
    }
    if (!m_at)
        m_at = QDateTime::currentSecsSinceEpoch();
    if (ahead() && m_prepared.size() < 2)
        prepare();
}

/// The first two with the beginning of their pictures and sound, the next ones with their addresses.
void ShortsPool::prepare()
{
    if (!ahead() || source() != Recommended)
        return;
    int n = 0;
    for (const auto *list : {&m_personal, &m_general})
        for (const Video &v : *list) {
            if (n >= 4)
                return;
            if (!m_prepared.contains(v.id)) {
                m_prepared.insert(v.id);
                n < 2 ? StreamResolver::self().prefetchMedia(v.id, -width(), true) : StreamResolver::self().prefetch(v.id, true);
            }
            ++n;
        }
}

QList<Video> ShortsPool::take(QString *token)
{
    QList<Video> out = std::exchange(m_personal, {});
    out += std::exchange(m_general, {});
    for (const Video &v : std::as_const(out))
        m_given.insert(v.id);
    *token = std::exchange(m_token, QString());
    m_prepared.clear();
    m_at = 0;
    return out;
}

// ---------------------------------------------------------------- one's channels

void ShortsPool::setChannels(const QStringList &ids)
{
    m_fixed = true;
    m_channels = ids;
}

void ShortsPool::forgetChannels()
{
    if (m_fixed)
        return;
    m_channels.clear();
    m_channelsAt = 0;
    Subscribed::self().forget();
}

void ShortsPool::channels(int need, std::function<void(QString)> got)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (m_fixed) {
        got({});
        return;
    }
    if (!Engine::self().known()) { // accounts are still being read
        connect(&Engine::self(), &Engine::accountsChanged, this, [this, need, got] { channels(need, got); }, Qt::SingleShotConnection);
        return;
    }
    if (!Engine::self().signedIn()) {
        got(tr("Sign in to see Shorts from your subscriptions."));
        return;
    }
    Q_UNUSED(need)
    if (!m_channels.isEmpty() && now - m_channelsAt < 600) {
        got({});
        return;
    }
    Subscribed::self().get(false, this, [this, got, now](const QList<Video> &list, const QString &error) {
        m_channels.clear();
        for (const Video &v : list)
            if (v.channelId.startsWith("UC"_L1))
                m_channels << v.channelId;
        m_channelsAt = now;
        got(m_channels.isEmpty() ? error : QString());
    });
}

QList<QPair<QDateTime, Video>> ShortsPool::parseFeed(const QByteArray &xml)
{
    QList<QPair<QDateTime, Video>> out;
    QXmlStreamReader r(xml);
    Video v;
    QDateTime when;
    bool in = false;
    while (!r.atEnd()) {
        r.readNext();
        const auto name = r.name();
        if (r.isStartElement()) {
            if (name == "entry"_L1) {
                in = true;
                v = {};
                when = {};
            } else if (in && name == "videoId"_L1) {
                v.id = r.readElementText();
            } else if (in && name == "channelId"_L1) {
                v.channelId = r.readElementText();
            } else if (in && name == "title"_L1 && v.title.isEmpty()) {
                v.title = r.readElementText();
            } else if (in && name == "name"_L1) {
                v.channel = r.readElementText();
            } else if (in && name == "published"_L1) {
                when = QDateTime::fromString(r.readElementText(), Qt::ISODate);
            } else if (in && name == "statistics"_L1) {
                if (const qint64 n = r.attributes().value("views"_L1).toLongLong(); n > 0)
                    v.views = QObject::tr("%1 views").arg(YouTube::shortCount(n));
            }
        } else if (r.isEndElement() && name == "entry"_L1) {
            in = false;
            v.shorts = true;
            if (YouTube::isReal(v.id) && when.isValid())
                out << qMakePair(when, v);
        }
    }
    return out;
}

void ShortsPool::subscriptions(int from, QObject *owner, std::function<void(QList<Video>)> part, std::function<void(int, QString)> done)
{
    const QPointer<QObject> guard(owner);
    constexpr int batch = 24;
    channels(from + batch, [=, this](const QString &problem) {
        if (!guard)
            return;
        const QStringList ids = m_channels.mid(from, batch);
        if (ids.isEmpty()) {
            done(-1, !problem.isEmpty() ? problem : m_channels.isEmpty() ? tr("You are not subscribed to any channel yet.") : QString());
            return;
        }
        const int next = from + batch < m_channels.size() ? from + batch : -1;
        struct Work
        {
            QList<QPair<QDateTime, Video>> found;
            int left = 0, arrived = 0;
            bool sent = false;
        };
        auto w = std::make_shared<Work>();
        w->left = int(ids.size());
        const auto deliver = [w, part] {
            std::stable_sort(w->found.begin(), w->found.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
            QList<Video> out;
            QHash<QString, int> each; // nobody fills the whole list
            for (const auto &[when, v] : std::as_const(w->found))
                if (++each[v.channelId] <= 6)
                    out << v;
            w->found.clear();
            if (!out.isEmpty())
                part(out);
        };
        const auto one = [=](const QList<QPair<QDateTime, Video>> &found) {
            w->found += found;
            --w->left;
            ++w->arrived;
            if (w->left > 0 && !w->sent && w->arrived >= 8 && w->found.size() >= 6) { // enough to begin with
                w->sent = true;
                deliver();
            }
            if (w->left == 0) {
                deliver();
                done(next, {});
            }
        };
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        for (const QString &id : ids) {
            if (m_feeds.contains(id) && now - m_feeds[id].first < 900) {
                QMetaObject::invokeMethod(owner, [=, found = m_feeds[id].second] { one(found); }, Qt::QueuedConnection);
                continue;
            }
            QNetworkRequest q(QUrl(u"https://www.youtube.com/feeds/videos.xml?playlist_id=UUSH"_s + id.mid(2)));
            q.setTransferTimeout(8000);
            auto *r = m_net->get(q);
            connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
            connect(r, &QNetworkReply::finished, owner, [=, this] {
                const auto found = r->error() == QNetworkReply::NoError ? parseFeed(r->readAll()) : QList<QPair<QDateTime, Video>>();
                if (r->error() == QNetworkReply::NoError || r->error() == QNetworkReply::ContentNotFoundError) // no Shorts is an answer too
                    m_feeds[id] = {now, found};
                one(found);
            });
        }
    });
}

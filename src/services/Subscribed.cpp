// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "services/Subscribed.h"

#include "services/Engine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
using namespace Qt::StringLiterals;

struct Subscribed::Work
{
    QPointer<QObject> owner;
    std::function<void(QList<Video>, QString)> done;
    bool byName = false;
    QList<Video> listed, feed;
    QList<Video> ask; // one video of each author whose id is not known
    int tv = 0, named = 0, guide = 0, flying = 0;
    QString error;
};

static QString idFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/channel-ids.json"_s;
}

Subscribed &Subscribed::self()
{
    static auto *s = new Subscribed;
    return *s;
}

Subscribed::Subscribed()
{
    connect(&Engine::self(), &Engine::accountsChanged, this, &Subscribed::forget);
    QFile f(idFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = o.begin(); it != o.end(); ++it)
            m_ids.insert(it.key(), it.value().toString());
    }
}

void Subscribed::forget()
{
    m_list.clear();
    m_at = 0;
}

QList<Video> Subscribed::merge(const QList<Video> &listed, const QList<Video> &feed, const QHash<QString, QString> &known)
{
    QHash<QString, QString> byName = known;
    for (const Video &v : feed)
        if (v.channelId.startsWith("UC"_L1) && !v.channel.isEmpty())
            byName.insert(v.channel.toCaseFolded(), v.channelId);
    QList<Video> out;
    QSet<QString> have;
    const auto add = [&](Video c) {
        if (c.channelId.isEmpty())
            c.channelId = byName.value(c.title.toCaseFolded());
        const QString key = c.channelId.isEmpty() ? u"name:"_s + c.title.toCaseFolded() : c.channelId;
        if (c.title.isEmpty() || have.contains(key))
            return;
        have.insert(key);
        c.kind = c.channelId.isEmpty() ? Video::List : Video::Channel; // without an id it can still be opened by its handle
        out << c;
    };
    for (const Video &c : listed)
        add(c);
    for (const Video &v : feed) { // everyone in the feed is subscribed to
        const QString id = v.channelId.startsWith("UC"_L1) ? v.channelId : byName.value(v.channel.toCaseFolded());
        if (id.isEmpty() || v.channel.isEmpty())
            continue;
        Video c;
        c.title = v.channel;
        c.channelId = id;
        add(c);
    }
    return out;
}

void Subscribed::get(bool byName, QObject *owner, std::function<void(QList<Video>, QString)> done)
{
    const auto give = [byName, done](QList<Video> list) {
        if (byName)
            std::stable_sort(list.begin(), list.end(), [](const Video &a, const Video &b) { return a.title.localeAwareCompare(b.title) < 0; });
        done(list, {});
    };
    if (!m_list.isEmpty() && QDateTime::currentSecsSinceEpoch() - m_at < 600) {
        QMetaObject::invokeMethod(owner, [give, list = m_list] { give(list); }, Qt::QueuedConnection);
        return;
    }
    auto w = std::make_shared<Work>();
    w->owner = owner;
    w->byName = byName;
    w->done = done;
    Engine::self().call(u"subscribed"_s, {}, this, [this, w](const QJsonObject &o, const QString &error) {
        w->error = error;
        w->tv = o["tv"_L1].toInt();
        w->named = o["named"_L1].toInt();
        w->guide = o["guide"_L1].toInt();
        bool missing = false;
        for (const auto &x : o["channels"_L1].toArray()) {
            Video v = Engine::parseVideo(x.toObject());
            missing |= v.channelId.isEmpty() && !m_ids.contains(v.title.toCaseFolded());
            w->listed << v;
        }
        if (w->listed.isEmpty() || missing)
            feed(w, {}, 0);
        else
            finish(w);
    });
}

/// Who made what is in the subscriptions feed.
void Subscribed::feed(std::shared_ptr<Work> w, const QString &handle, int page)
{
    auto next = std::make_shared<QString>();
    const auto part = [w, next](const QList<FeedGroup> &groups) {
        for (const FeedGroup &g : groups) {
            for (const Video &v : g.items)
                if (v.kind == Video::Video_)
                    w->feed << v;
            *next = g.more ? g.handle : QString();
        }
    };
    const auto done = [this, w, next, page](const QString &error) {
        if (w->error.isEmpty() && error != "Nothing here."_L1)
            w->error = error;
        if (!next->isEmpty() && page < 4)
            feed(w, *next, page + 1);
        else
            name(w);
    };
    if (handle.isEmpty())
        Engine::self().groups(u"section"_s, {{u"name"_s, u"subscriptions"_s}}, this, part, done);
    else
        Engine::self().groups(u"more"_s, {{u"group"_s, handle}}, this, part, done);
}

/// A video knows its channel; asked once for each name, and remembered.
void Subscribed::name(std::shared_ptr<Work> w)
{
    QSet<QString> known;
    for (auto it = m_ids.begin(); it != m_ids.end(); ++it)
        known.insert(it.key());
    for (const Video &v : std::as_const(w->listed))
        if (!v.channelId.isEmpty())
            known.insert(v.title.toCaseFolded());
    for (const Video &v : std::as_const(w->feed))
        if (v.channelId.startsWith("UC"_L1))
            known.insert(v.channel.toCaseFolded());
    for (const Video &v : std::as_const(w->feed)) {
        const QString n = v.channel.toCaseFolded();
        if (n.isEmpty() || known.contains(n) || w->ask.size() >= 40)
            continue;
        known.insert(n);
        w->ask << v;
    }
    const auto go = std::make_shared<std::function<void()>>();
    *go = [this, w, go] {
        if (w->ask.isEmpty() && w->flying == 0) {
            const auto keep = go; // it ends itself here
            finish(w);
            *keep = nullptr;
            return;
        }
        while (!w->ask.isEmpty() && w->flying < 4) {
            const Video v = w->ask.takeFirst();
            ++w->flying;
            Engine::self().call(u"metadata"_s, {{u"videoId"_s, v.id}}, this, [this, w, go, v](const QJsonObject &o, const QString &) {
                --w->flying;
                if (const QString id = o["channelId"_L1].toString(); id.startsWith("UC"_L1))
                    m_ids.insert(v.channel.toCaseFolded(), id);
                const auto next = *go;
                if (next)
                    next();
            });
        }
    };
    const auto first = *go;
    first();
}

void Subscribed::finish(std::shared_ptr<Work> w)
{
    const QList<Video> all = merge(w->listed, w->feed, m_ids);
    if (!m_ids.isEmpty()) {
        QJsonObject o;
        for (auto it = m_ids.begin(); it != m_ids.end(); ++it)
            o[it.key()] = it.value();
        QDir().mkpath(QFileInfo(idFile()).path());
        QSaveFile f(idFile());
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
            f.commit();
        }
    }
    if (!all.isEmpty()) {
        m_list = all;
        m_at = QDateTime::currentSecsSinceEpoch();
    }
    if (!w->owner)
        return;
    QList<Video> out = all;
    if (w->byName)
        std::stable_sort(out.begin(), out.end(), [](const Video &a, const Video &b) { return a.title.localeAwareCompare(b.title) < 0; });
    QString error;
    if (all.isEmpty()) // says what each source knew, so that one can tell where it fails
        error = !w->error.isEmpty() && w->error != "Nothing here."_L1
            ? w->error
            : tr("YouTube gave no list of your subscriptions (list: %1, with an id: %2, guide: %3, videos in the feed: %4).")
                  .arg(w->tv)
                  .arg(w->named)
                  .arg(w->guide)
                  .arg(w->feed.size());
    w->done(out, error);
}

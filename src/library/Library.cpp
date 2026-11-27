// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "library/Library.h"

#include "library/Profiles.h"
#include "youtube/Engine.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
using namespace Qt::StringLiterals;

Library &Library::self()
{
    static Library l;
    return l;
}

static QString storePath()
{
    return Profiles::self().filePath(Profiles::self().active().id);
}

static QJsonObject toJson(const Video &v)
{
    return {{u"id"_s, v.id},       {u"title"_s, v.title}, {u"channel"_s, v.channel}, {u"channelId"_s, v.channelId},
            {u"views"_s, v.views}, {u"age"_s, v.age},     {u"seconds"_s, v.seconds}, {u"live"_s, v.live}};
}

static Video fromJson(const QJsonObject &o)
{
    Video v;
    v.id = o["id"_L1].toString();
    v.title = o["title"_L1].toString();
    v.channel = o["channel"_L1].toString();
    v.channelId = o["channelId"_L1].toString();
    v.views = o["views"_L1].toString();
    v.age = o["age"_L1].toString();
    v.seconds = o["seconds"_L1].toInt();
    v.live = o["live"_L1].toBool();
    return v;
}

static QJsonArray toJson(const QList<Video> &l)
{
    QJsonArray a;
    for (const Video &v : l)
        a << toJson(v);
    return a;
}

static QList<Video> listFromJson(const QJsonValue &v)
{
    QList<Video> out;
    const auto a = v.toArray();
    for (const auto &i : a)
        if (Video x = fromJson(i.toObject()); !x.id.isEmpty())
            out << x;
    return out;
}

void Library::load()
{
    QFile f(storePath());
    const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    m_queue = listFromJson(o["queue"_L1]);
    for (const auto &c : o["subscriptions"_L1].toArray())
        m_subscriptions << c.toString();
    const QJsonObject names = o["subscriptionNames"_L1].toObject();
    for (auto it = names.begin(); it != names.end(); ++it)
        m_subscriptionNames[it.key()] = it.value().toString();
    m_queueAt = qBound(-1, o["queueAt"_L1].toInt(-1), int(m_queue.size()) - 1);
    m_historyPaused = o["historyPaused"_L1].toBool();
    const QDate today = QDate::currentDate();
    const auto days = o["history"_L1].toObject();
    for (auto it = days.begin(); it != days.end(); ++it) {
        const qint64 ago = QDate::fromString(it.key(), Qt::ISODate).daysTo(today);
        if (ago == 0)
            m_today = listFromJson(it.value());
        else if (ago > 0 && ago <= 60) {
            while (m_earlier.size() < ago)
                m_earlier << QList<Video>();
            m_earlier[ago - 1] = listFromJson(it.value());
        }
    }
    const auto lists = o["playlists"_L1].toArray();
    for (const auto &l : lists)
        m_playlists << Playlist {l.toObject()["name"_L1].toString(), listFromJson(l.toObject()["videos"_L1])};
    if (m_playlists.isEmpty())
        m_playlists << Playlist {tr("Watch later"), {}};
    const auto marks = o["progress"_L1].toArray();
    for (const auto &m : marks) {
        const QJsonObject x = m.toObject();
        if (const Video v = fromJson(x); !v.id.isEmpty())
            m_marks[v.id] = {x["at"_L1].toDouble(), x["of"_L1].toDouble(), qint64(x["when"_L1].toDouble()), v};
    }
    for (const auto &w : o["written"_L1].toArray()) {
        const QJsonObject x = w.toObject();
        m_written << Written {x["comment"_L1].toString(), x["parent"_L1].toString(), x["text"_L1].toString(), fromJson(x), qint64(x["when"_L1].toDouble())};
    }
    const auto drafts = o["drafts"_L1].toObject();
    for (auto it = drafts.begin(); it != drafts.end(); ++it)
        m_drafts[it.key()] = it.value().toString();
    for (const auto &d : o["downloads"_L1].toArray())
        if (auto *x = Download::fromJson(d.toObject(), this)) {
            m_downloads << x;
            watch(x);
        }
}

/// Moves everything to another local profile: its data replaces what is shown, and this one's is written first.
void Library::useProfile(const QString &id)
{
    if (!Engine::live() || id == Profiles::self().active().id || !Profiles::self().exists(id))
        return;
    pauseDownloads(); // their partial files stay for when this profile comes back
    save();
    for (Download *d : std::as_const(m_downloads))
        d->deleteLater();
    m_downloads.clear();
    m_queue.clear();
    m_queueAt = -1;
    m_listId.clear();
    m_listTitle.clear();
    m_listMore.clear();
    m_today.clear();
    m_earlier.clear();
    m_playlists.clear();
    m_subscriptions.clear();
    m_subscriptionNames.clear();
    m_marks.clear();
    m_written.clear();
    m_drafts.clear();
    m_comments.clear();
    m_historyPaused = false;
    Profiles::self().setActive(id);
    load();
    Q_EMIT profileChanged();
    Q_EMIT queueChanged();
    Q_EMIT historyChanged();
    Q_EMIT playlistsChanged();
    Q_EMIT subscriptionsChanged();
    Q_EMIT writtenChanged();
    Q_EMIT progressChanged();
    Q_EMIT downloadsChanged();
}

void Library::save() const
{
    QJsonObject days;
    const QDate today = QDate::currentDate();
    if (!m_today.isEmpty())
        days[today.toString(Qt::ISODate)] = toJson(m_today);
    for (qsizetype d = 0; d < m_earlier.size(); ++d)
        if (!m_earlier[d].isEmpty())
            days[today.addDays(-d - 1).toString(Qt::ISODate)] = toJson(m_earlier[d]);
    QJsonArray lists;
    for (const Playlist &p : m_playlists)
        lists << QJsonObject {{u"name"_s, p.name}, {u"videos"_s, toJson(p.videos)}};
    QList<Mark> marks = m_marks.values();
    std::sort(marks.begin(), marks.end(), [](const Mark &a, const Mark &b) { return a.when > b.when; });
    QJsonArray progress, written, downloads;
    for (const Mark &m : marks.mid(0, 800)) {
        QJsonObject x = toJson(m.video);
        x["at"_L1] = m.at;
        x["of"_L1] = m.of;
        x["when"_L1] = m.when;
        progress << x;
    }
    for (const Written &w : m_written.mid(0, 1000)) {
        QJsonObject x = toJson(w.video);
        x["comment"_L1] = w.id;
        x["parent"_L1] = w.parent;
        x["text"_L1] = w.text;
        x["when"_L1] = w.when;
        written << x;
    }
    for (Download *d : m_downloads)
        downloads << d->toJson();
    QJsonObject drafts;
    for (auto it = m_drafts.cbegin(); it != m_drafts.cend(); ++it)
        drafts[it.key()] = it.value();
    QJsonArray subs;
    for (const QString &c : m_subscriptions)
        subs << c;
    QJsonObject names;
    for (const QString &c : m_subscriptions)
        if (m_subscriptionNames.contains(c))
            names[c] = m_subscriptionNames.value(c);
    QDir().mkpath(QFileInfo(storePath()).path());
    QSaveFile f(storePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        f.write(QJsonDocument(QJsonObject {{u"queue"_s, toJson(m_queue)},
                                           {u"queueAt"_s, m_queueAt},
                                           {u"history"_s, days},
                                           {u"historyPaused"_s, m_historyPaused},
                                           {u"playlists"_s, lists},
                                           {u"progress"_s, progress},
                                           {u"written"_s, written},
                                           {u"drafts"_s, drafts},
                                           {u"subscriptions"_s, subs},
                                           {u"subscriptionNames"_s, names},
                                           {u"downloads"_s, downloads}})
                    .toJson(QJsonDocument::Compact));
        f.commit();
    }
}

Library::Library()
{
    // This object outlives the application; its processes must not.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        for (Download *d : std::as_const(m_downloads))
            d->stop();
    });
    if (Engine::live()) {
        load();
        auto *t = m_save = new QTimer(this); // several changes, one write
        t->setSingleShot(true);
        t->setInterval(1000);
        connect(t, &QTimer::timeout, this, &Library::save);
        for (auto sig : {&Library::queueChanged, &Library::historyChanged, &Library::playlistsChanged})
            connect(this, sig, t, qOverload<>(&QTimer::start));
        for (auto sig : {&Library::downloadsChanged, &Library::writtenChanged, &Library::progressChanged, &Library::subscriptionsChanged})
            connect(this, sig, t, qOverload<>(&QTimer::start));
        connect(qApp, &QCoreApplication::aboutToQuit, this, &Library::save);
        QTimer::singleShot(4000, this, &Library::pump);
        return;
    }
    m_queue = Sample::section(u"queue"_s, 3);
    for (int d = 0; d < 4; ++d)
        m_earlier << Sample::section(u"history%1"_s.arg(d), 6 - d);
    m_playlists = {{u"Watch later"_s, Sample::section(u"later"_s, 7)},
                   {u"Workshop ideas"_s, Sample::section(u"workshop"_s, 12)},
                   {u"Focus music"_s, Sample::section(u"focus"_s, 5)}};
    m_subscriptions = Sample::channels().mid(0, 5);
    const auto dl = Sample::section(u"downloads"_s, 5);
    const std::pair<Download::State, double> states[]
        = {{Download::Active, 0.35}, {Download::Paused, 0.6}, {Download::Failed, 0.1}, {Download::Done, 1}, {Download::Done, 1}};
    for (int i = 0; i < 5; ++i) {
        auto *d = new Download(dl[i], {}, this);
        d->setSample(states[i].first == Download::Active ? Download::Paused : states[i].first, states[i].second);
        if (states[i].first == Download::Active)
            d->start();
        m_downloads << d;
    }
}

static QJsonObject readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

QJsonObject Library::session() const
{
    return Engine::live() ? readFile(QFileInfo(storePath()).path() + u"/session.json"_s) : QJsonObject();
}

void Library::setSession(const QJsonObject &o)
{
    if (!Engine::live())
        return;
    QDir().mkpath(QFileInfo(storePath()).path());
    QSaveFile f(QFileInfo(storePath()).path() + u"/session.json"_s);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

// ---------------------------------------------------------------- how far

void Library::setProgress(const Video &v, double at, double of)
{
    if (m_historyPaused || v.id.isEmpty() || v.live || of < 20)
        return;
    Video keep = v;
    keep.seconds = int(of);
    m_marks[v.id] = {at, of, QDateTime::currentSecsSinceEpoch(), keep};
    Q_EMIT progressChanged();
}

double Library::fraction(const QString &id) const
{
    const auto it = m_marks.constFind(id);
    return it == m_marks.cend() || it->of <= 0 ? 0 : qBound(0.0, it->at / it->of, 1.0);
}

double Library::position(const QString &id) const
{
    const double f = fraction(id);
    return f > 0.01 && f < 0.95 ? m_marks.value(id).at : 0;
}

void Library::forgetProgress(const QString &id)
{
    const Mark old = m_marks.take(id);
    Q_EMIT progressChanged();
    if (!old.video.id.isEmpty())
        Q_EMIT notice(tr("Removed from Continue watching"), [this, old] {
            m_marks[old.video.id] = old;
            Q_EMIT progressChanged();
        });
}

QList<Library::Seen> Library::seen() const
{
    QList<Seen> out;
    for (const Mark &m : m_marks)
        out << Seen {m.video, m.of > 0 ? qBound(0.0, m.at / m.of, 1.0) : 0, m.when};
    std::sort(out.begin(), out.end(), [](const Seen &a, const Seen &b) { return a.when > b.when; });
    return out;
}

QList<Video> Library::continueWatching() const
{
    QList<Video> out;
    const auto all = seen();
    const qint64 old = QDateTime::currentSecsSinceEpoch() - 60 * 86400;
    for (const Seen &s : all)
        if (s.fraction > 0.02 && s.fraction < 0.94 && s.when > old && !s.video.shorts && s.video.seconds > 90 && out.size() < 24) {
            Video v = s.video;
            v.watched = s.fraction;
            out << v;
        }
    return out;
}

// ---------------------------------------------------------------- comments written here

void Library::wrote(const Written &w)
{
    m_written.prepend(w);
    Q_EMIT writtenChanged();
}

void Library::unwrote(const QString &id)
{
    m_written.removeIf([&](const Written &w) { return w.id == id; });
    Q_EMIT writtenChanged();
}

bool Library::isMine(const QString &id) const
{
    return !id.isEmpty() && std::any_of(m_written.begin(), m_written.end(), [&](const Written &w) { return w.id == id; });
}

void Library::setDraft(const QString &key, const QString &text)
{
    if (key.isEmpty() || m_drafts.value(key) == text)
        return;
    text.trimmed().isEmpty() ? void(m_drafts.remove(key)) : void(m_drafts.insert(key, text));
    if (m_save)
        m_save->start();
}

// ---------------------------------------------------------------- downloads

void Library::watch(Download *d)
{
    connect(d, &Download::changed, this, [this, d, last = -1]() mutable {
        if (last != d->state()) {
            last = d->state();
            if (m_save)
                m_save->start();
            QMetaObject::invokeMethod(this, &Library::pump, Qt::QueuedConnection);
        }
    });
}

void Library::pump()
{
    int running = 0;
    for (Download *d : std::as_const(m_downloads))
        running += d->state() == Download::Active || d->state() == Download::Working;
    for (auto it = m_downloads.rbegin(); it != m_downloads.rend() && running < Download::atOnce(); ++it) // oldest first; new ones are put in front
        if ((*it)->state() == Download::Queued) {
            (*it)->start();
            ++running;
        }
}

void Library::pauseDownloads()
{
    for (Download *d : std::as_const(m_downloads)) // the waiting ones first, or they would take the freed places
        if (d->state() == Download::Queued)
            d->pause();
    for (Download *d : std::as_const(m_downloads))
        if (d->state() == Download::Active)
            d->pause();
}

void Library::resumeDownloads()
{
    for (Download *d : std::as_const(m_downloads))
        if (d->state() == Download::Paused)
            d->enqueue();
    pump();
}

QString Library::downloaded(const QString &id) const
{
    for (Download *d : m_downloads)
        if (d->video().id == id && d->state() == Download::Done && !d->options().audioOnly && QFileInfo::exists(d->file()))
            return d->file();
    return {};
}

void Library::setQueueAt(int i)
{
    m_queueAt = i;
    Q_EMIT queueChanged();
    extendList();
}

void Library::playList(const QString &title, const QString &listId, const FeedGroup &g, const QString &current, bool anew)
{
    const auto find = [this](const QString &id) {
        for (qsizetype i = 0; i < m_queue.size(); ++i)
            if (m_queue[i].id == id)
                return int(i);
        return -1;
    };
    if (!anew && m_listId == listId && find(current) >= 0) { // moving along inside it
        m_queueAt = find(current);
    } else {
        m_queue.clear();
        for (Video v : g.items)
            if (!v.id.isEmpty()) {
                v.kind = Video::Video_;
                v.listId = listId;
                m_queue << v;
            }
        m_listId = listId;
        m_listTitle = title;
        m_listMore = g.more ? g.handle : QString();
        m_queueAt = qMax(0, find(current));
    }
    Q_EMIT queueChanged();
    extendList();
}

/// Mixes go on for as long as they are listened to.
void Library::extendList()
{
    if (m_listMore.isEmpty() || m_extending || m_queueAt + 8 < m_queue.size() || m_queue.size() > 600)
        return;
    m_extending = true;
    const QString id = m_listId;
    Engine::self().groups(
        u"more"_s, {{u"group"_s, std::exchange(m_listMore, QString())}}, this,
        [this, id](const QList<FeedGroup> &groups) {
            if (id != m_listId)
                return;
            QSet<QString> have;
            for (const Video &v : std::as_const(m_queue))
                have.insert(v.id);
            for (const FeedGroup &g : groups) {
                for (Video v : g.items)
                    if (!v.id.isEmpty() && !have.contains(v.id)) {
                        have.insert(v.id);
                        v.kind = Video::Video_;
                        v.listId = id;
                        m_queue << v;
                    }
                m_listMore = g.more ? g.handle : QString();
            }
            Q_EMIT queueChanged();
        },
        [this](const QString &) { m_extending = false; });
}

void Library::enqueue(const Video &v, bool next)
{
    const int at = next ? m_queueAt + 1 : int(m_queue.size());
    m_queue.insert(at, v);
    Q_EMIT queueChanged();
    Q_EMIT notice(next ? tr("Plays next") : tr("Added to queue"), [this, v] {
        for (int i = int(m_queue.size()) - 1; i >= 0; --i)
            if (m_queue[i].id == v.id) {
                removeQueued(i);
                return;
            }
    });
}

void Library::enqueueAll(const QList<Video> &v)
{
    if (v.isEmpty())
        return;
    m_queue += v;
    Q_EMIT queueChanged();
}

void Library::removeQueued(int i)
{
    if (i < 0 || i >= m_queue.size())
        return;
    m_queue.removeAt(i);
    if (i < m_queueAt)
        --m_queueAt;
    else if (i == m_queueAt)
        m_queueAt = i - 1;
    Q_EMIT queueChanged();
}

void Library::moveQueued(int from, int to)
{
    if (to > from)
        --to;
    if (from == to || from < 0 || from >= m_queue.size())
        return;
    to = qBound(0, to, int(m_queue.size()) - 1);
    m_queue.move(from, to);
    if (m_queueAt == from)
        m_queueAt = to;
    else if (from < m_queueAt && to >= m_queueAt)
        --m_queueAt;
    else if (from > m_queueAt && to <= m_queueAt)
        ++m_queueAt;
    Q_EMIT queueChanged();
}

void Library::shuffleQueue()
{
    // What is playing, and everything before it, stays put.
    std::shuffle(m_queue.begin() + m_queueAt + 1, m_queue.end(), *QRandomGenerator::global());
    Q_EMIT queueChanged();
}

void Library::clearQueue()
{
    const auto old = m_queue;
    const int at = m_queueAt;
    m_listId.clear();
    m_listMore.clear();
    m_queue.clear();
    m_queueAt = -1;
    Q_EMIT queueChanged();
    Q_EMIT notice(tr("Queue cleared"), [this, old, at] {
        m_queue = old;
        m_queueAt = at;
        Q_EMIT queueChanged();
    });
}

void Library::playAll(const QList<Video> &v, bool shuffle)
{
    m_queue = v;
    m_listId.clear();
    m_listMore.clear();
    if (shuffle)
        std::shuffle(m_queue.begin(), m_queue.end(), *QRandomGenerator::global());
    m_queueAt = m_queue.isEmpty() ? -1 : 0;
    Q_EMIT queueChanged();
}

void Library::setHistoryPaused(bool on)
{
    m_historyPaused = on;
    Q_EMIT historyChanged();
}

void Library::watched(const Video &v)
{
    if (m_historyPaused)
        return;
    m_today.removeIf([&](const Video &o) { return o.id == v.id; });
    m_today.prepend(v);
    Q_EMIT historyChanged();
}

void Library::removeWatched(const QString &id)
{
    const auto same = [&](const Video &o) { return o.id == id; };
    m_today.removeIf(same);
    for (auto &d : m_earlier)
        d.removeIf(same);
    Q_EMIT historyChanged();
}

void Library::clearHistory()
{
    const auto today = m_today;
    const auto earlier = m_earlier;
    m_today.clear();
    m_earlier.clear();
    Q_EMIT historyChanged();
    Q_EMIT notice(tr("History cleared"), [this, today, earlier] {
        m_today = today;
        m_earlier = earlier;
        Q_EMIT historyChanged();
    });
}

const Playlist *Library::playlist(const QString &name) const
{
    const auto it = std::find_if(m_playlists.begin(), m_playlists.end(), [&](const Playlist &p) { return p.name == name; });
    return it == m_playlists.end() ? nullptr : &*it;
}

void Library::createPlaylist(const QString &name)
{
    if (!name.trimmed().isEmpty() && !playlist(name.trimmed())) {
        m_playlists << Playlist {name.trimmed(), {}};
        Q_EMIT playlistsChanged();
    }
}

void Library::removePlaylist(const QString &name)
{
    const Playlist *p = playlist(name);
    if (!p)
        return;
    const Playlist old = *p;
    const int at = int(p - m_playlists.constData());
    m_playlists.removeAt(at);
    Q_EMIT playlistsChanged();
    Q_EMIT notice(tr("Deleted “%1”").arg(name), [this, old, at] {
        m_playlists.insert(qMin(at, int(m_playlists.size())), old);
        Q_EMIT playlistsChanged();
    });
}

bool Library::inPlaylist(const QString &name, const Video &v) const
{
    const Playlist *p = playlist(name);
    return p && std::any_of(p->videos.begin(), p->videos.end(), [&](const Video &o) { return o.id == v.id; });
}

void Library::setInPlaylist(const QString &name, const Video &v, bool in)
{
    for (Playlist &p : m_playlists)
        if (p.name == name) {
            p.videos.removeIf([&](const Video &o) { return o.id == v.id; });
            if (in)
                p.videos << v;
            Q_EMIT playlistsChanged();
            Q_EMIT notice(in ? tr("Saved to %1").arg(name) : tr("Removed from %1").arg(name), [this, name, v, in] { setInPlaylist(name, v, !in); });
            return;
        }
}

void Library::movePlaylistItem(const QString &name, int from, int to)
{
    for (Playlist &p : m_playlists)
        if (p.name == name) {
            if (to > from)
                --to;
            if (from >= 0 && from < p.videos.size())
                p.videos.move(from, qBound(0, to, int(p.videos.size()) - 1));
            Q_EMIT playlistsChanged();
        }
}

void Library::setSubscribed(const QString &channel, bool on, const QString &name)
{
    if (on == subscribed(channel))
        return;
    on ? m_subscriptions.append(channel) : void(m_subscriptions.removeAll(channel));
    if (on && !name.isEmpty())
        m_subscriptionNames[channel] = name;
    Q_EMIT subscriptionsChanged();
    if (!on)
        Q_EMIT notice(tr("Unsubscribed from %1").arg(name.isEmpty() ? channel : name), [this, channel, name] { setSubscribed(channel, true, name); });
}

Download *Library::download(const Video &v, const DownloadOptions &o)
{
    auto *d = new Download(v, o, this);
    m_downloads.prepend(d);
    Q_EMIT downloadsChanged();
    watch(d);
    d->enqueue();
    pump();
    connect(d, &Download::changed, this, [this, d, was = d->state()]() mutable {
        if (d->state() == was)
            return;
        was = d->state();
        if (was == Download::Done)
            Q_EMIT notice(tr("Downloaded “%1”").arg(d->video().title), {});
        else if (was == Download::Failed)
            Q_EMIT notice(tr("Download failed: %1").arg(d->detail().left(120)), {});
    });
    Q_EMIT notice(tr("Downloading · %1").arg(o.summary()), {});
    return d;
}

/// Starts what waits, now that there may be room; the one asked for goes first.
void Library::resumeDownload(Download *d)
{
    if (d && m_downloads.removeOne(d))
        m_downloads.append(d); // the end of the list is next in turn
    pump();
    Q_EMIT downloadsChanged();
}

void Library::removeDownload(Download *d)
{
    if (!m_downloads.removeOne(d))
        return;
    d->cancel();
    d->deleteLater();
    Q_EMIT downloadsChanged();
}

QList<Comment> &Library::comments(const Video &v)
{
    if (!m_comments.contains(v.id))
        m_comments[v.id] = YouTube::isReal(v.id) ? QList<Comment>() : Sample::comments(v);
    return m_comments[v.id];
}

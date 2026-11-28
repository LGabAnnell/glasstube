// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "youtube/ChannelIndex.h"

#include "comments/CommentArchive.h"
#include "library/Library.h"
#include "youtube/Recommender.h"
#include "youtube/YouTube.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QPointer>
#include <QProcess>
#include <QTimer>

#include <algorithm>
using namespace Qt::StringLiterals;

ChannelIndex &ChannelIndex::self()
{
    static auto *i = new ChannelIndex;
    return *i;
}

static QString ago(qint64 when)
{
    const qint64 d = (QDateTime::currentSecsSinceEpoch() - when) / 86400;
    const auto say = [](qint64 n, const char *one, const char *many) { return n == 1 ? QObject::tr(one) : QObject::tr(many).arg(n); };
    return d < 1  ? QObject::tr("today")
        : d < 14  ? say(d, "1 day ago", "%1 days ago")
        : d < 60  ? say(d / 7, "1 week ago", "%1 weeks ago")
        : d < 365 ? say(d / 30, "1 month ago", "%1 months ago")
                  : say(d / 365, "1 year ago", "%1 years ago");
}

bool ChannelIndex::parse(const QString &line, Entry *e)
{
    const auto p = line.split('\t'_L1);
    if (p.size() < 5 || !YouTube::isReal(p[0]))
        return false;
    e->video.id = p[0];
    e->video.title = p[1];
    e->video.seconds = int(p[2].toDouble());
    bool ok = false;
    e->views = p[3].toLongLong(&ok);
    if (!ok)
        e->views = -1;
    else
        e->video.views = QObject::tr("%1 views").arg(YouTube::shortCount(e->views));
    e->when = p[4].toLongLong();
    if (e->when > 0)
        e->video.age = ago(e->when);
    const QString live = p.value(5);
    e->video.live = live == "is_live"_L1;
    e->video.upcoming = live == "is_upcoming"_L1;
    return !e->video.title.isEmpty() && e->video.title != "[Private video]"_L1 && e->video.title != "[Deleted video]"_L1;
}

ChannelIndex::Entry ChannelIndex::from(const Video &v)
{
    Entry e {v, -1, 0};
    if (v.views.contains("view"_L1))
        e.views = CommentArchive::number(v.views);
    const double days = Recommender::ageDays(v.age);
    if (!v.age.isEmpty())
        e.when = QDateTime::currentSecsSinceEpoch() - qint64(days * 86400);
    return e;
}

bool ChannelIndex::Filter::passes(const Entry &e) const
{
    const Video &v = e.video;
    if (v.kind != Video::Video_)
        return !shortest && !longest && !youngest && !oldest && !views && watched == Any && (words.isEmpty() || v.title.contains(words, Qt::CaseInsensitive));
    if ((shortest || longest) && v.seconds <= 0)
        return false;
    if ((shortest && v.seconds < shortest) || (longest && v.seconds > longest))
        return false;
    if (youngest || oldest) {
        if (e.when <= 0)
            return false;
        const qint64 days = (QDateTime::currentSecsSinceEpoch() - e.when) / 86400;
        if ((youngest && days < youngest) || (oldest && days > oldest))
            return false;
    }
    if (views && e.views < views)
        return false;
    if (watched != Any) {
        const double f = qMax(v.watched, Library::self().fraction(v.id));
        if ((watched == Not && f > 0.02) || (watched == Started && (f <= 0.02 || f >= 0.9)) || (watched == Done && f < 0.9))
            return false;
    }
    const auto all = words.simplified().split(' '_L1, Qt::SkipEmptyParts);
    return std::all_of(all.begin(), all.end(), [&](const QString &w) { return v.title.contains(w, Qt::CaseInsensitive); });
}

QList<Video> ChannelIndex::arrange(const QList<Entry> &all, Sort sort, const Filter &f)
{
    QList<const Entry *> list;
    for (const Entry &e : all)
        if (f.passes(e))
            list << &e;
    // What is not known comes last, whichever way it goes.
    const auto by = [&](auto key, bool down) {
        std::stable_sort(list.begin(), list.end(), [&](const Entry *a, const Entry *b) {
            const qint64 x = key(*a), y = key(*b);
            if ((x <= 0) != (y <= 0))
                return y <= 0;
            return down ? x > y : x < y;
        });
    };
    switch (sort) {
    case Latest:
        break;
    case Popular:
        by([](const Entry &e) { return e.views; }, true);
        break;
    case Oldest:
        std::reverse(list.begin(), list.end()); // they come newest first; those of one day stay in order
        by([](const Entry &e) { return e.when; }, false);
        break;
    case Longest:
        by([](const Entry &e) { return qint64(e.video.seconds); }, true);
        break;
    case Shortest:
        by([](const Entry &e) { return qint64(e.video.seconds); }, false);
        break;
    case Title:
        std::stable_sort(list.begin(), list.end(), [](const Entry *a, const Entry *b) { return a->video.title.localeAwareCompare(b->video.title) < 0; });
        break;
    }
    QList<Video> out;
    for (const Entry *e : std::as_const(list))
        out << e->video;
    return out;
}

void ChannelIndex::get(const QString &listId, QObject *owner, std::function<void(const QList<Entry> &)> part, std::function<void(QString)> done)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (m_kept.contains(listId) && now - m_kept[listId].at < 1800) {
        QMetaObject::invokeMethod(
            owner,
            [part, done, list = m_kept[listId].list] {
                part(list);
                done({});
            },
            Qt::QueuedConnection);
        return;
    }
    if (YouTube::program().isEmpty()) {
        QMetaObject::invokeMethod(owner, [done] { done(tr("yt-dlp is not installed.")); }, Qt::QueuedConnection);
        return;
    }
    auto *p = new QProcess(qApp);
    const auto list = std::make_shared<QList<Entry>>();
    const auto clock = std::make_shared<QElapsedTimer>();
    clock->start();
    const auto read = [p, list] {
        while (p->canReadLine())
            if (Entry e; parse(QString::fromUtf8(p->readLine()).trimmed(), &e))
                *list << e;
    };
    const QPointer<QObject> guard(owner);
    connect(owner, &QObject::destroyed, p, [p] { // nobody wants it any more
        p->disconnect();
        connect(p, &QProcess::finished, p, &QObject::deleteLater);
        p->kill();
    });
    connect(qApp, &QCoreApplication::aboutToQuit, p, [p] {
        p->disconnect();
        p->kill();
        p->waitForFinished(500);
    });
    connect(p, &QProcess::readyReadStandardOutput, p, [=] {
        read();
        if (guard && clock->elapsed() > 500) {
            clock->restart();
            part(*list);
        }
    });
    connect(p, &QProcess::errorOccurred, p, [=](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        if (guard)
            done(tr("yt-dlp could not be started."));
    });
    connect(p, &QProcess::finished, p, [=, this](int code) {
        p->deleteLater();
        read();
        if (code == 0)
            m_kept[listId] = {*list, QDateTime::currentSecsSinceEpoch()};
        if (!guard)
            return;
        part(*list);
        QString error;
        if (code != 0 && list->isEmpty())
            error = QString::fromUtf8(p->readAllStandardError()).section(u"ERROR:"_s, 1).trimmed().left(160);
        done(code == 0 || !list->isEmpty() ? QString() : error.isEmpty() ? tr("The list could not be read.") : error);
    });
    p->start(YouTube::program(),
             YouTube::commonArguments() + QStringList {u"--flat-playlist"_s, u"--no-warnings"_s, u"--lazy-playlist"_s, u"--extractor-args"_s, u"youtubetab:approximate_date"_s, u"--print"_s,
              u"%(id)s\t%(title)s\t%(duration)s\t%(view_count)s\t%(timestamp)s\t%(live_status)s"_s, u"--"_s,
              u"https://www.youtube.com/playlist?list="_s + listId});
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/CommentArchive.h"

#include "library/Library.h"
#include "youtube/Engine.h"
#include "youtube/YouTube.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
using namespace Qt::StringLiterals;

int SavedComments::total() const
{
    int n = int(list.size());
    for (const Comment &c : list)
        n += int(c.replies.size());
    return n;
}

static QString likes(const Comment &c)
{
    return !c.likesText.isEmpty() ? c.likesText : c.likes > 0 ? QString::number(c.likes) : QString();
}

static QJsonObject toJson(const Comment &c, bool full)
{
    QJsonObject o {{u"id"_s, c.id}, {u"author"_s, c.author}, {u"text"_s, c.text}, {u"age"_s, c.age}, {u"likes"_s, likes(c)}};
    if (full) {
        o[u"photo"_s] = c.photo;
        o[u"replyCount"_s] = c.repliesText;
    }
    if (!c.replies.isEmpty()) {
        QJsonArray r;
        for (const Comment &x : c.replies)
            r << toJson(x, full);
        o[u"replies"_s] = r;
    }
    return o;
}

static Comment fromJson(const QJsonObject &o)
{
    Comment c;
    c.id = o["id"_L1].toString();
    c.author = o["author"_L1].toString();
    c.text = o["text"_L1].toString();
    c.age = o["age"_L1].toString();
    c.likesText = o["likes"_L1].toString();
    c.photo = o["photo"_L1].toString();
    c.repliesText = o["replyCount"_L1].toString();
    c.likes = int(qMin<qint64>(CommentArchive::number(c.likesText), INT_MAX));
    for (const auto &r : o["replies"_L1].toArray())
        c.replies << fromJson(r.toObject());
    return c;
}

CommentArchive &CommentArchive::self()
{
    static auto *a = new CommentArchive;
    return *a;
}

QString CommentArchive::folder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + (Engine::live() ? u"/glasstube/comments"_s : u"/glasstube/comments-sample"_s);
}

CommentArchive::CommentArchive()
{
    const QDir d(folder());
    const auto files = d.entryList({u"*.json"_s}, QDir::Files);
    for (const QString &name : files) {
        QFile f(d.filePath(name));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        SavedComments c;
        c.video.id = o["id"_L1].toString();
        c.video.title = o["title"_L1].toString();
        c.video.channel = o["channel"_L1].toString();
        c.video.channelId = o["channelId"_L1].toString();
        c.saved = QDateTime::fromString(o["saved"_L1].toString(), Qt::ISODate);
        c.whole = o["whole"_L1].toBool();
        for (const auto &x : o["comments"_L1].toArray())
            c.list << fromJson(x.toObject());
        if (!c.video.id.isEmpty() && !c.list.isEmpty())
            m_list << c;
    }
    std::sort(m_list.begin(), m_list.end(), [](const auto &a, const auto &b) { return a.saved > b.saved; });
}

void CommentArchive::store(const SavedComments &c) const
{
    QDir().mkpath(folder());
    QJsonArray list;
    for (const Comment &x : c.list)
        list << toJson(x, true);
    QSaveFile f(folder() + '/'_L1 + QString(c.video.id).replace(QRegularExpression(u"[^A-Za-z0-9_-]"_s), u"_"_s) + u".json"_s);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(QJsonObject {{u"id"_s, c.video.id},
                                       {u"title"_s, c.video.title},
                                       {u"channel"_s, c.video.channel},
                                       {u"channelId"_s, c.video.channelId},
                                       {u"saved"_s, c.saved.toString(Qt::ISODate)},
                                       {u"whole"_s, c.whole},
                                       {u"comments"_s, list}})
                .toJson(QJsonDocument::Compact));
    f.commit();
}

const SavedComments *CommentArchive::find(const QString &video) const
{
    for (const auto &c : m_list)
        if (c.video.id == video)
            return &c;
    return nullptr;
}

void CommentArchive::remove(const QString &video)
{
    for (qsizetype i = 0; i < m_list.size(); ++i)
        if (m_list[i].video.id == video) {
            const SavedComments old = m_list.takeAt(i);
            QFile::remove(folder() + '/'_L1 + QString(video).replace(QRegularExpression(u"[^A-Za-z0-9_-]"_s), u"_"_s) + u".json"_s);
            Q_EMIT changed();
            Q_EMIT Library::self().notice(tr("Saved comments removed"), [this, old, i] {
                m_list.insert(qMin(i, m_list.size()), old);
                store(old);
                Q_EMIT changed();
            });
            return;
        }
}

// ---------------------------------------------------------------- getting them

bool CommentArchive::fetching(const QString &video) const
{
    return std::any_of(m_jobs.begin(), m_jobs.end(), [&](const Job &j) { return j.video.id == video; });
}

CommentArchive::Work CommentArchive::work() const
{
    if (m_jobs.isEmpty())
        return {};
    const Options &o = m_jobs.first().options;
    return {m_jobs.first().video, int(m_now.list.size()), m_replies, o.to > 0 ? o.to - qMax(1, o.from) + 1 : 0, int(m_jobs.size()) - 1, true};
}

void CommentArchive::fetch(const Video &v, const Options &o, const QString &key)
{
    if (v.id.isEmpty() || fetching(v.id))
        return;
    m_jobs << Job {v, o, key};
    if (!m_busy)
        begin();
    Q_EMIT workChanged();
}

void CommentArchive::begin()
{
    if (m_jobs.isEmpty()) {
        m_busy = false;
        Q_EMIT workChanged();
        return;
    }
    m_busy = true;
    const int round = ++m_round;
    const Job job = m_jobs.first();
    m_now = {};
    m_now.video = job.video;
    m_seen = m_replies = m_flying = 0;
    m_needReplies.clear();
    Q_EMIT workChanged();
    if (!YouTube::isReal(job.video.id)) { // made-up content
        QTimer::singleShot(200, this, [this, round, o = job.options] {
            if (round != m_round)
                return;
            auto all = Sample::comments(m_now.video);
            m_now.whole = o.from <= 1 && (o.to == 0 || o.to >= all.size()) && o.replies;
            m_now.list = all.mid(qMax(0, o.from - 1), o.to > 0 ? o.to - qMax(1, o.from) + 1 : -1);
            for (Comment &c : m_now.list) {
                if (!o.replies)
                    c.replies.clear();
                else if (o.repliesEach > 0)
                    c.replies = c.replies.mid(0, o.repliesEach);
                m_replies += int(c.replies.size());
            }
            done({});
        });
        return;
    }
    if (!job.key.isEmpty()) {
        page(job.key);
        return;
    }
    Engine::self().call(u"metadata"_s, {{u"videoId"_s, job.video.id}}, this, [this, round](const QJsonObject &o, const QString &error) {
        if (round != m_round)
            return;
        if (m_now.video.title.isEmpty() || m_now.video.title == m_now.video.id)
            m_now.video.title = o["title"_L1].toString(m_now.video.id);
        if (m_now.video.channel.isEmpty())
            m_now.video.channel = o["author"_L1].toString();
        if (m_now.video.channelId.isEmpty())
            m_now.video.channelId = o["channelId"_L1].toString();
        m_jobs.first().video = m_now.video;
        const QString key = o["commentsKey"_L1].toString();
        if (!error.isEmpty() || key.isEmpty())
            done(!error.isEmpty() ? error : tr("Comments are off for this video."));
        else
            page(key);
    });
}

void CommentArchive::page(const QString &key, int tries)
{
    const int round = m_round;
    Engine::self().call(u"comments"_s, {{u"key"_s, key}}, this, [this, round, key, tries](const QJsonObject &o, const QString &error) {
        if (round != m_round)
            return;
        if (!error.isEmpty()) {
            if (tries < 3)
                QTimer::singleShot(1500 * (tries + 1), this, [this, round, key, tries] {
                    if (round == m_round)
                        page(key, tries + 1);
                });
            else
                done(error);
            return;
        }
        const Options opt = m_jobs.first().options;
        const auto list = o["comments"_L1].toArray();
        for (const auto &x : list) {
            ++m_seen;
            if (m_seen < opt.from || (opt.to > 0 && m_seen > opt.to))
                continue;
            const QJsonObject j = x.toObject();
            Comment c = fromJson(j);
            c.replies.clear();
            c.repliesText = j["replies"_L1].toString();
            c.repliesKey = j["repliesKey"_L1].toString();
            m_now.list << c;
            if (opt.replies && !c.repliesKey.isEmpty())
                m_needReplies << int(m_now.list.size()) - 1;
        }
        m_next = o["next"_L1].toString();
        if (list.isEmpty())
            m_next.clear();
        Q_EMIT workChanged();
        nextReplies();
    });
}

void CommentArchive::nextReplies()
{
    while (!m_needReplies.isEmpty() && m_flying < 4) { // a few at once
        const int i = m_needReplies.takeFirst();
        ++m_flying;
        replies(i, m_now.list[i].repliesKey);
    }
    if (m_flying > 0)
        return;
    const Options o = m_jobs.first().options;
    if (m_next.isEmpty() || (o.to > 0 && m_seen >= o.to)) {
        m_now.whole = m_next.isEmpty() && o.from <= 1 && o.replies && o.repliesEach == 0;
        done({});
        return;
    }
    page(m_next);
}

void CommentArchive::replies(int index, const QString &key, int tries)
{
    const int round = m_round;
    Engine::self().call(u"comments"_s, {{u"key"_s, key}}, this, [this, round, index, key, tries](const QJsonObject &o, const QString &error) {
        if (round != m_round)
            return;
        if (!error.isEmpty() && tries < 2) {
            QTimer::singleShot(1200 * (tries + 1), this, [this, round, index, key, tries] {
                if (round == m_round)
                    replies(index, key, tries + 1);
            });
            return;
        }
        const int most = m_jobs.first().options.repliesEach;
        Comment &c = m_now.list[index];
        const auto list = o["comments"_L1].toArray();
        for (const auto &x : list) {
            if (most > 0 && c.replies.size() >= most)
                break;
            Comment r = fromJson(x.toObject());
            r.replies.clear();
            c.replies << r;
            ++m_replies;
        }
        Q_EMIT workChanged();
        const QString next = o["next"_L1].toString();
        if (error.isEmpty() && !next.isEmpty() && !list.isEmpty() && (most == 0 || c.replies.size() < most))
            replies(index, next);
        else {
            --m_flying;
            nextReplies();
        }
    });
}

void CommentArchive::stop()
{
    if (!m_busy)
        return;
    m_jobs.resize(1); // the ones waiting are dropped
    done(tr("stopped"));
}

void CommentArchive::done(const QString &problem)
{
    ++m_round;
    const Job job = m_jobs.takeFirst();
    if (m_now.list.isEmpty()) {
        Q_EMIT Library::self().notice(tr("No comments saved: %1").arg(problem.isEmpty() ? tr("there are none") : problem.left(120)), {});
    } else {
        if (!problem.isEmpty())
            m_now.whole = false;
        m_now.saved = QDateTime::currentDateTime();
        const SavedComments c = std::exchange(m_now, {});
        m_list.removeIf([&](const auto &x) { return x.video.id == c.video.id; });
        m_list.prepend(c);
        store(c);
        QString text = tr("%1 comments saved").arg(c.total());
        if (!problem.isEmpty())
            text += u" ("_s + problem.left(80) + ')'_L1;
        if (!job.options.file.isEmpty()) {
            const QString e = write(job.options.file, c);
            text = e.isEmpty() ? tr("%1 comments written to %2").arg(c.total()).arg(QFileInfo(job.options.file).fileName()) : e;
        }
        Q_EMIT Library::self().notice(text, {});
        Q_EMIT changed();
    }
    m_busy = false;
    begin();
}

// ---------------------------------------------------------------- writing them

qint64 CommentArchive::number(const QString &t)
{
    static const QRegularExpression re(u"([0-9][0-9.,]*)\\s*([KkMmBb]?)"_s);
    const auto m = re.match(t);
    if (!m.hasMatch())
        return 0;
    const QString unit = m.captured(2).toUpper();
    QString n = m.captured(1);
    const double times = unit == "K"_L1 ? 1e3 : unit == "M"_L1 ? 1e6 : unit == "B"_L1 ? 1e9 : 1;
    n = times > 1 ? n.replace(','_L1, '.'_L1) : n.remove(','_L1).remove('.'_L1);
    return qint64(n.toDouble() * times);
}

qint64 CommentArchive::ageSeconds(const QString &t)
{
    static const QRegularExpression re(u"(\\d+)\\s+(second|minute|hour|day|week|month|year)"_s);
    const auto m = re.match(t);
    if (!m.hasMatch())
        return 0;
    static const QHash<QString, qint64> unit {{u"second"_s, 1},    {u"minute"_s, 60},     {u"hour"_s, 3600},    {u"day"_s, 86400},
                                              {u"week"_s, 604800}, {u"month"_s, 2629800}, {u"year"_s, 31557600}};
    return m.captured(1).toLongLong() * unit.value(m.captured(2));
}

static QByteArray csvField(QString t)
{
    // A cell starting like a formula would be run by a spreadsheet.
    if (!t.isEmpty() && QStringView(u"=+-@\t\r").contains(t.front()))
        t.prepend('\''_L1);
    return '"' + t.replace('"'_L1, u"\"\""_s).toUtf8() + '"';
}

QByteArray CommentArchive::render(const QString &format, const SavedComments &c)
{
    if (format == "json"_L1) {
        QJsonArray list;
        for (const Comment &x : c.list)
            list << toJson(x, false);
        return QJsonDocument(QJsonObject {{u"video"_s, YouTube::url(c.video.id)},
                                          {u"title"_s, c.video.title},
                                          {u"channel"_s, c.video.channel},
                                          {u"saved"_s, c.saved.toString(Qt::ISODate)},
                                          {u"complete"_s, c.whole},
                                          {u"comments"_s, list}})
            .toJson();
    }
    if (format == "csv"_L1) {
        QByteArray out = "\xEF\xBB\xBFnumber,reply_to,author,when,likes,text,link\r\n"; // the mark lets spreadsheets read other scripts
        int n = 0;
        const auto row = [&](const Comment &x, const QByteArray &place, const QByteArray &parent) {
            out += place + ',' + parent + ',' + csvField(x.author) + ',' + csvField(x.age) + ',' + QByteArray::number(CommentArchive::number(likes(x))) + ','
                + csvField(x.text) + ',' + csvField(x.id.isEmpty() ? QString() : YouTube::url(c.video.id) + u"&lc="_s + x.id) + "\r\n";
        };
        for (const Comment &x : c.list) {
            const QByteArray id = QByteArray::number(++n);
            row(x, id, {});
            int k = 0;
            for (const Comment &r : x.replies)
                row(r, id + '.' + QByteArray::number(++k), id);
        }
        return out;
    }
    const bool md = format == "md"_L1;
    QString out = (md ? u"# "_s : QString()) + c.video.title + '\n'_L1 + c.video.channel + u" · "_s + YouTube::url(c.video.id) + '\n'_L1
        + tr("%1 comments, saved %2").arg(c.total()).arg(QLocale().toString(c.saved, QLocale::ShortFormat)) + u"\n\n"_s;
    const auto head = [&](const Comment &x) {
        QString h = md ? u"**%1**"_s.arg(x.author) : x.author;
        if (!x.age.isEmpty())
            h += u" · "_s + x.age;
        if (const QString l = likes(x); !l.isEmpty() && l != "0"_L1)
            h += u" · "_s + tr("%1 likes").arg(l);
        return h;
    };
    int n = 0;
    for (const Comment &x : c.list) {
        out += (md ? u"%1. "_s : u"%1. "_s).arg(++n) + head(x) + '\n'_L1 + (md ? u"   "_s : QString())
            + QString(x.text).replace('\n'_L1, md ? u"  \n   "_s : u"\n"_s) + '\n'_L1;
        for (const Comment &r : x.replies)
            out += (md ? u"   - "_s : u"    ↳ "_s) + head(r) + '\n'_L1 + (md ? u"     "_s : u"      "_s)
                + QString(r.text).replace('\n'_L1, md ? u"  \n     "_s : u"\n      "_s) + '\n'_L1;
        out += '\n'_L1;
    }
    return out.toUtf8();
}

QString CommentArchive::write(const QString &file, const SavedComments &c)
{
    const QString x = QFileInfo(file).suffix().toLower();
    QSaveFile f(file);
    const QByteArray data = render(x == "csv"_L1 || x == "json"_L1 || x == "md"_L1 ? x : u"txt"_s, c);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit() ? QString() : tr("Could not write %1").arg(file);
}

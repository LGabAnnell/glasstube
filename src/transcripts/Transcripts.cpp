// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "transcripts/Transcripts.h"

#include "library/Library.h"
#include "model/Duration.h"
#include "settings/Settings.h"
#include "widgets/Links.h"
#include "youtube/Engine.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

#include <algorithm>
using namespace Qt::StringLiterals;

Transcripts &Transcripts::self()
{
    static auto *t = new Transcripts;
    return *t;
}

QString Transcripts::folder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + (Engine::live() ? u"/glasstube/transcripts"_s : u"/glasstube/transcripts-sample"_s);
}

Transcripts::Transcripts()
{
    const QDir d(folder());
    const auto files = d.entryList({u"*.json"_s}, QDir::Files);
    for (const QString &name : files) {
        QFile f(d.filePath(name));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        SavedTranscript t;
        t.video.id = o["id"_L1].toString();
        t.video.title = o["title"_L1].toString();
        t.video.channel = o["channel"_L1].toString();
        t.video.channelId = o["channelId"_L1].toString();
        t.video.seconds = o["seconds"_L1].toInt();
        t.language = o["language"_L1].toString();
        t.languageName = o["languageName"_L1].toString();
        t.note = o["note"_L1].toString();
        for (const auto &g : o["tags"_L1].toArray())
            t.tags << g.toString();
        t.saved = QDateTime::fromString(o["saved"_L1].toString(), Qt::ISODate);
        const auto cues = o["cues"_L1].toArray();
        for (const auto &c : cues)
            t.cues << Cue {c.toArray().at(0).toDouble(), c.toArray().at(1).toDouble(), c.toArray().at(2).toString(), {}};
        if (!t.video.id.isEmpty() && !t.cues.isEmpty())
            m_list << t;
    }
    std::sort(m_list.begin(), m_list.end(), [](const auto &a, const auto &b) { return a.saved > b.saved; });
    readGroups();
}

void Transcripts::write(const SavedTranscript &t) const
{
    QJsonArray cues;
    for (const Cue &c : t.cues)
        cues << QJsonArray {c.start, c.end, c.text};
    QDir().mkpath(folder());
    QSaveFile f(folder() + '/'_L1 + t.key() + u".json"_s);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(QJsonObject {{u"id"_s, t.video.id},
                                       {u"title"_s, t.video.title},
                                       {u"channel"_s, t.video.channel},
                                       {u"channelId"_s, t.video.channelId},
                                       {u"seconds"_s, t.video.seconds},
                                       {u"language"_s, t.language},
                                       {u"languageName"_s, t.languageName},
                                       {u"note"_s, t.note},
                                       {u"tags"_s, QJsonArray::fromStringList(t.tags)},
                                       {u"saved"_s, t.saved.toString(Qt::ISODate)},
                                       {u"cues"_s, cues}})
                .toJson(QJsonDocument::Compact));
    f.commit();
}

const SavedTranscript *Transcripts::find(const QString &key) const
{
    for (const auto &t : m_list)
        if (t.key() == key)
            return &t;
    return nullptr;
}

bool Transcripts::has(const QString &video, const QString &language) const
{
    return std::any_of(m_list.begin(), m_list.end(), [&](const auto &t) { return t.video.id == video && t.language == language; });
}

void Transcripts::save(const Video &v, const QString &language, const QString &name, const QList<Cue> &cues, bool quiet)
{
    if (cues.isEmpty() || v.id.isEmpty())
        return;
    SavedTranscript t {v, language, name, {}, {}, QDateTime::currentDateTime(), cues};
    const QString key = t.key();
    for (auto &old : m_list)
        if (old.key() == key) { // again: newer words, same notes
            t.note = old.note;
            t.tags = old.tags;
        }
    m_list.removeIf([&](const auto &x) { return x.key() == key; });
    m_list.prepend(t);
    write(t);
    Q_EMIT changed();
    if (!quiet)
        Q_EMIT Library::self().notice(tr("Transcript kept"), [this, key] { remove(key); });
}

void Transcripts::remove(const QString &key)
{
    const SavedTranscript *t = find(key);
    if (!t)
        return;
    const SavedTranscript old = *t;
    m_list.removeIf([&](const auto &x) { return x.key() == key; });
    QFile::remove(folder() + '/'_L1 + key + u".json"_s);
    Q_EMIT changed();
    Q_EMIT Library::self().notice(tr("Transcript removed"), [this, old] {
        m_list.prepend(old);
        std::sort(m_list.begin(), m_list.end(), [](const auto &a, const auto &b) { return a.saved > b.saved; });
        write(old);
        Q_EMIT changed();
    });
}

void Transcripts::setNote(const QString &key, const QString &note)
{
    for (auto &t : m_list)
        if (t.key() == key && t.note != note) {
            t.note = note;
            write(t);
        }
}

void Transcripts::setTags(const QString &key, const QStringList &tags)
{
    for (auto &t : m_list)
        if (t.key() == key && t.tags != tags) {
            t.tags = tags;
            write(t);
            Q_EMIT changed();
        }
}

QList<Transcripts::Hit> Transcripts::search(const QString &text) const
{
    QList<Hit> out;
    const auto words = text.simplified().split(' '_L1, Qt::SkipEmptyParts);
    for (const auto &t : m_list) {
        if (words.isEmpty()) {
            out << Hit {t.key(), -1};
            continue;
        }
        const QString head = t.video.title + ' '_L1 + t.video.channel + ' '_L1 + t.note + ' '_L1 + t.tags.join(' '_L1);
        if (std::all_of(words.begin(), words.end(), [&](const QString &w) { return head.contains(w, Qt::CaseInsensitive); })) {
            out << Hit {t.key(), -1};
            continue;
        }
        int found = -1;
        for (int lines = 1; lines <= 2 && found < 0; ++lines) // in one line, or running over two
            for (int i = 0; i < t.cues.size() && found < 0; ++i) {
                const QString around = t.cues[i].text + (lines == 2 && i + 1 < t.cues.size() ? ' '_L1 + t.cues[i + 1].text : QString());
                if (std::all_of(words.begin(), words.end(), [&](const QString &w) { return around.contains(w, Qt::CaseInsensitive); }))
                    found = i;
            }
        if (found >= 0)
            out << Hit {t.key(), found};
    }
    return out;
}

bool Transcripts::automatic()
{
    return appSettings().value("transcripts/automatic", false).toBool();
}

void Transcripts::setAutomatic(bool on)
{
    appSettings().setValue("transcripts/automatic", on);
}

QString Transcripts::markdown(const SavedTranscript &t)
{
    QString out = u"# %1\n\n%2 · [%3](%3) · %4\n\n"_s.arg(t.video.title, t.video.channel, YouTube::url(t.video.id), t.languageName);
    if (!t.note.isEmpty())
        out += u"> %1\n\n"_s.arg(QString(t.note).replace('\n'_L1, u"\n> "_s));
    for (const Cue &c : t.cues)
        out += u"- [%1](%2&t=%3) %4\n"_s.arg(Duration::clock(c.start), YouTube::url(t.video.id))
                   .arg(int(c.start))
                   .arg(QString(c.text).replace('\n'_L1, ' '_L1));
    return out;
}

// ---------------------------------------------------------------- videos that are not open

QString Transcripts::anyKey(const QString &video) const
{
    for (const auto &t : m_list)
        if (t.video.id == video)
            return t.key();
    return {};
}

bool Transcripts::fetching(const QString &video) const
{
    return std::any_of(m_jobs.begin(), m_jobs.end(), [&](const Job &j) { return j.video.id == video; });
}

Transcripts::Work Transcripts::work() const
{
    return {int(m_jobs.size()) + m_reading, m_got + m_known, int(m_failed.size()), m_jobs.isEmpty() ? QString() : m_jobs.first().video.title};
}

void Transcripts::fetch(const QList<Video> &videos, const QString &language, const QString &group)
{
    for (const Video &v : videos) {
        if (v.id.isEmpty() || v.kind != Video::Video_
            || std::any_of(m_jobs.begin(), m_jobs.end(), [&](const Job &j) { return j.video.id == v.id && j.language == language && j.group == group; }))
            continue;
        m_jobs << Job {v, language, group};
        ++m_batch;
    }
    if (!m_jobs.isEmpty() && !m_busy)
        next();
    Q_EMIT workChanged();
}

int Transcripts::fetchLinks(const QString &text, const QString &language, const QString &group)
{
    int n = 0;
    QList<Video> videos;
    const auto parts = text.split(QRegularExpression(u"[\\s,]+"_s), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const Link l = Link::fromUrl(part);
        const QString id = l.kind == Link::Video ? l.id : YouTube::isReal(part) ? part : QString();
        if (!id.isEmpty()) {
            Video v;
            v.id = v.title = id;
            videos << v;
            ++n;
        } else if (l.kind == Link::List) {
            ++n;
            ++m_reading;
            YouTube::run({u"--flat-playlist"_s, u"--no-warnings"_s, u"--playlist-end"_s, u"500"_s, u"--print"_s, u"%(id)s\t%(title)s\t%(channel)s"_s, u"--"_s,
                          u"https://www.youtube.com/playlist?list="_s + l.id},
                         this, [this, language, group, epoch = m_epoch](const QByteArray &out, const QString &error) {
                             if (epoch != m_epoch)
                                 return; // stopped meanwhile
                             --m_reading;
                             QList<Video> list;
                             const auto rows = QString::fromUtf8(out).split('\n'_L1, Qt::SkipEmptyParts);
                             for (const QString &r : rows) {
                                 Video v;
                                 v.id = r.section('\t'_L1, 0, 0);
                                 v.title = r.section('\t'_L1, 1, 1);
                                 v.channel = r.section('\t'_L1, 2, 2);
                                 if (YouTube::isReal(v.id))
                                     list << v;
                             }
                             if (list.isEmpty())
                                 Q_EMIT Library::self().notice(tr("The playlist could not be read: %1").arg(error.left(120)), {});
                             fetch(list, language, group);
                         });
        }
    }
    fetch(videos, language, group);
    return n;
}

void Transcripts::stopFetching()
{
    ++m_epoch;
    ++m_ticket; // what is under way no longer counts
    m_jobs.clear();
    m_busy = false;
    m_reading = m_batch = m_got = m_known = 0;
    m_failed.clear();
    Q_EMIT workChanged();
}

void Transcripts::next()
{
    if (m_jobs.isEmpty()) {
        m_busy = false;
        return;
    }
    m_busy = true;
    const int ticket = ++m_ticket;
    const Job job = m_jobs.first();
    if (job.language.isEmpty()) // kept already, in whatever language: only the group is new
        if (const QString key = anyKey(job.video.id); !key.isEmpty()) {
            addToGroup(job.group, {key});
            ++m_known;
            finish(ticket, {});
            return;
        }
    QTimer::singleShot(120000, this, [this, ticket] { finish(ticket, tr("YouTube did not answer.")); });
    const auto got = [this, ticket, job](VideoInfo i, const QString &error) {
        if (ticket != m_ticket)
            return;
        if (!error.isEmpty()) {
            again(ticket, error);
            return;
        }
        Video v = job.video; // the card may know more than the lookup, or the other way round
        if (v.title.isEmpty() || v.title == v.id)
            v.title = i.video.title;
        if (v.channel.isEmpty())
            v.channel = i.video.channel;
        if (v.channelId.isEmpty())
            v.channelId = i.video.channelId;
        if (v.seconds <= 0)
            v.seconds = i.video.seconds;
        QString name;
        const QString code = YouTube::bestTranscript(i.subtitles, job.language, &name);
        if (code.isEmpty()) {
            finish(ticket, tr("This video has no transcript."));
            return;
        }
        const QString key = SavedTranscript {v, code, {}, {}, {}, {}, {}}.key();
        if (has(v.id, code)) {
            addToGroup(job.group, {key});
            ++m_known;
            finish(ticket, {});
            return;
        }
        YouTube::transcript(v.id, code, this, [this, ticket, v, code, name, key, group = job.group](const QList<Cue> &cues, const QString &problem) {
            if (ticket != m_ticket)
                return;
            if (cues.isEmpty()) {
                again(ticket, problem.isEmpty() ? tr("This video has no transcript.") : problem);
                return;
            }
            ++m_got;
            save(v, code, name, cues, m_batch > 1);
            addToGroup(group, {key});
            finish(ticket, {});
        });
    };
    Q_EMIT workChanged();
    if (YouTube::isReal(job.video.id))
        YouTube::info(job.video.id, this, got);
    else
        QTimer::singleShot(150, this, [got, v = job.video] { got(YouTube::sample(v), {}); });
}

/// Too many requests pass; anything else is final.
void Transcripts::again(int ticket, const QString &error)
{
    if (ticket != m_ticket || m_jobs.isEmpty())
        return;
    if ((error.contains("429"_L1) || error.contains("too many"_L1, Qt::CaseInsensitive)) && m_jobs.first().tries < 2) {
        const int tries = ++m_jobs.first().tries;
        const int now = ++m_ticket;
        QTimer::singleShot(tries * 20000, this, [this, now] {
            if (now == m_ticket)
                next();
        });
        return;
    }
    finish(ticket, error);
}

void Transcripts::finish(int ticket, const QString &error)
{
    if (ticket != m_ticket || m_jobs.isEmpty())
        return;
    const Job job = m_jobs.takeFirst();
    ++m_ticket;
    if (!error.isEmpty()) {
        m_failed << job.video.title;
        if (m_batch == 1)
            Q_EMIT Library::self().notice(tr("“%1”: %2").arg(job.video.title.left(60), error.left(120)), {});
    } else if (m_batch == 1 && m_known) {
        const TranscriptGroup *g = group(job.group);
        Q_EMIT Library::self().notice(g ? tr("Added to “%1”").arg(g->name) : tr("This transcript is already kept"), {});
    }
    if (m_jobs.isEmpty() && m_reading == 0) {
        if (m_batch > 1) {
            const TranscriptGroup *g = group(job.group);
            QStringList parts {g ? tr("%1 transcripts kept in “%2”").arg(m_got).arg(g->name) : tr("%1 transcripts kept").arg(m_got)};
            if (m_known)
                parts << tr("%1 were already there").arg(m_known);
            if (!m_failed.isEmpty())
                parts << tr("%1 without one (%2)").arg(m_failed.size()).arg(m_failed.first().left(40) + (m_failed.size() > 1 ? u"…"_s : QString()));
            Q_EMIT Library::self().notice(parts.join(u" · "_s), {});
        }
        m_batch = m_got = m_known = 0;
        m_failed.clear();
        m_busy = false;
        Q_EMIT workChanged();
        return;
    }
    const int now = m_ticket;
    QTimer::singleShot(YouTube::isReal(job.video.id) ? 500 : 0, this, [this, now] { // not all at once
        if (now == m_ticket)
            next();
    });
    Q_EMIT workChanged();
}

// ---------------------------------------------------------------- groups

void Transcripts::readGroups()
{
    QFile f(folder() + u"/groups.list"_s);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto list = QJsonDocument::fromJson(f.readAll()).array();
    for (const auto &x : list) {
        const QJsonObject o = x.toObject();
        TranscriptGroup g {o["id"_L1].toString(), o["name"_L1].toString(), {}};
        for (const auto &k : o["keys"_L1].toArray())
            g.keys << k.toString();
        if (!g.id.isEmpty())
            m_groups << g;
    }
}

void Transcripts::writeGroups()
{
    QJsonArray list;
    for (const auto &g : std::as_const(m_groups))
        list << QJsonObject {{u"id"_s, g.id}, {u"name"_s, g.name}, {u"keys"_s, QJsonArray::fromStringList(g.keys)}};
    QDir().mkpath(folder());
    QSaveFile f(folder() + u"/groups.list"_s);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
        f.commit();
    }
    Q_EMIT groupsChanged();
}

const TranscriptGroup *Transcripts::group(const QString &id) const
{
    for (const auto &g : m_groups)
        if (g.id == id)
            return &g;
    return nullptr;
}

QList<const SavedTranscript *> Transcripts::inGroup(const QString &id) const
{
    QList<const SavedTranscript *> out;
    if (const TranscriptGroup *g = group(id))
        for (const QString &k : g->keys)
            if (const SavedTranscript *t = find(k))
                out << t;
    return out;
}

QStringList Transcripts::groupsOf(const QString &key) const
{
    QStringList out;
    for (const auto &g : m_groups)
        if (g.keys.contains(key))
            out << g.id;
    return out;
}

QString Transcripts::createGroup(const QString &name)
{
    const QString n = name.simplified().left(120);
    if (n.isEmpty())
        return {};
    for (const auto &g : std::as_const(m_groups))
        if (g.name.compare(n, Qt::CaseInsensitive) == 0)
            return g.id;
    m_groups << TranscriptGroup {QUuid::createUuid().toString(QUuid::Id128), n, {}};
    const QString id = m_groups.last().id;
    writeGroups();
    return id;
}

void Transcripts::renameGroup(const QString &id, const QString &name)
{
    const QString n = name.simplified().left(120);
    for (auto &g : m_groups)
        if (g.id == id && !n.isEmpty() && g.name != n) {
            g.name = n;
            writeGroups();
            return;
        }
}

void Transcripts::removeGroup(const QString &id)
{
    for (qsizetype i = 0; i < m_groups.size(); ++i)
        if (m_groups[i].id == id) {
            const TranscriptGroup old = m_groups.takeAt(i);
            writeGroups();
            Q_EMIT Library::self().notice(tr("Group “%1” removed; its transcripts stay").arg(old.name), [this, old, i] {
                m_groups.insert(qMin(i, m_groups.size()), old);
                writeGroups();
            });
            return;
        }
}

void Transcripts::addToGroup(const QString &id, const QStringList &keys)
{
    for (auto &g : m_groups)
        if (g.id == id) {
            const auto before = g.keys.size();
            for (const QString &k : keys)
                if (!g.keys.contains(k))
                    g.keys << k;
            if (g.keys.size() != before)
                writeGroups();
            return;
        }
}

void Transcripts::removeFromGroup(const QString &id, const QStringList &keys)
{
    for (auto &g : m_groups)
        if (g.id == id) {
            const auto old = g.keys;
            g.keys.removeIf([&](const QString &k) { return keys.contains(k); });
            if (g.keys == old)
                return;
            writeGroups();
            Q_EMIT Library::self().notice(tr("Removed from “%1”").arg(g.name), [this, id, old] {
                for (auto &x : m_groups)
                    if (x.id == id) {
                        x.keys = old;
                        writeGroups();
                    }
            });
            return;
        }
}

void Transcripts::moveInGroup(const QString &id, const QString &key, int by)
{
    for (auto &g : m_groups)
        if (g.id == id) {
            const auto from = g.keys.indexOf(key);
            // Past the neighbor one can see: keys of removed transcripts do not count.
            auto to = from;
            for (auto i = from + by; from >= 0 && i >= 0 && i < g.keys.size(); i += by)
                if (find(g.keys[i])) {
                    to = i;
                    break;
                }
            if (from < 0 || to == from)
                return;
            g.keys.move(from, to);
            writeGroups();
            return;
        }
}

QString Transcripts::together(const QString &title, const QList<const SavedTranscript *> &list, Style style)
{
    QString out = style == Markdown ? u"# %1\n\n"_s.arg(title) : title + '\n'_L1 + QString(qMin(title.size(), 60), '='_L1) + u"\n\n"_s;
    int n = 0;
    for (const SavedTranscript *t : list) {
        ++n;
        if (style == Markdown) {
            out += u"## %1. "_s.arg(n) + markdown(*t).mid(2) + '\n'_L1;
            continue;
        }
        out += u"%1. %2\n%3\n%4\n"_s.arg(QString::number(n), t->video.title, QStringList {t->video.channel, t->languageName}.join(u" · "_s),
                                         YouTube::url(t->video.id));
        if (!t->note.isEmpty())
            out += tr("Note: %1").arg(t->note) + '\n'_L1;
        out += '\n'_L1 + YouTube::render(t->cues, style == Times ? YouTube::Timestamps : YouTube::Plain).trimmed() + u"\n\n"_s;
        if (n < list.size())
            out += QString(60, '-'_L1) + u"\n\n"_s;
    }
    return out;
}

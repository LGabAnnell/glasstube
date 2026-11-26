// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notes/Notes.h"

#include "model/Duration.h"
#include "youtube/YouTube.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

#include <algorithm>
using namespace Qt::StringLiterals;

static QString storePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/glasstube/notes.json"_s;
}

Notes &Notes::self()
{
    static auto *n = new Notes;
    return *n;
}

Notes::Notes()
{
    m_save = new QTimer(this);
    m_save->setSingleShot(true);
    m_save->setInterval(400);
    connect(m_save, &QTimer::timeout, this, &Notes::save);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_save->isActive())
            save();
    });
    load();
}

void Notes::load()
{
    QFile f(storePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    for (const auto &x : QJsonDocument::fromJson(f.readAll()).object()["notes"_L1].toArray()) {
        const QJsonObject o = x.toObject(), v = o["video"_L1].toObject();
        Note n;
        n.id = o["id"_L1].toString();
        n.video.id = v["id"_L1].toString();
        n.video.title = v["title"_L1].toString();
        n.video.channel = v["channel"_L1].toString();
        n.video.channelId = v["channelId"_L1].toString();
        n.video.seconds = v["seconds"_L1].toInt();
        n.time = o["time"_L1].toDouble();
        n.text = o["text"_L1].toString();
        for (const auto &t : o["tags"_L1].toArray())
            n.tags << t.toString();
        n.color = qBound(0, o["color"_L1].toInt(), colors() - 1);
        n.made = o["made"_L1].toInteger();
        n.changed = o["changed"_L1].toInteger(n.made);
        if (!n.id.isEmpty() && !n.video.id.isEmpty())
            m_all << n;
    }
}

void Notes::save()
{
    m_save->stop();
    QJsonArray a;
    for (const Note &n : std::as_const(m_all))
        a << QJsonObject {{u"id"_s, n.id},
                          {u"time"_s, n.time},
                          {u"text"_s, n.text},
                          {u"tags"_s, QJsonArray::fromStringList(n.tags)},
                          {u"color"_s, n.color},
                          {u"made"_s, n.made},
                          {u"changed"_s, n.changed},
                          {u"video"_s,
                           QJsonObject {{u"id"_s, n.video.id},
                                        {u"title"_s, n.video.title},
                                        {u"channel"_s, n.video.channel},
                                        {u"channelId"_s, n.video.channelId},
                                        {u"seconds"_s, n.video.seconds}}}};
    QDir().mkpath(QFileInfo(storePath()).path());
    QSaveFile f(storePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject {{u"version"_s, 1}, {u"notes"_s, a}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void Notes::later()
{
    m_save->start();
    Q_EMIT changed();
}

QList<Note> Notes::of(const QString &videoId) const
{
    QList<Note> l;
    for (const Note &n : m_all)
        if (n.video.id == videoId)
            l << n;
    std::stable_sort(l.begin(), l.end(), [](const Note &a, const Note &b) { return a.time < b.time; });
    return l;
}

int Notes::count(const QString &videoId) const
{
    return int(std::count_if(m_all.begin(), m_all.end(), [&](const Note &n) { return n.video.id == videoId; }));
}

const Note *Notes::find(const QString &id) const
{
    for (const Note &n : m_all)
        if (n.id == id)
            return &n;
    return nullptr;
}

static Video small(const Video &v) // only what a note needs to open it again
{
    Video s;
    s.id = v.id;
    s.title = v.title;
    s.channel = v.channel;
    s.channelId = v.channelId;
    s.seconds = v.seconds;
    return s;
}

QString Notes::add(Note n)
{
    n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    n.made = n.changed = QDateTime::currentSecsSinceEpoch();
    n.video = small(n.video);
    n.color = qBound(0, n.color, colors() - 1);
    m_all << n;
    later();
    return n.id;
}

void Notes::change(const Note &n)
{
    for (Note &x : m_all)
        if (x.id == n.id) {
            const qint64 made = x.made;
            const Video v = x.video;
            x = n;
            x.made = made;
            x.video = v;
            x.color = qBound(0, x.color, colors() - 1);
            x.changed = QDateTime::currentSecsSinceEpoch();
            later();
            return;
        }
}

void Notes::remove(const QString &id)
{
    if (m_all.removeIf([&](const Note &n) { return n.id == id; }))
        later();
}

void Notes::restore(const Note &n)
{
    if (!find(n.id)) {
        m_all << n;
        later();
    }
}

QStringList Notes::tags() const
{
    QHash<QString, int> uses;
    QHash<QString, QString> spelled; // the first way it was written
    for (const Note &n : m_all)
        for (const QString &t : n.tags) {
            ++uses[t.toLower()];
            if (!spelled.contains(t.toLower()))
                spelled[t.toLower()] = t;
        }
    QStringList l = spelled.keys();
    std::sort(l.begin(), l.end(), [&](const QString &a, const QString &b) { return uses[a] != uses[b] ? uses[a] > uses[b] : a < b; });
    for (QString &t : l)
        t = spelled[t];
    return l;
}

int Notes::colors()
{
    return 8;
}

QColor Notes::color(int i)
{
    // Chosen by the user to tell notes apart; legible as marks on any picture and in either theme.
    static const QColor c[]
        = {QColor(0xf2c230), QColor(0xf08a3c), QColor(0xe5484d), QColor(0xe25fa8), QColor(0x9b6cf0), QColor(0x4a8ff0), QColor(0x2bb5a8), QColor(0x5cc05a)};
    return c[qBound(0, i, colors() - 1)];
}

QString Notes::colorName(int i)
{
    const QString names[] = {tr("Yellow"), tr("Orange"), tr("Red"), tr("Pink"), tr("Purple"), tr("Blue"), tr("Teal"), tr("Green")};
    return names[qBound(0, i, colors() - 1)];
}

QStringList Notes::tagsIn(const QString &text)
{
    static const QRegularExpression tag(u"(?:^|(?<=\\s))#([\\w][\\w\\-]*)"_s, QRegularExpression::UseUnicodePropertiesOption);
    QStringList l;
    for (auto it = tag.globalMatch(text); it.hasNext();) {
        const QString t = it.next().captured(1);
        if (!l.contains(t, Qt::CaseInsensitive) && !t.front().isDigit())
            l << t;
    }
    return l;
}

QStringList Notes::parseTags(const QString &text)
{
    static const QRegularExpression split(u"[,\\s]+"_s);
    QStringList l;
    for (QString t : text.split(split, Qt::SkipEmptyParts)) {
        while (t.startsWith('#'_L1))
            t.remove(0, 1);
        if (!t.isEmpty() && !l.contains(t, Qt::CaseInsensitive))
            l << t.left(40);
    }
    return l;
}

static QList<QList<Note>> byVideo(const QList<Note> &notes)
{
    QList<QList<Note>> groups;
    QHash<QString, int> at;
    for (const Note &n : notes) {
        if (!at.contains(n.video.id)) {
            at[n.video.id] = int(groups.size());
            groups << QList<Note>();
        }
        groups[at[n.video.id]] << n;
    }
    for (auto &g : groups)
        std::stable_sort(g.begin(), g.end(), [](const Note &a, const Note &b) { return a.time < b.time; });
    return groups;
}

QString Notes::markdown(const QList<Note> &notes)
{
    QString s;
    for (const auto &g : byVideo(notes)) {
        const Video &v = g.first().video;
        s += u"## %1\n\n"_s.arg(v.title.isEmpty() ? v.id : v.title);
        if (!v.channel.isEmpty())
            s += u"*%1*\n\n"_s.arg(v.channel);
        for (const Note &n : g) {
            const QString when = Duration::clock(n.time);
            const QString link = YouTube::isReal(v.id) ? u"[%1](https://www.youtube.com/watch?v=%2&t=%3s)"_s.arg(when, v.id).arg(int(n.time)) : when;
            QString text = n.text.trimmed();
            text.replace('\n'_L1, u"\n  "_s);
            s += u"- **%1** · %2: %3"_s.arg(link, colorName(n.color), text);
            if (!n.tags.isEmpty())
                s += u" `#"_s + n.tags.join(u"` `#"_s) + u"`"_s;
            s += '\n'_L1;
        }
        s += '\n'_L1;
    }
    return s;
}

QString Notes::plain(const QList<Note> &notes)
{
    QString s;
    for (const auto &g : byVideo(notes)) {
        const Video &v = g.first().video;
        s += (v.title.isEmpty() ? v.id : v.title) + (v.channel.isEmpty() ? QString() : u" · "_s + v.channel) + '\n'_L1;
        if (YouTube::isReal(v.id))
            s += YouTube::url(v.id) + '\n'_L1;
        for (const Note &n : g)
            s += u"  %1  [%2]%3  %4\n"_s.arg(Duration::clock(n.time), colorName(n.color), n.tags.isEmpty() ? QString() : u" #"_s + n.tags.join(u" #"_s),
                                             QString(n.text.trimmed()).replace('\n'_L1, u"\n        "_s));
        s += '\n'_L1;
    }
    return s;
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QHash>
#include <QObject>

#include <functional>
#include <memory>
class QProcess;

/// Every video of a channel (or any list), with what one can sort and filter by.
class ChannelIndex : public QObject
{
    Q_OBJECT
public:
    struct Entry
    {
        Video video;
        qint64 views = -1, when = 0; // seconds since 1970, about
    };
    enum Sort { Latest, Popular, Oldest, Longest, Shortest, Title };
    struct Filter
    {
        int shortest = 0, longest = 0; // seconds; 0: any
        int youngest = 0, oldest = 0; // days ago: at least, at most; 0: any
        qint64 views = 0; // at least
        enum Watched { Any, Not, Started, Done } watched = Any;
        QString words;
        bool active() const { return shortest || longest || youngest || oldest || views || watched != Any || !words.isEmpty(); }
        bool passes(const Entry &e) const;
    };
    /// Pure: what is left, in order. Latest keeps the order it came in.
    static QList<Video> arrange(const QList<Entry> &all, Sort sort, const Filter &f);
    static Entry from(const Video &v); // from the words on a card
    static ChannelIndex &self();
    /// `part` gets everything there is so far, again and again; `done` follows. Kept for half an hour.
    void get(const QString &listId, QObject *owner, std::function<void(const QList<Entry> &)> part, std::function<void(QString error)> done);
    static bool parse(const QString &line, Entry *out);

private:
    struct Kept
    {
        QList<Entry> list;
        qint64 at = 0;
    };
    QHash<QString, Kept> m_kept;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>

/// A comment section that was kept.
struct SavedComments
{
    Video video;
    QDateTime saved;
    QList<Comment> list; // in YouTube's order, replies inside
    bool whole = false; // nothing was left out
    int total() const;
};

/// Keeps comment sections, whole or in part, and writes them to files.
class CommentArchive : public QObject
{
    Q_OBJECT
public:
    struct Options
    {
        int from = 1, to = 0; // which of the top-level comments; to 0: up to the end
        bool replies = true;
        int repliesEach = 0; // 0: all of them
        QString file; // also written here, when given
    };
    struct Work
    {
        Video video;
        int comments = 0, replies = 0, wanted = 0, waiting = 0;
        bool active = false;
    };
    static CommentArchive &self();
    const QList<SavedComments> &all() const { return m_list; }
    const SavedComments *find(const QString &video) const;
    /// One after the other. `key` saves a lookup when the comments are known already.
    void fetch(const Video &v, const Options &o, const QString &key = {});
    Work work() const;
    bool fetching(const QString &video) const;
    /// Ends what is under way; what has arrived is kept.
    void stop();
    void remove(const QString &video);

    /// txt, md, csv or json, by the name of the file. Error, or empty.
    static QString write(const QString &file, const SavedComments &c);
    static QByteArray render(const QString &format, const SavedComments &c);
    static qint64 number(const QString &likes); // "1.2K"
    static qint64 ageSeconds(const QString &age); // "3 years ago", roughly

Q_SIGNALS:
    void changed();
    void workChanged();

private:
    CommentArchive();
    QString folder() const;
    void store(const SavedComments &c) const;
    void begin();
    void page(const QString &key, int tries = 0);
    void nextReplies();
    void replies(int index, const QString &key, int tries = 0);
    void done(const QString &problem);
    struct Job
    {
        Video video;
        Options options;
        QString key;
    };
    QList<Job> m_jobs;
    SavedComments m_now;
    QList<int> m_needReplies; // of the page that just came
    QString m_next;
    int m_seen = 0, m_replies = 0, m_flying = 0, m_round = 0;
    bool m_busy = false;
    QList<SavedComments> m_list; // newest first
};

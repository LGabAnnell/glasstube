// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "services/YouTube.h"

#include <QDateTime>
#include <QObject>
#include <QRegularExpression>

/// A transcript that was kept.
struct SavedTranscript
{
    Video video;
    QString language, languageName, note;
    QStringList tags;
    QDateTime saved;
    QList<Cue> cues;
    QString key() const { return video.id + '.' + QString(language).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9-]")), QStringLiteral("_")); }
};

/// Transcripts kept together, in an order of their own (a playlist's, for example).
struct TranscriptGroup
{
    QString id, name;
    QStringList keys;
};

/// Every transcript that was kept, one file each.
class Transcripts : public QObject
{
    Q_OBJECT
public:
    static Transcripts &self();
    const QList<SavedTranscript> &all() const { return m_list; }
    const SavedTranscript *find(const QString &key) const;
    bool has(const QString &video, const QString &language) const;
    void save(const Video &v, const QString &language, const QString &languageName, const QList<Cue> &cues, bool quiet = false);
    void remove(const QString &key);
    void setNote(const QString &key, const QString &note);
    void setTags(const QString &key, const QStringList &tags);
    /// Where all words of `text` occur: transcript and line. Empty text matches everything (line -1).
    struct Hit
    {
        QString key;
        int line;
    };
    QList<Hit> search(const QString &text) const;
    /// Gets and keeps the transcripts of videos that need not be open, one after the other.
    void fetch(const QList<Video> &videos, const QString &language = {}, const QString &group = {});
    /// Every video in the links of a text, playlists included. Returns how many links there were.
    int fetchLinks(const QString &text, const QString &language = {}, const QString &group = {});
    void stopFetching();
    struct Work
    {
        int left = 0, done = 0, failed = 0;
        QString title;
    };
    Work work() const;
    bool fetching(const QString &video) const;
    QString anyKey(const QString &video) const; // of a kept transcript; empty if none
    const QList<TranscriptGroup> &groups() const { return m_groups; }
    const TranscriptGroup *group(const QString &id) const;
    QList<const SavedTranscript *> inGroup(const QString &id) const; // in its order
    QStringList groupsOf(const QString &key) const;
    QString createGroup(const QString &name); // its id; an existing one if the name is taken
    void renameGroup(const QString &id, const QString &name);
    void removeGroup(const QString &id); // the transcripts stay
    void addToGroup(const QString &id, const QStringList &keys);
    void removeFromGroup(const QString &id, const QStringList &keys);
    void moveInGroup(const QString &id, const QString &key, int by);
    /// All of them in one text: plain, with times, or Markdown with links.
    enum Style { Plain, Times, Markdown };
    static QString together(const QString &title, const QList<const SavedTranscript *> &list, Style style);
    static bool automatic(); // keep the transcript of whatever is watched
    static void setAutomatic(bool on);
    static QString markdown(const SavedTranscript &t);

Q_SIGNALS:
    void changed();
    void groupsChanged();
    void workChanged();

private:
    Transcripts();
    QString folder() const;
    void write(const SavedTranscript &t) const;
    void readGroups();
    void writeGroups();
    QList<TranscriptGroup> m_groups;
    struct Job
    {
        Video video;
        QString language, group;
        int tries = 0;
    };
    void next();
    void finish(int ticket, const QString &error);
    void again(int ticket, const QString &error);
    QList<Job> m_jobs; // the first is being fetched when m_busy
    bool m_busy = false;
    int m_ticket = 0, m_epoch = 0, m_reading = 0, m_batch = 0, m_got = 0, m_known = 0;
    QStringList m_failed;
    QList<SavedTranscript> m_list; // newest first
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "downloads/Downloader.h"
#include "downloads/DownloadOptions.h"

#include <QJsonObject>
#include <QObject>
#include <QSet>

#include <functional>

/// A playlist kept on this computer.
struct Playlist
{
    QString name;
    QList<Video> videos;
};
struct FeedGroup;

/// What the user collects, kept in library.json.
class Library : public QObject
{
    Q_OBJECT
public:
    static Library &self();

    const QList<Video> &queue() const { return m_queue; }
    int queueAt() const { return m_queueAt; }
    void setQueueAt(int i);
    void enqueue(const Video &v, bool next = false);
    void removeQueued(int i);
    void moveQueued(int from, int to);
    void shuffleQueue();
    void clearQueue();
    void playAll(const QList<Video> &v, bool shuffle);
    /// A mix or playlist as the queue; `g` is its first part, more comes while it plays.
    void playList(const QString &title, const QString &listId, const FeedGroup &g, const QString &current, bool anew = false);
    void enqueueAll(const QList<Video> &v);
    QString listTitle() const { return m_listId.isEmpty() ? QString() : m_listTitle; }
    QString listId() const { return m_listId; }

    const QList<Video> &watchedToday() const { return m_today; }
    QList<Video> watchedEarlier(int day) const { return m_earlier.value(day); }
    int earlierDays() const { return int(m_earlier.size()); }
    bool historyPaused() const { return m_historyPaused; }
    void setHistoryPaused(bool on);
    void watched(const Video &v);
    void removeWatched(const QString &id);
    void clearHistory();

    /// Local profiles: each keeps its own history, playlists, subscriptions, queue, progress and downloads.
    void useProfile(const QString &id);

    const QList<Playlist> &playlists() const { return m_playlists; }
    const Playlist *playlist(const QString &name) const;
    void createPlaylist(const QString &name);
    void removePlaylist(const QString &name);
    void setInPlaylist(const QString &name, const Video &v, bool in);
    bool inPlaylist(const QString &name, const Video &v) const;
    void movePlaylistItem(const QString &name, int from, int to);

    QStringList subscriptions() const { return m_subscriptions; }
    /// The name a local subscription was made with; the id when unknown.
    QString subscriptionName(const QString &channel) const { return m_subscriptionNames.value(channel, channel); }
    bool subscribed(const QString &channel) const { return m_subscriptions.contains(channel); }
    /// `name` is what the notice says; the channel id is what is kept.
    void setSubscribed(const QString &channel, bool on, const QString &name = {});

    const QList<Download *> &downloads() const { return m_downloads; }
    Download *download(const Video &v, const DownloadOptions &o);
    void removeDownload(Download *d);
    void resumeDownload(Download *d);
    void pauseDownloads();
    void resumeDownloads();
    /// A finished copy of this video, if its file is still there.
    QString downloaded(const QString &id) const;

    /// How far each video was watched.
    void setProgress(const Video &v, double position, double duration);
    double position(const QString &id) const;
    double fraction(const QString &id) const; // 0 when unknown
    QList<Video> continueWatching() const; // started and not finished, latest first
    void forgetProgress(const QString &id);
    struct Seen
    {
        Video video;
        double fraction;
        qint64 when;
    };
    QList<Seen> seen() const;

    /// Comments written here, newest first.
    struct Written
    {
        QString id, parent, text;
        Video video;
        qint64 when;
    };
    const QList<Written> &written() const { return m_written; }
    void wrote(const Written &w);
    void unwrote(const QString &id);
    bool isMine(const QString &commentId) const;
    QString draft(const QString &key) const { return m_drafts.value(key); }
    void setDraft(const QString &key, const QString &text);

    /// Tabs as they were when the app closed.
    QJsonObject session() const;
    void setSession(const QJsonObject &o);

    QList<Comment> &comments(const Video &v); // sample plus what was written here

Q_SIGNALS:
    void queueChanged();
    void historyChanged();
    void playlistsChanged();
    void subscriptionsChanged();
    void writtenChanged();
    void progressChanged();
    void downloadsChanged(); // one was added or removed
    void profileChanged();
    void queuedFrom(const QPixmap &pm, const QRect &global);
    /// Short notice; `undo` may be empty.
    void notice(const QString &text, const std::function<void()> &undo);

private:
    Library();
    void load();
    void save() const;
    QList<Video> m_queue, m_today;
    QList<QList<Video>> m_earlier;
    QList<Playlist> m_playlists;
    QStringList m_subscriptions;
    QHash<QString, QString> m_subscriptionNames; // channel id -> name
    QList<Download *> m_downloads;
    QHash<QString, QList<Comment>> m_comments;
    struct Mark
    {
        double at = 0, of = 0;
        qint64 when = 0;
        Video video;
    };
    QHash<QString, Mark> m_marks;
    QList<Written> m_written;
    QHash<QString, QString> m_drafts;
    class QTimer *m_save = nullptr;
    void pump(); // starts downloads whose turn has come
    void watch(Download *d);
    void extendList();
    QString m_listId, m_listTitle, m_listMore;
    bool m_extending = false;
    int m_queueAt = -1;
    bool m_historyPaused = false;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QThread>
#include <QWaitCondition>

#include <atomic>
class QNetworkAccessManager;
class QNetworkReply;
struct mpv_handle;

/// Where in a stream a moment is: read from the sidx box (mp4) or Cues (webm).
struct SegmentIndex
{
    struct Entry
    {
        double time;
        qint64 from, to;
    };
    QList<Entry> entries;
    bool valid() const { return !entries.isEmpty(); }
    const Entry *at(double seconds) const;
    /// Empty while `head` is not enough.
    static SegmentIndex parse(const QByteArray &head, qint64 total);
};

/// Sits between YouTube and mpv. Fetches pieces in parallel, keeps what was seen, and can
/// fetch a moment before it is asked for. mpv reads it through the gt:// protocol.
class MediaCache : public QObject
{
    Q_OBJECT
public:
    static MediaCache &self();
    static constexpr qint64 chunk = 256 * 1024;
    enum Priority { Reading = 0, Ahead = 1, Likely = 2, Idle = 3 };

    /// Makes a stream known; returns its gt:// address.
    QString add(const QString &key, const QString &url, const QString &userAgent, qint64 size);
    static void attach(mpv_handle *mpv);

    /// Fetches what is needed to show this moment, if the index is known (else the index).
    void prepare(const QString &key, double seconds, Priority p = Likely);
    /// The beginning: header, index and first segment.
    void prepareStart(const QString &key, Priority p = Idle);
    bool ready(const QString &key, double seconds);
    void forget(const QString &videoId);
    void dropGuesses(); // what was only fetched in case
    qint64 bytesHeld() const { return m_held; }

    // For the mpv callbacks; called on mpv's threads.
    struct Reader
    {
        QString key;
        qint64 pos = 0;
        std::atomic<bool> cancelled {false};
    };
    qint64 read(Reader *r, char *buf, qint64 n);
    void seekTo(Reader *r, qint64 pos);
    qint64 size(const QString &key);
    bool known(const QString &key);
    /// YouTube kept refusing this stream (video id/format id) lately: better choose another format.
    bool refused(const QString &key);
    void wake();
    void setHeldLimit(qint64 bytes) { m_maxHeld = bytes; } // for tests; normally 512 MiB

private:
    MediaCache();
    ~MediaCache() override;
    struct Stream
    {
        QString url, agent;
        qint64 size = 0, used = 0;
        qint64 at = -1; // the piece last read; trim() keeps what is around it
        QHash<qint64, QByteArray> have;
        QSet<qint64> asked;
        SegmentIndex index;
        bool indexTried = false, failed = false;
        int errors = 0;
        int refusals = 0; // rounds of 403s in a row (pieces refused together count once)
        qint64 refusedAt = 0;
    };
    struct Want
    {
        QString key;
        qint64 n;
        Priority p;
        quint64 order;
        int again = 0;
    };
    struct Flight
    {
        QString key;
        qint64 n;
        Priority p;
        QNetworkReply *reply;
        QByteArray got;
        qint64 bytes = 0, moved = 0; // how much has come, and when the last of it did
        int again = 0;
    };
    void unstick(); // on the network thread
    void send(const Want &w); // locked
    void want(const QString &key, qint64 n, Priority p); // locked
    void wantRange(const QString &key, qint64 from, qint64 to, Priority p); // locked
    void readIndex(Stream &s); // locked
    void kick();
    void pump(); // on the network thread
    void trim(); // locked
    void finished(QNetworkReply *r);

    QThread m_thread;
    QObject *m_worker;
    QHash<QString, qint64> m_refused; // key -> until when (ms since the epoch)
    qint64 m_quietUntil = 0; // after a 403, no guesses until then (ms since the epoch)
    qint64 m_holdUntil = 0; // after a 401 (too many requests), nothing at all is asked until then
    qint64 m_nextSend = 0; // paces requests: 40 a second, six at once after a pause
    bool m_pumpLater = false;
    qint64 m_maxHeld = 512LL * 1024 * 1024; // what the pieces in memory may add up to
    QNetworkAccessManager *m_net = nullptr;
    mutable QMutex m_lock;
    QWaitCondition m_arrived;
    QHash<QString, Stream> m_streams;
    QHash<QString, double> m_pendingPrepare; // waiting for the index
    QList<Want> m_wants;
    QList<Flight> m_flights; // network thread, under m_lock
    std::atomic<qint64> m_held {0};
    quint64 m_order = 0;
    qint64 m_clock = 0;
};

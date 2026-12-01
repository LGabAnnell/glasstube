// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "media/MediaCache.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QtEndian>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cstring>
#include <mpv/stream_cb.h>
using namespace Qt::StringLiterals;

static constexpr int maxFlights = 6;

// ---------------------------------------------------------------- index

const SegmentIndex::Entry *SegmentIndex::at(double s) const
{
    const Entry *e = nullptr;
    for (const Entry &x : entries) {
        if (x.time > s + 0.001)
            break;
        e = &x;
    }
    return e;
}

namespace
{
quint32 be32(const char *p)
{
    return qFromBigEndian<quint32>(p);
}
quint64 be64(const char *p)
{
    return qFromBigEndian<quint64>(p);
}

SegmentIndex parseMp4(const QByteArray &b)
{
    SegmentIndex out;
    qint64 at = 0;
    while (at + 8 <= b.size()) {
        qint64 size = be32(b.constData() + at);
        const QByteArrayView type(b.constData() + at + 4, 4);
        if (size == 1 && at + 16 <= b.size())
            size = qint64(be64(b.constData() + at + 8));
        if (size < 8)
            return {};
        if (type == "sidx") {
            if (at + size > b.size())
                return {};
            const char *p = b.constData() + at + 8, *end = b.constData() + at + size;
            const int version = quint8(*p);
            p += 8; // version, flags, reference id
            if (end - p < 24)
                return {};
            const double scale = be32(p);
            p += 4;
            quint64 time = version ? be64(p) : be32(p);
            p += version ? 8 : 4;
            quint64 offset = version ? be64(p) : be32(p);
            p += version ? 8 : 4;
            p += 2;
            const int n = qFromBigEndian<quint16>(p);
            p += 2;
            if (scale <= 0 || end - p < n * 12)
                return {};
            qint64 from = at + size + qint64(offset);
            for (int i = 0; i < n; ++i, p += 12) {
                const qint64 bytes = be32(p) & 0x7fffffff;
                out.entries << SegmentIndex::Entry {double(time) / scale, from, from + bytes - 1};
                from += bytes;
                time += be32(p + 4);
            }
            return out;
        }
        if (type == "mdat" || type == "moof")
            return {};
        at += size;
    }
    return {};
}

struct Ebml
{
    const QByteArray &b;
    qint64 at;
    quint64 number(bool keepMarker, bool *ok)
    {
        *ok = false;
        if (at >= b.size())
            return 0;
        const quint8 first = quint8(b[at]);
        int len = 1;
        while (len <= 8 && !(first & (0x80 >> (len - 1))))
            ++len;
        if (len > 8 || at + len > b.size())
            return 0;
        quint64 v = keepMarker ? first : first & (0xff >> len);
        bool ones = !keepMarker && v == quint64(0xff >> len);
        for (int i = 1; i < len; ++i) {
            const quint8 c = quint8(b[at + i]);
            ones &= c == 0xff;
            v = v << 8 | c;
        }
        at += len;
        *ok = true;
        return ones ? ~quint64(0) : v; // unknown size
    }
    quint64 integer(qint64 n) const
    {
        quint64 v = 0;
        for (qint64 i = 0; i < n && i < 8 && at + i < b.size(); ++i)
            v = v << 8 | quint8(b[at + i]);
        return v;
    }
};

SegmentIndex parseWebm(const QByteArray &b, qint64 total)
{
    SegmentIndex out;
    double scale = 1e6; // ns per tick
    qint64 base = -1;
    Ebml e {b, 0};
    bool ok;
    while (e.at < b.size()) {
        const quint64 id = e.number(true, &ok);
        if (!ok)
            return {};
        const quint64 size = e.number(false, &ok);
        if (!ok)
            return {};
        if (id == 0x18538067) { // Segment: step in
            base = e.at;
            continue;
        }
        if (id == 0x1549A966) // Info: step in
            continue;
        if (id == 0x2AD7B1)
            scale = double(e.integer(qint64(size)));
        if (id == 0x1F43B675) // the first cluster: no cues before it
            return {};
        if (id == 0x1C53BB6B) { // Cues
            const qint64 end = e.at + qint64(size);
            if (base < 0 || end > b.size())
                return {};
            while (e.at < end) {
                const quint64 pid = e.number(true, &ok);
                const quint64 psize = ok ? e.number(false, &ok) : 0;
                if (!ok)
                    return {};
                const qint64 pend = e.at + qint64(psize);
                if (pid == 0xBB) {
                    double time = -1;
                    qint64 pos = -1;
                    while (e.at < pend) {
                        const quint64 cid = e.number(true, &ok);
                        const quint64 csize = ok ? e.number(false, &ok) : 0;
                        if (!ok)
                            return {};
                        if (cid == 0xB7) // positions: step in
                            continue;
                        if (cid == 0xB3)
                            time = double(e.integer(qint64(csize))) * scale / 1e9;
                        else if (cid == 0xF1)
                            pos = base + qint64(e.integer(qint64(csize)));
                        e.at += qint64(csize);
                    }
                    if (time >= 0 && pos >= 0)
                        out.entries << SegmentIndex::Entry {time, pos, 0};
                }
                e.at = pend;
            }
            for (qsizetype i = 0; i < out.entries.size(); ++i)
                out.entries[i].to = i + 1 < out.entries.size() ? out.entries[i + 1].from - 1 : total - 1;
            return out;
        }
        if (size == ~quint64(0))
            return {};
        e.at += qint64(size);
    }
    return {};
}
}

SegmentIndex SegmentIndex::parse(const QByteArray &head, qint64 total)
{
    if (head.size() < 16)
        return {};
    return head.startsWith("\x1a\x45\xdf\xa3") ? parseWebm(head, total) : parseMp4(head);
}

// ---------------------------------------------------------------- cache

MediaCache &MediaCache::self()
{
    static auto *c = new MediaCache; // outlives mpv's threads
    return *c;
}

MediaCache::MediaCache()
{
    m_worker = new QObject;
    m_worker->moveToThread(&m_thread);
    m_thread.setObjectName(u"media"_s);
    m_thread.start(QThread::HighPriority);
    QMetaObject::invokeMethod(m_worker, [this] {
        m_net = new QNetworkAccessManager;
        m_net->setTransferTimeout(12000);
        auto *t = new QTimer(m_worker);
        connect(t, &QTimer::timeout, m_worker, [this] {
            unstick();
            if (m_quietUntil && QDateTime::currentMSecsSinceEpoch() >= m_quietUntil) {
                m_quietUntil = 0; // guesses that waited out a refusal go now
                pump();
            }
        });
        t->start(400);
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        QMetaObject::invokeMethod(
            m_worker,
            [this] {
                QList<QNetworkReply *> open;
                {
                    QMutexLocker l(&m_lock);
                    m_wants.clear();
                    for (const Flight &f : std::as_const(m_flights))
                        open << f.reply;
                    m_flights.clear();
                    for (Stream &s : m_streams)
                        s.failed = true;
                    m_arrived.wakeAll();
                }
                for (auto *r : open) {
                    r->disconnect();
                    r->abort();
                    delete r;
                }
                delete m_net;
                m_net = nullptr;
            },
            Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait(2000);
    });
}

MediaCache::~MediaCache() = default;

QString MediaCache::add(const QString &key, const QString &url, const QString &agent, qint64 size)
{
    QMutexLocker l(&m_lock);
    Stream &s = m_streams[key];
    s.url = url; // the newest address; what is already here stays valid
    s.agent = agent;
    s.failed = false;
    s.errors = 0;
    s.refusals = 0;
    if (size > 0)
        s.size = size;
    s.used = ++m_clock;
    return u"gt://"_s + key;
}

void MediaCache::forget(const QString &videoId)
{
    QMutexLocker l(&m_lock);
    for (auto it = m_streams.begin(); it != m_streams.end(); ++it)
        if (it.key().startsWith(videoId + '/'_L1)) {
            it->failed = true;
            it->asked.clear();
        }
    m_wants.removeIf([&](const Want &w) { return w.key.startsWith(videoId + '/'_L1); });
    m_arrived.wakeAll();
}

void MediaCache::dropGuesses()
{
    QMutexLocker l(&m_lock);
    m_wants.removeIf([this](const Want &w) {
        if (w.p < Likely)
            return false;
        m_streams[w.key].asked.remove(w.n);
        return true;
    });
}

bool MediaCache::refused(const QString &key)
{
    QMutexLocker l(&m_lock);
    const auto it = m_refused.constFind(key);
    return it != m_refused.cend() && *it > QDateTime::currentMSecsSinceEpoch();
}

bool MediaCache::known(const QString &key)
{
    QMutexLocker l(&m_lock);
    return m_streams.contains(key);
}

void MediaCache::want(const QString &key, qint64 n, Priority p)
{
    Stream &s = m_streams[key];
    if (n < 0 || s.failed || (s.size > 0 && n * chunk >= s.size) || s.have.contains(n))
        return;
    if (s.asked.contains(n)) { // already queued: maybe it matters more now
        for (Want &w : m_wants)
            if (w.key == key && w.n == n && p < w.p) {
                w.p = p;
                w.order = ++m_order;
            }
        for (Flight &f : m_flights)
            if (f.key == key && f.n == n)
                f.p = qMin(f.p, p);
        return;
    }
    s.asked.insert(n);
    m_wants << Want {key, n, p, ++m_order};
}

void MediaCache::wantRange(const QString &key, qint64 from, qint64 to, Priority p)
{
    for (qint64 n = from / chunk; n <= to / chunk; ++n)
        want(key, n, p);
}

void MediaCache::kick()
{
    QMetaObject::invokeMethod(m_worker, [this] { pump(); }, Qt::QueuedConnection);
}

void MediaCache::send(const Want &w)
{
    const Stream &s = m_streams[w.key];
    QNetworkRequest q {QUrl(s.url)};
    if (!s.agent.isEmpty())
        q.setHeader(QNetworkRequest::UserAgentHeader, s.agent);
    const qint64 from = w.n * chunk, to = s.size > 0 ? qMin(s.size, from + chunk) - 1 : from + chunk - 1;
    q.setRawHeader("Range", "bytes=" + QByteArray::number(from) + '-' + QByteArray::number(to));
    q.setRawHeader("Accept-Encoding", "identity");
    q.setPriority(w.p == Reading ? QNetworkRequest::HighPriority : w.p == Ahead ? QNetworkRequest::NormalPriority : QNetworkRequest::LowPriority);
    auto *r = m_net->get(q);
    if (qEnvironmentVariableIsSet("GLASSTUBE_NETLOG")) {
        const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
        connect(r, &QNetworkReply::finished, m_worker, [=] {
            qInfo("net %lld +%lld ms %s #%lld p%d status %d %s", t0 % 1000000, QDateTime::currentMSecsSinceEpoch() - t0, qPrintable(w.key), w.n, int(w.p),
                  r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), r->error() ? qPrintable(r->errorString()) : "");
        });
    }
    m_flights << Flight {w.key, w.n, w.p, r, {}, 0, QDateTime::currentMSecsSinceEpoch(), w.again};
    connect(r, &QNetworkReply::finished, m_worker, [this, r] { finished(r); });
}

void MediaCache::pump()
{
    if (!m_net)
        return;
    QMutexLocker l(&m_lock);
    std::stable_sort(m_wants.begin(), m_wants.end(), [](const Want &a, const Want &b) { return a.p != b.p ? a.p < b.p : a.order < b.order; });
    // Someone is waiting: make room by dropping what was only a guess.
    while (!m_wants.isEmpty() && m_wants.first().p == Reading && m_flights.size() >= maxFlights) {
        auto victim = std::max_element(m_flights.begin(), m_flights.end(), [](const Flight &a, const Flight &b) { return a.p < b.p; });
        if (victim->p <= Reading)
            break;
        const Flight f = *victim;
        m_flights.erase(victim);
        m_streams[f.key].asked.remove(f.n);
        f.reply->disconnect();
        f.reply->abort();
        f.reply->deleteLater();
    }
    while (!m_wants.isEmpty() && m_flights.size() < maxFlights) {
        // No faster than 40 requests a second, and none while YouTube is answering 401.
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (const qint64 wait = qMax(m_holdUntil, m_nextSend) - now; wait > 0) {
            if (!m_pumpLater) {
                m_pumpLater = true;
                QTimer::singleShot(wait + 1, m_worker, [this] {
                    {
                        QMutexLocker l(&m_lock);
                        m_pumpLater = false;
                    }
                    pump();
                });
            }
            break;
        }
        if (m_wants.first().p >= Likely && QDateTime::currentMSecsSinceEpoch() < m_quietUntil)
            break; // YouTube is refusing: guesses wait, only what is being watched is asked for
        if (m_wants.first().p >= Likely) { // guesses never take the last connections, and few while someone waits
            const bool waiting = std::any_of(m_flights.begin(), m_flights.end(), [](const Flight &f) { return f.p == Reading; });
            const auto guesses = std::count_if(m_flights.begin(), m_flights.end(), [](const Flight &f) { return f.p >= Likely; });
            if (m_flights.size() >= maxFlights - 2 || (waiting && guesses >= 2))
                break;
        }
        const Want w = m_wants.takeFirst();
        Stream &s = m_streams[w.key];
        if (s.failed || s.have.contains(w.n)) {
            s.asked.remove(w.n);
            continue;
        }
        m_nextSend = qMax(m_nextSend, now - 150) + 25;
        send(w);
    }
}

/// A piece that has stopped moving is asked for once more; whichever comes first is taken.
void MediaCache::unstick()
{
    QMutexLocker l(&m_lock);
    if (!m_net)
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now < m_holdUntil)
        return; // YouTube is answering 401: asking twice now would only keep the refusal going
    QList<Want> twice;
    for (Flight &f : m_flights) {
        const qint64 have = f.reply->bytesAvailable();
        if (have != f.bytes) {
            f.bytes = have;
            f.moved = now;
        } else if (f.p <= Ahead && !f.again && now - f.moved > 2200 && m_flights.size() + twice.size() < maxFlights + 2) {
            f.again = 1;
            twice << Want {f.key, f.n, f.p, 0, 1};
        }
    }
    for (const Want &w : std::as_const(twice)) {
        m_nextSend = qMax(m_nextSend, now - 150) + 25; // counts toward the pace pump() keeps
        send(w);
    }
}

void MediaCache::finished(QNetworkReply *r)
{
    r->deleteLater();
    const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = r->readAll();
    {
        QMutexLocker l(&m_lock);
        const auto it = std::find_if(m_flights.begin(), m_flights.end(), [r](const Flight &f) { return f.reply == r; });
        if (it == m_flights.end())
            return;
        const Flight f = *it;
        m_flights.erase(it);
        Stream &s = m_streams[f.key];
        const auto other = std::find_if(m_flights.begin(), m_flights.end(), [&f](const Flight &x) { return x.key == f.key && x.n == f.n; });
        if (other != m_flights.end()) { // the same piece was asked for twice
            if (status != 206 || data.isEmpty())
                return; // the other one may still come
            QNetworkReply *late = other->reply;
            m_flights.erase(other);
            late->disconnect();
            late->abort();
            late->deleteLater();
        }
        s.asked.remove(f.n);
        if (status == 206 && !data.isEmpty()) {
            if (s.size <= 0)
                s.size = r->rawHeader("Content-Range").split('/').last().toLongLong();
            const qint64 expect = s.size > 0 ? qMin(chunk, s.size - f.n * chunk) : data.size();
            if (data.size() == expect) {
                s.errors = 0;
                s.refusals = 0;
                s.have.insert(f.n, data);
                m_held += data.size();
                if (f.n < 4 && !s.index.valid())
                    readIndex(s);
            } else {
                want(f.key, f.n, f.p);
            }
        } else if (status == 401 && s.refusals < 8) {
            // Too many requests a second: YouTube refuses for about a second, longer while it is still being asked.
            // Everything waits two seconds, then the piece is asked for again.
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - s.refusedAt > 400)
                ++s.refusals;
            s.refusedAt = now;
            m_holdUntil = now + 2000;
            m_quietUntil = now + 30000;
            want(f.key, f.n, f.p);
        } else if (status == 403 && s.refusals < 3) {
            // YouTube refuses for a while: everything after too many requests at once, or one format of a video.
            // Ask again after 0.5, 1 and 2 s (pieces refused together count once), and stop guessing meanwhile.
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - s.refusedAt > 400)
                ++s.refusals;
            s.refusedAt = now;
            s.asked.insert(f.n);
            m_quietUntil = now + 30000;
            QTimer::singleShot(250 << s.refusals, m_worker, [this, key = f.key, n = f.n, p = f.p] {
                {
                    QMutexLocker l(&m_lock);
                    Stream &st = m_streams[key];
                    st.asked.remove(n);
                    if (!st.failed)
                        want(key, n, p);
                }
                pump();
            });
        } else if (status == 403 || status == 404 || status == 410 || ++s.errors > 4) {
            s.failed = true; // the address is no longer good
            if (status == 403)
                m_refused.insert(f.key, QDateTime::currentMSecsSinceEpoch() + 10 * 60 * 1000);
        } else {
            want(f.key, f.n, f.p);
        }
        if (m_pendingPrepare.contains(f.key) && s.index.valid()) {
            const double at = m_pendingPrepare.take(f.key);
            if (const auto *e = s.index.at(at))
                wantRange(f.key, e->from, e->to, Likely);
        }
        trim();
        m_arrived.wakeAll();
    }
    pump();
}

void MediaCache::readIndex(Stream &s)
{
    QByteArray head;
    for (qint64 n = 0; s.have.contains(n) && n < 4; ++n)
        head += s.have[n];
    s.index = SegmentIndex::parse(head, s.size);
}

void MediaCache::trim()
{
    // The stream not touched for longest goes first. One that is being read gives up the piece farthest from where
    // it is read, never one within 32 pieces of it and never its first four; one that was only fetched ahead gives
    // up its end.
    while (m_held > m_maxHeld) {
        QList<QHash<QString, Stream>::iterator> order;
        for (auto it = m_streams.begin(); it != m_streams.end(); ++it)
            if (!it->have.isEmpty())
                order << it;
        std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a->used < b->used; });
        bool dropped = false;
        for (const auto &it : std::as_const(order)) {
            qint64 victim = -1, far = -1;
            for (auto c = it->have.cbegin(); c != it->have.cend(); ++c) {
                const qint64 d = it->at < 0 ? c.key() + 1000000 : qAbs(c.key() - it->at);
                if ((it->at < 0 || c.key() >= 4) && d > far) {
                    far = d;
                    victim = c.key();
                }
            }
            if (victim < 0 || (it->at >= 0 && far <= 32))
                continue;
            m_held -= it->have.take(victim).size();
            if (it->have.isEmpty())
                m_streams.erase(it);
            dropped = true;
            break;
        }
        // Nothing far from a reader: streams no longer in use (all but the two used last) give up their end.
        if (!dropped && order.size() > 2) {
            const auto it = order.first();
            qint64 last = -1;
            for (auto c = it->have.cbegin(); c != it->have.cend(); ++c)
                last = qMax(last, c.key());
            m_held -= it->have.take(last).size();
            if (it->have.isEmpty())
                m_streams.erase(it);
            dropped = true;
        }
        if (!dropped)
            return;
    }
}

void MediaCache::prepare(const QString &key, double seconds, Priority p)
{
    {
        QMutexLocker l(&m_lock);
        if (!m_streams.contains(key))
            return;
        Stream &s = m_streams[key];
        // Only the newest guess counts.
        for (auto it = m_wants.begin(); it != m_wants.end();)
            if (it->p == Likely && it->key == key) {
                s.asked.remove(it->n);
                it = m_wants.erase(it);
            } else {
                ++it;
            }
        if (!s.index.valid()) {
            m_pendingPrepare[key] = seconds;
            want(key, 0, p);
        } else if (const auto *e = s.index.at(seconds)) {
            wantRange(key, e->from, e->to, p);
        }
    }
    kick();
}

void MediaCache::prepareStart(const QString &key, Priority p)
{
    {
        QMutexLocker l(&m_lock);
        if (!m_streams.contains(key))
            return;
        wantRange(key, 0, (p == Idle ? 3 : 2) * chunk - 1, p);
    }
    kick();
}

bool MediaCache::ready(const QString &key, double seconds)
{
    QMutexLocker l(&m_lock);
    const auto it = m_streams.constFind(key);
    if (it == m_streams.cend() || !it->index.valid())
        return false;
    const auto *e = it->index.at(seconds);
    if (!e)
        return false;
    for (qint64 n = e->from / chunk; n <= e->to / chunk; ++n)
        if (!it->have.contains(n))
            return false;
    return true;
}

qint64 MediaCache::size(const QString &key)
{
    QMutexLocker l(&m_lock);
    return m_streams.contains(key) ? m_streams[key].size : 0;
}

void MediaCache::wake()
{
    QMutexLocker l(&m_lock);
    m_arrived.wakeAll();
}

void MediaCache::seekTo(Reader *r, qint64 pos)
{
    QMutexLocker l(&m_lock);
    r->pos = pos;
    // Whatever was lined up ahead of the old position is no longer ahead of anything.
    auto it = m_streams.find(r->key);
    if (it == m_streams.end())
        return;
    const qint64 n = pos / chunk;
    for (auto w = m_wants.begin(); w != m_wants.end();)
        if (w->key == r->key && w->p == Ahead && (w->n < n || w->n > n + 8)) {
            it->asked.remove(w->n);
            w = m_wants.erase(w);
        } else {
            ++w;
        }
}

qint64 MediaCache::read(Reader *r, char *buf, qint64 n)
{
    QMutexLocker l(&m_lock);
    QElapsedTimer waited;
    waited.start();
    for (;;) {
        auto it = m_streams.find(r->key);
        if (it == m_streams.end() || it->failed || r->cancelled)
            return -1;
        Stream &s = *it;
        s.used = ++m_clock;
        if (s.size > 0 && r->pos >= s.size)
            return 0;
        const qint64 c = r->pos / chunk, in = r->pos % chunk;
        s.at = c;
        // Stay a few pieces ahead so that parallel connections fill the line.
        const auto have = s.have.constFind(c);
        want(r->key, c, Reading);
        const bool small = s.size > 0 && s.size < 12 * 1024 * 1024; // audio needs less
        for (qint64 k = 1; k <= (small ? 1 : 4); ++k)
            want(r->key, c + k, Ahead);
        const bool more = !m_wants.isEmpty();
        if (have != s.have.cend()) {
            const qint64 len = qMin(n, have->size() - in);
            if (len <= 0)
                return 0;
            memcpy(buf, have->constData() + in, size_t(len));
            r->pos += len;
            l.unlock();
            if (more)
                kick();
            return len;
        }
        if (more)
            kick();
        if (waited.elapsed() > 40000)
            return -1;
        m_arrived.wait(&m_lock, 500);
    }
}

// ---------------------------------------------------------------- mpv

static int64_t cbRead(void *cookie, char *buf, uint64_t n)
{
    return MediaCache::self().read(static_cast<MediaCache::Reader *>(cookie), buf, qint64(qMin<uint64_t>(n, 1 << 24)));
}

static int64_t cbSeek(void *cookie, int64_t offset)
{
    auto *r = static_cast<MediaCache::Reader *>(cookie);
    MediaCache::self().seekTo(r, offset);
    return offset;
}

static int64_t cbSize(void *cookie)
{
    const qint64 s = MediaCache::self().size(static_cast<MediaCache::Reader *>(cookie)->key);
    return s > 0 ? s : int64_t(MPV_ERROR_UNSUPPORTED);
}

static void cbClose(void *cookie)
{
    delete static_cast<MediaCache::Reader *>(cookie);
}

static void cbCancel(void *cookie)
{
    static_cast<MediaCache::Reader *>(cookie)->cancelled = true;
    MediaCache::self().wake();
}

static int cbOpen(void *, char *uri, mpv_stream_cb_info *info)
{
    const QString key = QString::fromUtf8(uri).mid(5);
    if (!MediaCache::self().known(key))
        return MPV_ERROR_LOADING_FAILED;
    auto *r = new MediaCache::Reader;
    r->key = key;
    info->cookie = r;
    info->read_fn = cbRead;
    info->seek_fn = cbSeek;
    info->size_fn = cbSize;
    info->close_fn = cbClose;
    info->cancel_fn = cbCancel;
    return 0;
}

void MediaCache::attach(mpv_handle *mpv)
{
    self();
    mpv_stream_cb_add_ro(mpv, "gt", nullptr, cbOpen);
}

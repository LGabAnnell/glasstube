// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "media/Thumbnails.h"

#include "net/Network.h"
#include "sample/Sample.h"
#include "youtube/Engine.h"
#include "youtube/YouTube.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmapCache>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

using namespace Qt::StringLiterals;

Thumbnails &Thumbnails::self()
{
    static auto *t = new Thumbnails;
    return *t;
}

static QString channelFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/channels.json"_s;
}

Thumbnails::Thumbnails()
    : m_have(160 * 1024 * 1024)
{
    QPixmapCache::setCacheLimit(160 * 1024); // the usual 10 MB holds a few dozen cards
    m_pool.setMaxThreadCount(qBound(2, QThread::idealThreadCount() / 2, 4));
    QFile f(channelFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = o.begin(); it != o.end(); ++it)
            m_channels[it.key()] = it.value().toString();
    }
}

void Thumbnails::rememberChannel(const QString &id, const QString &url)
{
    if (id.isEmpty() || !url.startsWith("https://"_L1) || m_channels.value(id) == url)
        return;
    m_channels[id] = url;
    static QTimer *save = [this] {
        auto *t = new QTimer(qApp);
        t->setSingleShot(true);
        t->setInterval(3000);
        connect(t, &QTimer::timeout, this, [this] {
            QJsonObject o;
            for (auto it = m_channels.cbegin(); it != m_channels.cend() && o.size() < 3000; ++it)
                o[it.key()] = it.value();
            QFile f(channelFile());
            QDir().mkpath(QFileInfo(f.fileName()).path());
            if (f.open(QIODevice::WriteOnly))
                f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
        });
        return t;
    }();
    save->start();
}

QNetworkAccessManager *Thumbnails::net()
{
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
        auto *disk = new QNetworkDiskCache(m_net);
        disk->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/images"_s);
        disk->setMaximumCacheSize(200 * 1024 * 1024);
        m_net->setCache(disk);
        m_net->setTransferTimeout(20000);
    }
    return m_net;
}

void Thumbnails::connectAhead()
{
    if (Engine::live())
        for (const char *host : {"i.ytimg.com", "yt3.ggpht.com"})
            net()->connectToHostEncrypted(QString::fromLatin1(host));
}

void Thumbnails::fetch(const QString &url, Rank r)
{
    if (!url.startsWith("https://"_L1) || m_failed.contains(url))
        return;
    if (m_asked.contains(url)) { // waiting: maybe it matters more now
        for (int k = r + 1; k <= Idle; ++k)
            if (m_queue[k].removeOne(url)) {
                m_queue[r] << url;
                pump();
            }
        return;
    }
    m_asked.insert(url);
    m_queue[r] << url;
    trace(url, "asked", r);
    pump();
}

/// With GLASSTUBE_THUMBS_TRACE set: what happens to each picture and when, to find where waiting comes from.
void Thumbnails::trace(const QString &url, const char *what, int rank, const QString &more)
{
    static const bool on = qEnvironmentVariableIsSet("GLASSTUBE_THUMBS_TRACE");
    if (!on)
        return;
    static QElapsedTimer clock;
    if (!clock.isValid())
        clock.start();
    qInfo("thumbs %6lld ms %-7s rank %d  in flight %d/%d/%d  queued %lld/%lld/%lld  %s %s", clock.elapsed(), what, rank, m_flying[Now], m_flying[Sharp],
          m_flying[Idle], m_queue[Now].size(), m_queue[Sharp].size(), m_queue[Idle].size(), qPrintable(url.section('/'_L1, -3)), qPrintable(more));
}

/// What is missing goes first; better and later pictures only when nothing is.
void Thumbnails::pump()
{
    while (!m_queue[Now].isEmpty() && m_flying[Now] < 24)
        send(m_queue[Now].takeFirst(), Now);
    while (!m_queue[Sharp].isEmpty() && m_flying[Now] == 0 && m_flying[Sharp] < 6)
        send(m_queue[Sharp].takeFirst(), Sharp);
    while (!m_queue[Idle].isEmpty() && m_flying[Now] == 0 && m_flying[Sharp] == 0 && m_flying[Idle] < 4)
        send(m_queue[Idle].takeFirst(), Idle);
}

void Thumbnails::send(const QString &url, Rank rank)
{
    ++m_flying[rank];
    trace(url, "sent", rank);
    QNetworkRequest q = Network::request(QUrl(url));
    q.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    q.setPriority(rank == Now ? QNetworkRequest::HighPriority : rank == Sharp ? QNetworkRequest::NormalPriority : QNetworkRequest::LowPriority);
    auto *r = net()->get(q);
    connect(r, &QNetworkReply::finished, this, [this, r, url, rank] {
        r->deleteLater();
        --m_flying[rank];
        trace(url, "got", rank,
              u"%1 bytes%2%3"_s.arg(r->bytesAvailable())
                  .arg(r->attribute(QNetworkRequest::SourceIsFromCacheAttribute).toBool() ? u" from disk"_s : QString())
                  .arg(r->error() ? u" error "_s + r->errorString() : QString()));
        pump();
        if (r->error() != QNetworkReply::NoError) {
            m_asked.remove(url);
            m_failed.insert(url);
            m_wanted.remove(url);
            Q_EMIT arrived(url); // something else may be shown instead
            return;
        }
        m_pool.start([this, url, data = r->readAll()] {
            QImage img = QImage::fromData(data);
            if (!img.isNull())
                img.convertTo(QImage::Format_ARGB32_Premultiplied);
            QMetaObject::invokeMethod(
                this,
                [this, url, img] {
                    m_asked.remove(url);
                    const auto shapes = m_wanted.take(url);
                    if (img.isNull()) {
                        m_failed.insert(url);
                        Q_EMIT arrived(url);
                        return;
                    }
                    m_have.insert(url, new QImage(img), img.sizeInBytes());
                    trace(url, "decoded", -1);
                    for (const Shape &s : shapes)
                        shape(url, img, s);
                    if (shapes.isEmpty())
                        Q_EMIT arrived(url);
                },
                Qt::QueuedConnection);
        });
    });
}

void Thumbnails::expect(const Video &v)
{
    QString u;
    if (v.kind == Video::Video_ && YouTube::isReal(v.id) && !v.shorts)
        u = u"https://i.ytimg.com/vi/%1/mqdefault.jpg"_s.arg(v.id);
    else
        u = v.image;
    if (!u.isEmpty() && !m_have.contains(u))
        fetch(u, Idle);
}

static QString shapeKey(const QString &url, QSize size, qreal dpr, bool round)
{
    return u"url/%1/%2x%3/%4/%5"_s.arg(url).arg(size.width()).arg(size.height()).arg(dpr).arg(round);
}

void Thumbnails::shape(const QString &url, const QImage &src, const Shape &s)
{
    const QString key = shapeKey(url, s.size, s.dpr, s.round);
    if (m_shaping.contains(key))
        return;
    m_shaping.insert(key);
    m_pool.start([this, url, key, src, s] {
        const QSize px = (QSizeF(s.size) * s.dpr).toSize();
        // Halved until close, then smoothly: as good as a filter, and much faster from large pictures.
        QImage from = src;
        const QSizeF cover = QSizeF(src.size()).scaled(px, Qt::KeepAspectRatioByExpanding);
        if (!px.isEmpty() && from.width() > cover.width() * 1.02)
            from = from.scaled(cover.toSize().expandedTo({1, 1}), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QImage out(px.expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
        out.fill(s.round ? Qt::transparent : Qt::black);
        QPainter p(&out);
        p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
        if (s.round) {
            QPainterPath c;
            c.addEllipse(QRectF(QPointF(), QSizeF(px)));
            p.setClipPath(c);
        }
        p.drawImage(QRectF(QPointF((px.width() - cover.width()) / 2, (px.height() - cover.height()) / 2), cover), from);
        p.end();
        out.setDevicePixelRatio(s.dpr);
        QMetaObject::invokeMethod(
            this,
            [this, url, key, out] {
                m_shaping.remove(key);
                QPixmapCache::insert(key, QPixmap::fromImage(out));
                Q_EMIT arrived(url);
            },
            Qt::QueuedConnection);
    });
}

QPixmap Thumbnails::raw(const QString &url)
{
    QPixmap pm;
    const QString key = u"raw/"_s + url;
    if (QPixmapCache::find(key, &pm))
        return pm;
    if (QImage *img = m_have.object(url)) {
        pm = QPixmap::fromImage(*img);
        QPixmapCache::insert(key, pm);
        return pm;
    }
    fetch(url);
    return {};
}

QPixmap Thumbnails::url(const QString &url, QSize size, qreal dpr, bool round)
{
    return shaped(url, size, dpr, round, Now);
}

QPixmap Thumbnails::shaped(const QString &url, QSize size, qreal dpr, bool round, Rank r)
{
    QPixmap pm;
    if (QPixmapCache::find(shapeKey(url, size, dpr, round), &pm))
        return pm;
    const Shape s {size, dpr, round};
    if (QImage *img = m_have.object(url)) {
        shape(url, *img, s);
        if (round || img->isNull())
            return {};
        // Until the smooth one is ready (a moment later): a quick one, so that resizing never blinks.
        const QSize px = (QSizeF(size) * dpr).toSize().expandedTo({1, 1});
        const QSize cover = img->size().scaled(px, Qt::KeepAspectRatioByExpanding);
        pm = QPixmap::fromImage(img->scaled(cover, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                                    .copy((cover.width() - px.width()) / 2, (cover.height() - px.height()) / 2, px.width(), px.height()));
        pm.setDevicePixelRatio(dpr);
        return pm;
    }
    auto &list = m_wanted[url];
    if (!m_failed.contains(url) && std::none_of(list.begin(), list.end(), [&](const Shape &x) { return x.size == size && x.dpr == dpr && x.round == round; }))
        list << s;
    fetch(url, r);
    return {};
}

QPixmap Thumbnails::avatar(const QString &address, const QString &name, int size, qreal dpr)
{
    const QPixmap pm = address.isEmpty() ? QPixmap() : url(address, {size, size}, dpr, true);
    return pm.isNull() ? Sample::avatar(name.isEmpty() ? u"?"_s : name, size, dpr) : pm;
}

static QSet<qint64> s_blanks;

bool Thumbnails::isPlaceholder(const QPixmap &pm)
{
    return s_blanks.contains(pm.cacheKey());
}

static QPixmap blank(QSize size, qreal dpr)
{
    const QString key = u"blank/%1x%2/%3"_s.arg(size.width()).arg(size.height()).arg(dpr);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm))
        return pm;
    pm = QPixmap(size * dpr);
    pm.setDevicePixelRatio(dpr);
    QColor c = QGuiApplication::palette().color(QPalette::WindowText);
    c.setAlpha(28);
    pm.fill(c);
    QPixmapCache::insert(key, pm);
    s_blanks.insert(pm.cacheKey());
    return pm;
}

QPixmap Thumbnails::get(const QString &id, QSize size, qreal dpr, int frame)
{
    if (!YouTube::isReal(id))
        return Sample::thumbnail(id, size, dpr, frame);
    // First a small one for every card, so that a page looks finished soon; then the one that is sharp here.
    const double px = size.width() * dpr;
    const QString small = u"https://i.ytimg.com/vi/%1/mqdefault.jpg"_s.arg(id);
    QString sharp;
    if (px > 340)
        sharp = (px > 620 ? u"https://i.ytimg.com/vi_webp/%1/hq720.webp"_s : u"https://i.ytimg.com/vi_webp/%1/sddefault.webp"_s).arg(id);
    if (m_failed.contains(sharp)) // not every video has it
        sharp = u"https://i.ytimg.com/vi/%1/hqdefault.jpg"_s.arg(id);
    if (!sharp.isEmpty() && m_have.contains(sharp))
        if (const QPixmap pm = url(sharp, size, dpr); !pm.isNull())
            return pm;
    if (QPixmap pm; !sharp.isEmpty() && QPixmapCache::find(shapeKey(sharp, size, dpr, false), &pm))
        return pm;
    if (const QPixmap pm = url(small, size, dpr); !pm.isNull()) {
        if (!sharp.isEmpty())
            shaped(sharp, size, dpr, false, Sharp);
        return pm;
    }
    if (m_failed.contains(small) && !sharp.isEmpty())
        if (const QPixmap pm = url(sharp, size, dpr); !pm.isNull())
            return pm;
    return blank(size, dpr);
}

QPixmap Thumbnails::get(const Video &v, QSize size, qreal dpr)
{
    if (v.kind == Video::Video_ && YouTube::isReal(v.id) && !v.shorts)
        return get(v.id, size, dpr); // one size for every place, so the cache is shared
    if (v.image.isEmpty())
        return get(v.id, size, dpr);
    const QPixmap pm = url(v.image, size, dpr);
    return pm.isNull() ? blank(size, dpr) : pm;
}

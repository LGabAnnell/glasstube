// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "media/Screenshot.h"

#include "library/Library.h"
#include "media/MediaCache.h"
#include "media/VideoSurface.h"
#include "settings/Settings.h"
#include "youtube/StreamResolver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <memory>
using namespace Qt::StringLiterals;

QString Screenshot::folder()
{
    const QString mine = appSettings().value("screenshot/folder").toString();
    return mine.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + u"/GlassTube"_s : mine;
}

void Screenshot::setFolder(const QString &path)
{
    appSettings().setValue("screenshot/folder", path);
}

bool Screenshot::best()
{
    return appSettings().value("screenshot/best", true).toBool();
}

void Screenshot::setBest(bool on)
{
    appSettings().setValue("screenshot/best", on);
}

QString Screenshot::file(const QString &title, double seconds, const QSize &size)
{
    static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
    const int s = int(seconds);
    const QString at = s >= 3600 ? u"%1h%2m%3s"_s.arg(s / 3600).arg(s / 60 % 60, 2, 10, '0'_L1).arg(s % 60, 2, 10, '0'_L1)
                                 : u"%1m%2s"_s.arg(s / 60).arg(s % 60, 2, 10, '0'_L1);
    const QString name = QString(title.isEmpty() ? u"Video"_s : title).replace(bad, u"_"_s).left(110).trimmed();
    const QString base = QDir(folder()).filePath(u"%1 [%2] %3x%4"_s.arg(name, at).arg(size.width()).arg(size.height()));
    QString path = base + u".png"_s;
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = u"%1 (%2).png"_s.arg(base).arg(n);
    return path;
}

QStringList Screenshot::arguments(const QString &address, const QString &agent, double seconds, const QString &to)
{
    QStringList a {u"-nostdin"_s, u"-v"_s, u"error"_s, u"-y"_s};
    if (!agent.isEmpty())
        a << u"-user_agent"_s << agent;
    return a << u"-ss"_s << QString::number(seconds, 'f', 3) << u"-i"_s << address << u"-an"_s << u"-frames:v"_s << u"1"_s << to;
}

void Screenshot::take(VideoSurface *video, const VideoInfo &info)
{
    if (!QDir().mkpath(folder())) {
        Q_EMIT Library::self().notice(QObject::tr("Could not write to %1").arg(folder()), {});
        return;
    }
    const double at = video->position();
    const QSize size = video->videoSize();
    const QString path = file(info.video.title, at, size);
    const QPointer<VideoSurface> guard(video);
    video->screenshot(path, [=](bool ok) {
        if (!ok) {
            Q_EMIT Library::self().notice(QObject::tr("The screenshot could not be saved"), {});
            return;
        }
        Q_EMIT Library::self().notice(QObject::tr("Screenshot saved, %1×%2").arg(size.width()).arg(size.height()), [path] { QFile::remove(path); });
        const int most = info.heights.isEmpty() ? 0 : info.heights.first();
        static const QString ffmpeg = QStandardPaths::findExecutable(u"ffmpeg"_s);
        if (!best() || ffmpeg.isEmpty() || !YouTube::isReal(info.video.id) || most <= qMin(size.width(), size.height()))
            return;
        // The same moment from the best stream there is; it takes the place of the first one.
        StreamResolver::self().get(info.video.id, qApp, [=](const QJsonObject &o, const QString &error) {
            const auto s = error.isEmpty() ? StreamResolver::address(o, 0) : StreamResolver::Address();
            if (s.url.isEmpty() || s.size <= qMin(size.width(), size.height()))
                return;
            // Made out of sight, so that the folder only ever holds finished pictures.
            const QString work = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/shots"_s;
            QDir().mkpath(work);
            const QString better
                = work + u"/%1.png"_s.arg(QFileInfo(path).completeBaseName().right(60).replace('/'_L1, '_'_L1) + QString::number(qApp->applicationPid()));
            auto *p = new QProcess(qApp);
            QObject::connect(qApp, &QCoreApplication::aboutToQuit, p, [p, better] {
                p->disconnect();
                p->kill();
                p->waitForFinished(500);
                QFile::remove(better);
            });
            QTimer::singleShot(90000, p, [p] { p->kill(); });
            QObject::connect(p, &QProcess::finished, qApp, [=](int code) {
                p->deleteLater();
                const QSize got = QImageReader(better).size();
                if (code != 0 || got.width() <= size.width() || !QFileInfo::exists(path)) { // or the first one was undone meanwhile
                    QFile::remove(better);
                    return;
                }
                const QString final = file(info.video.title, at, got);
                if (QFile::rename(better, final) || (QFile::copy(better, final) && QFile::remove(better))) {
                    QFile::remove(path);
                    Q_EMIT Library::self().notice(QObject::tr("Now in %1×%2").arg(got.width()).arg(got.height()), [final] { QFile::remove(final); });
                }
            });
            p->start(ffmpeg, arguments(s.url, StreamResolver::userAgent(o), at, better));
        });
    });
}

void Screenshot::saveThumbnail(const Video &v)
{
    if (!YouTube::isReal(v.id) || !QDir().mkpath(folder())) {
        Q_EMIT Library::self().notice(QObject::tr("This video has no thumbnail to save"), {});
        return;
    }
    static QNetworkAccessManager *net = new QNetworkAccessManager(qApp);
    // Largest first; not every video has the larger ones.
    const QStringList files {u"maxresdefault.jpg"_s, u"sddefault.jpg"_s, u"hqdefault.jpg"_s, u"mqdefault.jpg"_s};
    auto next = std::make_shared<std::function<void(int)>>();
    *next = [v, files, next](int i) {
        if (i >= files.size()) {
            Q_EMIT Library::self().notice(QObject::tr("The thumbnail could not be fetched"), {});
            return;
        }
        auto *r = net->get(QNetworkRequest(QUrl(u"https://i.ytimg.com/vi/%1/%2"_s.arg(v.id, files[i]))));
        QObject::connect(r, &QNetworkReply::finished, qApp, [r, i, v, next] {
            r->deleteLater();
            const QByteArray data = r->readAll();
            QImage img;
            // A missing size comes back as a small gray picture, not as an error.
            if (r->error() != QNetworkReply::NoError || !img.loadFromData(data) || img.width() <= 120) {
                (*next)(i + 1);
                return;
            }
            static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
            const QString base = QDir(folder()).filePath(QString(v.title.isEmpty() ? v.id : v.title).replace(bad, u"_"_s).left(110).trimmed()
                                                         + u" [%1] thumbnail"_s.arg(v.id));
            QString path = base + u".jpg"_s;
            for (int n = 2; QFileInfo::exists(path); ++n)
                path = u"%1 (%2).jpg"_s.arg(base).arg(n);
            QFile f(path);
            if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size()) { // its own bytes, not encoded again
                f.close();
                Q_EMIT Library::self().notice(QObject::tr("Thumbnail saved, %1×%2").arg(img.width()).arg(img.height()), [path] { QFile::remove(path); });
            } else {
                Q_EMIT Library::self().notice(QObject::tr("Could not write %1").arg(path), {});
            }
        });
    };
    (*next)(0);
}

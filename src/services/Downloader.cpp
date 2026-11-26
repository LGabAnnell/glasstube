// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "services/Downloader.h"

#include "data/Settings.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

#include <utility>
using namespace Qt::StringLiterals;

// Every kind of download gets its own name. With a shared one, converting audio would
// take an already finished video as its source and delete it afterwards.
QString DownloadOptions::outputName() const
{
    QString kind = audioOnly ? u"audio "_s + audioFormat : u"%(height)sp"_s;
    if (!audioOnly && !codec.isEmpty())
        kind += ' '_L1 + codec;
    if (!audioOnly)
        kind += ' '_L1 + container;
    if (removeSponsors)
        kind += u" cut"_s;
    return u"%(title).150B [%(id)s] "_s + kind + u".%(ext)s"_s;
}

QStringList DownloadOptions::arguments(const QString &id) const
{
    QStringList a {
        u"--newline"_s,
        u"--no-playlist"_s,
        u"--no-warnings"_s,
        u"--no-colors"_s,
        u"--progress"_s,
        u"--progress-template"_s,
        u"download:GT|%(progress.downloaded_bytes)s|%(progress.total_bytes)s|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s"_s,
        u"--print"_s,
        u"before_dl:FILE|%(filename)s"_s,
        u"--print"_s,
        u"after_move:DONE|%(filepath)s"_s,
        u"--no-simulate"_s,
        u"-P"_s,
        folder,
        u"-o"_s,
        outputName()};
    if (audioOnly) {
        // Take the stream that already is the wanted format when there is one.
        const QString ext = audioFormat == "m4a"_L1 ? u"m4a"_s : u"webm"_s;
        a << u"-f"_s << u"bestaudio[ext=%1]/bestaudio/best"_s.arg(ext) << u"-x"_s << u"--audio-format"_s << audioFormat << u"--audio-quality"_s << u"0"_s;
    } else {
        QStringList sort;
        if (height > 0)
            sort << u"res:%1"_s.arg(height);
        if (!codec.isEmpty())
            sort << u"vcodec:%1"_s.arg(codec == "AV1"_L1 ? u"av01"_s : codec == "VP9"_L1 ? u"vp9"_s : u"h264"_s);
        else if (container == "mp4"_L1)
            sort << u"ext:mp4:m4a"_s;
        else if (container == "webm"_L1)
            sort << u"ext:webm:webm"_s;
        const QString cap = height > 0 ? u"[height<=%1]"_s.arg(height) : QString();
        a << u"-f"_s << (container == "webm"_L1 ? u"bv*%1[ext=webm]+ba[ext=webm]/bv*%1+ba/b%1/b"_s.arg(cap) : u"bv*%1+ba/b%1/b"_s.arg(cap));
        if (!sort.isEmpty())
            a << u"-S"_s << sort.join(','_L1);
        a << u"--merge-output-format"_s << (container == "webm"_L1 ? u"webm/mkv"_s : container);
        if (container != "webm"_L1)
            a << u"--remux-video"_s << container;
        if (!subtitles.isEmpty()) {
            QStringList codes;
            bool automatic = false, manual = false;
            for (const QString &s : subtitles) {
                const bool au = s.endsWith(u"·auto"_s);
                (au ? automatic : manual) = true;
                codes << (au ? s.chopped(5) : s);
            }
            if (manual && (!embedSubtitles || automatic)) // embedding alone leaves no extra files
                a << u"--write-subs"_s;
            if (automatic)
                a << u"--write-auto-subs"_s;
            a << u"--sub-langs"_s << codes.join(','_L1);
            if (embedSubtitles)
                a << u"--embed-subs"_s;
        }
    }
    if (metadata)
        a << u"--embed-metadata"_s << u"--embed-chapters"_s;
    if (thumbnail && !(audioOnly && audioFormat == "wav"_L1) && (audioOnly || container != "webm"_L1))
        a << u"--embed-thumbnail"_s;
    if (thumbnailFile) // the largest there is, as a picture anything opens
        a << u"--write-thumbnail"_s << u"--convert-thumbnails"_s << u"jpg"_s;
    if (removeSponsors)
        a << u"--sponsorblock-remove"_s << u"sponsor,selfpromo"_s;
    if (const qint64 limit = Download::speedLimit(); limit > 0)
        a << u"--limit-rate"_s << QString::number(limit);
    return a << u"--"_s << YouTube::url(id);
}

QString DownloadOptions::summary() const
{
    if (audioOnly)
        return QObject::tr("%1 audio").arg(audioFormat.toUpper());
    QString s = height > 0 ? u"%1p"_s.arg(height) : QObject::tr("Best");
    s += u" · "_s + container.toUpper();
    return codec.isEmpty() ? s : s + u" · "_s + codec;
}

Download::Download(const Video &v, const DownloadOptions &o, QObject *parent)
    : QObject(parent)
    , m_video(v)
    , m_options(o)
{
    m_added = QDateTime::currentSecsSinceEpoch();
}

Download::~Download()
{
    stop();
}

void Download::stop()
{
    if (m_fake)
        m_fake->stop();
    if (!m_proc)
        return;
    m_proc->disconnect();
    m_proc->terminate();
    if (!m_proc->waitForFinished(1500)) {
        m_proc->kill();
        m_proc->waitForFinished(500);
    }
    delete std::exchange(m_proc, nullptr);
    m_state = Paused;
}

void Download::set(State s, const QString &detail)
{
    m_state = s;
    m_detail = detail;
    Q_EMIT changed();
}

void Download::start()
{
    if (m_state == Active || m_state == Working || m_proc)
        return;
    if (!YouTube::isReal(m_video.id)) { // sample: no file is written
        if (!m_fake) {
            m_fake = new QTimer(this);
            connect(m_fake, &QTimer::timeout, this, [this] {
                m_progress = qMin(1.0, m_progress + 0.01);
                if (m_progress >= 1) {
                    m_fake->stop();
                    set(Done);
                } else {
                    set(Active, tr("sample"));
                }
            });
        }
        m_fake->start(300);
        set(Active, tr("sample"));
        return;
    }
    if (YouTube::program().isEmpty()) {
        set(Failed, tr("yt-dlp is not installed."));
        return;
    }
    m_error.clear();
    m_proc = new QProcess(this);
    m_proc->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_proc, &QProcess::readyRead, this, &Download::read);
    connect(m_proc, &QProcess::finished, this, [this](int code) {
        read();
        m_proc->deleteLater();
        m_proc = nullptr;
        if (m_state == Paused)
            return;
        if (code == 0 && !m_file.isEmpty()) {
            m_progress = 1;
            m_finished = QDateTime::currentSecsSinceEpoch();
            set(Done);
        } else {
            set(Failed, m_error.isEmpty() ? tr("yt-dlp stopped with code %1.").arg(code) : m_error);
        }
    });
    m_proc->start(YouTube::program(), m_options.arguments(m_video.id));
    set(Active, tr("Starting…"));
}

void Download::enqueue()
{
    if (m_state != Active && m_state != Working && !m_proc)
        set(Queued);
}

bool Download::missing() const
{
    return m_state == Done && !m_file.isEmpty() && !QFileInfo::exists(m_file);
}

qint64 Download::speedLimit()
{
    return appSettings().value("downloads/limit", 0).toLongLong();
}
void Download::setSpeedLimit(qint64 v)
{
    appSettings().setValue("downloads/limit", v);
}
int Download::atOnce()
{
    return qBound(1, appSettings().value("downloads/atOnce", 2).toInt(), 8);
}
void Download::setAtOnce(int n)
{
    appSettings().setValue("downloads/atOnce", n);
}

QJsonObject DownloadOptions::toJson() const
{
    return {{u"audioOnly"_s, audioOnly},
            {u"height"_s, height},
            {u"codec"_s, codec},
            {u"container"_s, container},
            {u"audioFormat"_s, audioFormat},
            {u"subtitles"_s, QJsonArray::fromStringList(subtitles)},
            {u"embedSubtitles"_s, embedSubtitles},
            {u"metadata"_s, metadata},
            {u"thumbnail"_s, thumbnail},
            {u"thumbnailFile"_s, thumbnailFile},
            {u"removeSponsors"_s, removeSponsors},
            {u"folder"_s, folder}};
}

DownloadOptions DownloadOptions::fromJson(const QJsonObject &o)
{
    DownloadOptions d;
    d.audioOnly = o["audioOnly"_L1].toBool();
    d.height = o["height"_L1].toInt();
    d.codec = o["codec"_L1].toString();
    d.container = o["container"_L1].toString(d.container);
    d.audioFormat = o["audioFormat"_L1].toString(d.audioFormat);
    for (const auto &s : o["subtitles"_L1].toArray())
        d.subtitles << s.toString();
    d.embedSubtitles = o["embedSubtitles"_L1].toBool(true);
    d.metadata = o["metadata"_L1].toBool(true);
    d.thumbnail = o["thumbnail"_L1].toBool(true);
    d.thumbnailFile = o["thumbnailFile"_L1].toBool();
    d.removeSponsors = o["removeSponsors"_L1].toBool();
    d.folder = o["folder"_L1].toString();
    return d;
}

QJsonObject Download::toJson() const
{
    return {{u"id"_s, m_video.id},
            {u"title"_s, m_video.title},
            {u"channel"_s, m_video.channel},
            {u"channelId"_s, m_video.channelId},
            {u"seconds"_s, m_video.seconds},
            {u"options"_s, m_options.toJson()},
            {u"state"_s, int(m_state)},
            {u"progress"_s, m_progress},
            {u"total"_s, m_total},
            {u"file"_s, m_file},
            {u"error"_s, m_state == Failed ? m_detail : QString()},
            {u"added"_s, m_added},
            {u"finished"_s, m_finished},
            {u"partial"_s, QJsonArray::fromStringList(m_partial)}};
}

Download *Download::fromJson(const QJsonObject &o, QObject *parent)
{
    Video v;
    v.id = o["id"_L1].toString();
    v.title = o["title"_L1].toString();
    v.channel = o["channel"_L1].toString();
    v.channelId = o["channelId"_L1].toString();
    v.seconds = o["seconds"_L1].toInt();
    if (v.id.isEmpty())
        return nullptr;
    auto *d = new Download(v, DownloadOptions::fromJson(o["options"_L1].toObject()), parent);
    const auto s = State(o["state"_L1].toInt(Paused));
    d->m_state = s == Done || s == Failed || s == Queued ? s : Paused; // whatever ran when the app closed waits to be resumed
    d->m_progress = o["progress"_L1].toDouble();
    d->m_total = o["total"_L1].toDouble();
    d->m_file = o["file"_L1].toString();
    d->m_detail = o["error"_L1].toString();
    d->m_added = qint64(o["added"_L1].toDouble());
    d->m_finished = qint64(o["finished"_L1].toDouble());
    for (const auto &p : o["partial"_L1].toArray())
        d->m_partial << p.toString();
    return d;
}

void Download::pause()
{
    if (m_fake)
        m_fake->stop();
    m_state = Paused; // before the process ends, so it is not taken for a failure
    if (m_proc)
        m_proc->terminate(); // yt-dlp keeps .part files and continues from them
    set(Paused);
}

void Download::cancel()
{
    pause();
    if (m_proc) {
        m_proc->disconnect();
        m_proc->kill();
        m_proc->waitForFinished(1000);
        m_proc->deleteLater();
        m_proc = nullptr;
    }
    if (m_file.isEmpty()) // never delete a finished file
        for (const QString &base : std::as_const(m_partial)) {
            QFile::remove(base + u".part"_s);
            QFile::remove(base + u".ytdl"_s);
        }
}

void Download::read()
{
    while (m_proc && m_proc->canReadLine()) {
        const QString l = QString::fromUtf8(m_proc->readLine()).trimmed();
        if (l.startsWith("GT|"_L1)) {
            const auto f = l.split('|'_L1);
            const double got = f.value(1).toDouble();
            double total = f.value(2).toDouble();
            if (total <= 0)
                total = f.value(3).toDouble();
            if (total > 0) {
                m_total = total;
                m_progress = qBound(0.0, got / total, 1.0);
            }
            m_speed = f.value(4).toDouble();
            m_left = f.value(5) == "NA"_L1 || f.value(5).isEmpty() ? -1 : f.value(5).toDouble();
            if (m_state != Paused)
                set(Active);
        } else if (l.startsWith("FILE|"_L1)) {
            m_partial << l.mid(5);
        } else if (l.startsWith("[download] Destination: "_L1)) {
            m_partial << l.mid(24);
        } else if (l.startsWith("DONE|"_L1)) {
            m_file = l.mid(5);
        } else if (l.startsWith("ERROR"_L1)) {
            m_error = l.mid(l.indexOf(':'_L1, 6) + 1).trimmed();
        } else if (m_state == Active
                   && (l.startsWith("[Merger]"_L1) || l.startsWith("[ExtractAudio]"_L1) || l.startsWith("[VideoRemuxer]"_L1) || l.startsWith("[Embed"_L1)
                       || l.startsWith("[Metadata]"_L1) || l.startsWith("[ModifyChapters]"_L1))) {
            set(Working, tr("Finishing…"));
        }
    }
}

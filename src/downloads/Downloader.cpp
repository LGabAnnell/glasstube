// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "downloads/Downloader.h"

#include "downloads/DownloadOptions.h"
#include "settings/Settings.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

#include <utility>
using namespace Qt::StringLiterals;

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

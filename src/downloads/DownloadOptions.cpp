// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "downloads/DownloadOptions.h"

#include "downloads/Downloader.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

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
    a << (audioOnly ? audioArguments() : videoArguments());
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

QStringList DownloadOptions::audioArguments() const
{
    QStringList a;
    // Take the stream that already is the wanted format when there is one.
    const QString ext = audioFormat == "m4a"_L1 ? u"m4a"_s : u"webm"_s;
    a << u"-f"_s << u"bestaudio[ext=%1]/bestaudio/best"_s.arg(ext) << u"-x"_s << u"--audio-format"_s << audioFormat << u"--audio-quality"_s << u"0"_s;
    return a;
}

/// The best video up to the chosen height, sorted toward the codec and container asked for.
QStringList DownloadOptions::videoArguments() const
{
    QStringList a;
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
    if (!subtitles.isEmpty())
        a << subtitleArguments();
    return a;
}

/// Automatic subtitles carry "·auto" on their code; yt-dlp asks for them separately.
QStringList DownloadOptions::subtitleArguments() const
{
    QStringList a;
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
    return a;
}

QString DownloadOptions::summary() const
{
    if (audioOnly)
        return QObject::tr("%1 audio").arg(audioFormat.toUpper());
    QString s = height > 0 ? u"%1p"_s.arg(height) : QObject::tr("Best");
    s += u" · "_s + container.toUpper();
    return codec.isEmpty() ? s : s + u" · "_s + codec;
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

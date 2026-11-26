// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QJsonObject>
#include <QStringList>
#include <QStringLiteral>

/// What one download asks for, and the yt-dlp arguments that ask for it. Kept with the download in library.json.
struct DownloadOptions
{
    bool audioOnly = false;
    int height = 1080; // 0 = best
    QString codec; // AV1, VP9, H.264 or empty for any
    QString container = QStringLiteral("mp4"); // mp4, mkv, webm
    QString audioFormat = QStringLiteral("m4a"); // m4a, opus, mp3, flac, wav
    QStringList subtitles; // codes; ·auto for automatic
    bool embedSubtitles = true, metadata = true, thumbnail = true, removeSponsors = false;
    bool thumbnailFile = false; // also beside it, as a picture
    QString folder;
    QStringList arguments(const QString &id) const; // for yt-dlp
    QStringList audioArguments() const;
    QStringList videoArguments() const;
    QStringList subtitleArguments() const;
    QString outputName() const; // yt-dlp template
    QString summary() const;
    QJsonObject toJson() const;
    static DownloadOptions fromJson(const QJsonObject &o);
};

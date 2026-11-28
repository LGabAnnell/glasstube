// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/VideoInfo.h"

#include <QJsonObject>
#include <QObject>

#include <functional>

/// Real YouTube data for pasted links, through yt-dlp. Sample videos get sample data.
namespace YouTube
{
bool isReal(const QString &id);
/// Video id in a link or a bare id; empty if there is none.
QString parseLink(const QString &text);
QString url(const QString &id);
QString program();
/// Options every yt-dlp call gets: the player script that works, and YouTube cookies when chosen in Settings. Pairs of option and value.
QStringList commonArguments();
/// Browsers on this computer yt-dlp can take cookies from: name shown, --cookies-from-browser value.
QList<QPair<QString, QString>> cookieBrowsers();
void run(const QStringList &args, QObject *owner, std::function<void(QByteArray out, QString error)> done);
VideoInfo parseInfo(const QString &id, const QJsonObject &o);
/// All callbacks arrive on the GUI thread, and only while `owner` lives.
void info(const QString &id, QObject *owner, std::function<void(VideoInfo, QString error)> done);
void transcript(const QString &id, const QString &language, QObject *owner, std::function<void(QList<Cue>, QString error)> done);
/// The captions as YouTube sends them (timedtext 3, or WebVTT). `language` may end in ">xx": translated by YouTube.
void captions(const QString &id, const QString &language, QObject *owner, std::function<void(QByteArray data, QString error)> done);
QList<Cue> parseCaptions(const QByteArray &data);
void dislikes(const QString &id, QObject *owner, std::function<void(qint64 likes, qint64 dislikes)> done);
VideoInfo sample(const Video &v);

QList<Cue> parseVtt(const QString &text);
/// The best captions to show: the person's language, English, hand-written first. Empty if none.
QString bestSubtitles(const QMap<QString, QString> &subtitles);
/// The transcript to keep. `wanted` is a language such as "en" (translated by YouTube if it is not offered), or empty.
QString bestTranscript(const QMap<QString, QString> &subtitles, const QString &wanted = {}, QString *name = nullptr);
enum TranscriptFormat { Plain, Timestamps, Srt, Vtt };
QString render(const QList<Cue> &cues, TranscriptFormat f);
QString shortCount(qint64 n);
}

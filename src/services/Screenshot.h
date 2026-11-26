// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "services/YouTube.h"
class VideoSurface;

/// A picture out of a video, as a file.
namespace Screenshot
{
QString folder();
void setFolder(const QString &path);
/// "Title [1m23s] 1920x1080.png", never over an existing file.
QString file(const QString &title, double seconds, const QSize &size);
/// What is shown now, at the size the video is being played in; then, if there is a better one, that instead.
void take(VideoSurface *video, const VideoInfo &info);
bool best(); // also look for the best quality there is
/// The video's largest thumbnail, as it is, to the screenshot folder.
void saveThumbnail(const Video &v);
void setBest(bool on);
/// Pure: what ffmpeg is asked for.
QStringList arguments(const QString &address, const QString &agent, double seconds, const QString &to);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QList>

#include <functional>
class QMenu;
class QObject;
class QWidget;

/// Keeping the transcript of a video without opening it.
namespace TranscriptMenu
{
/// One entry: keep it, or show the one that is kept through `open` (a section).
void add(QMenu *m, const Video &v, QWidget *owner, std::function<void(const QString &section)> open);
/// The groups, and a new one; `chosen` gets the id.
void groups(QMenu *m, QWidget *parent, std::function<void(const QString &id)> chosen, const QString &suggested = {});
/// Links or playlists to keep the transcripts of.
void askLinks(QWidget *parent, const QString &group = {});
/// Without asking, in the language used last.
void start(const QList<Video> &videos, const QString &group);
/// For every one of these, after choosing a language.
void askAll(QWidget *parent, const QList<Video> &videos, const QString &suggested = {});
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "comments/CommentArchive.h"
class QMenu;
class QWidget;

/// How much of a comment section to keep, and whether to write it to a file as well.
namespace CommentsDialog
{
void ask(QWidget *parent, const Video &v, const QString &key = {});
/// Asks for a link first.
void askLink(QWidget *parent);
void addTo(QMenu *m, const Video &v, QWidget *owner);
QString exportName(const Video &v);
QStringList filters();
/// The chosen file with a suffix that fits the filter; empty if none.
QString askFile(QWidget *parent, const Video &v);
}

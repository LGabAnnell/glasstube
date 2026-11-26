// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QPixmap>

/// Made-up content so the interface can be judged without any network.
namespace Sample
{
QList<Video> section(const QString &name, int count = 60);
QList<Video> channelUploads(const QString &channel, int count = 24);
QStringList channels();
QList<Video> related(const Video &to, int count = 24);
QList<Chapter> chapters();
QList<Comment> comments(const Video &v);
/// `frame` varies the picture, as storyboard previews do.
QPixmap thumbnail(const QString &id, QSize size, qreal dpr, int frame = 0);
QPixmap avatar(const QString &name, int size, qreal dpr);
}

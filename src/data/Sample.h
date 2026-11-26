// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QList>
#include <QPixmap>
#include <QString>

struct Video
{
    enum Kind { Video_, Channel, List };
    QString id, title, channel, views, age;
    int seconds = 0;
    bool live = false;
    double watched = 0; // 0..1
    // From the engine:
    Kind kind = Video_;
    QString handle, channelId, image, badge, handleName;
    QString file; // a downloaded copy to play
    QString listId; // the mix or playlist it belongs to or stands for
    bool upcoming = false, shorts = false, fresh = false, canDismiss = false;
    int startSeconds = 0;
    double linkSeconds = -1; // from a link with t=
};
struct Chapter
{
    double start;
    QString title, image = {};
};
struct Comment
{
    QString author, text, age;
    int likes = 0;
    int vote = 0; // 1 liked, -1 disliked
    bool pinned = false, hearted = false, mine = false;
    QList<Comment> replies;
    QString id, photo, likesText, repliesText, repliesKey; // from the engine
};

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
QString duration(double seconds);
/// A total, in words: "8 h 12 min", "45 min".
QString length(double seconds);
}

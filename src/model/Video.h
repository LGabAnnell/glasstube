// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QList>
#include <QString>

/// A video, channel or playlist as it appears in a list: everything a card needs to be drawn.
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
/// A named part of a video, from where it starts.
struct Chapter
{
    double start;
    QString title, image = {};
};
/// A comment or reply, as shown and as saved.
struct Comment
{
    QString author, text, age;
    int likes = 0;
    int vote = 0; // 1 liked, -1 disliked
    bool pinned = false, hearted = false, mine = false;
    QList<Comment> replies;
    QString id, photo, likesText, repliesText, repliesKey; // from the engine
};

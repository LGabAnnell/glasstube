// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QHash>

/// Who answers whom. YouTube gives replies as one list in which people name each other; this finds the conversations.
/// Two people talking stay together on one level. Someone new who joins in gets a thread of their own under what they answer.
struct ReplyTree
{
    QList<int> root; // replies shown under the comment, in order
    QHash<int, QList<int>> under; // reply -> those in the thread that hangs under it
    QList<int> answers; // for each reply, the one it answers; -1 for the comment itself
    int inside(int reply) const; // everything below it
    QStringList people(int reply, const QList<Comment> &replies) const; // who talks in the thread below it
    static ReplyTree build(const QString &author, const QList<Comment> &replies);
    static QString person(const QString &name); // as it is compared
    static QString named(const QString &text); // the person a reply begins with, or empty
};

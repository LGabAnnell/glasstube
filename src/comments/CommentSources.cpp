// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/CommentSources.h"

#include "library/Library.h"
#include "youtube/Engine.h"

#include <QJsonObject>

using namespace Qt::StringLiterals;

static const QString me = QStringLiteral("You");
Comment ownComment(const QString &text)
{
    Comment c;
    const Account a = Engine::live() ? Engine::self().current() : Account();
    c.author = a.name.isEmpty() ? me : a.name;
    c.photo = a.image;
    c.text = text;
    c.age = QObject::tr("just now");
    c.mine = true;
    return c;
}

Comment commentFromEngine(const QJsonObject &o)
{
    Comment c;
    c.id = o["id"_L1].toString();
    c.author = o["author"_L1].toString();
    c.text = o["text"_L1].toString();
    c.age = o["age"_L1].toString();
    c.photo = o["photo"_L1].toString();
    c.likesText = o["likes"_L1].toString();
    c.repliesText = o["replies"_L1].toString();
    c.repliesKey = o["repliesKey"_L1].toString();
    c.vote = o["liked"_L1].toBool() ? 1 : 0;
    c.mine = Library::self().isMine(c.id);
    return c;
}

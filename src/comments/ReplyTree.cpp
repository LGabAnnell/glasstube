// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/ReplyTree.h"

#include <QRegularExpression>
#include <QSet>
using namespace Qt::StringLiterals;

QString ReplyTree::person(const QString &name)
{
    QString n = name.trimmed().toCaseFolded();
    while (n.startsWith('@'_L1))
        n.remove(0, 1);
    return n.remove(' '_L1);
}

QString ReplyTree::named(const QString &text)
{
    static const QRegularExpression re(u"^[\\s\\x{200B}-\\x{200F}\\x{FEFF}\\x{2060}]*@{1,2}([\\w.\\-\\x{B7}]+)"_s,
                                       QRegularExpression::UseUnicodePropertiesOption);
    const auto m = re.match(text);
    return m.hasMatch() ? person(m.captured(1)) : QString();
}

ReplyTree ReplyTree::build(const QString &author, const QList<Comment> &replies)
{
    ReplyTree t;
    const QString top = person(author);
    struct Talk
    { // a conversation on one level
        QSet<QString> people;
        int under; // the reply its level hangs under; -1: the comment
        int last; // its latest reply
    };
    QList<Talk> talks;
    QList<int> talk; // of each reply
    QList<QString> names;
    for (int i = 0; i < replies.size(); ++i) {
        const QString me = person(replies[i].author), to = named(replies[i].text);
        int parent = -1;
        if (!to.isEmpty()) {
            for (int j = i - 1; j >= 0; --j) { // the latest by that person, preferably one that was said to me
                if (names[j] != to)
                    continue;
                if (parent < 0)
                    parent = j;
                if (t.answers[j] >= 0 ? names[t.answers[j]] == me : me == top && to != top) {
                    parent = j;
                    break;
                }
            }
        }
        names << me;
        t.answers << parent;
        if (parent < 0) { // to the comment itself
            talks << Talk {{top, me}, -1, i};
            talk << int(talks.size()) - 1;
            t.root << i;
            continue;
        }
        int c = talk[parent];
        if (!talks[c].people.contains(me)) { // someone new: a thread under what is answered
            c = -1;
            for (int k = 0; k < talks.size() && c < 0; ++k)
                if (talks[k].under == parent && talks[k].people.contains(me) && talks[k].people.size() <= 2)
                    c = k; // they answered it before
            if (c < 0) {
                talks << Talk {{names[parent], me}, parent, i};
                talk << int(talks.size()) - 1;
                t.under[parent] << i;
                continue;
            }
        }
        talk << c;
        QList<int> &level = talks[c].under < 0 ? t.root : t.under[talks[c].under];
        level.insert(level.indexOf(talks[c].last) + 1, i); // right after what was said last
        talks[c].last = i;
    }
    return t;
}

int ReplyTree::inside(int reply) const
{
    int n = 0;
    for (int i : under.value(reply))
        n += 1 + inside(i);
    return n;
}

QStringList ReplyTree::people(int reply, const QList<Comment> &replies) const
{
    QStringList out;
    for (int i : under.value(reply)) {
        if (!out.contains(replies[i].author) && replies[i].author != replies[reply].author)
            out << replies[i].author;
        for (const QString &n : people(i, replies))
            if (!out.contains(n) && n != replies[reply].author)
                out << n;
    }
    return out;
}

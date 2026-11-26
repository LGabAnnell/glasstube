// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "services/Recommender.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
using namespace Qt::StringLiterals;

QHash<QString, double> Recommender::affinity(const QList<Library::Seen> &seen, qint64 now)
{
    QHash<QString, double> out;
    for (const auto &s : seen) {
        if (s.video.channel.isEmpty())
            continue;
        const double days = qMax(0.0, double(now - s.when) / 86400);
        // Left within moments: a hint against it.
        const double liked = s.fraction < 0.05 ? -0.15 : 0.25 + 0.75 * s.fraction;
        out[s.video.channel] += liked * std::exp2(-days / 14);
    }
    return out;
}

double Recommender::ageDays(const QString &age)
{
    static const QRegularExpression r(u"(\\d+)\\s*(second|minute|hour|day|week|month|year)"_s, QRegularExpression::CaseInsensitiveOption);
    const auto m = r.match(age);
    if (!m.hasMatch())
        return -1;
    static const QHash<QString, double> unit {{u"second"_s, 1 / 86400.0}, {u"minute"_s, 1 / 1440.0}, {u"hour"_s, 1 / 24.0}, {u"day"_s, 1}, {u"week"_s, 7},
                                              {u"month"_s, 30},           {u"year"_s, 365}};
    return m.captured(1).toDouble() * unit.value(m.captured(2).toLower());
}

QList<Video> Recommender::rank(const QList<Video> &candidates, const QList<Library::Seen> &seen, qint64 now, int most)
{
    const auto like = affinity(seen, now);
    QHash<QString, double> done;
    for (const auto &s : seen)
        done[s.video.id] = s.fraction;
    struct Scored
    {
        Video v;
        double score;
    };
    QList<Scored> list;
    QSet<QString> have;
    for (const Video &v : candidates) {
        if (v.kind != Video::Video_ || v.id.isEmpty() || v.shorts || have.contains(v.id) || done.value(v.id) > 0.3 || v.watched > 0.3)
            continue;
        have.insert(v.id);
        const double days = v.live ? 0 : ageDays(v.age.isEmpty() ? v.views : v.age);
        double score = 2 * std::tanh(like.value(v.channel)) + (days < 0 ? 0.3 : std::exp(-days / 10)) + (v.live ? 0.2 : 0);
        score -= 0.004 * double(list.size()); // YouTube's own order decides between equals
        list << Scored {v, score};
    }
    std::stable_sort(list.begin(), list.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });
    QList<Video> out;
    while (!list.isEmpty() && out.size() < most) {
        qsizetype i = 0;
        while (i < list.size() && !out.isEmpty() && list[i].v.channel == out.last().channel)
            ++i;
        if (i == list.size()) {
            if (out.size() >= 2 && out.last().channel == out[out.size() - 2].channel)
                break; // nothing but more of the same
            i = 0;
        }
        out << list.takeAt(i).v;
    }
    return out;
}

QList<Video> Recommender::different(const QList<Video> &candidates, const QList<Library::Seen> &seen, int most)
{
    QSet<QString> known, have;
    for (const auto &s : seen)
        known.insert(s.video.channel);
    QList<Video> out;
    for (const Video &v : candidates)
        if (v.kind == Video::Video_ && !v.id.isEmpty() && !v.shorts && !v.live && !known.contains(v.channel) && !have.contains(v.channel)
            && out.size() < most) {
            have.insert(v.channel);
            out << v;
        }
    return out;
}

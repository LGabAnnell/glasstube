// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "youtube/LocalFeed.h"

#include <QHash>

#include <memory>
#include <utility>
using namespace Qt::StringLiterals;

namespace {

struct Gather
{
    QStringList ids;
    QHash<QString, QList<Video>> byChannel;
    int left = 0;
};

}

void LocalFeed::fetch(const QStringList &channelIds, QObject *owner, std::function<void(QList<FeedGroup>)> done)
{
    const QStringList ids = channelIds.mid(0, 40);
    if (ids.isEmpty()) {
        done({});
        return;
    }
    auto g = std::make_shared<Gather>();
    g->ids = ids;
    g->left = ids.size();
    for (const QString &id : ids) {
        const auto part = [g, id](const QList<FeedGroup> &groups) {
            for (const FeedGroup &group : groups)
                for (const Video &v : group.items)
                    if (v.kind == Video::Video_ && g->byChannel[id].size() < 8)
                        g->byChannel[id] << v;
        };
        const auto finished = [g, done](const QString &) {
            if (--g->left > 0)
                return;
            FeedGroup all;
            for (int round = 0; round < 8; ++round)
                for (const QString &c : std::as_const(g->ids))
                    if (g->byChannel.value(c).size() > round)
                        all.items << g->byChannel.value(c).at(round);
            done({all});
        };
        Engine::self().groups(u"channel"_s, {{u"channelId"_s, id}}, owner, part, finished);
    }
}

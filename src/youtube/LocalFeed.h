// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "youtube/Engine.h"

#include <QStringList>

#include <functional>

/// The newest videos of the channels a local profile subscribes to, read from each channel's page: no account.
namespace LocalFeed {

/// One group, the videos taken round-robin so that each channel's newest come first. Channels beyond 40 are
/// left out, and each channel offers at most 8 videos. The order is not by date; there is no date to sort by.
void fetch(const QStringList &channelIds, QObject *owner, std::function<void(QList<FeedGroup>)> done);

}

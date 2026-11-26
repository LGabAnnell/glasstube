// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QNetworkRequest>

class QNetworkAccessManager;

/// The small web requests GlassTube makes itself (dislike counts, SponsorBlock, pictures).
/// Streams and YouTube's own data go through mpv, yt-dlp and the engine instead.
namespace Network
{
/// One connection pool for all of them, so requests to the same host share connections.
QNetworkAccessManager *shared();
/// A request that says it comes from GlassTube.
QNetworkRequest request(const QUrl &url);
}

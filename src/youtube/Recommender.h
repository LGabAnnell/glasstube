// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "library/Library.h"

#include <QHash>

/// Ranks videos by what was watched here. Runs on this computer; nothing leaves it.
namespace Recommender
{
/// How much each channel (name) is liked, 0..: finished videos count more, old ones less.
QHash<QString, double> affinity(const QList<Library::Seen> &seen, qint64 now);
/// Days since publishing, from words such as "3 weeks ago"; -1 if unknown.
double ageDays(const QString &age);
/// Best first: liked channels, newer, not seen already, no channel twice in a row where it can be helped.
QList<Video> rank(const QList<Video> &candidates, const QList<Library::Seen> &seen, qint64 now, int most = 24);
/// Only channels that are new to the person.
QList<Video> different(const QList<Video> &candidates, const QList<Library::Seen> &seen, int most = 24);
}

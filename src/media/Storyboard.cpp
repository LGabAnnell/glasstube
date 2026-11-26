// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "media/Storyboard.h"

#include "media/Thumbnails.h"

#include <QJsonArray>

Storyboard Storyboard::parse(const QJsonObject &o)
{
    Storyboard s;
    s.eachMs = o[QLatin1String("eachMs")].toInt();
    s.width = o[QLatin1String("width")].toInt();
    s.height = o[QLatin1String("height")].toInt();
    s.rows = o[QLatin1String("rows")].toInt();
    s.cols = o[QLatin1String("cols")].toInt();
    s.groupMs = o[QLatin1String("groupMs")].toInt();
    const auto urls = o[QLatin1String("urls")].toArray();
    for (const auto &u : urls)
        s.urls << u.toString();
    return s;
}

QPixmap Storyboard::frame(double seconds) const
{
    if (!valid())
        return {};
    const qint64 ms = qMax<qint64>(0, qint64(seconds * 1000));
    const qsizetype sheet = ms / groupMs;
    if (sheet >= urls.size())
        return {};
    const QPixmap all = Thumbnails::self().raw(urls[sheet]);
    if (all.isNull())
        return {};
    const int index = int(ms % groupMs / eachMs);
    const QRect r(index % cols * width, index / cols * height, width, height);
    return all.rect().contains(r) ? all.copy(r) : QPixmap();
}

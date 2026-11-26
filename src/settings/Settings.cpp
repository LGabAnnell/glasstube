// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "settings/Settings.h"

#include <QDir>
#include <QStandardPaths>

QString Settings::Downloads::downloadFolder()
{
    const QString chosen = folder.get();
    if (!chosen.isEmpty())
        return chosen;
    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return videos.isEmpty() ? QDir::homePath() : videos;
}

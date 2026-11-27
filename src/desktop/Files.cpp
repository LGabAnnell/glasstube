// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
#include "desktop/Files.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>

using namespace Qt::StringLiterals;

namespace
{
/// <prefix>/share/glasstube when the program is <prefix>/bin/glasstube and that folder exists.
QString shared()
{
    static const QString dir = [] {
        const QString d = QCoreApplication::applicationDirPath() + u"/../share/glasstube"_s;
        return QFileInfo::exists(d + u"/engine/run.sh"_s) ? QFileInfo(d).canonicalFilePath() : QString();
    }();
    return dir;
}
}

bool Files::installed()
{
    return !shared().isEmpty();
}

QString Files::appId()
{
    return QStringLiteral(GLASSTUBE_APP_ID);
}

QString Files::program()
{
    const QString image = qEnvironmentVariable("APPIMAGE");
    return image.isEmpty() ? QCoreApplication::applicationFilePath() : image;
}

void Files::usePackagedTools()
{
    const QString bin = installed() ? shared() + u"/bin"_s : QString();
    if (bin.isEmpty() || !QFileInfo::exists(bin))
        return;
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", QFile::encodeName(bin) + (path.isEmpty() ? QByteArray() : ':' + path));
}

QString Files::engine()
{
    return installed() ? shared() + u"/engine/run.sh"_s : QStringLiteral(GLASSTUBE_ENGINE_PATH);
}

QString Files::worker()
{
    return installed() ? shared() + u"/resolver_worker.py"_s : QStringLiteral(GLASSTUBE_WORKER_PATH);
}

QString Files::fonts()
{
    return installed() ? shared() + u"/fonts"_s : QStringLiteral(GLASSTUBE_FONTS_PATH);
}

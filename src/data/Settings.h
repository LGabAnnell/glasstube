#pragma once
#include <QSettings>

/// The app's settings file.
inline QSettings appSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("glasstube"), QStringLiteral("glasstube"));
}

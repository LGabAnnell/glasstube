// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>
#include <QStringList>
#include <QVariantMap>

/// Stands in for the desktop's notifications.
class FakeDesktop : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    QString summary, body;
    QStringList actions;
    QVariantMap hints;
public Q_SLOTS:
    Q_SCRIPTABLE uint Notify(const QString &, uint, const QString &, const QString &s, const QString &b, const QStringList &a, const QVariantMap &h, int)
    {
        summary = s;
        body = b;
        actions = a;
        hints = h;
        return 41;
    }
Q_SIGNALS:
    Q_SCRIPTABLE void ActionInvoked(uint id, const QString &action);
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>

class MainWindow;

/// What other instances and the notification service call.
class AppObject : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.glasstube.App")
public:
    explicit AppObject(MainWindow *w);
public Q_SLOTS:
    Q_SCRIPTABLE void Open(const QString &link, const QString &token);

private:
    MainWindow *m_window;
};

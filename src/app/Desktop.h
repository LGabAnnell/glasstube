// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>
#include <QString>
class MainWindow;

/// Where the app meets the desktop: one instance, the application menu, media keys.
namespace Desktop
{
bool appRunning();
/// Opens a link (or just shows the window) in the running app, or starts it.
void openInApp(const QString &link, const QString &token);
/// Takes the app's name on the session bus. False: another instance has it; the link was handed over.
bool claim(MainWindow *w);
bool handOver(const QStringList &links);
void installEntry(); // ~/.local/share/applications
QString entryPath();
void mpris(MainWindow *w);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "desktop/AppObject.h"

#include "app/MainWindow.h"
#include "desktop/Desktop.h"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <KWindowSystem>

using namespace Qt::StringLiterals;

AppObject::AppObject(MainWindow *w)
    : QObject(w)
    , m_window(w)
{
}

Q_SCRIPTABLE void AppObject::Open(const QString &link, const QString &token)
{
    if (!token.isEmpty())
        KWindowSystem::setCurrentXdgActivationToken(token);
    if (m_window->isMinimized())
        m_window->showNormal();
    m_window->show();
    m_window->raise();
    if (QWindow *h = m_window->windowHandle())
        KWindowSystem::activateWindow(h);
    if (!link.isEmpty())
        m_window->openLink(link, m_window->watch() != nullptr); // what is playing stays in its tab
}

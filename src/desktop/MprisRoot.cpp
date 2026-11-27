// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "desktop/Files.h"
#include "desktop/MprisRoot.h"

#include "app/MainWindow.h"
#include "desktop/AppObject.h"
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

MprisRoot::MprisRoot(QObject *o, MainWindow *w)
    : QDBusAbstractAdaptor(o)
    , m_w(w)
{
}

QString MprisRoot::identity() const
{
    return u"GlassTube"_s;
}

QString MprisRoot::entry() const
{
    return Files::appId();
}

void MprisRoot::Raise()
{
    m_w->show();
    m_w->raise();
    m_w->activateWindow();
}

void MprisRoot::Quit()
{
    m_w->close();
}

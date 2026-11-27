// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "desktop/Files.h"
#include "desktop/Desktop.h"

#include "app/MainWindow.h"
#include "desktop/AppObject.h"
#include "desktop/DBusNames.h"
#include "desktop/MprisPlayer.h"
#include "desktop/MprisRoot.h"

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

bool Desktop::appRunning()
{
    const auto *i = QDBusConnection::sessionBus().interface();
    return i && i->isServiceRegistered(DBusNames::service);
}

static bool callOpen(const QString &link, const QString &token)
{
    auto m = QDBusMessage::createMethodCall(DBusNames::service, DBusNames::path, DBusNames::service, u"Open"_s);
    m << link << token;
    return QDBusConnection::sessionBus().call(m, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage;
}

void Desktop::openInApp(const QString &link, const QString &token)
{
    if (appRunning() && callOpen(link, token))
        return;
    QProcess p;
    p.setProgram(QCoreApplication::applicationFilePath());
    p.setArguments(link.isEmpty() ? QStringList() : QStringList {link});
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove(u"QT_QPA_PLATFORM"_s); // the service itself runs without a screen
    if (!token.isEmpty())
        env.insert(u"XDG_ACTIVATION_TOKEN"_s, token);
    p.setProcessEnvironment(env);
    p.startDetached();
}

bool Desktop::handOver(const QStringList &links)
{
    if (!appRunning())
        return false;
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    if (links.isEmpty())
        return callOpen({}, token);
    bool ok = true;
    for (const QString &l : links)
        ok = callOpen(l, token) && ok;
    return ok;
}

bool Desktop::claim(MainWindow *w)
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return true;
    bus.registerObject(DBusNames::path, new AppObject(w), QDBusConnection::ExportScriptableSlots);
    return bus.registerService(DBusNames::service);
}

QString Desktop::entryPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications/glasstube.desktop"_s;
}

void Desktop::installEntry()
{
    if (Files::installed())
        return; // the package has its own entry
    QDir().mkpath(QFileInfo(entryPath()).path());
    QSaveFile f(entryPath());
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(
        u"[Desktop Entry]\nType=Application\nName=GlassTube\nGenericName=YouTube Player\nComment=Watch YouTube\nExec=\"%1\" %U\nIcon=multimedia-video-player\n"
        "Terminal=false\nCategories=AudioVideo;Video;Player;Qt;KDE;\nMimeType=x-scheme-handler/glasstube;\nStartupNotify=true\nStartupWMClass=glasstube\nKeywords=YouTube;Video;Shorts;Music;\n"_s
            .arg(QCoreApplication::applicationFilePath())
            .toUtf8());
    f.commit();
}

// ---------------------------------------------------------------- media keys

void Desktop::mpris(MainWindow *w)
{
    auto *o = new QObject(w);
    new MprisRoot(o, w);
    new MprisPlayer(o, w);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/mpris/MediaPlayer2"_s, o);
    if (!bus.registerService(u"org.mpris.MediaPlayer2.glasstube"_s))
        bus.registerService(u"org.mpris.MediaPlayer2.glasstube.instance%1"_s.arg(QCoreApplication::applicationPid()));
}

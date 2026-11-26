// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/PipWindow.h"

#include "media/VideoSurface.h"
#include "player/PlayerOverlay.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QSettings>
#include <QTemporaryFile>
#include <QTimer>
using namespace Qt::StringLiterals;

PipWindow::PipWindow(VideoSurface *video, PlayerOverlay *overlay, bool quiet)
    : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint)
    , m_video(video)
    , m_overlay(overlay)
    , m_quiet(quiet)
{
    setAttribute(Qt::WA_ShowWithoutActivating, quiet);
    setWindowTitle(tr("Picture in picture"));
    setAttribute(Qt::WA_TranslucentBackground); // rounded corners
    setAttribute(Qt::WA_QuitOnClose, false);
    setMinimumSize(256, 144);
    QSettings s(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
    resize(s.value("pip/size", QSize(480, 270)).toSize());
    video->setParent(this);
    video->setCornerRadius(10);
    video->setGeometry(rect());
    video->show();
    QTimer::singleShot(0, this, &PipWindow::keepAbove);
}

Qt::Edges PipWindow::edgesAt(const QPoint &p, const QSize &s)
{
    Qt::Edges e;
    if (p.x() < edge)
        e |= Qt::LeftEdge;
    if (p.x() >= s.width() - edge)
        e |= Qt::RightEdge;
    if (p.y() < edge)
        e |= Qt::TopEdge;
    if (p.y() >= s.height() - edge)
        e |= Qt::BottomEdge;
    return e;
}

// Wayland gives apps no way to stay on top, so ask KWin with a small script that
// touches only this window and is unloaded again right after.
void PipWindow::keepAbove()
{
    auto *file = new QTemporaryFile(u"%1/glasstube-pip-XXXXXX.js"_s.arg(qEnvironmentVariable("XDG_RUNTIME_DIR", u"/tmp"_s)), this);
    if (!file->open())
        return;
    file->write(QStringLiteral(R"(
function pin(w) {
    if (!w || w.pid !== %1 || w.caption.indexOf("%2") !== 0) return false;
    w.keepAbove = true;
    w.onAllDesktops = true;
    w.skipTaskbar = true;
    w.skipPager = true;
    var a = workspace.clientArea(KWin.PlacementArea, w);
    if (%3) { // what was being used stays in use
        var main = workspace.windowList().filter(function(x) { return x.pid === %1 && x !== w && x.normalWindow && x.caption.indexOf("%2") !== 0; });
        if (main.length) workspace.activeWindow = main[0];
    }
    w.frameGeometry = { x: a.x + a.width - w.width - 24, y: a.y + a.height - w.height - 24, width: w.width, height: w.height };
    return true;
}
if (!workspace.windowList().some(pin)) workspace.windowAdded.connect(pin);
)")
                    .arg(QCoreApplication::applicationPid())
                    .arg(windowTitle(), m_quiet ? u"true"_s : u"false"_s)
                    .toUtf8());
    file->flush();
    const QString name = u"glasstube-pip-%1"_s.arg(QCoreApplication::applicationPid());
    auto bus = QDBusConnection::sessionBus();
    const auto call = [](const QString &path, const QString &iface, const QString &method) {
        return QDBusMessage::createMethodCall(u"org.kde.KWin"_s, path, iface, method);
    };
    auto load = call(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s);
    load << file->fileName() << name;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(load), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, file, name, call](QDBusPendingCallWatcher *) {
        const QDBusPendingReply<int> id = *w;
        w->deleteLater();
        if (id.isValid() && id.value() >= 0)
            QDBusConnection::sessionBus().asyncCall(call(u"/Scripting/Script%1"_s.arg(id.value()), u"org.kde.kwin.Script"_s, u"run"_s));
        QTimer::singleShot(3000, qApp, [name, call] {
            auto un = call(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s);
            un << name;
            QDBusConnection::sessionBus().asyncCall(un);
        });
        QTimer::singleShot(3000, file, &QObject::deleteLater);
    });
}

void PipWindow::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    if (m_video->parentWidget() == this)
        m_video->setGeometry(rect());
}

void PipWindow::closeEvent(QCloseEvent *e)
{
    QSettings s(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
    s.setValue("pip/size", size());
    e->ignore();
    Q_EMIT closed();
}

void PipWindow::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Space:
    case Qt::Key_K:
        m_overlay->togglePlay();
        break;
    case Qt::Key_Left:
    case Qt::Key_J:
        m_overlay->skip(-10);
        break;
    case Qt::Key_Right:
    case Qt::Key_L:
        m_overlay->skip(10);
        break;
    case Qt::Key_Up:
        m_overlay->changeVolume(5);
        break;
    case Qt::Key_Down:
        m_overlay->changeVolume(-5);
        break;
    case Qt::Key_M:
        m_overlay->toggleMute();
        break;
    case Qt::Key_P:
        Q_EMIT m_overlay->pipRequested();
        break;
    case Qt::Key_Escape:
        close();
        break;
    default:
        QWidget::keyPressEvent(e);
    }
}

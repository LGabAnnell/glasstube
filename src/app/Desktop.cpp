// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "app/Desktop.h"

#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "services/YouTube.h"
#include "watch/PlayerOverlay.h"
#include "watch/VideoSurface.h"
#include "watch/WatchPage.h"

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

static const QString appName = u"org.glasstube.App"_s, appPath = u"/org/glasstube/App"_s;

/// What other instances and the notification service call.
class AppObject : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.glasstube.App")
public:
    explicit AppObject(MainWindow *w)
        : QObject(w)
        , m_window(w)
    {
    }
public Q_SLOTS:
    Q_SCRIPTABLE void Open(const QString &link, const QString &token)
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

private:
    MainWindow *m_window;
};

bool Desktop::appRunning()
{
    const auto *i = QDBusConnection::sessionBus().interface();
    return i && i->isServiceRegistered(appName);
}

static bool callOpen(const QString &link, const QString &token)
{
    auto m = QDBusMessage::createMethodCall(appName, appPath, appName, u"Open"_s);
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
    bus.registerObject(appPath, new AppObject(w), QDBusConnection::ExportScriptableSlots);
    return bus.registerService(appName);
}

QString Desktop::entryPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications/glasstube.desktop"_s;
}

void Desktop::installEntry()
{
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

class MprisRoot : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes)
    Q_PROPERTY(bool CanRaise READ yes)
    Q_PROPERTY(bool HasTrackList READ no)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ entry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ types)
public:
    MprisRoot(QObject *o, MainWindow *w)
        : QDBusAbstractAdaptor(o)
        , m_w(w)
    {
    }
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return u"GlassTube"_s; }
    QString entry() const { return u"glasstube"_s; }
    QStringList schemes() const { return {u"https"_s}; }
    QStringList types() const { return {}; }
public Q_SLOTS:
    void Raise()
    {
        m_w->show();
        m_w->raise();
        m_w->activateWindow();
    }
    void Quit() { m_w->close(); }

private:
    MainWindow *m_w;
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ least)
    Q_PROPERTY(double MaximumRate READ most)
    Q_PROPERTY(bool CanGoNext READ has)
    Q_PROPERTY(bool CanGoPrevious READ has)
    Q_PROPERTY(bool CanPlay READ has)
    Q_PROPERTY(bool CanPause READ has)
    Q_PROPERTY(bool CanSeek READ has)
    Q_PROPERTY(bool CanControl READ yes)
public:
    MprisPlayer(QObject *o, MainWindow *w)
        : QDBusAbstractAdaptor(o)
        , m_w(w)
    {
        auto *t = new QTimer(this); // one place that notices every change, whichever tab it comes from
        connect(t, &QTimer::timeout, this, &MprisPlayer::look);
        t->start(500);
    }
    WatchPage *page() const { return m_w->activePlayer(); }
    VideoSurface *v() const { return page() ? page()->surface() : nullptr; }
    bool yes() const { return true; }
    bool has() const { return v(); }
    double least() const { return 0.25; }
    double most() const { return 2; }
    QString status() const { return !v() ? u"Stopped"_s : v()->playing() ? u"Playing"_s : u"Paused"_s; }
    double rate() const { return v() ? v()->speed() : 1; }
    void setRate(double r)
    {
        if (v() && r > 0)
            v()->setSpeed(qBound(0.25, r, 2.0));
    }
    double volume() const { return v() ? v()->volume() / 100.0 : 1; }
    void setVolume(double x)
    {
        if (v())
            v()->setVolume(qBound(0, int(x * 100), 100));
    }
    qlonglong position() const { return v() ? qlonglong(v()->position() * 1e6) : 0; }
    QVariantMap metadata() const
    {
        if (!page())
            return {{u"mpris:trackid"_s, QVariant::fromValue(QDBusObjectPath(u"/org/mpris/MediaPlayer2/TrackList/NoTrack"_s))}};
        const Video x = page()->video();
        QVariantMap m {{u"mpris:trackid"_s, QVariant::fromValue(QDBusObjectPath(u"/org/glasstube/video"_s))},
                       {u"xesam:title"_s, x.title},
                       {u"xesam:artist"_s, QStringList {x.channel}},
                       {u"mpris:length"_s, qlonglong(v()->duration() * 1e6)}};
        if (YouTube::isReal(x.id)) {
            m[u"mpris:artUrl"_s] = u"https://i.ytimg.com/vi/%1/mqdefault.jpg"_s.arg(x.id);
            m[u"xesam:url"_s] = YouTube::url(x.id);
        }
        return m;
    }
public Q_SLOTS:
    void Next()
    {
        if (page())
            page()->playNext();
    }
    void Previous()
    {
        if (page())
            Q_EMIT page()->previousRequested();
    }
    void Pause()
    {
        if (v())
            v()->setPaused(true);
    }
    void Play()
    {
        if (v())
            v()->setPaused(false);
    }
    void PlayPause()
    {
        if (v())
            v()->setPaused(!v()->paused());
    }
    void Stop() { Pause(); }
    void Seek(qlonglong by)
    {
        if (v())
            v()->seek(qBound(0.0, v()->position() + by / 1e6, v()->duration()));
    }
    void SetPosition(const QDBusObjectPath &, qlonglong to)
    {
        if (v())
            v()->seek(to / 1e6);
    }
    void OpenUri(const QString &u) { m_w->openLink(u, false); }
Q_SIGNALS:
    void Seeked(qlonglong position);

private:
    void look()
    {
        QVariantMap changed;
        const auto note = [&](const QString &k, const QVariant &now) {
            if (m_last.value(k) != now) {
                m_last[k] = now;
                changed[k] = now;
            }
        };
        note(u"PlaybackStatus"_s, status());
        note(u"Rate"_s, rate());
        note(u"Volume"_s, volume());
        for (const char *c : {"CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"})
            note(QLatin1String(c), has());
        const QString what = page() ? page()->video().id + page()->video().title + QString::number(int(v()->duration())) : QString();
        if (what != m_what) {
            m_what = what;
            changed[u"Metadata"_s] = metadata();
        }
        if (v() && qAbs(v()->position() - m_at) > 2.5)
            Q_EMIT Seeked(position());
        m_at = v() ? v()->position() : 0;
        if (changed.isEmpty())
            return;
        auto s = QDBusMessage::createSignal(u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
        s << u"org.mpris.MediaPlayer2.Player"_s << changed << QStringList();
        QDBusConnection::sessionBus().send(s);
    }
    MainWindow *m_w;
    QVariantMap m_last;
    QString m_what;
    double m_at = 0;
};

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

#include "Desktop.moc"

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "desktop/MprisPlayer.h"

#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "desktop/AppObject.h"
#include "desktop/Desktop.h"
#include "desktop/MprisRoot.h"
#include "media/VideoSurface.h"
#include "player/PlayerOverlay.h"
#include "watch/WatchPage.h"
#include "youtube/YouTube.h"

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

MprisPlayer::MprisPlayer(QObject *o, MainWindow *w)
    : QDBusAbstractAdaptor(o)
    , m_w(w)
{
    auto *t = new QTimer(this); // one place that notices every change, whichever tab it comes from
    connect(t, &QTimer::timeout, this, &MprisPlayer::look);
    t->start(500);
}

WatchPage *MprisPlayer::page() const
{
    return m_w->activePlayer();
}

VideoSurface *MprisPlayer::v() const
{
    return page() ? page()->surface() : nullptr;
}

QString MprisPlayer::status() const
{
    return !v() ? u"Stopped"_s : v()->playing() ? u"Playing"_s : u"Paused"_s;
}

double MprisPlayer::rate() const
{
    return v() ? v()->speed() : 1;
}

void MprisPlayer::setRate(double r)
{
    if (v() && r > 0)
        v()->setSpeed(qBound(0.25, r, 2.0));
}

double MprisPlayer::volume() const
{
    return v() ? v()->volume() / 100.0 : 1;
}

void MprisPlayer::setVolume(double x)
{
    if (v())
        v()->setVolume(qBound(0, int(x * 100), 100));
}

qlonglong MprisPlayer::position() const
{
    return v() ? qlonglong(v()->position() * 1e6) : 0;
}

QVariantMap MprisPlayer::metadata() const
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

void MprisPlayer::Next()
{
    if (page())
        page()->playNext();
}

void MprisPlayer::Previous()
{
    if (page())
        Q_EMIT page()->previousRequested();
}

void MprisPlayer::Pause()
{
    if (v())
        v()->setPaused(true);
}

void MprisPlayer::Play()
{
    if (v())
        v()->setPaused(false);
}

void MprisPlayer::PlayPause()
{
    if (v())
        v()->setPaused(!v()->paused());
}

void MprisPlayer::Stop()
{
    Pause();
}

void MprisPlayer::Seek(qlonglong by)
{
    if (v())
        v()->seek(qBound(0.0, v()->position() + by / 1e6, v()->duration()));
}

void MprisPlayer::SetPosition(const QDBusObjectPath &, qlonglong to)
{
    if (v())
        v()->seek(to / 1e6);
}

void MprisPlayer::OpenUri(const QString &u)
{
    m_w->openLink(u, false);
}

void MprisPlayer::look()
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

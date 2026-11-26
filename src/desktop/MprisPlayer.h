// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QDBusAbstractAdaptor>
#include <QVariantMap>

class MainWindow;
class QDBusObjectPath;
class QObject;
class VideoSurface;
class WatchPage;

/// MPRIS player interface: media keys, the desktop's media controls and its "now playing".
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
    MprisPlayer(QObject *o, MainWindow *w);
    WatchPage *page() const;
    VideoSurface *v() const;
    bool yes() const { return true; }
    bool has() const { return v(); }
    double least() const { return 0.25; }
    double most() const { return 2; }
    QString status() const;
    double rate() const;
    void setRate(double r);
    double volume() const;
    void setVolume(double x);
    qlonglong position() const;
    QVariantMap metadata() const;
public Q_SLOTS:
    void Next();
    void Previous();
    void Pause();
    void Play();
    void PlayPause();
    void Stop();
    void Seek(qlonglong by);
    void SetPosition(const QDBusObjectPath &, qlonglong to);
    void OpenUri(const QString &u);
Q_SIGNALS:
    void Seeked(qlonglong position);

private:
    void look();
    MainWindow *m_w;
    QVariantMap m_last;
    QString m_what;
    double m_at = 0;
};

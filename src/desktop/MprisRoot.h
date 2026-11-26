// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QDBusAbstractAdaptor>

class MainWindow;
class QObject;

/// MPRIS root interface: how the desktop names GlassTube and raises its window.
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
    MprisRoot(QObject *o, MainWindow *w);
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const;
    QString entry() const;
    QStringList schemes() const { return {QStringLiteral("https")}; }
    QStringList types() const { return {}; }
public Q_SLOTS:
    void Raise();
    void Quit();

private:
    MainWindow *m_w;
};

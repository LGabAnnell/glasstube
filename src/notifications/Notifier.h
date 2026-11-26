// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTime>

#include <functional>
#include <memory>

/// What to notify about; kept in the settings file.
struct NotifyOptions
{
    bool videos = true, live = true, premieres = false, shorts = false, bell = true;
    int minutes = 10;
    QStringList muted; // channel names
    bool quiet = false;
    QTime quietFrom {23, 0}, quietTo {7, 0};
    static NotifyOptions load();
    void save() const;
    bool quietAt(const QTime &t) const;
};

/// Tells about new videos of subscribed channels, live streams, replies and whatever else YouTube's bell holds.
/// Runs inside the app while that is open, and in the background service otherwise.
class Notifier : public QObject
{
    Q_OBJECT
public:
    struct News
    {
        enum Kind { NewVideo, Live, Premiere, Short, Bell } kind;
        Video video;
    };

    static Notifier &self();
    /// The service: on, off, whether it is. An error is returned as text.
    static bool enabled();
    static QString setEnabled(bool on);
    static QString unitPath();
    static QString unitText(const QString &program);
    static std::function<bool(const QStringList &)> systemctl; // replaceable for tests

    void startInApp(); // checks while the app is open, if turned on
    void startInBackground(); // the service; leaves the work to the app while that is open
    void check(std::function<void(int told, QString error)> done = {});
    bool checking() const { return m_checking; }
    /// Pure: what of this is news. `seen` is updated.
    static QList<News> news(const QList<Video> &feed, const QList<Video> &bell, QSet<QString> &seen, const NotifyOptions &o, bool first);
    void tell(const News &n);
    static QString headline(const News &n);
    static QString body(const News &n);

Q_SIGNALS:
    void checked();

private Q_SLOTS:
    void invoked(uint id, const QString &action);
    void token(uint id, const QString &token);
    void closed(uint id, uint reason);

private:
    struct Look;
    bool mayCheck(const std::function<void(int, QString)> &done);
    void fetchNews(const std::shared_ptr<Look> &look);
    void fetchSection(const QString &name, const std::shared_ptr<Look> &look, QList<Video> Look::*into);
    void finishLook(const std::shared_ptr<Look> &look);
    int tellNews(const QList<Video> &feed, const QList<Video> &bell);
    Notifier();
    void load();
    void store();
    void show(const News &n, const QString &picture);
    QSet<QString> m_seen;
    QStringList m_order; // oldest first
    bool m_first = true, m_checking = false, m_background = false;
    QHash<uint, Video> m_shown;
    QHash<uint, QString> m_tokens;
    class QTimer *m_timer;
};

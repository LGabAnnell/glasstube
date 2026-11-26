// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>

#include <functional>

/// Shorts that are ready before anyone asks for them, and the newest ones of one's channels.
class ShortsPool : public QObject
{
    Q_OBJECT
public:
    enum Source { Recommended, Subscriptions };
    static ShortsPool &self();
    static Source source();
    static void setSource(Source s);
    static bool ahead(); // the setting, and not on a metered connection
    /// Gets a first handful and the beginnings of their videos. Cheap to call again.
    void warm();
    /// Found elsewhere (the Home row); `personal` ones are shown first.
    void offer(const QList<Video> &list, bool personal);
    /// What is there, for the player; it is not given twice.
    QList<Video> take(QString *token);
    int count() const { return int(m_personal.size() + m_general.size()); }
    /// Newest first; `from` is 0 or what `done` gave, -1 at the end.
    void subscriptions(int from, QObject *owner, std::function<void(QList<Video>)> part, std::function<void(int next, QString error)> done);
    static QList<QPair<QDateTime, Video>> parseFeed(const QByteArray &xml);
    /// How many pixels wide a Short is usually shown; its quality follows.
    void setChannels(const QStringList &ids); // for tests: instead of the account's
    void forgetChannels(); // subscribed, unsubscribed, or another account
    static int width();
    static void setWidth(int px);

private:
    ShortsPool();
    void prepare();
    void channels(int need, std::function<void(QString error)> got);
    QList<Video> m_personal, m_general;
    QString m_token;
    QSet<QString> m_given, m_prepared;
    QStringList m_channels; // subscribed to, and nothing else
    bool m_fixed = false;
    QHash<QString, QPair<qint64, QList<QPair<QDateTime, Video>>>> m_feeds; // when, what
    qint64 m_channelsAt = 0, m_at = 0;
    bool m_asking = false;
    class QNetworkAccessManager *m_net;
};

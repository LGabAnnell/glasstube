// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QCache>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QThreadPool>

/// Pictures for real videos; placeholders come from Sample until they arrive.
class Thumbnails : public QObject
{
    Q_OBJECT
public:
    static Thumbnails &self();
    QPixmap get(const QString &id, QSize size, qreal dpr, int frame = 0);
    QPixmap get(const Video &v, QSize size, qreal dpr);
    static bool isPlaceholder(const QPixmap &pm);
    /// Will probably be looked at soon; fetched when nothing else is wanted.
    void expect(const Video &v);
    void connectAhead(); // the first picture need not wait for it
    /// A picture by address, scaled to fill; null until it arrives.
    QPixmap url(const QString &url, QSize size, qreal dpr, bool round = false);
    /// The picture as it came; null until it arrives.
    QPixmap raw(const QString &url);
    void rememberChannel(const QString &channelId, const QString &url);
    QString channelPicture(const QString &channelId) const { return m_channels.value(channelId); }
    /// Round picture of a person or channel, with a lettered stand-in.
    QPixmap avatar(const QString &url, const QString &name, int size, qreal dpr);
Q_SIGNALS:
    void arrived(const QString &url);

private:
    Thumbnails();
    /// Decoded and scaled on other threads; the interface only ever draws what is ready.
    struct Shape
    {
        QSize size;
        qreal dpr;
        bool round;
    };
    enum Rank { Now, Sharp, Idle }; // missing on screen; better on screen; soon on screen
    void fetch(const QString &url, Rank r = Now);
    void pump();
    void trace(const QString &url, const char *what, int rank, const QString &more = {});
    void send(const QString &url, Rank r);
    QPixmap shaped(const QString &url, QSize size, qreal dpr, bool round, Rank r);
    class QNetworkAccessManager *net();
    QStringList m_queue[3];
    int m_flying[3] = {0, 0, 0};
    class QNetworkAccessManager *m_net = nullptr;
    void shape(const QString &url, const QImage &src, const Shape &s);
    QCache<QString, QImage> m_have; // by bytes
    QHash<QString, QList<Shape>> m_wanted; // shapes to make as soon as it is here
    QSet<QString> m_shaping;
    QThreadPool m_pool;
    QSet<QString> m_asked, m_failed;
    QHash<QString, QString> m_channels;
};

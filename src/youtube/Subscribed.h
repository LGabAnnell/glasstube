// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QHash>
#include <QObject>

#include <functional>
#include <memory>

/// The channels one is subscribed to, with their ids, from whichever source knows them.
class Subscribed : public QObject
{
    Q_OBJECT
public:
    static Subscribed &self();
    /// Those with new videos first, or by name. An error only if there is nothing at all.
    void get(bool byName, QObject *owner, std::function<void(QList<Video> channels, QString error)> done);
    void forget(); // subscribed, unsubscribed, another account
    /// Pure: the list and what the feed knows, together. Names decide where an id is missing.
    static QList<Video> merge(const QList<Video> &listed, const QList<Video> &feed, const QHash<QString, QString> &known);

private:
    Subscribed();
    struct Work;
    void feed(std::shared_ptr<Work> w, const QString &handle, int page);
    void name(std::shared_ptr<Work> w);
    void finish(std::shared_ptr<Work> w);
    QList<Video> m_list;
    qint64 m_at = 0;
    QHash<QString, QString> m_ids; // what was once looked up: name -> id
};

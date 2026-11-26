// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

#include <functional>

/// What a channel says about itself.
struct ChannelInfo
{
    QString id, name, handle, avatar, subscribers, videos, description, link, moreLinks, aboutKey;
    QList<QPair<int, QString>> banners; // width and address, smallest first
    QStringList tabs; // as YouTube calls them, in English
    bool verified = false;
    // From "About", asked for separately:
    QString views, joined, country;
    QList<QPair<QString, QString>> links; // title, address
    bool whole = false;
    QString banner(int width) const;

    static ChannelInfo parse(const QByteArray &json);
    static void parseAbout(const QByteArray &json, ChannelInfo &to);
    /// Public data, asked for without an account. Kept for half an hour.
    static void get(const QString &id, QObject *owner, std::function<void(ChannelInfo, QString error)> done);
    static void about(const ChannelInfo &c, QObject *owner, std::function<void(ChannelInfo, QString error)> done);
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "services/ChannelInfo.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
using namespace Qt::StringLiterals;

namespace
{
QNetworkAccessManager *net()
{
    static auto *n = new QNetworkAccessManager;
    return n;
}

/// The first value of this name anywhere inside.
QJsonValue find(const QJsonValue &in, QLatin1StringView name, int depth = 0)
{
    if (depth > 40)
        return {};
    if (in.isObject()) {
        const QJsonObject o = in.toObject();
        if (o.contains(name))
            return o[name];
        for (const auto &v : o)
            if (const QJsonValue r = find(v, name, depth + 1); !r.isUndefined() && !r.isNull())
                return r;
    } else if (in.isArray()) {
        for (const auto &v : in.toArray())
            if (const QJsonValue r = find(v, name, depth + 1); !r.isUndefined() && !r.isNull())
                return r;
    }
    return {};
}

void ask(const QJsonObject &what, QObject *owner, std::function<void(QByteArray, QString)> done)
{
    QNetworkRequest q(QUrl(u"https://www.youtube.com/youtubei/v1/browse?prettyPrint=false"_s));
    q.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    q.setTransferTimeout(15000);
    QJsonObject body = what;
    body[u"context"_s]
        = QJsonObject {{u"client"_s, QJsonObject {{u"clientName"_s, u"WEB"_s}, {u"clientVersion"_s, u"2.20260901.00.00"_s}, {u"hl"_s, u"en"_s}}}};
    auto *r = net()->post(q, QJsonDocument(body).toJson(QJsonDocument::Compact));
    QObject::connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
    QObject::connect(r, &QNetworkReply::finished, owner, [r, done] {
        done(r->error() == QNetworkReply::NoError ? r->readAll() : QByteArray(), r->error() == QNetworkReply::NoError ? QString() : r->errorString());
    });
}

struct Kept
{
    ChannelInfo info;
    qint64 when;
};
QHash<QString, Kept> s_kept;
}

QString ChannelInfo::banner(int width) const
{
    for (const auto &[w, url] : banners)
        if (w >= width)
            return url;
    return banners.isEmpty() ? QString() : banners.last().second;
}

ChannelInfo ChannelInfo::parse(const QByteArray &json)
{
    ChannelInfo c;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    const QJsonObject meta = o["metadata"_L1].toObject()["channelMetadataRenderer"_L1].toObject();
    const QJsonObject h = find(o["header"_L1], "pageHeaderViewModel"_L1).toObject();
    c.id = meta["externalId"_L1].toString();
    c.name = meta["title"_L1].toString();
    c.description = meta["description"_L1].toString();
    c.avatar = meta["avatar"_L1].toObject()["thumbnails"_L1].toArray().first().toObject()["url"_L1].toString();
    c.avatar.replace(QRegularExpression(u"=s\\d+-"_s), u"=s320-"_s); // it may be drawn large
    const QString label = find(h["title"_L1], "rendererContext"_L1).toObject()["accessibilityContext"_L1].toObject()["label"_L1].toString();
    c.verified = label.contains("Verified"_L1) || label.contains("Official Artist"_L1);
    static const QRegularExpression subs(u"\\bsubscribers?\\b"_s), videos(u"\\bvideos?\\b"_s);
    for (const auto &row : find(h["metadata"_L1], "metadataRows"_L1).toArray())
        for (const auto &part : row.toObject()["metadataParts"_L1].toArray()) {
            const QString t = part.toObject()["text"_L1].toObject()["content"_L1].toString();
            if (t.startsWith('@'_L1))
                c.handle = t;
            else if (t.contains(subs))
                c.subscribers = t;
            else if (t.contains(videos))
                c.videos = t;
        }
    const QJsonObject a = h["attribution"_L1].toObject()["attributionViewModel"_L1].toObject();
    c.link = a["text"_L1].toObject()["content"_L1].toString().trimmed();
    c.moreLinks = a["suffix"_L1].toObject()["content"_L1].toString();
    c.aboutKey = find(h["description"_L1], "token"_L1).toString();
    if (c.aboutKey.isEmpty())
        c.aboutKey = find(h["attribution"_L1], "token"_L1).toString();
    static const QRegularExpression width(u"=w(\\d+)-"_s);
    for (const auto &s : find(h["banner"_L1], "sources"_L1).toArray()) {
        const QString url = s.toObject()["url"_L1].toString();
        if (url.startsWith("https://"_L1))
            c.banners << qMakePair(qMax(s.toObject()["width"_L1].toInt(), width.match(url).captured(1).toInt()), url);
    }
    std::sort(c.banners.begin(), c.banners.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
    for (const auto &t : o["contents"_L1].toObject()["twoColumnBrowseResultsRenderer"_L1].toObject()["tabs"_L1].toArray())
        if (const QString n = t.toObject()["tabRenderer"_L1].toObject()["title"_L1].toString(); !n.isEmpty())
            c.tabs << n;
    return c;
}

void ChannelInfo::parseAbout(const QByteArray &json, ChannelInfo &c)
{
    const QJsonObject v = find(QJsonDocument::fromJson(json).object(), "aboutChannelViewModel"_L1).toObject();
    if (v.isEmpty())
        return;
    c.whole = true;
    if (const QString d = v["description"_L1].toString(); !d.isEmpty())
        c.description = d;
    c.views = v["viewCountText"_L1].toString();
    c.country = v["country"_L1].toString();
    c.joined = v["joinedDateText"_L1].toObject()["content"_L1].toString();
    if (const QString s = v["subscriberCountText"_L1].toString(); !s.isEmpty())
        c.subscribers = s;
    if (const QString s = v["videoCountText"_L1].toString(); !s.isEmpty())
        c.videos = s;
    c.links.clear();
    for (const auto &x : v["links"_L1].toArray()) {
        const QJsonObject l = x.toObject()["channelExternalLinkViewModel"_L1].toObject();
        const QString title = l["title"_L1].toObject()["content"_L1].toString();
        QString url = l["link"_L1].toObject()["content"_L1].toString();
        if (url.isEmpty())
            continue;
        if (!url.contains("://"_L1))
            url.prepend(u"https://"_s);
        c.links << qMakePair(title, url);
    }
}

void ChannelInfo::get(const QString &id, QObject *owner, std::function<void(ChannelInfo, QString)> done)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (s_kept.contains(id) && now - s_kept[id].when < 1800) {
        QMetaObject::invokeMethod(owner, [done, c = s_kept[id].info] { done(c, {}); }, Qt::QueuedConnection);
        return;
    }
    // Asked for on its search tab: the header is the same, and there are no videos with it.
    ask({{u"browseId"_s, id}, {u"params"_s, u"EgZzZWFyY2jyBgQKAloA"_s}}, owner, [id, now, done](const QByteArray &data, const QString &error) {
        ChannelInfo c = parse(data);
        if (error.isEmpty() && c.id == id && !c.name.isEmpty())
            s_kept[id] = {c, now};
        done(c, !error.isEmpty() ? error : c.name.isEmpty() ? QObject::tr("This channel could not be read.") : QString());
    });
}

void ChannelInfo::about(const ChannelInfo &c, QObject *owner, std::function<void(ChannelInfo, QString)> done)
{
    if (c.whole || c.aboutKey.isEmpty()) {
        QMetaObject::invokeMethod(owner, [done, c] { done(c, {}); }, Qt::QueuedConnection);
        return;
    }
    ask({{u"continuation"_s, c.aboutKey}}, owner, [c, done](const QByteArray &data, const QString &error) {
        ChannelInfo full = c;
        if (error.isEmpty())
            parseAbout(data, full);
        if (full.whole && s_kept.contains(c.id))
            s_kept[c.id].info = full;
        done(full, error);
    });
}

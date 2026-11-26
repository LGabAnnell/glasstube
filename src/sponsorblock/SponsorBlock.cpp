// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "sponsorblock/SponsorBlock.h"

#include "sponsorblock/SponsorContrib.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

static QNetworkAccessManager *net()
{
    static auto *n = new QNetworkAccessManager(qApp);
    n->setTransferTimeout(15000);
    return n;
}

static QNetworkRequest request(const QUrl &u)
{
    QNetworkRequest r(u);
    r.setHeader(QNetworkRequest::UserAgentHeader, "glasstube");
    return r;
}

void SponsorBlock::segments(const QString &id, QObject *owner, std::function<void(QList<Segment>)> done)
{
    // Only the first 4 characters of the id's hash are sent, so the server cannot tell which video it is.
    const QString prefix = QString::fromLatin1(QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha256).toHex().left(4));
    QUrl u(SponsorContrib::server() + u"/api/skipSegments/"_s + prefix);
    QJsonArray cats;
    for (const auto &c : categories())
        cats << c.id;
    QUrlQuery q;
    q.addQueryItem(u"categories"_s, QString::fromUtf8(QJsonDocument(cats).toJson(QJsonDocument::Compact)));
    q.addQueryItem(u"actionTypes"_s, u"[\"skip\",\"mute\",\"poi\"]"_s);
    u.setQuery(q);
    auto *r = net()->get(request(u));
    QObject::connect(r, &QNetworkReply::finished, owner, [r, id, done] {
        r->deleteLater();
        QList<Segment> out;
        const auto videos = QJsonDocument::fromJson(r->readAll()).array();
        for (const auto &v : videos) {
            if (v.toObject()["videoID"_L1].toString() != id)
                continue;
            const auto segs = v.toObject()["segments"_L1].toArray();
            for (const auto &sv : segs) {
                const QJsonObject s = sv.toObject();
                const auto t = s["segment"_L1].toArray();
                out << Segment {s["UUID"_L1].toString(), s["category"_L1].toString(), s["actionType"_L1].toString(), t.at(0).toDouble(), t.at(1).toDouble()};
            }
        }
        std::sort(out.begin(), out.end(), [](const Segment &a, const Segment &b) { return a.start < b.start; });
        done(out);
    });
}

const QList<SponsorBlock::Category> &SponsorBlock::categories()
{
    // Names and colors are SponsorBlock's own, so the marks mean the same as everywhere else.
    static const QList<Category> c {{u"sponsor"_s, QObject::tr("Sponsor"), QColor(0x00d400), Skip},
                                    {u"selfpromo"_s, QObject::tr("Self-promotion"), QColor(0xffff00), Skip},
                                    {u"interaction"_s, QObject::tr("Subscribe reminder"), QColor(0xcc00ff), Ask},
                                    {u"intro"_s, QObject::tr("Intro"), QColor(0x00ffff), Ask},
                                    {u"outro"_s, QObject::tr("Credits"), QColor(0x0202ed), Ask},
                                    {u"preview"_s, QObject::tr("Preview or recap"), QColor(0x008fd6), Ask},
                                    {u"music_offtopic"_s, QObject::tr("Non-music section"), QColor(0xff9900), Skip},
                                    {u"filler"_s, QObject::tr("Filler"), QColor(0x7300ff), Mark},
                                    {u"poi_highlight"_s, QObject::tr("Highlight"), QColor(0xff1684), Ask}};
    return c;
}

const SponsorBlock::Category &SponsorBlock::category(const QString &id)
{
    for (const auto &c : categories())
        if (c.id == id)
            return c;
    return categories().first();
}

static QSettings settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
}

SponsorBlock::Action SponsorBlock::action(const QString &id)
{
    return Action(settings().value(u"sponsorblock/"_s + id, int(category(id).normal)).toInt());
}

void SponsorBlock::setAction(const QString &id, Action a)
{
    settings().setValue(u"sponsorblock/"_s + id, int(a));
}

bool SponsorBlock::enabled()
{
    return settings().value(u"sponsorblock/enabled"_s, true).toBool();
}

void SponsorBlock::setEnabled(bool on)
{
    settings().setValue(u"sponsorblock/enabled"_s, on);
}

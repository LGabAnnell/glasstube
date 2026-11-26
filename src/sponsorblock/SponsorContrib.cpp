// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "sponsorblock/SponsorContrib.h"

#include "settings/Settings.h"
#include "sponsorblock/SponsorBlock.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QUrlQuery>
using namespace Qt::StringLiterals;

static QNetworkAccessManager *net()
{
    static auto *n = [] {
        auto *m = new QNetworkAccessManager(qApp);
        m->setTransferTimeout(20000);
        return m;
    }();
    return n;
}

static const QByteArray agent = "GlassTube/0.1";

QString SponsorContrib::server()
{
    const QString test = qEnvironmentVariable("GLASSTUBE_SPONSORBLOCK");
    return test.isEmpty() ? u"https://sponsor.ajay.app"_s : test;
}

QString SponsorContrib::privateId()
{
    QString id = appSettings().value("sponsorblock/userID").toString();
    if (id.size() >= 32)
        return id;
    static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    id.clear();
    for (int i = 0; i < 36; ++i)
        id += QLatin1Char(chars[QRandomGenerator::system()->bounded(int(sizeof chars) - 1)]);
    appSettings().setValue("sponsorblock/userID", id);
    return id;
}

bool SponsorContrib::setPrivateId(const QString &id)
{
    const QString t = id.trimmed();
    if (t.size() < 32 || t.contains(' '_L1))
        return false;
    appSettings().setValue("sponsorblock/userID", t);
    return true;
}

QString SponsorContrib::publicId(const QString &id)
{
    QByteArray v = id.toUtf8();
    for (int i = 0; i < 5000; ++i) // as the server does: each round hashes the hex of the last
        v = QCryptographicHash::hash(v, QCryptographicHash::Sha256).toHex();
    return QString::fromLatin1(v);
}

QStringList SponsorContrib::submittable()
{
    QStringList l;
    for (const auto &c : SponsorBlock::categories())
        l << c.id;
    return l;
}

QStringList SponsorContrib::actions(const QString &category)
{
    if (category == "poi_highlight"_L1)
        return {u"poi"_s};
    return {u"skip"_s, u"mute"_s};
}

QString SponsorContrib::problem(const Draft &d, double duration)
{
    if (!submittable().contains(d.category))
        return QObject::tr("Choose what kind of part it is");
    if (!actions(d.category).contains(d.action))
        return QObject::tr("That cannot be done with this kind of part");
    if (d.start < 0 || (duration > 0 && d.start > duration))
        return QObject::tr("The start is outside the video");
    if (d.action == "poi"_L1)
        return {};
    if (d.end < 0)
        return QObject::tr("Mark where it ends");
    if (d.end <= d.start)
        return QObject::tr("It ends before it starts");
    if (d.end - d.start < 0.5)
        return QObject::tr("Too short to be a part");
    if (duration > 0 && d.end > duration + 0.5)
        return QObject::tr("The end is outside the video");
    return {};
}

QJsonObject SponsorContrib::body(const QString &videoId, double duration, const QList<Draft> &drafts)
{
    QJsonArray segs;
    for (const Draft &d : drafts) {
        const double end = d.action == "poi"_L1 ? d.start : (duration > 0 ? qMin(d.end, duration) : d.end);
        segs << QJsonObject {{u"segment"_s, QJsonArray {qRound(d.start * 1000) / 1000.0, qRound(end * 1000) / 1000.0}},
                             {u"category"_s, d.category},
                             {u"actionType"_s, d.action}};
    }
    QJsonObject o {
        {u"videoID"_s, videoId}, {u"userID"_s, privateId()}, {u"userAgent"_s, QString::fromLatin1(agent)}, {u"service"_s, u"YouTube"_s}, {u"segments"_s, segs}};
    if (duration > 0)
        o[u"videoDuration"_s] = duration;
    return o;
}

QString SponsorContrib::explain(int status, const QByteArray &body)
{
    const QString said = QString::fromUtf8(body).trimmed().left(300);
    switch (status) {
    case 200:
        return {};
    case 0:
        return QObject::tr("SponsorBlock could not be reached");
    case 400:
        return QObject::tr("SponsorBlock found something wrong with it%1").arg(said.isEmpty() ? QString() : u": "_s + said);
    case 403:
        return said.isEmpty() ? QObject::tr("SponsorBlock did not accept it") : QObject::tr("SponsorBlock did not accept it: %1").arg(said);
    case 409:
        return QObject::tr("This was already submitted");
    case 429:
        return QObject::tr("Too many at once; try again in a while");
    default:
        return QObject::tr("SponsorBlock answered %1%2").arg(status).arg(said.isEmpty() ? QString() : u": "_s + said);
    }
}

static void post(const QUrl &u, const QByteArray &data, QObject *owner, std::function<void(int, const QByteArray &)> done)
{
    QNetworkRequest q(u);
    q.setHeader(QNetworkRequest::UserAgentHeader, agent);
    if (!data.isEmpty())
        q.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    auto *r = net()->post(q, data);
    QObject::connect(r, &QNetworkReply::finished, owner, [r, done] {
        r->deleteLater();
        done(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), r->readAll());
    });
}

static QSet<QString> mine()
{
    const QStringList l = appSettings().value("sponsorblock/mine").toStringList();
    return {l.begin(), l.end()};
}

void SponsorContrib::submit(const QString &videoId, double duration, const QList<Draft> &drafts, QObject *owner,
                            std::function<void(const QList<Segment> &, const QString &)> done)
{
    if (!YouTube::isReal(videoId) && qEnvironmentVariableIsEmpty("GLASSTUBE_SPONSORBLOCK")) { // made-up videos stay here
        done({}, QObject::tr("Only YouTube videos can have parts on SponsorBlock"));
        return;
    }
    for (const Draft &d : drafts)
        if (const QString p = problem(d, duration); !p.isEmpty()) {
            done({}, p);
            return;
        }
    post(QUrl(server() + u"/api/skipSegments"_s), QJsonDocument(body(videoId, duration, drafts)).toJson(QJsonDocument::Compact), owner,
         [drafts, done](int status, const QByteArray &reply) {
             if (status != 200) {
                 done({}, explain(status, reply));
                 return;
             }
             QList<Segment> made;
             QStringList keep = appSettings().value("sponsorblock/mine").toStringList();
             const auto list = QJsonDocument::fromJson(reply).array();
             for (qsizetype i = 0; i < list.size(); ++i) {
                 const QJsonObject o = list[i].toObject();
                 const auto t = o["segment"_L1].toArray();
                 const Draft &d = drafts.value(i);
                 made << Segment {o["UUID"_L1].toString(), o["category"_L1].toString(d.category), d.action, t.at(0).toDouble(d.start), t.at(1).toDouble(d.end)};
                 keep << made.last().id;
             }
             appSettings().setValue("sponsorblock/mine", QStringList(keep.mid(qMax<qsizetype>(0, keep.size() - 2000))));
             done(made, {});
         });
}

bool SponsorContrib::isMine(const QString &uuid)
{
    return mine().contains(uuid);
}

int SponsorContrib::myVote(const QString &uuid)
{
    return appSettings().value(u"sponsorblock/votes/"_s + uuid, 0).toInt();
}

void SponsorContrib::vote(const QString &uuid, Vote v, QObject *owner, std::function<void(const QString &)> done)
{
    QUrl u(server() + u"/api/voteOnSponsorTime"_s);
    QUrlQuery q;
    q.addQueryItem(u"UUID"_s, uuid);
    q.addQueryItem(u"userID"_s, privateId());
    q.addQueryItem(u"type"_s, QString::number(int(v)));
    u.setQuery(q);
    post(u, {}, owner, [uuid, v, done](int status, const QByteArray &reply) {
        if (status == 200) {
            if (v == Undo)
                appSettings().remove(u"sponsorblock/votes/"_s + uuid);
            else
                appSettings().setValue(u"sponsorblock/votes/"_s + uuid, v == Up ? 1 : -1);
        }
        done(explain(status, reply));
    });
}

void SponsorContrib::changeCategory(const QString &uuid, const QString &category, QObject *owner, std::function<void(const QString &)> done)
{
    QUrl u(server() + u"/api/voteOnSponsorTime"_s);
    QUrlQuery q;
    q.addQueryItem(u"UUID"_s, uuid);
    q.addQueryItem(u"userID"_s, privateId());
    q.addQueryItem(u"category"_s, category);
    u.setQuery(q);
    post(u, {}, owner, [done](int status, const QByteArray &reply) { done(explain(status, reply)); });
}

void SponsorContrib::setUsername(const QString &name, QObject *owner, std::function<void(const QString &)> done)
{
    QUrl u(server() + u"/api/setUsername"_s);
    QUrlQuery q;
    q.addQueryItem(u"userID"_s, privateId());
    q.addQueryItem(u"username"_s, name.trimmed().left(64));
    u.setQuery(q);
    post(u, {}, owner, [done](int status, const QByteArray &reply) { done(explain(status, reply)); });
}

void SponsorContrib::stats(QObject *owner, std::function<void(const QJsonObject &, const QString &)> done)
{
    QUrl u(server() + u"/api/userInfo"_s);
    QUrlQuery q;
    q.addQueryItem(u"publicUserID"_s, publicId(privateId())); // the private one need not travel for this
    u.setQuery(q);
    QNetworkRequest req(u);
    req.setHeader(QNetworkRequest::UserAgentHeader, agent);
    auto *r = net()->get(req);
    QObject::connect(r, &QNetworkReply::finished, owner, [r, done] {
        r->deleteLater();
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = r->readAll();
        done(status == 200 ? QJsonDocument::fromJson(data).object() : QJsonObject(), explain(status, data));
    });
}

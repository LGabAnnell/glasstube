// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "youtube/Engine.h"
#include "desktop/Files.h"

#include "library/Library.h"
#include "media/Thumbnails.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
using namespace Qt::StringLiterals;

static bool s_sample = false;

Engine &Engine::self()
{
    static auto *e = new Engine;
    return *e;
}

bool Engine::live()
{
    return !s_sample;
}

void Engine::setSampleMode(bool on)
{
    s_sample = on;
}

Engine::Engine()
    : QObject(qApp)
{
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        m_quitting = true;
        if (m_proc) {
            m_proc->closeWriteChannel(); // the engine ends with its input
            if (!m_proc->waitForFinished(800))
                m_proc->kill();
        }
    });
    if (live())
        call(u"accounts"_s, {}, this, [this](const QJsonObject &r, const QString &error) { applyAccounts(error.isEmpty() ? r : QJsonObject()); });
}

Engine::~Engine() = default;

void Engine::rest()
{
    if (qEnvironmentVariableIsSet("GLASSTUBE_ENGINE_LOG"))
        qInfo("rest: process %d, %d requests open", m_proc != nullptr, int(m_requests.size()));
    if (!m_proc || !m_requests.isEmpty())
        return;
    m_proc->disconnect();
    m_proc->closeWriteChannel();
    auto *p = std::exchange(m_proc, nullptr);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    QTimer::singleShot(4000, p, &QProcess::kill);
}

void Engine::reloadAccounts(std::function<void()> done)
{
    call(u"accounts"_s, {}, this, [this, done](const QJsonObject &r, const QString &error) {
        if (error.isEmpty())
            applyAccounts(r);
        done();
    });
}

void Engine::start()
{
    if (m_proc)
        return;
    QString run = qEnvironmentVariable("GLASSTUBE_ENGINE");
    if (run.isEmpty())
        run = Files::engine();
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/glasstube/engine"_s;
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/engine"_s;
    QDir().mkpath(data);
    QDir().mkpath(cache);
    QFile::setPermissions(data, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); // holds the sign-in token
    m_proc = new QProcess(this);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, &Engine::read);
    connect(m_proc, &QProcess::readyReadStandardError, this, [this] {
        m_errors = (m_errors + m_proc->readAllStandardError()).right(4000);
        if (qEnvironmentVariableIsSet("GLASSTUBE_ENGINE_LOG"))
            qInfo().noquote() << m_errors.right(400);
    });
    const auto gone = [this] {
        if (m_quitting || !m_proc)
            return;
        const QString last = QString::fromUtf8(m_errors).trimmed().section('\n'_L1, -1).left(200);
        m_proc->deleteLater();
        m_proc = nullptr;
        ++m_crashes;
        const auto lost = std::exchange(m_requests, {});
        for (const Request &r : lost)
            if (r.done && (!r.owned || r.owner))
                r.done({}, last.isEmpty() ? tr("The SmartTube engine stopped.") : tr("The SmartTube engine stopped: %1").arg(last));
    };
    connect(m_proc, &QProcess::finished, this, gone);
    connect(m_proc, &QProcess::errorOccurred, this, [gone](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            gone();
    });
    m_proc->start(run, {data, cache});
}

int Engine::call(const QString &method, const QJsonObject &params, QObject *owner, Done done, Part part)
{
    const int id = m_next++;
    if (!live() || m_crashes > 4) {
        QTimer::singleShot(0, owner ? owner : this, [done] {
            if (done)
                done({}, live() ? tr("The SmartTube engine keeps stopping. Restart the app.") : tr("Sample mode"));
        });
        return id;
    }
    start();
    m_requests.insert(id, {owner, owner != nullptr, std::move(done), std::move(part)});
    m_proc->write(QJsonDocument(QJsonObject {{u"id"_s, id}, {u"method"_s, method}, {u"params"_s, params}}).toJson(QJsonDocument::Compact) + '\n');
    return id;
}

void Engine::cancel(int id)
{
    if (m_requests.remove(id) && m_proc)
        m_proc->write(
            QJsonDocument(QJsonObject {{u"id"_s, 0}, {u"method"_s, u"cancel"_s}, {u"params"_s, QJsonObject {{u"id"_s, id}}}}).toJson(QJsonDocument::Compact)
            + '\n');
}

int Engine::groups(const QString &method, const QJsonObject &params, QObject *owner, std::function<void(QList<FeedGroup>)> part,
                   std::function<void(QString)> done)
{
    return call(
        method, params, owner, [done](const QJsonObject &, const QString &error) { done(error); }, [part](const QJsonValue &v) { part(parseGroups(v)); });
}

void Engine::act(const QString &method, const QJsonObject &params, std::function<void(QString)> done)
{
    call(method, params, this, [done](const QJsonObject &, const QString &error) {
        if (!error.isEmpty())
            Q_EMIT Library::self().notice(error, {});
        if (done)
            done(error);
    });
}

void Engine::read()
{
    while (m_proc && m_proc->canReadLine()) {
        const QJsonObject o = QJsonDocument::fromJson(m_proc->readLine()).object();
        if (o.contains("event"_L1)) {
            const QString e = o["event"_L1].toString();
            if (e == "ready"_L1) {
                m_crashes = 0;
            } else if (e == "signInCode"_L1) {
                Q_EMIT signInCode(o["code"_L1].toString(), o["url"_L1].toString());
            } else if (e == "signInFailed"_L1) {
                Q_EMIT signInFailed(o["error"_L1].toString());
            } else if (e == "signedIn"_L1) {
                applyAccounts(o["accounts"_L1].toObject());
                Q_EMIT signInDone();
            } else if (e == "chat"_L1) {
                Q_EMIT chat(o);
            } else if (e == "chatEnded"_L1) {
                Q_EMIT chatEnded(o["key"_L1].toString(), o["error"_L1].toString());
            }
            continue;
        }
        const auto it = m_requests.constFind(o["id"_L1].toInt());
        if (it == m_requests.cend())
            continue;
        const Request r = *it; // callbacks may start requests of their own
        const bool alive = !r.owned || r.owner;
        if (o.contains("part"_L1)) {
            if (alive && r.part)
                r.part(o["part"_L1]);
            continue;
        }
        m_requests.erase(it);
        if (alive && r.done) {
            const QJsonValue v = o["result"_L1];
            r.done(v.isArray() ? QJsonObject {{u"list"_s, v}} : v.toObject(), o["error"_L1].toString());
        }
    }
}

void Engine::applyAccounts(const QJsonObject &o)
{
    m_known = true;
    m_signed = o["signed"_L1].toBool();
    m_accounts.clear();
    const auto list = o["accounts"_L1].toArray();
    for (const auto &v : list) {
        const QJsonObject a = v.toObject();
        m_accounts << Account {a["id"_L1].toInt(-1), a["name"_L1].toString(), a["email"_L1].toString(), a["image"_L1].toString(), a["selected"_L1].toBool()};
    }
    Q_EMIT accountsChanged();
}

Account Engine::current() const
{
    for (const Account &a : m_accounts)
        if (a.selected)
            return a;
    return {};
}

void Engine::startSignIn()
{
    call(u"signIn"_s, {}, this, [this](const QJsonObject &, const QString &error) {
        if (!error.isEmpty())
            Q_EMIT signInFailed(error);
    });
}

void Engine::cancelSignIn()
{
    call(u"cancelSignIn"_s, {}, nullptr, {});
}

void Engine::select(int id)
{
    call(u"selectAccount"_s, {{u"id"_s, id}}, this, [this](const QJsonObject &r, const QString &e) {
        if (e.isEmpty())
            applyAccounts(r);
    });
}

void Engine::remove(int id)
{
    call(u"removeAccount"_s, {{u"id"_s, id}}, this, [this](const QJsonObject &r, const QString &e) {
        if (e.isEmpty())
            applyAccounts(r);
    });
}

Video Engine::parseVideo(const QJsonObject &o)
{
    Video v;
    v.handle = o["h"_L1].toString();
    v.id = o["videoId"_L1].toString();
    v.title = o["title"_L1].toString();
    v.channelId = o["channelId"_L1].toString();
    v.image = o["image"_L1].toString();
    v.live = o["live"_L1].toBool();
    v.upcoming = o["upcoming"_L1].toBool();
    v.shorts = o["shorts"_L1].toBool();
    v.fresh = o["new"_L1].toBool();
    v.canDismiss = o["feedback"_L1].toBool();
    const double ms = o["durationMs"_L1].toDouble();
    v.seconds = ms > 0 ? int(ms / 1000) : 0;
    v.watched = qBound(0.0, o["watched"_L1].toDouble() / 100.0, 1.0);
    v.startSeconds = o["startSec"_L1].toInt();
    v.badge = o["badge"_L1].toString();
    const QString list = o["playlistId"_L1].toString();
    if (v.channelId.startsWith("VL"_L1)) { // a playlist, named as if it were a channel
        v.kind = Video::List;
        v.listId = v.channelId.mid(2);
        v.channelId.clear();
    } else if (v.id.isEmpty()) {
        v.kind = !v.channelId.isEmpty() && list.isEmpty() ? Video::Channel : Video::List;
        v.listId = list;
    } else if (!list.isEmpty() && ms <= 0 && !v.live && !v.upcoming && !v.shorts) { // a mix: its first video plus the list
        v.kind = Video::List;
        v.listId = list;
    }
    // "Channel • @handle • 12k views • 2 days ago": the engine gives one line; take it apart.
    static const QRegularExpression dot(u"\\s*[•·]\\s*"_s);
    QStringList info = o["info"_L1].toString().split(dot, Qt::SkipEmptyParts);
    QString author = o["author"_L1].toString().split(dot, Qt::SkipEmptyParts).value(0);
    if ((author.isEmpty() || (info.size() > 2 && !info.contains(author))) && info.size() > 1) // "Subtitles" and such are not who made it
        author = info.first();
    for (const QString &s : std::as_const(info))
        if (s.startsWith('@'_L1))
            v.handleName = s;
    info.removeIf([&](const QString &s) { return s == author || s.startsWith('@'_L1); });
    v.channel = author;
    if (v.kind == Video::Channel)
        Thumbnails::self().rememberChannel(v.channelId, v.image);
    if (v.kind == Video::Video_) {
        v.views = info.value(0);
        v.age = info.mid(1).join(u" · "_s);
    } else {
        v.views = v.kind == Video::List && !v.badge.isEmpty() ? (v.listId.startsWith("RD"_L1) ? v.badge : QObject::tr("Playlist · %1").arg(v.badge))
                                                              : info.join(u" · "_s);
    }
    return v;
}

/// Advertisements for YouTube's own subscriptions, and cards that lead nowhere ("Get it now").
static bool promotion(const Video &v, const QJsonObject &o)
{
    if (v.id.isEmpty() && v.channelId.isEmpty() && v.listId.isEmpty() && o["reloadKey"_L1].toString().isEmpty())
        return true;
    static const QRegularExpression words(u"\\b(with|on|get|try) (YouTube )?(Music )?Premium\\b|\\bYouTube (Music )?Premium\\b"_s,
                                          QRegularExpression::CaseInsensitiveOption);
    static const QStringList own {u"YouTube Presents"_s, u"YouTube"_s, u"YouTube Originals"_s, u"YouTube Music"_s, u"YouTube Movies"_s, u"YouTube TV"_s};
    return v.channel == "YouTube Presents"_L1 || (own.contains(v.channel) && v.title.contains(words)) || v.badge.contains("Premium"_L1, Qt::CaseInsensitive);
}

QList<FeedGroup> Engine::parseGroups(const QJsonValue &v)
{
    QList<FeedGroup> out;
    const auto list = v.toArray();
    for (const auto &gv : list) {
        const QJsonObject g = gv.toObject();
        FeedGroup f {g["h"_L1].toString(), g["title"_L1].toString(), g["channelId"_L1].toString(), g["more"_L1].toBool(), {}};
        const auto items = g["items"_L1].toArray();
        qsizetype promoted = 0;
        for (const auto &i : items) {
            const Video x = parseVideo(i.toObject());
            if (promotion(x, i.toObject()))
                ++promoted;
            else if (!x.title.isEmpty())
                f.items << x;
        }
        if (f.title.contains("YouTube Premium"_L1, Qt::CaseInsensitive) || (promoted && f.items.isEmpty()))
            continue;
        out << f;
    }
    return out;
}

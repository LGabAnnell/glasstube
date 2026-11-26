// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notifications/Notifier.h"

#include "desktop/Desktop.h"
#include "library/Library.h"
#include "model/Duration.h"
#include "settings/Settings.h"
#include "youtube/Engine.h"
#include "youtube/Recommender.h"
#include "youtube/YouTube.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <memory>
using namespace Qt::StringLiterals;

static const QString unitName = u"glasstube-notify.service"_s;

NotifyOptions NotifyOptions::load()
{
    const auto s = appSettings();
    NotifyOptions o;
    o.videos = s.value("notify/videos", true).toBool();
    o.live = s.value("notify/live", true).toBool();
    o.premieres = s.value("notify/premieres", false).toBool();
    o.shorts = s.value("notify/shorts", false).toBool();
    o.bell = s.value("notify/bell", true).toBool();
    o.minutes = qBound(5, s.value("notify/minutes", 10).toInt(), 240);
    o.muted = s.value("notify/muted").toStringList();
    o.quiet = s.value("notify/quiet", false).toBool();
    o.quietFrom = QTime::fromString(s.value("notify/quietFrom", u"23:00"_s).toString(), u"HH:mm"_s);
    o.quietTo = QTime::fromString(s.value("notify/quietTo", u"07:00"_s).toString(), u"HH:mm"_s);
    return o;
}

void NotifyOptions::save() const
{
    auto s = appSettings();
    s.setValue("notify/videos", videos);
    s.setValue("notify/live", live);
    s.setValue("notify/premieres", premieres);
    s.setValue("notify/shorts", shorts);
    s.setValue("notify/bell", bell);
    s.setValue("notify/minutes", minutes);
    s.setValue("notify/muted", muted);
    s.setValue("notify/quiet", quiet);
    s.setValue("notify/quietFrom", quietFrom.toString(u"HH:mm"_s));
    s.setValue("notify/quietTo", quietTo.toString(u"HH:mm"_s));
}

bool NotifyOptions::quietAt(const QTime &t) const
{
    if (!quiet || !quietFrom.isValid() || !quietTo.isValid())
        return false;
    return quietFrom <= quietTo ? t >= quietFrom && t < quietTo : t >= quietFrom || t < quietTo;
}

// ---------------------------------------------------------------- the service

std::function<bool(const QStringList &)> Notifier::systemctl = [](const QStringList &args) {
    QProcess p;
    p.start(u"systemctl"_s, QStringList {u"--user"_s} + args);
    return p.waitForFinished(8000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
};

QString Notifier::unitPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/systemd/user/"_s + unitName;
}

QString Notifier::unitText(const QString &program)
{
    return u"# Written by GlassTube when notifications are turned on; removed when they are turned off.\n"
           "[Unit]\nDescription=GlassTube notifications\nAfter=graphical-session.target\nPartOf=graphical-session.target\n\n"
           "[Service]\nExecStart=\"%1\" --background\nEnvironment=QT_QPA_PLATFORM=offscreen\nRestart=on-failure\nRestartSec=60\nNice=10\nMemoryHigh=600M\n\n"
           "[Install]\nWantedBy=graphical-session.target\n"_s.arg(program);
}

bool Notifier::enabled()
{
    return appSettings().value("notify/on", false).toBool();
}

QString Notifier::setEnabled(bool on)
{
    if (on) {
        QDir().mkpath(QFileInfo(unitPath()).path());
        QSaveFile f(unitPath());
        if (!f.open(QIODevice::WriteOnly) || f.write(unitText(QCoreApplication::applicationFilePath()).toUtf8()) < 0 || !f.commit())
            return tr("The service file could not be written: %1").arg(f.errorString());
        Desktop::installEntry(); // notifications name the app they come from
        if (!systemctl({u"daemon-reload"_s}) || !systemctl({u"enable"_s, u"--now"_s, unitName})) {
            QFile::remove(unitPath());
            systemctl({u"daemon-reload"_s});
            return tr("systemd did not start the service.");
        }
    } else {
        systemctl({u"disable"_s, u"--now"_s, unitName});
        QFile::remove(unitPath());
        systemctl({u"daemon-reload"_s});
    }
    appSettings().setValue("notify/on", on);
    if (on)
        self().startInApp();
    else
        self().m_timer->stop();
    return {};
}

// ---------------------------------------------------------------- looking

Notifier &Notifier::self()
{
    static auto *n = new Notifier;
    return *n;
}

Notifier::Notifier()
    : QObject(qApp)
    , m_timer(new QTimer(this))
{
    load();
    connect(m_timer, &QTimer::timeout, this, [this] {
        m_timer->setInterval(NotifyOptions::load().minutes * 60000);
        check();
    });
    auto bus = QDBusConnection::sessionBus();
    const QString s = u"org.freedesktop.Notifications"_s, p = u"/org/freedesktop/Notifications"_s;
    bus.connect(s, p, s, u"ActionInvoked"_s, this, SLOT(invoked(uint, QString)));
    bus.connect(s, p, s, u"ActivationToken"_s, this, SLOT(token(uint, QString)));
    bus.connect(s, p, s, u"NotificationClosed"_s, this, SLOT(closed(uint, uint)));
}

static QString statePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/glasstube/notifier.json"_s;
}

void Notifier::load()
{
    QFile f(statePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_order.clear();
    for (const auto &x : o["seen"_L1].toArray())
        m_order << x.toString();
    m_seen = QSet<QString>(m_order.begin(), m_order.end());
    m_first = !o["ready"_L1].toBool();
}

void Notifier::store()
{
    for (const QString &s : std::as_const(m_seen))
        if (!m_order.contains(s))
            m_order << s;
    while (m_order.size() > 1500)
        m_seen.remove(m_order.takeFirst());
    QDir().mkpath(QFileInfo(statePath()).path());
    QSaveFile f(statePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        f.write(QJsonDocument(QJsonObject {{u"ready"_s, !m_first}, {u"seen"_s, QJsonArray::fromStringList(m_order)}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void Notifier::startInApp()
{
    m_background = false;
    if (!enabled() || !Engine::live())
        return;
    m_timer->start(90000); // the first look once the app is under way
}

void Notifier::startInBackground()
{
    m_background = true;
    m_timer->start(20000);
}

void Notifier::check(std::function<void(int, QString)> done)
{
    if (m_checking) {
        if (done)
            done(0, tr("Already looking."));
        return;
    }
    if (m_background && Desktop::appRunning()) { // it looks itself, with an engine that is already up
        if (done)
            done(0, {});
        return;
    }
    if (m_background)
        load(); // the app may have told about some meanwhile
    m_checking = true;
    auto feed = std::make_shared<QList<Video>>(), bell = std::make_shared<QList<Video>>();
    auto left = std::make_shared<int>(2);
    auto failed = std::make_shared<QString>();
    const auto finish = [this, feed, bell, left, failed, done] {
        if (--*left)
            return;
        int told = 0;
        if (!feed->isEmpty() || !bell->isEmpty()) {
            const auto o = NotifyOptions::load();
            const auto list = news(*feed, *bell, m_seen, o, m_first);
            m_first = false;
            store();
            if (!o.quietAt(QTime::currentTime())) {
                for (const News &n : list.mid(0, 5))
                    tell(n);
                told = int(list.size());
                if (list.size() > 5)
                    tell({News::Bell, [&] {
                              Video v;
                              v.title = tr("And %1 more from your channels").arg(list.size() - 5);
                              return v;
                          }()});
            }
        }
        m_checking = false;
        if (m_background)
            Engine::self().rest(); // nothing stays in memory until the next look
        Q_EMIT checked();
        if (done)
            done(told, *failed);
    };
    const auto look = [this, feed, bell, failed, finish] {
        if (!Engine::self().signedIn()) {
            *failed = tr("Sign in to YouTube to be notified about your channels.");
            finish();
            finish();
            return;
        }
        const auto take = [this, failed, finish](const QString &name, std::shared_ptr<QList<Video>> to) {
            Engine::self().groups(
                u"section"_s, {{u"name"_s, name}}, this,
                [to](const QList<FeedGroup> &g) {
                    for (const FeedGroup &x : g)
                        *to += x.items;
                },
                [failed, finish](const QString &error) {
                    if (!error.isEmpty() && error != "Nothing here."_L1)
                        *failed = error;
                    finish();
                });
        };
        take(u"subscriptions"_s, feed);
        take(u"notifications"_s, bell);
    };
    if (Engine::self().known() && m_background) { // someone may have signed in or out since
        Engine::self().reloadAccounts(look);
    } else if (Engine::self().known()) {
        look();
    } else { // it reads them when it starts; asking twice at once makes it wait for itself
        connect(&Engine::self(), &Engine::accountsChanged, this, look, Qt::SingleShotConnection);
        Engine::self().start();
    }
}

QList<Notifier::News> Notifier::news(const QList<Video> &feed, const QList<Video> &bell, QSet<QString> &seen, const NotifyOptions &o, bool first)
{
    QList<News> out;
    const auto fresh = [&](const QString &key) {
        if (seen.contains(key))
            return false;
        seen.insert(key);
        return !first; // the first look only learns what is there already
    };
    for (const Video &v : feed) {
        if (v.kind != Video::Video_ || v.id.isEmpty())
            continue;
        const double days = Recommender::ageDays(v.age.isEmpty() ? v.views : v.age);
        const News::Kind kind = v.live ? News::Live : v.upcoming ? News::Premiere : v.shorts ? News::Short : News::NewVideo;
        // A premiere that goes live, or a stream that is announced first, is news twice.
        const QString key = (kind == News::Live ? u"live:"_s : kind == News::Premiere ? u"soon:"_s : QString()) + v.id;
        const bool isNew = fresh(key);
        if (kind == News::Live)
            seen.insert(v.id); // its recording is not another new video
        if (!isNew || (kind != News::Live && kind != News::Premiere && days > 3) || o.muted.contains(v.channel))
            continue;
        if ((kind == News::NewVideo && o.videos) || (kind == News::Live && o.live) || (kind == News::Premiere && o.premieres)
            || (kind == News::Short && o.shorts))
            out << News {kind, v};
    }
    for (const Video &v : bell) {
        if (v.title.isEmpty() && v.id.isEmpty())
            continue;
        const bool isNew = fresh(u"bell:"_s + (v.id.isEmpty() ? v.title : v.id + v.title));
        if (isNew && o.bell && !seen.contains(v.id + u"#told"_s)
            && std::none_of(out.begin(), out.end(), [&](const News &n) { return n.video.id == v.id && !v.id.isEmpty(); }) && !(seen.contains(v.id) && o.videos))
            out << News {News::Bell, v};
    }
    return out;
}

// ---------------------------------------------------------------- telling

QString Notifier::headline(const News &n)
{
    switch (n.kind) {
    case News::Live:
        return tr("%1 is live").arg(n.video.channel);
    case News::Premiere:
        return tr("%1 announced a premiere").arg(n.video.channel);
    case News::Short:
        return tr("New Short from %1").arg(n.video.channel);
    case News::NewVideo:
        return n.video.channel.isEmpty() ? tr("New video") : n.video.channel;
    case News::Bell:
        return n.video.channel.isEmpty() ? u"YouTube"_s : n.video.channel;
    }
    return {};
}

QString Notifier::body(const News &n)
{
    QString t = n.video.title.toHtmlEscaped();
    if (n.video.seconds > 0 && n.kind == News::NewVideo)
        t += u" · "_s + Duration::clock(n.video.seconds);
    return t;
}

void Notifier::tell(const News &n)
{
    const QString url = !n.video.image.isEmpty() && n.video.image.startsWith("https://"_L1) ? n.video.image
        : YouTube::isReal(n.video.id)                                                       ? u"https://i.ytimg.com/vi/%1/mqdefault.jpg"_s.arg(n.video.id)
                                                                                            : QString();
    if (url.isEmpty()) {
        show(n, {});
        return;
    }
    static auto *net = new QNetworkAccessManager(this);
    QNetworkRequest q {QUrl(url)};
    q.setTransferTimeout(8000);
    auto *r = net->get(q);
    connect(r, &QNetworkReply::finished, this, [this, r, n] {
        r->deleteLater();
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/glasstube/notify"_s;
        QDir().mkpath(dir);
        const auto old = QDir(dir).entryInfoList(QDir::Files, QDir::Time);
        for (qsizetype i = 40; i < old.size(); ++i)
            QFile::remove(old[i].filePath());
        const QString path = dir + '/'_L1 + (n.video.id.isEmpty() ? u"x"_s : n.video.id) + u".jpg"_s;
        QFile f(path);
        const QByteArray data = r->readAll();
        const bool ok = r->error() == QNetworkReply::NoError && !data.isEmpty() && f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
        f.close();
        show(n, ok ? path : QString());
    });
}

void Notifier::show(const News &n, const QString &picture)
{
    QVariantMap hints {{u"desktop-entry"_s, u"glasstube"_s}, {u"category"_s, u"x-gnome.video"_s}};
    if (!picture.isEmpty())
        hints[u"image-path"_s] = picture;
    QStringList actions {u"default"_s, tr("Watch")};
    if (YouTube::isReal(n.video.id))
        actions << u"later"_s << tr("Watch later");
    auto m = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s,
                                            u"Notify"_s);
    m << u"GlassTube"_s << 0u << u"multimedia-video-player"_s << headline(n) << body(n) << actions << hints << -1;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, v = n.video](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<uint> r = *w;
        if (!r.isError())
            m_shown[r.value()] = v;
        w->deleteLater();
    });
}

void Notifier::token(uint id, const QString &t)
{
    m_tokens[id] = t;
}

void Notifier::closed(uint id, uint)
{
    QTimer::singleShot(2000, this, [this, id] { // an action is reported before or after, depending on the desktop
        m_shown.remove(id);
        m_tokens.remove(id);
    });
}

void Notifier::invoked(uint id, const QString &action)
{
    const auto it = m_shown.constFind(id);
    if (it == m_shown.cend())
        return; // another program's
    const Video v = *it;
    if (action == "later"_L1) {
        Library::self().setInPlaylist(Library::self().playlists().isEmpty() ? tr("Watch later") : Library::self().playlists().first().name, v, true);
    } else {
        Desktop::openInApp(YouTube::isReal(v.id) ? YouTube::url(v.id) : QString(), m_tokens.value(id));
    }
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>

#include <functional>
class QProcess;

/// A titled group of videos as the engine returns it, with the key for loading more.
struct FeedGroup
{
    QString handle, title, channelId;
    bool more = false;
    QList<Video> items;
};

/// A signed-in account: its name and picture.
struct Account
{
    int id = -1;
    QString name, email, image;
    bool selected = false;
};

/// SmartTube's MediaServiceCore in a helper process; see engine/.
class Engine : public QObject
{
    Q_OBJECT
public:
    void start();
    /// Ends the process until it is needed again.
    void rest();
    void reloadAccounts(std::function<void()> done);
    static Engine &self();
    /// False in sample mode (tests, --sample), where pages use made-up content.
    static bool live();
    static void setSampleMode(bool on);

    using Part = std::function<void(const QJsonValue &)>;
    using Done = std::function<void(const QJsonObject &result, const QString &error)>;
    /// Callbacks run on the GUI thread and only while `owner` lives. Returns the request id.
    int call(const QString &method, const QJsonObject &params, QObject *owner, Done done, Part part = {});
    /// Like call(), with lists of videos.
    int groups(const QString &method, const QJsonObject &params, QObject *owner, std::function<void(QList<FeedGroup>)> part,
               std::function<void(QString error)> done);
    /// For actions whose result does not matter; failures become a notice.
    void act(const QString &method, const QJsonObject &params, std::function<void(QString error)> done = {});
    void cancel(int id);

    bool known() const { return m_known; } // accounts have been read
    bool signedIn() const { return m_signed; }
    const QList<Account> &accounts() const { return m_accounts; }
    Account current() const;
    void startSignIn();
    void cancelSignIn();
    void select(int id); // -1 browses signed out
    void remove(int id);

    static QList<FeedGroup> parseGroups(const QJsonValue &v);
    static Video parseVideo(const QJsonObject &o);

Q_SIGNALS:
    void accountsChanged();
    void signInCode(const QString &code, const QString &url);
    void signInFailed(const QString &error);
    void signInDone();
    void chat(const QJsonObject &message);
    void chatEnded(const QString &key, const QString &error);

private:
    Engine();
    ~Engine() override;

    void read();
    void applyAccounts(const QJsonObject &o);
    struct Request
    {
        QPointer<QObject> owner;
        bool owned;
        Done done;
        Part part;
    };
    QProcess *m_proc = nullptr;
    QHash<int, Request> m_requests;
    QList<Account> m_accounts;
    int m_next = 1, m_crashes = 0;
    bool m_known = false, m_signed = false, m_quitting = false;
    QByteArray m_errors;
};

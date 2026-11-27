// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "library/Profiles.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
using namespace Qt::StringLiterals;

namespace {

const char *defaultId = "default";

QString folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/glasstube"_s;
}

}

Profiles &Profiles::self()
{
    static auto *p = new Profiles;
    return *p;
}

Profiles::Profiles()
{
    load();
}

bool Profiles::exists(const QString &id) const
{
    return std::any_of(m_profiles.cbegin(), m_profiles.cend(), [&](const Profile &p) { return p.id == id; });
}

Profile Profiles::active() const
{
    for (const Profile &p : m_profiles)
        if (p.id == m_active)
            return p;
    return m_profiles.first();
}

QString Profiles::filePath(const QString &id) const
{
    return id == QLatin1String(defaultId) ? folder() + u"/library.json"_s : folder() + u"/library-%1.json"_s.arg(id);
}

QString Profiles::create(const QString &name)
{
    QString base = name.trimmed().isEmpty() ? u"Profile"_s : name.trimmed();
    QString unique = base;
    for (int n = 2; std::any_of(m_profiles.cbegin(), m_profiles.cend(), [&](const Profile &p) { return p.name == unique; }); ++n)
        unique = u"%1 %2"_s.arg(base).arg(n);
    const QString id = QUuid::createUuid().toString(QUuid::Id128).left(12);
    m_profiles << Profile {id, unique};
    save();
    Q_EMIT changed();
    return id;
}

bool Profiles::rename(const QString &id, const QString &name)
{
    const QString clean = name.trimmed();
    for (Profile &p : m_profiles)
        if (p.id == id && !clean.isEmpty()) {
            p.name = clean;
            save();
            Q_EMIT changed();
            return true;
        }
    return false;
}

bool Profiles::canRemove(const QString &id) const
{
    return exists(id) && id != QLatin1String(defaultId) && id != active().id;
}

bool Profiles::remove(const QString &id)
{
    if (!canRemove(id))
        return false;
    for (qsizetype i = 0; i < m_profiles.size(); ++i)
        if (m_profiles[i].id == id) {
            QFile::remove(filePath(id));
            m_profiles.removeAt(i);
            save();
            Q_EMIT changed();
            return true;
        }
    return false;
}

void Profiles::setActive(const QString &id)
{
    m_active = id;
    save();
    Q_EMIT changed();
}

void Profiles::load()
{
    QFile f(folder() + u"/profiles.json"_s);
    const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    for (const auto &v : o["profiles"_L1].toArray())
        if (!v.toObject()["id"_L1].toString().isEmpty())
            m_profiles << Profile {v.toObject()["id"_L1].toString(), v.toObject()["name"_L1].toString()};
    if (m_profiles.isEmpty() || m_profiles.first().id != QLatin1String(defaultId))
        m_profiles.prepend(Profile {defaultId, QObject::tr("Default")});
    m_active = o["active"_L1].toString();
}

void Profiles::save() const
{
    QJsonArray list;
    for (const Profile &p : m_profiles)
        list << QJsonObject {{u"id"_s, p.id}, {u"name"_s, p.name}};
    QDir().mkpath(folder());
    QSaveFile f(folder() + u"/profiles.json"_s);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject {{u"active"_s, active().id}, {u"profiles"_s, list}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

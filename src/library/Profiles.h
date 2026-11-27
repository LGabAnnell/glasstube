// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QList>
#include <QObject>
#include <QString>

/// A local profile: its own history, playlists, subscriptions, queue and progress. Not a Google account.
struct Profile
{
    QString id, name;
};

/// The local profiles and which one is in use. Each one keeps its data in its own file; the first one keeps
/// library.json, so what was collected before profiles existed is the default profile's.
class Profiles : public QObject
{
    Q_OBJECT
public:
    static Profiles &self();

    QList<Profile> all() const { return m_profiles; }
    bool exists(const QString &id) const;
    Profile active() const;
    QString filePath(const QString &id) const;
    /// Makes a profile with this name (a name that is taken gets a number). Returns its id.
    QString create(const QString &name);
    /// Returns false for an empty name or an unknown id.
    bool rename(const QString &id, const QString &name);
    /// The default profile and the one in use cannot be removed.
    bool canRemove(const QString &id) const;
    /// Deletes the profile and its file (its history, playlists and subscriptions). Downloaded videos stay.
    bool remove(const QString &id);
    /// Only switches the record; Library moves its data across (see Library::useProfile).
    void setActive(const QString &id);

Q_SIGNALS:
    void changed();

private:
    Profiles();
    void load();
    void save() const;
    QList<Profile> m_profiles;
    QString m_active;
};

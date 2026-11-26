// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QColor>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

/// A part of a video that SponsorBlock users marked: a sponsor, an intro, a highlight, ...
struct Segment
{
    QString id, category, action; // skip, mute, poi
    double start, end;
};

/// SponsorBlock categories and what to do with each; kept in the settings file.
namespace SponsorBlock
{
enum Action { Off, Mark, Ask, Skip };
/// A kind of part (sponsor, intro, ...), its color on the seek bar, and what is done with it unless the user chose otherwise.
struct Category
{
    QString id, name;
    QColor color;
    Action normal;
};
const QList<Category> &categories();
const Category &category(const QString &id);
Action action(const QString &id);
void setAction(const QString &id, Action a);
bool enabled();
void setEnabled(bool on);
/// The parts marked on a video. Only the first characters of the id's hash are sent.
void segments(const QString &videoId, QObject *owner, std::function<void(QList<Segment>)> done);
}

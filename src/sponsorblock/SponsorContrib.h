// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sponsorblock/SponsorBlock.h"
#include "youtube/YouTube.h"

#include <QJsonObject>
#include <QObject>

#include <functional>

/// Giving back to SponsorBlock: new segments, votes, a name. Every call is something the user did.
namespace SponsorContrib
{
/// A segment being made, before it is sent.
struct Draft
{
    QString category = QStringLiteral("sponsor");
    QString action = QStringLiteral("skip"); // skip, mute, poi
    double start = 0, end = -1; // end < 0: not marked yet
};

QString server(); // https://sponsor.ajay.app, or GLASSTUBE_SPONSORBLOCK for tests
/// The private id this computer submits with, made once. Never shown to anyone but the user.
QString privateId();
bool setPrivateId(const QString &id); // false if it is too short to be accepted
/// What SponsorBlock shows instead: the private id hashed with SHA-256 5000 times.
QString publicId(const QString &privateId);

/// Pure: why this draft cannot be sent as it is, or nothing.
QString problem(const Draft &d, double duration);
/// Categories that can be submitted, and the actions each allows.
QStringList submittable();
QStringList actions(const QString &category);

/// Pure: the JSON body of a submission.
QJsonObject body(const QString &videoId, double duration, const QList<Draft> &drafts);
void submit(const QString &videoId, double duration, const QList<Draft> &drafts, QObject *owner,
            std::function<void(const QList<Segment> &made, const QString &error)> done);

enum Vote { Down = 0, Up = 1, Undo = 20 };
void vote(const QString &uuid, Vote v, QObject *owner, std::function<void(const QString &error)> done);
void changeCategory(const QString &uuid, const QString &category, QObject *owner, std::function<void(const QString &error)> done);
/// How this computer voted on a segment: 1 up, -1 down, 0 not.
int myVote(const QString &uuid);
bool isMine(const QString &uuid); // submitted from here

void setUsername(const QString &name, QObject *owner, std::function<void(const QString &error)> done);
/// segmentCount, viewCount, minutesSaved, userName, reputation, …
void stats(QObject *owner, std::function<void(const QJsonObject &o, const QString &error)> done);

/// Pure: what an answer means, in words.
QString explain(int status, const QByteArray &body);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sponsorblock/SponsorBlock.h"
#include "youtube/YouTube.h"

#include <QElapsedTimer>
#include <QObject>
class PlayerOverlay;
class VideoSurface;

/// Applies SponsorBlock segments while a video plays.
class SponsorSkipper : public QObject
{
    Q_OBJECT
public:
    SponsorSkipper(VideoSurface *video, PlayerOverlay *overlay);
    void setVideo(const QString &id);
    void setSegments(const QList<Segment> &s);
    const QList<Segment> &segments() const { return m_segments; }
    void settingsChanged();
    /// Parts just submitted from here: in effect at once.
    void add(const QList<Segment> &s);
    /// Parts being marked, shown but never skipped.
    void setDrafts(const QList<Segment> &d);

Q_SIGNALS:
    void segmentsChanged();

private:
    void tick();
    VideoSurface *m_video;
    PlayerOverlay *m_overlay;
    QString m_id, m_asking, m_muting;
    QList<Segment> m_segments, m_drafts;
    QSet<QString> m_done, m_undone;
    QElapsedTimer m_since;
    bool m_highlightOffered = false;
};

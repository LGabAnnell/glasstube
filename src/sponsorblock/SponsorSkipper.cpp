// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "sponsorblock/SponsorSkipper.h"

#include "media/VideoSurface.h"
#include "model/Duration.h"
#include "player/PlayerOverlay.h"
#include "sponsorblock/SponsorBlock.h"
using namespace Qt::StringLiterals;

SponsorSkipper::SponsorSkipper(VideoSurface *video, PlayerOverlay *overlay)
    : QObject(video)
    , m_video(video)
    , m_overlay(overlay)
{
    connect(video, &VideoSurface::positionChanged, this, &SponsorSkipper::tick);
}

void SponsorSkipper::setVideo(const QString &id)
{
    m_id = id;
    setSegments({});
    if (!SponsorBlock::enabled())
        return;
    if (!YouTube::isReal(id)) {
        setSegments({{u"a"_s, u"sponsor"_s, u"skip"_s, 26, 36},
                     {u"b"_s, u"interaction"_s, u"skip"_s, 60, 66},
                     {u"c"_s, u"poi_highlight"_s, u"poi"_s, 78, 78},
                     {u"d"_s, u"outro"_s, u"skip"_s, 112, 119}});
        return;
    }
    SponsorBlock::segments(id, this, [this, id](const QList<Segment> &s) {
        if (id == m_id)
            setSegments(s);
    });
}

void SponsorSkipper::setSegments(const QList<Segment> &s)
{
    if (!m_muting.isEmpty())
        m_video->setMuted(false);
    m_segments = s;
    m_done.clear();
    m_undone.clear();
    m_asking.clear();
    m_muting.clear();
    m_highlightOffered = false;
    m_overlay->hideOffer();
    settingsChanged();
    Q_EMIT segmentsChanged();
}

void SponsorSkipper::add(const QList<Segment> &s)
{
    for (const Segment &x : s) {
        m_segments << x;
        m_done.insert(x.id); // it was just watched
    }
    std::sort(m_segments.begin(), m_segments.end(), [](const Segment &a, const Segment &b) { return a.start < b.start; });
    settingsChanged();
    Q_EMIT segmentsChanged();
}

void SponsorSkipper::setDrafts(const QList<Segment> &d)
{
    if (d.isEmpty() && m_drafts.isEmpty())
        return;
    m_drafts = d;
    settingsChanged();
}

void SponsorSkipper::settingsChanged()
{
    QList<Segment> shown;
    if (SponsorBlock::enabled())
        for (const Segment &s : std::as_const(m_segments))
            if (SponsorBlock::action(s.category) != SponsorBlock::Off)
                shown << s;
    m_overlay->setSegments(shown + m_drafts);
}

void SponsorSkipper::tick()
{
    if (m_segments.isEmpty() || !SponsorBlock::enabled() || m_overlay->scrubbing())
        return;
    const double pos = m_video->position();
    QString asking, muting;
    for (const Segment &s : std::as_const(m_segments)) {
        const auto act = SponsorBlock::action(s.category);
        if (act <= SponsorBlock::Mark)
            continue;
        const QString name = SponsorBlock::category(s.category).name;
        if (s.action == "poi"_L1) {
            if (!m_highlightOffered && pos < qMin(10.0, s.start - 2)) {
                m_highlightOffered = true;
                m_overlay->offer(tr("Jump to highlight (%1)").arg(Duration::clock(s.start)), 8000, [this, t = s.start] { m_video->seek(t); });
            }
            continue;
        }
        const bool inside = pos >= s.start && pos < s.end - 0.3;
        if (s.action == "mute"_L1) {
            if (inside)
                muting = s.id;
            continue;
        }
        if (!inside) {
            // Played again from before it: skip again, unless the skip was undone.
            if (pos < s.start - 0.5 && m_since.isValid() && m_since.elapsed() > 2000)
                m_done.remove(s.id);
            continue;
        }
        if (m_undone.contains(s.id))
            continue;
        if (act == SponsorBlock::Skip && !m_done.contains(s.id)) {
            m_done.insert(s.id);
            m_since.start();
            m_video->seek(s.end);
            m_overlay->offer(tr("Skipped: %1 · Undo").arg(name), 5000, [this, s] {
                m_undone.insert(s.id);
                m_video->seek(s.start);
            });
            return;
        }
        if (act == SponsorBlock::Ask) {
            asking = s.id;
            if (m_asking != s.id)
                m_overlay->offer(tr("Skip: %1").arg(name), 0, [this, s] {
                    m_undone.insert(s.id); // do not ask again
                    m_video->seek(s.end);
                });
        }
    }
    if (asking.isEmpty() && !m_asking.isEmpty())
        m_overlay->hideOffer();
    m_asking = asking;
    if (muting.isEmpty() != m_muting.isEmpty())
        m_video->setMuted(!muting.isEmpty());
    m_muting = muting;
}

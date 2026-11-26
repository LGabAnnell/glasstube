// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "captions/TimedText.h"
#include "youtube/YouTube.h"

#include <QColor>
#include <QFont>
#include <QPainter>

/// How captions look; kept in the settings file.
struct CaptionStyle
{
    enum Back { Glass, Box, Outline, YouTube };
    Back back = Glass;
    double scale = 1; // of a size that follows the video's height
    bool authored = true; // videos with captions of their own design show them as designed
    bool words = true; // light up word by word where the timing is known
    bool bold = true;
    QColor color = Qt::white;
    QPointF place {0.5, 0.94}; // center and bottom, as parts of the picture

    static CaptionStyle load();
    void save() const;
};

/// Captions, drawn by us: rounded glass, rolling lines, words lighting up as they are said.
class Captions
{
public:
    void setCues(const QList<Cue> &cues);
    void setTimed(const TimedText &t);
    const TimedText &timed() const { return m_timed; }
    CaptionOverrides &overrides() { return m_overrides; }
    void overridesChanged();
    /// As YouTube draws them, rather than in our look.
    bool asYouTube() const;
    bool empty() const { return m_cues.isEmpty(); }
    CaptionStyle &style() { return m_style; }
    /// Draws for `time` inside `picture`; `floor` is the lowest they may reach. Returns where.
    QRectF paint(QPainter *p, const QRectF &picture, double floor, double time);
    /// Changes only now and then, so the player knows when to redraw.
    int key(double time) const;
    QString textAt(double time) const;

private:
    QList<int> showing(double time) const;
    QRectF paintAsYouTube(QPainter *p, const QRectF &picture, double floor, double time);
    QRectF paintOwnLook(QPainter *p, const QRectF &picture, double floor, double time);
    TimedText m_timed;
    CaptionOverrides m_overrides = CaptionOverrides::load();
    QPixmap m_cache;
    QString m_cacheKey;
    QRectF m_cacheBox;
    int m_revision = 0;
    QList<Cue> m_cues;
    CaptionStyle m_style = CaptionStyle::load();
    bool m_rolling = false;
};

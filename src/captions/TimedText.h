// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "youtube/YouTube.h"

#include <QColor>
#include <QFont>
#include <QPainter>

/// What the person set in the caption options; unset means: as the video has it.
/// The same choices youtube.com offers.
struct CaptionOverrides
{
    int font = 0; // 0: as the video has it, else YouTube's 1..7
    double size = 1; // 0.5 .. 4
    QColor ink, back, window; // invalid: as the video has it
    double inkAlpha = -1, backAlpha = -1, windowAlpha = -1; // -1: as the video has it
    int edge = -1; // 0 none, 1 hard shadow, 2 raised, 3 outline, 4 soft shadow
    bool any() const;
    static CaptionOverrides load();
    void save() const;
};

/// YouTube's own caption format (timedtext 3, "srv3"): colors, fonts, places, edges, ruby, karaoke, vertical text.
class TimedText
{
public:
    struct Pen
    {
        int size = 100, font = 0, edge = 0, offset = 1, ruby = 0, emphasis = 0;
        bool bold = false, italic = false, underline = false, packed = false;
        QColor ink {255, 255, 255}, back {8, 8, 8, 191}, edgeInk {34, 34, 34};
        bool edgeSet = false;
    };
    struct Style
    {
        int justify = 2, print = 0, scroll = 0, mode = 0;
        QColor fill {8, 8, 8, 0};
    };
    struct Place
    {
        int anchor = 7;
        double x = 50, y = 100;
        int rows = 0, cols = 0;
        bool given = false;
    };
    struct Run
    {
        QString text;
        int pen = 0;
        double at = 0;
    };
    struct Para
    {
        double start = 0, end = 0;
        int style = -1, place = -1;
        QString window;
        bool append = false;
        QList<Run> runs;
    };

    static TimedText parse(const QByteArray &xml);
    bool empty() const { return m_paras.isEmpty(); }
    /// Has looks of its own (colors, places, effects) that plain captions do not.
    bool styled() const { return m_styled; }
    /// Comes a few words at a time, as automatic captions do.
    bool rolling() const { return m_rolling; }
    /// Plain lines with their times, for transcripts.
    QList<Cue> cues() const;

    QList<int> showing(double t) const;
    /// Changes when what is shown changes.
    int key(double t) const;
    /// Draws into `picture` as YouTube does. `floor`: the player's controls begin here. Returns where.
    QRectF paint(QPainter *p, const QRectF &picture, double floor, double t, const CaptionOverrides &o, const QPointF &moved = {}) const;

private:
    QRectF paintWindow(QPainter *p, const QRectF &pic, double floor, double t, const QList<const Para *> &paras, const CaptionOverrides &o,
                       const QPointF &moved) const;
    friend class Srv3Reader;
    std::pair<Style, Place> windowLook(const Para &head) const;
    bool pensHaveLooks(const QSet<int> &usedPens) const;
    void judgeLooks(const QSet<int> &usedPens);
    Pen pen(int i) const { return m_pens.value(i); }
    QHash<int, Pen> m_pens;
    QHash<int, Style> m_styles;
    QHash<int, Place> m_places;
    QHash<QString, QPair<int, int>> m_windows; // id -> place, style
    QList<Para> m_paras;
    bool m_styled = false, m_rolling = false;
    double m_longest = 0;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sponsorblock/SponsorBlock.h"
#include "theme/Spring.h"
#include "youtube/YouTube.h"

#include <QWidget>

/// Seek bar with chapter gaps, buffered range and hover position.
class SeekBar : public QWidget
{
    Q_OBJECT
public:
    SeekBar(const qreal *fade, QWidget *parent);
    void setTimes(double position, double duration, double buffered);
    void setChapters(const QList<Chapter> &c)
    {
        m_chapters = c;
        update();
    }
    /// Small dots for comments that mention a moment.
    void setDots(const QList<double> &t)
    {
        m_dots = t;
        update();
    }
    void setSegments(const QList<Segment> &s)
    {
        m_segments = s;
        update();
    }
    const QList<Segment> &segments() const { return m_segments; }
    void setMarks(const QList<QPair<double, QColor>> &m)
    {
        m_marks = m;
        update();
    }
    double xOf(double t) const { return xAt(t); }
    double hoverTime() const { return m_hover; }
    bool dragging() const { return m_drag; }
    int hoverX() const;

Q_SIGNALS:
    void seeking(double seconds, bool finished);
    void hoverChanged();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    double timeAt(double x) const;
    double xAt(double t) const;
    const qreal *m_fade;
    QList<Chapter> m_chapters;
    QList<Segment> m_segments;
    QList<double> m_dots;
    QList<QPair<double, QColor>> m_marks;
    Spring m_swell {0, 420, 30};
    void swell(bool on);
    double m_pos = 0, m_duration = 0, m_buffered = 0, m_hover = -1;
    bool m_drag = false;
};

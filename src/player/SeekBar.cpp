// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/SeekBar.h"

#include "sponsorblock/SponsorBlock.h"
#include "theme/FrameClock.h"

#include <QMouseEvent>
#include <QPainter>

static constexpr int pad = 8; // room for the knob at both ends

SeekBar::SeekBar(const qreal *fade, QWidget *parent)
    : QWidget(parent)
    , m_fade(fade)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(22);
}

void SeekBar::setTimes(double position, double duration, double buffered)
{
    m_pos = position;
    m_duration = duration;
    m_buffered = buffered;
    update();
}

double SeekBar::timeAt(double x) const
{
    return qBound(0.0, (x - pad) / qMax(1, width() - 2 * pad), 1.0) * m_duration;
}

double SeekBar::xAt(double t) const
{
    return pad + (m_duration > 0 ? qBound(0.0, t / m_duration, 1.0) : 0) * (width() - 2 * pad);
}

int SeekBar::hoverX() const
{
    return x() + int(xAt(m_hover));
}

void SeekBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(*m_fade);
    p.setPen(Qt::NoPen);
    QList<double> starts;
    for (const Chapter &c : m_chapters)
        if (c.start < m_duration)
            starts << c.start;
    if (starts.isEmpty() || starts.first() > 0)
        starts.prepend(0);
    const double mid = height() / 2.0;
    const QColor accent = palette().color(QPalette::Highlight);
    for (int i = 0; i < starts.size(); ++i) {
        const double a = starts[i], b = i + 1 < starts.size() ? starts[i + 1] : m_duration;
        const double x0 = xAt(a) + (i ? 1.0 : 0), x1 = xAt(b) - (i + 1 < starts.size() ? 1.0 : 0);
        const bool under = m_hover >= a && m_hover < b;
        const double h = 4 + m_swell.value * (under ? 4 : 1.6);
        const auto part = [&](double end, const QColor &c) {
            const double r = qMin(x1, xAt(end));
            if (r > x0) {
                p.setBrush(c);
                p.drawRoundedRect(QRectF(x0, mid - h / 2, r - x0, h), 1.5, 1.5);
            }
        };
        part(m_duration, QColor(255, 255, 255, 60));
        part(m_buffered, QColor(255, 255, 255, 70));
        if (m_hover >= 0)
            part(m_hover, QColor(255, 255, 255, 60));
        part(m_pos, accent);
    }
    for (const Segment &g : std::as_const(m_segments)) { // SponsorBlock
        const bool draft = g.id.startsWith(QLatin1String("draft:")); // being marked: taller, outlined
        p.setBrush(SponsorBlock::category(g.category).color);
        if (draft)
            p.setPen(QPen(QColor(255, 255, 255, 230), 1));
        const double x0 = xAt(g.start), x1 = qMax(x0 + 3, xAt(g.end));
        p.drawRect(g.action == QLatin1String("poi") ? QRectF(x0 - 1.5, mid - 5, 3, 10)
                       : draft                      ? QRectF(x0, mid - 3, x1 - x0, 6)
                                                    : QRectF(x0, mid - 1.5, x1 - x0, 3));
        p.setPen(Qt::NoPen);
    }
    p.setBrush(accent);
    for (double t : std::as_const(m_dots)) {
        p.setBrush(QColor(255, 255, 255, 220));
        p.drawEllipse(QPointF(xAt(t), mid - 6.5 - m_swell.value * 2), 1.8, 1.8);
    }
    for (const auto &[t, c] : std::as_const(m_marks)) { // notes: a small flag in their color
        const double x = xAt(t);
        p.setPen(QPen(QColor(0, 0, 0, 120), 1));
        p.setBrush(c);
        p.drawRoundedRect(QRectF(x - 2, mid - 8, 4, 12), 2, 2);
        p.setPen(Qt::NoPen);
    }
    p.setBrush(accent);
    const double k = 5 + 2.4 * m_swell.value;
    p.drawEllipse(QPointF(xAt(m_pos), mid), k, k);
}

void SeekBar::swell(bool on)
{
    m_swell.target = on ? 1 : 0;
    FrameClock::self().run(this, [this](double dt) {
        const bool more = m_swell.step(dt);
        update();
        return more;
    });
}

void SeekBar::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    m_drag = true;
    m_pos = m_hover = timeAt(e->position().x());
    Q_EMIT seeking(m_pos, false);
    Q_EMIT hoverChanged();
    update();
}

void SeekBar::mouseMoveEvent(QMouseEvent *e)
{
    if (m_hover < 0)
        swell(true);
    m_hover = timeAt(e->position().x());
    if (m_drag) {
        m_pos = m_hover;
        Q_EMIT seeking(m_pos, false);
    }
    Q_EMIT hoverChanged();
    update();
}

void SeekBar::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || !m_drag)
        return;
    m_drag = false;
    m_pos = timeAt(e->position().x());
    if (!rect().contains(e->position().toPoint())) {
        swell(false);
        m_hover = -1;
    }
    Q_EMIT seeking(m_pos, true);
    Q_EMIT hoverChanged();
    update();
}

void SeekBar::leaveEvent(QEvent *)
{
    if (m_drag)
        return;
    swell(false);
    m_hover = -1;
    Q_EMIT hoverChanged();
    update();
}

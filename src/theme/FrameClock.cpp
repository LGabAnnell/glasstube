// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/FrameClock.h"

#include "theme/Motion.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QScreen>
#include <QTimer>

#include <algorithm>

static QElapsedTimer &clock_()
{
    static QElapsedTimer t = [] {
        QElapsedTimer x;
        x.start();
        return x;
    }();
    return t;
}

FrameClock &FrameClock::self()
{
    static auto *c = new FrameClock;
    return *c;
}

FrameClock::FrameClock()
    : QObject(qApp)
    , m_timer(new QTimer(this))
{
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &FrameClock::fire);
}

double FrameClock::speed()
{
    const int ms = Motion::ms(1000);
    return ms <= 0 ? 0 : 1000.0 / ms;
}

void FrameClock::run(QObject *owner, std::function<bool(double)> tick)
{
    if (speed() == 0) { // no motion: straight to the end
        for (int i = 0; i < 2000 && tick(0.032); ++i) { }
        return;
    }
    for (Entry &e : m_entries)
        if (e.owner == owner) {
            e.tick = std::move(tick);
            return;
        }
    m_entries.push_back({owner, std::move(tick)});
    if (!m_timer->isActive()) {
        double hz = 60;
        const auto screens = QGuiApplication::screens();
        for (const QScreen *s : screens)
            hz = qMax(hz, s->refreshRate());
        m_timer->start(qMax(4, int(1000.0 / hz)));
        m_last = clock_().nsecsElapsed();
    }
}

bool FrameClock::running(const QObject *owner) const
{
    return std::any_of(m_entries.begin(), m_entries.end(), [owner](const Entry &e) { return e.owner == owner; });
}

void FrameClock::fire()
{
    const qint64 now = clock_().nsecsElapsed();
    const double dt = qBound(0.001, (now - m_last) / 1e9, 0.1) * speed();
    m_last = now;
    const auto copy = m_entries; // a tick may start or stop others
    std::vector<QObject *> over;
    for (const Entry &e : copy)
        if (!e.owner || !e.tick(dt))
            over.push_back(e.owner);
    m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
                                   [&](const Entry &e) { return !e.owner || std::find(over.begin(), over.end(), e.owner.data()) != over.end(); }),
                    m_entries.end());
    if (m_entries.empty())
        m_timer->stop();
}

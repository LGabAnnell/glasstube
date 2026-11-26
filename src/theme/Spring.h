// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>
#include <QPointer>

#include <functional>
#include <vector>

/// A value that moves like something on a spring: can be redirected at any moment
/// without a jump, because it keeps its speed.
class Spring
{
public:
    explicit Spring(double v = 0, double stiffness = 260, double damping = 26)
        : value(v)
        , target(v)
        , k(stiffness)
        , c(damping)
    {
    }
    double value, target, velocity = 0, k, c;
    void snap(double v)
    {
        value = target = v;
        velocity = 0;
    }
    bool done(double eps = 0.001) const { return qAbs(target - value) < eps && qAbs(velocity) < eps * 20; }
    /// Returns true while it still moves.
    bool step(double dt)
    {
        // Small fixed steps keep stiff springs steady when a frame is late.
        for (double left = qMin(dt, 0.064); left > 0; left -= 0.004) {
            const double h = qMin(left, 0.004);
            velocity += (-k * (value - target) - c * velocity) * h;
            value += velocity * h;
        }
        if (!done())
            return true;
        snap(target);
        return false;
    }
};

/// Calls back once per screen refresh while anything is moving, and not at all otherwise.
class FrameClock : public QObject
{
    Q_OBJECT
public:
    static FrameClock &self();
    /// `tick` gets the seconds since the last one; it stops being called once it returns false.
    void run(QObject *owner, std::function<bool(double)> tick);
    bool running(const QObject *owner) const;
    /// 0 when Plasma's animations are off: callers should jump to the end.
    static double speed();

private:
    FrameClock();
    void fire();
    struct Entry
    {
        QPointer<QObject> owner;
        std::function<bool(double)> tick;
    };
    std::vector<Entry> m_entries;
    class QTimer *m_timer;
    qint64 m_last = 0;
    bool m_firing = false;
};

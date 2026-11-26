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

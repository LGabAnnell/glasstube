// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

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

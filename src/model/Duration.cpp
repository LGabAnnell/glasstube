// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "model/Duration.h"

#include <QObject>

using namespace Qt::StringLiterals;

QString Duration::words(double s)
{
    const qint64 m = qint64(s + 30) / 60, h = m / 60;
    if (h == 0)
        return m == 0 ? QObject::tr("%1 s").arg(qMax(0, int(s))) : QObject::tr("%1 min").arg(m);
    return m % 60 ? QObject::tr("%1 h %2 min").arg(h).arg(m % 60) : QObject::tr("%1 h").arg(h);
}

QString Duration::clock(double s)
{
    const int t = qMax(0, int(s)), h = t / 3600, m = t / 60 % 60;
    const QString sec = u"%1"_s.arg(t % 60, 2, 10, '0'_L1);
    return h ? u"%1:%2:%3"_s.arg(h).arg(m, 2, 10, '0'_L1).arg(sec) : u"%1:%2"_s.arg(m).arg(sec);
}

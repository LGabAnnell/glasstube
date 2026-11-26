// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QString>

/// How lengths of time are written in the interface.
namespace Duration
{
/// As on a clock: "1:23", "1:02:03".
QString clock(double seconds);
/// A total, in words: "8 h 12 min", "45 min".
QString words(double seconds);
}

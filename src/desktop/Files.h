// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
#pragma once

#include <QString>

/// Where GlassTube's own files are: beside an installed program (<prefix>/share/glasstube), or in the
/// source tree for a build that was never installed.
namespace Files
{
QString engine(); ///< the engine's start script, run.sh
QString worker(); ///< yt-dlp's worker, resolver_worker.py
QString fonts();  ///< the caption fonts youtube.com uses
bool installed(); ///< running from an installed copy (a package), not a build folder
QString appId(); ///< the desktop entry's name: glasstube, or the reverse-DNS id packages use
void usePackagedTools(); ///< a package's own yt-dlp and Deno come first on PATH, for us and what we start
QString program(); ///< what starts this copy again from outside: the AppImage itself when it is one
}

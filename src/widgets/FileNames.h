// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QString>

/// Turning titles into file names that work on every file system.
namespace FileNames
{
/// The title with the characters file systems refuse replaced, and short enough for any of them.
QString safe(const QString &title, int maxLength = 120);
}

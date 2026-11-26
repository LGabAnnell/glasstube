// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QString>

/// Where a running GlassTube answers on the session bus: a second start hands its link over here.
namespace DBusNames
{
inline const QString service = QStringLiteral("org.glasstube.App");
inline const QString path = QStringLiteral("/org/glasstube/App");
}

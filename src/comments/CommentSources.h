// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

class QJsonObject;

/// A comment of one's own, as it looks until the comments are loaded again.
Comment ownComment(const QString &text);
/// A comment as the engine describes it.
Comment commentFromEngine(const QJsonObject &o);

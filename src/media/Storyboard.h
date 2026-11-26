// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "media/Thumbnails.h"

#include <QJsonObject>
#include <QPixmap>
#include <QStringList>

/// Sheets of small frames for the seek preview.
struct Storyboard
{
    int eachMs = 0, width = 0, height = 0, rows = 0, cols = 0, groupMs = 0;
    QStringList urls;
    bool valid() const { return eachMs > 0 && groupMs > 0 && cols > 0 && !urls.isEmpty(); }
    static Storyboard parse(const QJsonObject &o);
    /// Null until the sheet has arrived (see Thumbnails::arrived).
    QPixmap frame(double seconds) const;
};

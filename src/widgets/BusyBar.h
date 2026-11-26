// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QProgressBar>

/// A thin moving line above a list while more of it loads. It keeps its place when hidden,
/// so the list below does not jump each time loading starts or stops.
class BusyBar : public QProgressBar
{
public:
    explicit BusyBar(QWidget *parent = nullptr);
};

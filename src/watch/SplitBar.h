// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

/// The edge between the video and what is below it, in theater mode.
class SplitBar : public QWidget
{
public:
    explicit SplitBar(QWidget *parent);

protected:
    void paintEvent(QPaintEvent *) override;
};

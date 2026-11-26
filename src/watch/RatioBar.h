// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

/// Thin likes-to-dislikes bar under the buttons.
class RatioBar : public QWidget
{
public:
    RatioBar() { setFixedHeight(3); }
    void set(double likes);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    double m_likes = -1;
};

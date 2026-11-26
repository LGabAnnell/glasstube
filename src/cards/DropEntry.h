// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QToolButton>

/// An entry of it: picture and words from the left, as in a menu.
class DropEntry : public QToolButton
{
public:
    using QToolButton::QToolButton;
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 52, fontMetrics().height() + 12}; }

protected:
    void paintEvent(QPaintEvent *) override;
};

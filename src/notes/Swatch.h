// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QAbstractButton>

class QPaintEvent;
class QWidget;

/// A round patch of one of the notes' colors.
class Swatch : public QAbstractButton
{
    Q_OBJECT
public:
    Swatch(int color, QWidget *parent = nullptr);
    int color() const { return m_color; }
    QSize sizeHint() const override { return {22, 22}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    int m_color;
};

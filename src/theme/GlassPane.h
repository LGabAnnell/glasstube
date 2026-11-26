// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class QPaintEvent;

/// A plain container that paints one translucent layer of a palette role.
class GlassPane : public QWidget
{
    Q_OBJECT
public:
    GlassPane(QPalette::ColorRole role, qreal density, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPalette::ColorRole m_role;
    qreal m_density;
};

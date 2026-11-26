// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class QMouseEvent;
class QPaintEvent;

/// Horizontal volume slider that grows out beside the speaker button.
class OverlaySlider : public QWidget
{
    Q_OBJECT
public:
    OverlaySlider(const qreal *fade, QWidget *parent);
    void setValue(int v)
    {
        m_value = v;
        update();
    }
Q_SIGNALS:
    void moved(int value);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override { apply(e); }
    void mouseMoveEvent(QMouseEvent *e) override;

private:
    void apply(QMouseEvent *e);
    const qreal *m_fade;
    int m_value = 100;
};

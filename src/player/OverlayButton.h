// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QAbstractButton>

#include <functional>

class QEnterEvent;
class QEvent;
class QPaintEvent;
class QPainter;
class QRectF;
class QWidget;

/// One control drawn over the video. Follows the overlay's fade.
class OverlayButton : public QAbstractButton
{
    Q_OBJECT
public:
    using Paint = std::function<void(QPainter *, const QRectF &)>;
    /// Draws an icon from the theme in the overlay's white.
    static Paint themed(std::function<QIcon()> icon);
    OverlayButton(const qreal *fade, const QString &tip, Paint glyph, QWidget *parent);
    QSize sizeHint() const override { return {40, 40}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    const qreal *m_fade;
    Paint m_glyph;
};

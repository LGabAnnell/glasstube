// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/ActionButton.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>

ActionButton::ActionButton(const QIcon &icon, const QString &text, Shape shape, QWidget *parent)
    : QPushButton(parent)
    , m_shape(shape)
{
    setIcon(icon);
    setText(text);
    setFlat(true);
    setCursor(Qt::PointingHandCursor);
}

QSize ActionButton::sizeHint() const
{
    const QFontMetrics fm(font());
    if (m_shape == Under) {
        const int w = qMax(56, fm.horizontalAdvance(text()) + 16);
        return {w, 56};
    }
    const int iconWidth = icon().isNull() ? 0 : 20 + 8;
    return {fm.horizontalAdvance(text()) + iconWidth + 40, 34};
}

void ActionButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const qreal radius = m_shape == Under ? 14 : r.height() / 2;

    QColor fill = pal.color(QPalette::Text);
    QColor ink = pal.color(QPalette::Text);
    if (isChecked() && m_strong) {
        fill = pal.color(QPalette::Highlight);
        ink = pal.color(QPalette::HighlightedText);
    } else if (isChecked()) {
        fill = pal.color(QPalette::Highlight);
        fill.setAlpha(110);
        ink = pal.color(QPalette::Text);
    } else {
        fill.setAlpha(underMouse() ? 44 : 24);
    }
    if (!isEnabled()) {
        fill.setAlpha(fill.alpha() / 2);
        ink.setAlpha(110);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawRoundedRect(r, radius, radius);

    const QIcon::Mode mode = isEnabled() ? QIcon::Normal : QIcon::Disabled;
    const int side = m_shape == Under ? 26 : 20;
    QPixmap pm;
    if (!icon().isNull()) {
        // Tinted to the text colour: the theme's own colours were too faint on some backgrounds.
        pm = icon().pixmap(QSize(side, side), devicePixelRatioF(), mode);
        QPainter tint(&pm);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(pm.rect(), ink);
    }
    p.setPen(ink);
    p.setFont(font());
    if (m_shape == Under) {
        const qreal top = text().isEmpty() ? (r.height() - side) / 2 : 8;
        if (!pm.isNull())
            p.drawPixmap(QRectF(r.center().x() - side / 2.0, r.top() + top, side, side), pm, QRectF(pm.rect()));
        if (!text().isEmpty())
            p.drawText(QRectF(r.left(), r.bottom() - 22, r.width(), 20), Qt::AlignCenter, text());
        return;
    }
    qreal x = r.left() + 14;
    if (!pm.isNull()) {
        p.drawPixmap(QRectF(x, r.center().y() - side / 2.0, side, side), pm, QRectF(pm.rect()));
        x += side + 8;
    }
    const QRectF words(x, r.top(), r.right() - x - 14, r.height());
    if (pm.isNull())
        p.drawText(r, Qt::AlignCenter, text());
    else
        p.drawText(words, Qt::AlignLeft | Qt::AlignVCenter, text());
}

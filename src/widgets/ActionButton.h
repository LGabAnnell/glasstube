// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QPushButton>

/// A button for the actions beside a video or Short: a rounded tint, the icon and a word or a count, drawn in
/// the text colour so it reads on any background. Checked, it takes the accent; a strong one fills with it.
class ActionButton : public QPushButton
{
    Q_OBJECT
public:
    enum Shape { Beside, Under }; // icon and word side by side (the video page), or stacked (the Shorts column)
    ActionButton(const QIcon &icon, const QString &text, Shape shape, QWidget *parent = nullptr);
    /// Checked, a strong button fills with the accent; the others only tint.
    void setStrong(bool on) { m_strong = on; update(); }

protected:
    void paintEvent(QPaintEvent *) override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); } // the words are never cut

private:
    Shape m_shape;
    bool m_strong = false;
};

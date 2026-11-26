// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class QPaintEvent;
class ShortCell;

/// Words over a picture, so white on a shade; lets the mouse through to the view.
class ShortFace : public QWidget
{
public:
    explicit ShortFace(ShortCell *c);
    QRectF channelRect; // in the cell

protected:
    void paintEvent(QPaintEvent *) override;

private:
    ShortCell *m_cell;

public:
    int reserve = 0; // for buttons over the picture
};

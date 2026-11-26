// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notes/Swatch.h"

#include "notes/Notes.h"
#include "theme/Glyphs.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPlainTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

Swatch::Swatch(int color, QWidget *parent)
    : QAbstractButton(parent)
    , m_color(color)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(Notes::colorName(color));
    setAccessibleName(Notes::colorName(color));
    setFocusPolicy(Qt::TabFocus);
}

void Swatch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
    if (isChecked() || hasFocus()) {
        p.setPen(QPen(palette().color(isChecked() ? QPalette::WindowText : QPalette::Highlight), 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(Notes::color(m_color));
    p.drawEllipse(isChecked() ? r.adjusted(1.5, 1.5, -1.5, -1.5) : r);
}

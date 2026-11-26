// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/CardPainting.h"

#include "cards/CardMenu.h"
#include "cards/CardPreview.h"
#include "cards/VideoDelegate.h"
#include "cards/VideoView.h"
#include "comments/CommentsDialog.h"
#include "folders/PlaylistFolder.h"
#include "media/Thumbnails.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"

#include <QClipboard>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>

#include <cmath>
using namespace Qt::StringLiterals;

/// Narrow panels get smaller pictures; full-width lists slightly larger ones.
int CardPainting::thumbWidth(int rowWidth)
{
    const double s = Metrics::unit() * qBound(0.75, Metrics::cardScale(), 1.5);
    return rowWidth > 620 ? int(qMin(rowWidth * 0.34, 200 * s)) : qBound(84, int(rowWidth * 0.40), int(168 * s));
}

QColor CardPainting::faded(const QPalette &p)
{
    QColor c = p.color(QPalette::Text);
    c.setAlphaF(0.68f);
    return c;
}

/// Word-wrapped text limited to `lines`, the last one elided. A word too long for a line is broken
/// inside it, so it never runs into the card beside. Returns the lines used.
int CardPainting::drawLines(QPainter *p, const QRectF &r, const QString &text, const QFont &f, int lines)
{
    QTextLayout tl(text, f);
    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    tl.setTextOption(wrap);
    const QFontMetricsF fm(f);
    tl.beginLayout();
    int n = 0;
    for (; n < lines; ++n) {
        QTextLine l = tl.createLine();
        if (!l.isValid())
            break;
        l.setLineWidth(r.width());
        const bool more = l.textStart() + l.textLength() < text.size();
        const QString part = fm.elidedText(n == lines - 1 && more ? text.mid(l.textStart()) : text.mid(l.textStart(), l.textLength()).trimmed(), Qt::ElideRight,
                                           r.width());
        p->setFont(f);
        p->drawText(QPointF(r.x(), r.y() + fm.ascent() + n * fm.height()), part);
    }
    tl.endLayout();
    return n;
}

void CardPainting::drawThumb(QPainter *p, const QRect &r, const QPixmap &pm, bool hover, const QString &badge, bool live, double watched, const QPalette &pal,
                             const QWidget *widget)
{
    QPainterPath clip;
    clip.addRoundedRect(r, 8, 8);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->setClipPath(clip);
    p->drawPixmap(r, pm);
    if (Thumbnails::isPlaceholder(pm)) { // a soft light passing over what is still on its way
        auto *view = const_cast<VideoView *>(qobject_cast<const VideoView *>(widget));
        const double at = view ? std::fmod(view->property("shimmer").toDouble() * 0.75, 1.6) - 0.3 : 0;
        QLinearGradient g(r.left() + r.width() * (at - 0.3), 0, r.left() + r.width() * (at + 0.3), r.height() * 0.4);
        QColor c = pal.color(QPalette::WindowText);
        c.setAlpha(0);
        g.setColorAt(0, c);
        c.setAlpha(26);
        g.setColorAt(0.5, c);
        c.setAlpha(0);
        g.setColorAt(1, c);
        p->fillRect(r, g);
        if (view)
            view->noteWaiting();
    }
    if (hover)
        p->fillRect(r, QColor(255, 255, 255, 28));
    if (watched > 0) {
        p->fillRect(QRect(r.left(), r.bottom() - 3, r.width(), 4), QColor(0, 0, 0, 140));
        p->fillRect(QRect(r.left(), r.bottom() - 3, int(r.width() * watched), 4), pal.color(QPalette::Highlight));
    }
    p->setClipping(false);
    if (!badge.isEmpty()) {
        QFont f = p->font();
        f.setPointSizeF(f.pointSizeF() * 0.85);
        f.setBold(true);
        p->setFont(f);
        const QSize s = p->fontMetrics().size(0, badge) + QSize(10, 3);
        const QRect b(r.right() - s.width() - 5, r.bottom() - s.height() - 7, s.width(), s.height());
        p->setPen(Qt::NoPen);
        p->setBrush(live ? QColor(200, 40, 50, 230) : QColor(0, 0, 0, 180)); // text over a picture, not themed
        p->drawRoundedRect(b, 4, 4);
        p->setPen(Qt::white);
        p->drawText(b, Qt::AlignCenter, badge);
    }
    p->restore();
}

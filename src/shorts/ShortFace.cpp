// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "shorts/ShortFace.h"

#include "comments/CommentsDialog.h"
#include "media/Thumbnails.h"
#include "media/VideoSurface.h"
#include "shorts/ShortCell.h"
#include "shorts/ShortsView.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

using namespace Qt::StringLiterals;

ShortFace::ShortFace(ShortCell *c)
    : QWidget(c->surface())
    , m_cell(c)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
}

void ShortFace::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const Video &v = m_cell->m_video;
    const QRectF r = rect();
    if (m_cell->m_poster > 0.01) { // until there is a moving picture
        p.setOpacity(m_cell->m_poster);
        const QPixmap pm = Thumbnails::self().get(v, size(), devicePixelRatioF());
        p.fillRect(r, Qt::black);
        p.drawPixmap(r, pm, pm.rect());
        p.setOpacity(1);
    }
    QLinearGradient g(0, r.height() * 0.62, 0, r.height());
    g.setColorAt(0, QColor(0, 0, 0, 0));
    g.setColorAt(1, QColor(0, 0, 0, 170));
    p.fillRect(r, g);
    const int m = qMax(10, width() / 28);
    QFont b = font();
    b.setBold(true);
    const QFontMetrics fm(font()), bm(b);
    // title (two lines), above it the channel
    const QRect space(m, 0, width() - 2 * m - reserve, 1000);
    const QString title = v.title.simplified();
    QRect t = bm.boundingRect(space, Qt::TextWordWrap, title);
    const int th = qMin(t.height(), bm.lineSpacing() * 2);
    const int top = height() - m - 8 - th;
    p.setFont(b);
    p.setPen(Qt::white);
    p.save();
    p.setClipRect(QRect(m, top, space.width(), th));
    p.drawText(QRect(m, top, space.width(), th + bm.lineSpacing()), Qt::TextWordWrap, title);
    p.restore();
    p.setFont(font());
    if (!v.channel.isEmpty()) {
        p.setPen(QColor(255, 255, 255, 225));
        p.drawText(QPointF(m, top - fm.descent() - 5), fm.elidedText(v.channel, Qt::ElideRight, space.width()));
        channelRect = QRectF(m - 4, top - fm.height() - 8, fm.horizontalAdvance(v.channel) + 8, fm.height() + 6);
    }
    auto *s = m_cell->surface();
    if (s->duration() > 0) {
        const double k = qBound(0.0, s->position() / s->duration(), 1.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 70));
        p.drawRect(QRectF(0, height() - 4, width(), 4));
        p.setBrush(palette().color(QPalette::Highlight));
        p.drawRect(QRectF(0, height() - 4, width() * k, 4));
    }
    if (!m_cell->m_error.isEmpty()) {
        p.setPen(Qt::white);
        p.drawText(r.adjusted(20, 0, -20, 0), Qt::AlignCenter | Qt::TextWordWrap, m_cell->m_error);
    }
    if (m_cell->m_flash > 0.01) {
        const double k = m_cell->m_flash, d = 74 * (1.25 - 0.25 * k);
        p.setOpacity(k);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 140));
        p.drawEllipse(r.center(), d / 2, d / 2);
        p.setBrush(Qt::white);
        const QPointF c = r.center();
        if (s->paused()) {
            p.drawRoundedRect(QRectF(c.x() - 13, c.y() - 15, 9, 30), 2, 2);
            p.drawRoundedRect(QRectF(c.x() + 4, c.y() - 15, 9, 30), 2, 2);
        } else {
            QPainterPath tri;
            tri.moveTo(c + QPointF(-9, -16));
            tri.lineTo(c + QPointF(17, 0));
            tri.lineTo(c + QPointF(-9, 16));
            tri.closeSubpath();
            p.drawPath(tri);
        }
    }
}

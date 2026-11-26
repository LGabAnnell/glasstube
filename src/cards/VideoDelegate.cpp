// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/VideoDelegate.h"

#include "cards/CardMenu.h"
#include "cards/CardPainting.h"
#include "cards/CardPreview.h"
#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "comments/CommentsDialog.h"
#include "folders/PlaylistFolder.h"
#include "media/Thumbnails.h"
#include "model/Duration.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "youtube/YouTube.h"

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

using namespace Qt::StringLiterals;

VideoDelegate::VideoDelegate(VideoView::Layout layout, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_layout(layout)
{
}

QRect VideoDelegate::thumbRect(VideoView::Layout l, const QRect &item)
{
    if (l == VideoView::Compact) {
        const QRect box = item.adjusted(8, 5, -6, -5);
        const int tw = CardPainting::thumbWidth(item.width());
        return {box.left(), box.top(), tw, tw * 9 / 16};
    }
    const QRect box = item.adjusted(8, 8, -8, -8);
    return {box.topLeft(), QSize(box.width(), l == VideoView::Grid ? box.width() * 9 / 16 : box.width() * 16 / 9)};
}

QRect VideoDelegate::removeRect(const QRect &item)
{
    return {item.right() - 32, item.center().y() - 13, 26, 26};
}

void VideoDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const QVariant d = i.data(VideoModel::VideoRole);
    const bool chapter = i.data(VideoModel::StartRole).isValid();
    const Video v = d.value<Video>();
    const bool hover = o.state & QStyle::State_MouseOver, sel = o.state & QStyle::State_Selected;
    const qreal dpr = p->device()->devicePixelRatioF();
    const QFontMetrics fm(o.font);
    const auto *owner = qobject_cast<const VideoView *>(o.widget);
    const double up = owner ? owner->lift(i) : 0, in = owner ? owner->appeared(i) : 1;
    p->save();
    if (in < 1) {
        p->setOpacity(in);
        p->translate(0, (1 - in) * 18);
    }
    p->setLayoutDirection(v.title.isRightToLeft() ? Qt::RightToLeft : Qt::LeftToRight); // the words decide, not the interface
    if (owner && (up > 0.002 || owner->pressed(i) > 0.002)) { // rises, leans toward the pointer, gives when pressed
        const QPointF c = QRectF(o.rect).center(), tilt = owner->tilt(i);
        const double s = 1 + 0.022 * up - 0.03 * owner->pressed(i);
        QTransform t;
        t.translate(c.x(), c.y() - 3 * up);
        if (m_layout != VideoView::Compact) {
            t.rotate(tilt.x() * 2.6 * up, Qt::YAxis, 900);
            t.rotate(-tilt.y() * 2.2 * up, Qt::XAxis, 900);
        }
        t.scale(s, s);
        t.translate(-c.x(), -c.y());
        p->setTransform(t, true);
    }
    if (up > 0.01 && m_layout != VideoView::Compact) { // its shadow
        const QRectF th = thumbRect(m_layout, o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        for (int k = 5; k > 0; --k) {
            p->setBrush(QColor(0, 0, 0, int(9 * up)));
            p->drawRoundedRect(th.adjusted(-k * 1.6, -k * 0.6 + 4 * up, k * 1.6, k * 2.2 + 4 * up), 9 + k, 9 + k);
        }
    }
    if (hover || sel) {
        QColor c = o.palette.color(QPalette::Highlight);
        c.setAlphaF(sel ? 0.30f : 0.16f);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 2, -2, -2), 8, 8);
    }
    const bool current = i.data(VideoModel::CurrentRole).toBool();
    if (current) {
        QColor c = o.palette.color(QPalette::Highlight);
        c.setAlphaF(0.20f);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 2, -2, -2), 8, 8);
        p->setBrush(o.palette.color(QPalette::Highlight));
        p->drawRoundedRect(QRectF(o.rect.left() + 2, o.rect.top() + 14, 3, o.rect.height() - 28), 1.5, 1.5);
    }
    const QString badge = v.live ? tr("LIVE")
        : chapter                ? QString()
        : v.upcoming             ? tr("UPCOMING")
        : v.kind == Video::List  ? (v.badge.isEmpty() ? QString() : u"☰ "_s + v.badge)
        : v.seconds > 0          ? Duration::clock(v.seconds)
                                 : QString();
    QFont bold = o.font;
    bold.setBold(true);

    if (m_layout == VideoView::People) {
        const QRect box = o.rect.adjusted(4, 6, -4, -4);
        const int d = o.rect.width() * 5 / 8;
        p->drawPixmap(box.center().x() - d / 2, box.top() + 2, Thumbnails::self().avatar(v.image, v.title, d, dpr));
        p->setPen(o.palette.color(QPalette::Text));
        const int y = box.top() + d + 8;
        p->setFont(bold);
        p->drawText(QRect(box.left(), y, box.width(), fm.height()), Qt::AlignHCenter, QFontMetrics(bold).elidedText(v.title, Qt::ElideRight, box.width()));
        p->setPen(CardPainting::faded(o.palette));
        p->setFont(o.font);
        p->drawText(QRect(box.left(), y + fm.height(), box.width(), fm.height()), Qt::AlignHCenter, fm.elidedText(v.views, Qt::ElideRight, box.width()));
    } else if (m_layout == VideoView::Grid) {
        const QRect box = o.rect.adjusted(8, 8, -8, -8);
        const QRect th(box.topLeft(), QSize(box.width(), box.width() * 9 / 16));
        if (v.kind == Video::Channel) {
            const int d = qMin(th.height(), th.width()) - 8;
            p->drawPixmap(th.center().x() - d / 2, th.top() + 4, Thumbnails::self().avatar(v.image, v.title, d, dpr));
            p->setPen(o.palette.color(QPalette::Text));
            p->setFont(bold);
            p->drawText(QRect(box.left(), th.bottom() + 8, box.width(), fm.height()), Qt::AlignHCenter,
                        QFontMetrics(bold).elidedText(v.title, Qt::ElideRight, box.width()));
            p->setPen(CardPainting::faded(o.palette));
            p->setFont(o.font);
            p->drawText(QRect(box.left(), th.bottom() + 10 + fm.height(), box.width(), fm.height()), Qt::AlignHCenter,
                        fm.elidedText(v.views, Qt::ElideRight, box.width()));
            p->restore();
            return;
        }
        CardPainting::drawThumb(p, th, Thumbnails::self().get(v, th.size(), dpr), hover, badge, v.live, v.watched, o.palette, o.widget);
        const bool sample = !YouTube::isReal(v.id) && v.handle.isEmpty();
        const int av = sample ? 32 : 0, x = box.left() + (sample ? av + 10 : 2), y = th.bottom() + 9;
        if (sample)
            p->drawPixmap(box.left(), y, Sample::avatar(v.channel, av, dpr));
        p->setPen(o.palette.color(QPalette::Text));
        const int used = CardPainting::drawLines(p, QRectF(x, y, box.right() - x, fm.height() * 2), v.title, bold, 2);
        p->setPen(CardPainting::faded(o.palette));
        p->setFont(o.font);
        const int ty = y + fm.height() * used + 3;
        p->drawText(QRect(x, ty, box.right() - x, fm.height()), Qt::AlignLeft, fm.elidedText(v.channel, Qt::ElideRight, box.right() - x));
        const QString meta = v.age.isEmpty() ? v.views : v.views + u" · "_s + v.age;
        p->drawText(QRect(x, ty + fm.height(), box.right() - x, fm.height()), Qt::AlignLeft, fm.elidedText(meta, Qt::ElideRight, box.right() - x));
    } else if (m_layout == VideoView::Portrait) {
        const QRect box = o.rect.adjusted(8, 8, -8, -8);
        const QRect th(box.topLeft(), QSize(box.width(), box.width() * 16 / 9));
        CardPainting::drawThumb(p, th, Thumbnails::self().get(v, th.size(), dpr), hover, {}, false, 0, o.palette, o.widget);
        p->setPen(o.palette.color(QPalette::Text));
        const int used = CardPainting::drawLines(p, QRectF(box.left(), th.bottom() + 8, box.width(), fm.height() * 2), v.title, bold, 2);
        p->setPen(CardPainting::faded(o.palette));
        p->setFont(o.font);
        p->drawText(QRect(box.left(), th.bottom() + 10 + fm.height() * used, box.width(), fm.height()), Qt::AlignLeft, v.views);
    } else {
        QRect box = o.rect.adjusted(8, 5, -6, -5);
        const bool removable = i.data(VideoModel::RemovableRole).toBool();
        if (removable)
            box.setRight(box.right() - 26);
        if (removable && (hover || sel)) {
            const QRectF x = removeRect(o.rect);
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(CardPainting::faded(o.palette), 1.6, Qt::SolidLine, Qt::RoundCap));
            const QRectF c = x.adjusted(8, 8, -8, -8);
            p->drawLine(c.topLeft(), c.bottomRight());
            p->drawLine(c.topRight(), c.bottomLeft());
        }
        const int tw = CardPainting::thumbWidth(o.rect.width());
        const QRect th(box.left(), box.top(), tw, tw * 9 / 16);
        const int x = th.right() + 10, w = box.right() - x;
        if (chapter) {
            const double start = i.data(VideoModel::StartRole).toDouble();
            const QString picture = i.data(Qt::UserRole + 22).toString();
            QPixmap pm = picture.isEmpty() ? QPixmap() : Thumbnails::self().url(picture, th.size(), dpr);
            if (pm.isNull())
                pm = Thumbnails::self().get(i.data(Qt::UserRole + 20).toString(), th.size(), dpr, int(start / 4));
            CardPainting::drawThumb(p, th, pm, hover, {}, false, 0, o.palette, o.widget);
            p->setPen(o.palette.color(QPalette::Text));
            CardPainting::drawLines(p, QRectF(x, box.top() + 2, w, fm.height() * 2), i.data().toString(), bold, 2);
            p->setFont(o.font);
            p->setPen(o.palette.color(QPalette::Highlight));
            p->drawText(QPoint(x, th.bottom() - 4), Duration::clock(start));
            if (const double len = i.data(Qt::UserRole + 21).toDouble(); len > 0) {
                p->setPen(CardPainting::faded(o.palette));
                p->drawText(QPoint(x + fm.horizontalAdvance(Duration::clock(start)) + 8, th.bottom() - 4), u"· "_s + Duration::clock(len));
            }
        } else {
            if (v.kind == Video::Channel)
                p->drawPixmap(th.center().x() - th.height() / 2, th.top(), Thumbnails::self().avatar(v.image, v.title, th.height(), dpr));
            else
                CardPainting::drawThumb(p, th, Thumbnails::self().get(v, th.size(), dpr), hover, badge, v.live, v.watched, o.palette, o.widget);
            p->setPen(o.palette.color(QPalette::Text));
            const int used = CardPainting::drawLines(p, QRectF(x, box.top(), w, fm.height() * 2), v.title, bold, 2);
            p->setPen(CardPainting::faded(o.palette));
            p->setFont(o.font);
            const int y = box.top() + fm.height() * used + 2;
            p->drawText(QRect(x, y, w, fm.height()), Qt::AlignLeft, fm.elidedText(v.channel, Qt::ElideRight, w));
            const QString meta = v.age.isEmpty() || w < 260 ? v.views : v.views + u" · "_s + v.age;
            p->drawText(QRect(x, y + fm.height(), w, fm.height()), Qt::AlignLeft, fm.elidedText(meta, Qt::ElideRight, w));
        }
    }
    if (o.state & QStyle::State_HasFocus && o.state & QStyle::State_KeyboardFocusChange) {
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(o.palette.color(QPalette::Highlight), 2));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(QRectF(o.rect).adjusted(3, 3, -3, -3), 8, 8);
    }
    p->restore();
}

QSize VideoDelegate::sizeHint(const QStyleOptionViewItem &o, const QModelIndex &) const
{
    const auto *view = qobject_cast<const VideoView *>(o.widget);
    if (m_layout != VideoView::Compact)
        return view ? view->gridSize() : QSize(250, 240);
    const int w = view ? view->viewport()->width() : 300;
    const int tw = CardPainting::thumbWidth(w);
    return {w, qMax(tw * 9 / 16, QFontMetrics(o.font).height() * 4 + 2) + 10};
}

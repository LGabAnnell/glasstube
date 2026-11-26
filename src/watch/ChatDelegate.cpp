// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/ChatDelegate.h"

#include "media/Thumbnails.h"
#include "theme/Glyphs.h"
#include "watch/ChatMessage.h"
#include "watch/ChatModel.h"
#include "watch/ChatPanel.h"
#include "widgets/RichText.h"

#include <QAbstractListModel>
#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <cmath>
#include <memory>

using namespace Qt::StringLiterals;
using namespace ChatLayout;

const Message &ChatDelegate::at(const QModelIndex &i) const
{
    return static_cast<const ChatModel *>(i.model())->m[i.row()];
}

QTextDocument *ChatDelegate::document(const QModelIndex &i, int width, const QStyleOptionViewItem &o) const
{
    Message &x = static_cast<const ChatModel *>(i.model())->m[i.row()];
    if (!x.doc) {
        x.doc = std::make_shared<QTextDocument>();
        x.doc->setDocumentMargin(0);
        x.doc->setDefaultFont(o.font);
        x.width = -1;
        QStringList missing;
        const int line = QFontMetrics(o.font).height();
        const auto picture = [&](const QString &url, const QString &alt) {
            const QPixmap pm = Thumbnails::self().raw(url);
            if (pm.isNull()) {
                missing << url;
                return alt.toHtmlEscaped();
            }
            x.doc->addResource(QTextDocument::ImageResource, QUrl(url), pm);
            return u"<img src=\"%1\" height=\"%2\" style=\"vertical-align:middle\">"_s.arg(url.toHtmlEscaped()).arg(line + 2);
        };
        const bool paid = x.ground.isValid();
        const QColor name = paid ? x.ink : roleColor(x.role, o.palette);
        QString html = u"<span style=\"color:%1\"><b>%2</b></span>"_s.arg(name.name(), x.author.toHtmlEscaped());
        if (x.role == "moderator"_L1)
            html += u" <span style=\"color:%1\">🔧</span>"_s.arg(name.name());
        else if (x.role == "verified"_L1)
            html += u" ✓"_s;
        for (const QString &b : std::as_const(x.badges))
            html += u"&nbsp;"_s + picture(b, {});
        if (!x.amount.isEmpty())
            html += u"&nbsp; <b>%1</b>"_s.arg(x.amount.toHtmlEscaped());
        if (!x.note.isEmpty())
            html += u"<br><i>%1</i>"_s.arg(x.note.toHtmlEscaped());
        html += x.amount.isEmpty() && x.note.isEmpty() ? u"&nbsp; "_s : u"<br>"_s;
        if (x.removed)
            html += u"<i>%1</i>"_s.arg(QObject::tr("message removed"));
        else
            for (const auto &r : std::as_const(x.runs)) {
                const QJsonObject run = r.toObject();
                const QString img = run["img"_L1].toString(), t = run["t"_L1].toString();
                html += img.isEmpty() ? RichText::html(t, paid ? x.ink : o.palette.color(QPalette::Highlight), 0) : picture(img, t);
            }
        x.doc->setHtml(html);
        x.doc->setProperty("missing", missing);
    }
    if (x.width != width) {
        x.doc->setTextWidth(width);
        x.width = width;
    }
    return x.doc.get();
}

QRect ChatDelegate::words(const QRect &row)
{
    return row.adjusted(pad + pic + gap, pad, -pad - 4, -pad);
}

QSize ChatDelegate::sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const auto *v = qobject_cast<const QListView *>(o.widget);
    const int w = v ? v->viewport()->width() : 300;
    return {w, qMax(pic, int(std::ceil(document(i, words(QRect(0, 0, w, 10)).width(), o)->size().height()))) + 2 * pad + (at(i).ground.isValid() ? 6 : 0)};
}

void ChatDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const Message &x = at(i);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    if (x.ground.isValid()) {
        p->setPen(Qt::NoPen);
        p->setBrush(x.ground);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 2, -2, -2), 9, 9);
    } else if (o.state & QStyle::State_MouseOver) {
        QColor c = o.palette.color(QPalette::Highlight);
        c.setAlphaF(0.10f);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 1, -2, -1), 7, 7);
    }
    const QString letter = x.author.startsWith('@'_L1) ? x.author.mid(1) : x.author;
    p->drawPixmap(o.rect.left() + pad, o.rect.top() + pad + (x.ground.isValid() ? 3 : 0),
                  Thumbnails::self().avatar(x.photo, letter, pic, p->device()->devicePixelRatioF()));
    const QRect r = words(o.rect).translated(0, x.ground.isValid() ? 3 : 0);
    QTextDocument *d = document(i, r.width(), o);
    p->translate(r.left(), r.top() + qMax(0.0, (pic - d->size().height()) / 2));
    QAbstractTextDocumentLayout::PaintContext c;
    c.palette.setColor(QPalette::Text, x.ground.isValid() ? x.ink : o.palette.color(QPalette::Text));
    d->documentLayout()->draw(p, c);
    p->restore();
}

QString ChatDelegate::anchor(const QModelIndex &i, const QPoint &at, const QStyleOptionViewItem &o) const
{
    const QRect r = words(o.rect);
    QTextDocument *d = document(i, r.width(), o);
    return d->documentLayout()->anchorAt(QPointF(at - r.topLeft()) - QPointF(0, qMax(0.0, (pic - d->size().height()) / 2)));
}

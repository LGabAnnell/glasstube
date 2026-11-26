// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/ChatPanel.h"

#include "app/PictureFolder.h"
#include "services/Engine.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "widgets/Common.h"
#include "widgets/RichText.h"
#include "widgets/VideoCards.h"

#include <QAbstractListModel>
#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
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

namespace
{
constexpr int pic = 28, gap = 9, pad = 5;

struct Message
{
    QString id, author, photo, role, amount, note, channelId;
    QStringList badges;
    QJsonArray runs;
    QString plain;
    QColor ground, ink;
    std::shared_ptr<QTextDocument> doc;
    int width = -1;
    bool removed = false;
};

QColor roleColor(const QString &role, const QPalette &pal)
{
    const bool dark = pal.color(QPalette::Window).lightness() < 128;
    if (role == "owner"_L1)
        return dark ? QColor(255, 214, 0) : QColor(150, 110, 0);
    if (role == "moderator"_L1)
        return dark ? QColor(110, 160, 255) : QColor(40, 90, 220);
    if (role == "member"_L1)
        return dark ? QColor(80, 200, 120) : QColor(15, 130, 60);
    QColor c = pal.color(QPalette::Text);
    c.setAlphaF(0.72f);
    return c;
}
}

class ChatModel : public QAbstractListModel
{
public:
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : int(m.size()); }
    QVariant data(const QModelIndex &i, int role) const override
    {
        if (role == Qt::AccessibleTextRole || role == Qt::DisplayRole)
            return i.isValid() ? m[i.row()].author + u": "_s + m[i.row()].plain : QVariant();
        return {};
    }
    void add(const Message &x)
    {
        if (m.size() >= 500) {
            beginRemoveRows({}, 0, 99);
            m.remove(0, 100);
            endRemoveRows();
        }
        beginInsertRows({}, int(m.size()), int(m.size()));
        m << x;
        endInsertRows();
    }
    void drop(const QString &id)
    {
        for (qsizetype i = 0; i < m.size(); ++i)
            if (m[i].id == id) {
                m[i].removed = true;
                m[i].doc.reset();
                Q_EMIT dataChanged(index(int(i)), index(int(i)));
            }
    }
    void clear()
    {
        beginResetModel();
        m.clear();
        endResetModel();
    }
    /// Custom emoji and badges that just arrived: those rows are laid out again.
    void arrived(const QString &url)
    {
        for (qsizetype i = 0; i < m.size(); ++i)
            if (m[i].photo == url || (m[i].doc && m[i].doc->property("missing").toStringList().contains(url))) {
                if (m[i].photo != url)
                    m[i].doc.reset();
                Q_EMIT dataChanged(index(int(i)), index(int(i)));
            }
    }
    mutable QList<Message> m;
};

/// Picture on the left, name and words on the right; Super Chats on their own ground.
class ChatDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    const Message &at(const QModelIndex &i) const { return static_cast<const ChatModel *>(i.model())->m[i.row()]; }

    QTextDocument *document(const QModelIndex &i, int width, const QStyleOptionViewItem &o) const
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
                const QPixmap pm = Thumbs::self().raw(url);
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
    static QRect words(const QRect &row) { return row.adjusted(pad + pic + gap, pad, -pad - 4, -pad); }

    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        const auto *v = qobject_cast<const QListView *>(o.widget);
        const int w = v ? v->viewport()->width() : 300;
        return {w, qMax(pic, int(std::ceil(document(i, words(QRect(0, 0, w, 10)).width(), o)->size().height()))) + 2 * pad + (at(i).ground.isValid() ? 6 : 0)};
    }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override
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
                      Thumbs::self().avatar(x.photo, letter, pic, p->device()->devicePixelRatioF()));
        const QRect r = words(o.rect).translated(0, x.ground.isValid() ? 3 : 0);
        QTextDocument *d = document(i, r.width(), o);
        p->translate(r.left(), r.top() + qMax(0.0, (pic - d->size().height()) / 2));
        QAbstractTextDocumentLayout::PaintContext c;
        c.palette.setColor(QPalette::Text, x.ground.isValid() ? x.ink : o.palette.color(QPalette::Text));
        d->documentLayout()->draw(p, c);
        p->restore();
    }
    QString anchor(const QModelIndex &i, const QPoint &at, const QStyleOptionViewItem &o) const
    {
        const QRect r = words(o.rect);
        QTextDocument *d = document(i, r.width(), o);
        return d->documentLayout()->anchorAt(QPointF(at - r.topLeft()) - QPointF(0, qMax(0.0, (pic - d->size().height()) / 2)));
    }
};

ChatPanel::ChatPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(4, 6, 0, 0);
    m_view = new QListView;
    seeThrough(m_view);
    m_view->setSelectionMode(QAbstractItemView::NoSelection);
    m_view->setFocusPolicy(Qt::NoFocus);
    m_view->setMouseTracking(true);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setResizeMode(QListView::Adjust);
    m_model = new ChatModel(this);
    m_view->setModel(m_model);
    m_delegate = new ChatDelegate(m_view);
    m_view->setItemDelegate(m_delegate);
    m_view->viewport()->installEventFilter(this);
    col->addWidget(m_view, 1);
    m_down = flatButton("go-bottom", tr("New messages"));
    m_down->hide();
    connect(m_down, &QToolButton::clicked, this, [this] {
        m_follow = true;
        m_view->scrollToBottom();
    });
    col->addWidget(m_down, 0, Qt::AlignHCenter);
    m_note = new QLabel;
    m_note->setAlignment(Qt::AlignCenter);
    m_note->setForegroundRole(QPalette::PlaceholderText);
    m_note->setWordWrap(true);
    col->addWidget(m_note);
    auto *bar = m_view->verticalScrollBar();
    connect(bar, &QScrollBar::valueChanged, this, [this, bar](int v) {
        m_follow = v >= bar->maximum() - 40;
        if (m_follow)
            m_down->hide();
    });
    connect(bar, &QScrollBar::rangeChanged, this, [this, bar] {
        if (m_follow)
            bar->setValue(bar->maximum());
    });
    connect(&Thumbs::self(), &Thumbs::arrived, this, [this](const QString &u) {
        if (isVisible())
            m_model->arrived(u);
    });
    connect(&Engine::self(), &Engine::chat, this, [this](const QJsonObject &o) {
        if (m_open && o["key"_L1].toString() == m_key)
            add(o);
    });
    connect(&Engine::self(), &Engine::chatEnded, this, [this](const QString &key, const QString &error) {
        if (key == m_key && m_open)
            m_note->setText(error.isEmpty() ? tr("Chat has ended.") : error);
    });
}

void ChatPanel::add(const QJsonObject &o)
{
    if (o.contains("removed"_L1)) {
        m_model->drop(o["removed"_L1].toString());
        return;
    }
    Message x;
    x.id = o["id"_L1].toString();
    x.author = o["author"_L1].toString();
    x.photo = o["photo"_L1].toString();
    x.role = o["role"_L1].toString();
    x.amount = o["amount"_L1].toString();
    x.note = o["note"_L1].toString();
    x.channelId = o["channelId"_L1].toString();
    x.plain = o["text"_L1].toString();
    x.runs = o["runs"_L1].toArray();
    if (x.runs.isEmpty() && !x.plain.isEmpty())
        x.runs = {QJsonObject {{u"t"_s, x.plain}}};
    for (const auto &b : o["badges"_L1].toArray())
        x.badges << b.toString();
    if (o.contains("color"_L1)) {
        x.ground = QColor::fromRgba(QRgb(o["color"_L1].toInteger()));
        x.ink = o.contains("ink"_L1) ? QColor::fromRgba(QRgb(o["ink"_L1].toInteger())) : x.ground.lightness() > 140 ? Qt::black : Qt::white;
        x.ink.setAlpha(255);
    } else if (!x.note.isEmpty()) {
        x.ground = QColor(15, 110, 60, 200);
        x.ink = Qt::white;
    }
    m_model->add(x);
    if (!m_follow)
        m_down->show();
    m_note->clear();
}

int ChatPanel::count() const
{
    return m_model->rowCount();
}

QImage ChatPanel::grabRows() const
{
    return m_view->viewport()->grab().toImage();
}

bool ChatPanel::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::MouseMove || e->type() == QEvent::MouseButtonRelease) {
        auto *m = static_cast<QMouseEvent *>(e);
        const QModelIndex i = m_view->indexAt(m->position().toPoint());
        QStyleOptionViewItem opt;
        opt.initFrom(m_view);
        opt.rect = m_view->visualRect(i);
        opt.widget = m_view;
        const QString href = i.isValid() ? m_delegate->anchor(i, m->position().toPoint(), opt) : QString();
        const bool person = i.isValid() && m->position().x() < opt.rect.left() + pad + pic && !m_delegate->at(i).channelId.isEmpty();
        if (e->type() == QEvent::MouseMove) {
            m_view->viewport()->setCursor(href.isEmpty() && !person ? Qt::ArrowCursor : Qt::PointingHandCursor);
        } else if (m->button() == Qt::RightButton && i.isValid()) {
            auto *menu = new QMenu(this);
            menu->setAttribute(Qt::WA_DeleteOnClose);
            connect(menu->addAction(Glyphs::theme("edit-copy"), tr("Copy message")), &QAction::triggered, this,
                    [t = m_delegate->at(i).plain] { QGuiApplication::clipboard()->setText(t); });
            if (const Message &x = m_delegate->at(i); !x.channelId.isEmpty())
                connect(menu->addAction(Glyphs::theme("im-user"), tr("Open %1").arg(x.author)), &QAction::triggered, this,
                        [this, s = u"Channel:%1|%2"_s.arg(x.channelId, x.author)] { Q_EMIT openSection(s); });
            connect(menu->addAction(Glyphs::theme("view-preview", "im-user"), tr("View picture")), &QAction::triggered, this,
                    [this, photo = m_delegate->at(i).photo, name = m_delegate->at(i).author, id = m_delegate->at(i).channelId] {
                        PictureFolder::open(this, photo, name, id);
                    });
            menu->popup(m->globalPosition().toPoint());
        } else if (person && m->button() == Qt::LeftButton) {
            Q_EMIT openSection(u"Channel:%1|%2"_s.arg(m_delegate->at(i).channelId, m_delegate->at(i).author));
        } else if (!href.isEmpty()) {
            const Link l = Link::fromHref(href);
            if (l.kind == Link::Seek)
                Q_EMIT seek(l.seconds);
            else if (l.kind != Link::None)
                Links::self().open(l, m->button() == Qt::MiddleButton || m->modifiers() & Qt::ControlModifier);
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}

void ChatPanel::setKey(const QString &key)
{
    if (key == m_key)
        return;
    close();
    m_key = key;
    m_model->clear();
    m_follow = true;
    m_down->hide();
    if (isVisible())
        open();
}

void ChatPanel::open()
{
    if (m_open || m_key.isEmpty())
        return;
    m_open = true;
    m_note->setText(tr("Connecting to chat…"));
    Engine::self().call(u"chatOpen"_s, {{u"key"_s, m_key}}, this, [this](const QJsonObject &, const QString &error) {
        if (!error.isEmpty())
            m_note->setText(error);
    });
}

void ChatPanel::close()
{
    if (!m_open)
        return;
    m_open = false;
    Engine::self().call(u"chatClose"_s, {}, nullptr, {});
}

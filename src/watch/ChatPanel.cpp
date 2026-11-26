// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/ChatPanel.h"

#include "folders/PictureFolder.h"
#include "media/Thumbnails.h"
#include "theme/Glyphs.h"
#include "watch/ChatDelegate.h"
#include "watch/ChatMessage.h"
#include "watch/ChatModel.h"
#include "widgets/FlatButton.h"
#include "widgets/Links.h"
#include "widgets/SeeThrough.h"
#include "youtube/Engine.h"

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

using namespace Qt::StringLiterals;

using namespace ChatLayout;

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
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this](const QString &u) {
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

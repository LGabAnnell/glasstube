// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/CardMenu.h"

#include "app/VideoFolder.h"
#include "data/Settings.h"
#include "dialogs/DownloadDialog.h"
#include "services/Screenshot.h"
#include "theme/Glyphs.h"
#include "widgets/Common.h"
#include "widgets/VideoCards.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

namespace
{
/// An entry of it: picture and words from the left, as in a menu.
class DropEntry : public QToolButton
{
public:
    using QToolButton::QToolButton;
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 52, fontMetrics().height() + 12}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || isDown()) {
            QColor c = palette().color(QPalette::Highlight);
            c.setAlphaF(isDown() ? 0.55f : 0.38f);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
        }
        icon().paint(&p, QRect(9, (height() - 18) / 2, 18, 18));
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(rect().adjusted(36, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, text());
    }
};
}

CardDrop::CardDrop(QWidget *window, QWidget *from)
    : QWidget(window)
    , m_from(from)
{
    setAttribute(Qt::WA_DeleteOnClose);
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(5, 5, 5, 5);
    col->setSpacing(1);
    hide();
}

QToolButton *CardDrop::add(const char *icon, const QString &text)
{
    auto *b = new DropEntry;
    b->setIcon(Glyphs::theme(icon));
    b->setText(text);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setFocusPolicy(Qt::NoFocus);
    layout()->addWidget(b);
    m_entries << b;
    connect(b, &QToolButton::clicked, this, &QWidget::close, Qt::QueuedConnection);
    return b;
}

void CardDrop::openAt(const QPoint &below, int above)
{
    adjustSize();
    QWidget *w = parentWidget();
    QPoint at(qBound(4, below.x(), qMax(4, w->width() - width() - 4)), below.y());
    if (at.y() + height() > w->height() - 4)
        at.setY(qMax(4, above - height()));
    move(at);
    // What lies behind it, very soft, under a layer of the window's color.
    const QPixmap there = w->grab(geometry());
    m_behind = there.scaled(qMax(1, width() / 12), qMax(1, height() / 12), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_behind.setDevicePixelRatio(1);
    qApp->installEventFilter(this);
    show();
    raise();
}

void CardDrop::hideEvent(QHideEvent *)
{
    qApp->removeEventFilter(this);
    Q_EMIT closed();
}

bool CardDrop::eventFilter(QObject *o, QEvent *e)
{
    auto *w = qobject_cast<QWidget *>(o);
    if (e->type() == QEvent::MouseButtonPress && w && w != this && !isAncestorOf(w) && w != m_from)
        close();
    else if (e->type() == QEvent::Wheel && w && w != this && !isAncestorOf(w))
        close();
    else if ((e->type() == QEvent::Resize || e->type() == QEvent::WindowDeactivate) && o == parentWidget())
        close();
    else if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
        close();
        e->accept(); // only this
        return true;
    }
    return QWidget::eventFilter(o, e);
}

void CardDrop::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath round;
    round.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    p.setClipPath(round);
    p.fillPath(round, palette().color(QPalette::Window));
    if (!m_behind.isNull())
        p.drawPixmap(QRectF(rect()), m_behind, QRectF(m_behind.rect()));
    QColor c = palette().color(QPalette::Window);
    c.setAlphaF(0.82f);
    p.fillPath(round, c);
    p.setClipping(false);
    QColor line = palette().color(QPalette::WindowText);
    line.setAlpha(55);
    p.setPen(line);
    p.drawPath(round);
}

// ---------------------------------------------------------------- the arrow

CardMenu::CardMenu(VideoView *view)
    : QAbstractButton(view->viewport())
    , m_view(view)
{
    setFixedSize(sizeHint());
    setFocusPolicy(Qt::NoFocus); // the keyboard has the card's own menu
    setCursor(Qt::PointingHandCursor);
    setAccessibleName(tr("Transcript, comments and download"));
    hide();
    m_rest = new QTimer(this); // not by merely passing over it
    m_rest->setSingleShot(true);
    m_rest->setInterval(160);
    connect(m_rest, &QTimer::timeout, this, &CardMenu::drop);
    m_away = new QTimer(this);
    m_away->setSingleShot(true);
    m_away->setInterval(380);
    connect(m_away, &QTimer::timeout, this, &CardMenu::shut);
    connect(this, &QAbstractButton::clicked, this, &CardMenu::drop);
}

bool CardMenu::wanted()
{
    return appSettings().value("look/cardMenu", true).toBool();
}

void CardMenu::setWanted(bool on)
{
    appSettings().setValue("look/cardMenu", on);
}

void CardMenu::showFor(const QModelIndex &i)
{
    if (dropped() || (isVisible() && m_index == i))
        return;
    const Video v = i.data(VideoModel::VideoRole).value<Video>();
    if (!i.isValid() || v.kind != Video::Video_ || v.id.isEmpty() || v.upcoming || !wanted()) {
        hide();
        return;
    }
    m_index = i;
    const QRect t = VideoDelegate::thumbRect(m_view->layout(), m_view->visualRect(i));
    move(t.left() + 5, t.top() + 5); // the other corner has the preview's speaker
    show();
    raise();
}

void CardMenu::leave()
{
    m_rest->stop();
    if (!dropped())
        hide();
}

bool CardMenu::dropped() const
{
    return m_drop && m_drop->isVisible();
}

void CardMenu::shut()
{
    if (m_drop)
        m_drop->close();
}

void CardMenu::hideEvent(QHideEvent *)
{
    m_rest->stop();
    if (!isVisibleTo(m_view->viewport()) || !m_view->isVisible()) // its page went away
        shut();
}

void CardMenu::fill(QMenu *m, const Video &v, QWidget *from, const QRect &origin)
{
    connect(m->addAction(Glyphs::theme("view-list-text"), tr("Check transcript")), &QAction::triggered, from,
            [from, v, origin] { VideoFolder::open(from, v, VideoFolder::Transcript, origin); });
    connect(m->addAction(Glyphs::theme("dialog-messages"), tr("View comments")), &QAction::triggered, from,
            [from, v, origin] { VideoFolder::open(from, v, VideoFolder::Comments, origin); });
    if (v.kind == Video::Video_ && YouTube::isReal(v.id))
        connect(m->addAction(Glyphs::theme("insert-image", "image-x-generic"), tr("Save thumbnail")), &QAction::triggered, from,
                [v] { Screenshot::saveThumbnail(v); });
}

void CardMenu::drop()
{
    m_rest->stop();
    if (dropped() || !m_index.isValid() || !isVisible())
        return;
    const Video v = m_index.data(VideoModel::VideoRole).value<Video>();
    const QRect t = VideoDelegate::thumbRect(m_view->layout(), m_view->visualRect(m_index));
    const QRect origin(m_view->viewport()->mapToGlobal(t.topLeft()), t.size());
    m_drop = new CardDrop(m_view->window(), this);
    connect(m_drop->add("view-list-text", tr("Check transcript")), &QToolButton::clicked, m_view,
            [view = m_view, v, origin] { VideoFolder::open(view, v, VideoFolder::Transcript, origin); });
    connect(m_drop->add("dialog-messages", tr("View comments")), &QToolButton::clicked, m_view,
            [view = m_view, v, origin] { VideoFolder::open(view, v, VideoFolder::Comments, origin); });
    connect(m_drop->add("folder-download", tr("Download video…")), &QToolButton::clicked, m_view,
            [view = m_view, v] { DownloadDialog::ask(v, view->window()); });
    connect(m_drop, &CardDrop::entered, m_away, &QTimer::stop);
    connect(m_drop, &CardDrop::left, m_away, qOverload<>(&QTimer::start));
    connect(m_drop, &CardDrop::closed, this, [this] {
        m_away->stop();
        m_drop = nullptr;
        if (!underMouse())
            hide();
        update();
    });
    const QPoint at = mapTo(m_view->window(), QPoint(0, height() + 2));
    m_drop->openAt(at, at.y() - height() - 4);
    update();
}

void CardMenu::enterEvent(QEnterEvent *e)
{
    QAbstractButton::enterEvent(e);
    m_away->stop();
    m_rest->start();
    update();
}

void CardMenu::leaveEvent(QEvent *e)
{
    QAbstractButton::leaveEvent(e);
    m_rest->stop();
    if (dropped())
        m_away->start(); // the panel stops it when the pointer gets there
    update();
}

void CardMenu::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, underMouse() || dropped() ? 205 : 150)); // over pictures, so white on a shade
    p.drawEllipse(rect());
    p.setPen(QPen(Qt::white, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const QPointF c = QRectF(rect()).center();
    p.drawPolyline(QPolygonF {c + QPointF(-5, -2.5), c + QPointF(0, 3), c + QPointF(5, -2.5)});
}

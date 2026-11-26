// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "folders/Folder.h"

#include "app/TabPage.h"
#include "cards/CardPreview.h"
#include "theme/FrameClock.h"
#include "theme/Metrics.h"

#include <QKeyEvent>
#include <QLayout>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
using namespace Qt::StringLiterals;

namespace
{
/// The folder itself: the page behind it, blurred, under a layer of the window's color.
class Box : public QWidget
{
public:
    using QWidget::QWidget;
    const QPixmap *behind = nullptr;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath round;
        round.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
        p.setClipPath(round);
        p.fillPath(round, palette().color(QPalette::Window));
        if (behind && !behind->isNull()) {
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(
                QRectF(rect()), *behind,
                QRectF(QPointF(pos()) / parentWidget()->width() * behind->width(),
                       QSizeF(width() * behind->width() / double(parentWidget()->width()), height() * behind->height() / double(parentWidget()->height()))));
        }
        QColor c = palette().color(QPalette::Window);
        c.setAlphaF(0.80f);
        p.fillPath(round, c);
        p.setClipping(false);
        QColor line = palette().color(QPalette::WindowText);
        line.setAlpha(45);
        p.setPen(line);
        p.drawPath(round);
    }
};
}

Folder *Folder::in(const QWidget *tab)
{
    const auto all = tab ? tab->findChildren<Folder *>(Qt::FindDirectChildrenOnly) : QList<Folder *>();
    for (auto it = all.crbegin(); it != all.crend(); ++it) // the last one is on top
        if (!(*it)->m_closing)
            return *it;
    return nullptr;
}

TabPage *Folder::hostOf(QWidget *from)
{
    for (QWidget *w = from; w; w = w->parentWidget())
        if (auto *t = qobject_cast<TabPage *>(w))
            return t;
    return nullptr;
}

Folder::Folder(TabPage *host, QWidget *from, const QRect &origin)
    : QWidget(host)
    , m_host(host)
{
    CardPreview::self().stop();
    const auto all = host->findChildren<Folder *>(Qt::FindDirectChildrenOnly);
    for (auto *old : all)
        if (old != this && !old->m_closing && !(from && old->isAncestorOf(from)))
            old->close(false);
    setAttribute(Qt::WA_NoSystemBackground);
    setGeometry(host->rect());
    m_origin = origin.isValid() ? QRect(mapFromGlobal(origin.topLeft()), origin.size()) : QRect(rect().center() - QPoint(120, 60), QSize(240, 120));
    backdrop();
    auto *box = new Box(this);
    box->behind = &m_behind;
    m_box = box;
    m_box->setFocusPolicy(Qt::StrongFocus);
}

void Folder::start()
{
    m_host->installEventFilter(this);
    place();
    QWidget::show();
    raise();
    focusTarget()->setFocus();
    m_open.target = 1;
    run();
}

/// The page as it is, very soft: scaled far down and up again.
void Folder::backdrop()
{
    const QPixmap page = m_host->grab(); // this is not shown yet
    if (page.isNull())
        return;
    const QSize small = QSize(qMax(1, m_host->width() / 14), qMax(1, m_host->height() / 14));
    m_behind = page.scaled(small * 3, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                   .scaled(small * 4, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_behind.setDevicePixelRatio(1);
}

void Folder::place()
{
    setGeometry(m_host->rect());
    const int m = width() < Metrics::px(560) || height() < Metrics::px(420) ? 8 : 28;
    const QSize most(qMin(width() - 2 * m, Metrics::px(820)), qMin(height() - 2 * m, Metrics::px(860)));
    const QSize s = wanted(most).boundedTo(most);
    m_box->setGeometry(QRect(QPoint((width() - s.width()) / 2, (height() - s.height()) / 2), s));
    fit(s);
}

void Folder::run()
{
    if (FrameClock::speed() == 0) {
        m_open.snap(m_open.target);
        m_box->show();
        if (m_closing)
            deleteLater();
        update();
        return;
    }
    m_box->ensurePolished();
    m_box->layout()->activate();
    m_shot = m_box->grab();
    m_moving = true;
    m_box->hide();
    FrameClock::self().run(this, [this](double dt) {
        const bool more = m_open.step(dt) && (!m_closing || m_open.value > 0.02);
        if (!more) {
            m_moving = false;
            m_shot = {};
            if (m_closing) {
                hide();
                deleteLater();
            } else {
                m_box->show();
                if (window()->focusWidget() == nullptr || isAncestorOf(window()->focusWidget()) || m_host->isAncestorOf(window()->focusWidget()))
                    focusTarget()->setFocus();
            }
        }
        update();
        return more;
    });
}

void Folder::close(bool animate)
{
    if (m_closing)
        return;
    m_closing = true;
    CardPreview::self().stop();
    m_host->removeEventFilter(this);
    if (!animate || !isVisible()) {
        hide();
        deleteLater();
        return;
    }
    setAttribute(Qt::WA_TransparentForMouseEvents); // the page is back in use at once
    if (Folder *below = in(m_host))
        below->focusTarget()->setFocus();
    else if (QWidget *now = m_host->currentWidget())
        now->setFocus();
    m_open.target = 0;
    m_open.k = 420;
    m_open.c = 40;
    run();
}

void Folder::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const double t = qBound(0.0, m_open.value, 1.0);
    p.fillRect(rect(), QColor(0, 0, 0, int(120 * t)));
    if (!m_moving || m_shot.isNull())
        return;
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double v = m_open.value;
    const QRectF to = m_box->geometry();
    const auto mix = [v](double a, double b) { return a + (b - a) * v; };
    const QRectF r(mix(m_origin.x(), to.x()), mix(m_origin.y(), to.y()), qMax(8.0, mix(m_origin.width(), to.width())),
                   qMax(8.0, mix(m_origin.height(), to.height())));
    p.setOpacity(qBound(0.0, t * 2.2, 1.0));
    p.drawPixmap(r, m_shot, QRectF(QPointF(), QSizeF(m_shot.size())));
}

void Folder::mousePressEvent(QMouseEvent *e)
{
    if (!m_box->geometry().contains(e->pos()) && (e->button() == Qt::LeftButton || e->button() == Qt::BackButton))
        close();
    e->accept();
}

void Folder::wheelEvent(QWheelEvent *e)
{
    e->accept(); // not the page behind
}

void Folder::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        if (!escape())
            close();
        return;
    }
    QWidget::keyPressEvent(e);
}

bool Folder::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_host && e->type() == QEvent::Resize)
        place();
    else if (o == m_host && e->type() == QEvent::ChildAdded)
        QTimer::singleShot(0, this, [this] { // pages and the mini player are made while it is open
            const auto all = m_host->findChildren<Folder *>(Qt::FindDirectChildrenOnly);
            for (auto *x : all) // in the order they lie in
                x->raise();
        });
    return QWidget::eventFilter(o, e);
}

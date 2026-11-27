// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/TabBar.h"

#include "theme/Glyphs.h"
#include "theme/Motion.h"
#include "widgets/TabEnd.h"
#include "widgets/TabStrip.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QToolButton>
#include <QVariantAnimation>

TabBar::TabBar(QWidget *parent)
    : QTabBar(parent)
{
    setDocumentMode(true);
    setDrawBase(false);
    setMovable(true);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setFocusPolicy(Qt::TabFocus);
}

int TabBar::indexOfId(int id) const
{
    for (int i = 0; i < count(); ++i)
        if (idAt(i) == id)
            return i;
    return -1;
}

int TabBar::addPage(int id, const QString &title, const QIcon &icon, int at)
{
    letGo();
    m_factor[id] = 0;
    const int i = insertTab(at, icon, QString());
    setTabData(i, id);
    setTabText(i, title);
    setTabButton(i, RightSide, new TabEnd(this, id));
    animate(id, 1);
    return i;
}

/// QTabBar remembers the pressed tab by its place only, which is wrong once tabs come or go: it would go on dragging
/// one that is not there. So the button is let go of for it first.
void TabBar::letGo()
{
    if (!m_held)
        return;
    m_held = false;
    QMouseEvent e(QEvent::MouseButtonRelease, m_heldAt, mapToGlobal(m_heldAt), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QTabBar::mouseReleaseEvent(&e);
}

void TabBar::removePage(int id)
{
    letGo();
    m_closing.insert(id);
    animate(id, 0);
}

QSize TabBar::tabSizeHint(int index) const
{
    const QSize hint = QTabBar::tabSizeHint(index);
    double slots_ = 0;
    for (int i = 0; i < count(); ++i)
        slots_ += m_factor.value(idAt(i), 1);
    const double w = qBound(64.0, m_available / qMax(1.0, slots_), 220.0) * m_factor.value(idAt(index), 1);
    return {qMax(1, int(w)), hint.height()};
}

void TabBar::setAvailable(int w)
{
    if (w == m_available)
        return;
    m_available = w;
    relayout();
}

void TabBar::animate(int id, double to)
{
    if (auto *old = m_anims.take(id)) { // carry on from the current width
        old->disconnect();
        old->stop();
        old->deleteLater();
    }
    const auto step = [this, id](double v) {
        m_factor[id] = v;
        const int i = indexOfId(id);
        for (auto side : {LeftSide, RightSide})
            if (QWidget *b = i >= 0 ? tabButton(i, side) : nullptr)
                b->setVisible(v > 0.75); // keep it off the neighbours while narrow
        relayout();
    };
    const auto done = [this, id, to] {
        m_anims.remove(id);
        if (to > 0)
            return;
        m_closing.remove(id);
        m_factor.remove(id);
        if (const int i = indexOfId(id); i >= 0) {
            letGo();
            removeTab(i);
        }
    };
    const int d = Motion::ms(180);
    if (d <= 0) {
        step(to);
        done();
        return;
    }
    auto *a = new QVariantAnimation(this);
    a->setStartValue(m_factor.value(id, 1));
    a->setEndValue(to);
    a->setDuration(d);
    a->setEasingCurve(QEasingCurve::OutCubic);
    connect(a, &QVariantAnimation::valueChanged, this, [step](const QVariant &v) { step(v.toDouble()); });
    connect(a, &QVariantAnimation::finished, this, [done, a] {
        a->deleteLater();
        done();
    });
    m_anims[id] = a;
    a->start();
}

QToolButton *TabBar::speaker(int index) const
{
    auto *e = static_cast<TabEnd *>(tabButton(index, RightSide));
    return e ? e->speaker : nullptr;
}

void TabBar::setSound(int id, bool playing, bool muted)
{
    const int i = indexOfId(id);
    QToolButton *s = i >= 0 ? speaker(i) : nullptr;
    if (!s)
        return;
    s->setIcon(Glyphs::theme(muted ? "audio-volume-muted" : "audio-volume-high"));
    s->setToolTip(muted ? tr("Unmute Tab") : tr("Mute tab"));
    const bool show = playing || muted;
    if (s->isVisibleTo(s->parentWidget()) != show) {
        s->setVisible(show);
        s->parentWidget()->adjustSize();
        relayout();
    }
}

void TabBar::mousePressEvent(QMouseEvent *e)
{
    const int i = tabAt(e->position().toPoint());
    if (e->button() == Qt::LeftButton && i >= 0 && closing(idAt(i))) { // on its way out
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        m_held = true;
        m_heldAt = e->position();
    }
    QTabBar::mousePressEvent(e);
}

void TabBar::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        m_held = false;
    const int i = tabAt(e->position().toPoint());
    if (e->button() == Qt::MiddleButton && i >= 0) {
        Q_EMIT closeRequested(idAt(i));
        return;
    }
    QTabBar::mouseReleaseEvent(e);
}

void TabBar::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (tabAt(e->position().toPoint()) < 0)
        Q_EMIT newTabRequested();
    else
        QTabBar::mouseDoubleClickEvent(e);
}

void TabBar::contextMenuEvent(QContextMenuEvent *e)
{
    if (const int i = tabAt(e->pos()); i >= 0)
        Q_EMIT contextRequested(idAt(i), e->globalPos());
}

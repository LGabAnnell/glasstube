// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/SmoothScroll.h"

#include "settings/Settings.h"
#include "theme/FrameClock.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QComboBox>
#include <QScrollBar>
#include <QWheelEvent>

#include <cmath>

void SmoothScroll::install()
{
    static auto *s = new SmoothScroll(qApp);
    qApp->installEventFilter(s);
}

bool SmoothScroll::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() != QEvent::Wheel)
        return false;
    auto *view = qobject_cast<QWidget *>(o);
    auto *area = view ? qobject_cast<QAbstractScrollArea *>(view->parentWidget()) : nullptr;
    if (!area || area->viewport() != view)
        return false;
    auto *w = static_cast<QWheelEvent *>(e);
    // Touchpads already send small, continuous steps.
    if (!w->pixelDelta().isNull() || w->modifiers() || w->angleDelta().y() == 0 || w->source() != Qt::MouseEventNotSynthesized)
        return false;
    QScrollBar *bar = area->verticalScrollBar();
    if (bar->maximum() <= bar->minimum() || FrameClock::speed() == 0 || !Settings::Look::smoothScrolling.get())
        return false;
    const bool down = w->angleDelta().y() < 0;
    if ((down && bar->value() >= bar->maximum()) || (!down && bar->value() <= bar->minimum())) {
        if (!m_glides.contains(bar))
            return false; // at the end: whatever is around may scroll
    }
    if (!m_glides.contains(bar)) {
        m_glides[bar].s.snap(bar->value());
        connect(bar, &QObject::destroyed, this, [this, bar] { m_glides.remove(bar); });
        connect(bar, &QScrollBar::sliderPressed, this, [this, bar] { m_glides.remove(bar); });
    }
    Glide &g = m_glides[bar];
    const double step = qMax(48.0, area->viewport()->height() * 0.16);
    g.s.target = qBound(double(bar->minimum()), g.s.target - w->angleDelta().y() / 120.0 * step, double(bar->maximum()));
    FrameClock::self().run(bar, [this, bar](double dt) {
        const auto it = m_glides.find(bar);
        if (it == m_glides.end())
            return false;
        if (qAbs(it->s.value - bar->value()) > 3) // moved by something else meanwhile
            it->s.value = bar->value();
        it->s.target = qBound(double(bar->minimum()), it->s.target, double(bar->maximum()));
        const bool more = it->s.step(dt) && qAbs(it->s.target - it->s.value) > 0.4;
        bar->setValue(int(std::lround(more ? it->s.value : it->s.target)));
        if (!more)
            m_glides.remove(bar);
        return more;
    });
    w->accept();
    return true;
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/Glass.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <QWindow>

#include <KWindowEffects>

Glass::Glass(QWidget *window)
    : QObject(window)
    , m_window(window)
{
    setObjectName(QStringLiteral("glass"));
}

Glass *Glass::install(QWidget *window, bool enabled)
{
    auto *g = new Glass(window);
    if (!enabled)
        return g;

    // Offscreen rendering (screenshots) has no compositor: stay solid there.
    if (!KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind))
        return g;

    // Kvantum turns the attribute on itself while polishing, if its theme is translucent.
    window->ensurePolished();
    g->m_stylePaints = window->testAttribute(Qt::WA_TranslucentBackground);
    if (!g->m_stylePaints)
        window->setAttribute(Qt::WA_TranslucentBackground);
    g->m_active = true;
    window->installEventFilter(g);
    return g;
}

Glass *Glass::of(const QWidget *w)
{
    return w ? w->window()->findChild<Glass *>(QStringLiteral("glass"), Qt::FindDirectChildrenOnly) : nullptr;
}

void Glass::setAmount(int percent)
{
    percent = qBound(0, percent, 100);
    if (percent == m_amount)
        return;
    m_amount = percent;
    m_window->update();
    Q_EMIT changed();
}

QColor Glass::layer(const QPalette &p, QPalette::ColorRole role, qreal density) const
{
    QColor c = p.color(role);
    if (!m_active) {
        c.setAlphaF(1);
        return c;
    }
    const qreal t = m_amount / 100.0;
    c.setAlphaF(float(1.0 - t * (1.0 - density)));
    return c;
}

void Glass::requestBlur()
{
    if (QWindow *w = m_window->windowHandle())
        KWindowEffects::enableBlurBehind(w, m_amount > 0);
}

bool Glass::eventFilter(QObject *o, QEvent *e)
{
    if (o != m_window)
        return false;
    switch (e->type()) {
    case QEvent::Show:
    case QEvent::WinIdChange:
        // The platform surface exists only once the window is shown.
        QMetaObject::invokeMethod(this, &Glass::requestBlur, Qt::QueuedConnection);
        break;
    case QEvent::Paint:
        if (!m_stylePaints) {
            QPainter p(m_window);
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(m_window->rect(), layer(m_window->palette(), QPalette::Window, 0.45));
        }
        break;
    default:
        break;
    }
    return false;
}

GlassPane::GlassPane(QPalette::ColorRole role, qreal density, QWidget *parent)
    : QWidget(parent)
    , m_role(role)
    , m_density(density)
{
}

void GlassPane::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (const Glass *g = Glass::of(this))
        p.fillRect(rect(), g->layer(palette(), m_role, m_density));
    else
        p.fillRect(rect(), palette().color(m_role));
}

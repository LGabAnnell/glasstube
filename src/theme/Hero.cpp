// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/Hero.h"

#include "media/VideoSurface.h"
#include "theme/FrameClock.h"
#include "theme/Motion.h"
#include "theme/Spring.h"

#include <QDateTime>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include <cmath>
#include <memory>

namespace
{
struct Remembered
{
    QString id;
    QPixmap pm;
    QRect from;
    qint64 when = 0;
};

Remembered &last() // made on first use: pictures need the application to exist
{
    static auto *r = new Remembered;
    return *r;
}

QRectF mix(const QRectF &a, const QRectF &b, double t)
{
    return {a.x() + (b.x() - a.x()) * t, a.y() + (b.y() - a.y()) * t, a.width() + (b.width() - a.width()) * t, a.height() + (b.height() - a.height()) * t};
}
}

Hero::Hero(Kind k, QWidget *window)
    : QWidget(window)
    , m_kind(k)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_DeleteOnClose);
    setGeometry(window->rect());
    raise();
    show();
}

void Hero::remember(const QString &id, const QPixmap &pm, const QRect &global)
{
    last() = {id, pm, global, QDateTime::currentMSecsSinceEpoch()};
}

void Hero::enter(const QString &id, QWidget *page, const QRect &target, VideoSurface *video)
{
    if (last().id != id || last().pm.isNull() || QDateTime::currentMSecsSinceEpoch() - last().when > 700 || Motion::ms(100) == 0 || target.isEmpty())
        return;
    QWidget *win = page->window();
    auto *h = new Hero(Enter, win);
    h->m_pm = last().pm;
    h->m_from = QRectF(win->mapFromGlobal(last().from.topLeft()), last().from.size());
    h->m_to = QRectF(page->mapTo(win, target.topLeft()), target.size());
    last() = {};
    const auto leave = [h] { h->m_leaving = true; };
    connect(video, &VideoSurface::restarted, h, leave);
    connect(video, &VideoSurface::failed, h, leave);
    connect(video, &QObject::destroyed, h, &QWidget::close);
    QTimer::singleShot(Motion::ms(9000), h, leave); // never in the way for long
    auto s = std::make_shared<Spring>(0, 210, 24);
    s->target = 1;
    FrameClock::self().run(h, [h, s](double dt) {
        s->step(dt);
        h->m_t = s->value;
        if (h->m_leaving && s->value > 0.97)
            h->m_fade -= dt / 0.16;
        h->update();
        if (h->m_fade <= 0) {
            h->close();
            return false;
        }
        return true;
    });
}

void Hero::fly(QWidget *window, const QPixmap &pm, const QRect &from, const QPoint &to)
{
    if (Motion::ms(100) == 0 || pm.isNull())
        return;
    auto *h = new Hero(Fly, window);
    h->m_pm = pm;
    h->m_from = QRectF(window->mapFromGlobal(from.topLeft()), from.size());
    h->m_to = QRectF(window->mapFromGlobal(to) - QPoint(16, 9), QSizeF(32, 18));
    FrameClock::self().run(h, [h](double dt) {
        h->m_t += dt / 0.52;
        h->update();
        if (h->m_t >= 1) {
            h->close();
            return false;
        }
        return true;
    });
}

void Hero::back(QWidget *window, const QPixmap &pm, const QRect &from, const QRect &to)
{
    if (Motion::ms(100) == 0 || pm.isNull())
        return;
    auto *h = new Hero(Back, window);
    h->m_pm = pm;
    h->m_from = QRectF(window->mapFromGlobal(from.topLeft()), from.size());
    h->m_to = QRectF(window->mapFromGlobal(to.topLeft()), to.size());
    auto s = std::make_shared<Spring>(0, 260, 30);
    s->target = 1;
    FrameClock::self().run(h, [h, s](double dt) {
        s->step(dt);
        h->m_t = s->value;
        if (s->value > 0.96)
            h->m_fade -= dt / 0.14;
        h->update();
        if (h->m_fade <= 0) {
            h->close();
            return false;
        }
        return true;
    });
}

void Hero::burst(QWidget *near, const QColor &c)
{
    if (Motion::ms(100) == 0)
        return;
    auto *h = new Hero(Burst, near->window());
    h->m_from = QRectF(near->mapTo(near->window(), QPoint()), near->size());
    h->m_color = c;
    FrameClock::self().run(h, [h](double dt) {
        h->m_t += dt / 0.6;
        h->update();
        if (h->m_t >= 1) {
            h->close();
            return false;
        }
        return true;
    });
}

void Hero::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    if (m_kind == Burst) {
        const QPointF c = m_from.center() - QPointF(m_from.width() * 0.2, 0);
        const double out = 1 - std::pow(1 - m_t, 3);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 12; ++i) {
            const double a = i * 2 * M_PI / 12 + (i % 2) * 0.2, r = 10 + (i % 3 ? 26 : 36) * out, size = (i % 2 ? 2.2 : 3.4) * (1 - m_t);
            QColor col = i % 3 ? m_color : m_color.lighter(150);
            col.setAlphaF(float(1 - m_t));
            p.setBrush(col);
            p.drawEllipse(c + QPointF(std::cos(a) * r, std::sin(a) * r), size, size);
        }
        p.setBrush(Qt::NoBrush);
        QColor ring = m_color;
        ring.setAlphaF(float(0.6 * (1 - m_t)));
        p.setPen(QPen(ring, 2.5 * (1 - m_t)));
        p.drawEllipse(c, 6 + 22 * out, 6 + 22 * out);
        return;
    }
    QRectF r;
    if (m_kind == Enter || m_kind == Back) {
        r = mix(m_from, m_to, m_t);
        p.setOpacity(qBound(0.0, m_fade, 1.0));
    } else {
        const double t = m_t * m_t * (3 - 2 * m_t);
        r = mix(m_from, m_to, t);
        r.translate(0, -std::sin(t * M_PI) * 60); // in an arc
        p.setOpacity(1 - qMax(0.0, (m_t - 0.75) / 0.25));
    }
    QPainterPath clip;
    clip.addRoundedRect(r, 10, 10);
    p.setClipPath(clip);
    p.fillRect(r, Qt::black);
    p.drawPixmap(r, m_pm, m_pm.rect());
}

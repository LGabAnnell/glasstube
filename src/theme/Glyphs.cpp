// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "theme/Glyphs.h"

#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

namespace
{
QPainterPath thumb()
{
    QPainterPath p;
    p.addRoundedRect(QRectF(3, 10.5, 4, 10.5), 1, 1);
    p.moveTo(7, 11.5);
    p.lineTo(10.6, 4.6);
    p.cubicTo(11.2, 3.0, 13.8, 3.4, 13.8, 5.8);
    p.lineTo(13.2, 9.5);
    p.lineTo(18.4, 9.5);
    p.cubicTo(20.2, 9.5, 21.1, 10.9, 20.8, 12.3);
    p.lineTo(19.3, 18.7);
    p.cubicTo(19.0, 20.2, 18.0, 21, 16.6, 21);
    p.lineTo(7, 21);
    p.closeSubpath();
    return p;
}

class Engine : public QIconEngine
{
public:
    explicit Engine(Glyphs::Kind k)
        : m_kind(k)
    {
    }
    void paint(QPainter *p, const QRect &r, QIcon::Mode mode, QIcon::State state) override
    {
        const auto group = mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active;
        const QColor c = QGuiApplication::palette().color(group, QPalette::ButtonText);
        Glyphs::paint(p, m_kind, r, c, state == QIcon::On);
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(), size), mode, state);
        return pm;
    }
    QIconEngine *clone() const override { return new Engine(m_kind); }

private:
    Glyphs::Kind m_kind;
};
}

void Glyphs::paint(QPainter *p, Kind k, const QRectF &r, const QColor &c, bool filled)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->translate(r.topLeft());
    p->scale(r.width() / 24.0, r.height() / 24.0);
    QPen pen(c, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p->setPen(pen);
    switch (k) {
    case ThumbDown:
        p->translate(24, 24);
        p->rotate(180);
        [[fallthrough]];
    case ThumbUp:
        p->setBrush(filled ? QBrush(c) : Qt::NoBrush);
        p->drawPath(thumb());
        break;
    case Theater:
        p->drawRoundedRect(QRectF(2, 6, 20, 12), 2, 2);
        break;
    case TheaterExit:
        p->drawRoundedRect(QRectF(4, 5, 16, 14), 2, 2);
        p->drawLine(QPointF(14.5, 5.5), QPointF(14.5, 18.5));
        break;
    case Pip:
    case PipExit:
        p->drawRoundedRect(QRectF(2.5, 5, 19, 14), 2, 2);
        p->setBrush(k == Pip ? QBrush(c) : Qt::NoBrush);
        p->drawRoundedRect(k == Pip ? QRectF(12, 11.5, 7, 5) : QRectF(5, 7.5, 7, 5), 1, 1);
        break;
    case Captions: // a box with "CC", as on youtube.com; themes draw subtitles in too many ways
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(QRectF(2.5, 5.5, 19, 13), 2.5, 2.5);
        for (const double x : {8.6, 15.4})
            p->drawArc(QRectF(x - 2.6, 9.4, 5.2, 5.2), 50 * 16, 260 * 16);
        break;
    }
    p->restore();
}

QIcon Glyphs::icon(Kind k)
{
    return QIcon(new Engine(k));
}

QPixmap Glyphs::tinted(const QIcon &icon, int size, qreal dpr, const QColor &c)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    icon.paint(&p, QRect(0, 0, size, size));
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(QRect(0, 0, size, size), c);
    return pm;
}

QIcon Glyphs::theme(const char *name, const char *fallback)
{
    const QIcon i = QIcon::fromTheme(QString::fromLatin1(name));
    return i.isNull() && fallback ? QIcon::fromTheme(QString::fromLatin1(fallback)) : i;
}

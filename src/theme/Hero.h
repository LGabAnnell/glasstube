// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QPixmap>
#include <QPointer>
#include <QWidget>
class VideoSurface;

/// Things that fly: a thumbnail growing into the player, a card hopping into the queue, sparks.
class Hero : public QWidget
{
    Q_OBJECT
public:
    /// Remembered at the click; used if that video opens right after.
    static void remember(const QString &id, const QPixmap &pm, const QRect &global);
    /// Grows the remembered picture into `target` and keeps it there until a picture arrives.
    static void enter(const QString &id, QWidget *page, const QRect &target, VideoSurface *video);
    /// The picture hops to `global` and shrinks away.
    static void fly(QWidget *window, const QPixmap &pm, const QRect &from, const QPoint &to);
    /// The other way: a picture shrinks into its card.
    static void back(QWidget *window, const QPixmap &pm, const QRect &from, const QRect &to);
    /// A little burst of sparks around a point.
    static void burst(QWidget *near, const QColor &c);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    enum Kind { Enter, Fly, Burst, Back };
    Hero(Kind k, QWidget *window);
    Kind m_kind;
    QPixmap m_pm;
    QRectF m_from, m_to;
    QColor m_color;
    double m_t = 0, m_fade = 1;
    bool m_leaving = false;
};

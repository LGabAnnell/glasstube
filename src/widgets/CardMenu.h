// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Sample.h"

#include <QAbstractButton>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPointer>
class QMenu;
class QTimer;
class QToolButton;
class VideoView;

/// What drops down from a card: a panel inside the window, because Wayland only opens menus after a click.
class CardDrop : public QWidget
{
    Q_OBJECT
public:
    CardDrop(QWidget *window, QWidget *from);
    QToolButton *add(const char *icon, const QString &text);
    QList<QToolButton *> entries() const { return m_entries; }
    void openAt(const QPoint &below, int above); // in the window; `above` is where its lower edge goes if there is no room

Q_SIGNALS:
    void closed();
    void entered();
    void left();

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override { Q_EMIT entered(); }
    void leaveEvent(QEvent *) override { Q_EMIT left(); }
    void hideEvent(QHideEvent *) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QPointer<QWidget> m_from;
    QPixmap m_behind;
    QList<QToolButton *> m_entries;
};

/// The small arrow on a card under the pointer; resting on it drops down what can be done without opening the video.
class CardMenu : public QAbstractButton
{
    Q_OBJECT
public:
    explicit CardMenu(VideoView *view);
    static bool wanted();
    static void setWanted(bool on);
    void showFor(const QModelIndex &i);
    void leave(); // the pointer is elsewhere; stays while its panel is open
    bool dropped() const;
    CardDrop *panel() const { return m_drop; }
    QSize sizeHint() const override { return {30, 30}; }
    /// The same entries in the card's own menu.
    static void fill(QMenu *m, const Video &v, QWidget *from, const QRect &origin);

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void hideEvent(QHideEvent *) override;

private:
    void drop();
    void shut();
    VideoView *m_view;
    QPersistentModelIndex m_index;
    QPointer<CardDrop> m_drop;
    QTimer *m_rest, *m_away;
};

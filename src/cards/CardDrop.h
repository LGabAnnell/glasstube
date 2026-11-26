// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QPointer>
#include <QWidget>

class QEnterEvent;
class QEvent;
class QHideEvent;
class QObject;
class QPaintEvent;
class QPoint;
class QToolButton;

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

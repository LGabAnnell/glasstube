// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "theme/Spring.h"

#include <QPixmap>
#include <QWidget>
class TabPage;

/// A window over the page of a tab: it grows out of what was clicked, and the page stays where it was.
class Folder : public QWidget
{
    Q_OBJECT
public:
    /// The topmost one that is open in this tab.
    static Folder *in(const QWidget *tab);
    static TabPage *hostOf(QWidget *from);
    void close(bool animate = true);
    QWidget *box() const { return m_box; }

protected:
    /// `from` is anything in the tab; one opened from inside another lies on top of it, else it takes its place.
    Folder(TabPage *host, QWidget *from, const QRect &origin);
    void start(); // once it is filled
    TabPage *host() const { return m_host; }
    virtual QWidget *focusTarget() = 0;
    virtual bool escape() { return false; } // true: there was something smaller to leave
    virtual QSize wanted(const QSize &most) { return most; }
    virtual void fit(const QSize &) { } // the box has this size now
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void place();
    void backdrop();
    void run();
    TabPage *m_host;
    QRect m_origin; // in this widget
    QWidget *m_box;
    QPixmap m_behind, m_shot;
    Spring m_open {0, 330, 31};
    bool m_moving = false, m_closing = false;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QHash>
#include <QTabBar>
#include <QWidget>

class QToolButton;
class QVariantAnimation;

/// Native tabs with Chrome's behavior: shared width, grow in and shrink out,
/// middle-click closes, drag reorders, double-click on empty space adds one.
class TabBar : public QTabBar
{
    Q_OBJECT
public:
    explicit TabBar(QWidget *parent = nullptr);
    int addPage(int id, const QString &title, const QIcon &icon, int at);
    void removePage(int id);
    int indexOfId(int id) const;
    int idAt(int index) const { return index < 0 ? -1 : tabData(index).toInt(); }
    bool closing(int id) const { return m_closing.contains(id); }
    void setAvailable(int w);
    void setSound(int id, bool playing, bool muted); // shows a speaker that can be clicked
    QToolButton *speaker(int index) const;

Q_SIGNALS:
    void closeRequested(int id);
    void muteRequested(int id);
    void newTabRequested();
    void contextRequested(int id, const QPoint &global);

protected:
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override { return tabSizeHint(index); }
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void letGo();
    bool m_held = false;
    QPointF m_heldAt;
    void animate(int id, double to);
    void relayout() { setIconSize(iconSize()); } // makes QTabBar size its tabs again

    QHash<int, double> m_factor;
    QHash<int, QVariantAnimation *> m_anims;
    QSet<int> m_closing;
    int m_available = 800;
};

class TabStrip : public QWidget
{
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = nullptr);
    TabBar *bar() const { return m_bar; }

protected:
    void resizeEvent(QResizeEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    TabBar *m_bar;
    QToolButton *m_add;
};

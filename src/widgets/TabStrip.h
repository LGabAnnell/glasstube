// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "widgets/TabBar.h"

#include <QHash>
#include <QTabBar>
#include <QWidget>

class QToolButton;
class QVariantAnimation;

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

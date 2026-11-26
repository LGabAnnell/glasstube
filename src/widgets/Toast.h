// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

#include <functional>

class QLabel;
class QPaintEvent;
class QTimer;
class QToolButton;

/// Short notice at the bottom of the window, with optional Undo.
class Toast : public QWidget
{
    Q_OBJECT
public:
    explicit Toast(QWidget *window);
    void show(const QString &text, const std::function<void()> &undo);
    void settle();

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QLabel *m_text;
    QToolButton *m_undo;
    QTimer *m_timer;
    std::function<void()> m_action;
};

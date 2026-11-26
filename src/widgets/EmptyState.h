// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

#include <functional>

class QLabel;
class QPushButton;

/// Centered icon, message and hint for a page with nothing in it.
class EmptyState : public QWidget
{
    Q_OBJECT
public:
    EmptyState(const QString &icon, const QString &title, const QString &hint, QWidget *parent = nullptr);
    void set(const QString &icon, const QString &title, const QString &hint);
    void setAction(const QString &text, std::function<void()> f); // empty text hides it

private:
    QLabel *m_icon, *m_title, *m_hint;
    class QPushButton *m_button;
    std::function<void()> m_action;
};

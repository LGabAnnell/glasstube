// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

#include <functional>
class QHBoxLayout;
class QLabel;
class QTimer;
class QToolButton;

/// One row of exclusive choices; scrolls sideways when it does not fit.
class ChipBar : public QWidget
{
    Q_OBJECT
public:
    explicit ChipBar(const QStringList &names, QWidget *parent = nullptr);
    void setNames(const QStringList &names);
    QString current() const { return m_current; }
    void pick(const QString &name); // without telling
Q_SIGNALS:
    void picked(const QString &name);

protected:
    void wheelEvent(QWheelEvent *e) override;

private:
    class QScrollArea *m_area;
    QString m_current;
};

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

QToolButton *flatButton(const char *icon, const QString &text, const QString &tip = {});

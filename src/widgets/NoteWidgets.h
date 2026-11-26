// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Notes.h"

#include <QAbstractButton>
#include <QWidget>

#include <functional>
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;
class QButtonGroup;
class FlowLayout;

/// A round patch of one of the notes' colors.
class Swatch : public QAbstractButton
{
    Q_OBJECT
public:
    Swatch(int color, QWidget *parent = nullptr);
    int color() const { return m_color; }
    QSize sizeHint() const override { return {22, 22}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    int m_color;
};

/// Writing or changing a note: its moment, color, words and tags.
class NoteEditor : public QWidget
{
    Q_OBJECT
public:
    explicit NoteEditor(QWidget *parent = nullptr);
    /// A new one has no id. `now` gives the moment the time button sets.
    void begin(const Note &n, std::function<double()> now = {});
    Note note() const;
    QPlainTextEdit *edit() const { return m_text; }
    QLineEdit *tagsEdit() const { return m_tags; }
    void save();

Q_SIGNALS:
    void saved(const Note &n);
    void canceled();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void showTime();
    void suggest();
    Note m_note;
    std::function<double()> m_now;
    QToolButton *m_time;
    QButtonGroup *m_colors;
    QPlainTextEdit *m_text;
    QLineEdit *m_tags;
    QWidget *m_known;
    FlowLayout *m_knownFlow;
};

/// One note in a list: its moment, words and tags, with its color down the side.
class NoteRow : public QWidget
{
    Q_OBJECT
public:
    explicit NoteRow(const Note &n, QWidget *parent = nullptr);
    const Note &note() const { return m_note; }
    void setCurrent(bool on);
    bool editing() const;
    void startEditing();
    /// Words to find, in its text or tags; true if it has them.
    bool matches(const QString &words) const;

Q_SIGNALS:
    void seek(double seconds);
    void tagClicked(const QString &tag);

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override { startEditing(); }
    void contextMenuEvent(QContextMenuEvent *e) override;
    void enterEvent(class QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    void menu(const QPoint &global);
    Note m_note;
    QWidget *m_view;
    QToolButton *m_more;
    NoteEditor *m_editor = nullptr;
    bool m_current = false;
};

/// Removes a note, with Undo.
void removeNote(const Note &n);

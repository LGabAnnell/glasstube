// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "notes/Notes.h"

#include <QWidget>

class NoteEditor;
class QContextMenuEvent;
class QEnterEvent;
class QEvent;
class QMouseEvent;
class QPaintEvent;
class QPoint;
class QToolButton;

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

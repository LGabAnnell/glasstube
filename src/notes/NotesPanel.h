// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "notes/Notes.h"

#include <QWidget>

#include <functional>
class QLineEdit;
class QScrollArea;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;
class NoteEditor;
class NoteRow;

/// The notes of the video being watched, beside it.
class NotesPanel : public QWidget
{
    Q_OBJECT
public:
    explicit NotesPanel(QWidget *parent = nullptr);
    void setVideo(const Video &v, std::function<double()> now);
    void setPosition(double seconds);
    /// Opens a new note at `at`.
    void write(double at);
    bool writing() const;
    NoteEditor *editor() const { return m_editor; }
    QList<NoteRow *> rows() const { return m_rows; }
    QLineEdit *filter() const { return m_filter; }

Q_SIGNALS:
    void seek(double seconds);
    void writingChanged(bool on);
    void openSection(const QString &section);

private:
    void addHeader(class QVBoxLayout *col);
    void addEditor(class QVBoxLayout *col);
    void addList(class QVBoxLayout *col);
    void fill();
    void apply();
    Video m_video;
    std::function<double()> m_now;
    QToolButton *m_add;
    QLineEdit *m_filter;
    NoteEditor *m_editor;
    QStackedWidget *m_stack;
    QScrollArea *m_area;
    QVBoxLayout *m_col = nullptr;
    QList<NoteRow *> m_rows;
    double m_pos = -1;
    bool m_dirty = false;
};

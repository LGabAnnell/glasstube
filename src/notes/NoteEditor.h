// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "notes/Notes.h"

#include <QWidget>

#include <functional>

class FlowLayout;
class QButtonGroup;
class QEvent;
class QLineEdit;
class QObject;
class QPlainTextEdit;
class QToolButton;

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

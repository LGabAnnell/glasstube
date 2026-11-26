// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "notes/Notes.h"
#include "pages/Page.h"
class QComboBox;
class QLabel;
class QLineEdit;
class QScrollArea;
class QStackedWidget;
class EmptyState;
class FlowLayout;
class Swatch;

/// All notes, grouped by video.
class NotesPage : public Page
{
    Q_OBJECT
public:
    NotesPage();
    QList<Note> shown() const;

private:
    void addFilters();
    void addList();
    void connectChanges();
    void tags();
    void fill();
    void pictures();
    void exportShown(bool markdown);
    QLineEdit *m_search;
    QComboBox *m_sort;
    QList<Swatch *> m_swatches;
    QWidget *m_tagBox;
    FlowLayout *m_tagFlow;
    QStringList m_chosen;
    QStackedWidget *m_stack;
    QScrollArea *m_area;
    EmptyState *m_empty;
    QList<QLabel *> m_pictures;
};

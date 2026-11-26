// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class EmptyState;
class QComboBox;
class QEvent;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QObject;
class QPlainTextEdit;
class QPoint;
class QProgressBar;
class QStackedWidget;
class QToolButton;
class QWidget;
struct SavedTranscript;

/// The Transcripts page: kept transcripts in groups, searchable, with notes, exportable one by one or together.
class TranscriptsPage : public Page
{
public:
    TranscriptsPage();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void addHeaderTools();
    void addWorkLine();
    QWidget *buildGroupsAndList();
    QWidget *buildReader();
    QWidget *buildReaderTools();
    void connectLists();
    void copyLines();
    void editTags();
    QStringList chosen() const; // the marked transcripts, or the one that is open
    void makeGroup(const QStringList &keys);
    /// Every group with a mark for those the transcripts are in.
    void membership(QMenu *m, const QStringList &keys);
    void groupMenu(const QPoint &pos);
    void listMenu(const QPoint &pos);
    void fillGroups();
    void exportTogether(bool everything = false);
    void exportList(const QString &name, const QList<const SavedTranscript *> &list);
    void showWork();
    void fill();
    void pictures();
    void show(const QString &key, int line);
    void playAt(double s);
    static bool put(const QString &path, const SavedTranscript &t);
    void exportOne();
    void exportAll();
    QWidget *m_work, *m_right;
    QListWidget *m_groups;
    QToolButton *m_exportGroup;
    QString m_group; // a group's id, "-" for none, empty for all
    QLabel *m_workText;
    QProgressBar *m_workBar;
    QString m_key;
    QLineEdit *m_search, *m_inside;
    QComboBox *m_sort;
    QListWidget *m_list, *m_lines;
    QLabel *m_title;
    QPlainTextEdit *m_note;
    QStackedWidget *m_stack;
    EmptyState *m_empty;
};

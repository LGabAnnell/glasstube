// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

class Page;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QResizeEvent;
class QScrollArea;
class QSplitter;
class QStackedWidget;
class QTreeWidget;
class RichText;

/// A saved comment section as a table: search, sort, read and export.
class SavedCommentsView : public QWidget
{
public:
    explicit SavedCommentsView(Page *page);
    QSplitter *splitter() const { return m_split; }

private:
    QWidget *buildWorkLine();
    QWidget *buildReader();
    QWidget *buildTools();
    void connectViews();
    void copyChosen();
    void showWork();
    void fill();
    void pictures();
    void show(const QString &id);
    void build();
    bool matches(const QString &author, const QString &text) const;
    void filter();
    void exportThem(bool shownOnly);
    void resizeEvent(QResizeEvent *e) override;
    Page *m_page;
    QString m_id;
    int m_by = -1;
    bool m_down = true;
    QWidget *m_work;
    QLabel *m_workText, *m_title;
    QProgressBar *m_workBar;
    QSplitter *m_split;
    QListWidget *m_list;
    QLineEdit *m_search;
    QTreeWidget *m_tree;
    QScrollArea *m_textArea;
    RichText *m_text;
    QStackedWidget *m_stack;
};

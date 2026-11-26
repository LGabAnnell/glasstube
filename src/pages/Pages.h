// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Sample.h"
#include "theme/Glass.h"
class FlowLayout;
class QBoxLayout;
class QSplitter;
class QLabel;
class QScrollArea;
class QVBoxLayout;
class VideoView;
QLabel *heading(const QString &text, double scale);

/// Base of everything the sidebar opens: a title, header actions, and a body.
class Page : public GlassPane
{
    Q_OBJECT
public:
    explicit Page(const QString &title, QWidget *parent = nullptr);
    /// The page for a section such as "Home", "Playlist:Focus music" or "Search:cats".
    static Page *create(const QString &section);
    static QString title(const QString &section);
    static const char *icon(const QString &section);

Q_SIGNALS:
    void openVideo(const Video &v, bool newTab);
    void openSection(const QString &section);

protected:
    VideoView *grid(int layout); // scrolling, fills the body
    void addHeader(QWidget *w);
    void resizeEvent(QResizeEvent *e) override;
    /// Side by side when wide, stacked when narrow; `small` is how tall the first part is then.
    void adaptSplit(QSplitter *s, int small);
    QVBoxLayout *body() const { return m_body; }

public:
    void addVideoView(VideoView *v);

private:
    static Page *createLive(const QString &section);
    QBoxLayout *m_header;
    FlowLayout *m_actions;
    QWidget *m_actionBox;
    QVBoxLayout *m_body;
    QList<QPair<QSplitter *, int>> m_splits;
};

/// Titled groups of videos in one scrolling column.
class GroupList : public QWidget
{
    Q_OBJECT
public:
    explicit GroupList(QWidget *parent = nullptr);
    void clear();
    VideoView *add(const QString &title, const QList<Video> &videos, int layout, bool removable = false);
    void finish() { }
    void addWidget(QWidget *w);
    QScrollArea *area() const { return m_area; }
    int groups() const { return m_groups; }

private:
    QScrollArea *m_area;
    QWidget *m_box = nullptr;
    QVBoxLayout *m_col = nullptr;
    int m_groups = 0;
};

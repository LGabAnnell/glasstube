// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "folders/Folder.h"
#include "sample/Sample.h"

#include <functional>
#include <vector>
class BusyBar;
class QLabel;
class QLineEdit;
class QProgressBar;
class QToolButton;
class TabPage;
class VideoModel;
class VideoView;

/// A playlist, opened over the page it was found on like a folder. Choosing a video makes the list the queue.
class PlaylistFolder : public Folder
{
    Q_OBJECT
public:
    /// `from` is anything inside a tab; `origin` (global) is where the folder grows from.
    static PlaylistFolder *open(QWidget *from, const Video &list, const QRect &origin = {});
    static PlaylistFolder *openLocal(QWidget *from, const QString &name, const QRect &origin = {});
    static PlaylistFolder *in(const QWidget *tab);
    VideoModel *model() const { return m_model; }
    VideoView *view() const { return m_view; }
    QString title() const;
    QString lengthText() const; // "8 h 12 min · 3 h left"
    bool loading() const { return m_busyNow; }
    /// Everything in the list, then `done`.
    void loadAll(std::function<void()> done);

protected:
    QWidget *focusTarget() override;
    bool escape() override;
    void fit(const QSize &s) override;

private:
    class QLayout *buildHeading();
    QWidget *buildTools();
    VideoView *buildList();
    void connectList();
    PlaylistFolder(TabPage *host, QWidget *from, const Video &list, const QString &local, const QRect &origin);
    static PlaylistFolder *show(QWidget *from, const Video &list, const QString &local, const QRect &origin);
    void load();
    void more();
    void add(const QList<Video> &v);
    void fillLocal();
    void header();
    void filter();
    QList<Video> playable() const;
    void play(const Video &v, bool newTab);
    void playAll(bool shuffle);
    void saveTranscripts();
    void menu();

    TabPage *m_host;
    Video m_list;
    QString m_local, m_tail;
    bool m_busyNow = false, m_end = false;
    std::vector<std::function<void()>> m_whenAll;
    QLabel *m_cover, *m_title, *m_info, *m_state;
    QLineEdit *m_filter;
    BusyBar *m_busy;
    QToolButton *m_more, *m_count;
    QLabel *m_length;
    QList<QToolButton *> m_tools;
    VideoModel *m_model;
    VideoView *m_view;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QMenu>
class EmptyState;
class BusyBar;
class QProgressBar;
class QStackedWidget;
class VideoModel;
class VideoView;

/// What is new, dropping down from the bell.
class BellMenu : public QMenu
{
    Q_OBJECT
public:
    explicit BellMenu(QWidget *window);
    /// Under this, its right edge in line; `most` is how tall it may get.
    void drop(QWidget *under, int most);
    VideoModel *model() const { return m_model; }
    VideoView *view() const { return m_view; }

Q_SIGNALS:
    void openVideo(const Video &v, bool newTab);
    void openSection(const QString &section);
    void signInWanted();

private:
    void load();
    void show(int which);
    QWidget *m_box;
    BusyBar *m_busy;
    QStackedWidget *m_stack;
    VideoModel *m_model;
    VideoView *m_view;
    EmptyState *m_state;
    qint64 m_at = 0;
    bool m_loading = false;
};

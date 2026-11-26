// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sample/Sample.h"

#include <QWidget>
class QLabel;
class QStackedWidget;
class QToolButton;
class VideoModel;
class VideoView;

/// The play queue: reorder by dragging, remove, shuffle, save, clear.
class QueuePanel : public QWidget
{
    Q_OBJECT
public:
    explicit QueuePanel(QWidget *parent = nullptr);
    VideoView *view() const { return m_view; }
Q_SIGNALS:
    void openVideo(const Video &v, bool newTab);

private:
    void refresh();
    QLabel *m_count;
    VideoModel *m_model;
    VideoView *m_view;
    QStackedWidget *m_stack;
    QToolButton *m_shuffle, *m_save, *m_clear;
};

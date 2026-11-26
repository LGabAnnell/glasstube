// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class QLabel;
class QPushButton;
class QStackedWidget;
class VideoModel;
class VideoView;

/// One playlist kept on this computer, as a page.
class PlaylistPage : public Page
{
public:
    explicit PlaylistPage(const QString &name);

private:
    void fill();
    QString m_name;
    QLabel *m_cover, *m_info;
    QPushButton *m_play, *m_shuffle;
    VideoModel *m_model;
    VideoView *m_view;
    QStackedWidget *m_stack;
};

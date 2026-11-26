// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "folders/Folder.h"
#include "sample/Sample.h"
class ChipBar;
class CommentsPanel;
class QLabel;
class QStackedWidget;
class TranscriptPanel;

/// What is said in and about a video, without opening it.
class VideoFolder : public Folder
{
    Q_OBJECT
public:
    enum Part { Transcript, Comments };
    /// Null where there is no tab to lie over.
    static VideoFolder *open(QWidget *from, const Video &v, Part part, const QRect &origin = {});
    static VideoFolder *in(const QWidget *tab);
    void show(Part part);
    Part part() const { return m_part; }
    TranscriptPanel *transcript() const { return m_transcript; }
    CommentsPanel *comments() const { return m_comments; }

protected:
    QWidget *focusTarget() override;
    bool escape() override;
    void fit(const QSize &s) override;

private:
    VideoFolder(TabPage *host, QWidget *from, const Video &v, Part part, const QRect &origin);
    void header();
    void play(double at);
    Video m_video;
    Part m_part = Transcript;
    bool m_asked[2] = {false, false};
    QLabel *m_cover, *m_title, *m_info;
    ChipBar *m_chips;
    QStackedWidget *m_stack;
    TranscriptPanel *m_transcript;
    CommentsPanel *m_comments;
};

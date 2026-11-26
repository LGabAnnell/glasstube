// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "player/FloatingPanel.h"
#include "sponsorblock/SponsorContrib.h"
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class SponsorSkipper;
class VideoSurface;

/// Marking parts of a video for SponsorBlock, checking them, sending them; voting on the parts others marked.
class SegmentPanel : public FloatingPanel
{
    Q_OBJECT
public:
    SegmentPanel(VideoSurface *video, SponsorSkipper *skipper, QWidget *overlay);
    void setVideo(const QString &id);
    /// ";": the first press starts a part where the video is, the next one ends it.
    void mark();
    void open();
    const QList<SponsorContrib::Draft> &drafts() const { return m_drafts; }
    void setDrafts(const QList<SponsorContrib::Draft> &d);
    QPushButton *submitButton() const { return m_submit; }
    QString status() const;
    void submit(bool asked = false);
    void preview(int draft);
    static QString timeText(double seconds); // "1:23.4"
    static double parseTime(const QString &text); // < 0 if it is not a time

Q_SIGNALS:
    void submitted(int count);

private:
    void fill();
    QLayout *buildHead();
    QWidget *buildLists();
    void followPosition();
    void fillMine();
    static void clearLayout(class QLayout *layout);
    QWidget *buildDraftCard(int k);
    QLayout *buildDraftKind(int k);
    void setDraftKind(int k, const QString &category);
    QLayout *buildDraftTimes(int k);
    void addTimeField(class QHBoxLayout *row, int k, bool start);
    void setDraftTime(int k, bool start, const QString &text);
    void fillTheirs();
    QWidget *buildSegmentRow(const Segment &s);
    class QToolButton *buildVoteButton(const Segment &s, bool up);
    QToolButton *buildKindButton(const Segment &s);
    void changed(); // drafts edited: the bar and the button follow
    void say(const QString &text);
    void place();
    VideoSurface *m_video;
    SponsorSkipper *m_skipper;
    QString m_id;
    QList<SponsorContrib::Draft> m_drafts;
    QVBoxLayout *m_mine, *m_theirs;
    QWidget *m_mineBox, *m_theirsBox;
    QLabel *m_theirsTitle, *m_status;
    QPushButton *m_submit;
    QScrollArea *m_area;
    double m_previewFrom = -1, m_previewTo = -1;
    bool m_sending = false;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "sponsorblock/SponsorContrib.h"

#include <QWidget>
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class SponsorSkipper;
class VideoSurface;

/// Marking parts of a video for SponsorBlock, checking them, sending them; voting on the parts others marked.
class SegmentPanel : public QWidget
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

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *) override { }
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *) override { }

private:
    void fill();
    void fillMine();
    void fillTheirs();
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
    QPoint m_from;
    double m_previewFrom = -1, m_previewTo = -1;
    bool m_sending = false;
};

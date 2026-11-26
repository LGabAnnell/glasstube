// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"
#include "shorts/ShortFace.h"
#include "shorts/ShortsView.h"

#include <QWidget>

class QResizeEvent;
class VideoSurface;

/// One Short: the video with its words, progress and play state drawn over it.
class ShortCell : public QWidget
{
    Q_OBJECT
public:
    explicit ShortCell(QWidget *parent);
    void assign(int index, const Video &v);
    void setActive(bool on); // the one being watched; others stay paused on their first picture
    int index() const { return m_index; }
    const Video &video() const { return m_video; }
    VideoSurface *surface() const { return m_surface; }
    bool ready() const { return m_ready; } // a picture is there
    void forget()
    {
        m_index = -1;
        m_video = {};
    }
    void setSpeedNow(double s);
    void flash(); // play/pause symbol

Q_SIGNALS:
    void finished();
    void unplayable(); // removed, private, or not for this country
    void pictured();
    void channelClicked();

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    friend class ShortFace;
    friend class ShortsView;
    void load();
    int m_index = -1, m_retries = 0;
    Video m_video;
    bool m_active = false, m_ready = false;
    double m_poster = 1, m_flash = 0;
    QString m_error;
    VideoSurface *m_surface;
    class ShortFace *m_face;
};

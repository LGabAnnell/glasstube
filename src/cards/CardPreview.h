// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "media/VideoSurface.h"
#include "sample/Sample.h"

#include <QObject>
#include <QPersistentModelIndex>
#include <QPointer>
class VideoView;

/// The real video, playing silently in the card under the pointer. One at a time.
class CardPreview : public QObject
{
    Q_OBJECT
public:
    static CardPreview &self();
    static bool enabled(); // the setting, and not on a metered connection
    static bool wanted();
    static void setWanted(bool on);
    void start(VideoView *view, const QModelIndex &i);
    void stop();
    bool showing() const;
    const VideoSurface *surface() const { return m_surface; }
    /// Where it has got to, for opening the video there. 0 if it is not this video.
    double position(const QString &id) const;
    /// The pointer moved in the view; scrubs along the lower edge.
    void hover(const QPoint &at);
    /// True if the click was for the speaker.
    bool click(const QPoint &at);

private:
    CardPreview() = default;
    void place();
    QPointer<VideoSurface> m_surface;
    QPointer<QWidget> m_faceWidget;
    class PreviewFace *face() const;
    VideoView *view() const;
    QPointer<QWidget> m_viewWidget;
    QPersistentModelIndex m_index;
    Video m_video;
    int m_request = 0;
    friend class PreviewFace;
};

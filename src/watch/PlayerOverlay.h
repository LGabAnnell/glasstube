// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "services/Storyboard.h"
#include "services/YouTube.h"
#include "watch/Captions.h"
#include "watch/CommentsPanel.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QPainterPath>
#include <QTimer>
#include <QVariantAnimation>

#include <functional>

class QMenu;
class SeekBar;
class VideoSurface;

/// One control drawn over the video. Follows the overlay's fade.
class OverlayButton : public QAbstractButton
{
    Q_OBJECT
public:
    using Paint = std::function<void(QPainter *, const QRectF &)>;
    OverlayButton(const qreal *fade, const QString &tip, Paint glyph, QWidget *parent);
    QSize sizeHint() const override { return {40, 40}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    const qreal *m_fade;
    Paint m_glyph;
};

/// Horizontal volume slider that grows out beside the speaker button.
class OverlaySlider : public QWidget
{
    Q_OBJECT
public:
    OverlaySlider(const qreal *fade, QWidget *parent);
    void setValue(int v)
    {
        m_value = v;
        update();
    }
Q_SIGNALS:
    void moved(int value);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override { apply(e); }
    void mouseMoveEvent(QMouseEvent *e) override;

private:
    void apply(QMouseEvent *e);
    const qreal *m_fade;
    int m_value = 100;
};

/// The youtube.com-style control layer: bar, seek preview, feedback and mouse handling.
class PlayerOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit PlayerOverlay(VideoSurface *video);

    void setVideo(const Video &v, const QList<Chapter> &chapters);
    void setModes(bool theater, bool fullscreen);
    void setPip(bool on);
    void setInfo(const VideoInfo &info); // chapters and qualities, once known
    /// The last picture stays until the next video has one.
    void hold(const QImage &frame);
    void setTimed(const QList<TimedComment> &list);
    void captionSize(int d);
    void captionOpacity(bool window);
    void toggleTimed(); // comments over the video
    void togglePicture(); // zoom, position, colors
    void takeScreenshot();
    class PicturePanel *picturePanel() const { return m_picture; }
    const QPainterPath &heatLine() const { return m_heatLine; }
    /// Where one wrote something, in its color.
    struct Mark
    {
        double time;
        QColor color;
        QString text;
    };
    void setMarks(const QList<Mark> &list);
    const QList<Mark> &marks() const { return m_marks; }
    void setStoryboard(const Storyboard &s) { m_board = s; }
    Captions &captions() { return m_captions; }
    /// Languages that can be chosen, and the one showing.
    void setCaptionTracks(const QMap<QString, QString> &tracks, const QString &current);
    void setSegments(const QList<Segment> &s);
    /// A button above the bar, such as "Skip: Sponsor". 0 ms keeps it until hidden.
    void offer(const QString &text, int ms, std::function<void()> action);
    void hideOffer();
    QString offerText() const { return m_offerText; }
    void takeOffer();
    bool scrubbing() const;
    bool autoplay() const { return m_autoplay; }
    void setAutoplay(bool on);

    // The same operations the shortcuts use; each shows its feedback.
    void togglePlay();
    void skip(double seconds);
    void seekFraction(double f);
    void changeVolume(int delta);
    void toggleMute();
    void changeSpeed(int direction);
    void toggleCaptions();
    void jumpChapter(int direction);
    void frame(bool forward);
    QString feedbackText() const { return m_feedbackText; }
    bool controlsShown() const { return m_shown; }
    void wake();

Q_SIGNALS:
    void nextRequested();
    void previousRequested();
    void theaterRequested();
    void fullscreenRequested();
    void pipRequested();
    void closeRequested(); // picture in picture
    void sponsorSettingsChanged();
    void panelRequested();
    void dislikeSettingChanged();
    void chaptersRequested();
    void captionTrackRequested(const QString &code);
    void menuRequested(const QPoint &globalPos);
    void noteRequested();
    void segmentsRequested(); // SponsorBlock: mark and vote
    void markRequested();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override { layoutBar(); }
    bool event(QEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    enum Feedback { None, Center, Left, Right, Top };
    void feedback(Feedback f, const QString &text, const QIcon &icon = {});
    void layoutBar();
    void sync();
    void setShown(bool on);
    void expandVolume(bool on);
    void openSettings();
    OverlayButton *button(const QString &tip, OverlayButton::Paint glyph);
    QString chapterAt(double t) const;
    void paintPreview(QPainter *p);
    QRectF picture() const;
    void paintHeat(QPainter *p);
    QList<QPair<double, double>> m_heat;
    QPainterPath m_heatLine;
    double m_heatFor = 0;
    QSize m_heatSize;
    int heatHeight() const;
    class PicturePanel *m_picture = nullptr;
    OverlayButton *m_shot, *m_lookButton, *m_note;
    VideoInfo m_full_;
    QList<Mark> m_marks;
    bool m_panning = false;
    double m_flash = 0;
    void paintTimed(QPainter *p);
    void captionOptions(QMenu *m);
    void captionMenu(class QMenu *m);

    VideoSurface *m_video;
    Video m_info;
    QList<Chapter> m_chapters;
    qreal m_fade = 1, m_volumeOpen = 0, m_feedbackT = 1;
    QVariantAnimation m_fadeAnim, m_volumeAnim, m_feedbackAnim;
    QTimer m_hide, m_hold;
    SeekBar *m_seek;
    OverlayButton *m_prev, *m_play, *m_next, *m_mute, *m_auto, *m_cc, *m_gear, *m_theater, *m_full, *m_pip, *m_close, *m_offer, *m_chapterButton;
    OverlaySlider *m_volume;
    QList<QRect> m_pills;
    QRect m_timeRect;
    bool m_shown = true, m_isTheater = false, m_isFull = false, m_isPip = false, m_autoplay = true, m_remaining = false, m_menuOpen = false;
    bool m_pressed = false, m_fast = false, m_afterDouble = false;
    double m_speedBefore = 1, m_skipTotal = 0;
    QElapsedTimer m_skipClock;
    Feedback m_feedback = None;
    QString m_offerText;
    std::function<void()> m_offerAction;
    QTimer m_offerTimer, m_spin;
    QList<int> m_heights;
    Storyboard m_board;
    QImage m_held;
    double m_heldAlpha = 0;
    Captions m_captions;
    QList<TimedComment> m_timed;
    bool m_showTimed = false;
    int m_timedAt = -1;
    double m_timedIn = 0;
    QMap<QString, QString> m_tracks;
    QString m_track;
    QRectF m_captionBox;
    int m_captionKey = 0;
    bool m_captionDrag = false;
    QPixmap m_seekFrame;
    QVariantAnimation m_seekFade;
    qreal m_seekFrameAlpha = 0;
    QPointF m_dragFrom;
    QPoint m_pressAt;
    QString m_feedbackText, m_lastChapter;
    double m_lastDuration = 0;
    QIcon m_feedbackIcon;
};

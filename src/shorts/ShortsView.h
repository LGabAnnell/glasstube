// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Sample.h"
#include "theme/Spring.h"

#include <QImage>
#include <QPixmap>
#include <QWidget>
class CommentsPanel;
class QLabel;
class QPushButton;
class QToolButton;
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

/// Shorts, one at a time: the next one peeks in, everything moves on springs, comments slide in beside.
class ShortsView : public QWidget
{
    Q_OBJECT
public:
    explicit ShortsView(QWidget *parent = nullptr);
    static void setSampleClip(const QString &file);
    static QString sampleClip();
    /// The list to show next, for a page about to be made.
    static void hand(const QList<Video> &list, int at);
    static QPair<QList<Video>, int> take();

    void setList(const QList<Video> &list, int at); // continues with the feed
    void loadFeed();
    int at() const { return m_at; }
    const QList<Video> &items() const { return m_items; }
    ShortCell *current() const;
    bool commentsOpen() const { return m_commentsOpen; }
    void showComments(bool on);
    void step(int d);
    void togglePlay();

Q_SIGNALS:
    void openVideo(const Video &v, bool newTab);
    void openSection(const QString &section);

protected:
    bool event(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void paintEvent(QPaintEvent *e) override;

private:
    void layoutAll();
    void animate();
    void settle(int target);
    void fillCells();
    void arrived(); // at another Short
    void drop(ShortCell *c);
    void more();
    void details();
    void rate(bool up);
    void menu();
    bool signedIn();
    QRectF videoRect() const;
    QList<Video> m_items;
    int m_at = 0;
    static constexpr int Cells = 4; // before, here, next and the one after
    ShortCell *m_cells[Cells];
    class ChipBar *m_sources;
    bool m_isFeed = false, m_subs = false;
    int m_feedRound = 0, m_from = 0;
    void chooseSource(bool subscriptions);
    void got(const QList<Video> &list);
    Spring m_pos {0, 260, 30}, m_panel {0, 260, 30};
    QWidget *m_actions;
    QToolButton *m_like, *m_dislike, *m_talk, *m_save, *m_share, *m_more;
    QToolButton *m_channel;
    QPushButton *m_subscribe;
    CommentsPanel *m_comments;
    QWidget *m_sheet;
    QLabel *m_state;
    bool m_commentsOpen = false, m_loading = false, m_drag = false, m_moved = false, m_wasPlaying = true, m_holding = false, m_seekDrag = false;
    QString m_token, m_shownFor, m_detailsFor, m_channelId, m_channelImage;
    bool m_subscribed = false, m_endless = true;
    QPointF m_press;
    double m_pressPos = 0, m_wheel = 0;
    qint64 m_lastStep = 0;
    void release();
    class QTimer *m_release;
    class QTimer *m_rest, *m_hold, *m_snap;
};

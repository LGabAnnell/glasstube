// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Sample.h"
#include "theme/Spring.h"

#include <QAbstractListModel>
#include <QListView>
#include <QStyledItemDelegate>

/// Ctrl+wheel and Ctrl+0 change the size of every card at once.
class CardSize : public QObject
{
    Q_OBJECT
public:
    static CardSize &self();
    void change(double factor); // 0 resets
Q_SIGNALS:
    void changed();
};

class VideoModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { VideoRole = Qt::UserRole, StartRole, CurrentRole, RemovableRole };
    using QAbstractListModel::QAbstractListModel;
    void setVideos(const QList<Video> &v);
    void append(const QList<Video> &v);
    void insert(int row, const QList<Video> &v);
    void removeAt(int row);
    const QList<Video> &videos() const { return m_videos; }
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_videos.size()); }
    QVariant data(const QModelIndex &i, int role) const override;

    void setRemovable(bool on) { m_removable = on; }
    void setReorderable(bool on) { m_reorderable = on; }
    void setCurrent(int row);
    Qt::ItemFlags flags(const QModelIndex &i) const override;
    Qt::DropActions supportedDropActions() const override { return Qt::MoveAction; }
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &l) const override;
    bool dropMimeData(const QMimeData *d, Qt::DropAction a, int row, int column, const QModelIndex &parent) override;

Q_SIGNALS:
    void moved(int from, int to);

private:
    QList<Video> m_videos;
    bool m_removable = false, m_reorderable = false;
    int m_current = -1;
};

/// A list that shows the glass behind it and reports how a video should open.
class VideoView : public QListView
{
    Q_OBJECT
public:
    enum Layout { Grid, Portrait, Compact, People }; // People: small round pictures
    VideoView(Layout layout, QWidget *parent = nullptr);

    Layout layout() const { return m_layout; }
    /// Grow to show every item instead of scrolling (inside a scrolling page).
    void setFitContents(bool on);
    void refit();
    /// One row that scrolls sideways.
    void setShelf(bool on);
    bool shelf() const { return m_shelf; }
    void slide(int direction);
    void setModel(QAbstractItemModel *m) override;

Q_SIGNALS:
    void openVideo(const Video &v, bool newTab);
    void rowOpened(int row); // just before openVideo
    void removeRequested(int row);
    void openSection(const QString &section);

protected:
    void wheelEvent(QWheelEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void currentChanged(const QModelIndex &now, const QModelIndex &before) override;
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void open(const Video &v, bool newTab);
    void fit();
    void animate();
    void leaveHover();
    void lookAhead();
    class QTimer *m_ahead;
    class CardMenu *m_menu = nullptr;

public:
    /// 0..1 for how far a card has risen, where the pointer is on it (-1..1), and how far it has appeared.
    double lift(const QModelIndex &i) const;
    QPointF tilt(const QModelIndex &i) const { return i == m_hovered ? QPointF(m_tiltX.value, m_tiltY.value) : QPointF(); }
    double pressed(const QModelIndex &i) const { return i == m_pressed || i == m_hovered ? m_press.value : 0; }
    double appeared(const QModelIndex &i) const;
    class CardMenu *cardMenu() const { return m_menu; }
    void noteWaiting() { m_waiting = true; } // a picture has not arrived: keep the shimmer going

private:
    Spring m_lift {0, 300, 24}, m_fall {0, 300, 30}, m_tiltX {0, 160, 20}, m_tiltY {0, 160, 20}, m_press {0, 700, 34};
    QPersistentModelIndex m_fallen;
    QList<QPair<int, double>> m_born; // first row, when
    bool m_waiting = false;
    double m_shimmer = 0;
    Layout m_layout;
    bool m_fit = false, m_shelf = false;
    Spring m_slide {0, 170, 26};
    class QTimer *m_hover, *m_preview;
    QPersistentModelIndex m_hovered;
    QPersistentModelIndex m_pressed;
};

/// Grid cards and compact rows (thumbnail left), as used in Next, Queue and Chapters.
class VideoDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    VideoDelegate(VideoView::Layout layout, QObject *parent);
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override;
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override;

    static QRect removeRect(const QRect &item);
    static QRect thumbRect(VideoView::Layout l, const QRect &item);

private:
    VideoView::Layout m_layout;
};

void seeThrough(QAbstractScrollArea *v);

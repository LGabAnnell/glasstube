// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/CardDrop.h"
#include "sample/Sample.h"

#include <QAbstractButton>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPointer>
class QMenu;
class QTimer;
class QToolButton;
class VideoView;

/// The small arrow on a card under the pointer; resting on it drops down what can be done without opening the video.
class CardMenu : public QAbstractButton
{
    Q_OBJECT
public:
    explicit CardMenu(VideoView *view);
    static bool wanted();
    static void setWanted(bool on);
    void showFor(const QModelIndex &i);
    void leave(); // the pointer is elsewhere; stays while its panel is open
    bool dropped() const;
    CardDrop *panel() const { return m_drop; }
    QSize sizeHint() const override { return {30, 30}; }
    /// The same entries in the card's own menu.
    static void fill(QMenu *m, const Video &v, QWidget *from, const QRect &origin);

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void hideEvent(QHideEvent *) override;

private:
    void drop();
    void shut();
    VideoView *m_view;
    QPersistentModelIndex m_index;
    QPointer<CardDrop> m_drop;
    QTimer *m_rest, *m_away;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/VideoModel.h"
#include "cards/VideoView.h"

#include <QWidget>
class QToolButton;

/// A titled row of cards that moves sideways.
class Shelf : public QWidget
{
    Q_OBJECT
public:
    Shelf(const QString &title, VideoView::Layout layout, QWidget *parent = nullptr);
    void setVideos(const QList<Video> &v);
    void append(const QList<Video> &v);
    int count() const { return int(m_model->videos().size()); }
    VideoView *view() const { return m_view; }
    VideoModel *model() const { return m_model; }
    /// "See all" at the end of the title row.
    QToolButton *more(const QString &text);

Q_SIGNALS:
    void nearEnd();

protected:
    void enterEvent(QEnterEvent *) override { arrows(); }
    void resizeEvent(QResizeEvent *e) override;

private:
    void arrows();
    VideoView *m_view;
    VideoModel *m_model;
    QToolButton *m_left, *m_right, *m_more;
};

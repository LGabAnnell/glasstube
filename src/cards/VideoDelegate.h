// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/VideoView.h"

#include <QStyledItemDelegate>

class QModelIndex;
class QObject;
class QPainter;
class QStyleOptionViewItem;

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

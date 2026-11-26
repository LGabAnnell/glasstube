// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "watch/ChatMessage.h"

#include <QStyledItemDelegate>

struct Message;
class QModelIndex;
class QPainter;
class QPoint;
class QStyleOptionViewItem;
class QTextDocument;

/// Picture on the left, name and words on the right; Super Chats on their own ground.
class ChatDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    const Message &at(const QModelIndex &i) const;

    QTextDocument *document(const QModelIndex &i, int width, const QStyleOptionViewItem &o) const;
    static QRect words(const QRect &row);

    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override;
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override;
    QString anchor(const QModelIndex &i, const QPoint &at, const QStyleOptionViewItem &o) const;
};

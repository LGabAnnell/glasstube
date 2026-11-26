// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "watch/ChatMessage.h"

#include <QAbstractListModel>

class QModelIndex;

/// The messages of a live chat, newest last, as they arrive.
class ChatModel : public QAbstractListModel
{
public:
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &p = {}) const override;
    QVariant data(const QModelIndex &i, int role) const override;
    void add(const Message &x);
    void drop(const QString &id);
    void clear();
    /// Custom emoji and badges that just arrived: those rows are laid out again.
    void arrived(const QString &url);
    mutable QList<Message> m;
};

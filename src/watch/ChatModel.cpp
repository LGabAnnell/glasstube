// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/ChatModel.h"

#include "watch/ChatMessage.h"
#include "watch/ChatPanel.h"

#include <QAbstractListModel>
#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <memory>

using namespace Qt::StringLiterals;
using namespace ChatLayout;

int ChatModel::rowCount(const QModelIndex &p) const
{
    return p.isValid() ? 0 : int(m.size());
}

QVariant ChatModel::data(const QModelIndex &i, int role) const
{
    if (role == Qt::AccessibleTextRole || role == Qt::DisplayRole)
        return i.isValid() ? m[i.row()].author + u": "_s + m[i.row()].plain : QVariant();
    return {};
}

void ChatModel::add(const Message &x)
{
    if (m.size() >= 500) {
        beginRemoveRows({}, 0, 99);
        m.remove(0, 100);
        endRemoveRows();
    }
    beginInsertRows({}, int(m.size()), int(m.size()));
    m << x;
    endInsertRows();
}

void ChatModel::drop(const QString &id)
{
    for (qsizetype i = 0; i < m.size(); ++i)
        if (m[i].id == id) {
            m[i].removed = true;
            m[i].doc.reset();
            Q_EMIT dataChanged(index(int(i)), index(int(i)));
        }
}

void ChatModel::clear()
{
    beginResetModel();
    m.clear();
    endResetModel();
}

void ChatModel::arrived(const QString &url)
{
    for (qsizetype i = 0; i < m.size(); ++i)
        if (m[i].photo == url || (m[i].doc && m[i].doc->property("missing").toStringList().contains(url))) {
            if (m[i].photo != url)
                m[i].doc.reset();
            Q_EMIT dataChanged(index(int(i)), index(int(i)));
        }
}

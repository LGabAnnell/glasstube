// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/VideoModel.h"

#include "folders/PlaylistFolder.h"
#include "library/Library.h"

#include <QClipboard>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>

using namespace Qt::StringLiterals;

void VideoModel::setVideos(const QList<Video> &v)
{
    beginResetModel();
    m_videos = v;
    endResetModel();
}

void VideoModel::append(const QList<Video> &v)
{
    if (v.isEmpty())
        return;
    beginInsertRows({}, int(m_videos.size()), int(m_videos.size() + v.size()) - 1);
    m_videos += v;
    endInsertRows();
}

void VideoModel::insert(int row, const QList<Video> &v)
{
    if (v.isEmpty())
        return;
    row = qBound(0, row, int(m_videos.size()));
    beginInsertRows({}, row, row + int(v.size()) - 1);
    for (qsizetype i = 0; i < v.size(); ++i)
        m_videos.insert(row + i, v[i]);
    endInsertRows();
}

void VideoModel::removeAt(int row)
{
    if (row < 0 || row >= m_videos.size())
        return;
    beginRemoveRows({}, row, row);
    m_videos.removeAt(row);
    endRemoveRows();
}

QVariant VideoModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid())
        return {};
    const Video &v = m_videos[i.row()];
    switch (role) {
    case Qt::DisplayRole:
        return v.title;
    case Qt::ToolTipRole:
        return v.title;
    case Qt::AccessibleTextRole:
        return u"%1, %2, %3"_s.arg(v.title, v.channel, v.views);
    case VideoRole: {
        if (v.watched > 0 || v.kind != Video::Video_)
            return QVariant::fromValue(v);
        Video x = v; // how far it was watched here
        x.watched = Library::self().fraction(v.id);
        return QVariant::fromValue(x);
    }
    case RemovableRole:
        return m_removable;
    case CurrentRole:
        return i.row() == m_current;
    default:
        return {};
    }
}

void VideoModel::setCurrent(int row)
{
    if (m_current == row)
        return;
    const int before = std::exchange(m_current, row);
    for (const int r : {before, row})
        if (r >= 0 && r < rowCount())
            Q_EMIT dataChanged(index(r), index(r), {CurrentRole});
}

Qt::ItemFlags VideoModel::flags(const QModelIndex &i) const
{
    if (!i.isValid())
        return m_reorderable ? Qt::ItemIsDropEnabled : Qt::NoItemFlags;
    const auto f = QAbstractListModel::flags(i);
    return m_reorderable ? f | Qt::ItemIsDragEnabled : f;
}

QStringList VideoModel::mimeTypes() const
{
    return {rowMime};
}

QMimeData *VideoModel::mimeData(const QModelIndexList &l) const
{
    if (l.isEmpty())
        return nullptr;
    auto *d = new QMimeData;
    d->setData(rowMime, QByteArray::number(l.first().row()));
    return d;
}

bool VideoModel::dropMimeData(const QMimeData *d, Qt::DropAction, int row, int, const QModelIndex &parent)
{
    if (!m_reorderable || !d->hasFormat(rowMime))
        return false;
    Q_EMIT moved(d->data(rowMime).toInt(), row >= 0 ? row : parent.isValid() ? parent.row() : rowCount());
    return false; // already moved; the view must not remove the source row
}

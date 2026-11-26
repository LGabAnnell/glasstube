// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QAbstractListModel>

class QMimeData;
class QModelIndex;

/// The videos of a list or grid, for VideoView. Can let the user remove and reorder them.
class VideoModel : public QAbstractListModel
{
    Q_OBJECT
public:
    /// What a card being dragged to a new place in its list carries.
    static inline const QString rowMime = QStringLiteral("application/x-glasstube-row");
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

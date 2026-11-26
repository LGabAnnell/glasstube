// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"

#include <QWidget>

class QScrollArea;
class QVBoxLayout;
class VideoView;

/// Titled groups of videos in one scrolling column.
class GroupList : public QWidget
{
    Q_OBJECT
public:
    explicit GroupList(QWidget *parent = nullptr);
    void clear();
    VideoView *add(const QString &title, const QList<Video> &videos, int layout, bool removable = false);
    void finish() { }
    void addWidget(QWidget *w);
    QScrollArea *area() const { return m_area; }
    int groups() const { return m_groups; }

private:
    QScrollArea *m_area;
    QWidget *m_box = nullptr;
    QVBoxLayout *m_col = nullptr;
    int m_groups = 0;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "model/Video.h"
#include "pages/Page.h"

class FeedView;
class QComboBox;

/// YouTube search, with its filters.
class LiveSearchPage : public Page
{
public:
    explicit LiveSearchPage(const QString &query);

private:
    /// YouTube puts few or none among the first results; some always belong there.
    void playlists(const QString &query);
    void mixIn();
    int m_round = 0;
    QList<Video> m_lists;
    QList<QComboBox *> m_filters;
    FeedView *m_feed;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/VideoView.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"

/// A page that is one of the engine's feeds, loading more while scrolling.
class FeedPage : public Page
{
public:
    FeedPage(const QString &title, const QString &name, VideoView::Layout layout, FeedView::Mode mode, bool account = false);
    using Page::addHeader;
    FeedView *feed;
};

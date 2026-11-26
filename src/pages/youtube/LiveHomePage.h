// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "cards/VideoView.h"
#include "model/Video.h"
#include "pages/Page.h"

#include <QPointer>

class FeedView;
class QShowEvent;
class Shelf;

/// YouTube's own rows, and around them what can be picked up again, Shorts, and picks from what was watched here.
class LiveHomePage : public Page
{
public:
    LiveHomePage();

protected:
    void showEvent(QShowEvent *e) override;

private:
    static bool on(const char *key);
    Shelf *shelf(const QString &title, VideoView::Layout layout);
    static void add(Shelf *s, const QList<Video> &v);
    void refreshContinue();
    void begin();
    void moreShorts();
    /// "Because you watched X", and the best of the channels watched most.
    void picks();
    void different();
    FeedView *m_feed;
    QPointer<Shelf> m_continue, m_shorts, m_next;
    QString m_token;
    bool m_asking = false, m_stale = false;
};

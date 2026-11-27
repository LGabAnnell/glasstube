// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/ListPage.h"

#include "cards/Shelf.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveHomePage.h"
#include "pages/youtube/LiveSearchPage.h"
#include "widgets/ChannelHeader.h"
#include "widgets/FlatButton.h"

#include <QActionGroup>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

ListPage::ListPage(const QString &handle, const QString &title)
    : Page(title)
{
    auto *play = flatButton("media-playback-start", tr("Play All"));
    auto *shuffle = flatButton("media-playlist-shuffle", tr("Shuffle"));
    addHeader(play);
    addHeader(shuffle);
    auto *feed = new FeedView(this, VideoView::Compact, FeedView::Flat);
    body()->addWidget(feed, 1);
    feed->load(u"open"_s, {{u"item"_s, handle}});
    const auto start = [this, feed](bool mix) {
        QList<Video> v;
        for (const Video &x : feed->videos())
            if (x.kind == Video::Video_)
                v << x;
        if (v.isEmpty())
            return;
        Library::self().playAll(v, mix);
        Q_EMIT openVideo(Library::self().queue().first(), false);
    };
    connect(play, &QToolButton::clicked, this, [start] { start(false); });
    connect(shuffle, &QToolButton::clicked, this, [start] { start(true); });
}

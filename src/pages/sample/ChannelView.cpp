// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/ChannelView.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/Page.h"
#include "pages/sample/SubscriptionsPage.h"
#include "shorts/ShortsView.h"
#include "watch/QueuePanel.h"
#include "widgets/ChannelHeader.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

ChannelView::ChannelView(Page *page)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(4, 0, 0, 0);
    m_head = new ChannelHeader;
    col->addWidget(m_head);
    auto *tools = new QHBoxLayout;
    m_tabs = new QTabBar;
    m_tabs->setDocumentMode(true);
    m_tabs->setDrawBase(false);
    for (const QString &t : {tr("Videos"), tr("Shorts"), tr("Playlists"), tr("About")})
        m_tabs->addTab(t);
    tools->addWidget(m_tabs);
    tools->addStretch();
    m_sort = new QComboBox;
    m_sort->addItems({tr("Newest"), tr("Popular"), tr("Oldest")});
    tools->addWidget(m_sort);
    tools->addSpacing(8);
    col->addLayout(tools);
    m_stack = new QStackedWidget;
    for (auto layout : {VideoView::Grid, VideoView::Portrait, VideoView::Compact}) {
        auto *v = new VideoView(layout);
        v->setModel(new VideoModel(v));
        QObject::connect(v, &VideoView::openVideo, page, &Page::openVideo);
        m_stack->addWidget(v);
    }
    m_about = new QLabel;
    m_about->setWordWrap(true);
    m_about->setAlignment(Qt::AlignTop);
    m_about->setMargin(12);
    m_stack->addWidget(m_about);
    col->addWidget(m_stack, 1);
    connect(m_tabs, &QTabBar::currentChanged, this, [this] { fill(); });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
    connect(m_head, &ChannelHeader::subscribeClicked, this, [this](bool on) { Library::self().setSubscribed(m_channel, on); });
    connect(&Library::self(), &Library::subscriptionsChanged, this, [this] { subscribed(); });
}

void ChannelView::show(const QString &channel)
{
    m_channel = channel;
    ChannelInfo c;
    c.name = channel;
    c.handle = '@'_L1 + QString(channel).remove(' '_L1);
    c.subscribers = tr("1.2M subscribers");
    c.videos = tr("214 videos");
    c.verified = channel.size() % 2;
    c.description = tr("%1 is a sample channel.").arg(channel);
    m_head->setInfo(c);
    m_about->setText(tr("%1 is a sample channel. Its real description, links and join date appear here once the engine is in place.").arg(channel));
    subscribed();
    fill();
}

void ChannelView::subscribed()
{
    const bool on = Library::self().subscribed(m_channel);
    m_head->setSubscribed(on);
}

void ChannelView::fill()
{
    const int t = m_tabs->currentIndex();
    m_stack->setCurrentIndex(t);
    m_sort->setVisible(t < 2);
    if (t == 3 || m_channel.isEmpty())
        return;
    auto videos = t == 2 ? Sample::channelUploads(m_channel + u"/lists"_s, 4) : Sample::channelUploads(m_channel, t == 1 ? 14 : 30);
    for (Video &v : videos)
        v.channel = m_channel;
    if (m_sort->currentIndex() == 1)
        std::stable_sort(videos.begin(), videos.end(), [](const Video &a, const Video &b) { return a.views.contains('M'_L1) > b.views.contains('M'_L1); });
    else if (m_sort->currentIndex() == 2)
        std::reverse(videos.begin(), videos.end());
    static_cast<VideoView *>(m_stack->widget(t))->videoModel()->setVideos(videos);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/library/PlaylistPage.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "library/PlaylistCover.h"
#include "model/Duration.h"
#include "pages/Page.h"
#include "pages/sample/ChannelsPage.h"
#include "pages/sample/ChannelView.h"
#include "pages/sample/SubscriptionsPage.h"
#include "shorts/ShortsView.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "watch/QueuePanel.h"
#include "widgets/ChannelHeader.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"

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

using namespace Qt::StringLiterals;

PlaylistPage::PlaylistPage(const QString &name)
    : Page(name)
    , m_name(name)
{
    auto *row = new QSplitter;
    row->setChildrenCollapsible(false);
    auto *left = new QWidget;
    left->setMinimumWidth(180);
    auto *col = new QVBoxLayout(left);
    col->setContentsMargins(4, 4, 10, 8);
    m_cover = new QLabel;
    col->addWidget(m_cover);
    m_info = new QLabel;
    m_info->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(m_info);
    auto *buttons = new QHBoxLayout;
    m_play = new QPushButton(Glyphs::theme("media-playback-start"), tr("Play All"));
    m_shuffle = new QPushButton(Glyphs::theme("media-playlist-shuffle"), tr("Shuffle"));
    buttons->addWidget(m_play);
    buttons->addWidget(m_shuffle);
    col->addLayout(buttons);
    auto *del = flatButton("edit-delete", tr("Delete playlist"));
    col->addWidget(del);
    col->addStretch();
    row->addWidget(left);
    m_model = new VideoModel(this);
    m_model->setRemovable(true);
    m_model->setReorderable(true);
    m_view = new VideoView(VideoView::Compact);
    m_view->setModel(m_model);
    addVideoView(m_view);
    m_stack = new QStackedWidget;
    m_stack->addWidget(m_view);
    m_stack->addWidget(new EmptyState(u"view-media-playlist"_s, tr("This playlist is empty"), tr("Right-click a video and choose “Save to”.")));
    row->addWidget(m_stack);
    row->setStretchFactor(1, 1);
    row->setSizes({250, 800});
    adaptSplit(row, 230);
    body()->addWidget(row, 1);
    setFocusProxy(m_view);
    const auto play = [this](bool shuffle) {
        if (const Playlist *p = Library::self().playlist(m_name); p && !p->videos.isEmpty()) {
            Library::self().playAll(p->videos, shuffle);
            Q_EMIT openVideo(Library::self().queue().first(), false);
        }
    };
    connect(m_play, &QPushButton::clicked, this, [play] { play(false); });
    connect(m_shuffle, &QPushButton::clicked, this, [play] { play(true); });
    connect(del, &QToolButton::clicked, this, [this] {
        Library::self().removePlaylist(m_name);
        Q_EMIT openSection(u"Playlists"_s);
    });
    connect(m_view, &VideoView::removeRequested, this, [this](int r) { Library::self().setInPlaylist(m_name, m_model->videos().at(r), false); });
    connect(m_model, &VideoModel::moved, this, [this](int a, int b) { Library::self().movePlaylistItem(m_name, a, b); }, Qt::QueuedConnection);
    connect(&Library::self(), &Library::playlistsChanged, this, [this] { fill(); });
    fill();
}

void PlaylistPage::fill()
{
    const Playlist *p = Library::self().playlist(m_name);
    const Playlist none {m_name, {}};
    if (!p)
        p = &none;
    m_model->setVideos(p->videos);
    int total = 0;
    for (const Video &v : p->videos)
        total += v.seconds;
    m_info->setText(tr("%1 videos · %2").arg(p->videos.size()).arg(Duration::clock(total)));
    m_cover->setPixmap(playlistCover(*p, {236, 141}, devicePixelRatioF(), palette()));
    m_stack->setCurrentIndex(p->videos.isEmpty());
    m_play->setEnabled(!p->videos.isEmpty());
    m_shuffle->setEnabled(!p->videos.isEmpty());
}

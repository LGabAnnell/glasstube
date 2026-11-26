// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/library/PlaylistsPage.h"

#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "library/PlaylistCover.h"
#include "media/Thumbnails.h"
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
#include "widgets/FlatButton.h"
#include "widgets/SeeThrough.h"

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

PlaylistsPage::PlaylistsPage()
    : Page(tr("Playlists"))
{
    auto *add = flatButton("list-add", tr("New playlist"));
    connect(add, &QToolButton::clicked, this, [this] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("New playlist"), tr("Name:"), QLineEdit::Normal, {}, &ok);
        if (ok)
            Library::self().createPlaylist(n);
    });
    addHeader(add);
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setViewMode(QListView::IconMode);
    m_list->setMovement(QListView::Static);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setIconSize({224, 134});
    m_list->setGridSize({248, 178});
    m_list->setWordWrap(true);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    body()->addWidget(m_list, 1);
    setFocusProxy(m_list);
    const auto open = [this](QListWidgetItem *i) {
        const QRect r = m_list->visualItemRect(i);
        const QString name = i->data(Qt::UserRole).toString();
        if (!PlaylistFolder::openLocal(this, name, QRect(m_list->viewport()->mapToGlobal(r.topLeft()), r.size())))
            Q_EMIT openSection(u"Playlist:"_s + name);
    };
    connect(m_list, &QListWidget::itemClicked, this, open);
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this, open](const QPoint &pos) {
        auto *i = m_list->itemAt(pos);
        if (!i)
            return;
        const QString n = i->data(Qt::UserRole).toString();
        auto *m = new QMenu(this);
        m->setAttribute(Qt::WA_DeleteOnClose);
        connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play all")), &QAction::triggered, this, [this, n] {
            if (const Playlist *p = Library::self().playlist(n); p && !p->videos.isEmpty()) {
                Library::self().playAll(p->videos, false);
                Q_EMIT openVideo(Library::self().queue().first(), false);
            }
        });
        connect(m->addAction(Glyphs::theme("edit-delete"), tr("Delete")), &QAction::triggered, this, [n] { Library::self().removePlaylist(n); });
        m->popup(m_list->viewport()->mapToGlobal(pos));
    });
    connect(&Library::self(), &Library::playlistsChanged, this, [this] { fill(); });
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { fill(); });
    fill();
}

void PlaylistsPage::fill()
{
    m_list->clear();
    for (const Playlist &p : Library::self().playlists()) {
        qint64 total = 0;
        for (const Video &v : p.videos)
            total += qMax(0, v.seconds);
        const QString facts = total > 0
            ? (p.videos.size() == 1 ? tr("1 video") : tr("%1 videos").arg(p.videos.size())) + u" · "_s + Duration::words(double(total))
            : (p.videos.size() == 1 ? tr("1 video") : tr("%1 videos").arg(p.videos.size()));
        auto *i = new QListWidgetItem(QIcon(playlistCover(p, {224, 134}, devicePixelRatioF(), palette())), p.name + '\n'_L1 + facts, m_list);
        i->setData(Qt::UserRole, p.name);
        i->setTextAlignment(Qt::AlignHCenter);
    }
}

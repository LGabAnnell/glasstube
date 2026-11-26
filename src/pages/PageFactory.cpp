// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "cards/VideoView.h"
#include "comments/MyCommentsPage.h"
#include "comments/SavedCommentsView.h"
#include "downloads/DownloadRow.h"
#include "downloads/DownloadsPage.h"
#include "folders/PlaylistFolder.h"
#include "notes/NotesPage.h"
#include "pages/ChannelVideos.h"
#include "pages/library/HistoryPage.h"
#include "pages/library/PlaylistPage.h"
#include "pages/library/PlaylistsPage.h"
#include "pages/library/QueuePage.h"
#include "pages/Page.h"
#include "pages/sample/ChannelPage.h"
#include "pages/sample/ChannelsPage.h"
#include "pages/sample/ChannelView.h"
#include "pages/sample/ChipsPage.h"
#include "pages/sample/SearchPage.h"
#include "pages/sample/ShortsPage.h"
#include "pages/sample/SubscriptionsPage.h"
#include "pages/youtube/AccountHistoryPage.h"
#include "pages/youtube/AccountPlaylistsPage.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/ExplorePage.h"
#include "pages/youtube/FeedPage.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/ListPage.h"
#include "pages/youtube/LiveChannelPage.h"
#include "pages/youtube/LiveChannelsPage.h"
#include "pages/youtube/LiveHomePage.h"
#include "pages/youtube/LiveSearchPage.h"
#include "pages/youtube/LiveSubscriptionsPage.h"
#include "settings/SettingsPage.h"
#include "transcripts/TranscriptsPage.h"
#include "watch/QueuePanel.h"
#include "youtube/Engine.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDrag>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

// Which page each sidebar section, link or search opens.

/// Pages of what is kept on this computer; null for anything else.
static Page *createKeptPage(const QString &section)
{
    if (section == "Transcripts"_L1)
        return new TranscriptsPage;
    if (section == "Downloads"_L1)
        return new DownloadsPage;
    if (section == "Comments"_L1)
        return new MyCommentsPage;
    if (section == "Notes"_L1)
        return new NotesPage;
    return nullptr;
}

/// Pages filled by the YouTube engine; null where the local page serves (Queue, Downloads, and signed out).
Page *Page::createLive(const QString &s)
{
    const QString arg = s.mid(s.indexOf(':'_L1) + 1);
    if (s == "Home"_L1) {
        return new LiveHomePage;
    }
    if (s == "Explore"_L1)
        return new ExplorePage;
    if (s == "Subscriptions"_L1)
        return new LiveSubscriptionsPage;
    if (s == "Channels"_L1)
        return new LiveChannelsPage;
    if (s.startsWith("Channel:"_L1) && arg.contains('|'_L1))
        return new LiveChannelPage(arg.section('|'_L1, 0, 0), arg.section('|'_L1, 1));
    if (s.startsWith("List:"_L1))
        return new ListPage(arg.section('|'_L1, 0, 0), arg.section('|'_L1, 1));
    if (s.startsWith("Search:"_L1))
        return new LiveSearchPage(arg);
    if (s == "Notifications"_L1) {
        auto *p = new FeedPage(tr("Notifications"), u"notifications"_s, VideoView::Compact, FeedView::Flat, true);
        p->feed->emptyTitle = tr("No notifications");
        return p;
    }
    if (s == "Playlists"_L1 && Engine::self().signedIn())
        return new AccountPlaylistsPage;
    if (s == "History"_L1 && Engine::self().signedIn())
        return new AccountHistoryPage;
    return nullptr; // Queue and Downloads are the same; signed out, so are local playlists and history
}

QString Page::title(const QString &section)
{
    if (section.startsWith("Short:"_L1))
        return tr("Shorts");
    if (section == "Comments"_L1)
        return tr("Comments");
    const qsizetype c = section.indexOf(':'_L1), bar = section.indexOf('|'_L1);
    if (c >= 0 && bar > c) // "Channel:UC…|Name", "List:h12|Name"
        return section.mid(bar + 1);
    return c < 0 ? section : section.startsWith("Search:"_L1) ? u"“%1”"_s.arg(section.mid(c + 1)) : section.mid(c + 1);
}

const char *Page::icon(const QString &s)
{
    const std::pair<const char *, const char *> icons[] = {{"Home", "go-home"},
                                                           {"Subscriptions", "rss"},
                                                           {"Shorts", "media-playback-start"},
                                                           {"Explore", "compass"},
                                                           {"Channel", "im-user"},
                                                           {"Playlist", "view-media-playlist"},
                                                           {"List", "view-media-playlist"},
                                                           {"Notifications", "notifications"},
                                                           {"History", "document-open-recent"},
                                                           {"Queue", "media-playlist-append"},
                                                           {"Downloads", "folder-download"},
                                                           {"Transcripts", "view-list-text"},
                                                           {"Comments", "dialog-messages"},
                                                           {"Notes", "document-edit"},
                                                           {"Settings", "configure"},
                                                           {"Search", "search"}};
    for (const auto &[name, icon] : icons)
        if (s.startsWith(QLatin1String(name)))
            return icon;
    return "go-home";
}

Page *Page::create(const QString &s)
{
    const QString arg = s.mid(s.indexOf(':'_L1) + 1);
    if (Engine::live())
        if (Page *p = createLive(s))
            return p;
    if (s == "Subscriptions"_L1)
        return new SubscriptionsPage;
    if (s == "Shorts"_L1 || s.startsWith("Short:"_L1))
        return new ShortsPage(s == "Shorts"_L1);
    if (s == "Explore"_L1)
        return new ChipsPage(s, {tr("Trending"), tr("Music"), tr("Gaming"), tr("News"), tr("Sports"), tr("Live"), tr("Kids")}, VideoView::Grid, u"explore"_s);
    if (s == "Channels"_L1)
        return new ChannelsPage;
    if (s.startsWith("Channel:"_L1))
        return new ChannelPage(arg);
    if (s == "Playlists"_L1)
        return new PlaylistsPage;
    if (s.startsWith("Playlist:"_L1))
        return new PlaylistPage(arg);
    if (s == "History"_L1)
        return new HistoryPage;
    if (s == "Queue"_L1)
        return new QueuePage;
    if (Page *p = createKeptPage(s))
        return p;
    if (s == "Settings"_L1)
        return createSettingsPage();
    if (s.startsWith("Search:"_L1))
        return new SearchPage(arg);
    return new ChipsPage(s, {tr("All"), tr("Music"), tr("Gaming"), tr("Live"), tr("News"), tr("Workshop"), tr("Watched")}, VideoView::Grid, u"Home"_s);
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/AccountPlaylistsPage.h"

#include "cards/Shelf.h"
#include "cards/VideoView.h"
#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "comments/MyCommentsPage.h"
#include "comments/SavedCommentsView.h"
#include "downloads/DownloadDialog.h"
#include "downloads/DownloadRow.h"
#include "downloads/DownloadsPage.h"
#include "folders/PlaylistFolder.h"
#include "notes/NotesPage.h"
#include "pages/ChannelVideos.h"
#include "pages/library/HistoryPage.h"
#include "pages/library/PlaylistPage.h"
#include "pages/sample/ChannelsPage.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedPage.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveChannelsPage.h"
#include "pages/youtube/LiveHomePage.h"
#include "pages/youtube/LiveSearchPage.h"
#include "shorts/ShortsView.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "transcripts/TranscriptsPage.h"
#include "watch/QueuePanel.h"
#include "widgets/ChannelHeader.h"
#include "widgets/FlatButton.h"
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

AccountPlaylistsPage::AccountPlaylistsPage()
    : FeedPage(tr("Playlists"), u"playlists"_s, VideoView::Grid, FeedView::Flat, true)
{
    auto *add = flatButton("list-add", tr("New Playlist"));
    addHeader(add);
    connect(add, &QToolButton::clicked, this, [this] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("New Playlist"), tr("Name:"), QLineEdit::Normal, {}, &ok).trimmed();
        if (ok && !n.isEmpty())
            Engine::self().act(u"playlistCreate"_s, {{u"name"_s, n}}, [f = QPointer<QWidget>(feed), feed = feed](const QString &e) {
                if (f && e.isEmpty())
                    feed->reload();
            });
    });
}

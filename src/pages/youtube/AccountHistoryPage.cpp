// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/AccountHistoryPage.h"

#include "app/SignInDialog.h"
#include "cards/Shelf.h"
#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "downloads/DownloadRow.h"
#include "downloads/DownloadsPage.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/ChannelVideos.h"
#include "pages/library/HistoryPage.h"
#include "pages/library/PlaylistPage.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedPage.h"
#include "pages/youtube/FeedView.h"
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

AccountHistoryPage::AccountHistoryPage()
    : FeedPage(tr("History"), u"history"_s, VideoView::Compact, FeedView::Flat, true)
{
    feed->removable = true;
    feed->onRemove = [](VideoView *v, int row) {
        auto *m = static_cast<VideoModel *>(v->model());
        const Video x = m->videos().value(row);
        Engine::self().act(u"notInterested"_s, {{u"item"_s, x.handle}}, [v = QPointer(v), m, row, id = x.id](const QString &error) {
            if (v && error.isEmpty() && m->videos().value(row).id == id)
                m->removeAt(row);
        });
    };
    auto *pause = flatButton("media-playback-pause", Library::self().historyPaused() ? tr("Paused") : tr("Pause"),
                             tr("Stop recording what you watch, on all your devices"));
    pause->setCheckable(true);
    pause->setChecked(Library::self().historyPaused());
    addHeader(pause);
    connect(pause, &QToolButton::toggled, this, [pause](bool on) {
        pause->setText(on ? tr("Paused") : tr("Pause"));
        Library::self().setHistoryPaused(on);
        Engine::self().act(u"historyEnable"_s, {{u"on"_s, !on}});
    });
    auto *clear = flatButton("edit-clear-history", tr("Clear…"));
    addHeader(clear);
    connect(clear, &QToolButton::clicked, this, [this] {
        auto *q = new QMessageBox(QMessageBox::Warning, tr("Clear watch history?"),
                                  tr("This clears the watch history of your YouTube account on every device. It cannot be undone."), QMessageBox::Cancel, this);
        q->setAttribute(Qt::WA_DeleteOnClose);
        QPushButton *go = q->addButton(tr("Clear history"), QMessageBox::DestructiveRole);
        q->setDefaultButton(QMessageBox::Cancel);
        connect(go, &QPushButton::clicked, this, [this] {
            Engine::self().act(u"historyClear"_s, {}, [f = QPointer<QWidget>(feed), feed = feed](const QString &) {
                if (f)
                    feed->reload();
            });
        });
        q->open();
    });
}

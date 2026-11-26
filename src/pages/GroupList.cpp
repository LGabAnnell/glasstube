// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/GroupList.h"

#include "app/SignInDialog.h"
#include "cards/VideoModel.h"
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
#include "pages/sample/ChannelView.h"
#include "pages/sample/SubscriptionsPage.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedView.h"
#include "shorts/ShortsView.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "transcripts/TranscriptsPage.h"
#include "watch/QueuePanel.h"
#include "widgets/ChannelHeader.h"
#include "widgets/SeeThrough.h"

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

GroupList::GroupList(QWidget *parent)
    : QWidget(parent)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lay->addWidget(m_area);
    clear();
}

void GroupList::clear()
{
    m_box = new QWidget;
    m_col = new QVBoxLayout(m_box);
    m_col->setContentsMargins(0, 0, 6, 12);
    m_col->addStretch();
    m_groups = 0;
    m_area->setWidget(m_box); // drops the previous content
    m_box->setAutoFillBackground(false);
}

void GroupList::addWidget(QWidget *w)
{
    m_col->insertWidget(m_col->count() - 1, w); // before the stretch
}

VideoView *GroupList::add(const QString &title, const QList<Video> &videos, int layout, bool removable)
{
    if (!title.isEmpty()) {
        auto *h = heading(title, 1.1);
        h->setContentsMargins(8, m_groups ? 10 : 2, 0, 0);
        addWidget(h);
    }
    auto *v = new VideoView(VideoView::Layout(layout));
    auto *m = new VideoModel(v);
    m->setRemovable(removable);
    m->setVideos(videos);
    v->setModel(m);
    v->setFitContents(true);
    addWidget(v);
    ++m_groups;
    return v;
}

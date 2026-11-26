// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/FeedPage.h"

#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"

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

FeedPage::FeedPage(const QString &title, const QString &name, VideoView::Layout layout, FeedView::Mode mode, bool account)
    : Page(title)
{
    feed = new FeedView(this, layout, mode);
    feed->needsAccount = account;
    body()->addWidget(feed, 1);
    feed->load(u"section"_s, {{u"name"_s, name}});
}

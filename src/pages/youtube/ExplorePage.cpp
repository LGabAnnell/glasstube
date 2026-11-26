// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/ExplorePage.h"

#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveHomePage.h"
#include "widgets/ChipBar.h"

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

ExplorePage::ExplorePage()
    : Page(tr("Explore"))
{
    const QStringList names {tr("Music"), tr("Gaming"), tr("Live"), tr("News"), tr("Sports"), tr("Kids")};
    const QStringList keys {u"music"_s, u"gaming"_s, u"live"_s, u"news"_s, u"sports"_s, u"kids"_s};
    auto *chips = new ChipBar(names);
    body()->addWidget(chips);
    auto *feed = new FeedView(this, VideoView::Grid, FeedView::Titles);
    body()->addWidget(feed, 1);
    connect(chips, &ChipBar::picked, this, [=](const QString &n) { feed->load(u"section"_s, {{u"name"_s, keys.value(names.indexOf(n))}}); });
    feed->load(u"section"_s, {{u"name"_s, keys.first()}});
}

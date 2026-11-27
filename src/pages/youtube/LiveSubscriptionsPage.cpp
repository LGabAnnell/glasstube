// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/LiveSubscriptionsPage.h"

#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "media/Thumbnails.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveHomePage.h"
#include "pages/youtube/LiveSearchPage.h"
#include "widgets/SeeThrough.h"
#include "library/Library.h"
#include "youtube/Engine.h"
#include "youtube/LocalFeed.h"
#include "youtube/Subscribed.h"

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

LiveSubscriptionsPage::LiveSubscriptionsPage()
    : Page(tr("Subscriptions"))
{
    m_strip = new QListWidget;
    seeThrough(m_strip);
    m_strip->setViewMode(QListView::IconMode);
    m_strip->setFlow(QListView::LeftToRight);
    m_strip->setWrapping(false);
    m_strip->setMovement(QListView::Static);
    m_strip->setIconSize({52, 52});
    m_strip->setGridSize({104, 88});
    m_strip->setFixedHeight(94);
    m_strip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_strip->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_strip->setTextElideMode(Qt::ElideRight);
    m_strip->hide();
    body()->addWidget(m_strip);
    auto *feed = new FeedView(this, VideoView::Grid, FeedView::Days);
    feed->needsAccount = true;
    feed->emptyTitle = tr("No subscriptions yet");
    feed->emptyHint = tr("Subscribe to a channel and its videos show up here.");
    body()->addWidget(feed, 1);
    // Signed out, a local profile shows the channels it subscribes to, from their own pages.
    // Signed out, a local profile shows its own list, or says it is empty; signing in is not asked for.
    const QStringList local = Library::self().subscriptions();
    if (!Engine::self().signedIn()) {
        if (local.isEmpty())
            feed->put({});
        else
            LocalFeed::fetch(local, this, [feed](const QList<FeedGroup> &groups) { feed->put(groups); });
    } else {
        feed->load(u"section"_s, {{u"name"_s, u"subscriptions"_s}});
    }
    connect(m_strip, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *i) { Q_EMIT openSection(u"Channel:%1|%2"_s.arg(i->data(Qt::UserRole).toString(), i->text())); });
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { icons(); });
    if (Engine::self().signedIn())
        Subscribed::self().get(false, this, [this](const QList<Video> &list, const QString &) {
            for (const Video &c : list)
                if (c.kind == Video::Channel && m_strip->count() < 60) {
                    auto *i = new QListWidgetItem(c.title, m_strip);
                    i->setData(Qt::UserRole, c.channelId);
                    i->setData(Qt::UserRole + 1, c.image);
                    i->setToolTip(c.title);
                    i->setTextAlignment(Qt::AlignHCenter);
                }
            m_strip->setVisible(m_strip->count() > 0);
            icons();
        });
}

void LiveSubscriptionsPage::icons()
{
    for (int i = 0; i < m_strip->count(); ++i) {
        auto *it = m_strip->item(i);
        it->setIcon(QIcon(Thumbnails::self().avatar(it->data(Qt::UserRole + 1).toString(), it->text(), 52, devicePixelRatioF())));
    }
}

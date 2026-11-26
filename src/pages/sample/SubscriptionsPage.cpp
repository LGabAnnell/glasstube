// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/SubscriptionsPage.h"

#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/GroupList.h"
#include "pages/Page.h"
#include "watch/QueuePanel.h"
#include "widgets/ChipBar.h"
#include "widgets/EmptyState.h"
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

SubscriptionsPage::SubscriptionsPage()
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
    m_strip->setWordWrap(false);
    body()->addWidget(m_strip);
    m_chips = new ChipBar({tr("All"), tr("Videos"), tr("Live"), tr("Unwatched")});
    body()->addWidget(m_chips);
    m_stack = new QStackedWidget;
    m_list = new GroupList;
    m_stack->addWidget(m_list);
    m_stack->addWidget(new EmptyState(u"rss"_s, tr("No subscriptions yet"), tr("Subscribe to a channel and its videos show up here.")));
    body()->addWidget(m_stack, 1);
    connect(m_chips, &ChipBar::picked, this, [this] { fill(); });
    connect(m_strip, &QListWidget::itemClicked, this, [this](QListWidgetItem *i) {
        const QString n = i->text();
        m_channel = m_channel == n ? QString() : n; // click again to show everyone
        if (m_channel.isEmpty())
            m_strip->clearSelection();
        fill();
    });
    connect(m_strip, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *i) { Q_EMIT openSection(u"Channel:"_s + i->text()); });
    connect(&Library::self(), &Library::subscriptionsChanged, this, [this] {
        channels();
        fill();
    });
    channels();
    fill();
}

void SubscriptionsPage::channels()
{
    m_strip->clear();
    m_channel.clear();
    const auto subs = Library::self().subscriptions();
    for (const QString &c : subs) {
        auto *i = new QListWidgetItem(QIcon(Sample::avatar(c, 52, devicePixelRatioF())), c, m_strip);
        i->setToolTip(c);
        i->setTextAlignment(Qt::AlignHCenter);
    }
    m_strip->setVisible(!subs.isEmpty());
}

void SubscriptionsPage::fill()
{
    const auto subs = Library::self().subscriptions();
    m_stack->setCurrentIndex(subs.isEmpty());
    m_list->clear();
    const std::pair<QString, int> days[] = {{tr("Today"), 2}, {tr("Yesterday"), 3}, {tr("This week"), 5}};
    int n = 0;
    for (const auto &[day, per] : days) {
        QList<Video> videos;
        for (const QString &c : subs) {
            if (!m_channel.isEmpty() && c != m_channel)
                continue;
            auto up = Sample::channelUploads(c, 10).mid(n, per);
            for (Video &v : up)
                v.age = day;
            videos += up;
        }
        n += per;
        const QString f = m_chips->current();
        videos.removeIf(
            [&](const Video &v) { return (f == tr("Videos") && v.live) || (f == tr("Live") && !v.live) || (f == tr("Unwatched") && v.watched > 0); });
        if (!videos.isEmpty())
            addVideoView(m_list->add(day, videos, VideoView::Grid));
    }
    m_list->finish();
}

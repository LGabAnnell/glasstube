// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/library/HistoryPage.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/GroupList.h"
#include "pages/library/PlaylistPage.h"
#include "pages/Page.h"
#include "pages/sample/ChannelsPage.h"
#include "pages/sample/ChannelView.h"
#include "pages/sample/SubscriptionsPage.h"
#include "shorts/ShortsView.h"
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

HistoryPage::HistoryPage()
    : Page(tr("History"))
{
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search history"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(Metrics::px(190));
    addHeader(m_search);
    m_pause = flatButton("media-playback-pause", tr("Pause"), tr("Stop recording what you watch"));
    m_pause->setCheckable(true);
    addHeader(m_pause);
    auto *clear = flatButton("edit-clear-history", tr("Clear"));
    addHeader(clear);
    m_stack = new QStackedWidget;
    m_list = new GroupList;
    m_stack->addWidget(m_list);
    m_stack->addWidget(new EmptyState(u"document-open-recent"_s, tr("Nothing here"), tr("Videos you watch are listed here.")));
    body()->addWidget(m_stack, 1);
    auto &lib = Library::self();
    connect(m_search, &QLineEdit::textChanged, this, [this] { fill(); });
    connect(m_pause, &QToolButton::toggled, &lib, &Library::setHistoryPaused);
    connect(clear, &QToolButton::clicked, &lib, &Library::clearHistory);
    connect(&lib, &Library::historyChanged, this, [this] { fill(); }, Qt::QueuedConnection); // a row may be asking
    fill();
}

void HistoryPage::fill()
{
    auto &lib = Library::self();
    const QSignalBlocker b(m_pause);
    m_pause->setChecked(lib.historyPaused());
    m_pause->setText(lib.historyPaused() ? tr("Paused") : tr("Pause"));
    m_list->clear();
    const auto group = [&](const QString &title, QList<Video> videos) {
        videos.removeIf([&](const Video &v) {
            return !v.title.contains(m_search->text(), Qt::CaseInsensitive) && !v.channel.contains(m_search->text(), Qt::CaseInsensitive);
        });
        if (videos.isEmpty())
            return;
        VideoView *v = m_list->add(title, videos, VideoView::Compact, true);
        addVideoView(v);
        connect(v, &VideoView::removeRequested, this, [v](int r) { Library::self().removeWatched(v->videoModel()->videos().at(r).id); });
    };
    group(tr("Today"), lib.watchedToday());
    for (int d = 0; d < lib.earlierDays(); ++d)
        group(d == 0 ? tr("Yesterday") : tr("%1 days ago").arg(d + 1), lib.watchedEarlier(d));
    m_list->finish();
    m_stack->setCurrentIndex(m_list->groups() == 0);
}

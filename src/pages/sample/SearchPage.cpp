// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/SearchPage.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "pages/Page.h"
#include "theme/Metrics.h"
#include "watch/QueuePanel.h"
#include "widgets/EmptyState.h"
#include "widgets/FlowLayout.h"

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

#include <algorithm>

using namespace Qt::StringLiterals;

SearchPage::SearchPage(const QString &query)
    : Page(tr("Results for “%1”").arg(query))
{
    auto *filters = new QWidget;
    auto *row = new FlowLayout(filters, 4);
    const auto combo = [&](const QStringList &items) {
        auto *c = new QComboBox;
        c->addItems(items);
        row->addWidget(c);
        return c;
    };
    auto *length = combo({tr("Any length"), tr("Under 4 minutes"), tr("4–20 minutes"), tr("Over 20 minutes")});
    auto *kind = combo({tr("Everything"), tr("Videos"), tr("Live")});
    auto *sort = combo({tr("Relevance"), tr("Longest"), tr("Shortest")});
    body()->addWidget(filters);
    auto *v = grid(VideoView::Compact);
    auto *empty = new EmptyState(u"search"_s, tr("Nothing matches"), tr("Try wider filters."));
    empty->hide();
    body()->addWidget(empty, 1);
    const auto fill = [=] {
        auto list = Sample::section(u"search/"_s + query.toLower(), 40);
        list.removeIf([=](const Video &x) {
            const int l = length->currentIndex(), k = kind->currentIndex();
            return (k == 1 && x.live) || (k == 2 && !x.live) || (l && x.live) || (l == 1 && x.seconds >= 240)
                || (l == 2 && (x.seconds < 240 || x.seconds > 1200)) || (l == 3 && x.seconds <= 1200);
        });
        if (const int s = sort->currentIndex())
            std::stable_sort(list.begin(), list.end(), [s](const Video &a, const Video &b) { return s == 1 ? a.seconds > b.seconds : a.seconds < b.seconds; });
        v->videoModel()->setVideos(list);
        v->setVisible(!list.isEmpty());
        empty->setVisible(list.isEmpty());
    };
    for (auto *c : {length, kind, sort})
        connect(c, &QComboBox::currentIndexChanged, this, fill);
    fill();
}

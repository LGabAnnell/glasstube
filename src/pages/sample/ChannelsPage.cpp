// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/ChannelsPage.h"

#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/Page.h"
#include "pages/sample/ChannelView.h"
#include "pages/sample/SubscriptionsPage.h"
#include "theme/Metrics.h"
#include "watch/QueuePanel.h"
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

ChannelsPage::ChannelsPage()
    : Page(tr("Channels"))
{
    auto *split = new QSplitter;
    split->setChildrenCollapsible(false);
    auto *left = new QWidget;
    auto *col = new QVBoxLayout(left);
    col->setContentsMargins(0, 0, 4, 6);
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(tr("Filter channels"));
    m_filter->setClearButtonEnabled(true);
    col->addWidget(m_filter);
    m_sort = new QComboBox;
    m_sort->addItems({tr("New content first"), tr("A–Z")});
    col->addWidget(m_sort);
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setIconSize({36, 36});
    col->addWidget(m_list);
    split->addWidget(left);
    m_view = new ChannelView(this);
    m_stack = new QStackedWidget;
    m_stack->addWidget(m_view);
    m_stack->addWidget(new EmptyState(u"im-user"_s, tr("No channels"), tr("Channels you subscribe to are listed here.")));
    split->addWidget(m_stack);
    split->setStretchFactor(1, 1);
    split->setSizes({240, 800});
    adaptSplit(split, 190);
    body()->addWidget(split, 1);
    connect(m_filter, &QLineEdit::textChanged, this, [this] { fill(); });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *i) {
        if (i)
            m_view->show(i->text());
    });
    connect(&Library::self(), &Library::subscriptionsChanged, this, [this] { fill(); }, Qt::QueuedConnection);
    fill();
}

void ChannelsPage::fill()
{
    const QString keep = m_list->currentItem() ? m_list->currentItem()->text() : QString();
    auto subs = Library::self().subscriptions();
    if (m_sort->currentIndex() == 1)
        subs.sort(Qt::CaseInsensitive);
    m_list->clear();
    for (const QString &c : std::as_const(subs))
        if (c.contains(m_filter->text(), Qt::CaseInsensitive)) {
            auto *i = new QListWidgetItem(QIcon(Sample::avatar(c, 36, devicePixelRatioF())), c, m_list);
            i->setSizeHint({0, 46});
            if (c == keep)
                m_list->setCurrentItem(i);
        }
    if (!m_list->currentItem() && m_list->count())
        m_list->setCurrentRow(0);
    m_stack->setCurrentIndex(m_list->count() == 0);
}

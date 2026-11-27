// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/LiveChannelsPage.h"

#include "app/SignInDialog.h"
#include "library/Library.h"
#include "folders/PlaylistFolder.h"
#include "media/Thumbnails.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveSearchPage.h"
#include "pages/youtube/LiveSubscriptionsPage.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "widgets/EmptyState.h"
#include "widgets/SeeThrough.h"
#include "youtube/Engine.h"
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

LiveChannelsPage::LiveChannelsPage()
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
    m_sort->addItem(tr("New content first"), u"new"_s);
    m_sort->addItem(tr("A–Z"), u"name"_s);
    col->addWidget(m_sort);
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setIconSize({36, 36});
    col->addWidget(m_list);
    split->addWidget(left);
    m_view = new ChannelFeed(this);
    m_stack = new QStackedWidget;
    m_empty = new EmptyState(u"im-user"_s, tr("Loading…"), {});
    m_stack->addWidget(m_view);
    m_stack->addWidget(m_empty);
    m_stack->setCurrentIndex(1);
    split->addWidget(m_stack);
    split->setStretchFactor(1, 1);
    split->setSizes({240, 800});
    adaptSplit(split, 190);
    body()->addWidget(split, 1);
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { load(); });
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setHidden(!m_list->item(i)->text().contains(t, Qt::CaseInsensitive));
    });
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *i) {
        if (i) {
            m_stack->setCurrentIndex(0);
            m_view->show(i->data(Qt::UserRole).toString(), i->data(Qt::UserRole + 2).toString(), i->data(Qt::UserRole + 1).toString(), true);
        }
    });
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { icons(); });
    connect(&Library::self(), &Library::subscriptionsChanged, this, [this] {
        if (!Engine::self().signedIn())
            load();
    });
    if (Engine::self().known())
        load();
    else
        connect(&Engine::self(), &Engine::accountsChanged, this, [this] { load(); }, Qt::SingleShotConnection);
}

void LiveChannelsPage::load()
{
    m_list->clear();
    m_stack->setCurrentIndex(1);
    if (!Engine::self().signedIn()) {
        const QStringList local = Library::self().subscriptions(); // a local profile lists the channels it subscribes to
        if (!local.isEmpty()) {
            for (const QString &id : local) {
                const QString name = Library::self().subscriptionName(id);
                auto *i = new QListWidgetItem(name, m_list);
                i->setData(Qt::UserRole, id);
                i->setData(Qt::UserRole + 1, QString());
                i->setData(Qt::UserRole + 2, name);
                i->setSizeHint({0, 46});
            }
            icons();
            m_list->setCurrentRow(0);
            return;
        }
        m_empty->set(u"user-identity"_s, tr("Sign in to see your channels"), {});
        m_empty->setAction(tr("Sign In…"), [this] { (new SignInDialog(window()))->open(); });
        return;
    }
    Subscribed::self().get(m_sort->currentIndex() == 1, this, [this](const QList<Video> &list, const QString &error) {
        m_list->clear();
        for (const Video &c : list) {
            auto *i = new QListWidgetItem(c.fresh ? c.title + u"  •"_s : c.title, m_list);
            i->setData(Qt::UserRole, c.channelId.isEmpty() ? u"item:"_s + c.handle : c.channelId);
            i->setData(Qt::UserRole + 1, c.image);
            i->setData(Qt::UserRole + 2, c.title);
            i->setSizeHint({0, 46});
        }
        icons();
        if (m_list->count())
            m_list->setCurrentRow(0);
        else
            m_empty->set(u"im-user"_s, tr("No channels"), error.isEmpty() ? tr("Channels you subscribe to are listed here.") : error);
    });
}

void LiveChannelsPage::icons()
{
    for (int i = 0; i < m_list->count(); ++i) {
        auto *it = m_list->item(i);
        it->setIcon(QIcon(Thumbnails::self().avatar(it->data(Qt::UserRole + 1).toString(), it->data(Qt::UserRole + 2).toString(), 36, devicePixelRatioF())));
    }
}

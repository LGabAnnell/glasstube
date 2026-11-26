// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/Pages.h"

#include "app/PlaylistFolder.h"
#include "data/Library.h"
#include "pages/SettingsPage.h"
#include "pages/ToolPages.h"
#include "services/Engine.h"
#include "shorts/ShortsView.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "widgets/ChannelHeader.h"
#include "widgets/Common.h"
#include "widgets/FlowLayout.h"
#include "widgets/QueuePanel.h"
#include "widgets/VideoCards.h"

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

// ---------------------------------------------------------------- shared

QLabel *heading(const QString &text, double scale)
{
    auto *l = new QLabel(text);
    QFont f = l->font();
    f.setPointSizeF(f.pointSizeF() * scale);
    f.setBold(true);
    l->setFont(f);
    return l;
}

Page::Page(const QString &title, QWidget *parent)
    : GlassPane(QPalette::Base, 0.35, parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(12, 10, 2, 0);
    m_header = new QBoxLayout(QBoxLayout::LeftToRight);
    m_header->setContentsMargins(4, 0, 10, 0);
    auto *t = heading(title, 1.4);
    t->setWordWrap(true);
    t->setVisible(!title.isEmpty());
    m_header->addWidget(t, 1);
    m_actionBox = new QWidget;
    m_actions = new FlowLayout(m_actionBox, 4);
    m_actionBox->hide();
    m_header->addWidget(m_actionBox);
    col->addLayout(m_header);
    m_body = new QVBoxLayout;
    col->addLayout(m_body, 1);
}

void Page::addHeader(QWidget *w)
{
    m_actions->addWidget(w);
    m_actionBox->show();
}

void Page::adaptSplit(QSplitter *s, int small)
{
    m_splits << qMakePair(s, small);
}

void Page::resizeEvent(QResizeEvent *e)
{
    GlassPane::resizeEvent(e);
    const bool narrow = width() < Metrics::px(640);
    const auto dir = narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    if (m_header->direction() != dir)
        m_header->setDirection(dir);
    for (const auto &[s, small] : std::as_const(m_splits)) {
        const auto o = narrow ? Qt::Vertical : Qt::Horizontal;
        if (s->orientation() != o) {
            s->setOrientation(o);
            s->setSizes(narrow ? QList<int> {small, qMax(100, height() - small)} : QList<int> {240, qMax(200, width() - 240)});
        }
    }
}

void Page::addVideoView(VideoView *v)
{
    connect(v, &VideoView::openVideo, this, &Page::openVideo);
    connect(v, &VideoView::openSection, this, &Page::openSection);
}

VideoView *Page::grid(int layout)
{
    auto *v = new VideoView(VideoView::Layout(layout));
    v->setModel(new VideoModel(v));
    addVideoView(v);
    body()->addWidget(v, 1);
    if (!focusProxy())
        setFocusProxy(v);
    return v;
}

static VideoModel *modelOf(VideoView *v)
{
    return static_cast<VideoModel *>(v->model());
}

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

namespace
{
// ---------------------------------------------------------------- Home, Explore, Shorts, Search

class ShortsPage : public Page
{
public:
    explicit ShortsPage(bool feed)
        : Page({})
    {
        layout()->setContentsMargins(0, 0, 0, 0);
        auto *v = new ShortsView;
        body()->addWidget(v, 1);
        connect(v, &ShortsView::openVideo, this, &Page::openVideo);
        connect(v, &ShortsView::openSection, this, &Page::openSection);
        const auto given = ShortsView::take();
        if (!feed && !given.first.isEmpty())
            v->setList(given.first, given.second);
        else
            v->loadFeed();
    }
};

class ChipsPage : public Page
{
public:
    ChipsPage(const QString &title, const QStringList &chips, int layout, const QString &key)
        : Page(title)
    {
        auto *bar = new ChipBar(chips);
        bar->setVisible(chips.size() > 1);
        body()->addWidget(bar);
        auto *v = grid(layout);
        const auto fill = [v, key](const QString &chip) {
            auto videos = Sample::section(key + chip, 72);
            if (chip == QObject::tr("Live"))
                for (Video &x : videos) {
                    x.live = true;
                    x.seconds = 0;
                    x.age.clear();
                    x.views = QObject::tr("%1 watching").arg(x.title.size() * 37);
                }
            else if (chip == QObject::tr("Watched"))
                videos.removeIf([](const Video &x) { return x.watched <= 0; });
            modelOf(v)->setVideos(videos);
            v->scrollToTop();
        };
        fill(chips.value(0));
        connect(bar, &ChipBar::picked, this, fill);
    }
};

class SearchPage : public Page
{
public:
    explicit SearchPage(const QString &query)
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
                std::stable_sort(list.begin(), list.end(),
                                 [s](const Video &a, const Video &b) { return s == 1 ? a.seconds > b.seconds : a.seconds < b.seconds; });
            modelOf(v)->setVideos(list);
            v->setVisible(!list.isEmpty());
            empty->setVisible(list.isEmpty());
        };
        for (auto *c : {length, kind, sort})
            connect(c, &QComboBox::currentIndexChanged, this, fill);
        fill();
    }
};

// ---------------------------------------------------------------- Subscriptions

class SubscriptionsPage : public Page
{
public:
    SubscriptionsPage()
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

private:
    void channels()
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
    void fill()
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
    QListWidget *m_strip;
    ChipBar *m_chips;
    GroupList *m_list;
    QStackedWidget *m_stack;
    QString m_channel;
};

// ---------------------------------------------------------------- Channels

class ChannelView : public QWidget
{
public:
    explicit ChannelView(Page *page)
    {
        auto *col = new QVBoxLayout(this);
        col->setContentsMargins(4, 0, 0, 0);
        m_head = new ChannelHeader;
        col->addWidget(m_head);
        auto *tools = new QHBoxLayout;
        m_tabs = new QTabBar;
        m_tabs->setDocumentMode(true);
        m_tabs->setDrawBase(false);
        for (const QString &t : {tr("Videos"), tr("Shorts"), tr("Playlists"), tr("About")})
            m_tabs->addTab(t);
        tools->addWidget(m_tabs);
        tools->addStretch();
        m_sort = new QComboBox;
        m_sort->addItems({tr("Newest"), tr("Popular"), tr("Oldest")});
        tools->addWidget(m_sort);
        tools->addSpacing(8);
        col->addLayout(tools);
        m_stack = new QStackedWidget;
        for (auto layout : {VideoView::Grid, VideoView::Portrait, VideoView::Compact}) {
            auto *v = new VideoView(layout);
            v->setModel(new VideoModel(v));
            QObject::connect(v, &VideoView::openVideo, page, &Page::openVideo);
            m_stack->addWidget(v);
        }
        m_about = new QLabel;
        m_about->setWordWrap(true);
        m_about->setAlignment(Qt::AlignTop);
        m_about->setMargin(12);
        m_stack->addWidget(m_about);
        col->addWidget(m_stack, 1);
        connect(m_tabs, &QTabBar::currentChanged, this, [this] { fill(); });
        connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
        connect(m_head, &ChannelHeader::subscribeClicked, this, [this](bool on) { Library::self().setSubscribed(m_channel, on); });
        connect(&Library::self(), &Library::subscriptionsChanged, this, [this] { subscribed(); });
    }
    void show(const QString &channel)
    {
        m_channel = channel;
        ChannelInfo c;
        c.name = channel;
        c.handle = '@'_L1 + QString(channel).remove(' '_L1);
        c.subscribers = tr("1.2M subscribers");
        c.videos = tr("214 videos");
        c.verified = channel.size() % 2;
        c.description = tr("%1 is a sample channel.").arg(channel);
        m_head->setInfo(c);
        m_about->setText(tr("%1 is a sample channel. Its real description, links and join date appear here once the engine is in place.").arg(channel));
        subscribed();
        fill();
    }

private:
    void subscribed()
    {
        const bool on = Library::self().subscribed(m_channel);
        m_head->setSubscribed(on);
    }
    void fill()
    {
        const int t = m_tabs->currentIndex();
        m_stack->setCurrentIndex(t);
        m_sort->setVisible(t < 2);
        if (t == 3 || m_channel.isEmpty())
            return;
        auto videos = t == 2 ? Sample::channelUploads(m_channel + u"/lists"_s, 4) : Sample::channelUploads(m_channel, t == 1 ? 14 : 30);
        for (Video &v : videos)
            v.channel = m_channel;
        if (m_sort->currentIndex() == 1)
            std::stable_sort(videos.begin(), videos.end(), [](const Video &a, const Video &b) { return a.views.contains('M'_L1) > b.views.contains('M'_L1); });
        else if (m_sort->currentIndex() == 2)
            std::reverse(videos.begin(), videos.end());
        modelOf(static_cast<VideoView *>(m_stack->widget(t)))->setVideos(videos);
    }
    QString m_channel;
    ChannelHeader *m_head;
    QLabel *m_about;
    QTabBar *m_tabs;
    QComboBox *m_sort;
    QStackedWidget *m_stack;
};

class ChannelPage : public Page
{
public:
    explicit ChannelPage(const QString &name)
        : Page(QString())
    {
        auto *v = new ChannelView(this);
        body()->addWidget(v);
        v->show(name);
    }
};

class ChannelsPage : public Page
{
public:
    ChannelsPage()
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

private:
    void fill()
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
    QLineEdit *m_filter;
    QComboBox *m_sort;
    QListWidget *m_list;
    ChannelView *m_view;
    QStackedWidget *m_stack;
};

// ---------------------------------------------------------------- Playlists

static QPixmap cover(const Playlist &p, QSize s, qreal dpr, const QPalette &pal)
{
    QPixmap pm(s * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    QColor back = pal.color(QPalette::WindowText);
    for (int i = 2; i > 0; --i) { // the sheets behind
        back.setAlpha(i == 2 ? 40 : 75);
        g.setBrush(back);
        g.drawRoundedRect(QRectF(i * 9, 8 - i * 4, s.width() - i * 18, 20), 7, 7);
    }
    const QRect top(0, 8, s.width(), s.height() - 8);
    QPainterPath clip;
    clip.addRoundedRect(top, 9, 9);
    g.setClipPath(clip);
    if (p.videos.isEmpty())
        g.fillRect(top, pal.color(QPalette::AlternateBase));
    else
        g.drawPixmap(top, Thumbs::self().get(p.videos.first().id, top.size(), dpr));
    g.fillRect(QRect(0, s.height() - 26, s.width(), 26), QColor(0, 0, 0, 160));
    g.setPen(Qt::white);
    g.drawText(QRect(10, s.height() - 26, s.width() - 20, 26), Qt::AlignVCenter | Qt::AlignRight, QObject::tr("%1 videos").arg(p.videos.size()));
    return pm;
}

class PlaylistsPage : public Page
{
public:
    PlaylistsPage()
        : Page(tr("Playlists"))
    {
        auto *add = flatButton("list-add", tr("New playlist"));
        connect(add, &QToolButton::clicked, this, [this] {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("New playlist"), tr("Name:"), QLineEdit::Normal, {}, &ok);
            if (ok)
                Library::self().createPlaylist(n);
        });
        addHeader(add);
        m_list = new QListWidget;
        seeThrough(m_list);
        m_list->setViewMode(QListView::IconMode);
        m_list->setMovement(QListView::Static);
        m_list->setResizeMode(QListView::Adjust);
        m_list->setIconSize({224, 134});
        m_list->setGridSize({248, 178});
        m_list->setWordWrap(true);
        m_list->setContextMenuPolicy(Qt::CustomContextMenu);
        body()->addWidget(m_list, 1);
        setFocusProxy(m_list);
        const auto open = [this](QListWidgetItem *i) {
            const QRect r = m_list->visualItemRect(i);
            const QString name = i->data(Qt::UserRole).toString();
            if (!PlaylistFolder::openLocal(this, name, QRect(m_list->viewport()->mapToGlobal(r.topLeft()), r.size())))
                Q_EMIT openSection(u"Playlist:"_s + name);
        };
        connect(m_list, &QListWidget::itemClicked, this, open);
        connect(m_list, &QListWidget::customContextMenuRequested, this, [this, open](const QPoint &pos) {
            auto *i = m_list->itemAt(pos);
            if (!i)
                return;
            const QString n = i->data(Qt::UserRole).toString();
            auto *m = new QMenu(this);
            m->setAttribute(Qt::WA_DeleteOnClose);
            connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play all")), &QAction::triggered, this, [this, n] {
                if (const Playlist *p = Library::self().playlist(n); p && !p->videos.isEmpty()) {
                    Library::self().playAll(p->videos, false);
                    Q_EMIT openVideo(Library::self().queue().first(), false);
                }
            });
            connect(m->addAction(Glyphs::theme("edit-delete"), tr("Delete")), &QAction::triggered, this, [n] { Library::self().removePlaylist(n); });
            m->popup(m_list->viewport()->mapToGlobal(pos));
        });
        connect(&Library::self(), &Library::playlistsChanged, this, [this] { fill(); });
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this] { fill(); });
        fill();
    }

private:
    void fill()
    {
        m_list->clear();
        for (const Playlist &p : Library::self().playlists()) {
            qint64 total = 0;
            for (const Video &v : p.videos)
                total += qMax(0, v.seconds);
            const QString facts = total > 0
                ? (p.videos.size() == 1 ? tr("1 video") : tr("%1 videos").arg(p.videos.size())) + u" · "_s + Sample::length(double(total))
                : (p.videos.size() == 1 ? tr("1 video") : tr("%1 videos").arg(p.videos.size()));
            auto *i = new QListWidgetItem(QIcon(cover(p, {224, 134}, devicePixelRatioF(), palette())), p.name + '\n'_L1 + facts, m_list);
            i->setData(Qt::UserRole, p.name);
            i->setTextAlignment(Qt::AlignHCenter);
        }
    }
    QListWidget *m_list;
};

class PlaylistPage : public Page
{
public:
    explicit PlaylistPage(const QString &name)
        : Page(name)
        , m_name(name)
    {
        auto *row = new QSplitter;
        row->setChildrenCollapsible(false);
        auto *left = new QWidget;
        left->setMinimumWidth(180);
        auto *col = new QVBoxLayout(left);
        col->setContentsMargins(4, 4, 10, 8);
        m_cover = new QLabel;
        col->addWidget(m_cover);
        m_info = new QLabel;
        m_info->setForegroundRole(QPalette::PlaceholderText);
        col->addWidget(m_info);
        auto *buttons = new QHBoxLayout;
        m_play = new QPushButton(Glyphs::theme("media-playback-start"), tr("Play all"));
        m_shuffle = new QPushButton(Glyphs::theme("media-playlist-shuffle"), tr("Shuffle"));
        buttons->addWidget(m_play);
        buttons->addWidget(m_shuffle);
        col->addLayout(buttons);
        auto *del = flatButton("edit-delete", tr("Delete playlist"));
        col->addWidget(del);
        col->addStretch();
        row->addWidget(left);
        m_model = new VideoModel(this);
        m_model->setRemovable(true);
        m_model->setReorderable(true);
        m_view = new VideoView(VideoView::Compact);
        m_view->setModel(m_model);
        addVideoView(m_view);
        m_stack = new QStackedWidget;
        m_stack->addWidget(m_view);
        m_stack->addWidget(new EmptyState(u"view-media-playlist"_s, tr("This playlist is empty"), tr("Right-click a video and choose “Save to”.")));
        row->addWidget(m_stack);
        row->setStretchFactor(1, 1);
        row->setSizes({250, 800});
        adaptSplit(row, 230);
        body()->addWidget(row, 1);
        setFocusProxy(m_view);
        const auto play = [this](bool shuffle) {
            if (const Playlist *p = Library::self().playlist(m_name); p && !p->videos.isEmpty()) {
                Library::self().playAll(p->videos, shuffle);
                Q_EMIT openVideo(Library::self().queue().first(), false);
            }
        };
        connect(m_play, &QPushButton::clicked, this, [play] { play(false); });
        connect(m_shuffle, &QPushButton::clicked, this, [play] { play(true); });
        connect(del, &QToolButton::clicked, this, [this] {
            Library::self().removePlaylist(m_name);
            Q_EMIT openSection(u"Playlists"_s);
        });
        connect(m_view, &VideoView::removeRequested, this, [this](int r) { Library::self().setInPlaylist(m_name, m_model->videos().at(r), false); });
        connect(m_model, &VideoModel::moved, this, [this](int a, int b) { Library::self().movePlaylistItem(m_name, a, b); }, Qt::QueuedConnection);
        connect(&Library::self(), &Library::playlistsChanged, this, [this] { fill(); });
        fill();
    }

private:
    void fill()
    {
        const Playlist *p = Library::self().playlist(m_name);
        const Playlist none {m_name, {}};
        if (!p)
            p = &none;
        m_model->setVideos(p->videos);
        int total = 0;
        for (const Video &v : p->videos)
            total += v.seconds;
        m_info->setText(tr("%1 videos · %2").arg(p->videos.size()).arg(Sample::duration(total)));
        m_cover->setPixmap(cover(*p, {236, 141}, devicePixelRatioF(), palette()));
        m_stack->setCurrentIndex(p->videos.isEmpty());
        m_play->setEnabled(!p->videos.isEmpty());
        m_shuffle->setEnabled(!p->videos.isEmpty());
    }
    QString m_name;
    QLabel *m_cover, *m_info;
    QPushButton *m_play, *m_shuffle;
    VideoModel *m_model;
    VideoView *m_view;
    QStackedWidget *m_stack;
};

// ---------------------------------------------------------------- History, Queue, Downloads

class HistoryPage : public Page
{
public:
    HistoryPage()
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

private:
    void fill()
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
            connect(v, &VideoView::removeRequested, this, [v](int r) { Library::self().removeWatched(modelOf(v)->videos().at(r).id); });
        };
        group(tr("Today"), lib.watchedToday());
        for (int d = 0; d < lib.earlierDays(); ++d)
            group(d == 0 ? tr("Yesterday") : tr("%1 days ago").arg(d + 1), lib.watchedEarlier(d));
        m_list->finish();
        m_stack->setCurrentIndex(m_list->groups() == 0);
    }
    QLineEdit *m_search;
    QToolButton *m_pause;
    GroupList *m_list;
    QStackedWidget *m_stack;
};

class QueuePage : public Page
{
public:
    QueuePage()
        : Page(tr("Queue"))
    {
        auto *q = new QueuePanel;
        body()->addWidget(q, 1);
        connect(q, &QueuePanel::openVideo, this, &Page::openVideo);
        setFocusProxy(q->view());
    }
};

}

// ---------------------------------------------------------------- factory

QString Page::title(const QString &section)
{
    if (section.startsWith("Short:"_L1))
        return tr("Shorts");
    if (section == "Comments"_L1)
        return tr("Comments");
    const qsizetype c = section.indexOf(':'_L1), bar = section.indexOf('|'_L1);
    if (c >= 0 && bar > c) // "Channel:UC…|Name", "List:h12|Name"
        return section.mid(bar + 1);
    return c < 0 ? section : section.startsWith("Search:"_L1) ? u"“%1”"_s.arg(section.mid(c + 1)) : section.mid(c + 1);
}

const char *Page::icon(const QString &s)
{
    const std::pair<const char *, const char *> icons[] = {{"Home", "go-home"},
                                                           {"Subscriptions", "rss"},
                                                           {"Shorts", "media-playback-start"},
                                                           {"Explore", "compass"},
                                                           {"Channel", "im-user"},
                                                           {"Playlist", "view-media-playlist"},
                                                           {"List", "view-media-playlist"},
                                                           {"Notifications", "notifications"},
                                                           {"History", "document-open-recent"},
                                                           {"Queue", "media-playlist-append"},
                                                           {"Downloads", "folder-download"},
                                                           {"Transcripts", "view-list-text"},
                                                           {"Comments", "dialog-messages"},
                                                           {"Notes", "document-edit"},
                                                           {"Settings", "configure"},
                                                           {"Search", "search"}};
    for (const auto &[name, icon] : icons)
        if (s.startsWith(QLatin1String(name)))
            return icon;
    return "go-home";
}

Page *Page::create(const QString &s)
{
    const QString arg = s.mid(s.indexOf(':'_L1) + 1);
    if (Engine::live())
        if (Page *p = createLive(s))
            return p;
    if (s == "Subscriptions"_L1)
        return new SubscriptionsPage;
    if (s == "Shorts"_L1 || s.startsWith("Short:"_L1))
        return new ShortsPage(s == "Shorts"_L1);
    if (s == "Explore"_L1)
        return new ChipsPage(s, {tr("Trending"), tr("Music"), tr("Gaming"), tr("News"), tr("Sports"), tr("Live"), tr("Kids")}, VideoView::Grid, u"explore"_s);
    if (s == "Channels"_L1)
        return new ChannelsPage;
    if (s.startsWith("Channel:"_L1))
        return new ChannelPage(arg);
    if (s == "Playlists"_L1)
        return new PlaylistsPage;
    if (s.startsWith("Playlist:"_L1))
        return new PlaylistPage(arg);
    if (s == "History"_L1)
        return new HistoryPage;
    if (s == "Queue"_L1)
        return new QueuePage;
    if (Page *p = createToolPage(s))
        return p;
    if (s == "Settings"_L1)
        return createSettingsPage();
    if (s.startsWith("Search:"_L1))
        return new SearchPage(arg);
    return new ChipsPage(s, {tr("All"), tr("Music"), tr("Gaming"), tr("Live"), tr("News"), tr("Workshop"), tr("Watched")}, VideoView::Grid, u"Home"_s);
}

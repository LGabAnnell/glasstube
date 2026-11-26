// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "folders/PlaylistFolder.h"

#include "app/TabPage.h"
#include "cards/CardPreview.h"
#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "model/Duration.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "youtube/Engine.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProgressBar>
#include <QScrollBar>
#include <QSet>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

PlaylistFolder *PlaylistFolder::in(const QWidget *tab)
{
    return qobject_cast<PlaylistFolder *>(Folder::in(tab));
}

PlaylistFolder *PlaylistFolder::show(QWidget *from, const Video &list, const QString &local, const QRect &origin)
{
    TabPage *host = hostOf(from);
    return host ? new PlaylistFolder(host, from, list, local, origin) : nullptr;
}

PlaylistFolder *PlaylistFolder::open(QWidget *from, const Video &list, const QRect &origin)
{
    return show(from, list, {}, origin);
}

PlaylistFolder *PlaylistFolder::openLocal(QWidget *from, const QString &name, const QRect &origin)
{
    Video v;
    v.title = name;
    v.kind = Video::List;
    return show(from, v, name, origin);
}

PlaylistFolder::PlaylistFolder(TabPage *host, QWidget *from, const Video &list, const QString &local, const QRect &origin)
    : Folder(host, from, origin)
    , m_host(host)
    , m_list(list)
    , m_local(local)
{
    auto *col = new QVBoxLayout(box());
    col->setContentsMargins(16, 14, 12, 10);
    col->setSpacing(8);
    auto *head = new QHBoxLayout;
    head->setSpacing(14);
    m_cover = new QLabel;
    m_cover->setFixedSize(144, 81);
    head->addWidget(m_cover, 0, Qt::AlignTop);
    auto *words = new QVBoxLayout;
    words->setSpacing(2);
    m_title = new QLabel;
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 1.3);
    f.setBold(true);
    m_title->setFont(f);
    m_title->setWordWrap(true);
    m_title->setTextFormat(Qt::PlainText);
    m_title->setMinimumWidth(80);
    words->addWidget(m_title);
    m_info = new QLabel;
    m_info->setForegroundRole(QPalette::PlaceholderText);
    m_info->setTextFormat(Qt::PlainText);
    m_info->setWordWrap(true);
    words->addWidget(m_info);
    m_length = new QLabel;
    m_length->setForegroundRole(QPalette::PlaceholderText);
    m_length->setTextFormat(Qt::PlainText);
    m_length->setWordWrap(true);
    words->addWidget(m_length);
    words->addStretch();
    head->addLayout(words, 1);
    auto *shut = flatButton("window-close", {}, tr("Close (Esc)"));
    connect(shut, &QToolButton::clicked, this, [this] { close(); });
    head->addWidget(shut, 0, Qt::AlignTop);
    col->addLayout(head);
    auto *tools = new QWidget;
    auto *flow = new FlowLayout(tools, 4);
    auto *play = flatButton("media-playback-start", tr("Play all"));
    auto *shuffle = flatButton("media-playlist-shuffle", tr("Shuffle"));
    auto *queue = flatButton("media-playlist-append", tr("Add to queue"));
    auto *texts = flatButton("view-list-text", tr("Save transcripts…"), tr("Save the transcripts of every video here, to a group"));
    m_more = flatButton("overflow-menu", {}, tr("More"));
    if (m_more->icon().isNull())
        m_more->setText(u"⋮"_s);
    m_count = flatButton("chronometer", tr("Total length"), tr("Look through the whole playlist to add up its length"));
    connect(m_count, &QToolButton::clicked, this, [this] {
        m_count->setEnabled(false);
        loadAll([this] { header(); });
    });
    m_tools = {play, shuffle, queue, texts};
    for (auto *b : {play, shuffle, queue, texts, m_count, m_more})
        flow->addWidget(b);
    connect(play, &QToolButton::clicked, this, [this] { playAll(false); });
    connect(shuffle, &QToolButton::clicked, this, [this] { playAll(true); });
    connect(queue, &QToolButton::clicked, this, [this] {
        loadAll([this] {
            const auto all = playable();
            Library::self().enqueueAll(all);
            Q_EMIT Library::self().notice(tr("%1 videos added to the queue").arg(all.size()), {});
        });
    });
    connect(texts, &QToolButton::clicked, this, &PlaylistFolder::saveTranscripts);
    connect(m_more, &QToolButton::clicked, this, &PlaylistFolder::menu);
    col->addWidget(tools);
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(tr("Search this playlist"));
    m_filter->setClearButtonEnabled(true);
    col->addWidget(m_filter);
    m_busy = new QProgressBar;
    m_busy->setRange(0, 0);
    m_busy->setTextVisible(false);
    m_busy->setFixedHeight(4);
    QSizePolicy keep = m_busy->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    m_busy->setSizePolicy(keep);
    m_busy->hide();
    col->addWidget(m_busy);
    m_state = new QLabel;
    m_state->setAlignment(Qt::AlignCenter);
    m_state->setWordWrap(true);
    m_state->setForegroundRole(QPalette::PlaceholderText);
    m_state->hide();
    col->addWidget(m_state);
    m_model = new VideoModel(this);
    if (!m_local.isEmpty()) {
        m_model->setRemovable(true);
        m_model->setReorderable(true);
    }
    m_view = new VideoView(VideoView::Compact);
    m_view->setModel(m_model);
    m_view->setProperty("listTitle", title());
    col->addWidget(m_view, 1);
    connect(m_view, &VideoView::openVideo, this, &PlaylistFolder::play);
    connect(m_view, &VideoView::openSection, m_host, &TabPage::goSection, Qt::QueuedConnection);
    const auto scrolled = [this, bar = m_view->verticalScrollBar()] {
        if (bar->maximum() - bar->value() < 600)
            more();
    };
    connect(m_view->verticalScrollBar(), &QScrollBar::valueChanged, this, scrolled);
    connect(m_view->verticalScrollBar(), &QScrollBar::rangeChanged, this, scrolled);
    connect(m_filter, &QLineEdit::textChanged, this, [this] {
        filter();
        if (!m_filter->text().isEmpty())
            loadAll([this] { filter(); });
    });
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, &PlaylistFolder::header);
    if (!m_local.isEmpty()) {
        connect(m_view, &VideoView::removeRequested, this, [this](int r) { Library::self().setInPlaylist(m_local, m_model->videos().at(r), false); });
        connect(m_model, &VideoModel::moved, this, [this](int a, int b) { Library::self().movePlaylistItem(m_local, a, b); }, Qt::QueuedConnection);
        connect(&Library::self(), &Library::playlistsChanged, this, &PlaylistFolder::fillLocal);
    }
    header();
    m_local.isEmpty() ? load() : fillLocal();
    start();
}

QString PlaylistFolder::lengthText() const
{
    qint64 total = 0;
    double left = 0;
    int unknown = 0;
    for (const Video &v : m_model->videos()) {
        if (v.seconds <= 0 && !v.live) {
            ++unknown;
            continue;
        }
        total += v.seconds;
        left += v.seconds * (1 - qBound(0.0, Library::self().fraction(v.id), 1.0));
    }
    if (total <= 0)
        return {};
    const bool all = m_end || !m_local.isEmpty();
    QStringList l {all ? tr("%1 in all").arg(Duration::words(double(total))) : tr("%1 so far").arg(Duration::words(double(total)))};
    if (left < total - 60 && left > 0)
        l << tr("%1 left to watch").arg(Duration::words(left));
    if (unknown > 0 && all)
        l << tr("%1 without a length").arg(unknown);
    return l.join(u" · "_s);
}

QString PlaylistFolder::title() const
{
    return m_list.title.isEmpty() ? tr("Playlist") : m_list.title;
}

// ---------------------------------------------------------------- how it looks

QWidget *PlaylistFolder::focusTarget()
{
    return m_view;
}

bool PlaylistFolder::escape()
{
    if (m_filter->text().isEmpty())
        return false;
    m_filter->clear();
    return true;
}

void PlaylistFolder::fit(const QSize &s)
{
    m_cover->setVisible(s.height() >= Metrics::px(380) && s.width() > Metrics::px(380));
    m_filter->setVisible(s.height() > Metrics::px(320));
}

void PlaylistFolder::header()
{
    m_title->setText(title());
    const auto &videos = m_model->videos();
    QStringList info;
    if (!m_list.channel.isEmpty())
        info << m_list.channel;
    if (m_end || !m_local.isEmpty())
        info << (videos.size() == 1 ? tr("1 video") : tr("%1 videos").arg(videos.size()));
    else if (!m_list.badge.isEmpty())
        info << m_list.badge;
    info.removeAll(QString());
    m_info->setText(info.join(u" · "_s));
    m_length->setText(lengthText());
    qint64 total = 0;
    for (const Video &v : videos)
        total += qMax(0, v.seconds);
    QStringList faster; // how long it takes at other speeds
    for (double s : {1.25, 1.5, 1.75, 2.0})
        faster << tr("At %1×: %2").arg(QLocale().toString(s)).arg(Duration::words(total / s));
    m_length->setToolTip(total > 0 ? faster.join('\n'_L1) : QString());
    m_count->setVisible(!m_end && m_local.isEmpty() && !videos.isEmpty());
    m_count->setEnabled(m_whenAll.empty());
    Video pic = m_list;
    if (pic.id.isEmpty() && pic.image.isEmpty() && !videos.isEmpty())
        pic = videos.first();
    if (pic.id.isEmpty() && pic.image.isEmpty()) {
        m_cover->setPixmap(Glyphs::theme("view-media-playlist").pixmap(64));
        m_cover->setAlignment(Qt::AlignCenter);
    } else {
        const QPixmap t = Thumbnails::self().get(pic, m_cover->size(), devicePixelRatioF());
        QPixmap round(m_cover->size() * devicePixelRatioF());
        round.setDevicePixelRatio(devicePixelRatioF());
        round.fill(Qt::transparent);
        QPainter p(&round);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath path;
        path.addRoundedRect(QRectF(QPointF(), m_cover->size()), 9, 9);
        p.setClipPath(path);
        p.drawPixmap(m_cover->rect(), t);
        p.end();
        m_cover->setPixmap(round);
    }
    for (auto *b : std::as_const(m_tools))
        b->setEnabled(!videos.isEmpty());
}

// ---------------------------------------------------------------- what is in it

void PlaylistFolder::fillLocal()
{
    const Playlist *p = Library::self().playlist(m_local);
    if (!p) { // deleted
        close();
        return;
    }
    m_end = true;
    m_model->setVideos(p->videos);
    m_state->setText(tr("This playlist is empty. Right-click a video and choose “Save to”."));
    m_state->setVisible(p->videos.isEmpty());
    filter();
    header();
}

void PlaylistFolder::load()
{
    m_busyNow = true;
    m_busy->show();
    const auto got = [this](const QList<FeedGroup> &groups) {
        for (const FeedGroup &g : groups) {
            add(g.items);
            m_tail = g.more ? g.handle : QString();
        }
    };
    const auto done = [this](const QString &error) {
        m_busyNow = false;
        m_busy->hide();
        if (m_model->videos().isEmpty()) {
            m_end = true;
            m_state->setText(!error.isEmpty() && error != "Nothing here."_L1 ? error : tr("This playlist is empty or private."));
            m_state->show();
            m_whenAll.clear();
            return;
        }
        if (m_list.title.isEmpty() && !m_list.listId.isEmpty()) // opened from a link: its name is with its first video
            Engine::self().call(u"metadata"_s, {{u"videoId"_s, m_model->videos().first().id}, {u"playlistId"_s, m_list.listId}}, this,
                                [this](const QJsonObject &o, const QString &) {
                                    m_list.title = o["playlist"_L1].toObject()["title"_L1].toString();
                                    m_view->setProperty("listTitle", title());
                                    header();
                                });
        m_end = m_tail.isEmpty();
        header();
        if (!m_whenAll.empty() || m_view->verticalScrollBar()->maximum() < 600)
            more();
    };
    if (!Engine::live()) { // made-up content
        QTimer::singleShot(120, this, [this, done] {
            add(Sample::section(u"list"_s + m_list.title, 14));
            done({});
        });
        return;
    }
    if (!m_list.listId.isEmpty())
        Engine::self().groups(u"channel"_s, {{u"channelId"_s, u"VL"_s + m_list.listId}}, this, got, done);
    else
        Engine::self().groups(u"open"_s, {{u"item"_s, m_list.handle}}, this, got, done);
}

void PlaylistFolder::add(const QList<Video> &list)
{
    QSet<QString> have;
    for (const Video &v : m_model->videos())
        have.insert(v.id.isEmpty() ? v.handle : v.id);
    QList<Video> fresh;
    for (Video v : list) {
        const QString key = v.id.isEmpty() ? v.handle : v.id;
        if (have.contains(key) || (v.title.isEmpty() && v.id.isEmpty()))
            continue;
        have.insert(key);
        fresh << v;
    }
    m_model->append(fresh);
    filter();
    header();
}

void PlaylistFolder::more()
{
    if (m_busyNow || m_tail.isEmpty() || m_model->rowCount() > 5000) {
        if (!m_busyNow && !m_whenAll.empty()) {
            const auto all = std::exchange(m_whenAll, {});
            for (const auto &f : all)
                f();
        }
        return;
    }
    m_busyNow = true;
    m_busy->show();
    const int before = m_model->rowCount();
    Engine::self().groups(
        u"more"_s, {{u"group"_s, std::exchange(m_tail, QString())}}, this,
        [this](const QList<FeedGroup> &groups) {
            for (const FeedGroup &g : groups) {
                add(g.items);
                m_tail = g.more ? g.handle : QString();
            }
        },
        [this, before](const QString &) {
            m_busyNow = false;
            m_busy->hide();
            if (m_model->rowCount() == before)
                m_tail.clear();
            m_end = m_tail.isEmpty();
            header();
            if (!m_whenAll.empty())
                more();
        });
}

void PlaylistFolder::loadAll(std::function<void()> done)
{
    m_whenAll.push_back(std::move(done));
    more();
}

void PlaylistFolder::filter()
{
    const QString t = m_filter->text().trimmed();
    for (int i = 0; i < m_model->rowCount(); ++i) {
        const Video &v = m_model->videos()[i];
        m_view->setRowHidden(i, !t.isEmpty() && !v.title.contains(t, Qt::CaseInsensitive) && !v.channel.contains(t, Qt::CaseInsensitive));
    }
}

QList<Video> PlaylistFolder::playable() const
{
    QList<Video> out;
    for (const Video &v : m_model->videos())
        if (v.kind == Video::Video_ && !v.id.isEmpty())
            out << v;
    return out;
}

// ---------------------------------------------------------------- what it does

void PlaylistFolder::play(const Video &v, bool newTab)
{
    if (newTab) { // the folder stays
        Q_EMIT m_host->openInNewTab(v);
        return;
    }
    const auto all = playable();
    auto &lib = Library::self();
    Video x = v;
    if (!m_list.listId.isEmpty() && m_local.isEmpty()) {
        x.listId = m_list.listId;
        lib.playList(title(), m_list.listId, FeedGroup {m_tail, title(), {}, !m_tail.isEmpty(), all}, v.id, true); // the rest follows as it plays
    } else {
        lib.playAll(all, false);
        for (int i = 0; i < all.size(); ++i)
            if (all[i].id == v.id)
                lib.setQueueAt(i);
    }
    const QPointer<TabPage> host = m_host;
    close(false);
    if (host)
        host->goVideo(x);
}

void PlaylistFolder::playAll(bool shuffle)
{
    const auto start = [this, shuffle] {
        const auto all = playable();
        if (all.isEmpty())
            return;
        if (!shuffle) {
            play(all.first(), false);
            return;
        }
        Library::self().playAll(all, true);
        const QPointer<TabPage> host = m_host;
        close(false);
        if (host)
            host->goVideo(Library::self().queue().first());
    };
    shuffle ? loadAll(start) : start();
}

void PlaylistFolder::saveTranscripts()
{
    loadAll([this] {
        QList<Video> all = playable();
        all.removeIf([](const Video &v) { return v.live || v.upcoming; });
        if (!all.isEmpty())
            TranscriptMenu::askAll(window(), all, title());
    });
}

void PlaylistFolder::menu()
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    const auto save = m->addMenu(Glyphs::theme("folder"), tr("Save transcripts to"));
    TranscriptMenu::groups(
        save, this,
        [this](const QString &group) {
            loadAll([this, group] {
                QList<Video> all = playable();
                all.removeIf([](const Video &v) { return v.live || v.upcoming; });
                TranscriptMenu::start(all, group);
            });
        },
        title());
    if (m_local.isEmpty() && !m_list.listId.isEmpty()) {
        connect(m->addAction(Glyphs::theme("bookmark-new"), tr("Keep as a playlist here")), &QAction::triggered, this, [this] {
            loadAll([this] {
                Library::self().createPlaylist(title());
                const auto all = playable();
                for (const Video &v : all)
                    Library::self().setInPlaylist(title(), v, true);
                Q_EMIT Library::self().notice(tr("“%1” is in your playlists").arg(title()), {});
            });
        });
        connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy link")), &QAction::triggered, this,
                [this] { QGuiApplication::clipboard()->setText(u"https://www.youtube.com/playlist?list="_s + m_list.listId); });
        connect(m->addAction(Glyphs::theme("view-fullscreen"), tr("Open as a page")), &QAction::triggered, this,
                [this] { m_host->goSection(u"Channel:VL%1|%2"_s.arg(m_list.listId, title())); });
    }
    if (!m_local.isEmpty())
        connect(m->addAction(Glyphs::theme("edit-delete"), tr("Delete playlist")), &QAction::triggered, this, [this] {
            const QString n = m_local;
            close();
            Library::self().removePlaylist(n);
        });
    m->popup(m_more->mapToGlobal(QPoint(0, m_more->height())));
}

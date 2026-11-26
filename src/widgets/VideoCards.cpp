// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/VideoCards.h"

#include "app/PlaylistFolder.h"
#include "data/Library.h"
#include "data/Settings.h"
#include "data/Transcripts.h"
#include "dialogs/CommentsDialog.h"
#include "dialogs/DownloadDialog.h"
#include "dialogs/SaveMenu.h"
#include "dialogs/TranscriptMenu.h"
#include "services/Engine.h"
#include "services/StreamResolver.h"
#include "services/YouTube.h"
#include "shorts/ShortsView.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "theme/Metrics.h"
#include "widgets/CardMenu.h"
#include "widgets/CardPreview.h"

#include <QClipboard>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>

#include <cmath>
using namespace Qt::StringLiterals;

CardSize &CardSize::self()
{
    static auto *c = new CardSize;
    return *c;
}

void CardSize::change(double factor)
{
    Metrics::setCardScale(factor == 0 ? 1 : Metrics::cardScale() * factor);
    Q_EMIT changed();
}

void seeThrough(QAbstractScrollArea *v)
{
    v->setFrameShape(QFrame::NoFrame);
    v->viewport()->setAutoFillBackground(false);
    QPalette p = v->palette();
    p.setColor(QPalette::Base, Qt::transparent);
    v->setPalette(p);
}

void VideoModel::setVideos(const QList<Video> &v)
{
    beginResetModel();
    m_videos = v;
    endResetModel();
}

void VideoModel::append(const QList<Video> &v)
{
    if (v.isEmpty())
        return;
    beginInsertRows({}, int(m_videos.size()), int(m_videos.size() + v.size()) - 1);
    m_videos += v;
    endInsertRows();
}

void VideoModel::insert(int row, const QList<Video> &v)
{
    if (v.isEmpty())
        return;
    row = qBound(0, row, int(m_videos.size()));
    beginInsertRows({}, row, row + int(v.size()) - 1);
    for (qsizetype i = 0; i < v.size(); ++i)
        m_videos.insert(row + i, v[i]);
    endInsertRows();
}

void VideoModel::removeAt(int row)
{
    if (row < 0 || row >= m_videos.size())
        return;
    beginRemoveRows({}, row, row);
    m_videos.removeAt(row);
    endRemoveRows();
}

QVariant VideoModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid())
        return {};
    const Video &v = m_videos[i.row()];
    switch (role) {
    case Qt::DisplayRole:
        return v.title;
    case Qt::ToolTipRole:
        return v.title;
    case Qt::AccessibleTextRole:
        return u"%1, %2, %3"_s.arg(v.title, v.channel, v.views);
    case VideoRole: {
        if (v.watched > 0 || v.kind != Video::Video_)
            return QVariant::fromValue(v);
        Video x = v; // how far it was watched here
        x.watched = Library::self().fraction(v.id);
        return QVariant::fromValue(x);
    }
    case RemovableRole:
        return m_removable;
    case CurrentRole:
        return i.row() == m_current;
    default:
        return {};
    }
}

void VideoModel::setCurrent(int row)
{
    if (m_current == row)
        return;
    m_current = row;
    if (!m_videos.isEmpty())
        Q_EMIT dataChanged(index(0), index(rowCount() - 1), {CurrentRole});
}

Qt::ItemFlags VideoModel::flags(const QModelIndex &i) const
{
    if (!i.isValid())
        return m_reorderable ? Qt::ItemIsDropEnabled : Qt::NoItemFlags;
    const auto f = QAbstractListModel::flags(i);
    return m_reorderable ? f | Qt::ItemIsDragEnabled : f;
}

static const QString rowMime = QStringLiteral("application/x-glasstube-row");

QStringList VideoModel::mimeTypes() const
{
    return {rowMime};
}

QMimeData *VideoModel::mimeData(const QModelIndexList &l) const
{
    if (l.isEmpty())
        return nullptr;
    auto *d = new QMimeData;
    d->setData(rowMime, QByteArray::number(l.first().row()));
    return d;
}

bool VideoModel::dropMimeData(const QMimeData *d, Qt::DropAction, int row, int, const QModelIndex &parent)
{
    if (!m_reorderable || !d->hasFormat(rowMime))
        return false;
    Q_EMIT moved(d->data(rowMime).toInt(), row >= 0 ? row : parent.isValid() ? parent.row() : rowCount());
    return false; // already moved; the view must not remove the source row
}

VideoView::VideoView(Layout layout, QWidget *parent)
    : QListView(parent)
    , m_layout(layout)
{
    seeThrough(this);
    setMouseTracking(true);
    setVerticalScrollMode(ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setUniformItemSizes(true);
    setItemDelegate(new VideoDelegate(layout, this));
    if (layout != Compact) {
        setViewMode(IconMode);
        setMovement(Static);
        setResizeMode(Adjust);
    }
    m_hover = new QTimer(this); // resting on a card for a moment: it will probably be opened
    m_hover->setSingleShot(true);
    m_hover->setInterval(120);
    connect(m_hover, &QTimer::timeout, this, [this] {
        const Video v = m_hovered.data(VideoModel::VideoRole).value<Video>();
        if (v.kind == Video::Video_ && !v.live && Engine::live())
            StreamResolver::self().prefetchMedia(v.id, 1080);
    });
    m_preview = new QTimer(this); // and then it plays, silently
    m_preview->setSingleShot(true);
    m_preview->setInterval(420);
    connect(m_preview, &QTimer::timeout, this, [this] {
        if (m_hovered.isValid() && m_layout != People && m_layout != Portrait && isVisible() && !property("noPreview").toBool())
            CardPreview::self().start(this, m_hovered);
    });
    for (auto *bar : {verticalScrollBar(), horizontalScrollBar()})
        connect(bar, &QScrollBar::valueChanged, this, [this] {
            if (m_menu)
                m_menu->leave();
        });
    verticalScrollBar()->setSingleStep(40);
    m_ahead = new QTimer(this); // what is just off screen, once this has settled
    m_ahead->setSingleShot(true);
    m_ahead->setInterval(140);
    connect(m_ahead, &QTimer::timeout, this, &VideoView::lookAhead);
    for (auto *bar : {verticalScrollBar(), horizontalScrollBar()}) {
        connect(bar, &QScrollBar::valueChanged, m_ahead, qOverload<>(&QTimer::start));
        connect(bar, &QScrollBar::rangeChanged, m_ahead, qOverload<>(&QTimer::start));
    }
    // Pictures come in bursts: drawn once a frame, and only where one can see them.
    auto *redraw = new QTimer(this);
    redraw->setSingleShot(true);
    redraw->setInterval(16);
    connect(redraw, &QTimer::timeout, viewport(), qOverload<>(&QWidget::update));
    connect(&Thumbs::self(), &Thumbs::arrived, this, [this, redraw] {
        if (!redraw->isActive() && isVisible() && !visibleRegion().isEmpty())
            redraw->start();
    });
    connect(&CardSize::self(), &CardSize::changed, this, [this] {
        fit();
        scheduleDelayedItemsLayout();
    });
}

/// Pictures of the cards one gets to next: a page further down, or to the side.
void VideoView::lookAhead()
{
    const auto *m = qobject_cast<VideoModel *>(model());
    if (!m || !isVisible() || m_layout == People)
        return;
    const QRect seen = visibleRegion().boundingRect();
    if (seen.isEmpty())
        return;
    const QRect near = seen.adjusted(0, -seen.height() / 2, m_shelf ? seen.width() : 0, qMax(seen.height(), 400));
    int n = 0;
    for (int i = 0; i < m->rowCount() && n < 48; ++i)
        if (const QRect r = visualRect(m->index(i, 0)); near.intersects(r)) {
            Thumbs::self().expect(m->videos()[i]);
            ++n;
        }
}

void VideoView::fit()
{
    const QFontMetrics fm(font());
    if (m_layout != Compact) {
        const int avail = width() - (m_fit ? 1 : verticalScrollBar()->sizeHint().width() + 4);
        const int person = int(Metrics::px(132) * qBound(0.75, Metrics::cardScale(), 1.6));
        const int columns = m_layout == People ? qMax(1, avail / person) : Metrics::columns(avail, m_layout == Portrait, Metrics::cardScale());
        const int w = m_layout == People ? qMin(person, avail) : avail / columns; // people stay close together
        const QSize cell = m_layout == People ? QSize(w, w * 5 / 8 + fm.height() * 3 + 22)
            : m_layout == Grid                ? QSize(w, (w - 16) * 9 / 16 + fm.height() * 4 + 34)
                                              : QSize(w, (w - 16) * 16 / 9 + fm.height() * 3 + 30);
        if (gridSize() != cell)
            setGridSize(cell);
    }
    if (m_shelf) {
        setFixedHeight(gridSize().height() + 2);
    } else if (m_fit && model()) {
        const int n = model()->rowCount();
        const int columns = m_layout == Compact ? 1 : qMax(1, (width() - 1) / qMax(1, gridSize().width()));
        const int cell = m_layout == Compact ? (n ? sizeHintForRow(0) : 0) : gridSize().height();
        const int h = (n + columns - 1) / columns * cell + 2;
        if (height() != h)
            setFixedHeight(h);
    }
}

void VideoView::setFitContents(bool on)
{
    m_fit = on;
    setVerticalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    refit();
}

void VideoView::refit()
{
    fit();
}

void VideoView::setShelf(bool on)
{
    m_shelf = on;
    setWrapping(!on);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollMode(ScrollPerPixel);
    m_fit = true;
    fit();
}

/// A page to the side, gliding.
void VideoView::slide(int direction)
{
    auto *bar = horizontalScrollBar();
    const int cell = qMax(1, gridSize().width()), page = qMax(1, width() / cell) * cell;
    m_slide.snap(bar->value());
    m_slide.target = qBound(0, (bar->value() + direction * page + cell / 2) / cell * cell, bar->maximum());
    FrameClock::self().run(bar, [this, bar](double dt) {
        const bool more = m_slide.step(dt);
        bar->setValue(qRound(m_slide.value));
        return more;
    });
}

void VideoView::setModel(QAbstractItemModel *m)
{
    QListView::setModel(m);
    connect(m, &QAbstractItemModel::modelReset, this, &VideoView::refit);
    connect(m, &QAbstractItemModel::rowsInserted, this, &VideoView::refit);
    connect(m, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &, int first) {
        m_ahead->start();
        if (m_born.isEmpty() || first > m_born.last().first + 20)
            m_born << qMakePair(first, 0.0);
        animate();
    });
    connect(m, &QAbstractItemModel::modelReset, this, [this] {
        m_born = {qMakePair(0, 0.0)};
        animate();
    });
    if (m->rowCount())
        m_born = {qMakePair(0, 0.0)};
    connect(m, &QAbstractItemModel::rowsRemoved, this, &VideoView::refit);
    if (auto *v = qobject_cast<VideoModel *>(m); v && v->flags({}) & Qt::ItemIsDropEnabled) {
        setDragDropMode(InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
    }
}

void VideoView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        if (e->angleDelta().y())
            CardSize::self().change(e->angleDelta().y() > 0 ? 1.08 : 1 / 1.08);
        e->accept();
        return;
    }
    if (m_shelf) { // sideways here, up and down for the page
        const QPoint d = e->angleDelta();
        const int dx = d.x() ? d.x() : e->modifiers() & Qt::ShiftModifier ? d.y() : 0;
        if (dx) {
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (e->pixelDelta().x() ? e->pixelDelta().x() : dx));
            e->accept();
            return;
        }
    }
    m_fit ? e->ignore() : QListView::wheelEvent(e); // let the page scroll
}

void VideoView::currentChanged(const QModelIndex &now, const QModelIndex &before)
{
    QListView::currentChanged(now, before);
    if (!m_fit || !now.isValid())
        return;
    for (QWidget *w = parentWidget(); w; w = w->parentWidget())
        if (auto *area = qobject_cast<QScrollArea *>(w)) {
            const QRect r = visualRect(now);
            const QPoint c = viewport()->mapTo(area->widget(), r.center());
            area->ensureVisible(c.x(), c.y(), 0, r.height() / 2);
            return;
        }
}

void VideoView::resizeEvent(QResizeEvent *e)
{
    fit();
    QListView::resizeEvent(e);
    if (m_layout == Compact)
        scheduleDelayedItemsLayout();
}

void VideoView::mouseMoveEvent(QMouseEvent *e)
{
    QListView::mouseMoveEvent(e);
    const QModelIndex i = indexAt(e->position().toPoint());
    if (i == m_hovered)
        CardPreview::self().hover(e->position().toPoint());
    if (i.isValid()) {
        const QRect r = visualRect(i);
        m_tiltX.target = qBound(-1.0, 2 * (e->position().x() - r.left()) / qMax(1, r.width()) - 1, 1.0);
        m_tiltY.target = qBound(-1.0, 2 * (e->position().y() - r.top()) / qMax(1, r.height()) - 1, 1.0);
        animate();
    }
    if (i != m_hovered) {
        leaveHover();
        m_hovered = i;
        m_lift.target = i.isValid() ? 1 : 0;
        animate();
        i.isValid() ? m_hover->start() : m_hover->stop();
        i.isValid() ? m_preview->start() : m_preview->stop();
    }
    if (m_layout != People && !property("noMenu").toBool()) {
        if (!m_menu)
            m_menu = new CardMenu(this);
        m_menu->showFor(i);
    }
}

void VideoView::leaveEvent(QEvent *e)
{
    QListView::leaveEvent(e);
    m_hover->stop();
    leaveHover();
    animate();
}

void VideoView::leaveHover()
{
    m_preview->stop();
    if (m_menu)
        m_menu->leave();
    if (m_hovered.isValid())
        CardPreview::self().stop();
    m_fallen = m_hovered; // the card left behind sinks on its own
    m_fall.snap(m_lift.value);
    m_fall.target = 0;
    m_lift.snap(0);
    m_tiltX.target = m_tiltY.target = 0;
    m_hovered = QModelIndex();
}

double VideoView::lift(const QModelIndex &i) const
{
    return i == m_hovered ? m_lift.value : i == m_fallen ? m_fall.value : 0;
}

double VideoView::appeared(const QModelIndex &i) const
{
    if (m_born.isEmpty() || FrameClock::speed() == 0)
        return 1;
    for (auto it = m_born.crbegin(); it != m_born.crend(); ++it)
        if (i.row() >= it->first) {
            const double t = (it->second - qMin(i.row() - it->first, 14) * 0.028) / 0.34;
            return t >= 1 ? 1 : t <= 0 ? 0 : 1 - std::pow(1 - t, 3);
        }
    return 1;
}

void VideoView::animate()
{
    FrameClock::self().run(this, [this](double dt) {
        bool more = m_lift.step(dt);
        more |= m_fall.step(dt);
        more |= m_tiltX.step(dt);
        more |= m_tiltY.step(dt);
        more |= m_press.step(dt);
        bool whole = false;
        for (auto &b : m_born)
            b.second += dt;
        if (!m_born.isEmpty()) {
            whole = more = true;
            if (m_born.last().second > 0.9)
                m_born.clear();
        }
        if (m_waiting) {
            m_waiting = false; // painting sets it again while pictures are missing
            m_shimmer += dt;
            setProperty("shimmer", m_shimmer);
            whole = more = true;
        }
        if (whole) {
            viewport()->update();
        } else {
            for (const auto &i : {m_hovered, m_fallen})
                if (i.isValid())
                    viewport()->update(visualRect(i).adjusted(-14, -14, 14, 14));
        }
        return more;
    });
}

void VideoView::mousePressEvent(QMouseEvent *e)
{
    m_pressed = indexAt(e->position().toPoint());
    if (e->button() == Qt::LeftButton && m_pressed.isValid()) {
        m_press.target = 1;
        animate();
    }
    QListView::mousePressEvent(e);
}

void VideoView::mouseReleaseEvent(QMouseEvent *e)
{
    const QModelIndex i = indexAt(e->position().toPoint());
    m_press.target = 0;
    animate();
    if (e->button() == Qt::LeftButton && CardPreview::self().click(e->position().toPoint()))
        return;
    const bool same = i.isValid() && i == m_pressed;
    m_pressed = QPersistentModelIndex();
    QListView::mouseReleaseEvent(e);
    const QVariant v = same ? i.data(VideoModel::VideoRole) : QVariant();
    if (!v.isValid())
        return;
    if (e->button() == Qt::LeftButton && i.data(VideoModel::RemovableRole).toBool()
        && VideoDelegate::removeRect(visualRect(i)).contains(e->position().toPoint())) {
        Q_EMIT removeRequested(i.row());
        return;
    }
    if (e->button() == Qt::MiddleButton || e->button() == Qt::LeftButton)
        Q_EMIT rowOpened(i.row());
    if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && e->modifiers() & Qt::ControlModifier))
        open(v.value<Video>(), true);
    else if (e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier)
        open(v.value<Video>(), false);
}

void VideoView::open(const Video &v, bool newTab)
{
    if (v.kind == Video::Video_ && !newTab && m_pressed.isValid() == false) {
        const QModelIndex at = indexAt(viewport()->mapFromGlobal(QCursor::pos()));
        const QModelIndex i = at.isValid() ? at : currentIndex();
        if (i.isValid() && i.data(VideoModel::VideoRole).value<Video>().id == v.id) {
            const QRect t = VideoDelegate::thumbRect(m_layout, visualRect(i));
            Hero::remember(v.id, Thumbs::self().get(v, t.size(), devicePixelRatioF()), QRect(viewport()->mapToGlobal(t.topLeft()), t.size()));
        }
    }
    if (v.shorts && !newTab && v.kind == Video::Video_) { // in the Shorts player, with the rest of its row
        QList<Video> list;
        int at = 0;
        if (auto *m = qobject_cast<VideoModel *>(model()))
            for (const Video &x : m->videos())
                if (x.shorts && x.kind == Video::Video_) {
                    if (x.id == v.id)
                        at = int(list.size());
                    list << x;
                }
        ShortsView::hand(list.isEmpty() ? QList<Video> {v} : list, at);
        Q_EMIT openSection(u"Short:"_s + v.id);
        return;
    }
    if (v.kind == Video::Channel)
        Q_EMIT openSection(u"Channel:%1|%2"_s.arg(v.channelId, v.title));
    else if (v.kind == Video::List && !v.id.isEmpty() && v.listId.startsWith("RD"_L1)) { // a mix starts playing; its list becomes the queue
        Video first = v;
        first.kind = Video::Video_;
        first.seconds = 0;
        Q_EMIT openVideo(first, newTab);
    } else if (v.kind == Video::List) {
        QRect from;
        for (int row = 0; model() && row < model()->rowCount() && from.isNull(); ++row) {
            const QModelIndex i = model()->index(row, 0);
            const Video x = i.data(VideoModel::VideoRole).value<Video>();
            if (x.handle == v.handle && x.listId == v.listId && x.title == v.title) {
                const QRect t = VideoDelegate::thumbRect(m_layout, visualRect(i));
                from = QRect(viewport()->mapToGlobal(t.topLeft()), t.size());
            }
        }
        if (newTab || !PlaylistFolder::open(this, v, from)) // over this page, like a folder
            Q_EMIT openSection(v.listId.isEmpty() ? u"List:%1|%2"_s.arg(v.handle, v.title) : u"Channel:VL%1|%2"_s.arg(v.listId, v.title));
    } else {
        Video x = v;
        if (const double at = CardPreview::self().position(v.id); at > 14) // goes on where the preview is
            x.startSeconds = int(at);
        CardPreview::self().stop();
        Q_EMIT openVideo(x, newTab);
    }
}

void VideoView::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        if (const QVariant v = currentIndex().data(VideoModel::VideoRole); v.isValid()) {
            Q_EMIT rowOpened(currentIndex().row());
            open(v.value<Video>(), e->modifiers() & Qt::ControlModifier);
            return;
        }
    } else if (e->key() == Qt::Key_Delete && currentIndex().data(VideoModel::RemovableRole).toBool()) {
        Q_EMIT removeRequested(currentIndex().row());
        return;
    }
    QListView::keyPressEvent(e);
}

void VideoView::contextMenuEvent(QContextMenuEvent *e)
{
    const QVariant d = indexAt(e->pos()).data(VideoModel::VideoRole);
    if (!d.isValid())
        return;
    const Video v = d.value<Video>();
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    if (v.kind != Video::Video_) {
        connect(m->addAction(Glyphs::theme("document-open"), tr("Open")), &QAction::triggered, this, [this, v] { open(v, false); });
        if (v.kind == Video::List && !v.listId.isEmpty() && !v.listId.startsWith("RD"_L1)) // a mix has no end
            connect(m->addAction(Glyphs::theme("view-list-text"), tr("Save all transcripts")), &QAction::triggered, this, [v] {
                Transcripts::self().fetchLinks(u"https://www.youtube.com/playlist?list="_s + v.listId, appSettings().value("transcripts/language").toString());
                Q_EMIT Library::self().notice(tr("Saving transcripts…"), {});
            });
        m->popup(e->globalPos());
        return;
    }
    connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play")), &QAction::triggered, this, [this, v] { Q_EMIT openVideo(v, false); });
    connect(m->addAction(Glyphs::theme("tab-new"), tr("Open in new tab")), &QAction::triggered, this, [this, v] { Q_EMIT openVideo(v, true); });
    m->addSeparator();
    connect(m->addAction(Glyphs::theme("media-skip-forward"), tr("Play next")), &QAction::triggered, this, [v] { Library::self().enqueue(v, true); });
    connect(m->addAction(Glyphs::theme("media-playlist-append"), tr("Add to queue")), &QAction::triggered, this,
            [this, v, at = QPersistentModelIndex(indexAt(e->pos()))] {
                Library::self().enqueue(v);
                if (at.isValid()) {
                    const QRect t = VideoDelegate::thumbRect(m_layout, visualRect(at));
                    Q_EMIT Library::self().queuedFrom(Thumbs::self().get(v, t.size(), devicePixelRatioF()),
                                                      QRect(viewport()->mapToGlobal(t.topLeft()), t.size()));
                }
            });
    const QRect pic = VideoDelegate::thumbRect(m_layout, visualRect(indexAt(e->pos())));
    CardMenu::fill(m, v, this, QRect(viewport()->mapToGlobal(pic.topLeft()), pic.size()));
    SaveMenu::fill(m->addMenu(Glyphs::theme("bookmark-new"), tr("Save to")), v);
    connect(m->addAction(Glyphs::theme("folder-download"), tr("Download…")), &QAction::triggered, this, [this, v] { DownloadDialog::ask(v, window()); });
    TranscriptMenu::add(m, v, this, [this](const QString &s) { Q_EMIT openSection(s); });
    CommentsDialog::addTo(m, v, this);
    if (auto *vm = qobject_cast<VideoModel *>(model())) {
        QList<Video> all;
        for (const Video &x : vm->videos())
            if (x.kind == Video::Video_ && !x.live && !x.upcoming && !x.id.isEmpty() && Transcripts::self().anyKey(x.id).isEmpty())
                all << x;
        if (all.size() > 1)
            connect(m->addAction(Glyphs::theme("view-list-text"), tr("Save transcripts of all shown…")), &QAction::triggered, this,
                    [this, all] { TranscriptMenu::askAll(window(), all, property("listTitle").toString()); });
    }
    if (indexAt(e->pos()).data(VideoModel::RemovableRole).toBool())
        connect(m->addAction(Glyphs::theme("list-remove"), tr("Remove")), &QAction::triggered, this,
                [this, row = indexAt(e->pos()).row()] { Q_EMIT removeRequested(row); });
    m->addSeparator();
    if (!v.channelId.isEmpty())
        connect(m->addAction(Glyphs::theme("im-user"), tr("Open channel")), &QAction::triggered, this,
                [this, v] { Q_EMIT openSection(u"Channel:%1|%2"_s.arg(v.channelId, v.channel)); });
    if (v.canDismiss && !v.handle.isEmpty() && Engine::self().signedIn()) {
        const int row = indexAt(e->pos()).row();
        const auto dismiss = [this, v, row](const QString &method) {
            Engine::self().act(method, {{u"item"_s, v.handle}}, [this, row, id = v.id](const QString &error) {
                auto *vm = qobject_cast<VideoModel *>(model());
                if (error.isEmpty() && vm && row < vm->rowCount() && vm->videos()[row].id == id)
                    vm->removeAt(row);
            });
        };
        connect(m->addAction(Glyphs::theme("dialog-cancel"), tr("Not interested")), &QAction::triggered, this, [dismiss] { dismiss(u"notInterested"_s); });
        connect(m->addAction(Glyphs::theme("im-ban-user"), tr("Don’t recommend channel")), &QAction::triggered, this,
                [dismiss] { dismiss(u"notRecommendChannel"_s); });
    }
    if (YouTube::isReal(v.id))
        connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy link")), &QAction::triggered, this,
                [v] { QGuiApplication::clipboard()->setText(YouTube::url(v.id)); });
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy title")), &QAction::triggered, this, [v] { QGuiApplication::clipboard()->setText(v.title); });
    m->popup(e->globalPos());
}

VideoDelegate::VideoDelegate(VideoView::Layout layout, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_layout(layout)
{
}

/// Narrow panels get smaller pictures; full-width lists slightly larger ones.
static int thumbWidth(int rowWidth)
{
    const double s = Metrics::unit() * qBound(0.75, Metrics::cardScale(), 1.5);
    return rowWidth > 620 ? int(qMin(rowWidth * 0.34, 200 * s)) : qBound(84, int(rowWidth * 0.40), int(168 * s));
}

QRect VideoDelegate::thumbRect(VideoView::Layout l, const QRect &item)
{
    if (l == VideoView::Compact) {
        const QRect box = item.adjusted(8, 5, -6, -5);
        const int tw = thumbWidth(item.width());
        return {box.left(), box.top(), tw, tw * 9 / 16};
    }
    const QRect box = item.adjusted(8, 8, -8, -8);
    return {box.topLeft(), QSize(box.width(), l == VideoView::Grid ? box.width() * 9 / 16 : box.width() * 16 / 9)};
}

QRect VideoDelegate::removeRect(const QRect &item)
{
    return {item.right() - 32, item.center().y() - 13, 26, 26};
}

static QColor faded(const QPalette &p)
{
    QColor c = p.color(QPalette::Text);
    c.setAlphaF(0.68f);
    return c;
}

/// Word-wrapped text limited to `lines`, the last one elided. Returns the lines used.
static int drawLines(QPainter *p, const QRectF &r, const QString &text, const QFont &f, int lines)
{
    QTextLayout tl(text, f);
    const QFontMetricsF fm(f);
    tl.beginLayout();
    int n = 0;
    for (; n < lines; ++n) {
        QTextLine l = tl.createLine();
        if (!l.isValid())
            break;
        l.setLineWidth(r.width());
        const bool more = l.textStart() + l.textLength() < text.size();
        const QString part
            = n == lines - 1 && more ? fm.elidedText(text.mid(l.textStart()), Qt::ElideRight, r.width()) : text.mid(l.textStart(), l.textLength());
        p->setFont(f);
        p->drawText(QPointF(r.x(), r.y() + fm.ascent() + n * fm.height()), part);
    }
    tl.endLayout();
    return n;
}

static void drawThumb(QPainter *p, const QRect &r, const QPixmap &pm, bool hover, const QString &badge, bool live, double watched, const QPalette &pal,
                      const QWidget *widget = nullptr)
{
    QPainterPath clip;
    clip.addRoundedRect(r, 8, 8);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->setClipPath(clip);
    p->drawPixmap(r, pm);
    if (Thumbs::isPlaceholder(pm)) { // a soft light passing over what is still on its way
        auto *view = const_cast<VideoView *>(qobject_cast<const VideoView *>(widget));
        const double at = view ? std::fmod(view->property("shimmer").toDouble() * 0.75, 1.6) - 0.3 : 0;
        QLinearGradient g(r.left() + r.width() * (at - 0.3), 0, r.left() + r.width() * (at + 0.3), r.height() * 0.4);
        QColor c = pal.color(QPalette::WindowText);
        c.setAlpha(0);
        g.setColorAt(0, c);
        c.setAlpha(26);
        g.setColorAt(0.5, c);
        c.setAlpha(0);
        g.setColorAt(1, c);
        p->fillRect(r, g);
        if (view)
            view->noteWaiting();
    }
    if (hover)
        p->fillRect(r, QColor(255, 255, 255, 28));
    if (watched > 0) {
        p->fillRect(QRect(r.left(), r.bottom() - 3, r.width(), 4), QColor(0, 0, 0, 140));
        p->fillRect(QRect(r.left(), r.bottom() - 3, int(r.width() * watched), 4), pal.color(QPalette::Highlight));
    }
    p->setClipping(false);
    if (!badge.isEmpty()) {
        QFont f = p->font();
        f.setPointSizeF(f.pointSizeF() * 0.85);
        f.setBold(true);
        p->setFont(f);
        const QSize s = p->fontMetrics().size(0, badge) + QSize(10, 3);
        const QRect b(r.right() - s.width() - 5, r.bottom() - s.height() - 7, s.width(), s.height());
        p->setPen(Qt::NoPen);
        p->setBrush(live ? QColor(200, 40, 50, 230) : QColor(0, 0, 0, 180)); // text over a picture, not themed
        p->drawRoundedRect(b, 4, 4);
        p->setPen(Qt::white);
        p->drawText(b, Qt::AlignCenter, badge);
    }
    p->restore();
}

void VideoDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const QVariant d = i.data(VideoModel::VideoRole);
    const bool chapter = i.data(VideoModel::StartRole).isValid();
    const Video v = d.value<Video>();
    const bool hover = o.state & QStyle::State_MouseOver, sel = o.state & QStyle::State_Selected;
    const qreal dpr = p->device()->devicePixelRatioF();
    const QFontMetrics fm(o.font);
    const auto *owner = qobject_cast<const VideoView *>(o.widget);
    const double up = owner ? owner->lift(i) : 0, in = owner ? owner->appeared(i) : 1;
    p->save();
    if (in < 1) {
        p->setOpacity(in);
        p->translate(0, (1 - in) * 18);
    }
    p->setLayoutDirection(v.title.isRightToLeft() ? Qt::RightToLeft : Qt::LeftToRight); // the words decide, not the interface
    if (owner && (up > 0.002 || owner->pressed(i) > 0.002)) { // rises, leans toward the pointer, gives when pressed
        const QPointF c = QRectF(o.rect).center(), tilt = owner->tilt(i);
        const double s = 1 + 0.022 * up - 0.03 * owner->pressed(i);
        QTransform t;
        t.translate(c.x(), c.y() - 3 * up);
        if (m_layout != VideoView::Compact) {
            t.rotate(tilt.x() * 2.6 * up, Qt::YAxis, 900);
            t.rotate(-tilt.y() * 2.2 * up, Qt::XAxis, 900);
        }
        t.scale(s, s);
        t.translate(-c.x(), -c.y());
        p->setTransform(t, true);
    }
    if (up > 0.01 && m_layout != VideoView::Compact) { // its shadow
        const QRectF th = thumbRect(m_layout, o.rect);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        for (int k = 5; k > 0; --k) {
            p->setBrush(QColor(0, 0, 0, int(9 * up)));
            p->drawRoundedRect(th.adjusted(-k * 1.6, -k * 0.6 + 4 * up, k * 1.6, k * 2.2 + 4 * up), 9 + k, 9 + k);
        }
    }
    if (hover || sel) {
        QColor c = o.palette.color(QPalette::Highlight);
        c.setAlphaF(sel ? 0.30f : 0.16f);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 2, -2, -2), 8, 8);
    }
    const bool current = i.data(VideoModel::CurrentRole).toBool();
    if (current) {
        QColor c = o.palette.color(QPalette::Highlight);
        c.setAlphaF(0.20f);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(o.rect).adjusted(2, 2, -2, -2), 8, 8);
        p->setBrush(o.palette.color(QPalette::Highlight));
        p->drawRoundedRect(QRectF(o.rect.left() + 2, o.rect.top() + 14, 3, o.rect.height() - 28), 1.5, 1.5);
    }
    const QString badge = v.live ? tr("LIVE")
        : chapter                ? QString()
        : v.upcoming             ? tr("UPCOMING")
        : v.kind == Video::List  ? (v.badge.isEmpty() ? QString() : u"☰ "_s + v.badge)
        : v.seconds > 0          ? Sample::duration(v.seconds)
                                 : QString();
    QFont bold = o.font;
    bold.setBold(true);

    if (m_layout == VideoView::People) {
        const QRect box = o.rect.adjusted(4, 6, -4, -4);
        const int d = o.rect.width() * 5 / 8;
        p->drawPixmap(box.center().x() - d / 2, box.top() + 2, Thumbs::self().avatar(v.image, v.title, d, dpr));
        p->setPen(o.palette.color(QPalette::Text));
        const int y = box.top() + d + 8;
        p->setFont(bold);
        p->drawText(QRect(box.left(), y, box.width(), fm.height()), Qt::AlignHCenter, QFontMetrics(bold).elidedText(v.title, Qt::ElideRight, box.width()));
        p->setPen(faded(o.palette));
        p->setFont(o.font);
        p->drawText(QRect(box.left(), y + fm.height(), box.width(), fm.height()), Qt::AlignHCenter, fm.elidedText(v.views, Qt::ElideRight, box.width()));
    } else if (m_layout == VideoView::Grid) {
        const QRect box = o.rect.adjusted(8, 8, -8, -8);
        const QRect th(box.topLeft(), QSize(box.width(), box.width() * 9 / 16));
        if (v.kind == Video::Channel) {
            const int d = qMin(th.height(), th.width()) - 8;
            p->drawPixmap(th.center().x() - d / 2, th.top() + 4, Thumbs::self().avatar(v.image, v.title, d, dpr));
            p->setPen(o.palette.color(QPalette::Text));
            p->setFont(bold);
            p->drawText(QRect(box.left(), th.bottom() + 8, box.width(), fm.height()), Qt::AlignHCenter,
                        QFontMetrics(bold).elidedText(v.title, Qt::ElideRight, box.width()));
            p->setPen(faded(o.palette));
            p->setFont(o.font);
            p->drawText(QRect(box.left(), th.bottom() + 10 + fm.height(), box.width(), fm.height()), Qt::AlignHCenter,
                        fm.elidedText(v.views, Qt::ElideRight, box.width()));
            p->restore();
            return;
        }
        drawThumb(p, th, Thumbs::self().get(v, th.size(), dpr), hover, badge, v.live, v.watched, o.palette, o.widget);
        const bool sample = !YouTube::isReal(v.id) && v.handle.isEmpty();
        const int av = sample ? 32 : 0, x = box.left() + (sample ? av + 10 : 2), y = th.bottom() + 9;
        if (sample)
            p->drawPixmap(box.left(), y, Sample::avatar(v.channel, av, dpr));
        p->setPen(o.palette.color(QPalette::Text));
        const int used = drawLines(p, QRectF(x, y, box.right() - x, fm.height() * 2), v.title, bold, 2);
        p->setPen(faded(o.palette));
        p->setFont(o.font);
        const int ty = y + fm.height() * used + 3;
        p->drawText(QRect(x, ty, box.right() - x, fm.height()), Qt::AlignLeft, fm.elidedText(v.channel, Qt::ElideRight, box.right() - x));
        const QString meta = v.age.isEmpty() ? v.views : v.views + u" · "_s + v.age;
        p->drawText(QRect(x, ty + fm.height(), box.right() - x, fm.height()), Qt::AlignLeft, fm.elidedText(meta, Qt::ElideRight, box.right() - x));
    } else if (m_layout == VideoView::Portrait) {
        const QRect box = o.rect.adjusted(8, 8, -8, -8);
        const QRect th(box.topLeft(), QSize(box.width(), box.width() * 16 / 9));
        drawThumb(p, th, Thumbs::self().get(v, th.size(), dpr), hover, {}, false, 0, o.palette, o.widget);
        p->setPen(o.palette.color(QPalette::Text));
        const int used = drawLines(p, QRectF(box.left(), th.bottom() + 8, box.width(), fm.height() * 2), v.title, bold, 2);
        p->setPen(faded(o.palette));
        p->setFont(o.font);
        p->drawText(QRect(box.left(), th.bottom() + 10 + fm.height() * used, box.width(), fm.height()), Qt::AlignLeft, v.views);
    } else {
        QRect box = o.rect.adjusted(8, 5, -6, -5);
        const bool removable = i.data(VideoModel::RemovableRole).toBool();
        if (removable)
            box.setRight(box.right() - 26);
        if (removable && (hover || sel)) {
            const QRectF x = removeRect(o.rect);
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(faded(o.palette), 1.6, Qt::SolidLine, Qt::RoundCap));
            const QRectF c = x.adjusted(8, 8, -8, -8);
            p->drawLine(c.topLeft(), c.bottomRight());
            p->drawLine(c.topRight(), c.bottomLeft());
        }
        const int tw = thumbWidth(o.rect.width());
        const QRect th(box.left(), box.top(), tw, tw * 9 / 16);
        const int x = th.right() + 10, w = box.right() - x;
        if (chapter) {
            const double start = i.data(VideoModel::StartRole).toDouble();
            const QString picture = i.data(Qt::UserRole + 22).toString();
            QPixmap pm = picture.isEmpty() ? QPixmap() : Thumbs::self().url(picture, th.size(), dpr);
            if (pm.isNull())
                pm = Thumbs::self().get(i.data(Qt::UserRole + 20).toString(), th.size(), dpr, int(start / 4));
            drawThumb(p, th, pm, hover, {}, false, 0, o.palette, o.widget);
            p->setPen(o.palette.color(QPalette::Text));
            drawLines(p, QRectF(x, box.top() + 2, w, fm.height() * 2), i.data().toString(), bold, 2);
            p->setFont(o.font);
            p->setPen(o.palette.color(QPalette::Highlight));
            p->drawText(QPoint(x, th.bottom() - 4), Sample::duration(start));
            if (const double len = i.data(Qt::UserRole + 21).toDouble(); len > 0) {
                p->setPen(faded(o.palette));
                p->drawText(QPoint(x + fm.horizontalAdvance(Sample::duration(start)) + 8, th.bottom() - 4), u"· "_s + Sample::duration(len));
            }
        } else {
            if (v.kind == Video::Channel)
                p->drawPixmap(th.center().x() - th.height() / 2, th.top(), Thumbs::self().avatar(v.image, v.title, th.height(), dpr));
            else
                drawThumb(p, th, Thumbs::self().get(v, th.size(), dpr), hover, badge, v.live, v.watched, o.palette, o.widget);
            p->setPen(o.palette.color(QPalette::Text));
            const int used = drawLines(p, QRectF(x, box.top(), w, fm.height() * 2), v.title, bold, 2);
            p->setPen(faded(o.palette));
            p->setFont(o.font);
            const int y = box.top() + fm.height() * used + 2;
            p->drawText(QRect(x, y, w, fm.height()), Qt::AlignLeft, fm.elidedText(v.channel, Qt::ElideRight, w));
            const QString meta = v.age.isEmpty() || w < 260 ? v.views : v.views + u" · "_s + v.age;
            p->drawText(QRect(x, y + fm.height(), w, fm.height()), Qt::AlignLeft, fm.elidedText(meta, Qt::ElideRight, w));
        }
    }
    if (o.state & QStyle::State_HasFocus && o.state & QStyle::State_KeyboardFocusChange) {
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(o.palette.color(QPalette::Highlight), 2));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(QRectF(o.rect).adjusted(3, 3, -3, -3), 8, 8);
    }
    p->restore();
}

QSize VideoDelegate::sizeHint(const QStyleOptionViewItem &o, const QModelIndex &) const
{
    const auto *view = qobject_cast<const VideoView *>(o.widget);
    if (m_layout != VideoView::Compact)
        return view ? view->gridSize() : QSize(250, 240);
    const int w = view ? view->viewport()->width() : 300;
    const int tw = thumbWidth(w);
    return {w, qMax(tw * 9 / 16, QFontMetrics(o.font).height() * 4 + 2) + 10};
}

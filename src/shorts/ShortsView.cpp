// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "shorts/ShortsView.h"

#include "data/Library.h"
#include "data/Settings.h"
#include "dialogs/CommentsDialog.h"
#include "dialogs/DownloadDialog.h"
#include "dialogs/SaveMenu.h"
#include "dialogs/SignInDialog.h"
#include "dialogs/TranscriptMenu.h"
#include "services/Engine.h"
#include "services/MediaCache.h"
#include "services/ShortsPool.h"
#include "services/StreamResolver.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "theme/Hero.h"
#include "theme/Metrics.h"
#include "theme/Motion.h"
#include "watch/CommentsPanel.h"
#include "watch/VideoSurface.h"
#include "widgets/Common.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <cmath>
using namespace Qt::StringLiterals;

static QString s_clip;
static QPair<QList<Video>, int> s_handed;

void ShortsView::setSampleClip(const QString &f)
{
    s_clip = f;
}
QString ShortsView::sampleClip()
{
    return s_clip;
}
void ShortsView::hand(const QList<Video> &list, int at)
{
    s_handed = {list, at};
}
QPair<QList<Video>, int> ShortsView::take()
{
    return std::exchange(s_handed, {});
}

// ---------------------------------------------------------------- one Short

/// Words over a picture, so white on a shade; lets the mouse through to the view.
class ShortFace : public QWidget
{
public:
    explicit ShortFace(ShortCell *c)
        : QWidget(c->surface())
        , m_cell(c)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
    }
    QRectF channelRect; // in the cell

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        const Video &v = m_cell->m_video;
        const QRectF r = rect();
        if (m_cell->m_poster > 0.01) { // until there is a moving picture
            p.setOpacity(m_cell->m_poster);
            const QPixmap pm = Thumbs::self().get(v, size(), devicePixelRatioF());
            p.fillRect(r, Qt::black);
            p.drawPixmap(r, pm, pm.rect());
            p.setOpacity(1);
        }
        QLinearGradient g(0, r.height() * 0.62, 0, r.height());
        g.setColorAt(0, QColor(0, 0, 0, 0));
        g.setColorAt(1, QColor(0, 0, 0, 170));
        p.fillRect(r, g);
        const int m = qMax(10, width() / 28);
        QFont b = font();
        b.setBold(true);
        const QFontMetrics fm(font()), bm(b);
        // title (two lines), above it the channel
        const QRect space(m, 0, width() - 2 * m - reserve, 1000);
        const QString title = v.title.simplified();
        QRect t = bm.boundingRect(space, Qt::TextWordWrap, title);
        const int th = qMin(t.height(), bm.lineSpacing() * 2);
        const int top = height() - m - 8 - th;
        p.setFont(b);
        p.setPen(Qt::white);
        p.save();
        p.setClipRect(QRect(m, top, space.width(), th));
        p.drawText(QRect(m, top, space.width(), th + bm.lineSpacing()), Qt::TextWordWrap, title);
        p.restore();
        p.setFont(font());
        if (!v.channel.isEmpty()) {
            p.setPen(QColor(255, 255, 255, 225));
            p.drawText(QPointF(m, top - fm.descent() - 5), fm.elidedText(v.channel, Qt::ElideRight, space.width()));
            channelRect = QRectF(m - 4, top - fm.height() - 8, fm.horizontalAdvance(v.channel) + 8, fm.height() + 6);
        }
        auto *s = m_cell->surface();
        if (s->duration() > 0) {
            const double k = qBound(0.0, s->position() / s->duration(), 1.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 70));
            p.drawRect(QRectF(0, height() - 4, width(), 4));
            p.setBrush(palette().color(QPalette::Highlight));
            p.drawRect(QRectF(0, height() - 4, width() * k, 4));
        }
        if (!m_cell->m_error.isEmpty()) {
            p.setPen(Qt::white);
            p.drawText(r.adjusted(20, 0, -20, 0), Qt::AlignCenter | Qt::TextWordWrap, m_cell->m_error);
        }
        if (m_cell->m_flash > 0.01) {
            const double k = m_cell->m_flash, d = 74 * (1.25 - 0.25 * k);
            p.setOpacity(k);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 140));
            p.drawEllipse(r.center(), d / 2, d / 2);
            p.setBrush(Qt::white);
            const QPointF c = r.center();
            if (s->paused()) {
                p.drawRoundedRect(QRectF(c.x() - 13, c.y() - 15, 9, 30), 2, 2);
                p.drawRoundedRect(QRectF(c.x() + 4, c.y() - 15, 9, 30), 2, 2);
            } else {
                QPainterPath tri;
                tri.moveTo(c + QPointF(-9, -16));
                tri.lineTo(c + QPointF(17, 0));
                tri.lineTo(c + QPointF(-9, 16));
                tri.closeSubpath();
                p.drawPath(tri);
            }
        }
    }

private:
    ShortCell *m_cell;

public:
    int reserve = 0; // for buttons over the picture
};

static void trace(const QString &id, const char *what)
{
    static QElapsedTimer t;
    if (!t.isValid())
        t.start();
    if (qEnvironmentVariableIsSet("GLASSTUBE_SHORTS_TRACE"))
        qInfo("short %6lld ms %s %s", t.elapsed(), qPrintable(id), what);
}

ShortCell::ShortCell(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_surface = new VideoSurface(this);
    m_surface->setMinimumSize(40, 70);
    m_surface->setAhead(3);
    m_surface->setLooping(true);
    m_surface->setPaused(true);
    m_surface->setCornerRadius(14);
    m_surface->setVolume(appSettings().value("player/volume", 100).toInt());
    m_face = new ShortFace(this);
    connect(m_surface, &VideoSurface::positionChanged, m_face, qOverload<>(&QWidget::update));
    connect(m_surface, &VideoSurface::restarted, this, [this] {
        if (m_ready)
            return;
        m_ready = true;
        trace(m_video.id, "picture");
        Q_EMIT pictured();
        FrameClock::self().run(m_face, [this](double dt) {
            m_poster = qMax(0.0, m_poster - dt / 0.12);
            m_face->update();
            return m_poster > 0;
        });
    });
    connect(m_surface, &VideoSurface::endReached, this, &ShortCell::finished);
    connect(m_surface, &VideoSurface::failed, this, [this](const QString &e) {
        if (m_retries++ < 1 && YouTube::isReal(m_video.id)) {
            StreamResolver::self().forget(m_video.id);
            QTimer::singleShot(0, this, &ShortCell::load);
        } else {
            m_error = e;
            m_face->update();
            Q_EMIT unplayable();
        }
    });
    connect(&Thumbs::self(), &Thumbs::arrived, m_face, [this] {
        if (m_poster > 0)
            m_face->update();
    });
}

void ShortCell::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_surface->setGeometry(rect());
    m_face->setGeometry(rect());
    m_face->raise();
}

void ShortCell::assign(int index, const Video &v)
{
    if (index == m_index && v.id == m_video.id)
        return;
    trace(v.id, "assigned");
    m_index = index;
    m_video = v;
    m_ready = false;
    m_poster = 1;
    m_retries = 0;
    m_error.clear();
    m_surface->setPaused(true);
    m_surface->beginLoading();
    m_face->update();
    load();
    QTimer::singleShot(12000, this, [this, id = v.id] { // an answer that never came: once more, from the start
        if (id == m_video.id && !m_ready && m_error.isEmpty() && m_retries++ < 1) {
            StreamResolver::self().forget(id);
            m_surface->beginLoading();
            load();
        }
    });
}

void ShortCell::load()
{
    const QString id = m_video.id;
    if (!YouTube::isReal(id)) {
        m_surface->open(s_clip);
        return;
    }
    StreamResolver::self().get(id, this, [this, id](const QJsonObject &o, const QString &error) {
        if (id != m_video.id)
            return;
        trace(id, error.isEmpty() ? "resolved" : "refused");
        const auto s = error.isEmpty() ? StreamResolver::streams(o, -ShortsPool::width()) : StreamResolver::Streams();
        if (!s.address.isEmpty()) {
            m_surface->setStreams(s.video, s.audio);
            m_surface->open(s.address, 0, StreamResolver::userAgent(o), s.sound);
        } else if (error.isEmpty()) {
            m_surface->open(YouTube::url(id));
        } else {
            m_error = QString(error).remove(QRegularExpression(u"^\\[youtube\\] \\S+: "_s));
            m_face->update();
            Q_EMIT unplayable();
        }
    });
}

void ShortCell::setActive(bool on)
{
    m_active = on;
    m_surface->setAhead(on ? 25 : 3); // the line belongs to what is watched, then to the beginnings of the others
    if (!on) {
        m_surface->setPaused(true);
        if (m_surface->position() > 0.05 && m_ready)
            m_surface->seek(0);
    } else {
        m_surface->setPaused(false);
    }
}

void ShortCell::setSpeedNow(double s)
{
    m_surface->setSpeed(s);
}

void ShortCell::flash()
{
    m_flash = 1;
    FrameClock::self().run(this, [this](double dt) {
        m_flash = m_surface->paused() ? qMax(0.55, m_flash - dt * 2) : qMax(0.0, m_flash - dt * 2.2); // stays while paused
        m_face->update();
        return m_flash > (m_surface->paused() ? 0.551 : 0.0);
    });
}

// ---------------------------------------------------------------- the view

ShortsView::ShortsView(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    for (auto &c : m_cells) {
        c = new ShortCell(this);
        c->hide();
        connect(c, &ShortCell::unplayable, this, [this, c] { drop(c); }, Qt::QueuedConnection);
        connect(c, &ShortCell::finished, this, [this, c] {
            if (c == current() && appSettings().value("shorts/advance", false).toBool())
                step(1);
        });
        connect(c->surface(), &VideoSurface::positionChanged, this, [this, c] {
            auto *s = c->surface();
            if (c == current() && appSettings().value("shorts/advance", false).toBool() && s->duration() > 2 && s->position() > s->duration() - 0.15 && !m_drag)
                step(1);
        });
    }
    m_sources = new ChipBar({tr("For you"), tr("Subscriptions")}, this);
    m_sources->hide();
    connect(m_sources, &ChipBar::picked, this, [this](const QString &n) { chooseSource(n == tr("Subscriptions")); });
    m_state = new QLabel(this);
    m_state->setAlignment(Qt::AlignCenter);
    m_state->setWordWrap(true);
    m_state->setForegroundRole(QPalette::PlaceholderText);

    m_actions = new QWidget(this);
    auto *col = new QVBoxLayout(m_actions);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);
    const auto button = [&](const QIcon &icon, const QString &tip, std::function<void()> f) {
        auto *b = new QToolButton;
        b->setAutoRaise(true);
        b->setIcon(icon);
        b->setIconSize({26, 26});
        b->setToolTip(tip);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setMinimumSize(56, 54);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, f);
        col->addWidget(b, 0, Qt::AlignHCenter);
        return b;
    };
    m_channel = button({}, tr("Open channel"), [this] {
        if (!m_channelId.isEmpty())
            Q_EMIT openSection(u"Channel:%1|%2"_s.arg(m_channelId, current()->video().channel));
    });
    m_channel->setIconSize({40, 40});
    m_subscribe = new QPushButton(tr("Subscribe"));
    m_subscribe->setFocusPolicy(Qt::NoFocus);
    m_subscribe->setCheckable(true);
    col->addWidget(m_subscribe, 0, Qt::AlignHCenter);
    connect(m_subscribe, &QPushButton::clicked, this, [this](bool on) {
        if (!signedIn() || m_channelId.isEmpty()) {
            m_subscribe->setChecked(false);
            return;
        }
        m_subscribe->setText(on ? tr("Subscribed") : tr("Subscribe"));
        Engine::self().act(u"subscribe"_s, {{u"channelId"_s, m_channelId}, {u"on"_s, on}}, [](const QString &) { ShortsPool::self().forgetChannels(); });
    });
    m_like = button(Glyphs::icon(Glyphs::ThumbUp), tr("Like (L)"), [this] { rate(true); });
    m_dislike = button(Glyphs::icon(Glyphs::ThumbDown), tr("Dislike"), [this] { rate(false); });
    for (auto *b : {m_like, m_dislike})
        b->setCheckable(true);
    m_talk = button(Glyphs::theme("dialog-messages"), tr("Comments (C)"), [this] { showComments(!m_commentsOpen); });
    m_save = button(Glyphs::theme("bookmark-new"), tr("Save"), [this] {
        auto *m = new QMenu(this);
        m->setAttribute(Qt::WA_DeleteOnClose);
        SaveMenu::fill(m, current()->video());
        m->popup(m_save->mapToGlobal(QPoint(0, m_save->height())));
    });
    m_share = button(Glyphs::theme("edit-copy"), tr("Copy link"), [this] {
        QGuiApplication::clipboard()->setText(u"https://www.youtube.com/shorts/"_s + current()->video().id);
        Q_EMIT Library::self().notice(tr("Link copied"), {});
    });
    m_more = button(Glyphs::theme("overflow-menu", "view-more-symbolic"), tr("More"), [this] { menu(); });

    m_sheet = new QWidget(this);
    m_sheet->setAutoFillBackground(false);
    auto *sc = new QVBoxLayout(m_sheet);
    sc->setContentsMargins(8, 4, 4, 4);
    auto *close = flatButton("window-close-symbolic", {}, tr("Close comments"));
    connect(close, &QToolButton::clicked, this, [this] { showComments(false); });
    auto *top = new QHBoxLayout;
    top->addStretch();
    top->addWidget(close);
    sc->addLayout(top);
    m_comments = new CommentsPanel;
    sc->addWidget(m_comments, 1);
    m_sheet->hide();
    connect(m_comments, &CommentsPanel::seek, this, [this](double s) {
        if (current())
            current()->surface()->seek(s);
    });

    m_release = new QTimer(this);
    m_release->setSingleShot(true);
    m_release->setInterval(4000);
    connect(m_release, &QTimer::timeout, this, &ShortsView::release);
    m_rest = new QTimer(this); // details only for what one stays on
    m_rest->setSingleShot(true);
    m_rest->setInterval(250);
    connect(m_rest, &QTimer::timeout, this, &ShortsView::details);
    m_hold = new QTimer(this);
    m_hold->setSingleShot(true);
    m_hold->setInterval(380);
    connect(m_hold, &QTimer::timeout, this, [this] { // twice as fast while held
        m_holding = true;
        if (current())
            current()->setSpeedNow(2);
    });
    m_snap = new QTimer(this);
    m_snap->setSingleShot(true);
    m_snap->setInterval(140);
    connect(m_snap, &QTimer::timeout, this, [this] { settle(qBound(0, int(std::lround(m_pos.value)), int(m_items.size()) - 1)); });
    connect(&Thumbs::self(), &Thumbs::arrived, this, [this](const QString &u) {
        if (u == m_channelImage && current())
            m_channel->setIcon(QIcon(Thumbs::self().avatar(u, current()->video().channel, 40, devicePixelRatioF())));
    });
    m_actions->hide();
}

ShortCell *ShortsView::current() const
{
    for (auto *c : m_cells)
        if (c->index() == m_at && m_at < m_items.size())
            return c;
    return nullptr;
}

void ShortsView::setList(const QList<Video> &list, int at)
{
    m_items = list;
    m_at = qBound(0, at, qMax(0, int(list.size()) - 1));
    m_pos.snap(m_at);
    fillCells();
    arrived();
    layoutAll();
    if (m_items.size() - m_at < 5)
        more();
}

void ShortsView::loadFeed()
{
    m_isFeed = true;
    const bool subs = m_subs = ShortsPool::source() == ShortsPool::Subscriptions;
    if (subs)
        m_sources->pick(tr("Subscriptions"));
    m_state->setText(subs ? tr("Looking for new Shorts in your channels…") : tr("Loading Shorts…"));
    m_state->setVisible(true);
    layoutAll();
    if (!subs && Engine::live())
        if (const auto ready = ShortsPool::self().take(&m_token); !ready.isEmpty()) { // loaded before this was opened
            got(ready);
            if (m_items.size() < 8)
                more();
            return;
        }
    more();
}

void ShortsView::chooseSource(bool subscriptions)
{
    const auto s = subscriptions ? ShortsPool::Subscriptions : ShortsPool::Recommended;
    if (!m_isFeed || subscriptions == m_subs)
        return;
    ShortsPool::setSource(s);
    m_sources->pick(subscriptions ? tr("Subscriptions") : tr("For you"));
    ++m_feedRound;
    m_loading = false;
    m_endless = true;
    m_token.clear();
    m_shownFor.clear();
    m_detailsFor.clear();
    m_from = m_at = 0;
    m_items.clear();
    m_pos.snap(0);
    for (auto *c : m_cells) {
        c->setActive(false);
        c->forget();
        c->surface()->beginLoading();
    }
    m_actions->hide();
    loadFeed();
}

void ShortsView::got(const QList<Video> &list)
{
    const bool first = m_items.isEmpty();
    for (const Video &v : list)
        if (!v.id.isEmpty() && std::none_of(m_items.begin(), m_items.end(), [&](const Video &o) { return o.id == v.id; }))
            m_items << v;
    fillCells();
    if (first && !m_items.isEmpty())
        arrived();
    layoutAll();
}

void ShortsView::more()
{
    if (m_loading || !m_endless)
        return;
    if (!Engine::live()) {
        const bool first = m_items.isEmpty();
        auto add = Sample::section(u"shorts%1"_s.arg(m_items.size()), 12);
        for (Video &v : add)
            v.shorts = true;
        m_items += add;
        if (first) {
            fillCells();
            arrived();
        }
        layoutAll();
        return;
    }
    m_loading = true;
    if (m_isFeed && m_subs) {
        ShortsPool::self().subscriptions(
            m_from, this,
            [this, round = m_feedRound](const QList<Video> &list) {
                if (round == m_feedRound)
                    got(list);
            },
            [this, round = m_feedRound](int next, const QString &error) {
                if (round != m_feedRound)
                    return;
                m_loading = false;
                m_from = next;
                m_endless = next >= 0;
                if (m_items.isEmpty() && m_endless)
                    more();
                else if (m_items.isEmpty())
                    m_state->setText(error.isEmpty() ? tr("None of your channels has Shorts.") : error);
            });
        return;
    }
    QJsonObject p;
    if (!m_token.isEmpty())
        p[u"token"_s] = m_token;
    Engine::self().call(
        u"shortsFeed"_s, p, this,
        [this, round = m_feedRound](const QJsonObject &o, const QString &error) {
            if (round != m_feedRound)
                return;
            m_loading = false;
            m_token = o["next"_L1].toString();
            if (!error.isEmpty() && m_items.isEmpty())
                m_state->setText(error);
            m_endless = error.isEmpty() && !m_token.isEmpty();
            fillCells();
            if (m_endless && m_items.size() - m_at < 5)
                more();
        },
        [this, round = m_feedRound](const QJsonValue &part) {
            if (round != m_feedRound)
                return;
            QList<Video> list;
            for (const auto &x : part.toArray()) {
                Video v = Engine::parseVideo(x.toObject());
                v.kind = Video::Video_;
                v.shorts = true;
                list << v;
            }
            got(list);
        });
}

/// What is before, here and next gets a player each; they are reused as one moves on.
void ShortsView::fillCells()
{
    if (m_items.isEmpty() || !isVisible())
        return;
    // Their addresses are asked for at once; that costs little and is most of the wait.
    if (Engine::live())
        for (int d = 1; d <= 5; ++d)
            if (m_at + d < m_items.size())
                StreamResolver::self().prefetch(m_items[m_at + d].id, true);
    const auto cell = [this](int i) { return m_cells[i % Cells]; };
    for (int d : {0, 1, 2, -1}) {
        const int i = m_at + d;
        if (i < 0 || i >= m_items.size() || (d && current() && !current()->ready() && Engine::live())) // first what is being looked at
            continue;
        if (d == 2 && Engine::live() && cell(m_at + 1)->index() == m_at + 1 && !cell(m_at + 1)->ready())
            continue; // then what comes next
        m_cells[i % Cells]->assign(i, m_items[i]);
    }
    if (current() && current()->ready())
        for (int d = 2; d <= 4; ++d)
            if (m_at + d < m_items.size() && YouTube::isReal(m_items[m_at + d].id))
                StreamResolver::self().prefetchMedia(m_items[m_at + d].id, -ShortsPool::width(), true);
    for (auto *c : m_cells)
        connect(c, &ShortCell::pictured, this, &ShortsView::fillCells, Qt::UniqueConnection);
}

/// One that cannot be played is left out; what follows takes its place.
void ShortsView::drop(ShortCell *c)
{
    const int i = c->index();
    if (i < 0 || i >= m_items.size() || m_items[i].id != c->video().id || m_items.size() < 2 || m_drag)
        return; // the only one there is says why
    m_items.removeAt(i);
    for (auto *x : m_cells)
        if (x->index() >= i)
            x->forget();
    if (i < m_at || m_at >= m_items.size()) {
        --m_at;
        m_pos.snap(m_at);
    }
    fillCells();
    arrived();
    if (m_items.size() - m_at < 6)
        more();
}

void ShortsView::arrived()
{
    for (auto *c : m_cells)
        if (c->index() >= 0)
            c->setActive(c->index() == m_at && isVisible());
    m_state->setVisible(m_items.isEmpty());
    m_actions->setVisible(!m_items.isEmpty());
    if (!current())
        return;
    if (m_shownFor != current()->video().id) { // what the buttons and comments are about
        m_shownFor = current()->video().id;
        m_detailsFor.clear();
        m_like->setChecked(false);
        m_dislike->setChecked(false);
        m_like->setText({});
        m_dislike->setText({});
        m_talk->setText({});
        m_subscribe->setChecked(false);
        m_subscribe->setText(tr("Subscribe"));
        m_channelId = current()->video().channelId;
        m_channelImage.clear();
        m_channel->setIcon(
            QIcon(Thumbs::self().avatar({}, current()->video().channel.isEmpty() ? u"?"_s : current()->video().channel, 40, devicePixelRatioF())));
        m_comments->setVideo(current()->video());
        m_rest->start();
    }
    Library::self().watched(current()->video());
    layoutAll();
}

void ShortsView::details()
{
    ShortCell *c = current();
    if (!c || m_shownFor != c->video().id || m_detailsFor == c->video().id)
        return;
    m_detailsFor = c->video().id;
    const QString id = m_detailsFor;
    if (!YouTube::isReal(id)) {
        m_like->setText(u"12K"_s);
        m_dislike->setText(u"310"_s);
        m_talk->setText(u"840"_s);
        return;
    }
    Engine::self().call(u"metadata"_s, {{u"videoId"_s, id}}, this, [this, id](const QJsonObject &o, const QString &error) {
        if (m_detailsFor != id)
            return; // moved on
        if (!error.isEmpty()) {
            m_detailsFor.clear(); // asked again when wanted
            return;
        }
        m_like->setText(o["likes"_L1].toString());
        m_like->setChecked(o["likeStatus"_L1].toInt() == 1);
        m_dislike->setChecked(o["likeStatus"_L1].toInt() == 2);
        m_channelId = o["channelId"_L1].toString(m_channelId);
        m_channelImage = o["authorImage"_L1].toString();
        m_channel->setIcon(QIcon(Thumbs::self().avatar(m_channelImage, o["author"_L1].toString(), 40, devicePixelRatioF())));
        m_subscribe->setChecked(o["subscribed"_L1].toBool());
        m_subscribe->setText(o["subscribed"_L1].toBool() ? tr("Subscribed") : tr("Subscribe"));
        Video &v = m_items[m_at];
        if (v.channel.isEmpty())
            v.channel = o["author"_L1].toString();
        v.channelId = m_channelId;
        m_comments->setLive(o["commentsKey"_L1].toString());
        layoutAll();
    });
    YouTube::dislikes(id, this, [this, id](qint64, qint64 down) {
        if (current() && current()->video().id == id && down >= 0)
            m_dislike->setText(YouTube::shortCount(down));
    });
}

// ---------------------------------------------------------------- where things are

QRectF ShortsView::videoRect() const
{
    const bool narrow = width() < Metrics::px(560);
    const double side = narrow ? 0 : 84, panel = narrow ? 0 : m_panel.value * qMin(double(Metrics::px(400)), width() * 0.42);
    double h = narrow ? height() : height() * 0.90, w = h * 9 / 16;
    const double room = width() - side * 2 - panel - 24;
    if (w > room) {
        w = qMax(120.0, narrow ? double(width()) : room);
        h = qMin(h, w * 16 / 9);
    }
    const double left = narrow ? (width() - w) / 2 : qMax(8.0, (width() - panel - w) / 2 - side * 0.25);
    return {left, narrow ? (height() - h) / 2 : height() * 0.04, w, h};
}

void ShortsView::layoutAll()
{
    const QRectF v = videoRect();
    ShortsPool::setWidth(int(v.width() * devicePixelRatioF()));
    const bool narrow = width() < Metrics::px(560);
    const double gap = narrow ? 0 : 18;
    for (auto *c : m_cells) {
        const double off = c->index() - m_pos.value;
        const bool shown = c->index() >= 0 && c->index() < m_items.size() && qAbs(off) < 2.4;
        if (shown) {
            // Those not being watched are a little smaller.
            const double s = 1 - 0.06 * qMin(1.0, qAbs(off));
            QRectF r(0, 0, v.width() * s, v.height() * s);
            r.moveCenter(v.center() + QPointF(0, off * (v.height() + gap)));
            const QRect g = r.toRect();
            c->m_face->reserve = narrow ? 64 : 0;
            if (c->geometry() != g)
                c->setGeometry(g);
        }
        if (c->isVisible() != shown)
            c->setVisible(shown);
    }
    // Where there is little height the less used ones are only in the menu.
    int room = int(qMin(v.height(), double(height()))) - (narrow ? 70 : 0);
    QWidget *const order[] = {m_more, m_like, m_talk, m_channel, m_dislike, m_subscribe, m_save, m_share};
    for (QWidget *w : order) {
        const int h = w->sizeHint().expandedTo(w->minimumSize()).height() + 6;
        room -= h;
        if ((room >= 0) == w->isHidden())
            w->setVisible(room >= 0);
    }
    m_actions->layout()->activate();
    const QSize a = m_actions->sizeHint().boundedTo({200, height()});
    const int ax = narrow ? int(v.right()) - a.width() - 2 : int(v.right()) + 10;
    m_actions->setGeometry(qMin(ax, width() - a.width()), qMax(0, int(v.bottom()) - a.height() - (narrow ? 70 : 0)), a.width(), a.height());
    m_actions->raise();
    if (m_panel.value > 0.005) {
        if (narrow) {
            const int h = int(height() * 0.62);
            m_sheet->setGeometry(0, height() - int(h * m_panel.value), width(), h);
        } else {
            const int w = int(qMin(double(Metrics::px(400)), width() * 0.42));
            m_sheet->setGeometry(width() - int(w * m_panel.value), 0, w, height());
        }
        m_sheet->show();
        m_sheet->raise();
    } else {
        m_sheet->hide();
    }
    const QSize chips = m_sources->sizeHint().expandedTo({Metrics::px(210), 0});
    m_sources->setGeometry(10, 8, chips.width(), chips.height());
    m_sources->setVisible(m_isFeed && (v.left() > chips.width() + 16 || m_items.isEmpty())); // else it is in the menu
    m_state->setGeometry(rect().adjusted(20, 0, -20, 0));
    update();
}

void ShortsView::paintEvent(QPaintEvent *)
{
    if (!m_sheet->isVisible() || width() >= Metrics::px(560))
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = palette().color(QPalette::Window);
    c.setAlpha(240);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(m_sheet->geometry().adjusted(0, 0, 0, 20), 14, 14);
}

void ShortsView::animate()
{
    FrameClock::self().run(this, [this](double dt) {
        const bool a = m_drag ? false : m_pos.step(dt), b = m_panel.step(dt);
        layoutAll();
        return a || b;
    });
}

void ShortsView::settle(int target)
{
    m_pos.target = target;
    if (target != m_at) {
        m_at = target;
        fillCells();
        arrived();
        if (m_items.size() - m_at < 6)
            more();
    }
    animate();
}

void ShortsView::step(int d)
{
    const int to = m_at + d;
    if (to < 0 || to >= m_items.size()) {
        m_pos.velocity += d * 2.2; // a soft bounce at the end
        animate();
        return;
    }
    settle(to);
}

void ShortsView::showComments(bool on)
{
    m_commentsOpen = on;
    m_panel.target = on ? 1 : 0;
    m_talk->setDown(on);
    if (on)
        details();
    animate();
}

void ShortsView::togglePlay()
{
    if (ShortCell *c = current()) {
        c->surface()->setPaused(!c->surface()->paused());
        c->flash();
    }
}

bool ShortsView::signedIn()
{
    if (!Engine::live() || Engine::self().signedIn())
        return true;
    (new SignInDialog(window()))->open();
    return false;
}

void ShortsView::rate(bool up)
{
    QToolButton *b = up ? m_like : m_dislike;
    if (!signedIn() || !current()) {
        b->setChecked(false);
        return;
    }
    (up ? m_dislike : m_like)->setChecked(false);
    if (up && b->isChecked())
        Hero::burst(b, palette().color(QPalette::Highlight));
    if (YouTube::isReal(current()->video().id) && Engine::live())
        Engine::self().act(
            u"rate"_s,
            {{u"videoId"_s, current()->video().id}, {u"value"_s, b->isChecked() ? (up ? u"like"_s : u"dislike"_s) : (up ? u"unlike"_s : u"undislike"_s)}},
            [b = QPointer(b)](const QString &e) {
                if (b && !e.isEmpty())
                    b->setChecked(!b->isChecked());
            });
}

void ShortsView::menu()
{
    if (!current())
        return;
    const Video v = current()->video();
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    if (m_save->isHidden())
        SaveMenu::fill(m->addMenu(Glyphs::theme("bookmark-new"), tr("Save")), v);
    for (QAbstractButton *b : std::initializer_list<QAbstractButton *> {m_dislike, m_share, m_subscribe})
        if (b->isHidden())
            connect(m->addAction(b->icon(), b == m_subscribe ? m_subscribe->text() : b->toolTip()), &QAction::triggered, b, &QAbstractButton::click);
    if (m_channel->isHidden())
        connect(m->addAction(Glyphs::theme("im-user"), m_channel->toolTip()), &QAction::triggered, m_channel, &QAbstractButton::click);
    connect(m->addAction(Glyphs::theme("folder-download"), tr("Download…")), &QAction::triggered, this, [this, v] { DownloadDialog::ask(v, window()); });
    TranscriptMenu::add(m, v, this, [this](const QString &s) { Q_EMIT openSection(s); });
    CommentsDialog::addTo(m, v, this);
    if (m_isFeed) {
        auto *from = m->addMenu(Glyphs::theme("view-media-playlist"), tr("Shorts from"));
        for (bool subs : {false, true}) {
            auto *a = from->addAction(subs ? tr("Subscriptions") : tr("For you"));
            a->setCheckable(true);
            a->setChecked(subs == m_subs);
            connect(a, &QAction::triggered, this, [this, subs] { chooseSource(subs); });
        }
    }
    connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Open as a normal video")), &QAction::triggered, this, [this, v] {
        Video x = v;
        x.shorts = false;
        Q_EMIT openVideo(x, false);
    });
    connect(m->addAction(Glyphs::theme("media-playlist-append"), tr("Add to queue")), &QAction::triggered, this, [v] { Library::self().enqueue(v); });
    if (v.canDismiss && Engine::live() && Engine::self().signedIn())
        connect(m->addAction(Glyphs::theme("dialog-cancel"), tr("Not interested")), &QAction::triggered, this, [this, v] {
            Engine::self().act(u"notInterested"_s, {{u"item"_s, v.handle}});
            step(1);
        });
    m->addSeparator();
    QAction *adv = m->addAction(tr("Go to the next one at the end"));
    adv->setCheckable(true);
    adv->setChecked(appSettings().value("shorts/advance", false).toBool());
    connect(adv, &QAction::toggled, this, [](bool on) { appSettings().setValue("shorts/advance", on); });
    m->popup(m_more->mapToGlobal(QPoint(0, m_more->height())));
}

// ---------------------------------------------------------------- input

bool ShortsView::event(QEvent *e)
{
    if (e->type() == QEvent::ShortcutOverride) { // these keys belong to Shorts while it has the focus
        auto *k = static_cast<QKeyEvent *>(e);
        static const QSet<int> mine {Qt::Key_Up, Qt::Key_Down, Qt::Key_J, Qt::Key_K,    Qt::Key_PageUp, Qt::Key_PageDown, Qt::Key_Space,
                                     Qt::Key_M,  Qt::Key_L,    Qt::Key_C, Qt::Key_Left, Qt::Key_Right,  Qt::Key_Home};
        if (k->modifiers() == Qt::NoModifier && mine.contains(k->key())) {
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}

void ShortsView::keyPressEvent(QKeyEvent *e)
{
    VideoSurface *s = current() ? current()->surface() : nullptr;
    switch (e->key()) {
    case Qt::Key_Down:
    case Qt::Key_J:
    case Qt::Key_PageDown:
        step(1);
        return;
    case Qt::Key_Up:
    case Qt::Key_K:
    case Qt::Key_PageUp:
        step(-1);
        return;
    case Qt::Key_Home:
        settle(0);
        return;
    case Qt::Key_Space:
        if (!e->isAutoRepeat())
            togglePlay();
        return;
    case Qt::Key_Left:
    case Qt::Key_Right:
        if (s)
            s->seek(qBound(0.0, s->position() + (e->key() == Qt::Key_Left ? -3 : 3), qMax(0.0, s->duration() - 0.3)));
        return;
    case Qt::Key_M:
        if (const bool mute = s && !s->muted(); true)
            for (auto *c : m_cells)
                c->surface()->setMuted(mute);
        return;
    case Qt::Key_L:
        m_like->click();
        return;
    case Qt::Key_C:
        showComments(!m_commentsOpen);
        return;
    case Qt::Key_Escape:
        if (m_commentsOpen) {
            showComments(false);
            return;
        }
        break;
    }
    QWidget::keyPressEvent(e);
}

void ShortsView::keyReleaseEvent(QKeyEvent *e)
{
    QWidget::keyReleaseEvent(e);
}

void ShortsView::wheelEvent(QWheelEvent *e)
{
    e->accept();
    if (m_sheet->isVisible() && m_sheet->geometry().contains(e->position().toPoint()))
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!e->pixelDelta().isNull() && e->phase() != Qt::NoScrollPhase) { // a touchpad: the picture follows the fingers
        if (e->phase() == Qt::ScrollMomentum)
            return;
        if (e->phase() == Qt::ScrollBegin)
            m_wheel = 0;
        m_wheel += e->pixelDelta().y();
        const double h = qMax(100.0, videoRect().height());
        m_pos.value = m_at - qBound(-1.0, m_wheel / h * 1.6, 1.0);
        m_pos.target = m_pos.value;
        m_pos.velocity = 0;
        layoutAll();
        if (e->phase() == Qt::ScrollEnd) {
            const double moved = m_pos.value - m_at;
            settle(qBound(0, m_at + (moved > 0.12 ? 1 : moved < -0.12 ? -1 : 0), int(m_items.size()) - 1));
        } else {
            m_snap->start();
        }
        return;
    }
    m_wheel += e->angleDelta().y();
    if (qAbs(m_wheel) < 100 || now - m_lastStep < 170) { // one notch, one Short
        if (now - m_lastStep < 170)
            m_wheel = 0;
        return;
    }
    m_lastStep = now;
    step(m_wheel < 0 ? 1 : -1);
    m_wheel = 0;
}

void ShortsView::mousePressEvent(QMouseEvent *e)
{
    setFocus();
    if (e->button() != Qt::LeftButton || !current())
        return;
    const QRect c = current()->geometry();
    if (!c.contains(e->position().toPoint()))
        return;
    m_press = e->position();
    m_pressPos = m_pos.value;
    m_moved = false;
    m_drag = true;
    m_seekDrag = e->position().y() > c.bottom() - 16; // along the progress line
    if (m_seekDrag) {
        auto *s = current()->surface();
        s->seek(s->duration() * qBound(0.0, (e->position().x() - c.left()) / c.width(), 0.99));
    } else {
        m_hold->start();
    }
}

void ShortsView::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_drag) {
        const bool over = current() && current()->geometry().contains(e->position().toPoint());
        setCursor(over ? Qt::PointingHandCursor : Qt::ArrowCursor);
        return;
    }
    if (m_seekDrag && current()) {
        auto *s = current()->surface();
        s->seek(s->duration() * qBound(0.0, (e->position().x() - current()->x()) / current()->width(), 0.99), false);
        return;
    }
    const double dy = e->position().y() - m_press.y();
    if (!m_moved && qAbs(dy) < QApplication::startDragDistance())
        return;
    m_moved = true;
    m_hold->stop();
    m_pos.value = qBound(-0.3, m_pressPos - dy / qMax(100.0, videoRect().height()), m_items.size() - 0.7);
    m_pos.target = m_pos.value;
    m_pos.velocity = 0;
    layoutAll();
}

void ShortsView::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_drag)
        return;
    m_drag = false;
    m_hold->stop();
    if (m_seekDrag) {
        m_seekDrag = false;
        return;
    }
    if (m_holding) {
        m_holding = false;
        if (current())
            current()->setSpeedNow(1);
        return;
    }
    if (m_moved) {
        const double moved = m_pos.value - m_at;
        settle(qBound(0, m_at + (moved > 0.14 ? 1 : moved < -0.14 ? -1 : 0), int(m_items.size()) - 1));
        return;
    }
    if (e->button() == Qt::LeftButton && current()) {
        ShortFace *f = current()->m_face;
        if (f->channelRect.contains(e->position() - current()->pos()) && !m_channelId.isEmpty()) {
            Q_EMIT openSection(u"Channel:%1|%2"_s.arg(m_channelId, current()->video().channel));
            return;
        }
        togglePlay();
    }
}

void ShortsView::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (!current() || !current()->geometry().contains(e->position().toPoint()))
        return;
    togglePlay(); // takes back the first click's pause
    if (!m_like->isChecked())
        m_like->click();
}

void ShortsView::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    layoutAll();
}

void ShortsView::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    setFocus();
    m_release->stop();
    fillCells();
    if (current() && m_shownFor != current()->video().id) // its list came before it was on screen
        arrived();
    for (auto *c : m_cells)
        if (c->index() >= 0)
            c->setActive(c->index() == m_at && m_wasPlaying);
    layoutAll();
}

void ShortsView::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    m_wasPlaying = !current() || !current()->surface()->paused();
    for (auto *c : m_cells)
        c->surface()->setPaused(true);
    m_release->start();
}

/// Nobody is looking: the decoders, and the line, are for something else.
void ShortsView::release()
{
    if (isVisible())
        return;
    for (auto *c : m_cells) {
        c->surface()->beginLoading(); // stops it
        c->forget();
    }
    MediaCache::self().dropGuesses();
}

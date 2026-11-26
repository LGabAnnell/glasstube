// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/PlayerOverlay.h"

#include "data/Settings.h"
#include "services/Screenshot.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "theme/Motion.h"
#include "theme/Spring.h"
#include "watch/EndScreen.h"
#include "watch/PicturePanel.h"
#include "watch/PipWindow.h"
#include "watch/SeekBar.h"
#include "watch/VideoSurface.h"

#include <QActionGroup>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QToolTip>
#include <QWindow>

#include <cmath>
#include <utility>
using namespace Qt::StringLiterals;

// Everything here sits on top of a picture, so it is white on a dark scrim in any theme.
static const QColor ink(255, 255, 255);
static const QColor pill(0, 0, 0, 120);

static OverlayButton::Paint themed(std::function<QIcon()> icon)
{
    return [icon](QPainter *p, const QRectF &r) {
        const int s = 22;
        p->drawPixmap(r.center() - QPointF(s / 2.0, s / 2.0), Glyphs::tinted(icon(), s, p->device()->devicePixelRatioF(), ink));
    };
}

OverlayButton::OverlayButton(const qreal *fade, const QString &tip, Paint glyph, QWidget *parent)
    : QAbstractButton(parent)
    , m_fade(fade)
    , m_glyph(std::move(glyph))
{
    setToolTip(tip);
    setAccessibleName(tip);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setMouseTracking(true);
}

void OverlayButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(*m_fade * (isEnabled() ? 1 : 0.35));
    if (underMouse() && isEnabled()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, isDown() ? 60 : 36));
        p.drawRoundedRect(QRectF(rect()).adjusted(3, 3, -3, -3), 17, 17);
    }
    if (hasFocus()) {
        p.setPen(QPen(ink, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(4, 4, -4, -4), 16, 16);
    }
    m_glyph(&p, rect());
}

void OverlayButton::enterEvent(QEnterEvent *e)
{
    QAbstractButton::enterEvent(e);
    update();
}

void OverlayButton::leaveEvent(QEvent *e)
{
    QAbstractButton::leaveEvent(e);
    update();
}

OverlaySlider::OverlaySlider(const qreal *fade, QWidget *parent)
    : QWidget(parent)
    , m_fade(fade)
{
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
}

void OverlaySlider::paintEvent(QPaintEvent *)
{
    if (width() < 14)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(*m_fade);
    p.setPen(Qt::NoPen);
    const double y = height() / 2.0, w = width() - 14.0, x = 7 + w * m_value / 100.0;
    p.setBrush(QColor(255, 255, 255, 80));
    p.drawRoundedRect(QRectF(7, y - 1.5, w, 3), 1.5, 1.5);
    p.setBrush(ink);
    p.drawRoundedRect(QRectF(7, y - 1.5, x - 7, 3), 1.5, 1.5);
    p.drawEllipse(QPointF(x, y), 6, 6);
}

void OverlaySlider::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
        apply(e);
}

void OverlaySlider::apply(QMouseEvent *e)
{
    Q_EMIT moved(qBound(0, qRound((e->position().x() - 7) * 100 / qMax(1, width() - 14)), 100));
}

PlayerOverlay::PlayerOverlay(VideoSurface *video)
    : QWidget(video)
    , m_video(video)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    m_seek = new SeekBar(&m_fade, this);
    m_prev = button(tr("Previous (Shift+P)"), themed([] { return Glyphs::theme("media-skip-backward"); }));
    m_play = button({}, themed([this] {
                        return Glyphs::theme(m_video->ended() ? "view-refresh" : m_video->paused() ? "media-playback-start" : "media-playback-pause");
                    }));
    m_next = button(tr("Next (Shift+N)"), themed([] { return Glyphs::theme("media-skip-forward"); }));
    m_mute
        = button({}, themed([this] {
                     const int v = m_video->muted() ? 0 : m_video->volume();
                     return Glyphs::theme(v == 0 ? "audio-volume-muted" : v < 34 ? "audio-volume-low" : v < 67 ? "audio-volume-medium" : "audio-volume-high");
                 }));
    m_volume = new OverlaySlider(&m_fade, this);
    m_chapterButton = button(tr("Show chapters"), [this](QPainter *p, const QRectF &r) {
        p->setPen(ink);
        const QString t = chapterAt(m_video->position());
        p->drawText(r.adjusted(12, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, p->fontMetrics().elidedText(t, Qt::ElideRight, int(r.width()) - 18));
    });
    m_auto = button({}, [this](QPainter *p, const QRectF &r) {
        const QRectF track(r.center().x() - 16, r.center().y() - 7, 32, 14);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(255, 255, 255, m_autoplay ? 130 : 70));
        p->drawRoundedRect(track, 7, 7);
        const QPointF knob(m_autoplay ? track.right() - 8 : track.left() + 8, track.center().y());
        p->setBrush(ink);
        p->drawEllipse(knob, 9, 9);
        p->setBrush(QColor(20, 20, 20));
        if (m_autoplay)
            p->drawPolygon(QPolygonF({knob + QPointF(-2.5, -4), knob + QPointF(4, 0), knob + QPointF(-2.5, 4)}));
        else {
            p->drawRect(QRectF(knob.x() - 3.5, knob.y() - 4, 2.5, 8));
            p->drawRect(QRectF(knob.x() + 1, knob.y() - 4, 2.5, 8));
        }
    });
    m_cc = button(tr("Captions (C)"), [this](QPainter *p, const QRectF &r) {
        Glyphs::paint(p, Glyphs::Captions, QRectF(r.center() - QPointF(12, 12), QSizeF(24, 24)), ink, false);
        if (m_video->subtitles() && m_video->hasSubtitles()) {
            p->setPen(Qt::NoPen);
            p->setBrush(palette().color(QPalette::Highlight));
            p->drawRoundedRect(QRectF(r.center().x() - 10, r.bottom() - 9, 20, 3), 1.5, 1.5);
        }
    });
    m_gear = button(tr("Settings"), themed([] { return Glyphs::theme("configure"); }));
    m_theater = button({}, [this](QPainter *p, const QRectF &r) {
        Glyphs::paint(p, m_isTheater ? Glyphs::TheaterExit : Glyphs::Theater, QRectF(r.center() - QPointF(12, 12), QSizeF(24, 24)), ink, false);
    });
    m_full = button({}, themed([this] { return Glyphs::theme(m_isFull ? "view-restore" : "view-fullscreen"); }));

    m_pip = button({}, [this](QPainter *p, const QRectF &r) {
        Glyphs::paint(p, m_isPip ? Glyphs::PipExit : Glyphs::Pip, QRectF(r.center() - QPointF(12, 12), QSizeF(24, 24)), ink, false);
    });
    m_close = button(tr("Close"), themed([] { return Glyphs::theme("window-close"); }));
    m_shot = button(tr("Save a screenshot (S)"), themed([] { return Glyphs::theme("camera-photo", "insert-image"); }));
    m_lookButton = button(tr("Zoom and colors (Z)"), themed([] { return Glyphs::theme("adjustlevels", "color-management"); }));
    m_note = button(tr("Write a note here (N)"), themed([] { return Glyphs::theme("document-edit"); }));
    connect(m_shot, &QAbstractButton::clicked, this, &PlayerOverlay::takeScreenshot);
    connect(m_lookButton, &QAbstractButton::clicked, this, &PlayerOverlay::togglePicture);
    connect(m_note, &QAbstractButton::clicked, this, &PlayerOverlay::noteRequested);
    static const qreal always = 1; // the offer stays visible when the controls fade
    m_offer = new OverlayButton(
        &always, {},
        [this](QPainter *p, const QRectF &r) {
            p->setPen(QPen(QColor(255, 255, 255, 90), 1));
            p->setBrush(QColor(0, 0, 0, 190));
            p->drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 18, 18);
            p->setPen(ink);
            p->drawText(r, Qt::AlignCenter, m_offerText);
        },
        this);
    m_offer->installEventFilter(this);
    m_offer->hide();
    m_offerTimer.setSingleShot(true);
    connect(&m_offerTimer, &QTimer::timeout, this, &PlayerOverlay::hideOffer);
    connect(m_offer, &QAbstractButton::clicked, this, &PlayerOverlay::takeOffer);
    connect(m_pip, &QAbstractButton::clicked, this, &PlayerOverlay::pipRequested);
    connect(m_close, &QAbstractButton::clicked, this, &PlayerOverlay::closeRequested);
    m_spin.setInterval(16);
    connect(&m_spin, &QTimer::timeout, this, qOverload<>(&QWidget::update));

    connect(m_play, &QAbstractButton::clicked, this, [this] { m_video->setPaused(m_video->ended() ? false : !m_video->paused()); });
    connect(m_prev, &QAbstractButton::clicked, this, &PlayerOverlay::previousRequested);
    connect(m_next, &QAbstractButton::clicked, this, &PlayerOverlay::nextRequested);
    connect(m_mute, &QAbstractButton::clicked, this, [this] { m_video->setMuted(!m_video->muted()); });
    connect(m_volume, &OverlaySlider::moved, m_video, &VideoSurface::setVolume);
    connect(m_chapterButton, &QAbstractButton::clicked, this, &PlayerOverlay::chaptersRequested);
    connect(m_auto, &QAbstractButton::clicked, this, [this] {
        setAutoplay(!m_autoplay);
        QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s).setValue("player/autoplay", m_autoplay);
    });
    connect(m_cc, &QAbstractButton::clicked, this, [this] { m_video->setSubtitles(!m_video->subtitles()); });
    connect(m_gear, &QAbstractButton::clicked, this, &PlayerOverlay::openSettings);
    connect(m_theater, &QAbstractButton::clicked, this, &PlayerOverlay::theaterRequested);
    connect(m_full, &QAbstractButton::clicked, this, [this] { Q_EMIT fullscreenRequested(); });
    connect(m_seek, &SeekBar::seeking, this, [this](double t, bool finished) { m_video->seek(t, finished); });
    connect(m_seek, &SeekBar::hoverChanged, this, [this] {
        wake();
        update();
    });
    // The moment a seek starts, show what is there; the sharp picture follows.
    connect(m_video, &VideoSurface::seekStarted, this, [this](double t, bool ready) {
        m_seekFade.stop();
        m_seekFrame = ready || !m_board.valid() ? QPixmap() : m_board.frame(t);
        m_seekFrameAlpha = m_seekFrame.isNull() ? 0 : 1;
        update();
    });
    connect(m_video, &VideoSurface::restarted, this, [this] {
        if (m_seekFrame.isNull())
            return;
        m_seekFade.setStartValue(m_seekFrameAlpha);
        m_seekFade.setEndValue(0.0);
        m_seekFade.setDuration(Motion::ms(140));
        m_seekFade.start();
    });
    connect(&m_seekFade, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_seekFrameAlpha = v.toReal();
        update();
    });
    auto *rest = new QTimer(this); // the pointer resting on the bar: fetch that moment
    rest->setSingleShot(true);
    rest->setInterval(70);
    connect(m_seek, &SeekBar::hoverChanged, rest, [this, rest] { m_seek->hoverTime() >= 0 ? rest->start() : rest->stop(); });
    connect(rest, &QTimer::timeout, this, [this] {
        if (m_seek->hoverTime() >= 0)
            m_video->prepareSeek(m_seek->hoverTime());
    });
    connect(m_video, &VideoSurface::positionChanged, this, [this] {
        if (m_showTimed && !m_timed.isEmpty()) {
            const double pos = m_video->position();
            int at = -1;
            for (qsizetype i = 0; i < m_timed.size() && m_timed[i].time - 0.5 <= pos; ++i)
                at = int(i);
            m_timedAt = at;
            if (at >= 0 && pos - m_timed[at].time < 6.2)
                update(QRect(0, 0, qMin(width(), 420), height() * 2 / 3));
        }
        if (m_video->subtitles() && !m_captions.empty())
            if (const int k = m_captions.key(m_video->position()); k != m_captionKey) {
                m_captionKey = k;
                update();
            }
        m_seek->setTimes(m_video->position(), m_video->duration(), m_video->buffered());
        if (const QString c = chapterAt(m_video->position()); c != m_lastChapter || m_lastDuration != m_video->duration()) {
            m_lastChapter = c;
            m_lastDuration = m_video->duration();
            layoutBar();
        }
        update(m_timeRect);
        m_chapterButton->update();
    });
    connect(m_video, &VideoSurface::stateChanged, this, &PlayerOverlay::sync);

    connect(&Thumbs::self(), &Thumbs::arrived, this, [this] {
        if (m_seek->hoverTime() >= 0)
            update();
    });
    for (QObject *o : std::initializer_list<QObject *> {m_mute, m_volume})
        o->installEventFilter(this);
    for (QWidget *w : {static_cast<QWidget *>(m_seek), static_cast<QWidget *>(m_volume)})
        w->installEventFilter(this);

    m_hide.setSingleShot(true);
    m_hide.setInterval(2500);
    connect(&m_hide, &QTimer::timeout, this, [this] { setShown(false); });
    m_hold.setSingleShot(true);
    m_hold.setInterval(500);
    connect(&m_hold, &QTimer::timeout, this, [this] { // press and hold plays at 2x
        m_fast = true;
        m_speedBefore = m_video->speed();
        m_video->setSpeed(2);
        feedback(Top, tr("2× speed"));
    });
    const auto run = [this](QVariantAnimation &a, qreal &target, bool relayout) {
        a.setEasingCurve(QEasingCurve::OutCubic);
        connect(&a, &QVariantAnimation::valueChanged, this, [this, &target, relayout](const QVariant &v) {
            target = v.toReal();
            if (relayout)
                layoutBar();
            update();
        });
    };
    run(m_fadeAnim, m_fade, false);
    run(m_volumeAnim, m_volumeOpen, true);
    run(m_feedbackAnim, m_feedbackT, false);
    m_feedbackAnim.setEasingCurve(QEasingCurve::Linear);
    m_showTimed = QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s).value("comments/over", false).toBool();
    setAutoplay(QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s).value("player/autoplay", true).toBool());
    setModes(false, false);
    setPip(false);
    sync();
    wake();
}

OverlayButton *PlayerOverlay::button(const QString &tip, OverlayButton::Paint glyph)
{
    auto *b = new OverlayButton(&m_fade, tip, std::move(glyph), this);
    b->installEventFilter(this);
    return b;
}

void PlayerOverlay::setVideo(const Video &v, const QList<Chapter> &chapters)
{
    m_info = v;
    m_board = {};
    m_heights.clear();
    hideOffer();
    m_chapters = chapters;
    m_seek->setChapters(chapters);
    m_feedback = None;
    m_feedbackText.clear();
    wake();
    layoutBar();
}

void PlayerOverlay::setModes(bool theater, bool fullscreen)
{
    m_isTheater = theater;
    m_isFull = fullscreen;
    m_theater->setToolTip(theater ? tr("Default view (T)") : tr("Theater mode (T)"));
    m_full->setToolTip(fullscreen ? tr("Exit full screen (F)") : tr("Full screen (F)"));
    layoutBar();
    update();
}

void PlayerOverlay::setPip(bool on)
{
    m_isPip = on;
    m_pip->setToolTip(on ? tr("Back to tab (P)") : tr("Picture in picture (P)"));
    layoutBar();
}

void PlayerOverlay::setInfo(const VideoInfo &info)
{
    m_info = info.video;
    m_chapters = info.chapters;
    m_heights = info.heights;
    m_seek->setChapters(info.chapters);
    m_full_ = info;
    m_heat = info.heat;
    m_heatLine.clear();
    layoutBar();
}

void PlayerOverlay::setCaptionTracks(const QMap<QString, QString> &tracks, const QString &current)
{
    m_tracks = tracks;
    m_track = current;
    update();
}

void PlayerOverlay::hold(const QImage &frame)
{
    m_held = frame;
    m_heldAlpha = 1;
    update();
    connect(
        m_video, &VideoSurface::restarted, this,
        [this] {
            FrameClock::self().run(m_video, [this](double dt) {
                m_heldAlpha = qMax(0.0, m_heldAlpha - dt / 0.22);
                if (m_heldAlpha <= 0)
                    m_held = {};
                update();
                return m_heldAlpha > 0;
            });
        },
        Qt::SingleShotConnection);
}

void PlayerOverlay::setTimed(const QList<TimedComment> &list)
{
    m_timed = list;
    m_timedAt = -1;
    QList<double> t;
    for (const TimedComment &c : list)
        t << c.time;
    m_seek->setDots(t);
    update();
}

void PlayerOverlay::toggleTimed()
{
    m_showTimed = !m_showTimed;
    QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s).setValue("comments/over", m_showTimed);
    feedback(Top, m_showTimed ? tr("Comments over the video") : tr("Comments hidden"));
    update();
}

void PlayerOverlay::paintTimed(QPainter *p)
{
    if (!m_showTimed || m_isPip || m_timedAt < 0 || m_timedAt >= m_timed.size() || width() < 380)
        return;
    const TimedComment &c = m_timed[m_timedAt];
    const double age = m_video->position() - c.time;
    if (age < -0.5 || age > 6)
        return;
    const double a = qBound(0.0, qMin((age + 0.5) / 0.35, (6 - age) / 0.6), 1.0), ease = 1 - std::pow(1 - a, 3);
    const int w = qMin(360, width() - 40), tx = 52;
    const QString text = c.text.simplified().left(160) + (c.text.size() > 160 ? u"…"_s : QString());
    const QRect t = fontMetrics().boundingRect(QRect(0, 0, w - tx - 14, 400), Qt::TextWordWrap, text);
    const QRectF box(16 - (1 - ease) * 30, height() * 0.12, w, t.height() + fontMetrics().height() + 24);
    if (box.bottom() > height() * 0.6)
        return; // never down where captions are
    p->setOpacity(ease);
    p->setPen(QPen(QColor(255, 255, 255, 36), 1));
    p->setBrush(QColor(20, 21, 25, 205));
    p->drawRoundedRect(box, 12, 12);
    p->drawPixmap(box.topLeft() + QPointF(12, 12),
                  Thumbs::self().avatar(c.photo, c.author.startsWith('@'_L1) ? c.author.mid(1) : c.author, 30, devicePixelRatioF()));
    QFont b = font();
    b.setBold(true);
    p->setFont(b);
    p->setPen(QColor(255, 255, 255, 190));
    p->drawText(box.topLeft() + QPointF(tx, 12 + fontMetrics().ascent()), c.author);
    p->setFont(font());
    p->setPen(ink);
    p->drawText(QRectF(box.left() + tx, box.top() + 14 + fontMetrics().height(), w - tx - 14, t.height() + 4), Qt::TextWordWrap, text);
    p->setOpacity(1);
}

/// Where the video itself is, without the bars beside it.
QRectF PlayerOverlay::picture() const
{
    const QSizeF s = m_video->videoSize();
    if (s.isEmpty())
        return rect();
    const QSizeF f = s.scaled(size(), Qt::KeepAspectRatio);
    return {(width() - f.width()) / 2, (height() - f.height()) / 2, f.width(), f.height()};
}

void PlayerOverlay::setSegments(const QList<Segment> &s)
{
    m_seek->setSegments(s);
}

bool PlayerOverlay::scrubbing() const
{
    return m_seek->dragging();
}

void PlayerOverlay::offer(const QString &text, int ms, std::function<void()> action)
{
    m_offerText = text;
    m_offerAction = std::move(action);
    m_offer->setAccessibleName(text);
    m_offer->setToolTip(tr("Enter"));
    m_offer->show();
    ms > 0 ? m_offerTimer.start(ms) : m_offerTimer.stop();
    layoutBar();
}

void PlayerOverlay::hideOffer()
{
    m_offerTimer.stop();
    m_offerText.clear();
    m_offerAction = {};
    m_offer->hide();
}

void PlayerOverlay::takeOffer()
{
    const auto f = m_offerAction; // the action may make a new offer
    hideOffer();
    if (f)
        f();
}

void PlayerOverlay::setAutoplay(bool on)
{
    m_autoplay = on;
    m_auto->setToolTip(on ? tr("Autoplay is on") : tr("Autoplay is off"));
    m_auto->update();
}

void PlayerOverlay::sync()
{
    if (m_video->loading() != m_spin.isActive())
        m_video->loading() ? m_spin.start() : m_spin.stop();
    update();
    const bool stopped = m_video->paused() || m_video->ended();
    m_play->setToolTip(m_video->ended() ? tr("Replay (K)") : m_video->paused() ? tr("Play (K)") : tr("Pause (K)"));
    m_mute->setToolTip(m_video->muted() ? tr("Unmute (M)") : tr("Mute (M)"));
    m_volume->setValue(m_video->muted() ? 0 : m_video->volume());
    m_cc->setEnabled(m_video->hasSubtitles());
    for (auto *b : {m_play, m_mute, m_cc})
        b->update();
    if (stopped) {
        m_hide.stop();
        setShown(true);
    } else if (!m_hide.isActive()) {
        m_hide.start();
    }
}

void PlayerOverlay::wake()
{
    setShown(true);
    if (!m_video->paused() && !m_video->ended())
        m_hide.start();
}

void PlayerOverlay::setShown(bool on)
{
    if (!on && (m_menuOpen || m_seek->dragging() || m_video->paused() || m_video->ended()))
        return;
    if (!on)
        for (auto *w : findChildren<QWidget *>())
            if (w->underMouse() && w != m_seek) { // pointer rests on a control: keep it
                m_hide.start();
                return;
            }
    setCursor(on ? Qt::ArrowCursor : Qt::BlankCursor);
    if (m_shown == on)
        return;
    m_shown = on;
    if (!on)
        expandVolume(false);
    m_fadeAnim.stop();
    m_fadeAnim.setStartValue(m_fade);
    m_fadeAnim.setEndValue(on ? 1.0 : 0.0);
    m_fadeAnim.setDuration(Motion::ms(on ? 120 : 220));
    m_fadeAnim.start();
}

void PlayerOverlay::expandVolume(bool on)
{
    if (m_volumeAnim.endValue().toReal() == (on ? 1.0 : 0.0) && m_volumeAnim.endValue().isValid())
        return;
    m_volumeAnim.stop();
    m_volumeAnim.setStartValue(m_volumeOpen);
    m_volumeAnim.setEndValue(on ? 1.0 : 0.0);
    m_volumeAnim.setDuration(Motion::ms(160));
    m_volumeAnim.start();
}

void PlayerOverlay::layoutBar()
{
    const int m = m_isFull ? 20 : 10, h = 40, y = height() - h - (m_isFull ? 16 : 8);
    const int w = width();
    m_seek->setGeometry(m - 4, y - 24, w - 2 * m + 8, 22);
    m_pills.clear();

    int x = m;
    const auto place = [&](QWidget *b, int bw) {
        b->setVisible(bw > 0);
        b->setGeometry(x, y, qMax(0, bw), h);
        x += qMax(0, bw);
    };
    int start = x;
    place(m_prev, w >= 420 ? h : 0);
    place(m_play, h);
    place(m_next, w >= 300 ? h : 0);
    m_pills << QRect(start, y, x - start, h);
    x += 6;
    start = x;
    place(m_mute, h);
    place(m_volume, int(m_volumeOpen * 76));
    m_pills << QRect(start, y, x - start, h);
    x += 6;
    const bool brief = w < 400; // only where we are, not how long it is
    const int timeW = brief ? fontMetrics().horizontalAdvance(u"-00:00:00"_s.mid(m_video->duration() >= 3600 ? 0 : 3)) + 16
                            : fontMetrics().horizontalAdvance(u"-00:00:00 / 00:00:00"_s.mid(m_video->duration() >= 3600 ? 0 : 6)) + 30;
    m_timeRect = QRect(x, y, timeW, h);
    m_pills << m_timeRect;
    x += timeW + 6;

    const int leftEnd = x;
    int r = w - m;
    start = r;
    const auto placeRight = [&](QWidget *b, int bw) {
        b->setVisible(bw > 0);
        r -= qMax(0, bw);
        b->setGeometry(r, y, qMax(0, bw), h);
    };
    placeRight(m_full, h);
    placeRight(m_theater, m_isFull || m_isPip || w < 480 ? 0 : h);
    placeRight(m_pip, m_isPip || w >= 420 ? h : 0);
    placeRight(m_gear, w >= 230 && !m_isPip ? h : 0);
    placeRight(m_cc, w >= 460 ? h : 0);
    placeRight(m_shot, w >= 760 && !m_isPip ? h : 0);
    placeRight(m_lookButton, w >= 820 && !m_isPip ? h : 0);
    placeRight(m_note, w >= 880 && !m_isPip ? h : 0);
    placeRight(m_auto, w >= 620 && !m_isPip ? 52 : 0);
    m_pills << QRect(r, y, start - r, h);

    m_close->setVisible(m_isPip);
    m_close->setGeometry(w - h - 4, 4, h, h);
    if (m_isPip)
        m_pills << m_close->geometry();
    if (m_offer->isVisibleTo(this)) {
        const int ow = qMin(w - 20, fontMetrics().horizontalAdvance(m_offerText) + 36);
        m_offer->setGeometry(w - m - ow, qMax(4, y - 24 - 46), ow, 38);
    }

    const int room = r - 6 - leftEnd;
    const int want = m_chapters.isEmpty() ? 0 : fontMetrics().horizontalAdvance(chapterAt(m_video->position())) + 30;
    const int cw = room >= 90 ? qMin(qMax(want, 90), qMin(room, 240)) : 0;
    x = leftEnd;
    place(m_chapterButton, m_chapters.isEmpty() ? 0 : cw);
    if (m_chapterButton->isVisibleTo(this))
        m_pills << QRect(leftEnd, y, cw, h);
    update();
}

QString PlayerOverlay::chapterAt(double t) const
{
    QString name;
    for (const Chapter &c : m_chapters)
        if (c.start <= t)
            name = c.title;
    return name;
}

void PlayerOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (const int r = m_video->cornerRadius()) {
        QPainterPath round;
        round.addRoundedRect(rect(), r, r);
        p.setClipPath(round);
    }
    if (m_heldAlpha > 0.01 && !m_held.isNull()) {
        p.setOpacity(m_heldAlpha);
        p.drawImage(rect(), m_held);
        p.setOpacity(1);
    }
    if (m_seekFrameAlpha > 0.01 && !m_seekFrame.isNull()) {
        p.setOpacity(m_seekFrameAlpha);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawPixmap(picture().toRect(), m_seekFrame);
        p.setOpacity(1);
    }
    if (m_video->subtitles() && !m_captions.empty()) {
        const double floor = height() - 10 - m_fade * 84;
        m_captionBox = m_captions.paint(&p, picture(), floor, m_video->position());
    } else {
        m_captionBox = {};
    }
    paintTimed(&p);
    if (m_fade > 0.01) {
        p.setOpacity(m_fade);
        QLinearGradient g(0, height() - 150, 0, height());
        g.setColorAt(0, Qt::transparent);
        g.setColorAt(1, QColor(0, 0, 0, 170));
        p.fillRect(QRect(0, height() - 150, width(), 150), g);
        if (m_isFull) {
            QLinearGradient top(0, 0, 0, 110);
            top.setColorAt(0, QColor(0, 0, 0, 160));
            top.setColorAt(1, Qt::transparent);
            p.fillRect(QRect(0, 0, width(), 110), top);
            QFont f = font();
            f.setPointSizeF(f.pointSizeF() * 1.4);
            p.setFont(f);
            p.setPen(ink);
            p.drawText(QRect(24, 18, width() - 48, 40), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(m_info.title, Qt::ElideRight, width() - 48));
            p.setFont(font());
        }
        paintHeat(&p);
        p.setPen(Qt::NoPen);
        p.setBrush(pill);
        for (const QRect &r : std::as_const(m_pills))
            p.drawRoundedRect(r, 20, 20);
        p.setPen(ink);
        const double pos = m_video->position(), dur = m_video->duration();
        p.drawText(m_timeRect, Qt::AlignCenter,
                   (m_remaining ? u"-"_s + Sample::duration(dur - pos) : Sample::duration(pos))
                       + (width() < 400 ? QString() : u" / "_s + Sample::duration(dur)));
        if (m_seek->hoverTime() >= 0)
            paintPreview(&p);
    }
    if (m_video->loading()) {
        p.setOpacity(1);
        const int a = int(QDateTime::currentMSecsSinceEpoch() % 1000 * 360 / 1000);
        p.setPen(QPen(QColor(255, 255, 255, 60), 4));
        p.setBrush(Qt::NoBrush);
        const QRectF ring(rect().center() - QPoint(22, 22), QSizeF(44, 44));
        p.drawEllipse(ring);
        p.setPen(QPen(ink, 4, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ring, -a * 16, 90 * 16);
    } else if (!m_video->error().isEmpty()) {
        p.setOpacity(1);
        p.setPen(ink);
        p.drawText(rect().adjusted(30, 30, -30, -80), Qt::AlignCenter | Qt::TextWordWrap, tr("This video can’t be played\n%1").arg(m_video->error()));
    }
    if (m_flash > 0.01) {
        p.setOpacity(1);
        p.fillRect(rect(), QColor(255, 255, 255, int(150 * m_flash * m_flash)));
    }
    if (m_feedback != None && m_feedbackT < 1) {
        const double t = m_feedbackT, a = t < 0.5 ? 1 : 1 - (t - 0.5) * 2;
        p.setOpacity(a);
        p.setPen(Qt::NoPen);
        if (m_feedback == Center) {
            const double r = 30 + 14 * t;
            p.setBrush(QColor(0, 0, 0, 140));
            p.drawEllipse(QRectF(rect()).center(), r, r);
            p.drawPixmap(QRectF(rect()).center() - QPointF(16, 16), Glyphs::tinted(m_feedbackIcon, 32, devicePixelRatioF(), ink));
        } else if (m_feedback == Left || m_feedback == Right) {
            const bool left = m_feedback == Left;
            QPainterPath side;
            const double ew = width() * 0.9, eh = height() * 1.6;
            side.addEllipse(QRectF(left ? -ew * 0.68 : width() - ew * 0.32, (height() - eh) / 2, ew, eh));
            p.setBrush(QColor(255, 255, 255, 34));
            p.drawPath(side);
            const QPointF c(left ? width() * 0.14 : width() * 0.86, height() / 2.0);
            for (int i = 0; i < 3; ++i) { // chevrons light up one after another
                const double phase = std::fmod(t * 3 + (left ? i : 2 - i) * 0.33, 1.0);
                p.setBrush(QColor(255, 255, 255, int(90 + 165 * phase)));
                const double x = c.x() + (i - 1) * 16, d = left ? -1 : 1;
                p.drawPolygon(QPolygonF({QPointF(x - 5 * d, c.y() - 18), QPointF(x + 6 * d, c.y() - 10), QPointF(x - 5 * d, c.y() - 2)}));
            }
            p.setPen(ink);
            p.drawText(QRectF(c.x() - 90, c.y() + 4, 180, 26), Qt::AlignCenter, m_feedbackText);
        } else {
            QFont f = font();
            f.setPointSizeF(f.pointSizeF() * 1.2);
            p.setFont(f);
            const int tw = p.fontMetrics().horizontalAdvance(m_feedbackText) + 32;
            const QRectF r((width() - tw) / 2.0, height() * 0.1, tw, 36);
            p.setBrush(QColor(0, 0, 0, 150));
            p.drawRoundedRect(r, 18, 18);
            p.setPen(ink);
            p.drawText(r, Qt::AlignCenter, m_feedbackText);
        }
    }
}

int PlayerOverlay::heatHeight() const
{
    return m_heat.isEmpty() || m_isPip || height() < 220 || width() < 320 || !appSettings().value("player/heat", true).toBool() ? 0
                                                                                                                                : qBound(20, height() / 14, 46);
}

/// How often each part is replayed, as a soft hill above the bar.
void PlayerOverlay::paintHeat(QPainter *p)
{
    const int h = heatHeight();
    if (!h || m_video->duration() <= 0)
        return;
    const QSize size(m_seek->width(), h);
    if (m_heatLine.isEmpty() || m_heatSize != size || m_heatFor != m_video->duration()) {
        m_heatSize = size;
        m_heatFor = m_video->duration();
        QList<QPointF> at {{m_seek->xOf(0), double(h)}};
        double least = 1;
        for (const auto &[t, v] : std::as_const(m_heat))
            least = qMin(least, v);
        for (const auto &[t, v] : std::as_const(m_heat))
            at << QPointF(m_seek->xOf(t), h - 2 - (h - 4) * (least < 0.95 ? (v - least) / (1 - least) : v) * 0.94);
        at << QPointF(m_seek->xOf(m_video->duration()), h);
        QPainterPath path(at.first());
        for (qsizetype i = 1; i < at.size(); ++i) {
            const double mid = (at[i - 1].x() + at[i].x()) / 2;
            path.cubicTo({mid, at[i - 1].y()}, {mid, at[i].y()}, at[i]);
        }
        path.closeSubpath();
        m_heatLine = path;
    }
    const double near = m_seek->hoverTime() >= 0 ? 1 : 0.62;
    p->save();
    p->translate(m_seek->x(), m_seek->y() + 9 - h);
    p->setPen(Qt::NoPen);
    QLinearGradient g(0, 0, 0, h);
    g.setColorAt(0, QColor(255, 255, 255, int(150 * near)));
    g.setColorAt(1, QColor(255, 255, 255, int(45 * near)));
    p->setBrush(g);
    p->drawPath(m_heatLine);
    p->setClipRect(QRectF(0, 0, m_seek->xOf(m_video->position()), h)); // what was played, in the color of the bar
    QColor a = palette().color(QPalette::Highlight);
    a.setAlpha(int(150 * near));
    p->setBrush(a);
    p->drawPath(m_heatLine);
    p->restore();
}

void PlayerOverlay::setMarks(const QList<Mark> &list)
{
    m_marks = list;
    QList<QPair<double, QColor>> l;
    for (const Mark &m : list)
        l << qMakePair(m.time, m.color);
    m_seek->setMarks(l);
}

void PlayerOverlay::togglePicture()
{
    if (!m_picture)
        m_picture = new PicturePanel(m_video, this);
    m_picture->isVisible() ? m_picture->hide() : m_picture->open();
    wake();
}

void PlayerOverlay::takeScreenshot()
{
    if (m_video->videoSize().isEmpty())
        return;
    Screenshot::take(m_video, m_full_);
    m_flash = 1;
    FrameClock::self().run(this, [this](double dt) {
        m_flash = qMax(0.0, m_flash - dt / 0.28);
        update();
        return m_flash > 0;
    });
}

void PlayerOverlay::paintPreview(QPainter *p)
{
    const double t = m_seek->hoverTime();
    const int tw = qMin(200, width() / 3), th = tw * 9 / 16;
    const QString chapter = chapterAt(t);
    QString said; // a comment about this moment
    for (const TimedComment &c : std::as_const(m_timed))
        if (m_video->duration() > 0 && qAbs(c.time - t) / m_video->duration() * m_seek->width() < 5) {
            said = c.author + u": "_s + c.text.simplified();
            break;
        }
    for (const Mark &n : std::as_const(m_marks)) // one's own note comes before what others said
        if (m_video->duration() > 0 && qAbs(n.time - t) / m_video->duration() * m_seek->width() < 5)
            said = n.text.simplified();
    if (said.isEmpty() && !m_heat.isEmpty() && heatHeight())
        for (const auto &[at, v] : std::as_const(m_heat))
            if (v > 0.985 && qAbs(at - t) / qMax(1.0, m_video->duration()) < 0.006)
                said = tr("Most replayed");
    QString segment;
    for (const Segment &g : m_seek->segments())
        if (t >= g.start && t <= qMax(g.end, g.start + 1))
            segment = SponsorBlock::category(g.category).name;
    if (YouTube::isReal(m_info.id) && !m_board.valid()) { // no frames known: a small label only
        const QString text = (said.isEmpty() ? QString() : fontMetrics().elidedText(said, Qt::ElideRight, 260) + u" · "_s)
            + (chapter.isEmpty() ? QString() : chapter + u" · "_s) + Sample::duration(t);
        const int w = fontMetrics().horizontalAdvance(text) + 24, h = fontMetrics().height() + 10;
        const QRect r(qBound(6, m_seek->hoverX() - w / 2, qMax(6, width() - w - 6)), m_seek->y() - h - 6 - qMax(0, heatHeight() - 10), w, h);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, 190));
        p->drawRoundedRect(r, 8, 8);
        p->setPen(ink);
        p->drawText(r, Qt::AlignCenter, text);
        return;
    }
    const int lines = (chapter.isEmpty() ? 1 : 2) + !segment.isEmpty() + !said.isEmpty(), fh = fontMetrics().height();
    const int x = qBound(8, m_seek->hoverX() - tw / 2, qMax(8, width() - tw - 8));
    const QRect card(x, m_seek->y() - th - lines * fh - 18 - qMax(0, heatHeight() - 10), tw, th + lines * fh + 12);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0, 0, 0, 190));
    p->drawRoundedRect(card.adjusted(-4, -4, 4, 4), 10, 10);
    QPainterPath clip;
    clip.addRoundedRect(QRect(card.topLeft(), QSize(tw, th)), 7, 7);
    p->save();
    p->setClipPath(clip);
    if (YouTube::isReal(m_info.id)) {
        const QPixmap f = m_board.frame(t);
        if (!f.isNull()) {
            p->setRenderHint(QPainter::SmoothPixmapTransform);
            p->drawPixmap(QRect(card.topLeft(), QSize(tw, th)), f);
        }
    } else {
        p->drawPixmap(card.topLeft(), Thumbs::self().get(m_info.id, QSize(tw, th), devicePixelRatioF(), int(t / 4)));
    }
    p->restore();
    p->setPen(ink);
    int y = card.top() + th + 6;
    if (!said.isEmpty()) {
        p->drawText(QRect(card.left(), y, tw, fh), Qt::AlignCenter, fontMetrics().elidedText(said, Qt::ElideRight, tw));
        y += fh;
    }
    if (!segment.isEmpty()) {
        p->drawText(QRect(card.left(), y, tw, fh), Qt::AlignCenter, segment);
        y += fh;
    }
    if (!chapter.isEmpty()) {
        p->drawText(QRect(card.left(), y, tw, fh), Qt::AlignCenter, fontMetrics().elidedText(chapter, Qt::ElideRight, tw));
        y += fh;
    }
    p->drawText(QRect(card.left(), y, tw, fh), Qt::AlignCenter, Sample::duration(t));
}

void PlayerOverlay::feedback(Feedback f, const QString &text, const QIcon &icon)
{
    m_feedback = f;
    m_feedbackText = text;
    m_feedbackIcon = icon;
    m_feedbackAnim.stop();
    const int d = Motion::ms(f == Center ? 500 : 800);
    if (d == 0)
        return;
    m_feedbackAnim.setStartValue(0.0);
    m_feedbackAnim.setEndValue(1.0);
    m_feedbackAnim.setDuration(d);
    m_feedbackAnim.start();
}

void PlayerOverlay::togglePlay()
{
    const bool pause = !m_video->paused() && !m_video->ended();
    m_video->setPaused(pause);
    feedback(Center, pause ? tr("Paused") : tr("Playing"), Glyphs::theme(pause ? "media-playback-pause" : "media-playback-start"));
}

void PlayerOverlay::skip(double seconds)
{
    // Repeated presses add up, as on the site: 10, 20, 30…
    const bool chain = m_skipClock.isValid() && m_skipClock.elapsed() < 800 && (m_skipTotal < 0) == (seconds < 0);
    m_skipTotal = chain ? m_skipTotal + seconds : seconds;
    m_skipClock.start();
    m_video->seek(m_video->position() + seconds);
    feedback(seconds < 0 ? Left : Right, tr("%n seconds", nullptr, int(std::abs(m_skipTotal))).replace("%n"_L1, QString::number(int(std::abs(m_skipTotal)))));
}

void PlayerOverlay::seekFraction(double f)
{
    if (m_video->duration() <= 0)
        return;
    m_video->seek(m_video->duration() * f);
    wake();
}

void PlayerOverlay::changeVolume(int delta)
{
    m_video->setVolume(m_video->volume() + delta);
    feedback(Top, u"%1%"_s.arg(m_video->volume()));
}

void PlayerOverlay::toggleMute()
{
    m_video->setMuted(!m_video->muted());
    feedback(Top, m_video->muted() ? tr("Muted") : u"%1%"_s.arg(m_video->volume()));
}

void PlayerOverlay::changeSpeed(int direction)
{
    m_video->setSpeed(m_video->speed() + 0.25 * direction);
    feedback(Top, u"%1×"_s.arg(m_video->speed()));
}

void PlayerOverlay::toggleCaptions()
{
    if (!m_video->hasSubtitles()) {
        feedback(Top, tr("No captions"));
        return;
    }
    m_video->setSubtitles(!m_video->subtitles());
    feedback(Top, m_video->subtitles() ? tr("Captions on") : tr("Captions off"));
}

void PlayerOverlay::jumpChapter(int direction)
{
    const double pos = m_video->position();
    double target = -1;
    for (const Chapter &c : std::as_const(m_chapters)) {
        if (direction > 0 && c.start > pos + 0.5) {
            target = c.start;
            break;
        }
        if (direction < 0 && c.start < pos - 2)
            target = c.start;
    }
    if (target < 0)
        return;
    m_video->seek(target);
    feedback(Top, chapterAt(target));
}

void PlayerOverlay::frame(bool forward)
{
    m_video->stepFrame(forward);
}

void PlayerOverlay::openSettings()
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    // Whatever did not fit in the bar is still one click away.
    const auto missing = [&](OverlayButton *b, const QString &text, const QIcon &icon) {
        if (!b->isVisible())
            connect(m->addAction(icon, text), &QAction::triggered, b, &QAbstractButton::click);
    };
    missing(m_prev, tr("Previous video"), Glyphs::theme("media-skip-backward"));
    missing(m_next, tr("Next video"), Glyphs::theme("media-skip-forward"));
    if (!m_isFull) {
        missing(m_theater, m_isTheater ? tr("Default view") : tr("Theater mode"), Glyphs::icon(Glyphs::Theater));
        missing(m_pip, tr("Picture in picture"), Glyphs::icon(Glyphs::Pip));
    }
    if (!m_isPip) {
        missing(m_note, tr("Write a note here"), Glyphs::theme("document-edit"));
        missing(m_lookButton, tr("Zoom and colors"), Glyphs::theme("adjustlevels", "color-management"));
    }
    missing(m_shot, tr("Save a screenshot"), Glyphs::theme("camera-photo", "insert-image"));
    missing(m_auto, m_autoplay ? tr("Turn autoplay off") : tr("Turn autoplay on"), Glyphs::theme("media-playlist-normal"));
    if (!m->isEmpty())
        m->addSeparator();
    QAction *heat = m->addAction(tr("Most replayed"));
    heat->setCheckable(true);
    heat->setChecked(appSettings().value("player/heat", true).toBool());
    heat->setEnabled(!m_heat.isEmpty());
    connect(heat, &QAction::toggled, this, [this](bool on) {
        appSettings().setValue("player/heat", on);
        update();
    });
    QMenu *speed = m->addMenu(Glyphs::theme("speedometer"), tr("Playback speed"));
    auto *group = new QActionGroup(speed);
    for (double s = 0.25; s <= 2.0; s += 0.25) {
        QAction *a = speed->addAction(s == 1 ? tr("Normal") : u"%1×"_s.arg(s));
        a->setCheckable(true);
        a->setChecked(qFuzzyCompare(s, m_video->speed()));
        group->addAction(a);
        connect(a, &QAction::triggered, m_video, [v = m_video, s] { v->setSpeed(s); });
    }
    QMenu *quality = m->addMenu(Glyphs::theme("video-display"), tr("Quality"));
    quality->setEnabled(!m_heights.isEmpty());
    auto *qg = new QActionGroup(quality);
    QList<int> heights = m_heights;
    heights.prepend(0);
    for (int h : std::as_const(heights)) {
        QAction *a = quality->addAction(h == 0 ? tr("Best") : h >= 2160 ? tr("%1p (4K)").arg(h) : u"%1p"_s.arg(h));
        a->setCheckable(true);
        a->setChecked(h == m_video->maxHeight());
        qg->addAction(a);
        connect(a, &QAction::triggered, m_video, [v = m_video, h] { v->setMaxHeight(h); });
    }
    captionMenu(m->addMenu(Glyphs::icon(Glyphs::Captions), tr("Captions")));
    QAction *loop = m->addAction(Glyphs::theme("media-playlist-repeat"), tr("Loop"));
    loop->setCheckable(true);
    loop->setChecked(m_video->looping());
    connect(loop, &QAction::toggled, m_video, &VideoSurface::setLooping);

    if (!m_isFull)
        connect(m->addAction(Glyphs::theme("sidebar-show-right", "view-right-new"), tr("Show or hide the side panel (F10)")), &QAction::triggered, this,
                &PlayerOverlay::panelRequested);
    m->addSeparator();
    QAction *how
        = m->addAction(m_video->gpuDecoder().isEmpty() ? tr("Decoded by the processor · %1").arg(m_video->videoFacts())
                                                       : tr("Decoded by the graphics card (%1) · %2").arg(m_video->gpuDecoder(), m_video->videoFacts()));
    how->setEnabled(false);
    m->addSeparator();
    QMenu *sb = m->addMenu(tr("SponsorBlock"));
    QAction *on = sb->addAction(tr("Use SponsorBlock"));
    on->setCheckable(true);
    on->setChecked(SponsorBlock::enabled());
    connect(sb->addAction(Glyphs::theme("list-add"), tr("Mark a part here\t;")), &QAction::triggered, this, &PlayerOverlay::markRequested);
    connect(sb->addAction(Glyphs::theme("document-send", "mail-send"), tr("Submit and vote…")), &QAction::triggered, this, &PlayerOverlay::segmentsRequested);
    sb->addSeparator();
    connect(on, &QAction::toggled, this, [this](bool v) {
        SponsorBlock::setEnabled(v);
        Q_EMIT sponsorSettingsChanged();
    });
    sb->addSeparator();
    for (const auto &c : SponsorBlock::categories()) {
        QPixmap dot(16, 16);
        dot.fill(Qt::transparent);
        QPainter dp(&dot);
        dp.setRenderHint(QPainter::Antialiasing);
        dp.setPen(Qt::NoPen);
        dp.setBrush(c.color);
        dp.drawEllipse(3, 3, 10, 10);
        dp.end();
        QMenu *cm = sb->addMenu(QIcon(dot), c.name);
        cm->setEnabled(SponsorBlock::enabled());
        auto *cg = new QActionGroup(cm);
        const std::pair<SponsorBlock::Action, QString> choices[] = {{SponsorBlock::Skip, tr("Skip automatically")},
                                                                    {SponsorBlock::Ask, tr("Show a skip button")},
                                                                    {SponsorBlock::Mark, tr("Only show on the seek bar")},
                                                                    {SponsorBlock::Off, tr("Ignore")}};
        for (const auto &[act, text] : choices) {
            if (c.id == "poi_highlight"_L1 && act == SponsorBlock::Skip)
                continue;
            QAction *a = cm->addAction(text);
            a->setCheckable(true);
            a->setChecked(SponsorBlock::action(c.id) == act);
            cg->addAction(a);
            connect(a, &QAction::triggered, this, [this, id = c.id, act] {
                SponsorBlock::setAction(id, act);
                Q_EMIT sponsorSettingsChanged();
            });
        }
    }
    QAction *ryd = m->addAction(Glyphs::icon(Glyphs::ThumbDown), tr("Show dislikes"));
    ryd->setToolTip(tr("Estimates from Return YouTube Dislike"));
    ryd->setCheckable(true);
    QSettings cfg(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
    ryd->setChecked(cfg.value("ryd/enabled", true).toBool());
    connect(ryd, &QAction::toggled, this, [this](bool v) {
        QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s).setValue("ryd/enabled", v);
        Q_EMIT dislikeSettingChanged();
    });

    m_menuOpen = true;
    connect(m, &QMenu::aboutToHide, this, [this] {
        m_menuOpen = false;
        wake();
    });
    const QPoint at = m_gear->mapToGlobal(QPoint(m_gear->width(), 0));
    const QSize s = m->sizeHint();
    m->popup(at - QPoint(s.width(), s.height() + 4));
}

/// The caption options of youtube.com; they apply wherever captions are drawn its way.
void PlayerOverlay::captionOptions(QMenu *m)
{
    const CaptionOverrides now = m_captions.overrides();
    const auto list = [&](const QString &title, const QList<QPair<QString, std::function<void(CaptionOverrides &)>>> &items,
                          const std::function<bool(const CaptionOverrides &, int)> &checked) {
        QMenu *sub = m->addMenu(title);
        auto *g = new QActionGroup(sub);
        for (qsizetype i = 0; i < items.size(); ++i) {
            QAction *a = sub->addAction(items[i].first);
            a->setCheckable(true);
            a->setChecked(checked(now, int(i)));
            g->addAction(a);
            connect(a, &QAction::triggered, this, [this, f = items[i].second] {
                f(m_captions.overrides());
                m_captions.overridesChanged();
                update();
            });
        }
    };
    using O = CaptionOverrides;
    using Items = QList<QPair<QString, std::function<void(O &)>>>;
    const QString own = tr("As the video has it");
    Items fonts {{own, [](O &o) { o.font = 0; }}};
    const std::pair<QString, int> families[]
        = {{tr("Monospaced serif"), 1}, {tr("Proportional serif"), 2}, {tr("Monospaced sans-serif"), 3}, {tr("Proportional sans-serif"), 4}, {tr("Casual"), 5},
           {tr("Cursive"), 6},          {tr("Small capitals"), 7}};
    for (const auto &[n, v] : families)
        fonts << qMakePair(n, std::function<void(O &)>([v = v](O &o) { o.font = v; }));
    list(tr("Font family"), fonts, [](const O &o, int i) { return o.font == i; });
    static const QColor colors[] = {{}, Qt::white, Qt::yellow, Qt::green, Qt::cyan, Qt::blue, Qt::magenta, Qt::red, Qt::black};
    const QStringList names {own, tr("White"), tr("Yellow"), tr("Green"), tr("Cyan"), tr("Blue"), tr("Magenta"), tr("Red"), tr("Black")};
    const auto color = [&](const QString &title, QColor O::*field) {
        Items it;
        for (int i = 0; i < 9; ++i)
            it << qMakePair(names[i], std::function<void(O &)>([i, field](O &o) { o.*field = colors[i]; }));
        list(title, it, [field](const O &o, int i) { return i ? (o.*field).isValid() && (o.*field).rgb() == colors[i].rgb() : !(o.*field).isValid(); });
    };
    static const double parts[] = {-1, 0, 0.25, 0.5, 0.75, 1};
    const auto alpha = [&](const QString &title, double O::*field) {
        Items it;
        for (int i = 0; i < 6; ++i)
            it << qMakePair(i ? u"%1 %"_s.arg(int(parts[i] * 100)) : own, std::function<void(O &)>([i, field](O &o) { o.*field = parts[i]; }));
        list(title, it, [field](const O &o, int i) { return qAbs(o.*field - parts[i]) < 0.01; });
    };
    color(tr("Font color"), &O::ink);
    Items sizes;
    static const double s[] = {0.5, 0.75, 1, 1.5, 2, 3, 4};
    for (int i = 0; i < 7; ++i)
        sizes << qMakePair(u"%1 %"_s.arg(int(s[i] * 100)), std::function<void(O &)>([i](O &o) { o.size = s[i]; }));
    list(tr("Font size"), sizes, [](const O &o, int i) { return qFuzzyCompare(o.size, s[i]); });
    alpha(tr("Font opacity"), &O::inkAlpha);
    color(tr("Background color"), &O::back);
    alpha(tr("Background opacity"), &O::backAlpha);
    color(tr("Window color"), &O::window);
    alpha(tr("Window opacity"), &O::windowAlpha);
    list(tr("Character edge style"),
         {{own, [](O &o) { o.edge = -1; }},
          {tr("None"), [](O &o) { o.edge = 0; }},
          {tr("Drop shadow"), [](O &o) { o.edge = 4; }},
          {tr("Raised"), [](O &o) { o.edge = 2; }},
          {tr("Depressed"), [](O &o) { o.edge = 1; }},
          {tr("Outline"), [](O &o) { o.edge = 3; }}},
         [](const O &o, int i) {
             static const int e[] = {-1, 0, 4, 2, 1, 3};
             return o.edge == e[i];
         });
    m->addSeparator();
    QAction *reset = m->addAction(tr("Reset"));
    reset->setEnabled(now.any());
    connect(reset, &QAction::triggered, this, [this] {
        m_captions.overrides() = {};
        m_captions.overridesChanged();
        update();
    });
}

/// "+" and "-": the next of YouTube's sizes. Plain captions follow their own size.
void PlayerOverlay::captionSize(int d)
{
    if (!m_video->subtitles())
        return;
    static const double s[] = {0.5, 0.75, 1, 1.5, 2, 3, 4};
    double &v = m_captions.asYouTube() ? m_captions.overrides().size : m_captions.style().scale;
    const double was = v;
    if (m_captions.asYouTube()) {
        int at = 0;
        while (at < 6 && s[at] < was - 0.01)
            ++at;
        v = s[qBound(0, at + d, 6)];
        m_captions.overridesChanged();
    } else {
        v = qBound(0.5, was * (d > 0 ? 1.15 : 1 / 1.15), 2.5);
        m_captions.style().save();
    }
    feedback(Top, tr("Captions %1 %").arg(qRound(v * 100)));
    update();
}

/// "o" and "w": text and window opacity in steps, as on youtube.com.
void PlayerOverlay::captionOpacity(bool window)
{
    if (!m_video->subtitles())
        return;
    double &v = window ? m_captions.overrides().windowAlpha : m_captions.overrides().inkAlpha;
    v = v < 0 ? (window ? 0.25 : 0.25) : v >= 0.99 ? (window ? 0 : 0.25) : v + 0.25;
    m_captions.overridesChanged();
    feedback(Top, (window ? tr("Caption window %1 %") : tr("Caption text %1 %")).arg(qRound(v * 100)));
    update();
}

void PlayerOverlay::captionMenu(QMenu *m)
{
    m->setEnabled(m_video->hasSubtitles());
    QAction *on = m->addAction(tr("Show captions"));
    on->setCheckable(true);
    on->setChecked(m_video->subtitles());
    connect(on, &QAction::toggled, m_video, &VideoSurface::setSubtitles);
    QMenu *lang = m->addMenu(tr("Language"));
    lang->setEnabled(m_tracks.size() > 1);
    auto *lg = new QActionGroup(lang);
    for (auto it = m_tracks.cbegin(); it != m_tracks.cend(); ++it) {
        QAction *a = lang->addAction(it.value());
        a->setCheckable(true);
        a->setChecked(it.key() == m_track);
        lg->addAction(a);
        connect(a, &QAction::triggered, this, [this, code = it.key()] { Q_EMIT captionTrackRequested(code); });
    }
    if (!m_track.isEmpty()) { // what YouTube's own "Auto-translate" offers
        QMenu *tr_ = lang->addMenu(tr("Auto-translate"));
        lang->setEnabled(true);
        static const char *const codes[] = {"ar", "bn", "de", "en", "es", "fa", "fil", "fr", "hi", "id", "it", "ja", "ko",      "ml",
                                            "ms", "nl", "pl", "pt", "ru", "sw", "ta",  "th", "tr", "uk", "ur", "vi", "zh-Hans", "zh-Hant"};
        QMap<QString, QString> names;
        for (const char *c : codes)
            names.insert(QLocale(QString::fromLatin1(c).replace('-'_L1, '_'_L1)).nativeLanguageName()
                             + (QLatin1String(c) == "zh-Hant"_L1 ? u" (繁體)"_s : QString()),
                         QString::fromLatin1(c));
        for (auto it = names.cbegin(); it != names.cend(); ++it) {
            QAction *a = tr_->addAction(it.key());
            a->setCheckable(true);
            a->setChecked(m_track.section('>'_L1, 1) == it.value());
            connect(a, &QAction::triggered, this, [this, to = it.value()] { Q_EMIT captionTrackRequested(m_track.section('>'_L1, 0, 0) + '>'_L1 + to); });
        }
    }
    const auto choices = [&](const QString &title, QList<QPair<QString, std::function<void(CaptionStyle &)>>> list, std::function<bool(int)> checked) {
        QMenu *sub = m->addMenu(title);
        auto *g = new QActionGroup(sub);
        for (qsizetype i = 0; i < list.size(); ++i) {
            QAction *a = sub->addAction(list[i].first);
            a->setCheckable(true);
            a->setChecked(checked(int(i)));
            g->addAction(a);
            connect(a, &QAction::triggered, this, [this, f = list[i].second] {
                f(m_captions.style());
                m_captions.style().save();
                update();
            });
        }
    };
    const CaptionStyle now = m_captions.style();
    choices(tr("Style"),
            {{tr("Glass"), [](CaptionStyle &s) { s.back = CaptionStyle::Glass; }},
             {tr("Solid"), [](CaptionStyle &s) { s.back = CaptionStyle::Box; }},
             {tr("Outline"), [](CaptionStyle &s) { s.back = CaptionStyle::Outline; }},
             {tr("YouTube"), [](CaptionStyle &s) { s.back = CaptionStyle::YouTube; }}},
            [now](int i) { return int(now.back) == i; });
    static const double sizes[] = {0.75, 1, 1.3, 1.7};
    choices(tr("Size"),
            {{tr("Small"), [](CaptionStyle &s) { s.scale = 0.75; }},
             {tr("Medium"), [](CaptionStyle &s) { s.scale = 1; }},
             {tr("Large"), [](CaptionStyle &s) { s.scale = 1.3; }},
             {tr("Very large"), [](CaptionStyle &s) { s.scale = 1.7; }}},
            [now](int i) { return qFuzzyCompare(sizes[i], now.scale); });
    static const char *const colors[] = {"#ffffff", "#ffe66d", "#9be8ff", "#b8f2a6"};
    choices(tr("Color"),
            {{tr("White"), [](CaptionStyle &s) { s.color = QColor(u"#ffffff"_s); }},
             {tr("Yellow"), [](CaptionStyle &s) { s.color = QColor(u"#ffe66d"_s); }},
             {tr("Sky"), [](CaptionStyle &s) { s.color = QColor(u"#9be8ff"_s); }},
             {tr("Mint"), [](CaptionStyle &s) { s.color = QColor(u"#b8f2a6"_s); }}},
            [now](int i) { return now.color == QColor(QLatin1String(colors[i])); });
    const auto toggle = [&](const QString &text, bool CaptionStyle::*field) {
        QAction *a = m->addAction(text);
        a->setCheckable(true);
        a->setChecked(now.*field);
        connect(a, &QAction::toggled, this, [this, field](bool v) {
            m_captions.style().*field = v;
            m_captions.style().save();
            update();
        });
    };
    toggle(tr("Show designed captions as designed"), &CaptionStyle::authored);
    captionOptions(m->addMenu(tr("Options (as on YouTube)")));
    m->addSeparator();
    toggle(tr("Light up words as they are said"), &CaptionStyle::words);
    toggle(tr("Bold"), &CaptionStyle::bold);
    connect(m->addAction(tr("Reset position")), &QAction::triggered, this, [this] {
        m_captions.style().place = CaptionStyle().place;
        m_captions.style().save();
        update();
    });
}

bool PlayerOverlay::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip && m_fade < 0.5)
        return true;
    return QWidget::event(e);
}

bool PlayerOverlay::eventFilter(QObject *o, QEvent *e)
{
    switch (e->type()) {
    case QEvent::Enter:
    case QEvent::MouseMove:
        wake();
        if (o == m_mute || o == m_volume)
            expandVolume(true);
        break;
    case QEvent::Leave:
        if (o == m_mute || o == m_volume)
            QTimer::singleShot(250, this, [this] {
                if (!m_mute->underMouse() && !m_volume->underMouse())
                    expandVolume(false);
            });
        break;
    case QEvent::FocusIn:
        wake();
        break;
    default:
        break;
    }
    return QWidget::eventFilter(o, e);
}

void PlayerOverlay::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    if (m_fade > 0.5 && m_timeRect.contains(e->position().toPoint())) {
        m_remaining = !m_remaining;
        update();
        return;
    }
    if (!m_isPip && m_captionBox.contains(e->position())) {
        m_captionDrag = true;
        m_dragFrom = e->position();
        return;
    }
    m_pressed = true;
    m_afterDouble = false;
    m_pressAt = e->position().toPoint();
    m_dragFrom = e->globalPosition();
    if (m_isPip) {
        if (const auto edges = PipWindow::edgesAt(m_pressAt, size())) {
            m_pressed = false;
            window()->windowHandle()->startSystemResize(edges);
        }
        return; // dragging moves the window; no hold-for-2x here
    }
    m_hold.start();
}

void PlayerOverlay::mouseMoveEvent(QMouseEvent *e)
{
    wake();
    if (m_pressed && !m_isPip && m_video->look().zoom > 0.001 && (m_panning || (e->position().toPoint() - m_pressAt).manhattanLength() > 5)) {
        m_hold.stop();
        if (!m_panning)
            m_dragFrom = e->globalPosition();
        m_panning = true;
        m_video->panBy(e->globalPosition() - m_dragFrom);
        m_dragFrom = e->globalPosition();
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (m_captionDrag) {
        const QRectF pic = picture();
        auto &place = m_captions.style().place;
        const QPointF d = e->position() - m_dragFrom;
        m_dragFrom = e->position();
        place.setX(qBound(0.1, place.x() + d.x() / pic.width(), 0.9));
        place.setY(qBound(0.12, place.y() + d.y() / pic.height(), 0.98));
        if (qAbs(place.x() - 0.5) < 0.02) // likes the middle
            place.setX(0.5);
        update();
        return;
    }
    if (!e->buttons())
        setCursor(m_captionBox.contains(e->position()) ? Qt::SizeAllCursor : Qt::ArrowCursor);
    if (!m_isPip)
        return;
    const QPoint p = e->position().toPoint();
    if (m_pressed && (p - m_pressAt).manhattanLength() > 6) {
        m_pressed = false;
        window()->windowHandle()->startSystemMove();
        return;
    }
    const auto ed = PipWindow::edgesAt(p, size());
    const bool h = ed & (Qt::LeftEdge | Qt::RightEdge), v = ed & (Qt::TopEdge | Qt::BottomEdge);
    const bool slash = ed == (Qt::LeftEdge | Qt::BottomEdge) || ed == (Qt::RightEdge | Qt::TopEdge);
    setCursor(h && v ? (slash ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor) : h ? Qt::SizeHorCursor : v ? Qt::SizeVerCursor : Qt::ArrowCursor);
}

void PlayerOverlay::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && m_captionDrag) {
        m_captionDrag = false;
        m_captions.style().save();
        return;
    }
    if (e->button() != Qt::LeftButton || !m_pressed)
        return;
    m_pressed = false;
    m_hold.stop();
    if (m_panning) { // it was moved, not clicked
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        return;
    }
    if (m_fast) {
        m_fast = false;
        m_video->setSpeed(m_speedBefore);
        return;
    }
    if (m_afterDouble) { // undo the first click's pause quietly
        m_afterDouble = false;
        m_video->setPaused(!m_video->paused());
        return;
    }
    togglePlay();
}

void PlayerOverlay::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    m_pressed = true;
    m_afterDouble = true;
    m_feedbackAnim.stop();
    m_feedbackT = 1;
    Q_EMIT fullscreenRequested();
}

void PlayerOverlay::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier && !m_isPip) { // closer, to what is under the pointer
        if (e->angleDelta().y())
            m_video->zoomAt(e->position(), e->angleDelta().y() / 120.0 * 0.18);
        const double z = std::exp2(m_video->look().zoom);
        feedback(Top, u"%1%"_s.arg(qRound(z * 100)));
        e->accept();
        return;
    }
    if (e->angleDelta().y())
        changeVolume(e->angleDelta().y() > 0 ? 5 : -5);
    e->accept();
}

void PlayerOverlay::contextMenuEvent(QContextMenuEvent *e)
{
    Q_EMIT menuRequested(e->globalPos());
}

void PlayerOverlay::leaveEvent(QEvent *)
{
    QTimer::singleShot(400, this, [this] {
        if (!underMouse())
            setShown(false);
    });
}

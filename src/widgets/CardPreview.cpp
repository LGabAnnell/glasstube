// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/CardPreview.h"

#include "app/Folder.h"
#include "app/TabPage.h"
#include "data/Settings.h"
#include "services/StreamResolver.h"
#include "services/YouTube.h"
#include "shorts/ShortsView.h"
#include "theme/Spring.h"
#include "watch/VideoSurface.h"
#include "widgets/CardMenu.h"
#include "widgets/VideoCards.h"

#include <QNetworkInformation>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTimer>
using namespace Qt::StringLiterals;

/// Poster until the first picture, then the progress line and the speaker.
class PreviewFace : public QWidget
{
public:
    explicit PreviewFace(QWidget *parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
    }
    QPixmap poster;
    double veil = 1;
    const VideoSurface *video = nullptr;
    QRect speaker() const { return {width() - 34, 4, 30, 30}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath round;
        round.addRoundedRect(rect(), 8, 8);
        p.setClipPath(round);
        if (veil > 0.01) {
            p.setOpacity(veil);
            p.drawPixmap(rect(), poster, poster.rect());
            p.setOpacity(1);
        }
        if (veil > 0.5 || !video)
            return;
        const double k = video->duration() > 0 ? video->position() / video->duration() : 0;
        p.fillRect(QRectF(0, height() - 4, width(), 4), QColor(0, 0, 0, 130));
        p.fillRect(QRectF(0, height() - 4, width() * k, 4), palette().color(QPalette::Highlight));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawEllipse(speaker());
        p.setBrush(Qt::white);
        const QPointF c = QRectF(speaker()).center();
        QPainterPath horn;
        horn.moveTo(c + QPointF(-7, -3));
        horn.lineTo(c + QPointF(-4, -3));
        horn.lineTo(c + QPointF(0, -7));
        horn.lineTo(c + QPointF(0, 7));
        horn.lineTo(c + QPointF(-4, 3));
        horn.lineTo(c + QPointF(-7, 3));
        horn.closeSubpath();
        p.drawPath(horn);
        p.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap));
        if (video->muted()) {
            p.drawLine(c + QPointF(3, -3), c + QPointF(8, 3));
            p.drawLine(c + QPointF(8, -3), c + QPointF(3, 3));
        } else {
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(c.x() - 3, c.y() - 5, 10, 10), -60 * 16, 120 * 16);
        }
    }
};

PreviewFace *CardPreview::face() const
{
    return static_cast<PreviewFace *>(m_faceWidget.data());
}

VideoView *CardPreview::view() const
{
    return qobject_cast<VideoView *>(m_viewWidget.data());
}

CardPreview &CardPreview::self()
{
    static auto *c = new CardPreview;
    return *c;
}

bool CardPreview::wanted()
{
    return appSettings().value("look/previews", true).toBool();
}

void CardPreview::setWanted(bool on)
{
    appSettings().setValue("look/previews", on);
    if (!on)
        self().stop();
}

bool CardPreview::enabled()
{
    if (!wanted())
        return false;
    static const bool known = QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Metered);
    return !known || !QNetworkInformation::instance()->isMetered();
}

bool CardPreview::showing() const
{
    return m_surface && m_surface->isVisible();
}

double CardPreview::position(const QString &id) const
{
    return showing() && m_video.id == id && face() && face()->veil < 0.5 ? m_surface->position() : 0;
}

void CardPreview::start(VideoView *on, const QModelIndex &i)
{
    const Video v = i.data(VideoModel::VideoRole).value<Video>();
    if (!enabled() || v.kind != Video::Video_ || v.id.isEmpty() || v.live || v.upcoming || (m_index == i && showing()))
        return;
    if (const auto *f = Folder::in(Folder::hostOf(on)); f && !f->isAncestorOf(on)) // there is a window over it
        return;
    stop();
    m_viewWidget = on;
    m_index = i;
    m_video = v;
    const int request = ++m_request;
    const auto play = [this, request, v](const QString &address, const QString &agent, const QString &sound, const QString &a, const QString &b) {
        if (request != m_request || !view() || !m_index.isValid())
            return;
        if (const auto *f = Folder::in(Folder::hostOf(view())); f && !f->isAncestorOf(view()))
            return;
        if (!m_surface) {
            m_surface = new VideoSurface(view()->viewport());
            m_surface->setMinimumSize(40, 24);
            m_surface->setAttribute(Qt::WA_TransparentForMouseEvents);
            m_surface->setLooping(true);
            m_surface->setMaxHeight(480);
            m_faceWidget = new PreviewFace(m_surface);
            face()->video = m_surface;
            connect(m_surface, &VideoSurface::positionChanged, face(), qOverload<>(&QWidget::update));
            connect(m_surface, &VideoSurface::restarted, this, [this] {
                if (!face() || face()->veil < 1)
                    return;
                FrameClock::self().run(face(), [this](double dt) {
                    if (!face())
                        return false;
                    face()->veil = qMax(0.0, face()->veil - dt / 0.18);
                    face()->update();
                    return face()->veil > 0;
                });
            });
            connect(m_surface, &VideoSurface::failed, this, &CardPreview::stop);
        } else if (m_surface->parentWidget() != view()->viewport()) {
            m_surface->setParent(view()->viewport());
        }
        connect(view()->verticalScrollBar(), &QScrollBar::valueChanged, this, &CardPreview::stop, Qt::UniqueConnection);
        connect(view()->horizontalScrollBar(), &QScrollBar::valueChanged, this, &CardPreview::stop, Qt::UniqueConnection);
        m_surface->setMuted(true);
        m_surface->setPaused(false);
        face()->veil = 1;
        place();
        face()->poster = Thumbs::self().get(v, m_surface->size(), m_surface->devicePixelRatioF());
        m_surface->show();
        m_surface->raise();
        face()->show();
        if (auto *m = view()->cardMenu())
            m->raise();
        m_surface->setStreams(a, b);
        m_surface->open(address, v.startSeconds > 10 ? v.startSeconds : v.seconds > 240 ? 12 : 0, agent, sound); // past the greeting
    };
    if (!YouTube::isReal(v.id)) {
        play(ShortsView::sampleClip(), {}, {}, {}, {});
        return;
    }
    StreamResolver::self().get(v.id, this, [play](const QJsonObject &o, const QString &error) {
        if (!error.isEmpty())
            return;
        const auto s = StreamResolver::streams(o, 480); // small, so it starts at once and costs little
        if (!s.address.isEmpty())
            play(s.address, StreamResolver::userAgent(o), s.sound, s.video, s.audio);
    });
}

void CardPreview::place()
{
    if (!m_surface || !view() || !m_index.isValid())
        return;
    const QRect r = VideoDelegate::thumbRect(view()->layout(), view()->visualRect(m_index));
    m_surface->setCornerRadius(8);
    m_surface->setGeometry(r);
    face()->setGeometry(QRect(QPoint(), r.size()));
}

void CardPreview::stop()
{
    ++m_request;
    if (m_surface && m_surface->isVisible()) {
        m_surface->hide();
        m_surface->setPaused(true);
        m_surface->beginLoading();
    }
    m_index = QPersistentModelIndex();
    m_video = {};
}

void CardPreview::hover(const QPoint &at)
{
    if (!showing() || !view() || !face() || face()->veil > 0.5)
        return;
    const QRect r = m_surface->geometry();
    if (r.contains(at) && at.y() > r.bottom() - 14)
        m_surface->seek(m_surface->duration() * qBound(0.0, double(at.x() - r.left()) / r.width(), 0.98), false);
}

bool CardPreview::click(const QPoint &at)
{
    if (!showing() || !face() || face()->veil > 0.5 || !face()->speaker().translated(m_surface->pos()).contains(at))
        return false;
    m_surface->setMuted(!m_surface->muted());
    face()->update();
    return true;
}

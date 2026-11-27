// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/ChannelHeader.h"

#include "folders/PictureFolder.h"
#include "media/Thumbnails.h"
#include "theme/FrameClock.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "widgets/FlatButton.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QToolButton>
using namespace Qt::StringLiterals;

ChannelHeader::ChannelHeader(QWidget *parent)
    : QWidget(parent)
{
    m_name = new QLabel(this);
    m_name->setTextFormat(Qt::PlainText);
    m_numbers = new QLabel(this);
    m_numbers->setTextFormat(Qt::PlainText);
    m_numbers->setForegroundRole(QPalette::PlaceholderText);
    m_text = new QLabel(this);
    m_text->setTextFormat(Qt::PlainText);
    m_text->setCursor(Qt::PointingHandCursor);
    m_text->setToolTip(tr("More About This Channel"));
    m_text->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_buttons = new QWidget(this);
    auto *row = new QHBoxLayout(m_buttons);
    row->setContentsMargins(0, 0, 0, 0);
    m_sub = new QPushButton(tr("Subscribe"));
    m_sub->setCheckable(true);
    row->addWidget(m_sub);
    m_bell = flatButton("notifications", {}, tr("Notify Me About This Channel"));
    m_bell->setCheckable(true);
    m_bell->hide();
    row->addWidget(m_bell);
    m_more = flatButton("overflow-menu", {}, tr("More"));
    if (m_more->icon().isNull())
        m_more->setText(u"⋮"_s);
    row->addWidget(m_more);
    connect(m_sub, &QPushButton::clicked, this, &ChannelHeader::subscribeClicked);
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { update(); });
    setCursor(Qt::ArrowCursor);
    arrange();
}

void ChannelHeader::setInfo(const ChannelInfo &c)
{
    m_info = c;
    arrange();
    update();
}

void ChannelHeader::setSubscribed(bool on)
{
    m_sub->setChecked(on);
    m_sub->setText(on ? tr("Subscribed") : tr("Subscribe"));
    m_bell->setVisible(on);
    arrange();
}

double ChannelHeader::opened() const
{
    const int room = parentWidget() ? parentWidget()->height() : 1000;
    return room < Metrics::px(width() < Metrics::px(520) ? 520 : 440) ? 0 : qBound(0.0, m_open.value, 1.0);
}

void ChannelHeader::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (parentWidget()) {
        parentWidget()->installEventFilter(this);
        QMetaObject::invokeMethod(this, [this] { fitHeight(); }, Qt::QueuedConnection); // may hide it again
    }
    arrange();
}

void ChannelHeader::fitHeight()
{
    if (parentWidget())
        setVisible(parentWidget()->height() > Metrics::px(150)); // below that, only its videos
}

bool ChannelHeader::eventFilter(QObject *o, QEvent *e)
{
    if (o == parentWidget() && e->type() == QEvent::Resize) {
        fitHeight();
        arrange();
    }
    return QWidget::eventFilter(o, e);
}

int ChannelHeader::bannerHeight() const
{
    return qBound(Metrics::px(64), int((width() - 8) / 6.06), Metrics::px(232)); // as YouTube cuts them
}

int ChannelHeader::pictureSize() const
{
    return width() < Metrics::px(520) ? Metrics::px(68) : Metrics::px(112);
}

int ChannelHeader::foldable() const
{
    return bannerHeight() + pictureSize() * 7 / 10 - Metrics::px(48);
}

void ChannelHeader::setCompact(bool on)
{
    if (m_compact == on)
        return;
    m_compact = on;
    m_open.target = on ? 0 : 1;
    if (FrameClock::speed() == 0) {
        m_open.snap(m_open.target);
        arrange();
        return;
    }
    FrameClock::self().run(this, [this](double dt) {
        const bool more = m_open.step(dt);
        arrange();
        update();
        return more;
    });
}

void ChannelHeader::words()
{
    const double open = opened();
    QFont f = font();
    f.setBold(true);
    f.setPointSizeF(font().pointSizeF() * (1.15 + (width() < Metrics::px(520) ? 0.35 : 0.75) * open));
    m_name->setFont(f);
    QStringList n;
    if (!m_info.handle.isEmpty())
        n << m_info.handle;
    if (!m_info.subscribers.isEmpty())
        n << m_info.subscribers;
    if (!m_info.videos.isEmpty())
        n << m_info.videos;
    m_numbers->setProperty("all", n.join(u" · "_s));
}

void ChannelHeader::arrange()
{
    words();
    const double open = opened();
    const bool narrow = width() < Metrics::px(520);
    const int banner = qRound(bannerHeight() * open), big = pictureSize(), small = Metrics::px(40);
    const int d = qRound(small + (big - small) * open);
    const int overlap = qRound(big * 0.30 * open);
    const int top = banner - overlap + qRound(6 * open) + 2;
    const int x = 12 + d + (open > 0.5 ? 16 : 10);
    const QSize b = m_buttons->sizeHint();
    const bool below = narrow && open > 0.4; // the buttons get a line of their own
    const int right = width() - 10 - (below ? 0 : b.width() + 10);
    int y = banner + qRound(8 * open) + 4;
    const auto put = [&](QLabel *l, const QString &full) {
        l->setText(l->fontMetrics().elidedText(full, Qt::ElideRight, qMax(20, right - x - (l == m_name && m_info.verified ? l->fontMetrics().height() : 0))));
        const int h = l->fontMetrics().height() + 2;
        l->setGeometry(x, y, qMin(l->fontMetrics().horizontalAdvance(l->text()) + 4, qMax(20, right - x)), h);
        y += h + 1;
    };
    put(m_name, m_info.name);
    put(m_numbers, m_numbers->property("all").toString());
    const QString line = QString(m_info.description).simplified().left(400);
    const bool text = !line.isEmpty() && open > 0.6 && !narrow;
    m_text->setVisible(text);
    if (text)
        put(m_text, m_info.link.isEmpty() ? line : m_info.link + (m_info.moreLinks.isEmpty() ? QString() : ' '_L1 + m_info.moreLinks) + u"  ·  "_s + line);
    const int bottom = qMax(top + d, y);
    if (below) {
        m_buttons->setGeometry(12, bottom + 6, qMin(b.width(), width() - 20), b.height());
        setFixedHeight(bottom + 6 + b.height() + 6);
    } else {
        m_buttons->setGeometry(width() - 10 - b.width(), banner + qRound(8 * open) + 4 + qMax(0, (qMin(d, y - banner) - b.height()) / 2), b.width(),
                               b.height());
        setFixedHeight(bottom + 6);
    }
}

void ChannelHeader::resizeEvent(QResizeEvent *)
{
    arrange();
}

void ChannelHeader::mouseReleaseEvent(QMouseEvent *e)
{
    const int d = qRound(Metrics::px(40) + (pictureSize() - Metrics::px(40)) * opened());
    const int banner = qRound(bannerHeight() * opened());
    const QRect picture(12, banner - qRound(pictureSize() * 0.30 * opened()) + qRound(6 * opened()) + 2, d, d);
    if (e->button() == Qt::LeftButton && picture.contains(e->position().toPoint())) {
        PictureFolder::open(this, m_info.avatar, m_info.name, {}, QRect(mapToGlobal(picture.topLeft()), picture.size()));
        return;
    }
    if (e->button() == Qt::LeftButton && m_text->isVisible() && m_text->geometry().adjusted(0, -m_numbers->height(), 0, 4).contains(e->position().toPoint()))
        Q_EMIT aboutWanted();
}

void ChannelHeader::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const double open = opened();
    const qreal dpr = devicePixelRatioF();
    const int banner = qRound(bannerHeight() * open);
    const QPixmap picture = m_info.avatar.isEmpty() ? QPixmap() : Thumbnails::self().raw(m_info.avatar);
    if (banner > 2) {
        const QRectF r(4, 0, width() - 8, banner);
        p.save();
        p.setOpacity(open);
        QPainterPath round;
        round.addRoundedRect(r, 14, 14);
        p.setClipPath(round);
        const QString address = m_info.banner(int(r.width() * dpr));
        const QPixmap pm = address.isEmpty() ? QPixmap() : Thumbnails::self().raw(address);
        if (!pm.isNull()) {
            const QSizeF full(r.width(), bannerHeight()), fit = QSizeF(pm.size()).scaled(full, Qt::KeepAspectRatioByExpanding);
            p.drawPixmap(QRectF(QPointF(r.center().x() - fit.width() / 2, r.center().y() - fit.height() / 2), fit), pm, QRectF(pm.rect()));
        } else { // the colors of its picture
            QColor c = palette().color(QPalette::Highlight);
            if (!picture.isNull())
                c = QColor(picture.toImage().scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixel(0, 0));
            QLinearGradient g(r.topLeft(), r.bottomRight());
            g.setColorAt(0, c.lighter(118));
            g.setColorAt(1, c.darker(150));
            p.setOpacity(open * (address.isEmpty() ? 0.75 : 0.30));
            p.fillRect(r, g);
        }
        p.restore();
    }
    const int big = pictureSize(), small = Metrics::px(40);
    const int d = qRound(small + (big - small) * open);
    const QPoint at(12, banner - qRound(big * 0.30 * open) + qRound(6 * open) + 2);
    const QRectF circle(at, QSizeF(d, d));
    if (open > 0.1) { // stands out from the banner
        p.setPen(Qt::NoPen);
        QColor ring = palette().color(QPalette::Window);
        ring.setAlphaF(0.85 * open);
        p.setBrush(ring);
        p.drawEllipse(circle.adjusted(-3, -3, 3, 3));
    }
    p.drawPixmap(at, Thumbnails::self().avatar(m_info.avatar, m_info.name, d, dpr));
    if (m_info.verified) {
        const int s = m_name->fontMetrics().height() * 6 / 10;
        const QRectF v(m_name->geometry().right() + 4, m_name->geometry().center().y() - s / 2.0 + 1, s, s);
        p.setPen(Qt::NoPen);
        QColor c = palette().color(QPalette::PlaceholderText);
        p.setBrush(c);
        p.drawEllipse(v);
        p.setPen(QPen(palette().color(QPalette::Window), qMax(1.4, s / 9.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(
            QPolygonF {v.topLeft() + QPointF(s * 0.28, s * 0.52), v.topLeft() + QPointF(s * 0.44, s * 0.68), v.topLeft() + QPointF(s * 0.73, s * 0.34)});
    }
}

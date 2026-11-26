// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "player/PicturePanel.h"

#include "media/VideoSurface.h"
#include "theme/Glyphs.h"
#include "widgets/FlatButton.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <cmath>
using namespace Qt::StringLiterals;

PicturePanel::PicturePanel(VideoSurface *video, QWidget *overlay)
    : QWidget(overlay)
    , m_video(video)
{
    // It lies over a picture: light words on a shade in any theme.
    QPalette p = palette();
    for (auto role : {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
        p.setColor(role, QColor(255, 255, 255, 235));
    setPalette(p);
    setCursor(Qt::ArrowCursor);
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(14, 8, 10, 10);
    col->setSpacing(4);
    auto *head = new QHBoxLayout;
    auto *title = new QLabel(tr("Picture"));
    QFont f = font();
    f.setBold(true);
    title->setFont(f);
    head->addWidget(title, 1);
    auto *reset = flatButton(nullptr, tr("Reset"));
    auto *shut = flatButton("window-close", {}, tr("Close (Z)"));
    head->addWidget(reset);
    head->addWidget(shut);
    col->addLayout(head);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(2);
    col->addLayout(grid);
    const struct
    {
        const char *name;
        QString text;
        int from, to;
    } rows[] = {{"zoom", tr("Zoom"), 0, 300},
                {"x", tr("Left–right"), -100, 100},
                {"y", tr("Up–down"), -100, 100},
                {"contrast", tr("Contrast"), -100, 100},
                {"brightness", tr("Brightness"), -100, 100},
                {"saturation", tr("Color"), -100, 100},
                {"gamma", tr("Gamma"), -100, 100},
                {"hue", tr("Hue"), -100, 100}};
    int n = 0;
    for (const auto &r : rows) {
        auto *s = new QSlider(Qt::Horizontal);
        s->setObjectName(QString::fromLatin1(r.name));
        s->setRange(r.from, r.to);
        s->setMinimumWidth(130);
        s->setFocusPolicy(Qt::NoFocus);
        auto *v = new QLabel;
        v->setMinimumWidth(fontMetrics().horizontalAdvance(u"-100%"_s));
        v->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(new QLabel(r.text), n, 0);
        grid->addWidget(s, n, 1);
        grid->addWidget(v, n++, 2);
        m_sliders << s;
        m_values << v;
        connect(s, &QSlider::valueChanged, this, &PicturePanel::change);
    }
    auto *hint = new QLabel(tr("Ctrl + wheel zooms, dragging moves."));
    QFont small = font();
    small.setPointSizeF(small.pointSizeF() * 0.85);
    hint->setFont(small);
    col->addWidget(hint);
    connect(reset, &QToolButton::clicked, this, [this] { m_video->setLook({}); });
    connect(shut, &QToolButton::clicked, this, &QWidget::hide);
    connect(m_video, &VideoSurface::lookChanged, this, &PicturePanel::sync);
    hide();
}

QSlider *PicturePanel::slider(const QString &name) const
{
    return findChild<QSlider *>(name);
}

void PicturePanel::open()
{
    adjustSize();
    const QWidget *o = parentWidget();
    resize(size().boundedTo(o->size() - QSize(12, 12)));
    move(qMax(6, o->width() - width() - 14), qMax(6, qMin(54, o->height() - height() - 70)));
    sync();
    show();
    raise();
}

void PicturePanel::sync()
{
    m_syncing = true;
    const VideoSurface::Look l = m_video->look();
    const double most = qMax(0.0001, VideoSurface::mostPan(l.zoom));
    const int values[]
        = {qRound(l.zoom * 100), qRound(l.panX / most * 100), qRound(l.panY / most * 100), l.contrast, l.brightness, l.saturation, l.gamma, l.hue};
    for (int i = 0; i < m_sliders.size(); ++i) {
        m_sliders[i]->setValue(values[i]);
        m_values[i]->setText(i == 0 ? u"%1%"_s.arg(qRound(std::exp2(l.zoom) * 100)) : QString::number(m_sliders[i]->value()));
    }
    for (int i : {1, 2})
        m_sliders[i]->setEnabled(l.zoom > 0.001);
    m_syncing = false;
}

void PicturePanel::change()
{
    if (m_syncing)
        return;
    VideoSurface::Look l;
    l.zoom = m_sliders[0]->value() / 100.0;
    const double most = VideoSurface::mostPan(l.zoom);
    l.panX = m_sliders[1]->value() / 100.0 * most;
    l.panY = m_sliders[2]->value() / 100.0 * most;
    l.contrast = m_sliders[3]->value();
    l.brightness = m_sliders[4]->value();
    l.saturation = m_sliders[5]->value();
    l.gamma = m_sliders[6]->value();
    l.hue = m_sliders[7]->value();
    m_video->setLook(l);
}

void PicturePanel::mousePressEvent(QMouseEvent *e)
{
    m_from = e->position().toPoint();
    e->accept();
}

void PicturePanel::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton))
        return;
    const QPoint to = pos() + e->position().toPoint() - m_from;
    move(qBound(0, to.x(), qMax(0, parentWidget()->width() - width())), qBound(0, to.y(), qMax(0, parentWidget()->height() - height())));
}

void PicturePanel::wheelEvent(QWheelEvent *e)
{
    e->accept();
}

void PicturePanel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(255, 255, 255, 40));
    p.setBrush(QColor(16, 16, 18, 215));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
}

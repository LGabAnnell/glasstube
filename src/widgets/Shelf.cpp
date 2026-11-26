// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Shelf.h"

#include "pages/Pages.h"
#include "theme/Glyphs.h"
#include "widgets/Common.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

Shelf::Shelf(const QString &title, VideoView::Layout layout, QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(8, 8, 4, 0);
    auto *h = heading(title, 1.1);
    h->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(h, 1);
    m_more = flatButton(nullptr, {});
    m_more->hide();
    row->addWidget(m_more);
    m_left = flatButton("go-previous", {}, tr("Back"));
    m_right = flatButton("go-next", {}, tr("More"));
    for (auto *b : {m_left, m_right})
        row->addWidget(b);
    col->addLayout(row);
    m_view = new VideoView(layout);
    m_model = new VideoModel(m_view);
    m_view->setModel(m_model);
    m_view->setShelf(true);
    col->addWidget(m_view);
    connect(m_left, &QToolButton::clicked, this, [this] { m_view->slide(-1); });
    connect(m_right, &QToolButton::clicked, this, [this] { m_view->slide(1); });
    auto *bar = m_view->horizontalScrollBar();
    const auto look = [this, bar] {
        arrows();
        if (bar->maximum() > 0 && bar->maximum() - bar->value() < m_view->width() * 2)
            Q_EMIT nearEnd();
    };
    connect(bar, &QScrollBar::valueChanged, this, look);
    connect(bar, &QScrollBar::rangeChanged, this, look);
}

void Shelf::setVideos(const QList<Video> &v)
{
    m_model->setVideos(v);
    arrows();
}

void Shelf::append(const QList<Video> &v)
{
    m_model->append(v);
    arrows();
}

QToolButton *Shelf::more(const QString &text)
{
    m_more->setText(text);
    m_more->show();
    return m_more;
}

void Shelf::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    arrows();
}

void Shelf::arrows()
{
    auto *bar = m_view->horizontalScrollBar();
    m_left->setEnabled(bar->value() > 0);
    m_right->setEnabled(bar->value() < bar->maximum());
    m_left->setVisible(bar->maximum() > 0);
    m_right->setVisible(bar->maximum() > 0);
}

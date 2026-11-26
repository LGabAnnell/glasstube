// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Common.h"

#include "theme/Glyphs.h"
#include "widgets/VideoCards.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

ChipBar::ChipBar(const QStringList &names, QWidget *parent)
    : QWidget(parent)
{
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setFocusPolicy(Qt::NoFocus);
    lay->addWidget(m_area);
    setNames(names);
}

void ChipBar::setNames(const QStringList &names)
{
    auto *box = new QWidget;
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(0, 2, 0, 2);
    auto *group = new QButtonGroup(box);
    m_current = names.value(0);
    for (const QString &n : names) {
        auto *b = new QToolButton;
        b->setText(QString(n).replace(QLatin1Char('&'), QLatin1String("&&")));
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setChecked(n == m_current);
        group->addButton(b);
        row->addWidget(b);
        connect(b, &QToolButton::clicked, this, [this, n, b] {
            m_area->ensureWidgetVisible(b);
            if (m_current == n)
                return;
            m_current = n;
            Q_EMIT picked(n);
        });
    }
    row->addStretch();
    m_area->setWidget(box);
    box->setAutoFillBackground(false);
    setFixedHeight(box->sizeHint().height() + 2);
}

void ChipBar::pick(const QString &name)
{
    const auto all = findChildren<QToolButton *>();
    for (auto *b : all)
        if (QString(b->text()).replace(QLatin1String("&&"), QLatin1String("&")) == name) {
            b->setChecked(true);
            m_current = name;
        }
}

void ChipBar::wheelEvent(QWheelEvent *e)
{
    auto *bar = m_area->horizontalScrollBar();
    if (bar->maximum() == 0) {
        e->ignore();
        return;
    }
    bar->setValue(bar->value() - (e->angleDelta().y() + e->angleDelta().x()) / 2);
}

EmptyState::EmptyState(const QString &icon, const QString &title, const QString &hint, QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->addStretch();
    col->addWidget(m_icon = new QLabel);
    col->addWidget(m_title = new QLabel);
    col->addWidget(m_hint = new QLabel);
    QFont f = m_title->font();
    f.setPointSizeF(f.pointSizeF() * 1.2);
    f.setBold(true);
    m_title->setFont(f);
    for (QLabel *l : {m_icon, m_title, m_hint})
        l->setAlignment(Qt::AlignCenter);
    m_title->setWordWrap(true);
    m_hint->setWordWrap(true);
    m_hint->setForegroundRole(QPalette::PlaceholderText);
    m_button = new QPushButton;
    m_button->hide();
    connect(m_button, &QPushButton::clicked, this, [this] {
        if (const auto f = m_action)
            f();
    });
    col->addSpacing(8);
    col->addWidget(m_button, 0, Qt::AlignHCenter);
    col->addStretch();
    set(icon, title, hint);
}

void EmptyState::set(const QString &icon, const QString &title, const QString &hint)
{
    m_icon->setPixmap(QIcon::fromTheme(icon).pixmap(48, 48, QIcon::Disabled));
    m_title->setText(title);
    m_hint->setText(hint);
}

void EmptyState::setAction(const QString &text, std::function<void()> f)
{
    m_button->setText(text);
    m_button->setVisible(!text.isEmpty());
    m_action = std::move(f);
}

Toast::Toast(QWidget *window)
    : QWidget(window)
{
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(16, 8, 8, 8);
    m_text = new QLabel;
    row->addWidget(m_text);
    m_undo = new QToolButton;
    m_undo->setAutoRaise(true);
    m_undo->setText(tr("Undo"));
    row->addWidget(m_undo);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &QWidget::hide);
    connect(m_undo, &QToolButton::clicked, this, [this] {
        hide();
        if (const auto f = std::exchange(m_action, {}))
            f();
    });
    hide();
}

void Toast::show(const QString &text, const std::function<void()> &undo)
{
    m_text->setText(text);
    m_action = undo;
    m_undo->setVisible(bool(undo));
    settle();
    raise();
    QWidget::show();
    m_timer->start(undo ? 5000 : 2500);
}

void Toast::settle()
{
    m_text->setWordWrap(false);
    const int room = parentWidget()->width() - 40;
    if (m_text->sizeHint().width() + 130 > room)
        m_text->setWordWrap(true);
    m_text->setMaximumWidth(qMax(120, room - 110));
    adjustSize();
    move(20, parentWidget()->height() - height() - 20);
}

void Toast::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = palette().color(QPalette::ToolTipBase);
    c.setAlpha(245);
    QColor edge = palette().color(QPalette::Highlight);
    edge.setAlpha(120);
    p.setPen(edge);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
}

QToolButton *flatButton(const char *icon, const QString &text, const QString &tip)
{
    auto *b = new QToolButton;
    b->setAutoRaise(true);
    if (icon)
        b->setIcon(Glyphs::theme(icon));
    if (!text.isEmpty()) {
        b->setText(text);
        b->setToolButtonStyle(icon ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonTextOnly);
    }
    b->setToolTip(tip);
    return b;
}

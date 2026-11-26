// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/EmptyState.h"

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

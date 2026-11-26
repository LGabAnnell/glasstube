// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "theme/FrameClock.h"
#include "theme/Spring.h"

#include <QListWidget>
#include <QPainter>
#include <QStyledItemDelegate>

/// The sidebar's list: one highlight that glides to what is chosen.
class SideList : public QListWidget
{
public:
    explicit SideList(QWidget *parent = nullptr)
        : QListWidget(parent)
    {
        class Plain : public QStyledItemDelegate // we paint the selection
        {
        public:
            using QStyledItemDelegate::QStyledItemDelegate;
            void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override
            {
                QStyleOptionViewItem c = o;
                c.state &= ~(QStyle::State_Selected | QStyle::State_HasFocus);
                QStyledItemDelegate::paint(p, c, i);
            }
        };
        setItemDelegate(new Plain(this));
        connect(this, &QListWidget::currentItemChanged, this, [this] { follow(); });
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        if (m_alpha.value > 0.01 && m_h > 0) {
            QPainter p(viewport());
            p.setRenderHint(QPainter::Antialiasing);
            QColor c = palette().color(QPalette::Highlight);
            c.setAlphaF(float(0.38 * m_alpha.value));
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            const double stretch = qMin(8.0, qAbs(m_y.velocity) * 0.012);
            p.drawRoundedRect(QRectF(1, m_y.value + 1 - stretch / 2, viewport()->width() - 2, m_h - 2 + stretch), 8, 8);
        }
        QListWidget::paintEvent(e);
    }
    void resizeEvent(QResizeEvent *e) override
    {
        QListWidget::resizeEvent(e);
        follow();
    }

public:
    void follow()
    {
        if (QListWidgetItem *i = currentItem()) {
            const QRect r = visualItemRect(i);
            if (m_alpha.value < 0.05)
                m_y.snap(r.top());
            m_y.target = r.top();
            m_h = r.height();
        }
        m_alpha.target = currentItem() ? 1 : 0;
        FrameClock::self().run(this, [this](double dt) {
            const bool a = m_y.step(dt), b = m_alpha.step(dt);
            viewport()->update();
            return a || b;
        });
    }

private:
    Spring m_y {0, 340, 28}, m_alpha {0, 300, 34};
    int m_h = 0;
};

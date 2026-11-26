// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QLayout>

/// Puts widgets in rows and starts a new row when one is full.
class FlowLayout : public QLayout
{
public:
    explicit FlowLayout(QWidget *parent = nullptr, int spacing = 6, Qt::Alignment align = Qt::AlignLeft);
    ~FlowLayout() override;
    void addItem(QLayoutItem *i) override { m_items << i; }
    int count() const override { return int(m_items.size()); }
    QLayoutItem *itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem *takeAt(int i) override { return i >= 0 && i < m_items.size() ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return arrange({0, 0, w, 0}, true); }
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect &r) override;

private:
    int arrange(const QRect &r, bool dry) const;
    QList<QLayoutItem *> m_items;
    Qt::Alignment m_align;
};

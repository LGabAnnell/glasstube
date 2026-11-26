// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "services/ChannelInfo.h"
#include "theme/Spring.h"

#include <QWidget>
class QLabel;
class QPushButton;
class QToolButton;

/// The top of a channel: banner, picture, name and numbers. Folds up while one scrolls down.
class ChannelHeader : public QWidget
{
    Q_OBJECT
public:
    explicit ChannelHeader(QWidget *parent = nullptr);
    void setInfo(const ChannelInfo &c);
    const ChannelInfo &info() const { return m_info; }
    void setCompact(bool on);
    bool compact() const { return m_compact; }
    /// How much lower it gets when it folds.
    int foldable() const;
    void setSubscribed(bool on);
    QToolButton *bell() const { return m_bell; }
    QToolButton *more() const { return m_more; }
    QPushButton *subscribe() const { return m_sub; }

Q_SIGNALS:
    void subscribeClicked(bool on);
    void aboutWanted();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    double opened() const; // 0 folded, 1 open; folded where there is little height
    int bannerHeight() const;
    int pictureSize() const;
    void arrange();
    void fitHeight();
    void words();
    ChannelInfo m_info;
    bool m_compact = false;
    Spring m_open {1, 260, 30};
    QLabel *m_name, *m_numbers, *m_text;
    QPushButton *m_sub;
    QToolButton *m_bell, *m_more;
    QWidget *m_buttons;
};

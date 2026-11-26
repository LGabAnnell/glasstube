// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "theme/Metrics.h"
#include "theme/Spring.h"

#include <QWidget>

/// Sidebar and content. The sidebar is full, icons only, hidden, or a drawer over the content.
class Shell : public QWidget
{
    Q_OBJECT
public:
    enum Side { Hidden, Icons, Full, Drawer };
    Shell(QWidget *sidebar, QWidget *content, QWidget *parent = nullptr);
    Metrics::Class size() const { return m_class; }
    Side side() const { return m_side; }
    /// What the person wants at this size, or what suits it. `force` hides it (theater, full screen).
    void toggle();
    void closeDrawer();
    void setForcedHidden(bool on);
    bool sidebarShown() const { return m_side == Full || m_side == Icons; }
    bool drawerOpen() const { return m_side == Drawer; }

Q_SIGNALS:
    void sizeClassChanged(Metrics::Class c);
    void sideChanged(Shell::Side s); // labels hide in Icons

protected:
    void resizeEvent(QResizeEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    Side wanted() const;
    void apply(bool animate);
    void place();
    QWidget *m_sidebar, *m_content, *m_scrim;
    Metrics::Class m_class = Metrics::Wide;
    Side m_side = Full;
    bool m_forced = false, m_first = true;
    Spring m_width {200, 420, 40}, m_drawer {0, 420, 40};
};

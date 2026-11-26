// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "app/Shell.h"

#include "theme/FrameClock.h"

#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
using namespace Qt::StringLiterals;

static QSettings settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
}

/// Dims the content behind the drawer.
class Scrim : public QWidget
{
public:
    using QWidget::QWidget;
    double amount = 0;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(0, 0, 0, int(120 * amount)));
    }
};

Shell::Shell(QWidget *sidebar, QWidget *content, QWidget *parent)
    : QWidget(parent)
    , m_sidebar(sidebar)
    , m_content(content)
{
    content->setParent(this);
    m_scrim = new Scrim(this);
    m_scrim->hide();
    m_scrim->installEventFilter(this);
    sidebar->setParent(this);
    sidebar->raise();
}

Shell::Side Shell::wanted() const
{
    if (m_forced)
        return Hidden;
    if (m_class <= Metrics::Compact)
        return Hidden; // there it is a drawer, opened when needed
    const Side usual = m_class == Metrics::Medium ? Icons : Full;
    return Side(settings().value(u"sidebar/"_s + QLatin1String(Metrics::name(m_class)), int(usual)).toInt());
}

void Shell::toggle()
{
    if (m_class <= Metrics::Compact) {
        m_side = m_side == Drawer ? Hidden : Drawer;
        apply(true);
        return;
    }
    const Side next = wanted() == Full ? Icons : wanted() == Icons ? Hidden : Full;
    settings().setValue(u"sidebar/"_s + QLatin1String(Metrics::name(m_class)), int(next));
    m_side = wanted();
    apply(true);
}

void Shell::closeDrawer()
{
    if (m_side == Drawer) {
        m_side = Hidden;
        apply(true);
    }
}

void Shell::setForcedHidden(bool on)
{
    if (on == m_forced)
        return;
    m_forced = on;
    m_side = wanted();
    apply(!on);
}

void Shell::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    const auto c = Metrics::classify(width(), m_class);
    const bool changed = c != m_class || m_first;
    m_class = c;
    if (changed) {
        m_side = wanted();
        apply(!m_first);
        m_first = false;
        Q_EMIT sizeClassChanged(c);
    }
    place();
}

void Shell::apply(bool animate)
{
    const int full = Metrics::px(196), icons = Metrics::px(54);
    m_width.target = m_side == Full ? full : m_side == Icons ? icons : 0;
    m_drawer.target = m_side == Drawer ? 1 : 0;
    Q_EMIT sideChanged(m_side);
    if (!animate) {
        m_width.snap(m_width.target);
        m_drawer.snap(m_drawer.target);
        place();
        return;
    }
    FrameClock::self().run(this, [this](double dt) {
        const bool a = m_width.step(dt), b = m_drawer.step(dt);
        place();
        return a || b;
    });
}

void Shell::place()
{
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const bool drawer = m_side == Drawer || m_drawer.value > 0.004;
    const int w = int(m_width.value + 0.5);
    m_content->setGeometry(rtl ? 0 : w, 0, width() - w, height());
    auto *scrim = static_cast<Scrim *>(m_scrim);
    scrim->amount = qBound(0.0, m_drawer.value, 1.0);
    scrim->setGeometry(rect());
    scrim->setVisible(drawer);
    if (drawer) {
        const int dw = qMin(Metrics::px(236), width() * 4 / 5), x = int((m_drawer.value - 1) * dw);
        m_sidebar->setGeometry(rtl ? width() - dw - x : x, 0, dw, height());
        scrim->raise();
        m_sidebar->raise();
        scrim->update();
    } else {
        // Keeps its own width while sliding, so nothing inside is squeezed.
        const int own = qMax(w, Metrics::px(54));
        m_sidebar->setGeometry(rtl ? width() - w : w - own, 0, own, height());
    }
    m_sidebar->setVisible(drawer || w > 0);
}

bool Shell::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_scrim && e->type() == QEvent::MouseButtonPress) {
        closeDrawer();
        return true;
    }
    return QWidget::eventFilter(o, e);
}

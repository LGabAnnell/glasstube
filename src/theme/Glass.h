// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QObject>
#include <QWidget>

/// Makes a top-level window translucent and asks KWin to blur behind it.
/// With a translucent Kvantum theme the style paints the window itself, so Glass
/// only requests the blur; with any other style Glass also paints the window.
class Glass : public QObject
{
    Q_OBJECT
public:
    /// Must be called before the window is first shown.
    static Glass *install(QWidget *window, bool enabled = true);
    static Glass *of(const QWidget *w);

    bool active() const { return m_active; }
    bool stylePaintsWindow() const { return m_stylePaints; }

    /// 0 = solid, 100 = only what the style paints.
    int amount() const { return m_amount; }
    void setAmount(int percent);

    /// Fill for a content layer over the window background (alpha already applied).
    QColor layer(const QPalette &p, QPalette::ColorRole role, qreal density) const;

Q_SIGNALS:
    void changed();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    explicit Glass(QWidget *window);
    void requestBlur();

    QWidget *m_window;
    bool m_active = false;
    bool m_stylePaints = false;
    int m_amount = 50;
};

/// A plain container that paints one translucent layer of a palette role.
class GlassPane : public QWidget
{
    Q_OBJECT
public:
    GlassPane(QPalette::ColorRole role, qreal density, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPalette::ColorRole m_role;
    qreal m_density;
};

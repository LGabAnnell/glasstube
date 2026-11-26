// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "theme/Spring.h"

#include <QHash>
#include <QObject>
class QScrollBar;

/// Wheel steps become one continuous glide, in every list and page.
class SmoothScroll : public QObject
{
    Q_OBJECT
public:
    static void install();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    using QObject::QObject;
    struct Glide
    {
        Spring s {0, 170, 26};
    };
    QHash<QScrollBar *, Glide> m_glides;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/SeeThrough.h"

#include <QAbstractScrollArea>
#include <QWidget>

void seeThrough(QAbstractScrollArea *v)
{
    v->setFrameShape(QFrame::NoFrame);
    v->viewport()->setAutoFillBackground(false);
    QPalette p = v->palette();
    p.setColor(QPalette::Base, Qt::transparent);
    v->setPalette(p);
}

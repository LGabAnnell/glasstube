// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/ShortsPage.h"

#include "pages/Page.h"
#include "shorts/ShortsView.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

ShortsPage::ShortsPage(bool feed)
    : Page({})
{
    layout()->setContentsMargins(0, 0, 0, 0);
    auto *v = new ShortsView;
    body()->addWidget(v, 1);
    connect(v, &ShortsView::openVideo, this, &Page::openVideo);
    connect(v, &ShortsView::openSection, this, &Page::openSection);
    const auto given = ShortsView::take();
    if (!feed && !given.first.isEmpty())
        v->setList(given.first, given.second);
    else
        v->loadFeed();
}

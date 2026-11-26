// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/library/QueuePage.h"

#include "cards/VideoView.h"
#include "pages/Page.h"
#include "pages/sample/ChannelView.h"
#include "watch/QueuePanel.h"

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

QueuePage::QueuePage()
    : Page(tr("Queue"))
{
    auto *q = new QueuePanel;
    body()->addWidget(q, 1);
    connect(q, &QueuePanel::openVideo, this, &Page::openVideo);
    setFocusProxy(q->view());
}

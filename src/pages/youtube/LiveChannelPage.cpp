// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/LiveChannelPage.h"

#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/ChannelFeed.h"
#include "pages/youtube/FeedView.h"

#include <QActionGroup>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

LiveChannelPage::LiveChannelPage(const QString &id, const QString &name)
    : Page({})
{
    auto *v = new ChannelFeed(this);
    body()->addWidget(v, 1);
    v->show(id, name);
}

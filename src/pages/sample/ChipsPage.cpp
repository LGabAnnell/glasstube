// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/sample/ChipsPage.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "pages/Page.h"
#include "shorts/ShortsView.h"
#include "watch/QueuePanel.h"
#include "widgets/ChipBar.h"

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

ChipsPage::ChipsPage(const QString &title, const QStringList &chips, int layout, const QString &key)
    : Page(title)
{
    auto *bar = new ChipBar(chips);
    bar->setVisible(chips.size() > 1);
    body()->addWidget(bar);
    auto *v = grid(layout);
    const auto fill = [v, key](const QString &chip) {
        auto videos = Sample::section(key + chip, 72);
        if (chip == QObject::tr("Live"))
            for (Video &x : videos) {
                x.live = true;
                x.seconds = 0;
                x.age.clear();
                x.views = QObject::tr("%1 watching").arg(x.title.size() * 37);
            }
        else if (chip == QObject::tr("Watched"))
            videos.removeIf([](const Video &x) { return x.watched <= 0; });
        v->videoModel()->setVideos(videos);
        v->scrollToTop();
    };
    fill(chips.value(0));
    connect(bar, &ChipBar::picked, this, fill);
}

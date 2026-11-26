// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "pages/youtube/LiveSearchPage.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "folders/PlaylistFolder.h"
#include "library/Library.h"
#include "pages/ChannelVideos.h"
#include "pages/Page.h"
#include "pages/youtube/FeedView.h"
#include "pages/youtube/LiveHomePage.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "widgets/FlowLayout.h"
#include "youtube/Engine.h"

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

LiveSearchPage::LiveSearchPage(const QString &query)
    : Page(tr("Results for “%1”").arg(query))
{
    // Bits from SearchOptions in SmartTube's MediaServiceCore.
    auto *filters = new QWidget;
    auto *row = new FlowLayout(filters, 4);
    const auto combo = [&](std::initializer_list<std::pair<QString, int>> items) {
        auto *c = new QComboBox;
        for (const auto &[text, bit] : items)
            c->addItem(text, bit);
        row->addWidget(c);
        m_filters << c;
    };
    combo({{tr("Everything"), 0}, {tr("Videos"), 1 << 8}, {tr("Channels"), 1 << 9}, {tr("Playlists"), 1 << 10}, {tr("Movies"), 1 << 11}});
    combo({{tr("Any date"), 0}, {tr("Last hour"), 1}, {tr("Today"), 2}, {tr("This week"), 4}, {tr("This month"), 8}, {tr("This year"), 16}});
    combo({{tr("Any length"), 0}, {tr("Under 4 minutes"), 32}, {tr("4–20 minutes"), 64}, {tr("Over 20 minutes"), 128}});
    combo({{tr("Any feature"), 0}, {tr("Live"), 1 << 12}, {u"4K"_s, 1 << 13}, {u"HDR"_s, 1 << 14}});
    combo({{tr("Relevance"), 0}, {tr("Upload date"), 1 << 16}, {tr("View count"), 1 << 17}, {tr("Rating"), 1 << 18}});
    body()->addWidget(filters);
    m_feed = new FeedView(this, VideoView::Compact, FeedView::Flat);
    m_feed->emptyTitle = tr("Nothing found");
    m_feed->emptyHint = tr("Try other words or wider filters.");
    body()->addWidget(m_feed, 1);
    const auto go = [this, query] {
        int options = 0;
        for (auto *c : std::as_const(m_filters))
            options |= c->currentData().toInt();
        m_feed->load(u"search"_s, {{u"query"_s, query}, {u"options"_s, options}});
        if (options == 0)
            playlists(query);
    };
    for (auto *c : std::as_const(m_filters))
        connect(c, &QComboBox::currentIndexChanged, this, go);
    go();
}

void LiveSearchPage::playlists(const QString &query)
{
    const int round = ++m_round;
    Engine::self().groups(
        u"search"_s, {{u"query"_s, query}, {u"options"_s, 1 << 10}}, this,
        [this, round](const QList<FeedGroup> &groups) {
            if (round != m_round || !m_lists.isEmpty())
                return;
            for (const FeedGroup &g : groups)
                for (const Video &v : g.items)
                    if (v.kind == Video::List && !v.listId.isEmpty() && m_lists.size() < 12)
                        m_lists << v;
            mixIn();
        },
        [](const QString &) { });
    m_lists.clear();
    m_feed->onGroups = [this](const QList<FeedGroup> &) { mixIn(); };
}

void LiveSearchPage::mixIn()
{
    VideoView *view = m_feed->findChild<VideoView *>();
    auto *model = view ? qobject_cast<VideoModel *>(view->model()) : nullptr;
    if (m_lists.isEmpty() || !model || model->rowCount() < 4)
        return;
    QSet<QString> have;
    for (const Video &v : model->videos())
        if (v.kind == Video::List)
            have.insert(v.listId);
    int row = 2, added = int(std::count_if(model->videos().begin(), model->videos().begin() + qMin<qsizetype>(14, model->videos().size()), [](const Video &v) {
                     return v.kind == Video::List;
                 }));
    for (const Video &v : std::exchange(m_lists, {})) {
        if (added >= 4 || row > model->rowCount())
            break;
        if (have.contains(v.listId))
            continue;
        model->insert(row, {v});
        ++added;
        row += 4;
    }
    m_feed->onGroups = nullptr;
}

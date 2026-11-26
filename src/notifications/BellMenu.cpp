// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notifications/BellMenu.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "theme/Metrics.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"
#include "youtube/Engine.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QScreen>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>
using namespace Qt::StringLiterals;

BellMenu::BellMenu(QWidget *window)
    : QMenu(window)
{
    m_box = new QWidget;
    auto *col = new QVBoxLayout(m_box);
    col->setContentsMargins(8, 6, 8, 8);
    col->setSpacing(4);
    auto *head = new QHBoxLayout;
    auto *title = new QLabel(tr("Notifications"));
    QFont f = title->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.1);
    title->setFont(f);
    head->addWidget(title);
    head->addStretch();
    auto *again = flatButton("view-refresh", {}, tr("Look again"));
    auto *set = flatButton("configure", {}, tr("Notification settings"));
    auto *shut = flatButton("window-close", {}, tr("Close (Esc)"));
    for (auto *b : {again, set, shut})
        head->addWidget(b);
    col->addLayout(head);
    m_busy = new QProgressBar;
    m_busy->setRange(0, 0);
    m_busy->setTextVisible(false);
    m_busy->setFixedHeight(4);
    QSizePolicy keep = m_busy->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    m_busy->setSizePolicy(keep);
    m_busy->hide();
    col->addWidget(m_busy);
    m_stack = new QStackedWidget;
    m_model = new VideoModel(this);
    m_view = new VideoView(VideoView::Compact);
    m_view->setProperty("noMenu", true); // it is a menu already
    m_view->setProperty("noPreview", true); // a video needs a window of its own kind
    m_view->setModel(m_model);
    m_stack->addWidget(m_view);
    m_state = new EmptyState(u"notifications"_s, {}, {});
    m_stack->addWidget(m_state);
    col->addWidget(m_stack, 1);
    auto *a = new QWidgetAction(this);
    a->setDefaultWidget(m_box);
    addAction(a);
    connect(again, &QToolButton::clicked, this, [this] {
        m_at = 0;
        load();
    });
    connect(shut, &QToolButton::clicked, this, &QMenu::close);
    connect(set, &QToolButton::clicked, this, [this] {
        close();
        Q_EMIT openSection(u"Settings"_s);
    });
    connect(m_view, &VideoView::openVideo, this, [this](const Video &v, bool newTab) {
        if (!newTab)
            close();
        Q_EMIT openVideo(v, newTab);
    });
    connect(
        m_view, &VideoView::openSection, this,
        [this](const QString &s) {
            close();
            Q_EMIT openSection(s);
        },
        Qt::QueuedConnection);
    connect(&Engine::self(), &Engine::accountsChanged, this, [this] {
        m_at = 0;
        m_model->setVideos({});
        if (isVisible())
            load();
    });
}

void BellMenu::drop(QWidget *under, int most)
{
    const QWidget *w = parentWidget();
    const int width = qMin(Metrics::px(430), w->width() - 24);
    const int height = qBound(Metrics::px(160), most, Metrics::px(620));
    m_box->setFixedSize(width, height);
    load();
    QPoint at = under ? under->mapToGlobal(QPoint(under->width(), under->height())) : w->mapToGlobal(QPoint(w->width() - 12, 80));
    at.rx() -= sizeHint().width();
    at.setX(qMax(at.x(), w->mapToGlobal(QPoint(8, 0)).x()));
    popup(at);
    m_view->setFocus();
}

void BellMenu::show(int which)
{
    m_stack->setCurrentIndex(which);
}

void BellMenu::load()
{
    if (!Engine::live()) { // made-up content
        if (m_model->rowCount() == 0)
            m_model->setVideos(Sample::section(u"bell"_s, 12));
        show(0);
        return;
    }
    if (m_loading)
        return;
    auto &e = Engine::self();
    if (e.known() && !e.signedIn()) {
        m_state->set(u"user-identity"_s, tr("Sign in to see your notifications"), {});
        m_state->setAction(tr("Sign in…"), [this] {
            close();
            Q_EMIT signInWanted();
        });
        show(1);
        return;
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (m_model->rowCount() && now - m_at < 120) {
        show(0);
        return;
    }
    if (m_model->rowCount() == 0) {
        m_state->set(u"notifications"_s, tr("Looking for what is new…"), {});
        m_state->setAction({}, {});
        show(1);
    }
    if (!e.known()) { // accounts are still being read; it asks again then
        m_busy->show();
        return;
    }
    m_loading = true;
    m_busy->show();
    auto list = std::make_shared<QList<Video>>();
    e.groups(
        u"section"_s, {{u"name"_s, u"notifications"_s}}, this,
        [list](const QList<FeedGroup> &groups) {
            for (const FeedGroup &g : groups)
                *list += g.items;
        },
        [this, list, now](const QString &error) {
            m_loading = false;
            m_busy->hide();
            const bool failed = !error.isEmpty() && error != "Nothing here."_L1;
            if (!failed) {
                m_at = now;
                m_model->setVideos(*list);
            }
            if (m_model->rowCount()) {
                show(0);
                return;
            }
            m_state->set(failed ? u"dialog-warning"_s : u"notifications"_s, failed ? tr("Could not load this") : tr("No notifications"),
                         failed ? error : QString());
            m_state->setAction(failed ? tr("Try again") : QString(), [this] { load(); });
            show(1);
        });
}

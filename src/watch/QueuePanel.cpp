// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/QueuePanel.h"

#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "library/Library.h"
#include "model/Duration.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

QueuePanel::QueuePanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 6, 0, 0);
    auto *head = new QHBoxLayout;
    head->setContentsMargins(8, 0, 4, 0);
    m_count = new QLabel;
    m_count->setWordWrap(true);
    m_count->setMinimumWidth(60);
    head->addWidget(m_count, 1);
    m_shuffle = flatButton("media-playlist-shuffle", {}, tr("Shuffle what is left"));
    m_save = flatButton("document-save", {}, tr("Save as playlist…"));
    m_clear = flatButton("edit-clear-all", {}, tr("Clear queue"));
    for (auto *b : {m_shuffle, m_save, m_clear})
        head->addWidget(b);
    col->addLayout(head);
    m_model = new VideoModel(this);
    m_model->setRemovable(true);
    m_model->setReorderable(true);
    m_view = new VideoView(VideoView::Compact);
    m_view->setModel(m_model);
    m_stack = new QStackedWidget;
    m_stack->addWidget(m_view);
    m_stack->addWidget(new EmptyState(u"media-playlist-append"_s, tr("The queue is empty"), tr("Right-click any video and choose “Add to queue”.")));
    col->addWidget(m_stack, 1);

    auto &lib = Library::self();
    connect(m_view, &VideoView::rowOpened, this, [&lib](int row) { lib.setQueueAt(row); });
    connect(m_view, &VideoView::openVideo, this, &QueuePanel::openVideo);
    connect(m_view, &VideoView::removeRequested, &lib, &Library::removeQueued);
    connect(m_model, &VideoModel::moved, &lib, &Library::moveQueued, Qt::QueuedConnection); // after the drop finishes
    connect(m_shuffle, &QToolButton::clicked, &lib, &Library::shuffleQueue);
    connect(m_clear, &QToolButton::clicked, &lib, &Library::clearQueue);
    connect(m_save, &QToolButton::clicked, this, [this, &lib] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("Save queue"), tr("Playlist name:"), QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok || n.isEmpty())
            return;
        lib.createPlaylist(n);
        const auto videos = lib.queue();
        for (const Video &v : videos)
            lib.setInPlaylist(n, v, true);
    });
    connect(&lib, &Library::queueChanged, this, &QueuePanel::refresh);
    refresh();
}

void QueuePanel::refresh()
{
    const auto &lib = Library::self();
    const auto &q = lib.queue();
    bool same = q.size() == m_model->videos().size();
    for (qsizetype i = 0; same && i < q.size(); ++i)
        same = q[i].id == m_model->videos()[i].id && q[i].title == m_model->videos()[i].title;
    if (!same)
        m_model->setVideos(q);
    m_model->setCurrent(lib.queueAt());
    int total = 0;
    for (const Video &v : q)
        total += v.seconds;
    m_count->setText(q.isEmpty() ? QString()
                                 : (lib.listTitle().isEmpty() ? QString() : u"<b>%1</b><br>"_s.arg(lib.listTitle().toHtmlEscaped()))
                             + tr("%1 videos · %2").arg(q.size()).arg(Duration::clock(total)));
    m_stack->setCurrentIndex(q.isEmpty());
    for (auto *b : {m_shuffle, m_save, m_clear})
        b->setEnabled(!q.isEmpty());
}

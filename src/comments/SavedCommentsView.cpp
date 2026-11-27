// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/SavedCommentsView.h"

#include "comments/CommentArchive.h"
#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "downloads/DownloadDialog.h"
#include "downloads/DownloadRow.h"
#include "downloads/DownloadsPage.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "notes/NotesPage.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "transcripts/TranscriptsPage.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "widgets/Pictures.h"
#include "widgets/RichText.h"
#include "widgets/SeeThrough.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDrag>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

SavedCommentsView::SavedCommentsView(Page *page)
    : m_page(page)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 0);
    col->addWidget(buildWorkLine());
    m_split = new QSplitter;
    m_split->setChildrenCollapsible(false);
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setWordWrap(true);
    m_list->setIconSize({96, 54});
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setMinimumWidth(150);
    m_split->addWidget(m_list);
    m_split->addWidget(buildReader());
    m_split->setStretchFactor(1, 1);
    m_split->setSizes({280, 700});
    m_stack = new QStackedWidget;
    m_stack->addWidget(m_split);
    m_stack->addWidget(new EmptyState(u"dialog-messages"_s, tr("No comments saved"),
                                      tr("Press the save button above a video's comments, or right-click any video and choose Save comments.")));
    col->addWidget(m_stack, 1);
    connectViews();
    fill();
    showWork();
}

/// While comments are being saved: how far it is, and stopping with what there is.
QWidget *SavedCommentsView::buildWorkLine()
{
    m_work = new QWidget;
    auto *wr = new QHBoxLayout(m_work);
    wr->setContentsMargins(4, 0, 4, 4);
    m_workText = new QLabel;
    m_workText->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    wr->addWidget(m_workText, 1);
    m_workBar = new QProgressBar;
    m_workBar->setTextVisible(false);
    m_workBar->setMaximumSize(160, 8);
    wr->addWidget(m_workBar);
    auto *halt = flatButton("dialog-cancel", tr("Stop and Keep"));
    connect(halt, &QToolButton::clicked, this, [] { CommentArchive::self().stop(); });
    wr->addWidget(halt);
    return m_work;
}

/// The open saved comments: title, tools, search, the comments as a table and the chosen one in full.
QWidget *SavedCommentsView::buildReader()
{
    auto *right = new QWidget;
    auto *rc = new QVBoxLayout(right);
    rc->setContentsMargins(6, 0, 4, 6);
    m_title = new QLabel;
    m_title->setWordWrap(true);
    rc->addWidget(m_title);
    rc->addWidget(buildTools());
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search these comments, or @name"));
    m_search->setClearButtonEnabled(true);
    rc->addWidget(m_search);
    m_tree = new QTreeWidget;
    seeThrough(m_tree);
    m_tree->setHeaderLabels({tr("Comment"), tr("Author"), tr("Likes"), tr("Replies"), tr("When")});
    m_tree->setUniformRowHeights(true);
    m_tree->setSortingEnabled(false);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionsClickable(true);
    m_tree->header()->setSortIndicatorShown(true);
    m_tree->header()->setSortIndicator(-1, Qt::DescendingOrder);
    rc->addWidget(m_tree, 1);
    m_textArea = new QScrollArea;
    seeThrough(m_textArea);
    m_textArea->setWidgetResizable(true);
    m_textArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_text = new RichText;
    m_text->setAlignment(Qt::AlignTop);
    m_textArea->setWidget(m_text);
    m_text->setAutoFillBackground(false);
    m_textArea->setFixedHeight(fontMetrics().lineSpacing() * 5 + 10);
    rc->addWidget(m_textArea);
    return right;
}

QWidget *SavedCommentsView::buildTools()
{
    auto *tools = new QWidget;
    auto *flow = new FlowLayout(tools, 4);
    auto *play = flatButton("media-playback-start", tr("Open video"));
    auto *out = flatButton("document-export", tr("Export…"));
    auto *shown = flatButton("document-export", tr("Export what is shown…"), tr("Only the comments that match the search"));
    auto *copy = flatButton("edit-copy", tr("Copy"));
    auto *again = flatButton("view-refresh", tr("Save Again…"));
    auto *drop = flatButton("edit-delete", tr("Remove"));
    for (auto *b : {play, out, shown, copy, again, drop})
        flow->addWidget(b);
    connect(play, &QToolButton::clicked, this, [this] {
        if (const auto *c = CommentArchive::self().find(m_id))
            Q_EMIT m_page->openVideo(c->video, false);
    });
    connect(out, &QToolButton::clicked, this, [this] { exportThem(false); });
    connect(shown, &QToolButton::clicked, this, [this] { exportThem(true); });
    connect(copy, &QToolButton::clicked, this, &SavedCommentsView::copyChosen);

    connect(again, &QToolButton::clicked, this, [this] {
        if (const auto *c = CommentArchive::self().find(m_id))
            CommentsDialog::ask(this, c->video);
    });
    connect(drop, &QToolButton::clicked, this, [this] { CommentArchive::self().remove(m_id); });
    return tools;
}

void SavedCommentsView::connectViews()
{
    auto &a = CommentArchive::self();
    connect(&a, &CommentArchive::changed, this, [this] { fill(); }, Qt::QueuedConnection);
    connect(&a, &CommentArchive::workChanged, this, [this] { showWork(); }, Qt::QueuedConnection);
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { pictures(); });
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *i) { show(i ? i->data(Qt::UserRole).toString() : QString()); });
    auto *wait = new QTimer(this);
    wait->setSingleShot(true);
    wait->setInterval(180);
    connect(m_search, &QLineEdit::textChanged, wait, qOverload<>(&QTimer::start));
    connect(wait, &QTimer::timeout, this, [this] { filter(); });
    connect(m_tree->header(), &QHeaderView::sectionClicked, this, [this](int c) {
        // Once: largest first. Again: smallest first. A third time: as they were.
        if (m_by != c)
            m_by = c, m_down = c >= 2;
        else if (m_down == (c >= 2))
            m_down = !m_down;
        else
            m_by = -1;
        m_tree->header()->setSortIndicator(m_by, m_down ? Qt::DescendingOrder : Qt::AscendingOrder);
        build();
    });
    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem *i) { m_text->setPlain(i ? i->data(0, Qt::UserRole).toString() : QString()); });
}

/// The marked comments with their authors, or the whole saved set as text.
void SavedCommentsView::copyChosen()
{
    QStringList lines;
    for (auto *i : m_tree->selectedItems())
        lines << i->text(1) + u": "_s + i->data(0, Qt::UserRole).toString();
    if (lines.size() < 2)
        if (const auto *c = CommentArchive::self().find(m_id))
            lines = {QString::fromUtf8(CommentArchive::render(u"txt"_s, *c))};
    QGuiApplication::clipboard()->setText(lines.join(u"\n\n"_s));
    Q_EMIT Library::self().notice(tr("Copied"), {});
}

void SavedCommentsView::showWork()
{
    const auto w = CommentArchive::self().work();
    m_work->setVisible(w.active);
    QString t = tr("%1 comments, %2 replies").arg(w.comments).arg(w.replies);
    if (w.waiting)
        t += tr(" · %1 waiting").arg(w.waiting);
    m_workText->setText(m_workText->fontMetrics().elidedText(t + u" · "_s + w.video.title, Qt::ElideRight, qMax(120, width() - 320)));
    m_workBar->setRange(0, w.wanted);
    m_workBar->setValue(qMin(w.comments, w.wanted));
}

void SavedCommentsView::fill()
{
    const QString keep = m_id;
    const QSignalBlocker b(m_list);
    m_list->clear();
    int row = 0;
    for (const auto &c : CommentArchive::self().all()) {
        auto *i = new QListWidgetItem(c.video.title + '\n'_L1 + (c.whole ? tr("All %1 comments").arg(c.total()) : tr("%1 comments").arg(c.total())) + u" · "_s
                                          + QLocale().toString(c.saved.date(), QLocale::ShortFormat),
                                      m_list);
        i->setData(Qt::UserRole, c.video.id);
        if (c.video.id == keep)
            row = m_list->count() - 1;
    }
    pictures();
    m_stack->setCurrentIndex(m_list->count() == 0);
    m_list->setCurrentRow(m_list->count() ? row : -1);
    show(m_list->currentItem() ? m_list->currentItem()->data(Qt::UserRole).toString() : QString());
}

void SavedCommentsView::pictures()
{
    for (int i = 0; i < m_list->count(); ++i)
        m_list->item(i)->setIcon(QIcon(Pictures::rounded(Thumbnails::self().get(m_list->item(i)->data(Qt::UserRole).toString(), {96, 54}, devicePixelRatioF()),
                                                         {96, 54}, devicePixelRatioF())));
}

void SavedCommentsView::show(const QString &id)
{
    m_id = id;
    build();
}

void SavedCommentsView::build()
{
    m_tree->clear();
    m_text->setPlain({});
    const SavedComments *c = CommentArchive::self().find(m_id);
    if (!c)
        return;
    m_title->setText(
        u"<big><b>%1</b></big><br>%2"_s.arg(c->video.title.toHtmlEscaped(),
                                            QStringList {c->video.channel, tr("%1 comments").arg(c->list.size()),
                                                         tr("%1 replies").arg(c->total() - c->list.size()), QLocale().toString(c->saved, QLocale::ShortFormat)}
                                                .join(u" · "_s)
                                                .toHtmlEscaped()));
    QList<const Comment *> order;
    for (const Comment &x : c->list)
        order << &x;
    const auto value = [this](const Comment *x) -> qint64 {
        return m_by == 2 ? CommentArchive::number(x->likesText)
            : m_by == 3  ? qMax<qint64>(x->replies.size(), CommentArchive::number(x->repliesText))
                         : CommentArchive::ageSeconds(x->age);
    };
    if (m_by >= 0)
        std::stable_sort(order.begin(), order.end(), [&](const Comment *a, const Comment *b) {
            if (m_by < 2) {
                const int n = m_by == 0 ? a->text.localeAwareCompare(b->text) : a->author.compare(b->author, Qt::CaseInsensitive);
                return m_down ? n > 0 : n < 0;
            }
            return m_down ? value(a) > value(b) : value(a) < value(b);
        });
    const auto make = [](const Comment &x) {
        auto *i = new QTreeWidgetItem;
        i->setText(0, x.text.simplified());
        i->setData(0, Qt::UserRole, x.text);
        i->setData(0, Qt::UserRole + 1, x.id);
        i->setText(1, x.author);
        i->setText(2, x.likesText);
        i->setText(3, x.replies.isEmpty() ? x.repliesText : QString::number(x.replies.size()));
        i->setText(4, x.age);
        i->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        i->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        return i;
    };
    QList<QTreeWidgetItem *> tops;
    for (const Comment *x : std::as_const(order)) {
        auto *i = make(*x);
        for (const Comment &r : x->replies)
            i->addChild(make(r));
        tops << i;
    }
    m_tree->addTopLevelItems(tops);
    for (int k = 1; k < 5; ++k)
        m_tree->setColumnWidth(k, k == 1 ? Metrics::px(130) : Metrics::px(k == 4 ? 104 : 66));
    for (int k = 3; k < 5; ++k)
        m_tree->setColumnHidden(k, width() < Metrics::px(k == 3 ? 560 : 680));
    filter();
}

bool SavedCommentsView::matches(const QString &author, const QString &text) const
{
    const auto words = m_search->text().simplified().split(' '_L1, Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [&](const QString &w) {
        return w.startsWith('@'_L1) ? author.contains(w, Qt::CaseInsensitive)
                                    : text.contains(w, Qt::CaseInsensitive) || author.contains(w, Qt::CaseInsensitive);
    });
}

void SavedCommentsView::filter()
{
    const bool any = !m_search->text().simplified().isEmpty();
    m_tree->setUpdatesEnabled(false);
    for (int k = 0; k < m_tree->topLevelItemCount(); ++k) {
        auto *i = m_tree->topLevelItem(k);
        const bool self = matches(i->text(1), i->data(0, Qt::UserRole).toString());
        bool inside = false;
        for (int r = 0; r < i->childCount(); ++r) {
            const bool hit = matches(i->child(r)->text(1), i->child(r)->data(0, Qt::UserRole).toString());
            inside |= hit;
            i->child(r)->setHidden(any && !hit && !self);
        }
        i->setHidden(any && !self && !inside);
        i->setExpanded(any && inside && !self);
    }
    m_tree->setUpdatesEnabled(true);
}

void SavedCommentsView::exportThem(bool shownOnly)
{
    const SavedComments *found = CommentArchive::self().find(m_id);
    if (!found)
        return;
    SavedComments c = *found; // the dialog runs an event loop
    if (shownOnly) {
        QList<Comment> list;
        for (Comment x : std::as_const(c.list)) {
            const bool self = matches(x.author, x.text);
            if (!self)
                x.replies.removeIf([&](const Comment &r) { return !matches(r.author, r.text); });
            if (self || !x.replies.isEmpty())
                list << x;
        }
        c.list = list;
    }
    if (c.list.isEmpty()) {
        Q_EMIT Library::self().notice(tr("There is nothing to export"), {});
        return;
    }
    const QString path = CommentsDialog::askFile(this, c.video);
    if (path.isEmpty())
        return;
    const QString e = CommentArchive::write(path, c);
    Q_EMIT Library::self().notice(e.isEmpty() ? tr("%1 comments exported").arg(c.total()) : e, {});
}

void SavedCommentsView::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    for (int k = 3; k < 5; ++k)
        m_tree->setColumnHidden(k, width() < Metrics::px(k == 3 ? 560 : 680));
    showWork();
}

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "transcripts/TranscriptsPage.h"

#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "downloads/DownloadDialog.h"
#include "library/Library.h"
#include "media/Thumbnails.h"
#include "model/Duration.h"
#include "notes/NotesPage.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "transcripts/Transcripts.h"
#include "widgets/EmptyState.h"
#include "widgets/FileNames.h"
#include "widgets/FlatButton.h"
#include "widgets/FlowLayout.h"
#include "widgets/Pictures.h"
#include "widgets/SeeThrough.h"
#include "youtube/YouTube.h"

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

TranscriptsPage::TranscriptsPage()
    : Page(tr("Transcripts"))
{
    addHeaderTools();
    addWorkLine();
    auto *split = new QSplitter;
    split->setChildrenCollapsible(false);
    split->addWidget(buildGroupsAndList());
    split->addWidget(buildReader());
    split->setStretchFactor(1, 1);
    split->setSizes({300, 700});
    adaptSplit(split, 260);
    m_stack = new QStackedWidget;
    m_stack->addWidget(split);
    m_empty = new EmptyState(u"view-list-text"_s, tr("No transcripts kept"), tr("Right-click any video and choose Save transcript, or add links here."));
    m_stack->addWidget(m_empty);
    body()->addWidget(m_stack, 1);
    connectLists();
    fillGroups();
    fill();
    showWork();
}

/// Search, sort, add, export, and the rest in a menu.
void TranscriptsPage::addHeaderTools()
{
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search in every transcript"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(Metrics::px(220));
    addHeader(m_search);
    m_sort = new QComboBox;
    m_sort->addItems({tr("Latest first"), tr("Title"), tr("Channel")});
    addHeader(m_sort);
    auto *add = flatButton("list-add", tr("Add…"), tr("Save the transcripts of links or a playlist, without opening the videos"));
    connect(add, &QToolButton::clicked, this, [this] { TranscriptMenu::askLinks(this, m_group == "-"_L1 ? QString() : m_group); });
    addHeader(add);
    m_exportGroup = flatButton("document-export", tr("Export group…"), tr("All transcripts of this group in one file"));
    connect(m_exportGroup, &QToolButton::clicked, this, [this] { exportTogether(); });
    addHeader(m_exportGroup);
    auto *menu = flatButton("overflow-menu", {}, tr("More"));
    menu->setPopupMode(QToolButton::InstantPopup);
    auto *m = new QMenu(menu);
    QAction *automatic = m->addAction(tr("Keep the transcript of everything I watch"));
    automatic->setCheckable(true);
    automatic->setChecked(Transcripts::automatic());
    connect(automatic, &QAction::toggled, this, [](bool on) { Transcripts::setAutomatic(on); });
    connect(m->addAction(Glyphs::theme("document-export"), tr("Export all in one file…")), &QAction::triggered, this, [this] { exportTogether(true); });
    connect(m->addAction(Glyphs::theme("document-export"), tr("Export as separate files…")), &QAction::triggered, this, [this] { exportAll(); });
    menu->setMenu(m);
    addHeader(menu);
}

/// While transcripts of links or a playlist are being fetched: how far it is, and a way to stop.
void TranscriptsPage::addWorkLine()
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
    auto *halt = flatButton("dialog-cancel", tr("Stop"));
    connect(halt, &QToolButton::clicked, this, [] { Transcripts::self().stopFetching(); });
    wr->addWidget(halt);
    body()->addWidget(m_work);
    connect(&Transcripts::self(), &Transcripts::workChanged, this, [this] { showWork(); }, Qt::QueuedConnection);
}

/// Groups above, the transcripts of the chosen group below. Transcripts can be dropped on a group.
QWidget *TranscriptsPage::buildGroupsAndList()
{
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setWordWrap(true);
    m_list->setIconSize({96, 54});
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setDragEnabled(true);
    m_list->setDragDropMode(QAbstractItemView::DragOnly);
    auto *left = new QWidget;
    left->setMinimumWidth(150);
    auto *lc = new QVBoxLayout(left);
    lc->setContentsMargins(0, 0, 4, 0);
    m_groups = new QListWidget; // folders; transcripts can be dropped on them
    seeThrough(m_groups);
    m_groups->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_groups->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_groups->setTextElideMode(Qt::ElideRight);
    m_groups->setContextMenuPolicy(Qt::CustomContextMenu);
    m_groups->viewport()->setAcceptDrops(true);
    m_groups->viewport()->installEventFilter(this);
    lc->addWidget(m_groups);
    auto *newGroup = flatButton("folder-new", tr("New group…"));
    connect(newGroup, &QToolButton::clicked, this, [this] { makeGroup({}); });
    lc->addWidget(newGroup, 0, Qt::AlignLeft);
    lc->addWidget(m_list, 1);
    return left;
}

/// The open transcript: its title, what can be done with it, its lines and one's own notes.
QWidget *TranscriptsPage::buildReader()
{
    auto *right = m_right = new QWidget;
    auto *col = new QVBoxLayout(right);
    col->setContentsMargins(6, 0, 4, 6);
    m_title = new QLabel;
    m_title->setWordWrap(true);
    col->addWidget(m_title);
    col->addWidget(buildReaderTools());
    m_inside = new QLineEdit;
    m_inside->setPlaceholderText(tr("Find in this transcript"));
    m_inside->setClearButtonEnabled(true);
    col->addWidget(m_inside);
    m_lines = new QListWidget;
    seeThrough(m_lines);
    m_lines->setWordWrap(true);
    m_lines->setResizeMode(QListView::Adjust);
    m_lines->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_lines->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_lines->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_lines->setToolTip(tr("Double-click plays from here"));
    col->addWidget(m_lines, 1);
    m_note = new QPlainTextEdit;
    m_note->setPlaceholderText(tr("Your notes"));
    m_note->setFixedHeight(m_note->fontMetrics().lineSpacing() * 4 + 14);
    col->addWidget(m_note);
    return right;
}

QWidget *TranscriptsPage::buildReaderTools()
{
    auto *tools = new QWidget;
    auto *flow = new FlowLayout(tools, 4);
    auto *play = flatButton("media-playback-start", tr("Play"));
    auto *copy = flatButton("edit-copy", tr("Copy"));
    auto *save = flatButton("document-save-as", tr("Export…"));
    auto *tags = flatButton("tag", tr("Tags…"));
    auto *group = flatButton("folder", tr("Group…"), tr("Add to a group"));
    auto *drop = flatButton("edit-delete", tr("Remove"));
    for (auto *b : {play, copy, save, tags, group, drop})
        flow->addWidget(b);

    connect(play, &QToolButton::clicked, this, [this] { playAt(-1); });
    connect(copy, &QToolButton::clicked, this, &TranscriptsPage::copyLines);
    connect(save, &QToolButton::clicked, this, [this] { exportOne(); });
    connect(tags, &QToolButton::clicked, this, &TranscriptsPage::editTags);
    connect(drop, &QToolButton::clicked, this, [this] { Transcripts::self().remove(m_key); });
    connect(group, &QToolButton::clicked, this, [this, group] {
        auto *gm = new QMenu(this);
        gm->setAttribute(Qt::WA_DeleteOnClose);
        membership(gm, chosen());
        gm->popup(group->mapToGlobal(QPoint(0, group->height())));
    });
    return tools;
}

void TranscriptsPage::connectLists()
{
    auto *wait = new QTimer(this);
    wait->setSingleShot(true);
    wait->setInterval(180);
    connect(m_search, &QLineEdit::textChanged, wait, qOverload<>(&QTimer::start));
    connect(wait, &QTimer::timeout, this, [this] { fill(); });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
    connect(&Transcripts::self(), &Transcripts::changed, this, [this] { fill(); }, Qt::QueuedConnection);
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this] { pictures(); });
    connect(m_list, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *i) { show(i ? i->data(Qt::UserRole).toString() : QString(), i ? i->data(Qt::UserRole + 1).toInt() : -1); });
    connect(m_lines, &QListWidget::itemActivated, this, [this](QListWidgetItem *i) { playAt(i->data(Qt::UserRole).toDouble()); });
    connect(m_inside, &QLineEdit::textChanged, this, [this](const QString &t) {
        for (int i = 0; i < m_lines->count(); ++i)
            m_lines->item(i)->setHidden(!t.isEmpty() && !m_lines->item(i)->text().contains(t, Qt::CaseInsensitive));
    });
    connect(m_note, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_key.isEmpty())
            Transcripts::self().setNote(m_key, m_note->toPlainText());
    });
    connect(
        &Transcripts::self(), &Transcripts::groupsChanged, this,
        [this] {
            fillGroups();
            fill();
        },
        Qt::QueuedConnection);
    connect(m_groups, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *i) {
        m_group = i ? i->data(Qt::UserRole).toString() : QString();
        fill();
    });
    connect(m_groups, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) { groupMenu(pos); });
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) { listMenu(pos); });
}

/// The marked lines, or the whole transcript with its times.
void TranscriptsPage::copyLines()
{
    const SavedTranscript *t = Transcripts::self().find(m_key);
    if (!t)
        return;
    QStringList chosen; // the marked lines, or everything
    for (auto *i : m_lines->selectedItems())
        chosen << i->text();
    QGuiApplication::clipboard()->setText(chosen.size() > 1 ? chosen.join('\n'_L1) : YouTube::render(t->cues, YouTube::Timestamps));
    Q_EMIT Library::self().notice(tr("Copied"), {});
}

void TranscriptsPage::editTags()
{
    const SavedTranscript *t = Transcripts::self().find(m_key);
    bool ok = false;
    const QString text
        = t ? QInputDialog::getText(this, tr("Tags"), tr("Tags, separated by commas:"), QLineEdit::Normal, t->tags.join(u", "_s), &ok) : QString();
    if (!ok)
        return;
    QStringList list;
    for (const QString &x : text.split(','_L1, Qt::SkipEmptyParts))
        if (!x.trimmed().isEmpty())
            list << x.trimmed();
    Transcripts::self().setTags(m_key, list);
}

bool TranscriptsPage::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_groups->viewport() && (e->type() == QEvent::DragEnter || e->type() == QEvent::DragMove || e->type() == QEvent::Drop)) {
        auto *d = static_cast<QDropEvent *>(e);
        auto *i = m_groups->itemAt(d->position().toPoint());
        const QString id = i ? i->data(Qt::UserRole).toString() : QString();
        const bool ok = d->source() == m_list && (e->type() == QEvent::DragEnter || Transcripts::self().group(id));
        d->setDropAction(Qt::CopyAction);
        ok ? d->accept() : d->ignore();
        if (ok && e->type() == QEvent::Drop) {
            Transcripts::self().addToGroup(id, chosen());
            Q_EMIT Library::self().notice(tr("Added to “%1”").arg(Transcripts::self().group(id)->name), {});
        }
        return true;
    }
    return Page::eventFilter(o, e);
}

QStringList TranscriptsPage::chosen() const // the marked transcripts, or the one that is open
{
    QStringList keys;
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->isSelected())
            keys << m_list->item(i)->data(Qt::UserRole).toString();
    if (keys.isEmpty() && !m_key.isEmpty())
        keys << m_key;
    return keys;
}

void TranscriptsPage::makeGroup(const QStringList &keys)
{
    bool ok = false;
    const QString n = QInputDialog::getText(this, tr("New group"), tr("Name:"), QLineEdit::Normal, {}, &ok);
    if (!ok || n.trimmed().isEmpty())
        return;
    const QString id = Transcripts::self().createGroup(n);
    Transcripts::self().addToGroup(id, keys);
    if (keys.isEmpty()) { // show what was made
        m_group = id;
        fillGroups();
        fill();
    }
}

void TranscriptsPage::membership(QMenu *m, const QStringList &keys)
{
    connect(m->addAction(Glyphs::theme("folder-new", "list-add"), tr("New group…")), &QAction::triggered, this, [this, keys] { makeGroup(keys); });
    if (!Transcripts::self().groups().isEmpty())
        m->addSeparator();
    for (const auto &g : Transcripts::self().groups()) {
        auto *a = m->addAction(Glyphs::theme("folder"), QString(g.name).replace('&'_L1, u"&&"_s));
        a->setCheckable(true);
        a->setChecked(!keys.isEmpty() && std::all_of(keys.begin(), keys.end(), [&](const QString &k) { return g.keys.contains(k); }));
        connect(a, &QAction::triggered, this,
                [keys, id = g.id](bool on) { on ? Transcripts::self().addToGroup(id, keys) : Transcripts::self().removeFromGroup(id, keys); });
    }
}

void TranscriptsPage::groupMenu(const QPoint &pos)
{
    auto *i = m_groups->itemAt(pos);
    const TranscriptGroup *g = i ? Transcripts::self().group(i->data(Qt::UserRole).toString()) : nullptr;
    if (!g)
        return;
    m_groups->setCurrentItem(i);
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    const QString id = g->id, name = g->name;
    connect(m->addAction(Glyphs::theme("document-export"), tr("Export group…")), &QAction::triggered, this, [this] { exportTogether(); });
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy all text")), &QAction::triggered, this, [id, name] {
        QGuiApplication::clipboard()->setText(Transcripts::together(name, Transcripts::self().inGroup(id), Transcripts::Plain));
        Q_EMIT Library::self().notice(tr("Copied"), {});
    });
    connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play all")), &QAction::triggered, this, [this, id] {
        QList<Video> v;
        for (const SavedTranscript *t : Transcripts::self().inGroup(id))
            v << t->video;
        if (v.isEmpty())
            return;
        Library::self().playAll(v, false);
        Q_EMIT openVideo(v.first(), false);
    });
    connect(m->addAction(Glyphs::theme("list-add"), tr("Add links…")), &QAction::triggered, this, [this, id] { TranscriptMenu::askLinks(this, id); });
    m->addSeparator();
    connect(m->addAction(Glyphs::theme("edit-rename"), tr("Rename…")), &QAction::triggered, this, [this, id, name] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, tr("Rename group"), tr("Name:"), QLineEdit::Normal, name, &ok);
        if (ok)
            Transcripts::self().renameGroup(id, n);
    });
    connect(m->addAction(Glyphs::theme("edit-delete"), tr("Remove group")), &QAction::triggered, this, [this, id] {
        m_group.clear();
        Transcripts::self().removeGroup(id);
    });
    m->popup(m_groups->viewport()->mapToGlobal(pos));
}

void TranscriptsPage::listMenu(const QPoint &pos)
{
    if (!m_list->itemAt(pos))
        return;
    const QStringList keys = chosen();
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    if (keys.size() == 1)
        connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play")), &QAction::triggered, this, [this] { playAt(-1); });
    membership(m->addMenu(Glyphs::theme("folder"), tr("Groups")), keys);
    if (Transcripts::self().group(m_group)) {
        connect(m->addAction(Glyphs::theme("list-remove"), tr("Remove from this group")), &QAction::triggered, this,
                [this, keys] { Transcripts::self().removeFromGroup(m_group, keys); });
        if (keys.size() == 1 && m_search->text().isEmpty()) {
            connect(m->addAction(Glyphs::theme("go-up"), tr("Move up")), &QAction::triggered, this,
                    [this, keys] { Transcripts::self().moveInGroup(m_group, keys.first(), -1); });
            connect(m->addAction(Glyphs::theme("go-down"), tr("Move down")), &QAction::triggered, this,
                    [this, keys] { Transcripts::self().moveInGroup(m_group, keys.first(), 1); });
        }
    }
    connect(m->addAction(Glyphs::theme("document-export"), keys.size() > 1 ? tr("Export %1 in one file…").arg(keys.size()) : tr("Export…")),
            &QAction::triggered, this, [this, keys] {
                if (keys.size() == 1) {
                    exportOne();
                    return;
                }
                QList<const SavedTranscript *> list;
                for (const QString &k : keys)
                    if (const auto *t = Transcripts::self().find(k))
                        list << t;
                exportList(tr("Transcripts"), list);
            });
    m->addSeparator();
    connect(m->addAction(Glyphs::theme("edit-delete"), keys.size() > 1 ? tr("Remove %1 transcripts").arg(keys.size()) : tr("Remove")), &QAction::triggered,
            this, [keys] {
                for (const QString &k : keys)
                    Transcripts::self().remove(k);
            });
    m->popup(m_list->viewport()->mapToGlobal(pos));
}

void TranscriptsPage::fillGroups()
{
    const QSignalBlocker b(m_groups);
    const auto &all = Transcripts::self();
    m_groups->clear();
    const auto add = [this](const char *icon, const QString &name, qsizetype n, const QString &id) {
        auto *i = new QListWidgetItem(Glyphs::theme(icon), u"%1  (%2)"_s.arg(name).arg(n), m_groups);
        i->setData(Qt::UserRole, id);
        i->setToolTip(name);
        if (id == m_group)
            m_groups->setCurrentItem(i);
    };
    add("view-list-text", tr("All transcripts"), all.all().size(), {});
    for (const auto &g : all.groups())
        add("folder", g.name, all.inGroup(g.id).size(), g.id);
    if (!all.groups().isEmpty()) {
        const auto loose = std::count_if(all.all().begin(), all.all().end(), [&](const auto &t) { return all.groupsOf(t.key()).isEmpty(); });
        add("folder-open", tr("In no group"), loose, u"-"_s);
    }
    if (m_group != "-"_L1 && !all.group(m_group))
        m_group.clear();
    if (!m_groups->currentItem())
        m_groups->setCurrentRow(0);
    const int row = qMax(22, m_groups->sizeHintForRow(0));
    m_groups->setFixedHeight(row * qBound(1, m_groups->count(), 6) + 6);
}

void TranscriptsPage::exportTogether(bool everything)
{
    const TranscriptGroup *g = everything ? nullptr : Transcripts::self().group(m_group);
    QList<const SavedTranscript *> list;
    if (g)
        list = Transcripts::self().inGroup(g->id);
    else
        for (const auto &t : Transcripts::self().all())
            list << &t;
    exportList(g ? g->name : tr("Transcripts"), list);
}

void TranscriptsPage::exportList(const QString &name, const QList<const SavedTranscript *> &list)
{
    if (list.isEmpty()) {
        Q_EMIT Library::self().notice(tr("There is nothing to export"), {});
        return;
    }
    const QString plain = tr("One text file (*.txt)"), times = tr("One text file with times (*.txt)"), md = tr("Markdown with links (*.md)");
    // The dialog runs an event loop: keep what is to be written, not pointers into the list.
    QList<SavedTranscript> kept;
    for (const auto *t : list)
        kept << *t;
    QString filter;
    QString path = QFileDialog::getSaveFileName(this, tr("Export %1 transcripts").arg(kept.size()), QDir::home().filePath(FileNames::safe(name) + u".txt"_s),
                                                QStringList {plain, times, md}.join(u";;"_s), &filter);
    if (path.isEmpty())
        return;
    const auto style = filter == md || path.endsWith(".md"_L1, Qt::CaseInsensitive) ? Transcripts::Markdown
        : filter == times                                                           ? Transcripts::Times
                                                                                    : Transcripts::Plain;
    QList<const SavedTranscript *> all;
    for (const auto &t : std::as_const(kept))
        all << &t;
    QSaveFile f(path);
    const bool ok = f.open(QIODevice::WriteOnly) && f.write(Transcripts::together(name, all, style).toUtf8()) >= 0 && f.commit();
    Q_EMIT Library::self().notice(ok ? tr("%1 transcripts exported").arg(kept.size()) : tr("Could not write %1").arg(path), {});
}

void TranscriptsPage::showWork()
{
    const auto w = Transcripts::self().work();
    m_work->setVisible(w.left > 0);
    const QString title = w.title.isEmpty() ? tr("reading the playlist") : w.title;
    m_workText->setText(m_workText->fontMetrics().elidedText(w.left > 1 ? tr("%1 left · %2").arg(w.left).arg(title) : tr("Saving: %1").arg(title),
                                                             Qt::ElideRight, qMax(120, width() - 300)));
    m_workText->setToolTip(title);
    m_workBar->setRange(0, w.left > 1 || w.done + w.failed ? w.left + w.done + w.failed : 0);
    m_workBar->setValue(w.done + w.failed);
}

void TranscriptsPage::fill()
{
    const QString keep = m_key;
    const QSignalBlocker b(m_list);
    m_list->clear();
    auto hits = Transcripts::self().search(m_search->text());
    const TranscriptGroup *g = Transcripts::self().group(m_group);
    m_exportGroup->setVisible(g);
    if (g)
        hits.removeIf([&](const Transcripts::Hit &h) { return !g->keys.contains(h.key); });
    else if (m_group == "-"_L1)
        hits.removeIf([&](const Transcripts::Hit &h) { return !Transcripts::self().groupsOf(h.key).isEmpty(); });
    if (g && m_sort->currentIndex() == 0) // a group has an order of its own
        std::stable_sort(hits.begin(), hits.end(), [&](const auto &a, const auto &b) { return g->keys.indexOf(a.key) < g->keys.indexOf(b.key); });
    const auto title = [](const Transcripts::Hit &h) { return Transcripts::self().find(h.key); };
    if (m_sort->currentIndex() == 1)
        std::stable_sort(hits.begin(), hits.end(), [&](auto &a, auto &c) { return title(a)->video.title.localeAwareCompare(title(c)->video.title) < 0; });
    else if (m_sort->currentIndex() == 2)
        std::stable_sort(hits.begin(), hits.end(), [&](auto &a, auto &c) { return title(a)->video.channel.localeAwareCompare(title(c)->video.channel) < 0; });
    int row = 0;
    for (const auto &h : hits) {
        const SavedTranscript &t = *title(h);
        QString text
            = t.video.title + '\n'_L1 + QStringList {t.video.channel, t.languageName, QLocale().toString(t.saved.date(), QLocale::ShortFormat)}.join(u" · "_s);
        if (!t.tags.isEmpty())
            text += u"\n#"_s + t.tags.join(u" #"_s);
        if (h.line >= 0)
            text += u"\n…%1…"_s.arg(QString(t.cues[h.line].text).replace('\n'_L1, ' '_L1));
        auto *i = new QListWidgetItem(text, m_list);
        i->setData(Qt::UserRole, t.key());
        i->setData(Qt::UserRole + 1, h.line);
        i->setData(Qt::UserRole + 2, t.video.id);
        if (t.key() == keep)
            row = m_list->count() - 1;
    }
    pictures();
    const bool any = !Transcripts::self().all().isEmpty();
    if (!any)
        m_empty->set(u"view-list-text"_s, tr("No transcripts kept"), tr("Right-click any video and choose Save transcript, or add links here."));
    else
        m_empty->set(u"search"_s, tr("Nothing found"), tr("No kept transcript has these words."));
    if (any && g && m_search->text().isEmpty())
        m_empty->set(u"folder"_s, tr("This group is empty"), {});
    m_stack->setCurrentIndex(!any && Transcripts::self().groups().isEmpty());
    m_right->setVisible(m_list->count());
    if (m_list->count()) {
        m_list->setCurrentRow(row);
        show(m_list->currentItem()->data(Qt::UserRole).toString(), m_list->currentItem()->data(Qt::UserRole + 1).toInt());
    } else {
        m_key.clear();
    }
}

void TranscriptsPage::pictures()
{
    for (int i = 0; i < m_list->count(); ++i)
        m_list->item(i)->setIcon(QIcon(Pictures::rounded(
            Thumbnails::self().get(m_list->item(i)->data(Qt::UserRole + 2).toString(), {96, 54}, devicePixelRatioF()), {96, 54}, devicePixelRatioF())));
}

void TranscriptsPage::show(const QString &key, int line)
{
    const SavedTranscript *t = Transcripts::self().find(key);
    m_key.clear(); // the note below must not be written to the wrong one
    if (!t)
        return;
    m_title->setText(u"<big><b>%1</b></big><br>%2"_s.arg(
        t->video.title.toHtmlEscaped(), QStringList {t->video.channel, t->languageName, tr("%1 lines").arg(t->cues.size())}.join(u" · "_s).toHtmlEscaped()));
    m_lines->clear();
    for (const Cue &c : t->cues) {
        auto *i = new QListWidgetItem(u"%1   %2"_s.arg(Duration::clock(c.start), QString(c.text).replace('\n'_L1, ' '_L1)), m_lines);
        i->setData(Qt::UserRole, c.start);
    }
    m_inside->clear();
    m_note->setPlainText(t->note);
    m_key = key;
    if (line >= 0) {
        m_lines->setCurrentRow(line);
        m_lines->scrollToItem(m_lines->item(line), QAbstractItemView::PositionAtCenter);
    }
}

void TranscriptsPage::playAt(double s)
{
    if (const SavedTranscript *t = Transcripts::self().find(m_key)) {
        Video v = t->video;
        v.linkSeconds = s;
        Q_EMIT openVideo(v, false);
    }
}

bool TranscriptsPage::put(const QString &path, const SavedTranscript &t)
{
    const QString x = QFileInfo(path).suffix().toLower();
    QSaveFile f(path);
    const QString text = x == "srt"_L1   ? YouTube::render(t.cues, YouTube::Srt)
        : x == "vtt"_L1                  ? YouTube::render(t.cues, YouTube::Vtt)
        : x == "md"_L1                   ? Transcripts::markdown(t)
        : path.endsWith(".times.txt"_L1) ? YouTube::render(t.cues, YouTube::Timestamps)
                                         : YouTube::render(t.cues, YouTube::Plain);
    return f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) >= 0 && f.commit();
}

void TranscriptsPage::exportOne()
{
    const SavedTranscript *t = Transcripts::self().find(m_key);
    if (!t)
        return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Export transcript"), QDir::home().filePath(FileNames::safe(t->video.title) + u".txt"_s),
                                                      QStringList {tr("Text (*.txt)"), tr("Text with times (*.times.txt)"), tr("Markdown with links (*.md)"),
                                                                   tr("SubRip subtitles (*.srt)"), tr("WebVTT subtitles (*.vtt)")}
                                                          .join(u";;"_s));
    if (!path.isEmpty())
        Q_EMIT Library::self().notice(put(path, *t) ? tr("Exported") : tr("Could not write %1").arg(path), {});
}

void TranscriptsPage::exportAll()
{
    if (Transcripts::self().all().isEmpty())
        return;
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Export every transcript to"), QDir::homePath());
    if (dir.isEmpty())
        return;
    bool ok = false;
    const QString kind = QInputDialog::getItem(this, tr("Export all"), tr("Format:"), {u"txt"_s, u"times.txt"_s, u"md"_s, u"srt"_s, u"vtt"_s}, 0, false, &ok);
    if (!ok)
        return;
    int n = 0;
    const TranscriptGroup *g = Transcripts::self().group(m_group);
    for (const SavedTranscript &t : Transcripts::self().all()) // never over an existing file
        if (g && !g->keys.contains(t.key()))
            continue;
        else if (const QString path = QDir(dir).filePath(u"%1 [%2].%3"_s.arg(FileNames::safe(t.video.title), t.key(), kind)); !QFileInfo::exists(path))
            n += put(path, t);
    Q_EMIT Library::self().notice(tr("Exported %1 transcripts").arg(n), {});
}

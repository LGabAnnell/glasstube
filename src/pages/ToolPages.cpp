// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// Pages for what was kept: transcripts, downloads, and one's own comments.
#include "pages/ToolPages.h"

#include "data/CommentArchive.h"
#include "data/Library.h"
#include "data/Settings.h"
#include "data/Transcripts.h"
#include "dialogs/CommentsDialog.h"
#include "dialogs/DownloadDialog.h"
#include "dialogs/TranscriptMenu.h"
#include "pages/NotesPage.h"
#include "services/Engine.h"
#include "services/YouTube.h"
#include "theme/Glyphs.h"
#include "theme/Metrics.h"
#include "watch/CommentsPanel.h"
#include "widgets/Common.h"
#include "widgets/FlowLayout.h"
#include "widgets/RichText.h"
#include "widgets/VideoCards.h"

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

static QString safeName(const QString &title)
{
    static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
    return QString(title).replace(bad, u"_"_s).left(120);
}

static QPixmap rounded(const QPixmap &pm, const QSize &size, qreal dpr)
{
    QPixmap out(size * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter g(&out);
    g.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRect(QPoint(), size), 8, 8);
    g.setClipPath(clip);
    g.drawPixmap(0, 0, pm);
    return out;
}

// ---------------------------------------------------------------- transcripts

class TranscriptsPage : public Page
{
public:
    TranscriptsPage()
        : Page(tr("Transcripts"))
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

        auto *split = new QSplitter;
        split->setChildrenCollapsible(false);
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
        split->addWidget(left);

        auto *right = m_right = new QWidget;
        auto *col = new QVBoxLayout(right);
        col->setContentsMargins(6, 0, 4, 6);
        m_title = new QLabel;
        m_title->setWordWrap(true);
        col->addWidget(m_title);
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
        col->addWidget(tools);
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
        split->addWidget(right);
        split->setStretchFactor(1, 1);
        split->setSizes({300, 700});
        adaptSplit(split, 260);
        m_stack = new QStackedWidget;
        m_stack->addWidget(split);
        m_empty = new EmptyState(u"view-list-text"_s, tr("No transcripts kept"), tr("Right-click any video and choose Save transcript, or add links here."));
        m_stack->addWidget(m_empty);
        body()->addWidget(m_stack, 1);

        auto *wait = new QTimer(this);
        wait->setSingleShot(true);
        wait->setInterval(180);
        connect(m_search, &QLineEdit::textChanged, wait, qOverload<>(&QTimer::start));
        connect(wait, &QTimer::timeout, this, [this] { fill(); });
        connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
        connect(&Transcripts::self(), &Transcripts::changed, this, [this] { fill(); }, Qt::QueuedConnection);
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this] { pictures(); });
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
        connect(play, &QToolButton::clicked, this, [this] { playAt(-1); });
        connect(copy, &QToolButton::clicked, this, [this] {
            const SavedTranscript *t = Transcripts::self().find(m_key);
            if (!t)
                return;
            QStringList chosen; // the marked lines, or everything
            for (auto *i : m_lines->selectedItems())
                chosen << i->text();
            QGuiApplication::clipboard()->setText(chosen.size() > 1 ? chosen.join('\n'_L1) : YouTube::render(t->cues, YouTube::Timestamps));
            Q_EMIT Library::self().notice(tr("Copied"), {});
        });
        connect(save, &QToolButton::clicked, this, [this] { exportOne(); });
        connect(drop, &QToolButton::clicked, this, [this] { Transcripts::self().remove(m_key); });
        connect(group, &QToolButton::clicked, this, [this, group] {
            auto *gm = new QMenu(this);
            gm->setAttribute(Qt::WA_DeleteOnClose);
            membership(gm, chosen());
            gm->popup(group->mapToGlobal(QPoint(0, group->height())));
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
        fillGroups();
        connect(tags, &QToolButton::clicked, this, [this] {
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
        });
        fill();
        showWork();
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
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

private:
    QStringList chosen() const // the marked transcripts, or the one that is open
    {
        QStringList keys;
        for (int i = 0; i < m_list->count(); ++i)
            if (m_list->item(i)->isSelected())
                keys << m_list->item(i)->data(Qt::UserRole).toString();
        if (keys.isEmpty() && !m_key.isEmpty())
            keys << m_key;
        return keys;
    }
    void makeGroup(const QStringList &keys)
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
    /// Every group with a mark for those the transcripts are in.
    void membership(QMenu *m, const QStringList &keys)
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
    void groupMenu(const QPoint &pos)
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
    void listMenu(const QPoint &pos)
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
    void fillGroups()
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
    void exportTogether(bool everything = false)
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
    void exportList(const QString &name, const QList<const SavedTranscript *> &list)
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
        QString path = QFileDialog::getSaveFileName(this, tr("Export %1 transcripts").arg(kept.size()), QDir::home().filePath(safeName(name) + u".txt"_s),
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
    void showWork()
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
    void fill()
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
            std::stable_sort(hits.begin(), hits.end(),
                             [&](auto &a, auto &c) { return title(a)->video.channel.localeAwareCompare(title(c)->video.channel) < 0; });
        int row = 0;
        for (const auto &h : hits) {
            const SavedTranscript &t = *title(h);
            QString text = t.video.title + '\n'_L1
                + QStringList {t.video.channel, t.languageName, QLocale().toString(t.saved.date(), QLocale::ShortFormat)}.join(u" · "_s);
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
    void pictures()
    {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setIcon(QIcon(
                rounded(Thumbs::self().get(m_list->item(i)->data(Qt::UserRole + 2).toString(), {96, 54}, devicePixelRatioF()), {96, 54}, devicePixelRatioF())));
    }
    void show(const QString &key, int line)
    {
        const SavedTranscript *t = Transcripts::self().find(key);
        m_key.clear(); // the note below must not be written to the wrong one
        if (!t)
            return;
        m_title->setText(u"<big><b>%1</b></big><br>%2"_s.arg(
            t->video.title.toHtmlEscaped(),
            QStringList {t->video.channel, t->languageName, tr("%1 lines").arg(t->cues.size())}.join(u" · "_s).toHtmlEscaped()));
        m_lines->clear();
        for (const Cue &c : t->cues) {
            auto *i = new QListWidgetItem(u"%1   %2"_s.arg(Sample::duration(c.start), QString(c.text).replace('\n'_L1, ' '_L1)), m_lines);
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
    void playAt(double s)
    {
        if (const SavedTranscript *t = Transcripts::self().find(m_key)) {
            Video v = t->video;
            v.linkSeconds = s;
            Q_EMIT openVideo(v, false);
        }
    }
    static bool put(const QString &path, const SavedTranscript &t)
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
    void exportOne()
    {
        const SavedTranscript *t = Transcripts::self().find(m_key);
        if (!t)
            return;
        const QString path
            = QFileDialog::getSaveFileName(this, tr("Export transcript"), QDir::home().filePath(safeName(t->video.title) + u".txt"_s),
                                           QStringList {tr("Text (*.txt)"), tr("Text with times (*.times.txt)"), tr("Markdown with links (*.md)"),
                                                        tr("SubRip subtitles (*.srt)"), tr("WebVTT subtitles (*.vtt)")}
                                               .join(u";;"_s));
        if (!path.isEmpty())
            Q_EMIT Library::self().notice(put(path, *t) ? tr("Exported") : tr("Could not write %1").arg(path), {});
    }
    void exportAll()
    {
        if (Transcripts::self().all().isEmpty())
            return;
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Export every transcript to"), QDir::homePath());
        if (dir.isEmpty())
            return;
        bool ok = false;
        const QString kind
            = QInputDialog::getItem(this, tr("Export all"), tr("Format:"), {u"txt"_s, u"times.txt"_s, u"md"_s, u"srt"_s, u"vtt"_s}, 0, false, &ok);
        if (!ok)
            return;
        int n = 0;
        const TranscriptGroup *g = Transcripts::self().group(m_group);
        for (const SavedTranscript &t : Transcripts::self().all()) // never over an existing file
            if (g && !g->keys.contains(t.key()))
                continue;
            else if (const QString path = QDir(dir).filePath(u"%1 [%2].%3"_s.arg(safeName(t.video.title), t.key(), kind)); !QFileInfo::exists(path))
                n += put(path, t);
        Q_EMIT Library::self().notice(tr("Exported %1 transcripts").arg(n), {});
    }
    QWidget *m_work, *m_right;
    QListWidget *m_groups;
    QToolButton *m_exportGroup;
    QString m_group; // a group's id, "-" for none, empty for all
    QLabel *m_workText;
    QProgressBar *m_workBar;
    QString m_key;
    QLineEdit *m_search, *m_inside;
    QComboBox *m_sort;
    QListWidget *m_list, *m_lines;
    QLabel *m_title;
    QPlainTextEdit *m_note;
    QStackedWidget *m_stack;
    EmptyState *m_empty;
};

// ---------------------------------------------------------------- downloads

class DownloadRow : public QWidget
{
public:
    DownloadRow(Download *d, Page *page)
        : m_d(d)
        , m_page(page)
    {
        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(8, 7, 8, 7);
        m_pic = new QLabel;
        m_pic->setFixedSize(144, 81);
        m_pic->setCursor(Qt::PointingHandCursor);
        m_pic->installEventFilter(this);
        row->addWidget(m_pic);
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addStretch();
        auto *title = new QLabel;
        title->setText(u"<b>%1</b>"_s.arg(d->video().title.toHtmlEscaped()));
        title->setToolTip(d->video().title);
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        col->addWidget(title);
        m_about = new QLabel;
        m_about->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_about->setForegroundRole(QPalette::PlaceholderText);
        col->addWidget(m_about);
        m_bar = new QProgressBar;
        m_bar->setRange(0, 1000);
        m_bar->setTextVisible(false);
        m_bar->setMinimumWidth(30);
        m_bar->setMaximumHeight(8);
        col->addWidget(m_bar);
        m_status = new QLabel;
        m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        col->addWidget(m_status);
        col->addStretch();
        row->addSpacing(6);
        row->addLayout(col, 1);
        m_main = flatButton("media-playback-pause", {});
        m_play = flatButton("media-playback-start", {}, tr("Play here"));
        m_folder = flatButton("document-open-folder", {}, tr("Show in folder"));
        m_more = flatButton("overflow-menu", {}, tr("More"));
        if (m_more->icon().isNull())
            m_more->setText(u"⋮"_s);
        for (auto *b : {m_main, m_play, m_folder, m_more})
            row->addWidget(b);
        connect(m_main, &QToolButton::clicked, d, [d] {
            if (d->state() == Download::Active || d->state() == Download::Queued)
                d->pause();
            else {
                d->enqueue();
                Library::self().resumeDownload(d);
            }
        });
        connect(m_play, &QToolButton::clicked, this, [this] { play(); });
        connect(m_folder, &QToolButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_d->file()).path())); });
        connect(m_more, &QToolButton::clicked, this, [this] { menu(m_more->mapToGlobal(QPoint(0, m_more->height()))); });
        connect(d, &Download::changed, this, [this] { refresh(); });
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this](const QString &u) {
            if (u.contains(m_d->video().id))
                picture();
        });
        picture();
        refresh();
    }
    Download *download() const { return m_d; }

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        QWidget::resizeEvent(e);
        m_pic->setVisible(width() >= Metrics::px(420)); // words and buttons matter more
    }
    void contextMenuEvent(QContextMenuEvent *e) override { menu(e->globalPos()); }
    void mouseDoubleClickEvent(QMouseEvent *) override { play(); }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor c = palette().color(underMouse() ? QPalette::Highlight : QPalette::WindowText);
        c.setAlphaF(underMouse() ? 0.14f : 0.05f);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(rect().adjusted(1, 2, -1, -2), 10, 10);
    }
    void mousePressEvent(QMouseEvent *e) override { m_from = e->position().toPoint(); }
    void mouseMoveEvent(QMouseEvent *e) override // a finished file can be dragged into other programs
    {
        if (!(e->buttons() & Qt::LeftButton) || m_d->state() != Download::Done || m_d->missing() || m_d->file().isEmpty()
            || (e->position().toPoint() - m_from).manhattanLength() < QApplication::startDragDistance())
            return;
        auto *drag = new QDrag(this);
        auto *m = new QMimeData;
        m->setUrls({QUrl::fromLocalFile(m_d->file())});
        drag->setMimeData(m);
        drag->setPixmap(m_pic->pixmap());
        drag->exec(Qt::CopyAction);
    }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_pic && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton) {
            play();
            return true;
        }
        return QWidget::eventFilter(o, e);
    }

private:
    void play()
    {
        Video v = m_d->video();
        if (m_d->state() == Download::Done && !m_d->missing() && !m_d->options().audioOnly)
            v.file = m_d->file();
        else if (m_d->state() == Download::Done && !m_d->missing() && !m_d->file().isEmpty()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_d->file()));
            return;
        }
        Q_EMIT m_page->openVideo(v, false);
    }
    void menu(const QPoint &at)
    {
        auto *m = new QMenu(this);
        m->setAttribute(Qt::WA_DeleteOnClose);
        Download *d = m_d;
        const bool there = d->state() == Download::Done && !d->missing() && !d->file().isEmpty();
        connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play here")), &QAction::triggered, this, [this] { play(); });
        QAction *with = m->addAction(Glyphs::theme("document-open"), tr("Open with the default player"));
        with->setEnabled(there);
        connect(with, &QAction::triggered, d, [d] { QDesktopServices::openUrl(QUrl::fromLocalFile(d->file())); });
        QAction *folder = m->addAction(Glyphs::theme("document-open-folder"), tr("Show in folder"));
        folder->setEnabled(there);
        connect(folder, &QAction::triggered, d, [d] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(d->file()).path())); });
        m->addSeparator();
        connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy video link")), &QAction::triggered, d,
                [d] { QGuiApplication::clipboard()->setText(YouTube::url(d->video().id)); });
        connect(m->addAction(Glyphs::theme("folder-download"), tr("Download in another format…")), &QAction::triggered, this,
                [this] { DownloadDialog::ask(m_d->video(), window()); });
        if (d->state() == Download::Failed || d->missing())
            connect(m->addAction(Glyphs::theme("view-refresh"), tr("Download again")), &QAction::triggered, d, [d] {
                d->enqueue();
                Library::self().resumeDownload(d);
            });
        m->addSeparator();
        connect(
            m->addAction(Glyphs::theme("list-remove"), tr("Remove from this list")), &QAction::triggered, d, [d] { Library::self().removeDownload(d); },
            Qt::QueuedConnection);
        QAction *trash = m->addAction(Glyphs::theme("user-trash"), tr("Move the file to the trash"));
        trash->setEnabled(there);
        connect(
            trash, &QAction::triggered, d,
            [d] {
                if (QFile::moveToTrash(d->file()))
                    Library::self().removeDownload(d);
                else
                    Q_EMIT Library::self().notice(tr("The file could not be moved to the trash"), {});
            },
            Qt::QueuedConnection);
        m->popup(at);
    }
    void picture() { m_pic->setPixmap(rounded(Thumbs::self().get(m_d->video().id, {144, 81}, devicePixelRatioF()), {144, 81}, devicePixelRatioF())); }
    void refresh()
    {
        const auto s = m_d->state();
        const QLocale l;
        QStringList about {m_d->video().channel, m_d->options().summary()};
        about.removeAll(QString());
        if (s == Download::Done && !m_d->missing() && !m_d->file().isEmpty())
            about << l.formattedDataSize(QFileInfo(m_d->file()).size());
        else if (m_d->total() > 0)
            about << l.formattedDataSize(qint64(m_d->total()));
        if (s == Download::Done && m_d->finished())
            about << l.toString(QDateTime::fromSecsSinceEpoch(m_d->finished()), QLocale::ShortFormat);
        m_about->setText(about.join(u" · "_s));
        QStringList st;
        switch (s) {
        case Download::Active:
            st << u"%1 %"_s.arg(m_d->progress() * 100, 0, 'f', 1);
            if (m_d->total() > 0)
                st << tr("%1 of %2").arg(l.formattedDataSize(qint64(m_d->got())), l.formattedDataSize(qint64(m_d->total())));
            if (m_d->speed() > 0)
                st << tr("%1/s").arg(l.formattedDataSize(qint64(m_d->speed())));
            if (m_d->left() >= 0)
                st << tr("%1 left").arg(Sample::duration(m_d->left()));
            if (st.size() == 1 && !m_d->detail().isEmpty())
                st << m_d->detail();
            break;
        case Download::Paused:
            st << tr("Paused") << u"%1 %"_s.arg(int(m_d->progress() * 100));
            break;
        case Download::Queued:
            st << tr("Waiting for its turn");
            break;
        case Download::Working:
            st << (m_d->detail().isEmpty() ? tr("Finishing…") : m_d->detail());
            break;
        case Download::Failed:
            st << tr("Failed: %1").arg(m_d->detail());
            break;
        case Download::Done:
            if (m_d->missing())
                st << tr("The file is no longer there");
            break;
        }
        m_status->setText(st.join(u" · "_s));
        m_status->setVisible(!st.isEmpty());
        m_status->setToolTip(s == Download::Failed ? m_d->detail() : QString());
        m_bar->setVisible(s != Download::Done && s != Download::Failed);
        m_bar->setRange(0, s == Download::Working ? 0 : 1000);
        m_bar->setValue(int(m_d->progress() * 1000));
        m_main->setVisible(s != Download::Done && s != Download::Working);
        const bool runs = s == Download::Active || s == Download::Queued;
        m_main->setIcon(Glyphs::theme(runs ? "media-playback-pause" : s == Download::Failed ? "view-refresh" : "media-playback-start"));
        m_main->setToolTip(runs ? tr("Pause") : s == Download::Failed ? tr("Try again") : tr("Resume"));
        const bool there = s == Download::Done && !m_d->missing();
        m_folder->setVisible(there && !m_d->file().isEmpty());
        m_play->setVisible(s == Download::Done);
    }
    Download *m_d;
    Page *m_page;
    QPoint m_from;
    QLabel *m_pic, *m_about, *m_status;
    QProgressBar *m_bar;
    QToolButton *m_main, *m_folder, *m_play, *m_more;
};

class DownloadsPage : public Page
{
public:
    DownloadsPage()
        : Page(tr("Downloads"))
    {
        auto *add = flatButton("list-add", tr("Add links…"), tr("Download from pasted links or a playlist"));
        m_pause = flatButton("media-playback-pause", tr("Pause all"));
        m_resume = flatButton("media-playback-start", tr("Resume all"));
        auto *folder = flatButton("folder-download", tr("Folder"), tr("Open the download folder"));
        auto *more = flatButton("overflow-menu", {}, tr("More"));
        more->setPopupMode(QToolButton::InstantPopup);
        for (auto *b : {add, m_pause, m_resume, folder, more})
            addHeader(b);
        auto *m = new QMenu(more);
        QMenu *at = m->addMenu(tr("At the same time"));
        QMenu *limit = m->addMenu(tr("Speed limit for each"));
        connect(m, &QMenu::aboutToShow, this, [at, limit] {
            at->clear();
            for (int n : {1, 2, 3, 4, 6}) {
                QAction *a = at->addAction(QString::number(n));
                a->setCheckable(true);
                a->setChecked(Download::atOnce() == n);
                connect(a, &QAction::triggered, a, [n] {
                    Download::setAtOnce(n);
                    Library::self().resumeDownload(nullptr);
                });
            }
            limit->clear();
            const std::pair<QString, qint64> steps[] = {{tr("None"), 0},        {u"256 KB/s"_s, 256 << 10}, {u"512 KB/s"_s, 512 << 10},
                                                        {u"1 MB/s"_s, 1 << 20}, {u"2 MB/s"_s, 2 << 20},     {u"5 MB/s"_s, 5 << 20}};
            for (const auto &[t, v] : steps) {
                QAction *a = limit->addAction(t);
                a->setCheckable(true);
                a->setChecked(Download::speedLimit() == v);
                connect(a, &QAction::triggered, a, [v = v] { Download::setSpeedLimit(v); });
            }
        });
        m->addSeparator();
        connect(m->addAction(Glyphs::theme("edit-clear-all"), tr("Clear finished from the list")), &QAction::triggered, this, [] {
            const auto list = Library::self().downloads();
            for (Download *d : list)
                if (d->state() == Download::Done)
                    Library::self().removeDownload(d);
        });
        more->setMenu(m);

        auto *row = new QHBoxLayout;
        row->setContentsMargins(4, 0, 8, 0);
        m_chips = new ChipBar({tr("All"), tr("In progress"), tr("Finished"), tr("Failed")});
        row->addWidget(m_chips, 1);
        m_search = new QLineEdit;
        m_search->setPlaceholderText(tr("Search downloads"));
        m_search->setClearButtonEnabled(true);
        m_search->setMaximumWidth(Metrics::px(190));
        m_search->setMinimumWidth(80);
        row->addWidget(m_search);
        m_sort = new QComboBox;
        m_sort->addItems({tr("Latest first"), tr("Title"), tr("Largest first")});
        row->addWidget(m_sort);
        body()->addLayout(row);
        m_total = new QLabel;
        m_total->setContentsMargins(8, 0, 0, 2);
        m_total->setWordWrap(true);
        m_total->setForegroundRole(QPalette::PlaceholderText);
        body()->addWidget(m_total);
        m_stack = new QStackedWidget;
        m_area = new QScrollArea;
        seeThrough(m_area);
        m_area->setWidgetResizable(true);
        m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_stack->addWidget(m_area);
        m_empty = new EmptyState(u"folder-download"_s, {}, {});
        m_stack->addWidget(m_empty);
        body()->addWidget(m_stack, 1);

        auto &lib = Library::self();
        connect(add, &QToolButton::clicked, this, [this] { addLinks(); });
        connect(m_pause, &QToolButton::clicked, &lib, &Library::pauseDownloads);
        connect(m_resume, &QToolButton::clicked, &lib, &Library::resumeDownloads);
        connect(folder, &QToolButton::clicked, this, [] {
            const QString last = appSettings().value("download/folder").toString();
            QDesktopServices::openUrl(QUrl::fromLocalFile(last.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) : last));
        });
        connect(&lib, &Library::downloadsChanged, this, [this] { fill(); }, Qt::QueuedConnection);
        connect(m_chips, &ChipBar::picked, this, [this] { fill(); });
        connect(m_search, &QLineEdit::textChanged, this, [this] { fill(); });
        connect(m_sort, &QComboBox::currentIndexChanged, this, [this] { fill(); });
        auto *tick = new QTimer(this);
        connect(tick, &QTimer::timeout, this, [this] {
            if (isVisible())
                totals();
        });
        tick->start(1000);
        fill();
    }

private:
    static bool busy(Download *d) { return d->state() != Download::Done && d->state() != Download::Failed; }
    void fill()
    {
        auto list = Library::self().downloads();
        const QString chip = m_chips->current(), words = m_search->text();
        for (Download *d : list) // one that moves to another group is placed anew
            if (!m_watched.contains(d)) {
                m_watched.insert(d);
                connect(d, &QObject::destroyed, this, [this, d] { m_watched.remove(d); });
                connect(d, &Download::changed, this, [this, d, was = int(d->state())]() mutable {
                    const bool moved = (was == Download::Done || was == Download::Failed) != !busy(d);
                    was = d->state();
                    if (moved)
                        QMetaObject::invokeMethod(this, [this] { fill(); }, Qt::QueuedConnection);
                    totals();
                });
            }
        const auto all = list.size();
        list.removeIf([&](Download *d) {
            if (!words.isEmpty() && !(d->video().title + ' '_L1 + d->video().channel).contains(words, Qt::CaseInsensitive))
                return true;
            return (chip == tr("In progress") && !busy(d)) || (chip == tr("Finished") && d->state() != Download::Done)
                || (chip == tr("Failed") && d->state() != Download::Failed);
        });
        if (m_sort->currentIndex() == 1)
            std::stable_sort(list.begin(), list.end(), [](Download *a, Download *b) { return a->video().title.localeAwareCompare(b->video().title) < 0; });
        else if (m_sort->currentIndex() == 2)
            std::stable_sort(list.begin(), list.end(), [](Download *a, Download *b) { return a->total() > b->total(); });
        auto *box = new QWidget;
        auto *col = new QVBoxLayout(box);
        col->setContentsMargins(0, 0, 6, 8);
        col->setSpacing(2);
        const QString names[] = {tr("In progress"), tr("Failed"), tr("Finished")};
        for (int pass = 0; pass < 3; ++pass) {
            bool first = true;
            for (Download *d : std::as_const(list)) {
                if ((busy(d) ? 0 : d->state() == Download::Failed ? 1 : 2) != pass)
                    continue;
                if (first && chip == tr("All")) {
                    auto *h = heading(names[pass], 1.1);
                    h->setContentsMargins(4, col->count() ? 10 : 2, 0, 0);
                    col->addWidget(h);
                }
                first = false;
                col->addWidget(new DownloadRow(d, this));
            }
        }
        col->addStretch();
        m_area->setWidget(box);
        box->setAutoFillBackground(false);
        if (all == 0)
            m_empty->set(u"folder-download"_s, tr("No downloads"), tr("Press the download button of a video, or add links here."));
        else
            m_empty->set(u"search"_s, tr("Nothing here"), tr("No download matches."));
        m_stack->setCurrentIndex(list.isEmpty());
        totals();
    }
    void totals()
    {
        int active = 0, waiting = 0, paused = 0;
        double speed = 0, left = 0, size = 0;
        const auto &list = Library::self().downloads();
        for (Download *d : list) {
            active += d->state() == Download::Active || d->state() == Download::Working;
            waiting += d->state() == Download::Queued;
            paused += d->state() == Download::Paused;
            speed += d->speed();
            if (busy(d) && d->total() > 0)
                left += d->total() - d->got();
            if (d->state() == Download::Done)
                size += d->total() > 0 ? d->total() : 0;
        }
        const QLocale l;
        QStringList t;
        if (active)
            t << tr("%1 downloading").arg(active);
        if (waiting)
            t << tr("%1 waiting").arg(waiting);
        if (speed > 0) {
            t << tr("%1/s").arg(l.formattedDataSize(qint64(speed)));
            if (left > 0)
                t << tr("about %1 left").arg(Sample::duration(left / speed));
        }
        if (size > 0)
            t << tr("%1 downloaded").arg(l.formattedDataSize(qint64(size)));
        const QString dir = appSettings().value("download/folder").toString();
        const QStorageInfo disk(dir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) : dir);
        if (disk.isValid())
            t << tr("%1 free").arg(l.formattedDataSize(disk.bytesAvailable()));
        m_total->setText(t.join(u" · "_s));
        m_pause->setEnabled(active + waiting > 0);
        m_resume->setEnabled(paused > 0);
    }
    /// Links, one per line; a playlist adds all its videos. They use the options of the last download.
    void addLinks()
    {
        auto *d = new QDialog(this);
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->setWindowTitle(tr("Add links"));
        auto *col = new QVBoxLayout(d);
        col->addWidget(new QLabel(tr("YouTube links, one per line:")));
        auto *edit = new QPlainTextEdit;
        edit->setMinimumSize(qMin(440, qMax(260, window()->width() - 80)), 130);
        const QString clip = QGuiApplication::clipboard()->text();
        if (clip.contains("youtu"_L1) && clip.size() < 4000)
            edit->setPlainText(clip.trimmed() + '\n'_L1);
        col->addWidget(edit);
        auto *form = new QHBoxLayout;
        auto *kind = new QComboBox;
        kind->addItem(tr("Video, best"), 0);
        for (int h : {2160, 1440, 1080, 720, 480})
            kind->addItem(tr("Video, up to %1p").arg(h), h);
        kind->addItem(tr("Audio only"), -1);
        kind->setCurrentIndex(3);
        form->addWidget(kind);
        form->addStretch();
        col->addLayout(form);
        auto *ok = new QDialogButtonBox(QDialogButtonBox::Cancel);
        auto *go = ok->addButton(tr("Download"), QDialogButtonBox::AcceptRole);
        col->addWidget(ok);
        connect(ok, &QDialogButtonBox::rejected, d, &QDialog::reject);
        connect(go, &QPushButton::clicked, d, [this, d, edit, kind] {
            DownloadOptions o;
            o.audioOnly = kind->currentData().toInt() < 0;
            o.height = qMax(0, kind->currentData().toInt());
            o.folder = appSettings().value("download/folder", QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)).toString();
            int n = 0;
            const auto lines = edit->toPlainText().split(QRegularExpression(u"\\s+"_s), Qt::SkipEmptyParts);
            for (const QString &line : lines) {
                const Link l = Link::fromUrl(line);
                if (l.kind == Link::Video) {
                    Video v;
                    v.id = l.id;
                    v.title = l.id;
                    Library::self().download(v, o);
                    ++n;
                } else if (l.kind == Link::List) {
                    ++n;
                    YouTube::run({u"--flat-playlist"_s, u"--no-warnings"_s, u"--print"_s, u"%(id)s\t%(title)s\t%(channel)s"_s, u"--"_s,
                                  u"https://www.youtube.com/playlist?list="_s + l.id},
                                 this, [o](const QByteArray &out, const QString &error) {
                                     const auto rows = QString::fromUtf8(out).split('\n'_L1, Qt::SkipEmptyParts);
                                     for (const QString &r : rows) {
                                         Video v;
                                         v.id = r.section('\t'_L1, 0, 0);
                                         v.title = r.section('\t'_L1, 1, 1);
                                         v.channel = r.section('\t'_L1, 2, 2);
                                         if (YouTube::isReal(v.id))
                                             Library::self().download(v, o);
                                     }
                                     if (rows.isEmpty())
                                         Q_EMIT Library::self().notice(tr("The playlist could not be read: %1").arg(error.left(120)), {});
                                 });
                }
            }
            if (n)
                d->accept();
            else
                Q_EMIT Library::self().notice(tr("No YouTube link found"), {});
        });
        d->open();
    }
    QSet<Download *> m_watched;
    QScrollArea *m_area;
    QStackedWidget *m_stack;
    EmptyState *m_empty;
    ChipBar *m_chips;
    QLineEdit *m_search;
    QComboBox *m_sort;
    QLabel *m_total;
    QToolButton *m_pause, *m_resume;
};

// ---------------------------------------------------------------- own comments

/// A saved comment section as a table: search, sort, read and export.
class SavedCommentsView : public QWidget
{
public:
    explicit SavedCommentsView(Page *page)
        : m_page(page)
    {
        auto *col = new QVBoxLayout(this);
        col->setContentsMargins(0, 0, 0, 0);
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
        auto *halt = flatButton("dialog-cancel", tr("Stop and keep"));
        connect(halt, &QToolButton::clicked, this, [] { CommentArchive::self().stop(); });
        wr->addWidget(halt);
        col->addWidget(m_work);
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
        auto *right = new QWidget;
        auto *rc = new QVBoxLayout(right);
        rc->setContentsMargins(6, 0, 4, 6);
        m_title = new QLabel;
        m_title->setWordWrap(true);
        rc->addWidget(m_title);
        auto *tools = new QWidget;
        auto *flow = new FlowLayout(tools, 4);
        auto *play = flatButton("media-playback-start", tr("Open video"));
        auto *out = flatButton("document-export", tr("Export…"));
        auto *shown = flatButton("document-export", tr("Export what is shown…"), tr("Only the comments that match the search"));
        auto *copy = flatButton("edit-copy", tr("Copy"));
        auto *again = flatButton("view-refresh", tr("Save again…"));
        auto *drop = flatButton("edit-delete", tr("Remove"));
        for (auto *b : {play, out, shown, copy, again, drop})
            flow->addWidget(b);
        rc->addWidget(tools);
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
        m_split->addWidget(right);
        m_split->setStretchFactor(1, 1);
        m_split->setSizes({280, 700});
        m_stack = new QStackedWidget;
        m_stack->addWidget(m_split);
        m_stack->addWidget(new EmptyState(u"dialog-messages"_s, tr("No comments saved"),
                                          tr("Press the save button above a video's comments, or right-click any video and choose Save comments.")));
        col->addWidget(m_stack, 1);
        auto &a = CommentArchive::self();
        connect(&a, &CommentArchive::changed, this, [this] { fill(); }, Qt::QueuedConnection);
        connect(&a, &CommentArchive::workChanged, this, [this] { showWork(); }, Qt::QueuedConnection);
        connect(&Thumbs::self(), &Thumbs::arrived, this, [this] { pictures(); });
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
        connect(play, &QToolButton::clicked, this, [this] {
            if (const auto *c = CommentArchive::self().find(m_id))
                Q_EMIT m_page->openVideo(c->video, false);
        });
        connect(out, &QToolButton::clicked, this, [this] { exportThem(false); });
        connect(shown, &QToolButton::clicked, this, [this] { exportThem(true); });
        connect(copy, &QToolButton::clicked, this, [this] {
            QStringList lines;
            for (auto *i : m_tree->selectedItems())
                lines << i->text(1) + u": "_s + i->data(0, Qt::UserRole).toString();
            if (lines.size() < 2)
                if (const auto *c = CommentArchive::self().find(m_id))
                    lines = {QString::fromUtf8(CommentArchive::render(u"txt"_s, *c))};
            QGuiApplication::clipboard()->setText(lines.join(u"\n\n"_s));
            Q_EMIT Library::self().notice(tr("Copied"), {});
        });
        connect(again, &QToolButton::clicked, this, [this] {
            if (const auto *c = CommentArchive::self().find(m_id))
                CommentsDialog::ask(this, c->video);
        });
        connect(drop, &QToolButton::clicked, this, [this] { CommentArchive::self().remove(m_id); });
        fill();
        showWork();
    }
    QSplitter *splitter() const { return m_split; }

private:
    void showWork()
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
    void fill()
    {
        const QString keep = m_id;
        const QSignalBlocker b(m_list);
        m_list->clear();
        int row = 0;
        for (const auto &c : CommentArchive::self().all()) {
            auto *i = new QListWidgetItem(c.video.title + '\n'_L1 + (c.whole ? tr("All %1 comments").arg(c.total()) : tr("%1 comments").arg(c.total()))
                                              + u" · "_s + QLocale().toString(c.saved.date(), QLocale::ShortFormat),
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
    void pictures()
    {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setIcon(QIcon(
                rounded(Thumbs::self().get(m_list->item(i)->data(Qt::UserRole).toString(), {96, 54}, devicePixelRatioF()), {96, 54}, devicePixelRatioF())));
    }
    void show(const QString &id)
    {
        m_id = id;
        build();
    }
    void build()
    {
        m_tree->clear();
        m_text->setPlain({});
        const SavedComments *c = CommentArchive::self().find(m_id);
        if (!c)
            return;
        m_title->setText(u"<big><b>%1</b></big><br>%2"_s.arg(c->video.title.toHtmlEscaped(),
                                                             QStringList {c->video.channel, tr("%1 comments").arg(c->list.size()),
                                                                          tr("%1 replies").arg(c->total() - c->list.size()),
                                                                          QLocale().toString(c->saved, QLocale::ShortFormat)}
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
    bool matches(const QString &author, const QString &text) const
    {
        const auto words = m_search->text().simplified().split(' '_L1, Qt::SkipEmptyParts);
        return std::all_of(words.begin(), words.end(), [&](const QString &w) {
            return w.startsWith('@'_L1) ? author.contains(w, Qt::CaseInsensitive)
                                        : text.contains(w, Qt::CaseInsensitive) || author.contains(w, Qt::CaseInsensitive);
        });
    }
    void filter()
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
    void exportThem(bool shownOnly)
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
    void resizeEvent(QResizeEvent *e) override
    {
        QWidget::resizeEvent(e);
        for (int k = 3; k < 5; ++k)
            m_tree->setColumnHidden(k, width() < Metrics::px(k == 3 ? 560 : 680));
        showWork();
    }
    Page *m_page;
    QString m_id;
    int m_by = -1;
    bool m_down = true;
    QWidget *m_work;
    QLabel *m_workText, *m_title;
    QProgressBar *m_workBar;
    QSplitter *m_split;
    QListWidget *m_list;
    QLineEdit *m_search;
    QTreeWidget *m_tree;
    QScrollArea *m_textArea;
    RichText *m_text;
    QStackedWidget *m_stack;
};

class MyCommentsPage : public Page
{
public:
    MyCommentsPage()
        : Page(tr("Comments"))
    {
        auto *add = flatButton("list-add", tr("Save from a link…"), tr("Save the comments of a video without opening it"));
        connect(add, &QToolButton::clicked, this, [this] { CommentsDialog::askLink(this); });
        addHeader(add);
        auto *chips = new ChipBar({tr("Saved"), tr("Written by you")});
        body()->addWidget(chips);
        auto *saved = new SavedCommentsView(this);
        adaptSplit(saved->splitter(), 200);
        auto *own = new QWidget;
        auto *body_ = new QVBoxLayout(own);
        body_->setContentsMargins(0, 0, 0, 0);
        auto *both = new QStackedWidget;
        both->addWidget(saved);
        both->addWidget(own);
        body()->addWidget(both, 1);
        connect(chips, &ChipBar::picked, this, [this, both, add](const QString &n) {
            both->setCurrentIndex(n == tr("Saved") ? 0 : 1);
            m_search->setVisible(both->currentIndex() == 1);
            add->setVisible(both->currentIndex() == 0);
        });
        m_search = new QLineEdit;
        m_search->setPlaceholderText(tr("Search your comments"));
        m_search->setClearButtonEnabled(true);
        m_search->setFixedWidth(Metrics::px(200));
        addHeader(m_search);
        m_search->hide();
        auto *note = new QLabel(tr("Comments and replies written in GlassTube. Those written elsewhere are on youtube.com, under “Your data”."));
        note->setWordWrap(true);
        note->setContentsMargins(8, 0, 8, 4);
        note->setForegroundRole(QPalette::PlaceholderText);
        body_->addWidget(note);
        m_stack = new QStackedWidget;
        m_area = new QScrollArea;
        seeThrough(m_area);
        m_area->setWidgetResizable(true);
        m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_stack->addWidget(m_area);
        m_stack->addWidget(
            new EmptyState(u"dialog-messages"_s, tr("No comments yet"), tr("What you write under videos is listed here, to find, change or delete.")));
        body_->addWidget(m_stack, 1);
        connect(m_search, &QLineEdit::textChanged, this, [this] { fill(); });
        connect(&Library::self(), &Library::writtenChanged, this, [this] { fill(); }, Qt::QueuedConnection);
        fill();
    }

private:
    void fill()
    {
        auto *box = new QWidget;
        auto *col = new QVBoxLayout(box);
        col->setContentsMargins(6, 0, 8, 8);
        int n = 0;
        const auto list = Library::self().written();
        for (const auto &w : list) {
            if (!m_search->text().isEmpty() && !(w.text + ' '_L1 + w.video.title).contains(m_search->text(), Qt::CaseInsensitive))
                continue;
            ++n;
            auto *item = new QWidget;
            auto *lay = new QVBoxLayout(item);
            lay->setContentsMargins(2, 6, 2, 6);
            auto *head = new QLabel(u"<b>%1</b> <small>%2 · %3</small>"_s.arg(w.video.title.toHtmlEscaped(), w.parent.isEmpty() ? tr("comment") : tr("reply"),
                                                                              QLocale().toString(QDateTime::fromSecsSinceEpoch(w.when), QLocale::ShortFormat)));
            head->setWordWrap(true);
            lay->addWidget(head);
            auto *text = new RichText;
            text->setPlain(w.text);
            lay->addWidget(text);
            auto *edit = new Composer(tr("Change the comment…"), tr("Replace"), false);
            edit->hide();
            lay->addWidget(edit);
            auto *row = new QHBoxLayout;
            auto *open = flatButton("media-playback-start", tr("Open video"));
            auto *change = flatButton("document-edit", tr("Edit…"));
            auto *drop = flatButton("edit-delete", tr("Delete"));
            for (auto *b : {open, change, drop})
                row->addWidget(b);
            row->addStretch();
            lay->addLayout(row);
            connect(open, &QToolButton::clicked, this, [this, v = w.video] { Q_EMIT openVideo(v, false); });
            connect(change, &QToolButton::clicked, edit, [edit, t = w.text] {
                edit->show();
                edit->begin(t);
            });
            connect(edit, &Composer::canceled, edit, &QWidget::hide);
            connect(edit, &Composer::posted, this, [this, w](const QString &t) { CommentActions::replace(this, w.video, w.id, w.parent, t, {}); });
            connect(drop, &QToolButton::clicked, this, [this, w] { CommentActions::remove(this, w.video.id, w.id, {}); });
            col->addWidget(item);
        }
        col->addStretch();
        m_area->setWidget(box);
        box->setAutoFillBackground(false);
        m_stack->setCurrentIndex(n == 0);
    }
    QLineEdit *m_search;
    QScrollArea *m_area;
    QStackedWidget *m_stack;
};

Page *createToolPage(const QString &section)
{
    if (section == "Transcripts"_L1)
        return new TranscriptsPage;
    if (section == "Downloads"_L1)
        return new DownloadsPage;
    if (section == "Comments"_L1)
        return new MyCommentsPage;
    if (section == "Notes"_L1)
        return new NotesPage;
    return nullptr;
}

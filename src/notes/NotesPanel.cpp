// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "notes/NotesPanel.h"

#include "library/Library.h"
#include "notes/NoteEditor.h"
#include "notes/NoteRow.h"
#include "settings/Settings.h"
#include "theme/Glyphs.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"
#include "widgets/SeeThrough.h"

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

NotesPanel::NotesPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(0, 6, 0, 0);
    col->setSpacing(4);
    addHeader(col);
    addEditor(col);
    addList(col);
}

/// A new note, finding notes, and the menu.
void NotesPanel::addHeader(QVBoxLayout *col)
{
    auto *head = new QHBoxLayout;
    head->setSpacing(2);
    m_add = flatButton("list-add", tr("New note"), tr("Write a note at this moment (N)"));
    connect(m_add, &QToolButton::clicked, this, [this] { write(m_now ? m_now() : 0); });
    head->addWidget(m_add);
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(tr("Find in notes"));
    m_filter->setClearButtonEnabled(true);
    head->addWidget(m_filter, 1);
    auto *more = flatButton("overflow-menu", {}, tr("More"));
    if (more->icon().isNull())
        more->setText(u"⋮"_s);
    more->setPopupMode(QToolButton::InstantPopup);
    auto *m = new QMenu(more);
    connect(m->addAction(Glyphs::theme("edit-copy"), tr("Copy these notes")), &QAction::triggered, this, [this] {
        QGuiApplication::clipboard()->setText(Notes::plain(Notes::self().of(m_video.id)));
        Q_EMIT Library::self().notice(tr("Copied"), {});
    });
    connect(m->addAction(Glyphs::theme("document-export"), tr("Export these notes…")), &QAction::triggered, this, [this] {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Export notes"), dir + u"/"_s + QString(m_video.title).replace('/'_L1, '_'_L1) + u" notes.md"_s, tr("Markdown (*.md);;Text (*.txt)"));
        if (path.isEmpty())
            return;
        const auto list = Notes::self().of(m_video.id);
        QSaveFile f(path);
        if (f.open(QIODevice::WriteOnly) && f.write((path.endsWith(".txt"_L1) ? Notes::plain(list) : Notes::markdown(list)).toUtf8()) >= 0 && f.commit())
            Q_EMIT Library::self().notice(tr("Notes saved"), {});
    });
    m->addSeparator();
    QAction *pause = m->addAction(tr("Pause while I write"));
    pause->setCheckable(true);
    pause->setChecked(Settings::Notes::pauseWhileWriting.get());
    connect(pause, &QAction::toggled, this, [](bool on) { Settings::Notes::pauseWhileWriting.set(on); });
    connect(m->addAction(Glyphs::theme("document-edit"), tr("All my notes")), &QAction::triggered, this, [this] { Q_EMIT openSection(u"Notes"_s); });
    more->setMenu(m);
    head->addWidget(more);
    col->addLayout(head);
}

/// Writing a new note; saving it pauses no more and keeps its color for the next.
void NotesPanel::addEditor(QVBoxLayout *col)
{
    m_editor = new NoteEditor;
    m_editor->hide();
    col->addWidget(m_editor);
    connect(m_editor, &NoteEditor::canceled, this, [this] {
        m_editor->hide();
        Q_EMIT writingChanged(false);
        if (m_dirty)
            fill();
    });
    connect(m_editor, &NoteEditor::saved, this, [this](const Note &n) {
        m_editor->hide();
        Note x = n;
        x.video = m_video;
        Notes::self().add(x);
        Settings::Notes::lastColor.set(n.color); // the next one starts in the same color
        Q_EMIT writingChanged(false);
    });
}

void NotesPanel::addList(QVBoxLayout *col)
{
    m_stack = new QStackedWidget;
    m_area = new QScrollArea;
    seeThrough(m_area);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_stack->addWidget(m_area);
    m_stack->addWidget(new EmptyState(u"document-edit"_s, tr("No notes yet"), tr("Press N while watching to write one at that moment.")));
    col->addWidget(m_stack, 1);
    connect(m_filter, &QLineEdit::textChanged, this, &NotesPanel::apply);
    connect(
        &Notes::self(), &Notes::changed, this,
        [this] {
            if (std::any_of(m_rows.begin(), m_rows.end(), [](NoteRow *r) { return r->editing(); }))
                m_dirty = true; // not under the hands of someone writing
            else
                fill();
        },
        Qt::QueuedConnection);
}

void NotesPanel::setVideo(const Video &v, std::function<double()> now)
{
    m_now = std::move(now);
    if (v.id == m_video.id) {
        m_video = v;
        return;
    }
    m_video = v;
    m_pos = -1;
    if (m_editor->isVisible()) {
        m_editor->hide();
        Q_EMIT writingChanged(false);
    }
    m_filter->clear();
    fill();
}

bool NotesPanel::writing() const
{
    return m_editor->isVisible();
}

void NotesPanel::write(double at)
{
    Note n;
    n.video = m_video;
    n.time = qMax(0.0, at);
    n.color = Settings::Notes::lastColor.get();
    m_editor->begin(n, m_now);
    const bool was = m_editor->isVisible();
    m_editor->show();
    m_editor->edit()->setFocus();
    if (!was)
        Q_EMIT writingChanged(true);
}

void NotesPanel::fill()
{
    m_dirty = false;
    auto *box = new QWidget;
    m_col = new QVBoxLayout(box);
    m_col->setContentsMargins(0, 0, 6, 6);
    m_col->setSpacing(2);
    m_rows.clear();
    for (const Note &n : Notes::self().of(m_video.id)) {
        auto *r = new NoteRow(n);
        connect(r, &NoteRow::seek, this, &NotesPanel::seek);
        connect(r, &NoteRow::tagClicked, this, [this](const QString &t) { m_filter->setText(u"#"_s + t); });
        m_col->addWidget(r);
        m_rows << r;
    }
    m_col->addStretch();
    const int at = m_area->verticalScrollBar()->value();
    m_area->setWidget(box); // the last one goes
    box->setAutoFillBackground(false);
    m_area->verticalScrollBar()->setValue(at);
    m_pos = -1;
    apply();
}

void NotesPanel::apply()
{
    int shown = 0;
    for (NoteRow *r : std::as_const(m_rows)) {
        r->setVisible(r->matches(m_filter->text()));
        shown += r->isVisibleTo(m_area->widget());
    }
    m_stack->setCurrentIndex(m_rows.isEmpty() ? 1 : 0);
    if (m_now)
        setPosition(m_now());
}

void NotesPanel::setPosition(double seconds)
{
    // The note of the part playing now: the last one it has passed, for as long as the next one has not come.
    NoteRow *current = nullptr;
    for (NoteRow *r : std::as_const(m_rows))
        if (r->note().time <= seconds + 0.25)
            current = r;
    const bool moved = qAbs(seconds - m_pos) > 0.2;
    m_pos = seconds;
    for (NoteRow *r : std::as_const(m_rows))
        r->setCurrent(r == current);
    if (current && moved && isVisible() && !m_area->underMouse()) { // up and down only
        auto *bar = m_area->verticalScrollBar();
        const int y = current->mapTo(m_area->widget(), QPoint()).y(), h = m_area->viewport()->height();
        if (y < bar->value() + 10 || y + qMin(current->height(), h - 20) > bar->value() + h - 10)
            bar->setValue(y - 30);
    }
}

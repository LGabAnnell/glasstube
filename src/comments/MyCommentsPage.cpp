// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "comments/MyCommentsPage.h"

#include "comments/CommentsDialog.h"
#include "comments/CommentsPanel.h"
#include "comments/Composer.h"
#include "comments/SavedCommentsView.h"
#include "downloads/DownloadDialog.h"
#include "downloads/DownloadRow.h"
#include "downloads/DownloadsPage.h"
#include "library/Library.h"
#include "notes/NotesPage.h"
#include "theme/Metrics.h"
#include "transcripts/TranscriptMenu.h"
#include "transcripts/TranscriptsPage.h"
#include "widgets/ChipBar.h"
#include "widgets/EmptyState.h"
#include "widgets/FlatButton.h"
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

MyCommentsPage::MyCommentsPage()
    : Page(tr("Comments"))
{
    auto *add = flatButton("list-add", tr("Save From a Link…"), tr("Save the comments of a video without opening it"));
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

void MyCommentsPage::fill()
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

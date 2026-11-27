// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "downloads/DownloadRow.h"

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
#include "transcripts/TranscriptsPage.h"
#include "widgets/FlatButton.h"
#include "widgets/Pictures.h"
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

DownloadRow::DownloadRow(Download *d, Page *page)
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
    m_play = flatButton("media-playback-start", {}, tr("Play Here"));
    m_folder = flatButton("document-open-folder", {}, tr("Show in Folder"));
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
    connect(&Thumbnails::self(), &Thumbnails::arrived, this, [this](const QString &u) {
        if (u.contains(m_d->video().id))
            picture();
    });
    picture();
    refresh();
}

void DownloadRow::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_pic->setVisible(width() >= Metrics::px(420)); // words and buttons matter more
}

void DownloadRow::contextMenuEvent(QContextMenuEvent *e)
{
    menu(e->globalPos());
}

void DownloadRow::mouseDoubleClickEvent(QMouseEvent *)
{
    play();
}

void DownloadRow::enterEvent(QEnterEvent *)
{
    update();
}

void DownloadRow::leaveEvent(QEvent *)
{
    update();
}

void DownloadRow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor c = palette().color(underMouse() ? QPalette::Highlight : QPalette::WindowText);
    c.setAlphaF(underMouse() ? 0.14f : 0.05f);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(rect().adjusted(1, 2, -1, -2), 10, 10);
}

void DownloadRow::mousePressEvent(QMouseEvent *e)
{
    m_from = e->position().toPoint();
}

void DownloadRow::mouseMoveEvent(QMouseEvent *e) // a finished file can be dragged into other programs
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

bool DownloadRow::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_pic && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton) {
        play();
        return true;
    }
    return QWidget::eventFilter(o, e);
}

void DownloadRow::play()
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

void DownloadRow::menu(const QPoint &at)
{
    auto *m = new QMenu(this);
    m->setAttribute(Qt::WA_DeleteOnClose);
    Download *d = m_d;
    const bool there = d->state() == Download::Done && !d->missing() && !d->file().isEmpty();
    connect(m->addAction(Glyphs::theme("media-playback-start"), tr("Play Here")), &QAction::triggered, this, [this] { play(); });
    QAction *with = m->addAction(Glyphs::theme("document-open"), tr("Open with the default player"));
    with->setEnabled(there);
    connect(with, &QAction::triggered, d, [d] { QDesktopServices::openUrl(QUrl::fromLocalFile(d->file())); });
    QAction *folder = m->addAction(Glyphs::theme("document-open-folder"), tr("Show in Folder"));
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

void DownloadRow::picture()
{
    m_pic->setPixmap(Pictures::rounded(Thumbnails::self().get(m_d->video().id, {144, 81}, devicePixelRatioF()), {144, 81}, devicePixelRatioF()));
}

void DownloadRow::refresh()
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
            st << tr("%1 left").arg(Duration::clock(m_d->left()));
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
    m_main->setToolTip(runs ? tr("Pause") : s == Download::Failed ? tr("Try Again") : tr("Resume"));
    const bool there = s == Download::Done && !m_d->missing();
    m_folder->setVisible(there && !m_d->file().isEmpty());
    m_play->setVisible(s == Download::Done);
}

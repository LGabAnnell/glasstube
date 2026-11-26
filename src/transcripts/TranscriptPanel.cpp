// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "transcripts/TranscriptPanel.h"

#include "library/Library.h"
#include "model/Duration.h"
#include "theme/Glyphs.h"
#include "transcripts/Transcripts.h"
#include "widgets/FileNames.h"
#include "widgets/FlatButton.h"
#include "widgets/SeeThrough.h"

#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

TranscriptPanel::TranscriptPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(6, 8, 0, 0);
    auto *top = new QHBoxLayout;
    m_language = new QComboBox;
    m_language->setToolTip(tr("Transcript language"));
    m_language->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_language->setMinimumContentsLength(10);
    top->addWidget(m_language, 1);
    m_stamps = flatButton("clock", {}, tr("Include times when copying"));
    m_stamps->setCheckable(true);
    m_stamps->setChecked(true);
    m_copy = flatButton("edit-copy", {}, tr("Copy transcript"));
    m_save = flatButton("document-save", {}, tr("Save transcript…"));
    m_keep = flatButton("bookmark-new", {}, tr("Keep in Transcripts"));
    m_keep->setCheckable(true);
    connect(m_keep, &QToolButton::clicked, this, &TranscriptPanel::keep);

    connect(&Transcripts::self(), &Transcripts::changed, this, &TranscriptPanel::kept);
    for (auto *b : {m_keep, m_stamps, m_copy, m_save})
        top->addWidget(b);
    col->addLayout(top);
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(tr("Search transcript"));
    m_filter->setClearButtonEnabled(true);
    col->addWidget(m_filter);
    m_message = new QLabel;
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    m_message->setForegroundRole(QPalette::PlaceholderText);
    col->addWidget(m_message);
    m_list = new QListWidget;
    seeThrough(m_list);
    m_list->setWordWrap(true);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSpacing(1);
    col->addWidget(m_list, 1);

    connectControls();
    message({});
}

/// A click plays from that line, unless reading without a video; the filter hides other lines.
void TranscriptPanel::connectControls()
{
    const auto jump = [this](QListWidgetItem *i) { Q_EMIT seek(i->data(Qt::UserRole).toDouble()); };
    connect(m_list, &QListWidget::itemClicked, this, [this, jump](QListWidgetItem *i) {
        if (!m_reading)
            jump(i);
    });
    connect(m_list, &QListWidget::itemActivated, this, jump);
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
        for (int i = 0; i < m_list->count(); ++i)
            m_list->item(i)->setHidden(!t.isEmpty() && !m_list->item(i)->text().contains(t, Qt::CaseInsensitive));
    });
    connect(m_language, &QComboBox::currentIndexChanged, this, [this] {
        if (isVisible())
            load();
    });
    connect(m_copy, &QToolButton::clicked, this, &TranscriptPanel::copy);

    connect(m_save, &QToolButton::clicked, this, &TranscriptPanel::saveToFile);
}

/// Kept, it is listed in Transcripts, in the language shown; unkept, it goes from there.
void TranscriptPanel::keep(bool on)
{
    const QString lang = m_language->currentData().toString();
    if (on)
        Transcripts::self().save(m_video, lang, m_language->currentText(), m_cues);
    else
        for (const auto &t : Transcripts::self().all())
            if (t.video.id == m_id && t.language == lang) {
                Transcripts::self().remove(t.key());
                break;
            }
    kept();
}

/// The marked lines, or everything; with times if the clock button is on.
void TranscriptPanel::copy()
{
    QList<Cue> some;
    if (m_reading)
        for (int i = 0; i < m_list->count() && i < m_cues.size(); ++i)
            if (m_list->item(i)->isSelected() && !m_list->item(i)->isHidden())
                some << m_cues[i];
    const bool part = some.size() > 1;
    QGuiApplication::clipboard()->setText(YouTube::render(part ? some : m_cues, m_stamps->isChecked() ? YouTube::Timestamps : YouTube::Plain));
    Q_EMIT Library::self().notice(part ? tr("%1 lines copied").arg(some.size()) : tr("Transcript copied"), {});
}

/// As text, with or without times, or as subtitles; the kind of file follows the filter or the name typed.
void TranscriptPanel::saveToFile()
{
    QString filter;
    const QString txt = tr("Text (*.txt)"), timed = tr("Text with times (*.txt)"), srt = tr("SubRip subtitles (*.srt)"), vtt = tr("WebVTT subtitles (*.vtt)");
    QString path
        = QFileDialog::getSaveFileName(this, tr("Save transcript"), QDir::home().filePath(FileNames::safe(m_title) + u".txt"_s),
                                       QStringList {m_stamps->isChecked() ? timed : txt, m_stamps->isChecked() ? txt : timed, srt, vtt}.join(u";;"_s), &filter);
    if (path.isEmpty())
        return;
    auto format = filter == srt ? YouTube::Srt : filter == vtt ? YouTube::Vtt : filter == timed ? YouTube::Timestamps : YouTube::Plain;
    if (path.endsWith(".srt"_L1, Qt::CaseInsensitive))
        format = YouTube::Srt;
    else if (path.endsWith(".vtt"_L1, Qt::CaseInsensitive))
        format = YouTube::Vtt;
    QSaveFile f(path);
    const bool ok = f.open(QIODevice::WriteOnly) && f.write(YouTube::render(m_cues, format).toUtf8()) >= 0 && f.commit();
    Q_EMIT Library::self().notice(ok ? tr("Transcript saved") : tr("Could not save: %1").arg(f.errorString()), {});
}

void TranscriptPanel::setReading()
{
    m_reading = true;
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setToolTip(tr("Mark lines to copy only those. Double-click plays from there."));
    m_copy->setText(tr("Copy"));
    m_copy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_copy->setToolTip(tr("Copy the marked lines, or everything"));
    m_copy->setShortcut(QKeySequence::Copy);
}

void TranscriptPanel::wait(const QString &text)
{
    const QSignalBlocker b(m_language);
    m_loaded.clear();
    m_cues.clear();
    m_list->clear();
    m_language->clear();
    m_language->setEnabled(false);
    message(text);
}

void TranscriptPanel::kept()
{
    const bool on = Transcripts::self().has(m_id, m_language->currentData().toString());
    m_keep->setChecked(on);
    m_keep->setIcon(Glyphs::theme(on ? "bookmark-remove" : "bookmark-new", "bookmark-new"));
    m_keep->setToolTip(on ? tr("Kept in Transcripts") : tr("Keep in Transcripts"));
}

void TranscriptPanel::message(const QString &t)
{
    m_keep->setEnabled(!m_cues.isEmpty());
    kept();
    m_message->setText(t);
    m_message->setVisible(!t.isEmpty());
    m_list->setVisible(t.isEmpty());
    for (auto *b : {m_copy, m_save})
        b->setEnabled(!m_cues.isEmpty());
}

void TranscriptPanel::setInfo(const VideoInfo &info)
{
    const QSignalBlocker b(m_language);
    m_id = info.video.id;
    m_video = info.video;
    m_title = info.video.title;
    m_loaded.clear();
    m_cues.clear();
    m_list->clear();
    m_language->clear();
    for (auto it = info.subtitles.cbegin(); it != info.subtitles.cend(); ++it) {
        m_language->addItem(it.value(), it.key());
    }
    m_language->setCurrentIndex(qMax(0, m_language->findData(YouTube::bestTranscript(info.subtitles))));
    m_language->setEnabled(m_language->count() > 1);
    message(info.subtitles.isEmpty() ? tr("This video has no transcript.") : QString());
    if (isVisible())
        load();
    else if (!m_reading && Transcripts::automatic() && !info.subtitles.isEmpty()) // quietly, once the video is under way
        QTimer::singleShot(20000, this, [this, id = m_id] {
            if (id == m_id && !Transcripts::self().has(m_id, m_language->currentData().toString()))
                load();
        });
}

void TranscriptPanel::load()
{
    const QString lang = m_language->currentData().toString(), key = m_id + '/'_L1 + lang;
    if (lang.isEmpty() || key == m_loaded)
        return;
    m_loaded = key;
    m_cues.clear();
    m_list->clear();
    message(tr("Loading transcript…"));
    const int request = ++m_request;
    YouTube::transcript(m_id, lang, this, [this, request](const QList<Cue> &cues, const QString &error) {
        if (request != m_request)
            return; // another video or language since
        m_cues = cues;
        fill();
        if (!m_reading && Transcripts::automatic() && !Transcripts::self().has(m_id, m_language->currentData().toString())) // of what is watched
            Transcripts::self().save(m_video, m_language->currentData().toString(), m_language->currentText(), m_cues, true);
        if (cues.isEmpty())
            m_loaded.clear(); // showing the tab again retries
        message(cues.isEmpty() ? error : QString());
    });
}

void TranscriptPanel::fill()
{
    m_list->clear();
    m_at = -1;
    for (const Cue &c : std::as_const(m_cues)) {
        auto *i = new QListWidgetItem(u"%1   %2"_s.arg(Duration::clock(c.start), QString(c.text).replace('\n'_L1, ' '_L1)), m_list);
        i->setData(Qt::UserRole, c.start);
    }
}

void TranscriptPanel::setPosition(double s)
{
    int at = -1;
    for (int i = 0; i < m_cues.size() && m_cues[i].start <= s; ++i)
        at = i;
    if (at == m_at || m_list->count() != m_cues.size())
        return;
    m_at = at;
    const QSignalBlocker b(m_list);
    m_list->setCurrentRow(at);
    if (at >= 0 && !m_list->underMouse() && m_filter->text().isEmpty())
        m_list->scrollToItem(m_list->item(at), QAbstractItemView::PositionAtCenter);
}

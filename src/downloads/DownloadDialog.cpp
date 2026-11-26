// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "downloads/DownloadDialog.h"

#include "library/Library.h"
#include "settings/Settings.h"
#include "theme/Glass.h"
#include "theme/Glyphs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>
using namespace Qt::StringLiterals;

DownloadDialog::DownloadDialog(const VideoInfo &info, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Download"));
    Glass::install(this, parent && Glass::of(parent) && Glass::of(parent)->active());
    auto *col = new QVBoxLayout(this);
    auto *title = new QLabel(info.video.title);
    QFont f = title->font();
    f.setBold(true);
    title->setFont(f);
    title->setWordWrap(true);
    title->setMinimumWidth(qMin(420, parent ? qMax(260, parent->window()->width() - 60) : 420));
    col->addWidget(title);

    m_kind = new QTabBar;
    m_kind->setDocumentMode(true);
    m_kind->setDrawBase(false);
    m_kind->addTab(Glyphs::theme("video-x-generic"), tr("Video"));
    m_kind->addTab(Glyphs::theme("audio-x-generic"), tr("Audio only"));
    col->addWidget(m_kind);

    col->addWidget(buildVideoOptions());
    col->addWidget(buildAudioOptions());
    col->addLayout(buildCommonOptions());
    m_note = new QLabel;
    m_note->setForegroundRole(QPalette::PlaceholderText);
    m_note->setWordWrap(true);
    col->addWidget(m_note);
    col->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_ok = buttons->addButton(tr("Download"), QDialogButtonBox::AcceptRole);
    m_ok->setIcon(Glyphs::theme("folder-download"));
    col->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    restoreChoices();
    for (auto *c : {m_quality, m_container, m_codec, m_audio})
        connect(c, &QComboBox::currentIndexChanged, this, &DownloadDialog::refresh);
    connect(m_kind, &QTabBar::currentChanged, this, &DownloadDialog::refresh);
    connect(m_folder, &QLineEdit::textChanged, this, &DownloadDialog::refresh);
    setInfo(info, {});
}

/// Quality, container, codec and subtitles: for a download with a picture.
QWidget *DownloadDialog::buildVideoOptions()
{
    m_videoBox = new QWidget;
    auto *vf = new QFormLayout(m_videoBox);
    vf->setContentsMargins(0, 0, 0, 0);
    m_quality = new QComboBox;
    m_container = new QComboBox;
    m_container->addItem(tr("MP4: plays everywhere"), u"mp4"_s);
    m_container->addItem(tr("MKV: keeps everything"), u"mkv"_s);
    m_container->addItem(tr("WebM: open formats"), u"webm"_s);
    m_codec = new QComboBox;
    vf->addRow(tr("Quality:"), m_quality);
    vf->addRow(tr("Format:"), m_container);
    vf->addRow(tr("Codec:"), m_codec);
    m_subs = new QListWidget;
    m_subs->setMaximumHeight(110);
    vf->addRow(tr("Subtitles:"), m_subs);
    m_embedSubs = new QCheckBox(tr("Put subtitles inside the file"));
    vf->addRow(QString(), m_embedSubs);
    return m_videoBox;
}

QWidget *DownloadDialog::buildAudioOptions()
{
    m_audioBox = new QWidget;
    auto *af = new QFormLayout(m_audioBox);
    af->setContentsMargins(0, 0, 0, 0);
    m_audio = new QComboBox;
    m_audio->addItem(tr("M4A (AAC): original, no conversion"), u"m4a"_s);
    m_audio->addItem(tr("Opus: original, best quality"), u"opus"_s);
    m_audio->addItem(tr("MP3: converted, plays everywhere"), u"mp3"_s);
    m_audio->addItem(tr("FLAC: converted, large, no quality gain"), u"flac"_s);
    m_audio->addItem(tr("WAV: converted, very large"), u"wav"_s);
    af->addRow(tr("Format:"), m_audio);
    return m_audioBox;
}

/// What goes into the file besides the video, and where it is saved.
QLayout *DownloadDialog::buildCommonOptions()
{
    auto *common = new QFormLayout;
    m_meta = new QCheckBox(tr("Add title, channel and chapters"));
    m_thumb = new QCheckBox(tr("Add the thumbnail as cover"));
    m_thumbFile = new QCheckBox(tr("Also save the thumbnail as a picture"));
    m_thumbFile->setToolTip(tr("The largest one there is, as a JPEG beside the video"));
    m_sponsor = new QCheckBox(tr("Cut out sponsors and self-promotion (SponsorBlock)"));
    common->addRow(m_meta);
    common->addRow(m_thumb);
    common->addRow(m_thumbFile);
    common->addRow(m_sponsor);
    common->addRow(tr("Save to:"), buildFolderRow());
    return common;
}

QLayout *DownloadDialog::buildFolderRow()
{
    auto *folder = new QHBoxLayout;
    m_folder = new QLineEdit;
    auto *browse = new QToolButton;
    browse->setIcon(Glyphs::theme("document-open-folder", "folder-open"));
    browse->setToolTip(tr("Choose a folder"));
    connect(browse, &QToolButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Save to"), m_folder->text());
        if (!d.isEmpty())
            m_folder->setText(d);
    });
    folder->addWidget(m_folder);
    folder->addWidget(browse);
    return folder;
}

/// The choices of the last download.
void DownloadDialog::restoreChoices()
{
    const auto pick = [](QComboBox *c, const QString &v) { c->setCurrentIndex(qMax(0, c->findData(v))); };
    m_kind->setCurrentIndex(Settings::Downloads::audioOnly.get());
    pick(m_container, Settings::Downloads::container.get());
    pick(m_audio, Settings::Downloads::audioFormat.get());
    m_embedSubs->setChecked(Settings::Downloads::embedSubtitles.get());
    m_meta->setChecked(Settings::Downloads::metadata.get());
    m_thumb->setChecked(Settings::Downloads::thumbnailCover.get());
    m_thumbFile->setChecked(Settings::Downloads::thumbnailFile.get());
    m_sponsor->setChecked(Settings::Downloads::removeSponsors.get());
    m_folder->setText(Settings::Downloads::downloadFolder());
}

void DownloadDialog::setInfo(const VideoInfo &info, const QString &error)
{
    m_info = info;
    m_ready = !info.heights.isEmpty();
    m_quality->clear();
    m_quality->addItem(tr("Best available"), 0);
    for (int h : info.heights)
        m_quality->addItem(h >= 2160 ? tr("%1p (4K)").arg(h) : u"%1p"_s.arg(h), h);
    const int want = Settings::Downloads::height.get();
    int at = 0;
    for (int i = 1; i < m_quality->count() && want > 0; ++i)
        if (m_quality->itemData(i).toInt() <= want) {
            at = i;
            break;
        }
    m_quality->setCurrentIndex(at);
    m_codec->clear();
    m_codec->addItem(tr("Any"), QString());
    for (const QString &c : info.codecs)
        m_codec->addItem(c, c);
    m_subs->clear();
    for (auto it = info.subtitles.cbegin(); it != info.subtitles.cend(); ++it) {
        auto *i = new QListWidgetItem(it.value(), m_subs);
        i->setData(Qt::UserRole, it.key());
        i->setFlags(i->flags() | Qt::ItemIsUserCheckable);
        i->setCheckState(Qt::Unchecked);
    }
    m_subs->setVisible(m_subs->count() > 0);
    static_cast<QFormLayout *>(m_videoBox->layout())->labelForField(m_subs)->setVisible(m_subs->count() > 0);
    m_embedSubs->setVisible(m_subs->count() > 0);
    refresh();
    if (!error.isEmpty())
        m_note->setText(error);
    else if (!m_ready)
        m_note->setText(tr("Looking up available formats…"));
}

void DownloadDialog::refresh()
{
    const bool audio = m_kind->currentIndex() == 1;
    m_videoBox->setVisible(!audio);
    m_audioBox->setVisible(audio);
    m_ok->setEnabled(m_ready && !m_folder->text().trimmed().isEmpty());
    QString note;
    const int h = m_quality->currentData().toInt();
    const qint64 size = h ? m_info.sizes.value(h) : (m_info.sizes.isEmpty() ? 0 : m_info.sizes.last());
    if (!audio && size > 0)
        note = tr("About %1.").arg(QLocale().formattedDataSize(size));
    if (!audio && m_container->currentData() == u"mp4"_s && h > 1080 && m_codec->currentData().toString() == "H.264"_L1)
        note += tr(" YouTube has no H.264 above 1080p, so another codec may be used.");
    if (!audio && m_container->currentData() == u"webm"_s && m_codec->currentData().toString() == "H.264"_L1)
        note += tr(" WebM cannot hold H.264; VP9 or AV1 will be used.");
    m_note->setText(note.trimmed());
    adjustSize();
}

DownloadOptions DownloadDialog::options() const
{
    DownloadOptions o;
    o.audioOnly = m_kind->currentIndex() == 1;
    o.height = m_quality->currentData().toInt();
    o.container = m_container->currentData().toString();
    o.codec = m_codec->currentData().toString();
    o.audioFormat = m_audio->currentData().toString();
    for (int i = 0; i < m_subs->count(); ++i)
        if (m_subs->item(i)->checkState() == Qt::Checked)
            o.subtitles << m_subs->item(i)->data(Qt::UserRole).toString();
    o.embedSubtitles = m_embedSubs->isChecked();
    o.metadata = m_meta->isChecked();
    o.thumbnail = m_thumb->isChecked();
    o.thumbnailFile = m_thumbFile->isChecked();
    o.removeSponsors = m_sponsor->isChecked();
    o.folder = m_folder->text().trimmed();
    return o;
}

void DownloadDialog::ask(const Video &v, QWidget *parent, const VideoInfo *known)
{
    const bool real = YouTube::isReal(v.id);
    VideoInfo info = known ? *known : real ? VideoInfo() : YouTube::sample(v);
    info.video = v;
    auto *d = new DownloadDialog(info, parent);
    d->setAttribute(Qt::WA_DeleteOnClose);
    if (real && info.heights.isEmpty())
        YouTube::info(v.id, d, [d](const VideoInfo &i, const QString &error) { d->setInfo(i, error); });
    connect(d, &QDialog::accepted, d, [d, v] {
        const DownloadOptions o = d->options();
        Settings::Downloads::audioOnly.set(o.audioOnly);
        Settings::Downloads::height.set(o.height);
        Settings::Downloads::container.set(o.container);
        Settings::Downloads::audioFormat.set(o.audioFormat);
        Settings::Downloads::embedSubtitles.set(o.embedSubtitles);
        Settings::Downloads::metadata.set(o.metadata);
        Settings::Downloads::thumbnailCover.set(o.thumbnail);
        Settings::Downloads::thumbnailFile.set(o.thumbnailFile);
        Settings::Downloads::removeSponsors.set(o.removeSponsors);
        Settings::Downloads::folder.set(o.folder);
        Library::self().download(v, o);
    });
    d->open();
}

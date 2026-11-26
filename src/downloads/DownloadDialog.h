// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "downloads/Downloader.h"
#include "downloads/DownloadOptions.h"

#include <QDialog>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QTabBar;

/// Choosing what to download of a video: quality, format, subtitles and what goes into the file.
class DownloadDialog : public QDialog
{
    Q_OBJECT
public:
    DownloadDialog(const VideoInfo &info, QWidget *parent);
    /// Opens the dialog, fetching the video's formats first when needed.
    static void ask(const Video &v, QWidget *parent, const VideoInfo *known = nullptr);
    DownloadOptions options() const;
    void setInfo(const VideoInfo &info, const QString &error);

private:
    QWidget *buildVideoOptions();
    QWidget *buildAudioOptions();
    class QLayout *buildCommonOptions();
    QLayout *buildFolderRow();
    void restoreChoices();
    void refresh();
    VideoInfo m_info;
    QTabBar *m_kind;
    QWidget *m_videoBox, *m_audioBox;
    QComboBox *m_quality, *m_container, *m_codec, *m_audio;
    QListWidget *m_subs;
    QCheckBox *m_embedSubs, *m_meta, *m_thumb, *m_thumbFile, *m_sponsor;
    QLineEdit *m_folder;
    QLabel *m_note;
    class QPushButton *m_ok;
    bool m_ready = true;
};

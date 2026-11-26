// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "youtube/YouTube.h"

#include <QWidget>
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QToolButton;

/// Read, search, follow, copy and save a video's transcript.
class TranscriptPanel : public QWidget
{
    Q_OBJECT
public:
    explicit TranscriptPanel(QWidget *parent = nullptr);
    void setInfo(const VideoInfo &info);
    void setPosition(double seconds);
    void setReading(); // to read and copy, beside no video: a click marks, a double-click plays
    void wait(const QString &text);
    const QList<Cue> &cues() const { return m_cues; }
    QListWidget *list() const { return m_list; }
    QLineEdit *filter() const { return m_filter; }

Q_SIGNALS:
    void seek(double seconds);

protected:
    void showEvent(QShowEvent *) override { load(); }

private:
    void connectControls();
    void keep(bool on);
    void copy();
    void saveToFile();
    void load();
    void fill();
    void kept();
    void message(const QString &t);
    QString m_id, m_title, m_loaded;
    QList<Cue> m_cues;
    int m_at = -1, m_request = 0;
    QComboBox *m_language;
    QLineEdit *m_filter;
    QListWidget *m_list;
    QLabel *m_message;
    QToolButton *m_copy, *m_save, *m_stamps, *m_keep;
    Video m_video;
    bool m_reading = false;
};

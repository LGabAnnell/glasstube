// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "services/YouTube.h"

#include <QObject>
class QProcess;

struct DownloadOptions
{
    bool audioOnly = false;
    int height = 1080; // 0 = best
    QString codec; // AV1, VP9, H.264 or empty for any
    QString container = QStringLiteral("mp4"); // mp4, mkv, webm
    QString audioFormat = QStringLiteral("m4a"); // m4a, opus, mp3, flac, wav
    QStringList subtitles; // codes; ·auto for automatic
    bool embedSubtitles = true, metadata = true, thumbnail = true, removeSponsors = false;
    bool thumbnailFile = false; // also beside it, as a picture
    QString folder;
    QStringList arguments(const QString &id) const; // for yt-dlp
    QString outputName() const; // yt-dlp template
    QString summary() const;
    QJsonObject toJson() const;
    static DownloadOptions fromJson(const QJsonObject &o);
};

/// One download. Real videos run yt-dlp; sample ones only pretend.
class Download : public QObject
{
    Q_OBJECT
public:
    enum State { Active, Paused, Failed, Done, Working, Queued }; // Working = merging or converting
    Download(const Video &v, const DownloadOptions &o, QObject *parent);
    ~Download() override;

    void start();
    void enqueue(); // starts when its turn comes
    void pause();
    void stop(); // for quitting: waits, keeps partial files
    void cancel(); // stops and removes partial files
    const Video &video() const { return m_video; }
    const DownloadOptions &options() const { return m_options; }
    State state() const { return m_state; }
    double progress() const { return m_progress; }
    QString detail() const { return m_detail; }
    QString file() const { return m_file; }
    double speed() const { return m_state == Active ? m_speed : 0; } // bytes per second
    double left() const { return m_state == Active ? m_left : -1; } // seconds
    double total() const { return m_total; }
    double got() const { return m_total * m_progress; }
    qint64 added() const { return m_added; }
    qint64 finished() const { return m_finished; }
    bool missing() const; // finished, but its file is gone
    QJsonObject toJson() const;
    static Download *fromJson(const QJsonObject &o, QObject *parent);
    /// 0: as fast as possible; bytes per second for each download. Where new ones go; how many at once.
    static qint64 speedLimit();
    static void setSpeedLimit(qint64 v);
    static int atOnce();
    static void setAtOnce(int n);
    void setSample(State s, double progress)
    {
        m_state = s;
        m_progress = progress;
    }

Q_SIGNALS:
    void changed();

private:
    void read();
    void set(State s, const QString &detail = {});
    Video m_video;
    DownloadOptions m_options;
    State m_state = Paused;
    double m_progress = 0, m_speed = 0, m_left = -1, m_total = 0;
    qint64 m_added = 0, m_finished = 0;
    QString m_detail, m_file, m_error;
    QStringList m_partial;
    QProcess *m_proc = nullptr;
    class QTimer *m_fake = nullptr;
};

// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "data/Sample.h"

#include <QCache>
#include <QColor>
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QThreadPool>

#include <functional>

/// Everything known about one video.
struct VideoInfo
{
    Video video;
    QString description, subscribers;
    qint64 likes = -1, dislikes = -1;
    QList<Chapter> chapters;
    QList<int> heights; // available, highest first
    QStringList codecs; // av01, vp9, avc1
    QMap<QString, QString> subtitles; // code -> name; automatic ones end in "·auto"
    QMap<int, qint64> sizes; // rough bytes per height, video plus audio
    QList<QPair<double, double>> heat; // how often it is replayed: middle of a part, 0 to 1
};

struct Cue
{
    double start, end;
    QString text;
    QList<QPair<double, QString>> words = {}; // when each is said, in automatic captions
};

struct Segment
{
    QString id, category, action; // skip, mute, poi
    double start, end;
};

/// Real YouTube data for pasted links, through yt-dlp. Sample videos get sample data.
namespace YouTube
{
bool isReal(const QString &id);
/// Video id in a link or a bare id; empty if there is none.
QString parseLink(const QString &text);
QString url(const QString &id);
QString program();
void run(const QStringList &args, QObject *owner, std::function<void(QByteArray out, QString error)> done);
VideoInfo parseInfo(const QString &id, const QJsonObject &o);
/// All callbacks arrive on the GUI thread, and only while `owner` lives.
void info(const QString &id, QObject *owner, std::function<void(VideoInfo, QString error)> done);
void transcript(const QString &id, const QString &language, QObject *owner, std::function<void(QList<Cue>, QString error)> done);
/// The captions as YouTube sends them (timedtext 3, or WebVTT). `language` may end in ">xx": translated by YouTube.
void captions(const QString &id, const QString &language, QObject *owner, std::function<void(QByteArray data, QString error)> done);
QList<Cue> parseCaptions(const QByteArray &data);
void dislikes(const QString &id, QObject *owner, std::function<void(qint64 likes, qint64 dislikes)> done);
void segments(const QString &id, QObject *owner, std::function<void(QList<Segment>)> done);
VideoInfo sample(const Video &v);

QList<Cue> parseVtt(const QString &text);
/// The best captions to show: the person's language, English, hand-written first. Empty if none.
QString bestSubtitles(const QMap<QString, QString> &subtitles);
/// The transcript to keep. `wanted` is a language such as "en" (translated by YouTube if it is not offered), or empty.
QString bestTranscript(const QMap<QString, QString> &subtitles, const QString &wanted = {}, QString *name = nullptr);
enum TranscriptFormat { Plain, Timestamps, Srt, Vtt };
QString render(const QList<Cue> &cues, TranscriptFormat f);
QString shortCount(qint64 n);
}

/// SponsorBlock categories and what to do with each; kept in the settings file.
namespace SponsorBlock
{
enum Action { Off, Mark, Ask, Skip };
struct Category
{
    QString id, name;
    QColor color;
    Action normal;
};
const QList<Category> &categories();
const Category &category(const QString &id);
Action action(const QString &id);
void setAction(const QString &id, Action a);
bool enabled();
void setEnabled(bool on);
}

/// Pictures for real videos; placeholders come from Sample until they arrive.
class Thumbs : public QObject
{
    Q_OBJECT
public:
    static Thumbs &self();
    QPixmap get(const QString &id, QSize size, qreal dpr, int frame = 0);
    QPixmap get(const Video &v, QSize size, qreal dpr);
    static bool isPlaceholder(const QPixmap &pm);
    /// Will probably be looked at soon; fetched when nothing else is wanted.
    void expect(const Video &v);
    void connectAhead(); // the first picture need not wait for it
    /// A picture by address, scaled to fill; null until it arrives.
    QPixmap url(const QString &url, QSize size, qreal dpr, bool round = false);
    /// The picture as it came; null until it arrives.
    QPixmap raw(const QString &url);
    void rememberChannel(const QString &channelId, const QString &url);
    QString channelPicture(const QString &channelId) const { return m_channels.value(channelId); }
    /// Round picture of a person or channel, with a lettered stand-in.
    QPixmap avatar(const QString &url, const QString &name, int size, qreal dpr);
Q_SIGNALS:
    void arrived(const QString &url);

private:
    Thumbs();
    /// Decoded and scaled on other threads; the interface only ever draws what is ready.
    struct Shape
    {
        QSize size;
        qreal dpr;
        bool round;
    };
    enum Rank { Now, Sharp, Idle }; // missing on screen; better on screen; soon on screen
    void fetch(const QString &url, Rank r = Now);
    void pump();
    void send(const QString &url, Rank r);
    QPixmap shaped(const QString &url, QSize size, qreal dpr, bool round, Rank r);
    class QNetworkAccessManager *net();
    QStringList m_queue[3];
    int m_flying[3] = {0, 0, 0};
    class QNetworkAccessManager *m_net = nullptr;
    void shape(const QString &url, const QImage &src, const Shape &s);
    QCache<QString, QImage> m_have; // by bytes
    QHash<QString, QList<Shape>> m_wanted; // shapes to make as soon as it is here
    QSet<QString> m_shaping;
    QThreadPool m_pool;
    QSet<QString> m_asked, m_failed;
    QHash<QString, QString> m_channels;
};

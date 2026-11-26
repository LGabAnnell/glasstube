// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QPointF>
#include <QSettings>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>

/// The settings file, ~/.config/glasstube/glasstube.ini.
inline QSettings appSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("glasstube"), QStringLiteral("glasstube"));
}

/// One setting: where it is kept in the settings file, and its value until the user changes it.
template<typename T>
class Setting
{
public:
    Setting(const char *key, T fallback)
        : m_key(QString::fromLatin1(key))
        , m_fallback(std::move(fallback))
    {
    }
    T get() const { return appSettings().value(m_key, QVariant::fromValue(m_fallback)).template value<T>(); }
    void set(const T &value) const { appSettings().setValue(m_key, QVariant::fromValue(value)); }
    void reset() const { appSettings().remove(m_key); }
    const QString &key() const { return m_key; }
    const T &fallback() const { return m_fallback; }

private:
    QString m_key;
    T m_fallback;
};

/// Settings that come in a family, one per name: a key prefix such as "sponsorblock/votes/".
template<typename T>
class SettingFamily
{
public:
    SettingFamily(const char *prefix, T fallback)
        : m_prefix(QString::fromLatin1(prefix))
        , m_fallback(std::move(fallback))
    {
    }
    Setting<T> operator[](const QString &name) const { return at(name, m_fallback); }
    /// For families whose default depends on the member, such as each SponsorBlock category.
    Setting<T> at(const QString &name, T fallback) const { return Setting<T>((m_prefix + name).toLatin1().constData(), std::move(fallback)); }

private:
    QString m_prefix;
    T m_fallback;
};

/// Every setting GlassTube keeps, with its default. docs/settings.md explains them for users.
namespace Settings
{
namespace Player
{
inline const Setting<bool> autoplay {"player/autoplay", true}; // play what comes next when a video ends
inline const Setting<double> countdown {"player/countdown", 6.0}; // seconds the end screen waits before it does
inline const Setting<int> volume {"player/volume", 100};
inline const Setting<bool> theater {"player/theater", false}; // the last watch page was in theater mode
inline const Setting<double> theaterShare {"player/theaterShare", -1.0}; // in theater mode, how much room the panels below got; -1: not chosen
inline const Setting<int> panelWidth {"player/panel", 400}; // width of the side panel beside the video
inline const Setting<bool> commentsOpen {"player/comments", false}; // the comments tab was open
inline const Setting<bool> chatOpen {"player/chat", true}; // the live chat tab was open
inline const Setting<bool> replayHeat {"player/heat", true}; // the "most replayed" line above the seek bar
/// What happens to a playing video when its page is left: "pip" floats it, "sound" keeps only the sound, "pause".
inline const Setting<QString> whenLeft {"player/leave", QStringLiteral("pip")};
inline const Setting<bool> timedComments {"comments/over", false}; // comments about a moment appear over the video
inline const Setting<bool> dislikes {"ryd/enabled", true}; // dislike counts from Return YouTube Dislike
inline const Setting<QSize> pipSize {"pip/size", QSize(480, 270)};
}

namespace Captions
{
inline const Setting<int> background {"captions/back", 0}; // CaptionStyle::Back
inline const Setting<double> scale {"captions/scale", 1.0};
inline const Setting<bool> authoredStyle {"captions/authored", true}; // colors and places the video's own captions ask for
inline const Setting<bool> wordByWord {"captions/words", true}; // automatic captions appear as they are spoken
inline const Setting<bool> bold {"captions/bold", true};
inline const Setting<QString> color {"captions/color", QStringLiteral("#ffffff")};
inline const Setting<QPointF> place {"captions/place", QPointF(0.5, 0.94)}; // where they sit after being dragged, in parts of the picture
// The options youtube.com offers for captions; -1 means "as the video says".
inline const Setting<int> font {"captions/yt/font", 0};
inline const Setting<double> size {"captions/yt/size", 1.0};
inline const Setting<QString> textColor {"captions/yt/ink", QString()};
inline const Setting<QString> backgroundColor {"captions/yt/back", QString()};
inline const Setting<QString> windowColor {"captions/yt/window", QString()};
inline const Setting<double> textOpacity {"captions/yt/inkAlpha", -1.0};
inline const Setting<double> backgroundOpacity {"captions/yt/backAlpha", -1.0};
inline const Setting<double> windowOpacity {"captions/yt/windowAlpha", -1.0};
inline const Setting<int> edge {"captions/yt/edge", -1};
}

namespace CommentExport
{
/// "all", "first" (the first `count`) or "part" (`from` to `to`).
inline const Setting<QString> portion {"comments/portion", QStringLiteral("first")};
inline const Setting<int> count {"comments/count", 200};
inline const Setting<int> from {"comments/from", 1};
inline const Setting<int> to {"comments/to", 100};
inline const Setting<bool> replies {"comments/replies", true};
inline const Setting<int> repliesEach {"comments/each", 0}; // 0: all replies of each comment
}

namespace Downloads
{
inline const Setting<bool> audioOnly {"download/audioOnly", false};
inline const Setting<int> height {"download/height", 1080}; // 0: the best there is
inline const Setting<QString> container {"download/container", QStringLiteral("mp4")};
inline const Setting<QString> audioFormat {"download/audio", QStringLiteral("m4a")};
inline const Setting<bool> embedSubtitles {"download/embedSubs", true};
inline const Setting<bool> metadata {"download/metadata", true};
inline const Setting<bool> thumbnailCover {"download/thumbnail", true};
inline const Setting<bool> thumbnailFile {"download/thumbnailFile", false};
inline const Setting<bool> removeSponsors {"download/sponsors", false};
/// Empty until chosen; see downloadFolder().
inline const Setting<QString> folder {"download/folder", QString()};
inline const Setting<int> atOnce {"downloads/atOnce", 2};
inline const Setting<qlonglong> speedLimit {"downloads/limit", 0}; // bytes per second; 0: none
/// Where downloads go: the chosen folder, else the Videos folder, else home.
QString downloadFolder();
}

namespace Look
{
inline const Setting<int> glass {"look/glass", 50}; // how much of the desktop shows through, in percent
inline const Setting<double> cardScale {"look/cards", 1.0};
inline const Setting<bool> previews {"look/previews", true}; // silent previews when resting on a card
inline const Setting<bool> cardMenu {"look/cardMenu", true}; // the arrow with transcript, comments and download on cards
inline const Setting<bool> restoreTabs {"look/restore", true};
/// Per window width class ("narrow", "wide", ...): how the sidebar was left, as Shell::Side.
inline const SettingFamily<int> sidebar {"sidebar/", 0};
}

namespace Home
{
inline const Setting<bool> continueWatching {"home/continue", true};
inline const Setting<bool> shortsRow {"home/shorts", true};
inline const Setting<bool> picks {"home/picks", true}; // picks from what was watched here
inline const Setting<bool> somethingDifferent {"home/different", true};
}

namespace Notes
{
inline const Setting<int> lastColor {"notes/color", 0}; // a new note starts in the color of the last one
inline const Setting<bool> pauseWhileWriting {"notes/pause", true};
}

namespace Notify
{
inline const Setting<bool> enabled {"notify/on", false};
inline const Setting<bool> videos {"notify/videos", true};
inline const Setting<bool> live {"notify/live", true};
inline const Setting<bool> premieres {"notify/premieres", false};
inline const Setting<bool> shorts {"notify/shorts", false};
inline const Setting<bool> bell {"notify/bell", true}; // everything else in YouTube's bell, such as replies
inline const Setting<int> minutes {"notify/minutes", 10};
inline const Setting<bool> quietHours {"notify/quiet", false};
inline const Setting<QString> quietFrom {"notify/quietFrom", QStringLiteral("23:00")};
inline const Setting<QString> quietTo {"notify/quietTo", QStringLiteral("07:00")};
inline const Setting<QStringList> mutedChannels {"notify/muted", QStringList()};
}

namespace Screenshots
{
inline const Setting<QString> folder {"screenshot/folder", QString()}; // empty: Pictures/GlassTube
inline const Setting<bool> best {"screenshot/best", true}; // then fetch the same moment in the best quality there is
}

namespace Shorts
{
inline const Setting<bool> advance {"shorts/advance", false}; // go to the next Short at the end
inline const Setting<bool> ahead {"shorts/ahead", true}; // load the first Shorts before they are opened
inline const Setting<QString> source {"shorts/source", QString()}; // "subscriptions" or the recommended feed
inline const Setting<bool> comments {"shorts/comments", true}; // comments beside the Short, where the window has room
}

namespace SponsorBlock
{
inline const Setting<bool> enabled {"sponsorblock/enabled", true};
/// Per category: what to do with its parts, as SponsorBlock::Action. Each category has its own default.
inline const SettingFamily<int> actions {"sponsorblock/", 0};
/// The private id this computer submits with; made once.
inline const Setting<QString> userId {"sponsorblock/userID", QString()};
inline const Setting<QString> name {"sponsorblock/name", QString()};
inline const Setting<QString> lastCategory {"sponsorblock/lastCategory", QStringLiteral("sponsor")};
inline const Setting<bool> understood {"sponsorblock/understood", false}; // the note before the first submission was read
inline const Setting<QStringList> submitted {"sponsorblock/mine", QStringList()}; // ids of the parts sent from here
inline const SettingFamily<int> votes {"sponsorblock/votes/", 0}; // per part: 1 up, -1 down
}

namespace Transcripts
{
inline const Setting<bool> keepAutomatically {"transcripts/automatic", false};
inline const Setting<QString> language {"transcripts/language", QString()};
}
}

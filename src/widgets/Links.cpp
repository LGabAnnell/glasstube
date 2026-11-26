// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/Links.h"

#include "youtube/YouTube.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QToolTip>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

Links &Links::self()
{
    static auto *l = new Links;
    return *l;
}

double Link::parseTime(const QString &t)
{
    static const QRegularExpression words(u"^(?:(\\d+)h)?(?:(\\d+)m)?(?:(\\d+)s?)?$"_s), clock(u"^(?:(\\d+):)?(\\d{1,2}):(\\d{2})$"_s);
    if (t.isEmpty())
        return -1;
    if (const auto m = clock.match(t); m.hasMatch())
        return m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60 + m.captured(3).toInt();
    if (const auto m = words.match(t); m.hasMatch())
        return m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60 + m.captured(3).toInt();
    return -1;
}

/// The host without the prefixes YouTube uses for its other sites (www., m., music.).
static QString plainHost(const QUrl &u)
{
    QString host = u.host().toLower();
    for (const char *p : {"www.", "m.", "music."})
        if (host.startsWith(QLatin1String(p)))
            host = host.mid(qsizetype(qstrlen(p)));
    return host;
}

/// The time a video link starts at: ?t=, ?start= or #t=.
static double linkTime(const QUrl &u, const QUrlQuery &q)
{
    QString t = q.queryItemValue(u"t"_s);
    if (t.isEmpty())
        t = q.queryItemValue(u"start"_s);
    if (t.isEmpty() && u.fragment().startsWith("t="_L1))
        t = u.fragment().mid(2);
    return Link::parseTime(t);
}

/// What a path on youtube.com names. Returns the video id if it is a video; fills in `l` otherwise.
static QString readYouTubePath(Link &l, const QStringList &path, const QUrlQuery &q)
{
    const QString first = path.value(0), second = path.value(1);
    if (first == "watch"_L1)
        return q.queryItemValue(u"v"_s);
    if (first == "shorts"_L1 || first == "live"_L1 || first == "embed"_L1 || first == "v"_L1) {
        l.isShort = first == "shorts"_L1;
        return second;
    }
    if (first == "playlist"_L1 && !q.queryItemValue(u"list"_s).isEmpty()) {
        l.kind = Link::List;
        l.id = q.queryItemValue(u"list"_s);
    } else if (first == "channel"_L1 && second.startsWith("UC"_L1)) {
        l.kind = Link::Channel;
        l.id = second;
    } else if (first.startsWith('@'_L1) && first.size() > 1) {
        l.kind = Link::Handle;
        l.id = first;
    } else if (first == "hashtag"_L1 && !second.isEmpty()) {
        l.kind = Link::Tag;
        l.id = '#'_L1 + second;
    } else if (first == "results"_L1 && !q.queryItemValue(u"search_query"_s, QUrl::FullyDecoded).trimmed().isEmpty()) {
        l.kind = Link::Search; // a search copied from a browser
        l.id = q.queryItemValue(u"search_query"_s, QUrl::FullyDecoded).replace('+'_L1, ' '_L1).trimmed();
    }
    return {};
}

Link Link::fromUrl(const QString &text)
{
    QString t = text.trimmed();
    Link l;
    if (!t.contains("://"_L1) && !t.startsWith("mailto:"_L1, Qt::CaseInsensitive))
        t.prepend("https://"_L1);
    QUrl u(t, QUrl::StrictMode);
    const QString scheme = u.scheme().toLower();
    if (scheme == "mailto"_L1 && u.isValid() && !u.path().isEmpty()) {
        l.kind = Web;
        l.url = u.toString(QUrl::FullyEncoded);
        return l;
    }
    if (!u.isValid() || (scheme != "http"_L1 && scheme != "https"_L1) || u.host().isEmpty() || !u.userInfo().isEmpty())
        return l; // an address with a user part only exists to mislead
    const QString host = plainHost(u);
    const bool yt = host == "youtube.com"_L1 || host == "youtube-nocookie.com"_L1;
    const QUrlQuery q(u);
    if (yt && u.path() == "/redirect"_L1) {
        const QString to = q.queryItemValue(u"q"_s, QUrl::FullyDecoded);
        if (!to.isEmpty() && !QUrl(to).host().contains("youtube.com"_L1)) // no endless unwrapping
            return fromUrl(to);
    }
    l.url = u.toString(QUrl::FullyEncoded);
    l.kind = Web;
    const QStringList path = u.path().split('/'_L1, Qt::SkipEmptyParts);
    const QString video = host == "youtu.be"_L1 ? path.value(0) : yt ? readYouTubePath(l, path, q) : QString();
    static const QRegularExpression safe(u"^[A-Za-z0-9_-]+$"_s);
    if (!video.isEmpty() && YouTube::isReal(video)) {
        l.kind = Video;
        l.id = video;
        l.seconds = linkTime(u, q);
    } else if (l.kind == List && !safe.match(l.id).hasMatch()) {
        l.kind = Web; // a list id with characters no list has
    }
    return l;
}

Link Link::fromHref(const QString &href)
{
    Link l;
    const QString rest = href.mid(2);
    if (href.startsWith("t:"_L1)) {
        l.kind = Seek;
        l.seconds = rest.toDouble();
    } else if (href.startsWith("c:"_L1)) {
        l.kind = Handle;
        l.id = rest;
        l.url = u"https://www.youtube.com/"_s + rest;
    } else if (href.startsWith("h:"_L1)) {
        l.kind = Tag;
        l.id = QUrl::fromPercentEncoding(rest.toUtf8());
        l.url = u"https://www.youtube.com/hashtag/"_s + QUrl::toPercentEncoding(l.id.mid(1));
    } else if (href.startsWith("u:"_L1)) {
        l = fromUrl(QUrl::fromPercentEncoding(rest.toUtf8()));
    }
    return l;
}

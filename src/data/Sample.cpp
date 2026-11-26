// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "data/Sample.h"

#include <QHash>
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QRandomGenerator>

#include <cmath>
using namespace Qt::StringLiterals;

namespace
{
quint32 seedOf(const QString &s)
{
    quint32 h = 2166136261u; // FNV-1a: stable between runs, unlike qHash
    for (QChar c : s)
        h = (h ^ c.unicode()) * 16777619u;
    return h;
}

const QStringList titles {u"Building a tiny synth from spare parts"_s,
                          u"Night walk through the old harbour"_s,
                          u"How bridges carry more than they weigh"_s,
                          u"Three-hour focus mix for rainy days"_s,
                          u"Restoring a seized lathe, part 4: the spindle finally turns and everything makes sense"_s,
                          u"The quiet maths behind card shuffling"_s,
                          u"Slow bread, no mixer, one bowl"_s,
                          u"Mapping a cave with a laser and a lot of rope"_s,
                          u"Why desert roads sing"_s,
                          u"Live: mountain weather camera"_s,
                          u"Repairing a film projector in an afternoon"_s,
                          u"What a lighthouse keeper's logbook tells us"_s,
                          u"Fixing the worst keyboard I have ever owned"_s,
                          u"Ten small tools I use every week"_s,
                          u"Drawing perspective without a ruler"_s};
const QStringList channelNames {u"Workbench North"_s, u"Slow Atlas"_s,    u"Plain Physics"_s, u"Low Tide Audio"_s,
                                u"Field Notes"_s,     u"Copper & Pine"_s, u"Long Exposure"_s};

Video make(const QString &key, int i)
{
    const quint32 seed = seedOf(key + QString::number(i));
    QRandomGenerator r(seed);
    Video v;
    v.id = u"s%1"_s.arg(seed, 8, 16, '0'_L1);
    v.title = titles[r.bounded(int(titles.size()))];
    v.channel = channelNames[r.bounded(int(channelNames.size()))];
    v.live = v.title.startsWith("Live"_L1);
    v.seconds = v.live ? 0 : 45 + r.bounded(2600);
    const int n = 1 + r.bounded(980);
    v.views = v.live ? u"%1 watching"_s.arg(n) : r.bounded(3) ? u"%1K views"_s.arg(n) : u"%1.%2M views"_s.arg(1 + n % 9).arg(n % 10);
    const int d = 1 + r.bounded(27);
    v.age = v.live ? QString() : d < 7 ? u"%1 hours ago"_s.arg(d + 1) : u"%1 days ago"_s.arg(d);
    v.watched = !v.live && r.bounded(4) == 0 ? 0.2 + r.generateDouble() * 0.8 : 0;
    return v;
}
}

QList<Video> Sample::section(const QString &name, int count)
{
    QList<Video> out;
    for (int i = 0; i < count; ++i)
        out << make(name, i);
    return out;
}

QStringList Sample::channels()
{
    return channelNames;
}

QList<Video> Sample::channelUploads(const QString &channel, int count)
{
    QList<Video> out = section(u"channel/"_s + channel, count);
    for (Video &v : out)
        v.channel = channel;
    return out;
}

QList<Video> Sample::related(const Video &to, int count)
{
    return section(to.id, count);
}

QList<Chapter> Sample::chapters()
{
    return {{0, u"Intro"_s}, {18, u"What we start with"_s}, {45, u"Taking it apart"_s}, {78, u"The fix"_s}, {104, u"Results"_s}};
}

QList<Comment> Sample::comments(const Video &v)
{
    const QStringList text {u"The part at 1:18 is worth the whole video."_s,
                            u"I tried this on a much older model and the same trick works, though you need a longer lever and about twice the patience. "
                            "The first attempt slipped, the second bent the pin, and on the third it simply let go as if nothing had ever been wrong with it. "
                            "I have since done two more and both came apart on the first try, so I suspect the trick is mostly confidence."_s,
                            u"More of this please."_s,
                            u"Could you list the tools in the description? I could not read the label on the second one."_s,
                            u"Came for the title, stayed for the sound."_s,
                            u"0:45 is where it gets good."_s};
    const QStringList answers {u"Same here, took me three tries."_s, u"Good catch, I have added them to the description."_s,
                               u"Agreed. The explanation at 0:45 finally made it click."_s, u"What size did you use?"_s};
    QList<Comment> out;
    QRandomGenerator r(seedOf(v.id));
    for (int i = 0; i < 18; ++i) {
        Comment c;
        c.author = channelNames[r.bounded(int(channelNames.size()))];
        c.text = text[r.bounded(int(text.size()))];
        c.age = QObject::tr("%1 days ago").arg(1 + i);
        c.likes = r.bounded(900);
        c.pinned = i == 4;
        c.hearted = r.bounded(5) == 0;
        for (int n = r.bounded(3) ? 0 : 1 + r.bounded(4); n > 0; --n) {
            Comment a;
            a.author = r.bounded(3) ? channelNames[r.bounded(int(channelNames.size()))] : v.channel;
            a.text = answers[r.bounded(int(answers.size()))];
            a.age = QObject::tr("%1 hours ago").arg(1 + r.bounded(20));
            a.likes = r.bounded(40);
            c.replies << a;
        }
        out << c;
    }
    return out;
}

QPixmap Sample::thumbnail(const QString &id, QSize size, qreal dpr, int frame)
{
    const QString key = u"th/%1/%2x%3/%4/%5"_s.arg(id).arg(size.width()).arg(size.height()).arg(dpr).arg(frame);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm))
        return pm;
    QRandomGenerator r(seedOf(id));
    const int hue = r.bounded(360);
    const double shift = frame * 0.07;
    pm = QPixmap(size * dpr);
    pm.setDevicePixelRatio(dpr);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = size.width(), h = size.height();
    QLinearGradient g(0, 0, w * 0.4, h);
    g.setColorAt(0, QColor::fromHsv((hue + frame * 5) % 360, 130, 190));
    g.setColorAt(1, QColor::fromHsv((hue + 50) % 360, 150, 90));
    p.fillRect(QRectF(0, 0, w, h), g);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromHsv((hue + 30) % 360, 60, 250, 220));
    const double sun = h * (0.12 + r.generateDouble() * 0.1);
    p.drawEllipse(QPointF(w * std::fmod(0.2 + r.generateDouble() * 0.6 + shift * 0.3, 1.0), h * (0.25 + r.generateDouble() * 0.2)), sun, sun);
    for (int layer = 0; layer < 3; ++layer) {
        QPainterPath hill;
        const double base = h * (0.55 + 0.15 * layer), amp = h * (0.16 - 0.03 * layer);
        const double phase = r.generateDouble() * 6 + shift * (layer + 1), f = 1.2 + r.generateDouble() * 2;
        hill.moveTo(0, h);
        for (int x = 0; x <= 24; ++x)
            hill.lineTo(w * x / 24, base + amp * std::sin(phase + f * x / 4.0));
        hill.lineTo(w, h);
        hill.closeSubpath();
        p.setBrush(QColor::fromHsv((hue + 60 + 15 * layer) % 360, 120, 110 - 28 * layer));
        p.drawPath(hill);
    }
    p.end();
    QPixmapCache::insert(key, pm);
    return pm;
}

QPixmap Sample::avatar(const QString &name, int size, qreal dpr)
{
    const QString key = u"av/%1/%2/%3"_s.arg(name).arg(size).arg(dpr);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm))
        return pm;
    pm = QPixmap(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromHsv(int(seedOf(name) % 360), 110, 130));
    p.drawEllipse(0, 0, size, size);
    QFont f = p.font();
    f.setPixelSize(size / 2);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, name.left(1));
    p.end();
    QPixmapCache::insert(key, pm);
    return pm;
}

QString Sample::length(double s)
{
    const qint64 m = qint64(s + 30) / 60, h = m / 60;
    if (h == 0)
        return m == 0 ? QObject::tr("%1 s").arg(qMax(0, int(s))) : QObject::tr("%1 min").arg(m);
    return m % 60 ? QObject::tr("%1 h %2 min").arg(h).arg(m % 60) : QObject::tr("%1 h").arg(h);
}

QString Sample::duration(double s)
{
    const int t = qMax(0, int(s)), h = t / 3600, m = t / 60 % 60;
    const QString sec = u"%1"_s.arg(t % 60, 2, 10, '0'_L1);
    return h ? u"%1:%2:%3"_s.arg(h).arg(m, 2, 10, '0'_L1).arg(sec) : u"%1:%2"_s.arg(m).arg(sec);
}

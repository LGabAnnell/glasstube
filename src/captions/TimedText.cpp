// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "captions/TimedText.h"

#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPainterPath>
#include <QRawFont>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QStaticText>
#include <QTextBoundaryFinder>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
using namespace Qt::StringLiterals;

static QSettings settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
}

bool CaptionOverrides::any() const
{
    return font || !qFuzzyCompare(size, 1.0) || ink.isValid() || back.isValid() || window.isValid() || inkAlpha >= 0 || backAlpha >= 0 || windowAlpha >= 0
        || edge >= 0;
}

CaptionOverrides CaptionOverrides::load()
{
    const auto s = settings();
    CaptionOverrides o;
    const auto color = [&](const char *k) { return QColor(s.value(QLatin1String(k)).toString()); };
    o.font = s.value("captions/yt/font", 0).toInt();
    o.size = qBound(0.5, s.value("captions/yt/size", 1.0).toDouble(), 4.0);
    o.ink = color("captions/yt/ink");
    o.back = color("captions/yt/back");
    o.window = color("captions/yt/window");
    o.inkAlpha = s.value("captions/yt/inkAlpha", -1.0).toDouble();
    o.backAlpha = s.value("captions/yt/backAlpha", -1.0).toDouble();
    o.windowAlpha = s.value("captions/yt/windowAlpha", -1.0).toDouble();
    o.edge = s.value("captions/yt/edge", -1).toInt();
    return o;
}

void CaptionOverrides::save() const
{
    auto s = settings();
    const auto color = [&](const char *k, const QColor &c) { c.isValid() ? s.setValue(QLatin1String(k), c.name()) : s.remove(QLatin1String(k)); };
    s.setValue("captions/yt/font", font);
    s.setValue("captions/yt/size", size);
    color("captions/yt/ink", ink);
    color("captions/yt/back", back);
    color("captions/yt/window", window);
    s.setValue("captions/yt/inkAlpha", inkAlpha);
    s.setValue("captions/yt/backAlpha", backAlpha);
    s.setValue("captions/yt/windowAlpha", windowAlpha);
    s.setValue("captions/yt/edge", edge);
}

// ---------------------------------------------------------------- reading

static QColor color(const QString &v, int alpha, QColor d)
{
    const QColor c = QColor::fromString(v);
    if (c.isValid())
        d.setRgb(c.red(), c.green(), c.blue(), d.alpha());
    if (alpha >= 0)
        d.setAlpha(qBound(0, alpha, 254) * 255 / 254);
    return d;
}

TimedText TimedText::parse(const QByteArray &xml)
{
    TimedText t;
    QXmlStreamReader x(xml);
    bool right = false, body = false, looks = false;
    QSet<int> used;
    const auto num
        = [](const QXmlStreamAttributes &a, const char *k, int d) { return a.hasAttribute(QLatin1String(k)) ? a.value(QLatin1String(k)).toInt() : d; };
    // The pen a paragraph names is the base of its spans' pens.
    QHash<int, QXmlStreamAttributes> penAttrs;
    const auto applyPen = [&](Pen p, const QXmlStreamAttributes &a) {
        p.size = num(a, "sz", p.size);
        p.font = num(a, "fs", p.font);
        if (a.hasAttribute("b"_L1))
            p.bold = num(a, "b", 0);
        if (a.hasAttribute("i"_L1))
            p.italic = num(a, "i", 0);
        if (a.hasAttribute("u"_L1))
            p.underline = num(a, "u", 0);
        p.ink = color(a.value("fc"_L1).toString(), num(a, "fo", -1), p.ink);
        p.back = color(a.value("bc"_L1).toString(), num(a, "bo", -1), p.back);
        p.edge = num(a, "et", p.edge);
        if (a.hasAttribute("ec"_L1)) {
            p.edgeInk = color(a.value("ec"_L1).toString(), -1, p.edgeInk);
            p.edgeSet = true;
        }
        p.offset = num(a, "of", p.offset);
        p.ruby = num(a, "rb", p.ruby);
        p.emphasis = num(a, "te", p.emphasis);
        p.packed = num(a, "hg", p.packed);
        return p;
    };
    int merged = 1 << 20; // ids for paragraph pen + span pen
    QHash<QPair<int, int>, int> pairs;
    const auto penId = [&](int outer, int inner) {
        if (outer < 0)
            return inner < 0 ? -1 : inner;
        if (inner < 0)
            return outer;
        const auto key = qMakePair(outer, inner);
        if (const auto it = pairs.constFind(key); it != pairs.cend())
            return *it;
        t.m_pens[++merged] = applyPen(t.m_pens.value(outer), penAttrs.value(inner));
        pairs[key] = merged;
        return merged;
    };
    while (!x.atEnd()) {
        x.readNext();
        if (!x.isStartElement())
            continue;
        const auto a = x.attributes();
        const auto name = x.name();
        if (name == "timedtext"_L1) {
            right = a.value("format"_L1) == "3"_L1;
            if (!right)
                break;
        } else if (name == "body"_L1) {
            body = true;
        } else if (name == "pen"_L1 && !body) {
            const int id = num(a, "id", 0);
            penAttrs[id] = a;
            t.m_pens[id] = applyPen({}, a);
        } else if (name == "ws"_L1 && !body) {
            Style s;
            s.justify = num(a, "ju", 2);
            s.print = num(a, "pd", 0);
            s.scroll = num(a, "sd", 0);
            s.mode = num(a, "mh", 0);
            s.fill = color(a.value("wfc"_L1).toString(), num(a, "wfo", -1), s.fill);
            t.m_styles[num(a, "id", 0)] = s;
        } else if (name == "wp"_L1 && !body) {
            Place w;
            w.anchor = qBound(0, num(a, "ap", 7), 8);
            w.x = num(a, "ah", 50);
            w.y = num(a, "av", 100);
            w.rows = num(a, "rc", 0);
            w.cols = num(a, "cc", 0);
            w.given = true;
            t.m_places[num(a, "id", 0)] = w;
        } else if (name == "w"_L1 && body) {
            t.m_windows[a.value("id"_L1).toString()] = {num(a, "wp", -1), num(a, "ws", -1)};
        } else if (name == "p"_L1 && body) {
            Para p;
            p.start = a.value("t"_L1).toDouble() / 1000;
            p.end = p.start + (a.hasAttribute("d"_L1) ? a.value("d"_L1).toDouble() / 1000 : 5);
            p.style = num(a, "ws", -1);
            p.place = num(a, "wp", -1);
            p.window = a.value("w"_L1).toString();
            p.append = num(a, "a", 0);
            const int own = num(a, "p", -1);
            int depth = 1, span = -1;
            double at = 0;
            while (!x.atEnd() && depth) {
                x.readNext();
                if (x.isStartElement()) {
                    ++depth;
                    if (x.name() == "s"_L1) {
                        span = num(x.attributes(), "p", -1);
                        at = x.attributes().value("t"_L1).toDouble() / 1000;
                    } else if (x.name() == "br"_L1) {
                        p.runs << Run {u"\n"_s, penId(own, -1), p.start + at};
                    }
                } else if (x.isEndElement()) {
                    --depth;
                    if (x.name() == "s"_L1)
                        span = -1;
                } else if (x.isCharacters() && !x.text().isEmpty()) {
                    const int id = penId(own, span);
                    if (!p.runs.isEmpty() && p.runs.last().pen == id && qFuzzyCompare(p.runs.last().at + 1, p.start + at + 1) && t.m_pens.value(id).ruby == 0)
                        p.runs.last().text += x.text();
                    else
                        p.runs << Run {x.text().toString(), id, p.start + at};
                    if (id >= 0)
                        used.insert(id);
                }
            }
            if (!p.runs.isEmpty())
                t.m_paras << p;
        }
    }
    if (!right)
        return {};
    std::stable_sort(t.m_paras.begin(), t.m_paras.end(), [](const Para &l, const Para &r) { return l.start < r.start; });
    const Pen plain;
    for (int id : std::as_const(used)) {
        const Pen p = t.m_pens.value(id);
        looks |= p.size != plain.size || p.font || p.edge || p.offset != 1 || p.ruby || p.emphasis || p.bold || p.italic || p.underline || p.ink != plain.ink
            || p.back != plain.back;
    }
    qsizetype timed = 0, lines = 0, windows = 0;
    double before = -1;
    bool together = false;
    for (const Para &p : std::as_const(t.m_paras)) {
        t.m_longest = qMax(t.m_longest, p.end - p.start);
        if (p.append)
            continue;
        ++lines;
        windows += !p.window.isEmpty();
        timed += p.runs.size() > 1 && p.runs.last().at > p.start;
        together |= p.window.isEmpty() && p.start < before - 0.05 && p.place >= 0;
        before = qMax(before, p.end);
        const Place w = t.m_places.value(p.place);
        if (p.window.isEmpty() && p.place >= 0)
            looks |= w.anchor != 7 || w.x != 50 || w.y < 90;
        if (p.style >= 0 && p.window.isEmpty())
            looks |= t.m_styles.value(p.style).print > 1 || t.m_styles.value(p.style).fill.alpha() > 0;
    }
    t.m_rolling = windows > lines / 2 && timed > 0;
    t.m_styled = (looks || together) && !t.m_rolling;
    return t;
}

QList<Cue> TimedText::cues() const
{
    QList<Cue> out;
    for (const Para &p : m_paras) {
        if (p.append)
            continue;
        Cue c {p.start, p.end, {}, {}};
        for (const Run &r : p.runs) {
            const Pen pn = pen(r.pen);
            if (pn.ruby == 2 || pn.ruby == 4 || pn.ruby == 5)
                continue;
            c.text += r.text;
            const QString w = r.text.trimmed();
            if (m_rolling && !w.isEmpty())
                c.words << qMakePair(r.at, w);
        }
        static const QRegularExpression space(u"[ \\t]+"_s);
        c.text = c.text.replace(space, u" "_s).trimmed();
        if (m_rolling)
            c.text = c.text.replace('\n'_L1, ' '_L1);
        if (!c.text.isEmpty())
            out << c;
    }
    return out;
}

// ---------------------------------------------------------------- showing

QList<int> TimedText::showing(double t) const
{
    QList<int> out;
    auto it = std::lower_bound(m_paras.cbegin(), m_paras.cend(), t - m_longest - 0.01, [](const Para &p, double v) { return p.start < v; });
    for (; it != m_paras.cend() && it->start <= t; ++it)
        if (t < it->end)
            out << int(it - m_paras.cbegin());
    return out;
}

int TimedText::key(double t) const
{
    size_t k = 0;
    const auto list = showing(t);
    for (int i : list) {
        int said = 0;
        for (const Run &r : m_paras[i].runs)
            said += r.at <= t;
        k = qHashMulti(k, i, said);
    }
    return list.isEmpty() ? 0 : int(k) | 1;
}

/// The families youtube.com asks for, in its order; its web fonts come with the app.
static QStringList families(int style)
{
    static const bool loaded = [] {
        const QDir d(QStringLiteral(GLASSTUBE_FONTS_PATH));
        const auto files = d.entryList({u"*.ttf"_s});
        for (const QString &f : files)
            QFontDatabase::addApplicationFont(d.filePath(f));
        return true;
    }();
    Q_UNUSED(loaded)
    switch (style) {
    case 1:
        return {u"Courier New"_s, u"Courier"_s, u"Nimbus Mono L"_s, u"Cutive Mono"_s, u"Liberation Mono"_s};
    case 2:
        return {u"Times New Roman"_s, u"Times"_s, u"Georgia"_s, u"Cambria"_s, u"PT Serif Caption"_s};
    case 3:
        return {u"DejaVu Sans Mono"_s, u"Lucida Console"_s, u"Monaco"_s, u"Consolas"_s, u"PT Mono"_s};
    case 5:
        return {u"Comic Sans MS"_s, u"Impact"_s, u"Handlee"_s};
    case 6:
        return {u"Monotype Corsiva"_s, u"URW Chancery L"_s, u"Apple Chancery"_s, u"Dancing Script"_s};
    case 7:
        return {u"Carrois Gothic SC"_s};
    default:
        return {u"YouTube Noto"_s, u"Roboto"_s, u"Arial"_s, u"Helvetica"_s, u"Verdana"_s, u"PT Sans Caption"_s, u"Noto Sans"_s, u"DejaVu Sans"_s};
    }
}

static const QStringList &installed(int style)
{
    static QHash<int, QStringList> have;
    auto it = have.find(style);
    if (it == have.end()) { // asking for families that are not there would let fontconfig pick stand-ins for them
        QStringList l;
        const auto all = families(style);
        for (const QString &f : all)
            if (QFontDatabase::hasFamily(f))
                l << f;
        it = have.insert(style, l);
    }
    return *it;
}

/// Text at YouTube's 100 %: 16 px on a picture 360 px high, less on narrow ones.
static double baseSize(const QRectF &pic)
{
    const double w = pic.width(), h = pic.height();
    double size = h / 360 * 16;
    if (h >= w)
        size = w / (h > 1.3 * w ? 480.0 : 640.0) * 16;
    return size;
}

static QFont fontFor(const TimedText::Pen &p, double base, const CaptionOverrides &o)
{
    QFont f;
    const int style = o.font ? o.font : p.font;
    f.setFamilies(installed(style));
    double size = base * (1 + 0.25 * (qMax(0, p.size) / 100.0 - 1)) * (1 + (o.size - 1) * (o.size > 1 ? 0.5 : 1));
    if (p.offset != 1)
        size *= 0.8;
    const QScreen *screen = QGuiApplication::primaryScreen();
    f.setPointSizeF(qMax(4.0, size * 72 / (screen ? screen->logicalDotsPerInch() : 96))); // keeps fractions: widths must add up
    f.setBold(p.bold);
    f.setItalic(p.italic);
    f.setUnderline(p.underline);
    f.setHintingPreference(QFont::PreferNoHinting);
    f.setStyleStrategy(QFont::StyleStrategy(QFont::PreferAntialias | QFont::PreferOutline));
    f.setKerning(true);
    if (style == 7)
        f.setCapitalization(QFont::SmallCaps);
    return f;
}

struct Piece
{
    QString text;
    TimedText::Pen pen;
    QFont font;
    double x = 0, w = 0, up = 0; // up: raised above the base line
    QString above, below; // ruby
    QFont small;
};

struct TimedText::Line
{
    QList<Piece> pieces;
    double w = 0, ascent = 0, descent = 0, head = 0, foot = 0;
    double height() const { return head + ascent + descent + foot; }
};

/// A line's height as browsers take it: the font's own "hhea" numbers, in whole pixels.
struct Extent
{
    double up, down;
};
static Extent extent(const QFont &f)
{
    static QHash<QString, Extent> cache;
    const QString key = f.key();
    auto it = cache.find(key);
    if (it == cache.end()) {
        const QFontMetricsF fm(f);
        Extent e {fm.ascent(), fm.descent()};
        const QRawFont raw = QRawFont::fromFont(f);
        if (const QByteArray t = raw.fontTable("hhea"); t.size() >= 8 && raw.unitsPerEm() > 0) {
            const auto at = [&](int i) { return qint16((uchar(t[i]) << 8) | uchar(t[i + 1])); };
            e = {at(4) / raw.unitsPerEm() * raw.pixelSize(), -at(6) / raw.unitsPerEm() * raw.pixelSize()};
        }
        it = cache.insert(key, {std::round(e.up), std::round(e.down)});
    }
    return *it;
}

/// Shaped once and kept: art made of captions repeats the same few letters by the thousand.
struct Shaped
{
    QStaticText text;
    double w = 0;
};
static const Shaped &shaped(const QString &text, const QFont &f)
{
    static QHash<QString, Shaped> cache;
    const QString key = f.key() + QChar(0) + text;
    auto it = cache.find(key);
    if (it == cache.end()) {
        if (cache.size() > 6000)
            cache.clear();
        Shaped s;
        s.text.setText(text);
        s.text.setTextFormat(Qt::PlainText);
        s.text.setPerformanceHint(QStaticText::AggressiveCaching);
        s.text.prepare({}, f);
        s.w = QFontMetricsF(f).horizontalAdvance(text);
        it = cache.insert(key, s);
    }
    return *it;
}

static void drawEdge(QPainter *p, const QPointF &at, const Piece &pc, int edge, QColor c, double scale)
{
    // Sizes of youtube.com's text shadows.
    const double e = qMax(1.0, scale), f2 = qMax(1.0, 2 * scale), h = qMax(1.0, 3 * scale), l = qMax(1.0, 5 * scale);
    const auto text = [&](const QPointF &d, const QColor &col) {
        p->setPen(col);
        p->drawText(at + d, pc.text);
    };
    if (edge == 1) {
        for (double d = e; d <= f2; d += 0.5)
            text({d, d}, c);
    } else if (edge == 2) {
        text({e, e}, c);
        QColor light(204, 204, 204);
        light.setAlpha(c.alpha());
        text({-e, -e}, pc.pen.edgeSet ? c : light);
    } else if (edge == 3 || edge == 4) { // a glow on every side, or a soft shadow below: blurred copies
        QPainterPath path;
        path.addText(at + (edge == 4 ? QPointF(f2, f2) : QPointF()), pc.font, pc.text);
        const double reach = edge == 3 ? f2 : l;
        const int steps = 5;
        for (int k = steps; k >= 1; --k) {
            QColor s = c;
            s.setAlphaF(float(c.alphaF() * (edge == 3 ? 0.42 : 0.16)));
            p->strokePath(path, QPen(s, 2 * reach * k / steps, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        if (edge == 4)
            p->fillPath(path, c);
        Q_UNUSED(h)
    }
}

QRectF TimedText::paintWindow(QPainter *p, const QRectF &pic, double floor, double t, const QList<const Para *> &paras, const CaptionOverrides &o,
                              const QPointF &moved) const
{
    const Para &head = *paras.last();
    Style style = m_styles.value(head.style);
    Place place = m_places.value(head.place);
    if (const auto it = m_windows.constFind(head.window); it != m_windows.cend() && !head.window.isEmpty()) {
        if (head.place < 0 && it->first >= 0)
            place = m_places.value(it->first);
        if (head.style < 0 && it->second >= 0)
            style = m_styles.value(it->second);
    }
    const double base = baseSize(pic), scale = base / 32;
    const bool vertical = style.print == 2 || style.print == 3;

    QList<Line> lines;
    lines << Line {};
    const double room = pic.width() * 0.96;
    const auto add = [&](const QString &text, const Pen &pn, bool newline) {
        Line *l = &lines.last();
        if (!text.isEmpty()) {
            Piece pc;
            pc.pen = pn;
            if (o.ink.isValid())
                pc.pen.ink.setRgb(o.ink.red(), o.ink.green(), o.ink.blue(), pc.pen.ink.alpha());
            if (o.back.isValid())
                pc.pen.back.setRgb(o.back.red(), o.back.green(), o.back.blue(), pc.pen.back.alpha());
            if (o.inkAlpha >= 0)
                pc.pen.ink.setAlphaF(float(o.inkAlpha));
            if (o.backAlpha >= 0)
                pc.pen.back.setAlphaF(float(o.backAlpha));
            pc.font = fontFor(pn, base, o);
            const QFontMetricsF fm(pc.font);
            const Extent ex = extent(pc.font);
            pc.text = text;
            // Wrapping, where a line is wider than YouTube allows: between words.
            while (!vertical && l->w + shaped(pc.text, pc.font).w > room && pc.text.contains(' '_L1)) {
                qsizetype cut = -1;
                for (qsizetype k = pc.text.indexOf(' '_L1); k >= 0; k = pc.text.indexOf(' '_L1, k + 1)) {
                    if (l->w + fm.horizontalAdvance(pc.text.left(k)) > room)
                        break;
                    cut = k;
                }
                if (cut < 0 && l->pieces.isEmpty())
                    break;
                if (cut >= 0) {
                    Piece part = pc;
                    part.text = pc.text.left(cut);
                    part.x = l->w;
                    part.w = fm.horizontalAdvance(part.text);
                    l->w += part.w;
                    l->ascent = qMax(l->ascent, ex.up);
                    l->descent = qMax(l->descent, ex.down);
                    l->pieces << part;
                    pc.text = pc.text.mid(cut + 1);
                }
                lines << Line {};
                l = &lines.last();
                if (cut < 0)
                    break;
            }
            pc.x = l->w;
            pc.w = shaped(pc.text, pc.font).w;
            pc.up = pn.offset == 2 ? fm.height() * 0.35 : pn.offset == 0 ? -fm.height() * 0.2 : 0;
            l->w += pc.w;
            l->ascent = qMax(l->ascent, ex.up + qMax(0.0, pc.up)); // whole pixels, as browsers do
            l->descent = qMax(l->descent, ex.down + qMax(0.0, -pc.up));
            if (pn.emphasis)
                l->head = qMax(l->head, fm.height() * 0.28);
            l->pieces << pc;
        }
        if (newline) {
            if (l->ascent == 0) { // an empty line is as tall as its text would be
                const Extent ex = extent(fontFor(pn, base, o));
                l->ascent = ex.up;
                l->descent = ex.down;
            }
            lines << Line {};
        }
    };
    for (const Para *para : paras) {
        for (const Run &r : para->runs) {
            if (r.at > t)
                continue;
            const Pen pn = pen(r.pen);
            if (pn.ruby == 2)
                continue; // only for readers without ruby
            if ((pn.ruby == 4 || pn.ruby == 5) && !lines.last().pieces.isEmpty()) {
                Line &l = lines.last();
                Piece &b = l.pieces.last();
                b.small = fontFor(pn, base * 0.5, o);
                (pn.ruby == 4 ? b.above : b.below) = r.text;
                const double h = QFontMetricsF(b.small).height();
                (pn.ruby == 4 ? l.head : l.foot) = qMax(pn.ruby == 4 ? l.head : l.foot, h);
                continue;
            }
            const auto parts = r.text.split('\n'_L1);
            for (qsizetype i = 0; i < parts.size(); ++i)
                add(parts[i], pn, i + 1 < parts.size());
        }
        if (paras.size() > 1 && para != paras.last() && !lines.last().pieces.isEmpty())
            lines << Line {};
    }
    while (lines.size() > 1 && lines.last().pieces.isEmpty())
        lines.removeLast();
    if (m_rolling)
        while (lines.size() > 2)
            lines.removeFirst();
    double w = 0, h = 0;
    for (const Line &l : std::as_const(lines)) {
        w = qMax(w, l.w);
        h += l.height();
    }
    if (h <= 0)
        return {};
    if (m_rolling && style.justify == 0 && place.cols > 0)
        w = qMax(w, base * 0.5 * place.cols);

    QSizeF size(w, h);
    if (vertical) { // characters below each other, lines beside each other
        double tall = 0, wide = 0;
        for (const Line &l : std::as_const(lines)) {
            double y = 0;
            for (const Piece &pc : l.pieces)
                y += QFontMetricsF(pc.font).height() * (pc.pen.packed ? 1 : pc.text.size());
            tall = qMax(tall, y);
            wide += l.ascent + l.descent;
        }
        size = QSizeF(wide, tall);
    }
    // YouTube keeps 2 % on every side: 0..100 is the part in between.
    const QPointF anchor(pic.left() + pic.width() * (0.02 + 0.0096 * place.x), pic.top() + pic.height() * (0.02 + 0.0096 * place.y));
    QPointF at(anchor.x() - size.width() * (place.anchor % 3) / 2.0, anchor.y() - size.height() * (place.anchor / 3) / 2.0);
    at += QPointF(moved.x() * pic.width(), moved.y() * pic.height());
    // Nothing may leave the picture; text that does not fit hangs out below, as it does there.
    if (size.width() <= pic.width())
        at.setX(qBound(pic.left(), at.x(), pic.right() - size.width()));
    if (size.height() <= pic.height())
        at.setY(qBound(pic.top(), at.y(), pic.bottom() - size.height()));
    if (place.anchor / 3 == 2 && at.y() + size.height() > floor && size.height() < pic.height() * 0.5)
        at.setY(qMax(pic.top(), floor - size.height())); // makes room for the controls
    const QRectF box(at, size);

    QColor fill = style.fill;
    if (o.window.isValid())
        fill.setRgb(o.window.red(), o.window.green(), o.window.blue(), fill.alpha());
    if (o.windowAlpha >= 0)
        fill.setAlphaF(float(o.windowAlpha));
    if (fill.alpha())
        p->fillRect(box.adjusted(-base * 0.25, -base * 0.1, base * 0.25, base * 0.1), fill);

    const auto ink = [&](const Piece &pc, const QPointF &b) {
        p->setFont(pc.font);
        const int edge = o.edge >= 0 ? o.edge : pc.pen.edge;
        if (edge)
            drawEdge(p, b, pc, edge,
                     o.edge >= 0 ? QColor(34, 34, 34, pc.pen.ink.alpha())
                                 : QColor(pc.pen.edgeInk.red(), pc.pen.edgeInk.green(), pc.pen.edgeInk.blue(), pc.pen.ink.alpha()),
                     scale);
        p->setPen(pc.pen.ink);
        p->drawStaticText(b - QPointF(0, QFontMetricsF(pc.font).ascent()), shaped(pc.text, pc.font).text);
    };
    if (vertical) {
        double x = style.print == 2 ? box.right() : box.left();
        for (const Line &l : std::as_const(lines)) {
            const double lw = l.ascent + l.descent;
            if (style.print == 2)
                x -= lw;
            double y = box.top();
            for (const Piece &pc : l.pieces) {
                const QFontMetricsF fm(pc.font);
                QStringList cells;
                if (pc.pen.packed)
                    cells << pc.text;
                else
                    for (QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, pc.text); f.position() >= 0 && f.position() < pc.text.size();) {
                        const auto from = f.position();
                        const auto to = f.toNextBoundary();
                        cells << pc.text.mid(from, (to < 0 ? pc.text.size() : to) - from);
                    }
                for (const QString &c : std::as_const(cells)) {
                    p->fillRect(QRectF(x, y, lw, fm.height()), pc.pen.back);
                    Piece one = pc;
                    one.text = c;
                    ink(one, {x + (lw - fm.horizontalAdvance(c)) / 2, y + fm.ascent()});
                    y += fm.height();
                }
            }
            if (style.print == 3)
                x += lw;
        }
        return box;
    }
    double y = box.top();
    for (const Line &l : std::as_const(lines)) { // all grounds before any text, so no letter is cut by its neighbor's
        const double x = style.justify == 0 ? box.left() : style.justify == 1 ? box.right() - l.w : box.left() + (box.width() - l.w) / 2;
        double from = 0, to = 0;
        QColor c;
        const auto flush = [&] {
            if (to > from && c.alpha())
                p->fillRect(QRectF(x + from, y + l.head, to - from, l.ascent + l.descent), c);
        };
        for (const Piece &pc : l.pieces) { // neighbors of one color are one ground, without seams
            if (pc.pen.back != c) {
                flush();
                c = pc.pen.back;
                from = pc.x;
            }
            to = pc.x + pc.w;
        }
        flush();
        y += l.height();
    }
    y = box.top();
    for (const Line &l : std::as_const(lines)) {
        const double x = style.justify == 0 ? box.left() : style.justify == 1 ? box.right() - l.w : box.left() + (box.width() - l.w) / 2;
        const double b = y + l.head + l.ascent;
        for (const Piece &pc : l.pieces) {
            if (pc.pen.ink.alpha())
                ink(pc, {x + pc.x, b - pc.up});
            const QFontMetricsF fm(pc.font);
            if (!pc.above.isEmpty() || !pc.below.isEmpty()) {
                p->setFont(pc.small);
                const QFontMetricsF sm(pc.small);
                p->setPen(pc.pen.ink);
                if (!pc.above.isEmpty())
                    p->drawText(QPointF(x + pc.x + (pc.w - sm.horizontalAdvance(pc.above)) / 2, b - l.ascent - sm.descent()), pc.above);
                if (!pc.below.isEmpty())
                    p->drawText(QPointF(x + pc.x + (pc.w - sm.horizontalAdvance(pc.below)) / 2, b + l.descent + sm.ascent()), pc.below);
            }
            if (pc.pen.emphasis) { // a dot over every letter
                p->setPen(Qt::NoPen);
                p->setBrush(pc.pen.ink);
                double cx = x + pc.x;
                for (const QChar ch : pc.text) {
                    const double cw = fm.horizontalAdvance(ch);
                    if (!ch.isSpace())
                        p->drawEllipse(QPointF(cx + cw / 2, b - fm.ascent() - fm.height() * 0.1), fm.height() * 0.07, fm.height() * 0.07);
                    cx += cw;
                }
            }
        }
        y += l.height();
    }
    return box;
}

QRectF TimedText::paint(QPainter *p, const QRectF &pic, double floor, double t, const CaptionOverrides &o, const QPointF &moved) const
{
    auto list = showing(t);
    if (list.isEmpty() || pic.height() < 60)
        return {};
    p->save();
    p->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p->setClipRect(pic);
    QRectF all;
    QSet<QString> done;
    for (int i : std::as_const(list)) {
        const Para &para = m_paras[i];
        QList<const Para *> group {&para};
        if (!para.window.isEmpty()) { // paragraphs of one window follow each other in it
            if (done.contains(para.window))
                continue;
            done.insert(para.window);
            group.clear();
            for (int k : std::as_const(list))
                if (m_paras[k].window == para.window)
                    group << &m_paras[k];
        }
        all |= paintWindow(p, pic, floor, t, group, o, moved);
    }
    p->restore();
    return all;
}

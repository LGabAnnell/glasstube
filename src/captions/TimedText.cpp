// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "captions/TimedText.h"
#include "desktop/Files.h"

#include "settings/Settings.h"

#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPainterPath>
#include <QRawFont>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QStaticText>
#include <QTextBoundaryFinder>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
using namespace Qt::StringLiterals;

bool CaptionOverrides::any() const
{
    return font || !qFuzzyCompare(size, 1.0) || ink.isValid() || back.isValid() || window.isValid() || inkAlpha >= 0 || backAlpha >= 0 || windowAlpha >= 0
        || edge >= 0;
}

CaptionOverrides CaptionOverrides::load()
{
    CaptionOverrides o;
    const auto color = [](const Setting<QString> &kept) { return QColor(kept.get()); }; // invalid when not chosen
    o.font = Settings::Captions::font.get();
    o.size = qBound(0.5, Settings::Captions::size.get(), 4.0);
    o.ink = color(Settings::Captions::textColor);
    o.back = color(Settings::Captions::backgroundColor);
    o.window = color(Settings::Captions::windowColor);
    o.inkAlpha = Settings::Captions::textOpacity.get();
    o.backAlpha = Settings::Captions::backgroundOpacity.get();
    o.windowAlpha = Settings::Captions::windowOpacity.get();
    o.edge = Settings::Captions::edge.get();
    return o;
}

void CaptionOverrides::save() const
{
    const auto color = [](const Setting<QString> &kept, const QColor &c) { c.isValid() ? kept.set(c.name()) : kept.reset(); };
    Settings::Captions::font.set(font);
    Settings::Captions::size.set(size);
    color(Settings::Captions::textColor, ink);
    color(Settings::Captions::backgroundColor, back);
    color(Settings::Captions::windowColor, window);
    Settings::Captions::textOpacity.set(inkAlpha);
    Settings::Captions::backgroundOpacity.set(backAlpha);
    Settings::Captions::windowOpacity.set(windowAlpha);
    Settings::Captions::edge.set(edge);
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

/// Reads YouTube's "timedtext format 3" (srv3): pens, window styles and places first, then the paragraphs.
class Srv3Reader
{
public:
    Srv3Reader(TimedText &out, const QByteArray &xml)
        : m_out(out)
        , m_xml(xml)
    {
    }
    /// False unless this is format 3.
    bool read();
    const QSet<int> &usedPens() const { return m_used; }

private:
    static int number(const QXmlStreamAttributes &a, const char *key, int fallback)
    {
        return a.hasAttribute(QLatin1String(key)) ? a.value(QLatin1String(key)).toInt() : fallback;
    }
    static TimedText::Pen applyPen(TimedText::Pen p, const QXmlStreamAttributes &a);
    int penFor(int paragraphPen, int spanPen);
    void readPen(const QXmlStreamAttributes &a);
    void readStyle(const QXmlStreamAttributes &a);
    void readPlace(const QXmlStreamAttributes &a);
    void readParagraph(const QXmlStreamAttributes &a);
    void addText(TimedText::Para &p, const QString &text, int pen, double at);

    TimedText &m_out;
    QXmlStreamReader m_xml;
    bool m_formatThree = false, m_inBody = false;
    QSet<int> m_used;
    QHash<int, QXmlStreamAttributes> m_penAttributes; // a span's pen is applied over its paragraph's
    QHash<QPair<int, int>, int> m_combined; // paragraph pen, span pen -> the pen made of both
    int m_lastCombined = 1 << 20; // ids for combined pens, above any the file uses
};

TimedText::Pen Srv3Reader::applyPen(TimedText::Pen p, const QXmlStreamAttributes &a)
{
    p.size = number(a, "sz", p.size);
    p.font = number(a, "fs", p.font);
    if (a.hasAttribute("b"_L1))
        p.bold = number(a, "b", 0);
    if (a.hasAttribute("i"_L1))
        p.italic = number(a, "i", 0);
    if (a.hasAttribute("u"_L1))
        p.underline = number(a, "u", 0);
    p.ink = color(a.value("fc"_L1).toString(), number(a, "fo", -1), p.ink);
    p.back = color(a.value("bc"_L1).toString(), number(a, "bo", -1), p.back);
    p.edge = number(a, "et", p.edge);
    if (a.hasAttribute("ec"_L1)) {
        p.edgeInk = color(a.value("ec"_L1).toString(), -1, p.edgeInk);
        p.edgeSet = true;
    }
    p.offset = number(a, "of", p.offset);
    p.ruby = number(a, "rb", p.ruby);
    p.emphasis = number(a, "te", p.emphasis);
    p.packed = number(a, "hg", p.packed);
    return p;
}

int Srv3Reader::penFor(int paragraphPen, int spanPen)
{
    if (paragraphPen < 0)
        return spanPen < 0 ? -1 : spanPen;
    if (spanPen < 0)
        return paragraphPen;
    const auto key = qMakePair(paragraphPen, spanPen);
    if (const auto it = m_combined.constFind(key); it != m_combined.cend())
        return *it;
    m_out.m_pens[++m_lastCombined] = applyPen(m_out.m_pens.value(paragraphPen), m_penAttributes.value(spanPen));
    m_combined[key] = m_lastCombined;
    return m_lastCombined;
}

void Srv3Reader::readPen(const QXmlStreamAttributes &a)
{
    const int id = number(a, "id", 0);
    m_penAttributes[id] = a;
    m_out.m_pens[id] = applyPen({}, a);
}

void Srv3Reader::readStyle(const QXmlStreamAttributes &a)
{
    TimedText::Style s;
    s.justify = number(a, "ju", 2);
    s.print = number(a, "pd", 0);
    s.scroll = number(a, "sd", 0);
    s.mode = number(a, "mh", 0);
    s.fill = color(a.value("wfc"_L1).toString(), number(a, "wfo", -1), s.fill);
    m_out.m_styles[number(a, "id", 0)] = s;
}

void Srv3Reader::readPlace(const QXmlStreamAttributes &a)
{
    TimedText::Place w;
    w.anchor = qBound(0, number(a, "ap", 7), 8);
    w.x = number(a, "ah", 50);
    w.y = number(a, "av", 100);
    w.rows = number(a, "rc", 0);
    w.cols = number(a, "cc", 0);
    w.given = true;
    m_out.m_places[number(a, "id", 0)] = w;
}

void Srv3Reader::addText(TimedText::Para &p, const QString &text, int pen, double at)
{
    // Text of one look and one moment stays one run, unless it is ruby, which belongs to the run before.
    const bool continues = !p.runs.isEmpty() && p.runs.last().pen == pen && qFuzzyCompare(p.runs.last().at + 1, at + 1) && m_out.m_pens.value(pen).ruby == 0;
    if (continues)
        p.runs.last().text += text;
    else
        p.runs << TimedText::Run {text, pen, at};
    if (pen >= 0)
        m_used.insert(pen);
}

void Srv3Reader::readParagraph(const QXmlStreamAttributes &a)
{
    TimedText::Para p;
    p.start = a.value("t"_L1).toDouble() / 1000;
    p.end = p.start + (a.hasAttribute("d"_L1) ? a.value("d"_L1).toDouble() / 1000 : 5);
    p.style = number(a, "ws", -1);
    p.place = number(a, "wp", -1);
    p.window = a.value("w"_L1).toString();
    p.append = number(a, "a", 0);
    const int own = number(a, "p", -1);
    int depth = 1, span = -1;
    double at = 0; // when the current span is said, after the paragraph starts
    while (!m_xml.atEnd() && depth) {
        m_xml.readNext();
        if (m_xml.isStartElement()) {
            ++depth;
            if (m_xml.name() == "s"_L1) {
                span = number(m_xml.attributes(), "p", -1);
                at = m_xml.attributes().value("t"_L1).toDouble() / 1000;
            } else if (m_xml.name() == "br"_L1) {
                p.runs << TimedText::Run {u"\n"_s, penFor(own, -1), p.start + at};
            }
        } else if (m_xml.isEndElement()) {
            --depth;
            if (m_xml.name() == "s"_L1)
                span = -1;
        } else if (m_xml.isCharacters() && !m_xml.text().isEmpty()) {
            addText(p, m_xml.text().toString(), penFor(own, span), p.start + at);
        }
    }
    if (!p.runs.isEmpty())
        m_out.m_paras << p;
}

bool Srv3Reader::read()
{
    while (!m_xml.atEnd()) {
        m_xml.readNext();
        if (!m_xml.isStartElement())
            continue;
        const auto a = m_xml.attributes();
        const auto name = m_xml.name();
        if (name == "timedtext"_L1) {
            if (a.value("format"_L1) != "3"_L1)
                return false;
            m_formatThree = true;
        } else if (name == "body"_L1)
            m_inBody = true;
        else if (name == "pen"_L1 && !m_inBody)
            readPen(a);
        else if (name == "ws"_L1 && !m_inBody)
            readStyle(a);
        else if (name == "wp"_L1 && !m_inBody)
            readPlace(a);
        else if (name == "w"_L1 && m_inBody)
            m_out.m_windows[a.value("id"_L1).toString()] = {number(a, "wp", -1), number(a, "ws", -1)};
        else if (name == "p"_L1 && m_inBody)
            readParagraph(a);
    }
    return m_formatThree;
}

TimedText TimedText::parse(const QByteArray &xml)
{
    TimedText t;
    Srv3Reader reader(t, xml);
    if (!reader.read())
        return {};
    std::stable_sort(t.m_paras.begin(), t.m_paras.end(), [](const Para &l, const Para &r) { return l.start < r.start; });
    t.judgeLooks(reader.usedPens());
    return t;
}

bool TimedText::pensHaveLooks(const QSet<int> &usedPens) const
{
    const Pen plain;
    for (int id : usedPens) {
        const Pen p = m_pens.value(id);
        if (p.size != plain.size || p.font || p.edge || p.offset != 1 || p.ruby || p.emphasis || p.bold || p.italic || p.underline || p.ink != plain.ink
            || p.back != plain.back)
            return true;
    }
    return false;
}

/// Decides how these captions are shown: rolling (automatic captions, a few words at a time),
/// styled (they ask for colors, places or effects of their own), or plain.
void TimedText::judgeLooks(const QSet<int> &usedPens)
{
    bool looks = pensHaveLooks(usedPens);
    qsizetype timed = 0, lines = 0, windows = 0;
    double before = -1;
    bool together = false; // lines placed apart that are shown at the same time
    for (const Para &p : std::as_const(m_paras)) {
        m_longest = qMax(m_longest, p.end - p.start);
        if (p.append)
            continue;
        ++lines;
        windows += !p.window.isEmpty();
        timed += p.runs.size() > 1 && p.runs.last().at > p.start;
        together |= p.window.isEmpty() && p.start < before - 0.05 && p.place >= 0;
        before = qMax(before, p.end);
        const Place w = m_places.value(p.place);
        if (p.window.isEmpty() && p.place >= 0)
            looks |= w.anchor != 7 || w.x != 50 || w.y < 90;
        if (p.style >= 0 && p.window.isEmpty())
            looks |= m_styles.value(p.style).print > 1 || m_styles.value(p.style).fill.alpha() > 0;
    }
    m_rolling = windows > lines / 2 && timed > 0;
    m_styled = (looks || together) && !m_rolling;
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
        const QDir d(Files::fonts());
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

namespace
{
/// Text of one look on one line.
struct Piece
{
    QString text;
    TimedText::Pen pen;
    QFont font;
    double x = 0, w = 0, up = 0; // up: raised above the base line
    QString above, below; // ruby
    QFont small;
};

struct Line
{
    QList<Piece> pieces;
    double w = 0, ascent = 0, descent = 0, head = 0, foot = 0; // head and foot: room for ruby and emphasis marks
    double height() const { return head + ascent + descent + foot; }
};

/// A shadow, outline or raised edge around the letters, sized as youtube.com's.
void drawEdge(QPainter *p, const QPointF &at, const Piece &pc, int edge, QColor c, double scale)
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

/// Turns the runs of a window into lines, wrapping them between words where they are wider than YouTube allows.
class LineBuilder
{
public:
    LineBuilder(double base, double room, bool vertical, const CaptionOverrides &o)
        : m_base(base)
        , m_room(room)
        , m_vertical(vertical)
        , m_overrides(o)
    {
        lines << Line {};
    }
    void add(const QString &text, const TimedText::Pen &pen, bool newline);
    /// Ruby text belongs over or under the piece before it.
    bool addRuby(const QString &text, const TimedText::Pen &pen);
    void endParagraph()
    {
        if (!lines.last().pieces.isEmpty())
            lines << Line {};
    }
    QList<Line> lines;

private:
    Piece pieceFor(const QString &text, const TimedText::Pen &pen) const;
    void wrap(Piece &pc, Line *&line);
    void append(Piece pc, Line &line, const TimedText::Pen &pen);
    double m_base, m_room;
    bool m_vertical;
    const CaptionOverrides &m_overrides;
};

Piece LineBuilder::pieceFor(const QString &text, const TimedText::Pen &pen) const
{
    const CaptionOverrides &o = m_overrides;
    Piece pc;
    pc.pen = pen;
    if (o.ink.isValid())
        pc.pen.ink.setRgb(o.ink.red(), o.ink.green(), o.ink.blue(), pc.pen.ink.alpha());
    if (o.back.isValid())
        pc.pen.back.setRgb(o.back.red(), o.back.green(), o.back.blue(), pc.pen.back.alpha());
    if (o.inkAlpha >= 0)
        pc.pen.ink.setAlphaF(float(o.inkAlpha));
    if (o.backAlpha >= 0)
        pc.pen.back.setAlphaF(float(o.backAlpha));
    pc.font = fontFor(pen, m_base, o);
    pc.text = text;
    return pc;
}

/// While `pc` is too wide for the rest of `line`, moves what fits there and starts a new line.
void LineBuilder::wrap(Piece &pc, Line *&line)
{
    const QFontMetricsF fm(pc.font);
    const Extent ex = extent(pc.font);
    while (!m_vertical && line->w + shaped(pc.text, pc.font).w > m_room && pc.text.contains(' '_L1)) {
        qsizetype cut = -1; // the last space before the edge
        for (qsizetype k = pc.text.indexOf(' '_L1); k >= 0; k = pc.text.indexOf(' '_L1, k + 1)) {
            if (line->w + fm.horizontalAdvance(pc.text.left(k)) > m_room)
                break;
            cut = k;
        }
        if (cut < 0 && line->pieces.isEmpty())
            return; // one word wider than everything: it stays whole
        if (cut >= 0) {
            Piece part = pc;
            part.text = pc.text.left(cut);
            part.x = line->w;
            part.w = fm.horizontalAdvance(part.text);
            line->w += part.w;
            line->ascent = qMax(line->ascent, ex.up);
            line->descent = qMax(line->descent, ex.down);
            line->pieces << part;
            pc.text = pc.text.mid(cut + 1);
        }
        lines << Line {};
        line = &lines.last();
        if (cut < 0)
            return;
    }
}

void LineBuilder::append(Piece pc, Line &line, const TimedText::Pen &pen)
{
    const QFontMetricsF fm(pc.font);
    const Extent ex = extent(pc.font);
    pc.x = line.w;
    pc.w = shaped(pc.text, pc.font).w;
    pc.up = pen.offset == 2 ? fm.height() * 0.35 : pen.offset == 0 ? -fm.height() * 0.2 : 0;
    line.w += pc.w;
    line.ascent = qMax(line.ascent, ex.up + qMax(0.0, pc.up)); // whole pixels, as browsers do
    line.descent = qMax(line.descent, ex.down + qMax(0.0, -pc.up));
    if (pen.emphasis)
        line.head = qMax(line.head, fm.height() * 0.28);
    line.pieces << pc;
}

void LineBuilder::add(const QString &text, const TimedText::Pen &pen, bool newline)
{
    Line *line = &lines.last();
    if (!text.isEmpty()) {
        Piece pc = pieceFor(text, pen);
        wrap(pc, line);
        append(pc, *line, pen);
    }
    if (!newline)
        return;
    if (line->ascent == 0) { // an empty line is as tall as its text would be
        const Extent ex = extent(fontFor(pen, m_base, m_overrides));
        line->ascent = ex.up;
        line->descent = ex.down;
    }
    lines << Line {};
}

bool LineBuilder::addRuby(const QString &text, const TimedText::Pen &pen)
{
    if (lines.last().pieces.isEmpty())
        return false;
    Line &line = lines.last();
    Piece &base = line.pieces.last();
    const bool over = pen.ruby == 4;
    base.small = fontFor(pen, m_base * 0.5, m_overrides);
    (over ? base.above : base.below) = text;
    double &room = over ? line.head : line.foot;
    room = qMax(room, QFontMetricsF(base.small).height());
    return true;
}

/// The size of the text, written across or, for vertical scripts, down.
QSizeF measure(const QList<Line> &lines, bool vertical)
{
    if (!vertical) {
        double w = 0, h = 0;
        for (const Line &l : lines) {
            w = qMax(w, l.w);
            h += l.height();
        }
        return {w, h};
    }
    double tall = 0, wide = 0; // characters below each other, lines beside each other
    for (const Line &l : lines) {
        double y = 0;
        for (const Piece &pc : l.pieces)
            y += QFontMetricsF(pc.font).height() * (pc.pen.packed ? 1 : pc.text.size());
        tall = qMax(tall, y);
        wide += l.ascent + l.descent;
    }
    return {wide, tall};
}

/// Where the window goes: at its place, inside the picture, and above the player's controls.
QRectF placeWindow(const QSizeF &size, const TimedText::Place &place, const QRectF &pic, double floor, const QPointF &moved)
{
    // YouTube keeps 2 % on every side: 0..100 is the part in between.
    const QPointF anchor(pic.left() + pic.width() * (0.02 + 0.0096 * place.x), pic.top() + pic.height() * (0.02 + 0.0096 * place.y));
    QPointF at(anchor.x() - size.width() * (place.anchor % 3) / 2.0, anchor.y() - size.height() * (place.anchor / 3) / 2.0);
    at += QPointF(moved.x() * pic.width(), moved.y() * pic.height());
    // Nothing may leave the picture; text that does not fit hangs out below, as it does there.
    if (size.width() <= pic.width())
        at.setX(qBound(pic.left(), at.x(), pic.right() - size.width()));
    if (size.height() <= pic.height())
        at.setY(qBound(pic.top(), at.y(), pic.bottom() - size.height()));
    const bool atBottom = place.anchor / 3 == 2;
    if (atBottom && at.y() + size.height() > floor && size.height() < pic.height() * 0.5)
        at.setY(qMax(pic.top(), floor - size.height())); // makes room for the controls
    return {at, size};
}

void paintFill(QPainter *p, const QRectF &box, QColor fill, const CaptionOverrides &o, double base)
{
    if (o.window.isValid())
        fill.setRgb(o.window.red(), o.window.green(), o.window.blue(), fill.alpha());
    if (o.windowAlpha >= 0)
        fill.setAlphaF(float(o.windowAlpha));
    if (fill.alpha())
        p->fillRect(box.adjusted(-base * 0.25, -base * 0.1, base * 0.25, base * 0.1), fill);
}

/// The letters of a piece, with their edge, standing on `baseline`.
void inkPiece(QPainter *p, const Piece &pc, const QPointF &baseline, const CaptionOverrides &o, double scale)
{
    p->setFont(pc.font);
    const int edge = o.edge >= 0 ? o.edge : pc.pen.edge;
    if (edge) {
        const QColor &e = pc.pen.edgeInk;
        const QColor edgeColor = o.edge >= 0 ? QColor(34, 34, 34, pc.pen.ink.alpha()) : QColor(e.red(), e.green(), e.blue(), pc.pen.ink.alpha());
        drawEdge(p, baseline, pc, edge, edgeColor, scale);
    }
    p->setPen(pc.pen.ink);
    p->drawStaticText(baseline - QPointF(0, QFontMetricsF(pc.font).ascent()), shaped(pc.text, pc.font).text);
}

/// One character per cell, unless the pen packs the text into one.
QStringList cells(const Piece &pc)
{
    if (pc.pen.packed)
        return {pc.text};
    QStringList out;
    for (QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, pc.text); f.position() >= 0 && f.position() < pc.text.size();) {
        const auto from = f.position();
        const auto to = f.toNextBoundary();
        out << pc.text.mid(from, (to < 0 ? pc.text.size() : to) - from);
    }
    return out;
}

/// Vertical scripts: each line a column, right to left (print 2) or left to right (print 3).
void paintVertical(QPainter *p, const QList<Line> &lines, const QRectF &box, int print, const CaptionOverrides &o, double scale)
{
    double x = print == 2 ? box.right() : box.left();
    for (const Line &l : lines) {
        const double lw = l.ascent + l.descent;
        if (print == 2)
            x -= lw;
        double y = box.top();
        for (const Piece &pc : l.pieces) {
            const QFontMetricsF fm(pc.font);
            for (const QString &c : cells(pc)) {
                p->fillRect(QRectF(x, y, lw, fm.height()), pc.pen.back);
                Piece one = pc;
                one.text = c;
                inkPiece(p, one, {x + (lw - fm.horizontalAdvance(c)) / 2, y + fm.ascent()}, o, scale);
                y += fm.height();
            }
        }
        if (print == 3)
            x += lw;
    }
}

double lineLeft(const Line &l, const QRectF &box, int justify)
{
    if (justify == 0)
        return box.left();
    return justify == 1 ? box.right() - l.w : box.left() + (box.width() - l.w) / 2;
}

/// The colored grounds behind the text. Neighbors of one color are one ground, without seams.
void paintGrounds(QPainter *p, const QList<Line> &lines, const QRectF &box, int justify)
{
    double y = box.top();
    for (const Line &l : lines) {
        const double x = lineLeft(l, box, justify);
        double from = 0, to = 0;
        QColor c;
        const auto flush = [&] {
            if (to > from && c.alpha())
                p->fillRect(QRectF(x + from, y + l.head, to - from, l.ascent + l.descent), c);
        };
        for (const Piece &pc : l.pieces) {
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
}

void paintRuby(QPainter *p, const Piece &pc, double x, double baseline, const Line &l)
{
    if (pc.above.isEmpty() && pc.below.isEmpty())
        return;
    p->setFont(pc.small);
    const QFontMetricsF sm(pc.small);
    p->setPen(pc.pen.ink);
    if (!pc.above.isEmpty())
        p->drawText(QPointF(x + (pc.w - sm.horizontalAdvance(pc.above)) / 2, baseline - l.ascent - sm.descent()), pc.above);
    if (!pc.below.isEmpty())
        p->drawText(QPointF(x + (pc.w - sm.horizontalAdvance(pc.below)) / 2, baseline + l.descent + sm.ascent()), pc.below);
}

/// Emphasis marks: a dot over every letter.
void paintEmphasis(QPainter *p, const Piece &pc, double x, double baseline)
{
    const QFontMetricsF fm(pc.font);
    p->setPen(Qt::NoPen);
    p->setBrush(pc.pen.ink);
    for (const QChar ch : pc.text) {
        const double cw = fm.horizontalAdvance(ch);
        if (!ch.isSpace())
            p->drawEllipse(QPointF(x + cw / 2, baseline - fm.ascent() - fm.height() * 0.1), fm.height() * 0.07, fm.height() * 0.07);
        x += cw;
    }
}

void paintText(QPainter *p, const QList<Line> &lines, const QRectF &box, int justify, const CaptionOverrides &o, double scale)
{
    double y = box.top();
    for (const Line &l : lines) {
        const double x = lineLeft(l, box, justify);
        const double baseline = y + l.head + l.ascent;
        for (const Piece &pc : l.pieces) {
            if (pc.pen.ink.alpha())
                inkPiece(p, pc, {x + pc.x, baseline - pc.up}, o, scale);
            paintRuby(p, pc, x + pc.x, baseline, l);
            if (pc.pen.emphasis)
                paintEmphasis(p, pc, x + pc.x, baseline);
        }
        y += l.height();
    }
}
}

/// The style and place of a window: those of its first paragraph, else those its window names.
std::pair<TimedText::Style, TimedText::Place> TimedText::windowLook(const Para &head) const
{
    Style style = m_styles.value(head.style);
    Place place = m_places.value(head.place);
    const auto it = m_windows.constFind(head.window);
    if (it == m_windows.cend() || head.window.isEmpty())
        return {style, place};
    if (head.place < 0 && it->first >= 0)
        place = m_places.value(it->first);
    if (head.style < 0 && it->second >= 0)
        style = m_styles.value(it->second);
    return {style, place};
}

QRectF TimedText::paintWindow(QPainter *p, const QRectF &pic, double floor, double t, const QList<const Para *> &paras, const CaptionOverrides &o,
                              const QPointF &moved) const
{
    const auto [style, place] = windowLook(*paras.last());
    const double base = baseSize(pic), scale = base / 32;
    const bool vertical = style.print == 2 || style.print == 3;
    LineBuilder builder(base, pic.width() * 0.96, vertical, o);
    for (const Para *para : paras) {
        for (const Run &r : para->runs) {
            const Pen pn = pen(r.pen);
            if (r.at > t || pn.ruby == 2) // not said yet; or for readers without ruby only
                continue;
            if ((pn.ruby == 4 || pn.ruby == 5) && builder.addRuby(r.text, pn))
                continue;
            const auto parts = r.text.split('\n'_L1);
            for (qsizetype i = 0; i < parts.size(); ++i)
                builder.add(parts[i], pn, i + 1 < parts.size());
        }
        if (paras.size() > 1 && para != paras.last())
            builder.endParagraph();
    }
    QList<Line> &lines = builder.lines;
    while (lines.size() > 1 && lines.last().pieces.isEmpty())
        lines.removeLast();
    while (m_rolling && lines.size() > 2) // automatic captions show the last two lines
        lines.removeFirst();
    QSizeF size = measure(lines, false);
    if (size.height() <= 0)
        return {};
    if (m_rolling && style.justify == 0 && place.cols > 0)
        size.setWidth(qMax(size.width(), base * 0.5 * place.cols));
    if (vertical)
        size = measure(lines, true);
    const QRectF box = placeWindow(size, place, pic, floor, moved);
    paintFill(p, box, style.fill, o, base);
    if (vertical) {
        paintVertical(p, lines, box, style.print, o, scale);
        return box;
    }
    paintGrounds(p, lines, box, style.justify); // all grounds before any text, so no letter is cut by its neighbor's
    paintText(p, lines, box, style.justify, o, scale);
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

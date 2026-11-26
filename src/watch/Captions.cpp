// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "watch/Captions.h"

#include <QGuiApplication>
#include <QPainterPath>
#include <QSettings>
#include <QTextLayout>

#include <algorithm>
#include <cmath>
using namespace Qt::StringLiterals;

static QSettings settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, u"glasstube"_s, u"glasstube"_s);
}

CaptionStyle CaptionStyle::load()
{
    const auto s = settings();
    CaptionStyle c;
    c.back = Back(qBound(0, s.value("captions/back", 0).toInt(), 3));
    c.scale = qBound(0.5, s.value("captions/scale", 1.0).toDouble(), 2.5);
    c.authored = s.value("captions/authored", true).toBool();
    c.words = s.value("captions/words", true).toBool();
    c.bold = s.value("captions/bold", true).toBool();
    c.color = QColor(s.value("captions/color", u"#ffffff"_s).toString());
    c.place = s.value("captions/place", c.place).toPointF();
    return c;
}

void CaptionStyle::save() const
{
    auto s = settings();
    s.setValue("captions/back", int(back));
    s.setValue("captions/scale", scale);
    s.setValue("captions/authored", authored);
    s.setValue("captions/words", words);
    s.setValue("captions/bold", bold);
    s.setValue("captions/color", color.name());
    s.setValue("captions/place", place);
}

void Captions::setTimed(const TimedText &t)
{
    setCues(t.cues());
    m_timed = t;
    if (asYouTube() && !m_cues.isEmpty()) { // finds the fonts now rather than in the middle of a frame
        QPixmap pm(320, 180);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        m_timed.paint(&p, pm.rect(), 180, m_cues.first().start + 0.01, m_overrides);
        m_timed.paint(&p, pm.rect(), 180, m_cues.value(m_cues.size() / 2).start + 0.01, m_overrides);
    }
}

void Captions::overridesChanged()
{
    ++m_revision;
    m_overrides.save();
}

bool Captions::asYouTube() const
{
    return !m_timed.empty() && (m_style.back == CaptionStyle::YouTube || (m_style.authored && m_timed.styled()));
}

void Captions::setCues(const QList<Cue> &cues)
{
    m_timed = {};
    ++m_revision;
    m_cues = cues;
    // Automatic captions come a few words at a time and roll; written ones stand on their own.
    qsizetype timed = 0;
    for (const Cue &c : cues)
        timed += c.words.size() > 1;
    m_rolling = timed > cues.size() / 2;
    if (m_rolling)
        for (qsizetype i = 0; i + 1 < m_cues.size(); ++i) // a line stays until the next has begun
            m_cues[i].end = qMax(m_cues[i].end, qMin(m_cues[i + 1].start, m_cues[i].end + 2));
}

QList<int> Captions::showing(double t) const
{
    QList<int> out;
    for (qsizetype i = 0; i < m_cues.size() && m_cues[i].start <= t; ++i)
        if (t < m_cues[i].end)
            out << int(i);
    if (m_rolling && !out.isEmpty()) { // the line before stays above
        const int last = out.last();
        out.clear();
        if (last > 0 && m_cues[last].start - m_cues[last - 1].end < 1.5)
            out << last - 1;
        out << last;
    }
    while (out.size() > 3)
        out.removeFirst();
    return out;
}

int Captions::key(double t) const
{
    if (asYouTube())
        return m_timed.key(t);
    int k = 0;
    const auto s = showing(t);
    for (int i : s) {
        k = k * 31 + i + 1;
        const Cue &c = m_cues[i];
        if (m_style.words)
            for (const auto &w : c.words)
                k += w.first <= t;
        if (t - c.start < 0.25) // sliding in
            k = k * 31 + int((t - c.start) * 100);
    }
    return k;
}

QString Captions::textAt(double t) const
{
    QStringList l;
    const auto s = showing(t);
    for (int i : s)
        l << m_cues[i].text;
    return l.join('\n'_L1);
}

QRectF Captions::paint(QPainter *p, const QRectF &pic, double floor, double time)
{
    if (asYouTube()) {
        // Thousands of colored letters can be on the picture: drawn once, then kept until they change.
        const qreal dpr = p->device()->devicePixelRatioF();
        const QPointF moved = m_style.place - CaptionStyle().place;
        const QString key = u"%1 %2 %3 %4 %5 %6 %7 %8"_s.arg(m_timed.key(time))
                                .arg(pic.width())
                                .arg(pic.height())
                                .arg(dpr)
                                .arg(int(floor - pic.top()))
                                .arg(moved.x())
                                .arg(moved.y())
                                .arg(m_revision);
        if (key != m_cacheKey) {
            m_cacheKey = key;
            m_cacheBox = {};
            if (m_timed.showing(time).isEmpty()) {
                m_cache = {};
            } else {
                if (m_cache.size() != (pic.size() * dpr).toSize()) {
                    m_cache = QPixmap((pic.size() * dpr).toSize());
                    m_cache.setDevicePixelRatio(dpr);
                }
                m_cache.fill(Qt::transparent);
                QPainter q(&m_cache);
                m_cacheBox = m_timed.paint(&q, QRectF(QPointF(), pic.size()), floor - pic.top(), time, m_overrides, moved);
            }
        }
        if (!m_cache.isNull())
            p->drawPixmap(pic.topLeft(), m_cache);
        return m_cacheBox.isEmpty() ? QRectF() : m_cacheBox.translated(pic.topLeft());
    }
    const auto list = showing(time);
    if (list.isEmpty() || pic.height() < 80)
        return {};
    QFont f = QGuiApplication::font();
    f.setPixelSize(qMax(11, int(std::pow(pic.height() / 720.0, 0.72) * 34 * m_style.scale)));
    f.setWeight(m_style.bold ? QFont::DemiBold : QFont::Medium);
    f.setHintingPreference(QFont::PreferNoHinting);
    const QFontMetricsF fm(f);
    const double maxW = pic.width() * 0.86, padX = fm.height() * 0.42, padY = fm.height() * 0.14, gap = fm.height() * 0.12;

    struct Line
    {
        QString text;
        double w;
        int cue;
        qsizetype from; // where in the cue's text
    };
    QList<Line> lines;
    for (int i : list) {
        const auto parts = m_cues[i].text.split('\n'_L1);
        qsizetype from = 0;
        for (const QString &part : parts) {
            QTextLayout tl(part, f);
            QTextOption o;
            o.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            tl.setTextOption(o);
            tl.beginLayout();
            for (QTextLine l = tl.createLine(); l.isValid(); l = tl.createLine()) {
                l.setLineWidth(maxW);
                const QString t = part.mid(l.textStart(), l.textLength()).trimmed();
                const qsizetype lead = part.mid(l.textStart(), l.textLength()).indexOf(t);
                lines << Line {t, fm.horizontalAdvance(t), i, from + l.textStart() + lead};
            }
            tl.endLayout();
            from += part.size() + 1;
        }
    }
    while (lines.size() > 4)
        lines.removeFirst();

    const double lh = fm.height() + 2 * padY, total = lines.size() * lh + (lines.size() - 1) * gap;
    const double bottom = qMin(floor, pic.top() + m_style.place.y() * pic.height());
    double y = qMax(pic.top() + 4, bottom - total);
    const double cx = pic.left() + m_style.place.x() * pic.width();
    QRectF all;

    p->save();
    p->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    for (const Line &l : lines) {
        const Cue &c = m_cues[l.cue];
        // New lines slide up and fade in; the line before steps back.
        const double in = qBound(0.0, (time - c.start) / 0.18, 1.0), ease = 1 - std::pow(1 - in, 3);
        const bool older = m_rolling && l.cue != list.last();
        p->setOpacity((older ? 0.72 : 1) * ease);
        const double w = l.w + 2 * padX;
        const double x = qBound(pic.left() + 4, cx - w / 2, qMax(pic.left() + 4, pic.right() - w - 4));
        const QRectF box(x, y + (1 - ease) * lh * 0.35, w, lh);
        all |= box;
        if (m_style.back == CaptionStyle::Glass) {
            QLinearGradient g(box.topLeft(), box.bottomLeft());
            g.setColorAt(0, QColor(38, 40, 46, 190));
            g.setColorAt(1, QColor(12, 13, 16, 205));
            p->setBrush(g);
            p->setPen(QPen(QColor(255, 255, 255, 38), 1));
            p->drawRoundedRect(box, lh * 0.32, lh * 0.32);
        } else if (m_style.back == CaptionStyle::Box) {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0, 0, 0, 225));
            p->drawRect(box);
        }
        const QPointF base(box.left() + padX, box.top() + padY + fm.ascent());
        QPainterPath text;
        text.addText(base, f, l.text);
        if (m_style.back == CaptionStyle::Outline) {
            p->strokePath(text, QPen(QColor(0, 0, 0, 215), qMax(2.5, fm.height() * 0.15), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        } else { // a hint of depth
            p->fillPath(text.translated(0, qMax(1.0, fm.height() * 0.03)), QColor(0, 0, 0, 120));
        }
        const bool light = m_style.words && c.words.size() > 1 && !older && !l.text.isRightToLeft();
        QColor dim = m_style.color;
        dim.setAlphaF(0.55f);
        p->fillPath(text, light ? dim : m_style.color);
        if (light) { // what has been said, with a soft edge on the current word
            qsizetype at = 0;
            double lit = 0;
            for (qsizetype k = 0; k < c.words.size(); ++k) {
                const QString &word = c.words[k].second;
                const qsizetype pos = c.text.indexOf(word, at);
                if (pos < 0)
                    continue;
                at = pos + word.size();
                if (pos < l.from || pos >= l.from + l.text.size())
                    continue;
                const double start = c.words[k].first, next = k + 1 < c.words.size() ? c.words[k + 1].first : qMin(c.end, start + 0.5);
                const double a = fm.horizontalAdvance(l.text.left(pos - l.from)),
                             b = fm.horizontalAdvance(l.text.left(qMin(l.text.size(), pos - l.from + word.size())));
                if (time >= start)
                    lit = a + (b - a) * qBound(0.0, (time - start) / qMax(0.06, qMin(0.28, next - start)), 1.0);
            }
            if (lit > 0) {
                const double edge = fm.height() * 0.35;
                QLinearGradient g(base.x() + lit - edge * 0.2, 0, base.x() + lit + edge, 0);
                g.setColorAt(0, m_style.color);
                QColor out = m_style.color;
                out.setAlpha(0);
                g.setColorAt(1, out);
                p->fillPath(text, g);
            }
        }
        y += lh + gap;
    }
    p->restore();
    return all;
}

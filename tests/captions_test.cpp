// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// YouTube's own caption format: what is read, where it goes, and how it looks.
#include "captions/Captions.h"
#include "captions/TimedText.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QTest>
using namespace Qt::StringLiterals;

class CaptionsTest : public QObject
{
    Q_OBJECT
    static QByteArray doc(const QByteArray &head, const QByteArray &body)
    {
        return "<?xml version=\"1.0\" encoding=\"utf-8\" ?><timedtext format=\"3\"><head>" + head + "</head><body>" + body + "</body></timedtext>";
    }
    static QImage draw(const TimedText &t, double at, const CaptionOverrides &o = {}, QRectF *box = nullptr, QSize size = {1280, 720})
    {
        QImage i(size, QImage::Format_ARGB32_Premultiplied);
        i.fill(Qt::transparent);
        QPainter p(&i);
        const QRectF r = t.paint(&p, QRectF(QPointF(), size), size.height(), at, o);
        if (box)
            *box = r;
        return i;
    }
    static int count(const QImage &i, QRgb c, int tolerance = 40)
    {
        int n = 0;
        for (int y = 0; y < i.height(); ++y)
            for (int x = 0; x < i.width(); ++x) {
                const QRgb p = i.pixel(x, y);
                n += qAlpha(p) > 200 && qAbs(qRed(p) - qRed(c)) < tolerance && qAbs(qGreen(p) - qGreen(c)) < tolerance && qAbs(qBlue(p) - qBlue(c)) < tolerance;
            }
        return n;
    }

private Q_SLOTS:
    void plain()
    {
        const auto t = TimedText::parse(doc({}, "<p t=\"1000\" d=\"2000\">Hello &amp; welcome</p><p t=\"4000\" d=\"1000\">Two\nlines</p>"));
        QVERIFY(!t.empty());
        QVERIFY(!t.styled());
        QVERIFY(!t.rolling());
        const auto c = t.cues();
        QCOMPARE(c.size(), 2);
        QCOMPARE(c[0].text, u"Hello & welcome"_s);
        QCOMPARE(c[0].end, 3.0);
        QCOMPARE(c[1].text, u"Two\nlines"_s);
        QRectF box;
        draw(t, 2, {}, &box);
        // YouTube's place: the middle, 2 % above the lower edge; 16 px per 360 px.
        QVERIFY(qAbs(box.center().x() - 640) < 1);
        QVERIFY(qAbs(box.bottom() - 720 * 0.98) < 1);
        QVERIFY2(qAbs(box.height() - 32 * 1.172) < 1.5, qPrintable(QString::number(box.height()))); // Roboto's line
        draw(t, 3.5, {}, &box);
        QVERIFY(box.isEmpty());
        QVERIFY(TimedText::parse("WEBVTT\n\n").empty());
        QVERIFY(TimedText::parse("not xml <<<").empty());
    }
    void colorsAndEdges()
    {
        const auto t
            = TimedText::parse(doc("<pen id=\"1\" fc=\"#FF0000\" bo=\"0\"/><pen id=\"2\" fc=\"#00FF00\" bc=\"#0000FF\" bo=\"254\" b=\"1\" sz=\"300\"/>",
                                   "<p t=\"0\" d=\"1000\"><s p=\"1\">RRRR</s><s p=\"2\">GGGG</s></p>"));
        QVERIFY(t.styled());
        QRectF box;
        const QImage i = draw(t, 0.5, {}, &box);
        QVERIFY(count(i, qRgb(255, 0, 0)) > 200);
        QVERIFY(count(i, qRgb(0, 255, 0)) > 300);
        QVERIFY(count(i, qRgb(0, 0, 255)) > 2000);
        QVERIFY(qAbs(box.height() - 48 * 1.172) < 2); // 300 % is half as large again
        for (int edge = 1; edge <= 4; ++edge) {
            const auto e = TimedText::parse(
                doc("<pen id=\"1\" bo=\"0\" et=\"" + QByteArray::number(edge) + "\" ec=\"#FF00FF\"/>", "<p t=\"0\" d=\"1000\" p=\"1\">Edge</p>"));
            QVERIFY(e.styled());
            QVERIFY2(count(draw(e, 0.5), qRgb(255, 0, 255), 90) > 30, qPrintable(QString::number(edge)));
        }
        // a paragraph's pen is the base of its spans'
        const auto n = TimedText::parse(
            doc("<pen id=\"1\" fc=\"#FF0000\" bo=\"0\"/><pen id=\"2\" i=\"1\"/>", "<p t=\"0\" d=\"1000\" p=\"1\">plain <s p=\"2\">slanted</s></p>"));
        QVERIFY(count(draw(n, 0.5), qRgb(255, 255, 255)) == 0);
    }
    void places()
    {
        for (int ap = 0; ap < 9; ++ap) {
            const auto t
                = TimedText::parse(doc("<wp id=\"1\" ap=\"" + QByteArray::number(ap) + "\" ah=\"50\" av=\"50\"/>", "<p t=\"0\" d=\"1000\" wp=\"1\">Here</p>"));
            QVERIFY(t.styled());
            QRectF b;
            draw(t, 0.5, {}, &b);
            QVERIFY(qAbs(b.left() + b.width() * (ap % 3) / 2 - 640) < 1);
            QVERIFY(qAbs(b.top() + b.height() * (ap / 3) / 2 - 360) < 1);
        }
        const auto t = TimedText::parse(doc("<wp id=\"1\" ap=\"0\" ah=\"0\" av=\"0\"/><wp id=\"2\" ap=\"8\" ah=\"100\" av=\"100\"/>",
                                            "<p t=\"0\" d=\"1000\" wp=\"1\">A</p><p t=\"0\" d=\"1000\" wp=\"2\">B</p>"));
        QRectF b;
        draw(t, 0.5, {}, &b);
        QVERIFY(qAbs(b.left() - 1280 * 0.02) < 1 && qAbs(b.top() - 720 * 0.02) < 1 && qAbs(b.right() - 1280 * 0.98) < 1 && qAbs(b.bottom() - 720 * 0.98) < 1);
    }
    void karaoke()
    {
        const auto t = TimedText::parse(
            doc("<pen id=\"1\" fc=\"#FF0000\" bo=\"0\"/>", "<p t=\"1000\" d=\"3000\" p=\"1\"><s>one </s><s t=\"1000\">two </s><s t=\"2000\">three</s></p>"));
        QRectF a, b, c;
        draw(t, 1.5, {}, &a);
        draw(t, 2.5, {}, &b);
        draw(t, 3.5, {}, &c);
        QVERIFY(a.width() < b.width() && b.width() < c.width());
        QVERIFY(t.key(1.5) != t.key(2.5));
        QCOMPARE(t.key(1.5), t.key(1.6));
    }
    void automatic()
    {
        const auto t = TimedText::parse(
            doc("<ws id=\"0\"/><ws id=\"1\" mh=\"2\" ju=\"0\" sd=\"3\"/><wp id=\"0\"/><wp id=\"1\" ap=\"6\" ah=\"20\" av=\"100\" rc=\"2\" cc=\"40\"/>",
                "<w t=\"0\" id=\"1\" wp=\"1\" ws=\"1\"/><p t=\"160\" d=\"4880\" w=\"1\"><s ac=\"0\">never</s><s t=\"320\" ac=\"0\"> gonna</s><s t=\"640\" "
                "ac=\"0\"> give</s></p>"
                "<p t=\"2149\" d=\"2691\" w=\"1\" a=\"1\">\n</p><p t=\"2159\" d=\"4880\" w=\"1\"><s ac=\"0\">you</s><s t=\"320\" ac=\"0\"> up</s></p>"));
        QVERIFY(t.rolling());
        QVERIFY(!t.styled());
        const auto c = t.cues();
        QCOMPARE(c.size(), 2);
        QCOMPARE(c[0].text, u"never gonna give"_s);
        QCOMPARE(c[0].words.size(), 3);
        QCOMPARE(c[0].words[1].first, 0.48);
        QCOMPARE(c[1].text, u"you up"_s);
        QRectF b;
        draw(t, 2.6, {}, &b);
        QVERIFY(b.height() > 32 * 1.172 * 1.9); // both lines
    }
    void rubyAndVertical()
    {
        const auto r = TimedText::parse(
            doc("<pen id=\"1\" rb=\"1\"/><pen id=\"2\" rb=\"2\"/><pen id=\"3\" rb=\"4\"/>",
                "<p t=\"0\" d=\"1000\"><s p=\"1\">\xe6\xbc\xa2</s><s p=\"2\">(</s><s p=\"3\">\xe3\x81\x8b\xe3\x82\x93</s><s p=\"2\">)</s></p>"));
        QRectF b;
        draw(r, 0.5, {}, &b);
        QVERIFY(b.height() > 48); // the reading sits above
        QCOMPARE(r.cues().first().text, QString::fromUtf8("\xe6\xbc\xa2"));
        const auto v = TimedText::parse(
            doc("<ws id=\"1\" ju=\"2\" pd=\"2\"/><wp id=\"1\" ap=\"2\" ah=\"95\" av=\"5\"/>", "<p t=\"0\" d=\"1000\" ws=\"1\" wp=\"1\">abcdef</p>"));
        draw(v, 0.5, {}, &b);
        QVERIFY(b.height() > b.width() * 3);
    }
    void options()
    {
        const auto t = TimedText::parse(doc("<pen id=\"1\" fc=\"#FF0000\" bo=\"0\"/>", "<p t=\"0\" d=\"1000\" p=\"1\">Text</p>"));
        CaptionOverrides o;
        o.ink = Qt::green;
        QVERIFY(count(draw(t, 0.5, o), qRgb(0, 255, 0)) > 50);
        o = {};
        o.size = 2;
        QRectF a, b;
        draw(t, 0.5, {}, &a);
        draw(t, 0.5, o, &b);
        QVERIFY(b.height() > a.height() * 1.4);
        o = {};
        o.window = Qt::blue;
        o.windowAlpha = 1;
        QVERIFY(count(draw(t, 0.5, o), qRgb(0, 0, 255)) > 1000);
    }
    /// The animated video the person named: 8Oos6D4_Bjo.
    void animated()
    {
        const QString dir = qEnvironmentVariable("GLASSTUBE_SUBS");
        if (dir.isEmpty())
            QSKIP("set GLASSTUBE_SUBS to a folder with 8Oos6D4_Bjo.*.srv3");
        for (const char *lang : {"en", "en-US", "en-GB"}) {
            QFile f(dir + u"/8Oos6D4_Bjo.%1.srv3"_s.arg(QLatin1String(lang)));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray data = f.readAll();
            QElapsedTimer e;
            e.start();
            const auto t = TimedText::parse(data);
            const auto parsed = e.elapsed();
            QVERIFY(t.styled());
            Captions c;
            c.setTimed(t);
            QVERIFY(c.asYouTube());
            QSet<int> keys;
            for (double s = 0; s < 46; s += 0.1)
                keys.insert(t.key(s));
            QVERIFY(keys.size() >= (qstrcmp(lang, "en-US") ? 225 : 168)); // every frame of the animation is its own picture
            draw(t, 1); // fonts are found once, when the captions load
            qint64 worst = 0;
            int lit = 0;
            for (double s = 0.05; s < 46; s += 0.9) {
                e.restart();
                const QImage i = draw(t, s, {}, nullptr, {1920, 1080});
                worst = qMax(worst, e.elapsed());
                lit += i.pixelColor(960, 540).alpha() > 0;
            }
            // the mean says what playing it costs
            qInfo("%s: read in %lld ms, slowest frame %lld ms, %lld pictures", lang, parsed, worst, qint64(keys.size()));
            QVERIFY(worst < 40);
            if (qEnvironmentVariableIsSet("GLASSTUBE_SHOTS"))
                for (double s : {1.1, 5.1, 12.1, 30.1}) {
                    QImage back(1920, 1080, QImage::Format_RGB32);
                    back.fill(QColor(40, 60, 90));
                    QPainter p(&back);
                    t.paint(&p, QRectF(0, 0, 1920, 1080), 1080, s, {});
                    p.end();
                    back.save(qEnvironmentVariable("GLASSTUBE_SHOTS") + u"/t_%1_%2.png"_s.arg(QLatin1String(lang)).arg(int(s)));
                }
        }
    }
};

QTEST_MAIN(CaptionsTest)
#include "captions_test.moc"

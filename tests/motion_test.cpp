// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// Motion and timed comments, measured.
#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "cards/VideoView.h"
#include "comments/CommentItem.h"
#include "comments/CommentsPanel.h"
#include "media/VideoSurface.h"
#include "player/PlayerOverlay.h"
#include "player/SeekBar.h"
#include "theme/FrameClock.h"
#include "theme/Hero.h"
#include "theme/Motion.h"
#include "theme/Spring.h"
#include "watch/WatchPage.h"
#include "widgets/SmoothScroll.h"
#include "youtube/Engine.h"

#include <QApplication>
#include <QPainter>
#include <QScrollBar>
#include <QSettings>
#include <QTest>
#include <QToolButton>
#include <QWheelEvent>

#include <clocale>
using namespace Qt::StringLiterals;

class MotionTest : public QObject
{
    Q_OBJECT
    MainWindow *w = nullptr;
    QString shots = qEnvironmentVariable("GLASSTUBE_SHOTS");
    void shot(const QString &n)
    {
        if (!shots.isEmpty())
            w->grab().save(shots + u"/m_"_s + n + u".png"_s);
    }
    VideoView *cards()
    {
        for (auto *v : w->page()->currentWidget()->findChildren<VideoView *>())
            if (v->isVisible() && v->model()->rowCount() > 3)
                return v;
        return nullptr;
    }

private Q_SLOTS:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C");
        SmoothScroll::install();
        w = new MainWindow(qEnvironmentVariable("GLASSTUBE_CLIP"), true);
        w->resize(1400, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowActive(w));
    }
    void cleanupTestCase() { delete w; }

    void springs()
    {
        Spring s(0, 260, 26);
        s.target = 1;
        double t = 0, most = 0, last = 0;
        bool jumped = false;
        while (s.step(0.01) && t < 5) {
            t += 0.01;
            most = qMax(most, s.value);
            jumped |= qAbs(s.value - last) > 0.2;
            last = s.value;
            if (t > 0.1 && t < 0.111)
                s.target = 0.5; // changes its mind without a jump
        }
        QVERIFY(t < 2);
        QVERIFY(!jumped);
        QCOMPARE(s.value, 0.5);
        Spring late(0, 700, 34); // one long frame must not make it explode
        late.target = 1;
        late.step(0.5);
        QVERIFY(qAbs(late.value) < 2);
    }
    void scrolling()
    {
        w->page()->goSection(u"Home"_s);
        QTRY_VERIFY(cards());
        auto *v = cards();
        QTRY_VERIFY(v->verticalScrollBar()->maximum() > 600);
        auto *bar = v->verticalScrollBar();
        bar->setValue(0);
        const QPointF at = v->viewport()->rect().center();
        const auto wheel = [&](int d) {
            QWheelEvent e(at, v->viewport()->mapToGlobal(at), {}, {0, d}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(v->viewport(), &e);
        };
        wheel(-120);
        QSet<int> seen;
        QList<int> all;
        for (int i = 0; i < 60; ++i) {
            QTest::qWait(8);
            seen << bar->value();
            all << bar->value();
        }
        QVERIFY2(seen.size() > 8, qPrintable(QString::number(seen.size())));
        for (qsizetype i = 1; i < all.size(); ++i)
            QVERIFY2(all[i] >= all[i - 1] - 1, "moved backwards");
        QVERIFY(bar->value() > 60);
        for (int i = 0; i < 80; ++i)
            wheel(-120);
        QTRY_VERIFY_WITH_TIMEOUT(!FrameClock::self().running(bar), 4000); // and comes to rest at the end
        QCOMPARE(bar->value(), bar->maximum());
        bar->setValue(0);
    }
    void cardsRise()
    {
        auto *v = cards();
        QVERIFY(v);
        QTest::qWait(1200);
        const QModelIndex i = v->model()->index(1, 0);
        const auto over = [v](const QModelIndex &x) { // sent straight to the list: there is no real pointer here
            const QPointF at = v->visualRect(x).center();
            QMouseEvent e(QEvent::MouseMove, at, v->viewport()->mapToGlobal(at), Qt::NoButton, Qt::NoButton, {});
            QCoreApplication::sendEvent(v->viewport(), &e);
        };
        over(i);
        QTRY_VERIFY(v->lift(i) > 0.9);
        shot(u"lift"_s);
        over(v->model()->index(2, 0));
        QTRY_VERIFY(v->lift(i) < 0.05);
        // nothing keeps running once everything is still
        QTRY_VERIFY_WITH_TIMEOUT(!FrameClock::self().running(v), 6000);
    }
    void heroGrows()
    {
        auto *v = cards();
        const QModelIndex i = v->model()->index(0, 0);
        QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, v->visualRect(i).center());
        QTRY_VERIFY(w->watch());
        QTRY_VERIFY(w->findChild<Hero *>());
        QTest::qWait(90);
        shot(u"hero1"_s);
        QTest::qWait(130);
        shot(u"hero2"_s);
        QTRY_VERIFY_WITH_TIMEOUT(w->watch()->surface()->position() > 0.3, 6000);
        QTRY_VERIFY_WITH_TIMEOUT(!w->findChild<Hero *>(), 4000); // and gets out of the way
        shot(u"hero3"_s);
    }
    void timedComments()
    {
        auto *p = w->watch();
        QVERIFY(p);
        auto *c = p->findChild<CommentsPanel *>();
        QVERIFY(c);
        double at = -1;
        CommentItem *said = nullptr;
        const auto items = c->items();
        for (auto *i : items)
            for (double t : i->times())
                if (t > 3 && (at < 0 || t < at)) {
                    at = t;
                    said = i;
                }
        QVERIFY2(said, "no comment with a time");
        QToolButton *timed = nullptr;
        for (auto *b : c->findChildren<QToolButton *>())
            if (b->text() == u"Timed"_s)
                timed = b;
        QVERIFY(timed);
        QVERIFY(!timed->isHidden());
        timed->setChecked(true);
        for (auto *i : items)
            QCOMPARE(!i->isHidden(), !i->times().isEmpty());
        timed->setChecked(false);
        for (auto *i : items)
            QVERIFY(!i->isHidden());
        p->surface()->seek(at);
        QTRY_VERIFY(qAbs(p->surface()->position() - at) < 3);
        const QImage before = p->overlay()->grab().toImage();
        p->overlay()->toggleTimed();
        QTest::qWait(900);
        shot(u"timed"_s);
        p->overlay()->toggleTimed();
    }
    void pacing()
    {
        // While a card lifts and a list glides, how evenly do frames come?
        w->page()->goSection(u"Home"_s);
        QTRY_VERIFY(cards());
        auto *v = cards();
        QTest::qWait(1500);
        QObject owner;
        QList<double> gaps;
        FrameClock::self().run(&owner, [&gaps](double dt) {
            gaps << dt * 1000;
            return gaps.size() < 200;
        });
        const QPointF at = v->viewport()->rect().center();
        for (int k = 0; gaps.size() < 200 && k < 400; ++k) {
            if (k % 12 == 0) {
                QWheelEvent e(at, v->viewport()->mapToGlobal(at), {}, {0, (k / 100) % 2 ? 120 : -120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(v->viewport(), &e);
            }
            QTest::qWait(10);
        }
        std::sort(gaps.begin(), gaps.end());
        qInfo("frame gaps while scrolling: median %.1f ms, 95th %.1f ms, worst %.1f ms", gaps[gaps.size() / 2], gaps[gaps.size() * 95 / 100], gaps.last());
        QVERIFY(gaps[gaps.size() / 2] < 25);
    }
    void noMotion()
    {
        auto g = KSharedConfig::openConfig(u"kdeglobals"_s)->group(u"KDE"_s);
        g.writeEntry("AnimationDurationFactor", 0.0);
        QCOMPARE(FrameClock::speed(), 0.0);
        auto *v = cards();
        v->verticalScrollBar()->setValue(0);
        QTest::qWait(100);
        QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, v->visualRect(v->model()->index(3, 0)).center());
        QTRY_VERIFY(w->watch());
        QTest::qWait(60);
        QVERIFY(!w->findChild<Hero *>());
        g.deleteEntry("AnimationDurationFactor");
    }
};

int main(int argc, char **argv)
{
    VideoSurface::useDesktopGL();
    QApplication app(argc, argv);
    Engine::setSampleMode(true);
    MotionTest t;
    return QTest::qExec(&t, argc, argv);
}
#include "motion_test.moc"

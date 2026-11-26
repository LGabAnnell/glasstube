// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

// The scenes recorded for GlassTube's showcase (the advert, the website). It runs the real app and plays one scene: a pointer moves, cards
// are hovered, buttons pressed. The pointer is not a real one (the hidden KWin has none), so every
// position is written to the log, and encode.py draws the cursor into the video afterwards.
//
//   showcase SCENE        (run by scene.sh, inside a hidden KWin, with the log in SHOWCASE_LOG)

#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "cards/VideoModel.h"
#include "cards/VideoView.h"
#include "comments/CommentsPanel.h"
#include "library/Library.h"
#include "notes/NoteEditor.h"
#include "notes/NotesPanel.h"
#include "player/PlayerOverlay.h"
#include "player/PicturePanel.h"
#include "player/SeekBar.h"
#include "settings/Settings.h"
#include "shorts/ShortsView.h"
#include "transcripts/TranscriptPanel.h"
#include "media/VideoSurface.h"
#include "watch/WatchPage.h"
#include "youtube/Engine.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStyle>
#include <QTabWidget>
#include <QLineEdit>
#include <QScrollBar>
#include <QSlider>
#include <QWheelEvent>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFile>
#include <QMetaMethod>
#include <QTemporaryFile>
#include <QTest>
#include <QTextStream>
#include <QTimer>

#include <clocale>
#include <cstdlib>
#include <cmath>
#include <ctime>

using namespace Qt::StringLiterals;

namespace
{
QFile *logFile = nullptr;

double now()
{
    timespec t {};
    clock_gettime(CLOCK_MONOTONIC, &t); // the same clock as record.py's time.monotonic()
    return double(t.tv_sec) + double(t.tv_nsec) / 1e9;
}

void say(const QString &line)
{
    if (!logFile)
        return;
    logFile->write(u"%1 %2\n"_s.arg(now(), 0, 'f', 4).arg(line).toUtf8());
    logFile->flush();
}
}

/// One scene: the app, a pointer, and the steps.
class Show : public QObject
{
    Q_OBJECT
public:
    explicit Show(MainWindow *w)
        : m_w(w)
    {
    }

    /// Glides the pointer to a point of the window, easing in and out, as a hand would.
    void glide(QPoint to, int ms = 700)
    {
        const QPointF from = m_at;
        const int steps = qMax(1, ms / 16);
        for (int i = 1; i <= steps; ++i) {
            const double t = double(i) / steps, e = t < 0.5 ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3) / 2;
            m_at = from + (QPointF(to) - from) * e;
            QTest::mouseMove(m_w->windowHandle(), m_at.toPoint());
            say(u"cursor %1 %2"_s.arg(m_at.x(), 0, 'f', 1).arg(m_at.y(), 0, 'f', 1));
            QTest::qWait(16);
        }
    }
    /// The pointer to the middle of a widget (or a point of it).
    void glide(QWidget *target, QPoint at = {-1, -1}, int ms = 700)
    {
        const QPoint p = at.x() < 0 ? target->rect().center() : at;
        glide(target->mapTo(m_w, p), ms);
    }
    void click()
    {
        say(u"click %1 %2"_s.arg(m_at.x()).arg(m_at.y()));
        QTest::mouseClick(m_w->windowHandle(), Qt::LeftButton, {}, m_at.toPoint());
    }
    void wait(int ms) { QTest::qWait(ms); }
    /// Waits until `ready` holds, at most `ms`; says so in the log when it did not.
    bool until(const std::function<bool()> &ready, int ms = 20000)
    {
        QElapsedTimer t;
        t.start();
        while (!ready()) {
            if (t.elapsed() > ms) {
                say(u"timeout"_s);
                return false;
            }
            QTest::qWait(40);
        }
        return true;
    }
    /// Turns the wheel where the pointer is: `notches` down (negative: up), one every `gap` ms.
    void wheel(int notches, int gap = 260)
    {
        for (int i = 0; i < qAbs(notches); ++i) {
            QWidget *under = m_w->childAt(m_at.toPoint());
            if (!under)
                return;
            const QPointF local = under->mapFrom(m_w, m_at);
            QWheelEvent e(local, m_w->mapToGlobal(m_at), {}, {0, notches > 0 ? -120 : 120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(under, &e);
            QTest::qWait(gap);
        }
    }
    void key(Qt::Key k, const QString &text = {})
    {
        QWidget *to = QApplication::focusWidget() ? QApplication::focusWidget() : m_w;
        if (text.isEmpty())
            QTest::keyClick(to, k);
        else
            QTest::keyClicks(to, text, Qt::NoModifier, 70); // typed at a person's pace
    }
    /// Clicks a sidebar entry, as a person would.
    void section(const QString &name)
    {
        for (auto *list : m_w->findChildren<QListWidget *>())
            for (int i = 0; i < list->count(); ++i)
                if (list->isVisible() && list->item(i)->data(Qt::UserRole).toString() == name) {
                    glide(list->viewport(), list->visualItemRect(list->item(i)).center() + QPoint(-30, 0), 650);
                    click();
                    return;
                }
        m_w->page()->goSection(name);
    }
    /// The first grid of cards with at least `rows` cards on the current page.
    VideoView *cards(int rows = 4) const
    {
        for (auto *v : m_w->page()->findChildren<VideoView *>())
            if (v->isVisible() && v->model() && v->model()->rowCount() >= rows)
                return v;
        return nullptr;
    }
    QPoint cardPoint(VideoView *v, int row) const
    {
        return v->viewport()->mapTo(m_w, v->visualRect(v->model()->index(row, 0)).center() + QPoint(0, -30));
    }
    WatchPage *watching() const { return m_w->watch(); }
    bool playing() const { return watching() && !watching()->surface()->loading() && watching()->surface()->position() > 0.5; }
    /// Opens a video the way a pasted link does, and waits for it to play.
    void play(const QString &link)
    {
        m_w->openLink(link, false);
        until([this] { return playing(); }, 40000);
    }
    /// Moves the window by (dx, dy) from where scene.sh put it.
    void moveWindow(int dx, int dy)
    {
        const int x = qEnvironmentVariableIntValue("SHOWCASE_X") + dx, y = qEnvironmentVariableIntValue("SHOWCASE_Y") + dy;
        kwin(u"workspace.windowList().forEach(function (w) { if (w.normalWindow && /showcase/i.test(w.resourceClass) && w.width >= 700)"
             " { const f = w.frameGeometry, c = w.clientGeometry; w.frameGeometry = {x: %1 - (c.x - f.x), y: %2 - (c.y - f.y), width: f.width, height: f.height}; } });"_s.arg(x).arg(y));
    }
    void mark(const QString &name) { say(u"mark "_s + name); }
    /// Runs a KWin script: placing and moving windows is KWin's to do.
    static void kwin(const QString &js)
    {
        QTemporaryFile f(u"/tmp/showcase-XXXXXX.js"_s);
        f.setAutoRemove(false);
        if (!f.open())
            return;
        f.write(js.toUtf8());
        f.close();
        QDBusInterface scripting(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s);
        const QDBusReply<int> id = scripting.call(u"loadScript"_s, f.fileName(), f.fileName());
        if (!id.isValid())
            return;
        scripting.call(u"start"_s);
    }

    MainWindow *m_w;
    QPointF m_at {700, 500};
};

static SeekBar *watchingBar(MainWindow *w)
{
    return w->watch() ? w->watch()->findChild<SeekBar *>() : nullptr;
}

/// Each scene, by name. They only look: nothing is liked, subscribed to, posted or kept in the account's history.
static void runScene(Show &s, const QString &scene)
{
    MainWindow *w = s.m_w;
    if (scene == "hover"_L1) {
        s.glide({300, 300});
        s.glide({900, 400}, 1200);
        s.glide({600, 600}, 900);
        s.click();
        s.wait(1500);
    } else if (scene == "home"_L1) { // the cards: they rise toward the pointer, play quietly when it rests
        QList<VideoView *> rows;
        s.until([&] {
            rows.clear();
            for (auto *v : w->page()->findChildren<VideoView *>())
                if (v->isVisible() && v->model() && v->model()->rowCount() >= 4)
                    rows << v;
            return rows.size() >= 2;
        });
        if (rows.size() < 2)
            return;
        s.wait(1500);
        s.glide({760, 160}, 600);
        VideoView *second = rows[1];
        for (int col : {0, 1, 2}) {
            s.glide(s.cardPoint(second, col), 900);
            s.wait(col == 1 ? 3600 : 700); // resting: a silent preview
        }
        s.glide(s.cardPoint(rows[0], 3), 900);
        s.wait(800);
        // over a heading, where the wheel scrolls the page rather than a shelf
        s.glide(second->mapTo(w, QPoint(second->width() / 2, -14)), 700);
        s.wheel(5, 320);
        s.wait(1000);
        s.wheel(-5, 260);
        s.wait(900);
    } else if (scene == "glass"_L1) { // the window over the desktop: blurred, tinted, as see-through as chosen
        s.glide({760, 22}, 700); // the empty part of the tab bar, where a window is dragged
        s.wait(300);
        const QPoint path[] = {{-150, -50}, {170, -45}, {190, 95}, {-140, 90}, {0, 0}}; // across the bright and dark parts
        const double scale = qEnvironmentVariable("SHOWCASE_SCALE", u"1"_s).toDouble(); // KWin moves in screen pixels, the log is in the app's
        QPoint at {0, 0};
        for (const QPoint step : path) {
            const QPoint to = (QPointF(step) * scale).toPoint();
            const int steps = 48;
            const QPoint from = at;
            for (int i = 1; i <= steps; ++i) {
                const double t = double(i) / steps, e = t < 0.5 ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2) / 2;
                at = from + QPointF(to - from).toPoint() * e;
                s.moveWindow(at.x(), at.y());
                say(u"cursor %1 %2"_s.arg(760 + at.x() / scale).arg(22 + at.y() / scale)); // the pointer holds the window
                QTest::qWait(16);
            }
        }
        s.wait(500);
        for (int pct : {75, 45, 15, 0, 30, 65, 100}) { // the glass slider in the menu, back to full glass
            w->setGlassAmount(pct);
            s.wait(330);
        }
        s.wait(600);
    } else if (scene == "player"_L1) { // Big Buck Bunny (Blender Foundation, CC BY 3.0)
        s.play(u"https://youtu.be/aqz-KE-bpKQ?t=64"_s);
        s.wait(1500);
        auto *bar = watchingBar(w);
        if (!bar)
            return;
        s.glide(w->watch()->surface(), {}, 800);
        s.wait(900);
        const QPoint a = bar->mapTo(w, QPoint(int(bar->width() * 0.08), bar->height() / 2));
        s.glide(a, 800);
        s.glide(a + QPoint(int(bar->width() * 0.78), 0), 3600); // the preview pictures and the replayed parts
        s.wait(500);
        s.glide(w->watch()->surface(), {}, 700);
        s.key(Qt::Key_T); // theater
        s.wait(2200);
        s.key(Qt::Key_T);
        s.wait(1500);
    } else if (scene == "sponsor"_L1) { // a sponsor part skipped by itself; the parts on the bar; votes from Return YouTube Dislike
        s.play(u"https://youtu.be/cm94WV0ReKg?t=50"_s);
        auto *bar = watchingBar(w);
        if (!bar)
            return;
        s.until([&] { return !bar->segments().isEmpty(); }, 15000);
        s.glide(bar, QPoint(int(bar->xOf(66)), bar->height() / 2), 900);
        s.wait(700);
        s.glide(w->watch()->surface(), QPoint(w->watch()->surface()->width() / 2, w->watch()->surface()->height() / 3), 600);
        s.until([&] { return w->watch()->surface()->position() > 78; }, 20000);
        s.wait(2200);
        if (auto *d = w->watch()->dislikeButton())
            s.glide(d, {}, 900);
        s.wait(1800);
        s.glide(w->watch()->surface(), {}, 700);
        s.key(Qt::Key_Semicolon); // marking a part, to send to SponsorBlock (not sent here)
        s.wait(1400);
        s.key(Qt::Key_Semicolon);
        s.wait(2000);
        s.key(Qt::Key_Escape);
        s.wait(600);
    } else if (scene == "comments"_L1) {
        s.play(u"https://youtu.be/cm94WV0ReKg?t=120"_s);
        auto *p = w->watch();
        s.glide(p->commentsButton(), {}, 900);
        s.click();
        s.until([&] { return p->comments()->loaded() > 5; });
        s.wait(1200);
        s.glide(p->comments(), {}, 700);
        s.wheel(3, 380);
        s.wait(500);
        p->comments()->setSort(CommentsPanel::Newest);
        s.wait(1500);
        s.glide(p->comments()->searchField(), {}, 700);
        s.click();
        s.key(Qt::Key_unknown, u"camera"_s);
        s.wait(2200);
    } else if (scene == "notes"_L1) { // three notes at three moments, each tagged and coloured; then all notes on one page
        s.play(u"https://youtu.be/aqz-KE-bpKQ?t=24"_s);
        auto *p = w->watch();
        const struct
        {
            double at;
            const char *text, *tags;
            int color;
        } notes[] = {{28, "He wakes up and stretches. Lovely light here.", "opening", 4},
                     {100, "The three bullies first show up.", "characters", 0},
                     {200, "Best gag in the film", "favourite", 2}};
        for (const auto &n : notes) {
            p->seekTo(n.at);
            s.wait(900);
            Settings::Notes::lastColor.set(n.color);
            s.glide(p->surface(), {}, 500);
            s.key(Qt::Key_N);
            s.wait(500);
            auto *ed = p->notes()->editor();
            ed->edit()->setFocus();
            s.key(Qt::Key_unknown, QString::fromUtf8(n.text));
            s.glide(ed->tagsEdit(), {}, 450);
            s.click();
            s.key(Qt::Key_unknown, QString::fromLatin1(n.tags));
            for (auto *b : ed->findChildren<QAbstractButton *>())
                if (b->isVisible() && b->text() == QObject::tr("Save")) {
                    s.glide(b, {}, 450);
                    s.click();
                    break;
                }
            s.wait(700);
        }
        if (auto *bar = watchingBar(w)) { // the notes on the bar
            s.glide(p->surface(), {}, 500);
            s.glide(bar, QPoint(int(bar->xOf(90)), bar->height() / 2), 700);
            s.glide(bar, QPoint(int(bar->xOf(205)), bar->height() / 2), 1500);
            s.wait(900);
        }
        s.section(u"Notes"_s);
        s.wait(1500);
        s.glide({760, 300}, 900); // over the notes, all of them on one page
        s.wait(2200);
    } else if (scene == "transcript"_L1) {
        s.play(u"https://youtu.be/cm94WV0ReKg?t=200"_s);
        auto *p = w->watch();
        p->panel()->setCurrentWidget(p->transcript());
        p->setPanelShown(true);
        s.until([&] { return !p->transcript()->cues().isEmpty(); });
        s.wait(1200);
        s.glide(p->transcript()->filter(), {}, 800);
        s.click();
        s.key(Qt::Key_unknown, u"battery"_s);
        s.wait(1500);
        if (p->transcript()->list()->count() > 1) {
            auto *l = p->transcript()->list();
            s.glide(l->viewport(), l->visualItemRect(l->item(1)).center(), 800);
            s.click();
        }
        s.wait(2000);
    } else if (scene == "picture"_L1) { // zoom, move and colours; a screenshot
        s.play(u"https://youtu.be/aqz-KE-bpKQ?t=150"_s);
        s.glide(w->watch()->surface(), {}, 700);
        s.key(Qt::Key_Z);
        s.wait(800);
        auto *panel = w->watch()->overlay()->picturePanel();
        for (const char *name : {"zoom", "contrast", "saturation"}) {
            QSlider *sl = panel ? panel->slider(QString::fromLatin1(name)) : nullptr;
            if (!sl)
                continue;
            s.glide(sl, {}, 700);
            const int from = sl->value(), to = name == QByteArrayLiteral("zoom") ? sl->maximum() * 2 / 3 : sl->maximum() * 3 / 4;
            for (int i = 1; i <= 30; ++i) {
                sl->setValue(from + (to - from) * i / 30);
                const QPoint at = sl->mapTo(w, QPoint(QStyle::sliderPositionFromValue(sl->minimum(), sl->maximum(), sl->value(), sl->width()), sl->height() / 2));
                s.glide(at, 30);
            }
            s.wait(700);
        }
        s.glide(w->watch()->surface(), {}, 600);
        s.key(Qt::Key_S); // a screenshot, then the same moment in the best quality there is
        s.wait(3000);
    } else if (scene == "shorts"_L1) {
        s.section(u"Shorts"_s);
        ShortsView *sv = nullptr;
        s.until([&] { return (sv = w->page()->findChild<ShortsView *>()) && sv->current() && sv->current()->ready(); }, 30000);
        if (!sv)
            return;
        s.wait(2500);
        s.glide(sv->current(), {}, 800);
        s.wheel(1);
        s.wait(2500);
        s.wheel(1);
        s.wait(2500);
        auto *g = sv->grid();
        if (g && g->isVisible()) {
            const int row = qMin(sv->at() + 4, g->model()->rowCount() - 1);
            g->scrollTo(g->model()->index(row, 0));
            s.glide(g->viewport(), g->visualRect(g->model()->index(row, 0)).center(), 1000);
            s.wait(400);
            s.click();
            s.wait(3000);
        }
    } else if (scene == "pip"_L1) { // leaving a playing video: it floats
        s.play(u"https://youtu.be/aqz-KE-bpKQ?t=300"_s);
        s.wait(1500);
        s.section(u"Home"_s);
        s.wait(2500);
        if (VideoView *v = s.cards(4)) {
            s.glide(s.cardPoint(v, 1), 900);
            s.wait(1500);
        }
    } else if (scene == "downloads"_L1) { // the options, then the download running on its page (into a private folder)
        s.play(u"https://youtu.be/aqz-KE-bpKQ?t=30"_s);
        s.wait(1200);
        QAbstractButton *dl = nullptr;
        for (auto *b : w->watch()->findChildren<QAbstractButton *>())
            if (b->isVisible() && b->toolTip() == QObject::tr("Download…"))
                dl = b;
        if (!dl)
            return;
        s.glide(dl, {}, 900);
        QTimer::singleShot(4200, [] { // the dialog is modal: it is accepted from here, as its Download button would
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                d->accept();
        });
        s.click();
        s.wait(1500); // the dialog closing
        s.section(u"Downloads"_s);
        if (!w->page()->currentWidget() || !w->windowTitle().contains(QObject::tr("Downloads")))
            w->page()->goSection(u"Downloads"_s);
        s.wait(6000);
    } else if (scene == "still"_L1) { // a still of a section, for the screens gallery
        const QString what = qEnvironmentVariable("SHOWCASE_SECTION", u"Home"_s);
        if (what.startsWith("http"_L1))
            s.play(what);
        else
            w->page()->goSection(what);
        s.wait(qEnvironmentVariableIntValue("SHOWCASE_STILL_WAIT") ?: 6000);
    }
}

/// Tooltips would cover what a scene shows.
class NoTooltips : public QObject
{
public:
    bool eventFilter(QObject *, QEvent *e) override { return e->type() == QEvent::ToolTip; }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    NoTooltips quiet;
    app.installEventFilter(&quiet);
    std::setlocale(LC_NUMERIC, "C");
    const QString scene = app.arguments().value(1);
    QFile log(qEnvironmentVariable("SHOWCASE_LOG", u"/dev/stdout"_s));
    log.open(QIODevice::WriteOnly | QIODevice::Append);
    logFile = &log;
    if (scene == "signin"_L1) { // signs the showcase profile in (signin.sh): no window, only the code to type
        QTextStream out(stdout);
        auto &e = Engine::self();
        QObject::connect(&e, &Engine::signInCode, [&](const QString &code, const QString &url) {
            out << "\n  Open " << url << " in the browser signed in to the showcase account,\n  enter " << code
                << " and allow access.\n\n" << Qt::flush;
        });
        QObject::connect(&e, &Engine::signInFailed, [&](const QString &error) {
            out << "Sign-in failed: " << error << "\n" << Qt::flush;
            std::_Exit(1);
        });
        QObject::connect(&e, &Engine::signInDone, [&] {
            out << (e.signedIn() ? "Signed in as " + e.current().name + ".\n" : u"The code expired or access was not allowed.\n"_s)
                << Qt::flush;
            std::_Exit(e.signedIn() ? 0 : 1);
        });
        QTimer::singleShot(0, [&] {
            QTest::qWait(0);
            while (!e.known())
                QTest::qWait(100);
            if (e.signedIn())
                out << "Already signed in as " << e.current().name << "; signing in adds another account.\n" << Qt::flush;
            e.startSignIn();
        });
        QTimer::singleShot(15 * 60 * 1000, [&] {
            out << "Gave up after 15 minutes.\n" << Qt::flush;
            std::_Exit(1);
        });
        return app.exec();
    }
    if (qEnvironmentVariableIsSet("SHOWCASE_SAMPLE"))
        Engine::setSampleMode(true);
    Library::self().setHistoryPaused(true); // nothing watched here goes to the account's history
    Settings::Downloads::folder.set(qEnvironmentVariable("XDG_CACHE_HOME") + u"/downloads"_s); // and nothing lands in your folders
    Settings::Look::restoreTabs.set(false);
    Settings::Home::somethingDifferent.set(false); // its picks from outside the account's interests are often news
    Settings::Look::glass.set(100); // all the way: the desktop shows through the most
    if (scene != "pip"_L1) // leaving a video pauses it: no floating window in the other scenes
        Settings::Player::whenLeft.set(u"pause"_s);
    auto *w = new MainWindow(QString(), true);
    w->resize(qEnvironmentVariableIntValue("SHOWCASE_W") ?: 1400, qEnvironmentVariableIntValue("SHOWCASE_H") ?: 860);
    w->show();
    Show show(w);
    QTimer::singleShot(0, &app, [&] {
        QTest::qWaitForWindowExposed(w);
        if (Engine::live())
            show.until([] { return Engine::self().known(); }, 20000);
        show.wait(qEnvironmentVariableIntValue("SHOWCASE_SETTLE") ?: 2500);
        show.mark(u"begin"_s);
        runScene(show, scene);
        show.mark(u"end"_s);
        log.flush();
        std::_Exit(0); // a scene needs no tidy shutdown, and a floating player can hold one up
    });
    return app.exec();
}

#include "showcase.moc"

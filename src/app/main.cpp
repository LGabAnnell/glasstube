// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "desktop/Files.h"
#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "desktop/Desktop.h"
#include "library/Library.h"
#include "media/VideoSurface.h"
#include "notifications/Notifier.h"
#include "player/PlayerOverlay.h"
#include "player/SeekBar.h"
#include "sample/Sample.h"
#include "settings/Settings.h"
#include "watch/WatchPage.h"
#include "widgets/SmoothScroll.h"
#include "youtube/Engine.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QIcon>
#include <QMouseEvent>
#include <QTabWidget>
#include <QTimer>

#include <clocale>
using namespace Qt::StringLiterals;

namespace
{
/// What can be given on the command line. Most of it is for tests and for looking at one screen.
struct Options
{
    QCommandLineOption clip {u"clip"_s, u"Video file every sample video plays."_s, u"file"_s};
    QCommandLineOption solid {u"no-glass"_s, u"Solid window."_s};
    QCommandLineOption size {u"size"_s, u"Window size."_s, u"WxH"_s};
    QCommandLineOption amount {u"glass"_s, u"Glass amount, 0-100."_s, u"percent"_s};
    QCommandLineOption screen {u"screen"_s, u"Start on: a section, or: watch, controls, pip, theater, fullscreen, tabs (for tests)."_s, u"name"_s};
    QCommandLineOption panel {u"panel"_s, u"Side panel tab index."_s, u"n"_s};
    QCommandLineOption sample {u"sample"_s, u"Made-up content, no network."_s};
    QCommandLineOption background {u"background"_s, u"Only notify about new videos; no window."_s};
    QCommandLineOption another {u"new-window"_s, u"Another window, even if GlassTube is running."_s};
};

void describeApplication()
{
    QApplication::setApplicationName(u"glasstube"_s);
    QApplication::setApplicationDisplayName(u"GlassTube"_s);
    QGuiApplication::setDesktopFileName(Files::appId());
    QApplication::setWindowIcon(QIcon::fromTheme(Files::appId(), QIcon::fromTheme(u"multimedia-video-player"_s, QIcon::fromTheme(u"video-x-generic"_s))));
}

/// The notification service: no window, only looking for news now and then.
int runNotifier()
{
    QApplication::setQuitOnLastWindowClosed(false);
    if (!Notifier::enabled())
        return 0;
    Notifier::self().startInBackground();
    return QApplication::exec();
}

/// For looking at the player's controls in screenshots: playing, captions on, the pointer over the seek bar.
void showControls(MainWindow &w)
{
    auto *o = w.watch()->overlay();
    w.watch()->surface()->setSubtitles(true);
    w.watch()->surface()->seek(60);
    o->togglePlay();
    auto *bar = o->findChild<SeekBar *>();
    const QPointF at(bar->width() * 0.62, bar->height() / 2.0);
    QMouseEvent move(QEvent::MouseMove, at, bar->mapToGlobal(at), Qt::NoButton, Qt::NoButton, {});
    QCoreApplication::sendEvent(bar, &move);
}

/// --screen: a section by name, or one of the player's states with a sample video.
void openStartScreen(MainWindow &w, const QString &screen, int panelTab)
{
    static const QStringList modes {u"watch"_s, u"controls"_s, u"pip"_s, u"theater"_s, u"fullscreen"_s, u"tabs"_s};
    if (!modes.contains(screen)) {
        w.page()->goSection(screen);
        return;
    }
    const auto videos = Sample::section(u"Home"_s);
    if (screen == "tabs"_L1)
        for (int i = 1; i < 5; ++i)
            w.openVideo(videos[i], true, false);
    w.openVideo(videos[0], false);
    if (panelTab >= 0)
        w.watch()->panel()->setCurrentIndex(panelTab);
    if (screen == "theater"_L1 && !w.watch()->theater())
        w.toggleTheater();
    if (screen == "controls"_L1)
        QTimer::singleShot(1500, &w, [&w] { showControls(w); });
    if (screen == "pip"_L1)
        QTimer::singleShot(1500, &w, &MainWindow::togglePip);
    if (screen == "fullscreen"_L1)
        QTimer::singleShot(600, &w, &MainWindow::toggleFullscreen);
}
}

int main(int argc, char **argv)
{
    VideoSurface::useDesktopGL();
    QApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // required by libmpv
    describeApplication();
    Files::usePackagedTools();
    const Options o;
    QCommandLineParser args;
    args.addHelpOption();
    args.addOptions({o.background, o.another, o.sample, o.clip, o.solid, o.size, o.amount, o.screen, o.panel});
    args.addPositionalArgument(u"link"_s, u"YouTube link to open."_s);
    args.process(app);

    if (args.isSet(o.sample))
        Engine::setSampleMode(true);
    if (args.isSet(o.background))
        return runNotifier();
    if (!args.isSet(o.sample) && !args.isSet(o.another) && Desktop::handOver(args.positionalArguments()))
        return 0; // the window that is open shows it
    SmoothScroll::install();
    const QString clip = args.value(o.clip).isEmpty() ? QApplication::applicationDirPath() + u"/../sample.mp4"_s : args.value(o.clip);
    MainWindow w(clip, !args.isSet(o.solid));
    if (const auto wh = args.value(o.size).split('x'_L1); wh.size() == 2)
        w.resize(wh[0].toInt(), wh[1].toInt());
    if (args.isSet(o.amount))
        w.setGlassAmount(args.value(o.amount).toInt());
    w.show();
    if (Engine::live()) {
        Desktop::claim(&w);
        Desktop::mpris(&w);
        Notifier::self().startInApp();
        if (Settings::Look::restoreTabs.get() && !args.isSet(o.screen))
            w.restore(Library::self().session());
    }
    for (const QString &link : args.positionalArguments())
        w.openLink(link, false);
    if (args.isSet(o.screen))
        openStartScreen(w, args.value(o.screen), args.isSet(o.panel) ? args.value(o.panel).toInt() : -1);
    return QApplication::exec();
}

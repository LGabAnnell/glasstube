// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "app/MainWindow.h"
#include "app/TabPage.h"
#include "desktop/Desktop.h"
#include "library/Library.h"
#include "media/VideoSurface.h"
#include "notifications/Notifier.h"
#include "player/PlayerOverlay.h"
#include "player/SeekBar.h"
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

int main(int argc, char **argv)
{
    VideoSurface::useDesktopGL();
    QApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // required by libmpv
    QApplication::setApplicationName(u"glasstube"_s);
    QApplication::setApplicationDisplayName(u"GlassTube"_s);
    QGuiApplication::setDesktopFileName(u"glasstube"_s);
    QApplication::setWindowIcon(QIcon::fromTheme(u"multimedia-video-player"_s, QIcon::fromTheme(u"video-x-generic"_s)));

    QCommandLineParser args;
    args.addHelpOption();
    const QCommandLineOption clip(u"clip"_s, u"Video file every sample video plays."_s, u"file"_s);
    const QCommandLineOption solid(u"no-glass"_s, u"Solid window."_s);
    const QCommandLineOption size(u"size"_s, u"Window size."_s, u"WxH"_s);
    const QCommandLineOption amount(u"glass"_s, u"Glass amount, 0-100."_s, u"percent"_s);
    const QCommandLineOption screen(u"screen"_s, u"Start on: a section, or: watch, controls, pip, theater, fullscreen, tabs (for tests)."_s, u"name"_s);
    const QCommandLineOption panel(u"panel"_s, u"Side panel tab index."_s, u"n"_s);
    const QCommandLineOption sample(u"sample"_s, u"Made-up content, no network."_s);
    const QCommandLineOption background(u"background"_s, u"Only notify about new videos; no window."_s);
    const QCommandLineOption another(u"new-window"_s, u"Another window, even if GlassTube is running."_s);
    args.addOptions({background, another, sample, clip, solid, size, amount, screen, panel});
    args.addPositionalArgument(u"link"_s, u"YouTube link to open."_s);
    args.process(app);

    if (args.isSet(sample))
        Engine::setSampleMode(true);
    if (args.isSet(background)) { // the service
        QApplication::setQuitOnLastWindowClosed(false);
        if (!Notifier::enabled())
            return 0;
        Notifier::self().startInBackground();
        return QApplication::exec();
    }
    if (!args.isSet(sample) && !args.isSet(another) && Desktop::handOver(args.positionalArguments()))
        return 0; // the window that is open shows it
    SmoothScroll::install();
    QString file = args.value(clip);
    if (file.isEmpty())
        file = QApplication::applicationDirPath() + u"/../sample.mp4"_s;
    MainWindow w(file, !args.isSet(solid));
    if (const auto wh = args.value(size).split('x'_L1); wh.size() == 2)
        w.resize(wh[0].toInt(), wh[1].toInt());
    if (args.isSet(amount))
        w.setGlassAmount(args.value(amount).toInt());
    w.show();
    if (Engine::live()) {
        Desktop::claim(&w);
        Desktop::mpris(&w);
        Notifier::self().startInApp();
        if (appSettings().value("look/restore", true).toBool() && !args.isSet(screen))
            w.restore(Library::self().session());
    }

    const QString s = args.value(screen);
    for (const QString &link : args.positionalArguments())
        w.openLink(link, false);
    static const QStringList modes {u"watch"_s, u"controls"_s, u"pip"_s, u"theater"_s, u"fullscreen"_s, u"tabs"_s};
    if (!s.isEmpty() && !modes.contains(s)) {
        w.page()->goSection(s);
    } else if (!s.isEmpty()) {
        const auto videos = Sample::section(u"Home"_s);
        if (s == "tabs"_L1)
            for (int i = 1; i < 5; ++i)
                w.openVideo(videos[i], true, false);
        w.openVideo(videos[0], false);
        if (args.isSet(panel))
            w.watch()->panel()->setCurrentIndex(args.value(panel).toInt());
        if (s == "theater"_L1 && !w.watch()->theater())
            w.toggleTheater();
        if (s == "controls"_L1)
            QTimer::singleShot(1500, &w, [&w] {
                auto *o = w.watch()->overlay();
                w.watch()->surface()->setSubtitles(true);
                w.watch()->surface()->seek(60);
                o->togglePlay();
                auto *bar = o->findChild<SeekBar *>();
                const QPointF at(bar->width() * 0.62, bar->height() / 2.0);
                QMouseEvent move(QEvent::MouseMove, at, bar->mapToGlobal(at), Qt::NoButton, Qt::NoButton, {});
                QCoreApplication::sendEvent(bar, &move);
            });
        if (s == "pip"_L1)
            QTimer::singleShot(1500, &w, &MainWindow::togglePip);
        if (s == "fullscreen"_L1)
            QTimer::singleShot(600, &w, &MainWindow::toggleFullscreen);
    }
    return QApplication::exec();
}

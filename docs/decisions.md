# Decisions

Choices that are not obvious from the code, and why they were made. Each says what would make it worth
choosing again.

## Qt Widgets, not QML

The application should look exactly like the rest of a KDE desktop, under any Qt style, including Kvantum's
translucent themes, which draw widgets but not Qt Quick controls. Widgets also start faster and use less
memory. The cost is that animation is done by hand (`theme/Spring`, `theme/FrameClock`).
*Worth revisiting* if Kvantum or Breeze gain full Qt Quick styling.

## No style sheets, no colors of our own

Style sheets turn off parts of the Qt style and break Kvantum's theming of the widgets they touch, and
fixed colors look wrong in someone's color scheme. Everything uses the palette. Over video, where the
background is a picture, text is white on a dark shade in every theme.

## SmartTube's engine on a Java VM

Writing our own client for YouTube's private endpoints means following every change YouTube makes. SmartTube
already does that, for millions of users, under the MIT licence. Running its code unchanged, with
stand-ins for Android, keeps updates to a submodule bump. It costs a Java VM (its heap is capped at 384 MB;
it is stopped while resting) and a build that needs `android.jar`. See [engine.md](engine.md).

## yt-dlp as a library in a Python worker

Asking the `yt-dlp` program for a video's streams takes several seconds, much of it starting Python and
loading yt-dlp. `youtube/resolver_worker.py` loads it once and answers lookups over a pipe, in about a
second, and lookups are made ahead for what is likely to be played next.

## Hover panels inside the window, not menus

The small panel that opens when the pointer rests on a card's arrow (transcript, comments, download) is a
widget inside the window (`cards/CardDrop`), not a `QMenu`. Wayland only lets a popup open in answer to a
click or a key; opened on hover it is refused. Everything opened by a click is a real `QMenu`.

## Screenshots drawn again, off screen

mpv's own screenshot command cannot read frames that the graphics card decoded (mpv 0.41 with NVDEC).
`VideoSurface::screenshot` draws the current frame once more into an off-screen buffer at the video's own
size, without zoom or colors. When a sharper stream exists, ffmpeg then fetches the same moment from it and
the file is replaced.

## One picture in picture

There used to be two: a floating window, and a small player inside the window that snapped to corners. Two
ways to do one thing confused more than they helped, and the floating window is the better one: it stays
above other windows. Leaving a playing video now opens it (or keeps only the sound, or pauses, as set).

## Pictures decoded away from the main thread

Pages of cards showed their pictures late, a row at a time. `media/Thumbnails` now fetches what is missing
on screen first, sharper versions after, and what is just off screen when nothing else is wanted; decoding
and scaling happen on a thread pool. On a slow line a page looks finished about twice as soon.

## Tests in a KWin of their own

The tests open many windows. Running them in `kwin_wayland --virtual` inside a private D-Bus session keeps
them off the screen, lets them run while you work, and makes window behavior (activation, picture in
picture, full screen) real, which the `offscreen` platform cannot do.

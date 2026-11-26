# GlassTube

A desktop YouTube client for KDE Plasma, written in C++ with Qt Widgets. It plays with mpv, looks like
the rest of your desktop (including Kvantum's translucent themes), and gets YouTube's data through
SmartTube's engine instead of a web page.

GlassTube is an independent project. It is not made by, or affiliated with, YouTube, Google, SmartTube
or NewTube.

## What it does

- Home, Subscriptions, Shorts, Explore, channels, playlists, search and notifications, signed in or not.
- Tabs that keep playing like a browser's, theater mode, full screen and picture in picture.
- Captions drawn the way youtube.com draws them, transcripts you can search, keep, group and export.
- Comments with threads, search and sorting; saving whole comment sections.
- SponsorBlock: skipping, and marking parts and voting yourself.
- Timed, tagged and colored notes on videos, all of them on one page.
- Downloads through yt-dlp in many formats, screenshots in the best quality there is, zoom and color
  controls, the "most replayed" line, and Return YouTube Dislike counts.

## Getting started

On Kubuntu or KDE neon:

```sh
sudo apt install cmake ninja-build g++ qt6-base-dev libkf6windowsystem-dev \
    libkf6config-dev libmpv-dev yt-dlp ffmpeg openjdk-17-jdk
git clone --recurse-submodules <this repository> glasstube && cd glasstube
cmake -B build -G Ninja && cmake --build build
engine/build.sh          # the YouTube engine; see docs/building.md for what it needs
build/bin/glasstube
```

Without the engine, `build/bin/glasstube --sample` shows made-up content, which is all you need to work
on the interface.

## Documentation

- [Building](docs/building.md): every dependency, the engine, and running from the build folder.
- [Architecture](docs/architecture.md): how the parts fit together, and where to find what.
- [The engine](docs/engine.md): the Kotlin helper that talks to YouTube.
- [Testing](docs/testing.md): running the tests without windows appearing on your screen.
- [Settings and files](docs/settings.md): what GlassTube keeps, and where.
- [Decisions](docs/decisions.md): why some things are done the way they are.
- [Contributing](CONTRIBUTING.md): how the code is written, and how to send changes.

## Licence

GlassTube's own code is under the [MIT licence](LICENSE). It links against libmpv, which is GPL in most
Linux distributions, so a binary you build and share is covered by the GPL as a whole. See
[NOTICE.md](NOTICE.md) for the third-party parts and their licences.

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

## Installing

Packages are on the [releases page](https://github.com/musabalbahry/glasstube/releases).

- **Flatpak** (any distribution):
  ```sh
  flatpak install --user GlassTube-0.1.flatpak
  flatpak install --user flathub org.kde.KStyle.Kvantum//6.10   # only if you use a Kvantum theme
  ```
- **Debian package**, for Kubuntu, KDE neon and Ubuntu 26.04 or newer (it needs Qt 6.10):
  ```sh
  sudo apt install ./glasstube_0.1_amd64.deb
  ```
- **AppImage**, for distributions with glibc 2.43 or newer (for example Ubuntu 26.04, Fedora 44, Arch). It
  needs `python3` on the system:
  ```sh
  chmod +x GlassTube-0.1-x86_64.AppImage && ./GlassTube-0.1-x86_64.AppImage
  ```

Each package carries its own yt-dlp and [Deno](https://deno.com) (which yt-dlp uses to answer YouTube's
challenges) and the YouTube engine. How they are built: [packaging/README.md](packaging/README.md).

## Building from source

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

How it works:

- [Architecture](docs/architecture.md): how the parts fit together, and where to find what.
- [What it talks to](docs/network.md): every connection, what is sent, and when.
- [Playback](docs/playback.md): yt-dlp's worker, choosing streams, the media cache, mpv.
- [The engine](docs/engine.md): the Kotlin helper that talks to YouTube.
- [Glass, theme and motion](docs/rendering.md): KWin blur, following the Qt style, sizes, springs.
- [Windows, tabs and pages](docs/interface.md): the window, tabs, pages, cards, the watch page, Shorts.
- [Transcripts](docs/transcripts.md), [Comments](docs/comments.md), [Notes](docs/notes.md),
  [Downloads](docs/downloads.md), [SponsorBlock and dislikes](docs/sponsorblock.md).

Data and the desktop:

- [Settings and files](docs/settings.md): what GlassTube keeps, and where.
- [File formats](docs/formats.md): what is inside each of those files.
- [Command line](docs/command-line.md): options, links, environment variables.
- [MPRIS, notifications, one instance](docs/desktop.md): D-Bus, media keys, the systemd user service.

Working on it:

- [Building](docs/building.md): every dependency, the engine, and running from the build folder.
- [Testing](docs/testing.md): running the tests without windows appearing on your screen.
- [Speed measurements](docs/speed.md): how the comparison with youtube.com was measured.
- [Contributing](CONTRIBUTING.md): how the code is written, and how to send changes.

The same documentation, with a generated list of every setting and keyboard shortcut, is the website in `site/`
(`cd site && npm install && npm run build`).

## Licence

GlassTube's own code is under the [MIT licence](LICENSE). It links against libmpv, which is GPL in most
Linux distributions, so a binary you build and share is covered by the GPL as a whole. See
[NOTICE.md](NOTICE.md) for the third-party parts and their licences.

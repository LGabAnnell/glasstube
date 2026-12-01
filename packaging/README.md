# Packaging

Three packages, each built by one script from a checkout with the engine already built (`engine/build.sh`).
They all go to `packaging/out/`.

| Package | Script | Built on | Runs on |
|---|---|---|---|
| Flatpak bundle | `packaging/flatpak/build.sh` | KDE runtime 6.10 | any distribution with Flatpak |
| Debian package | `packaging/deb/build.sh` | the system's Qt and KDE Frameworks | the same distribution (Qt 6.10) |
| AppImage | `packaging/appimage/build.sh` | Ubuntu 22.04, in a container | glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 35 and later) |

What each one carries besides GlassTube itself:

- **yt-dlp**, the official release (it includes the scripts that answer YouTube's challenges), and **Deno**,
  which runs those scripts. They live in `share/glasstube/bin`, which GlassTube puts first on `PATH` when it
  runs from a package (`Files::usePackagedTools`). Versions and checksums are at the top of each script and in
  the Flatpak manifest; update all three together.
- **The engine**: `engine/build/dist` with `run.sh`, in `share/glasstube/engine`. Its Android classes come from
  `zz-android-stubs.jar` (see `engine/tools/StubGen.java`); Google's `android.jar` is never installed.
- **Java**: the Flatpak copies OpenJDK 17 from the SDK extension, the AppImage a `jlink` runtime with only the
  modules the engine uses, and the Debian package depends on the system's.
- **mpv**: built from source in the Flatpak (following Flathub's `org.kde.haruna`) and in the AppImage (same
  versions, with FFmpeg trimmed to what playback needs, sound through PulseAudio or ALSA), the system's in the
  Debian package.
- **Python** (AppImage only): a standalone 3.12 is inside, so the system needs no Python of its own (yt-dlp needs 3.10+).

The app ID is `io.github.musabalbahry.GlassTube` (`-DGLASSTUBE_APP_ID`); a development build keeps `glasstube`.

## The AppImage's workshop

`packaging/appimage/build.sh` needs Docker or Podman. It builds a small Ubuntu 22.04 image with the compilers
(`Dockerfile`), then `deps.sh` inside it builds Qt (official binaries), the KDE Frameworks GlassTube and Breeze
need, Kvantum, Breeze, and the mpv stack into `build-pkg/appimage-jammy/`, one part at a time; a part that is
done is not built again. Sources are checked against `sources.sha256`. `inside.sh` then builds GlassTube and
packs the AppImage, and `audit.sh` refuses it when anything inside needs a glibc newer than 2.35 or a library
that is neither inside nor on every system.

- First run: about an hour of compiling and 2 GB of downloads; about 8 GB on disk. `clean.sh` removes it all.
- `test-old.sh` starts the result offline in plain Ubuntu 22.04 and 24.04 containers, as AppImageHub tests it.
- KDE's platform theme plugin is not inside: Qt's own KDE support reads the colours, fonts and icon theme.
- The AppImage carries update information (`gh-releases-zsync|musabalbahry|glasstube|latest|GlassTube-*-x86_64.AppImage.zsync`),
  so AppImageUpdate and similar tools can update it. `inside.sh` writes the `.zsync` beside the AppImage: upload
  it to the release with the AppImage. `GLASSTUBE_UPDATE_INFO` overrides it (empty: none), for example in forks.
- `icon.sh` renders `packaging/glasstube-256.png` (the AppImage's `.DirIcon`) from `glasstube.svg`.

## Checking a package

`packaging/smoke.sh OUT_DIR COMMAND...` starts a package in a KWin that draws nothing on your screen, with
private settings, opens a video and saves two screenshots. For the Flatpak, install the bundle for your user
first and give `FLATPAK_USER_DIR=$HOME/.local/share/flatpak`, since the private folders hide your installation:

```sh
packaging/smoke.sh /tmp/deb  /tmp/unpacked-deb/usr/bin/glasstube
packaging/smoke.sh /tmp/ai   packaging/out/GlassTube-0.2.4-x86_64.AppImage
FLATPAK_USER_DIR=$HOME/.local/share/flatpak packaging/smoke.sh /tmp/fp flatpak run --user io.github.musabalbahry.GlassTube
```

## Not done yet

- **Flathub**: the engine is built outside flatpak-builder (Gradle needs the network and the Android SDK).
  Flathub needs it built offline from sources, with the Gradle dependencies listed for flatpak-builder.
- **Notifications in the background** are switched off in the Flatpak: they use a systemd user service, which
  the sandbox cannot set up.

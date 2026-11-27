# Packaging

Three packages, each built by one script from a checkout with the engine already built (`engine/build.sh`).
They all go to `packaging/out/`.

| Package | Script | Built on | Runs on |
|---|---|---|---|
| Flatpak bundle | `packaging/flatpak/build.sh` | KDE runtime 6.10 | any distribution with Flatpak |
| Debian package | `packaging/deb/build.sh` | the system's Qt and KDE Frameworks | the same distribution (Qt 6.10) |
| AppImage | `packaging/appimage/build.sh` | the system's libraries | glibc as new as the build system's |

What each one carries besides GlassTube itself:

- **yt-dlp**, the official release (it includes the scripts that answer YouTube's challenges), and **Deno**,
  which runs those scripts. They live in `share/glasstube/bin`, which GlassTube puts first on `PATH` when it
  runs from a package (`Files::usePackagedTools`). Versions and checksums are at the top of each script and in
  the Flatpak manifest; update all three together.
- **The engine**: `engine/build/dist` with `run.sh`, in `share/glasstube/engine`. Its Android classes come from
  `zz-android-stubs.jar` (see `engine/tools/StubGen.java`); Google's `android.jar` is never installed.
- **Java**: the Flatpak copies OpenJDK 17 from the SDK extension, the AppImage a `jlink` runtime with only the
  modules the engine uses, and the Debian package depends on the system's.
- **mpv**: built from source in the Flatpak (following Flathub's `org.kde.haruna`), the system's otherwise.

The app ID is `io.github.musabalbahry.GlassTube` (`-DGLASSTUBE_APP_ID`); a development build keeps `glasstube`.

## Checking a package

`packaging/smoke.sh OUT_DIR COMMAND...` starts a package in a KWin that draws nothing on your screen, with
private settings, opens a video and saves two screenshots. For the Flatpak, install the bundle for your user
first and give `FLATPAK_USER_DIR=$HOME/.local/share/flatpak`, since the private folders hide your installation:

```sh
packaging/smoke.sh /tmp/deb  /tmp/unpacked-deb/usr/bin/glasstube
packaging/smoke.sh /tmp/ai   packaging/out/GlassTube-0.1-x86_64.AppImage
FLATPAK_USER_DIR=$HOME/.local/share/flatpak packaging/smoke.sh /tmp/fp flatpak run --user io.github.musabalbahry.GlassTube
```

## Not done yet

- **Flathub**: the engine is built outside flatpak-builder (Gradle needs the network and the Android SDK).
  Flathub needs it built offline from sources, with the Gradle dependencies listed for flatpak-builder.
- **Notifications in the background** are switched off in the Flatpak: they use a systemd user service, which
  the sandbox cannot set up.
- **An AppImage for older distributions** needs building in an older system (a container), since it
  needs a glibc at least as new as the one it was built with.

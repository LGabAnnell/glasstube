# Building

GlassTube is three things built separately: the application (C++, CMake), the engine that talks to
YouTube (Kotlin, Gradle), and the sample clip that made-up videos play (made by ffmpeg when first needed).

## The application

You need:

| What | Why | Debian and Ubuntu package |
|---|---|---|
| CMake 3.25+, Ninja, a C++20 compiler | building | `cmake ninja-build g++` |
| Qt 6.8+ (Widgets, OpenGL widgets, Network, D-Bus, Test) | everything you see | `qt6-base-dev` |
| KDE Frameworks 6: WindowSystem, Config | blur, window activation, desktop settings | `libkf6windowsystem-dev libkf6config-dev` |
| libmpv | playing video | `libmpv-dev` |
| yt-dlp | video details, captions, downloads | `yt-dlp` (or `pipx install yt-dlp`, newer is better) |
| ffmpeg | downloads, the best-quality screenshot, the sample clip | `ffmpeg` |

```sh
cmake -B build -G Ninja
cmake --build build
build/bin/glasstube
```

The build type defaults to RelWithDebInfo. `compile_commands.json` is written to `build/` for editors and
for clang-tidy.

Useful start options (`build/bin/glasstube --help` lists them all):

- `--sample`: made-up content and no network; the interface works the same.
- `--clip FILE`: the video every made-up video plays.
- `--screen NAME`: start on a section (`Home`, `Settings`, ...) or a player state (`watch`, `theater`,
  `fullscreen`, `pip`, `controls`, `tabs`).
- `--new-window`: a second window even when GlassTube is running; normally a second start hands its link
  to the open window.

## The engine

The engine is SmartTube's YouTube code (MediaServiceCore and SharedModules, as git submodules under
`engine/upstream`, unmodified) running on a desktop Java VM, with stand-ins for the parts of Android it
uses. See [engine.md](engine.md) for how it works.

You need a JDK from 17 through 21, Gradle 8, and the Android SDK's `android.jar` for API level 35, which the code is
compiled against (none of Android runs):

```sh
sudo apt install openjdk-17-jdk gradle
# the Android SDK, either from Android Studio or the command-line tools:
sdkmanager "platforms;android-35"          # into ~/Android/Sdk, or set ANDROID_HOME
git submodule update --init
engine/build.sh
```

`engine/build.sh` writes `engine/build/dist`. A running GlassTube keeps using the previous build until it
restarts, so building while the app is open is safe.
The build script uses a compatible `JAVA_HOME` if set, or searches common JDK locations. Set `JAVA_HOME`
to a JDK 17–21 installation if it cannot find one. Running the built engine requires Java 17 or newer.

CMake also builds the engine before the application when these prerequisites are present, including when
using Run in CLion. If CMake warned that prerequisites were missing, install them and reload the CMake
project. Set `-DGLASSTUBE_BUILD_ENGINE=OFF` to skip the automatic engine build.

Without the engine GlassTube still runs: real links play through yt-dlp, and the rest of the interface
shows made-up content.

## The sample clip

Made-up videos all play `build/sample.mp4`: two minutes with the time on screen and 24 subtitle lines.
`tests/run.sh` makes it when it is missing; to make it yourself:

```sh
tools/make-sample-clip.sh build/sample.mp4
```

## Formatting and checks

```sh
tools/format.sh     # clang-format, the style KDE uses
tools/lint.sh       # long or tangled functions, clang-tidy, formatting, em dashes
```

Both need `clang-format` and `clang-tidy` 17 or newer, and `lint.sh` needs `lizard` (`pipx install lizard`).

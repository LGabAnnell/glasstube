# Third-party code

- `engine/upstream/MediaServiceCore` and `engine/upstream/SharedModules`: from SmartTube by yuliskov, MIT licence (see the LICENSE files there). Used unmodified.
- `engine/src/main/kotlin/com/liskovsoft/youtubeapi/comments/CommentWriter.kt`: request layouts from NewTube's fork of MediaServiceCore (aleixrodriala), MIT licence.

GlassTube is an independent project, not affiliated with SmartTube, NewTube, YouTube or Google.

## Fonts
`data/fonts` holds fonts youtube.com uses for captions, from Google Fonts: Roboto, Cutive Mono, PT Mono, Handlee,
Dancing Script, Carrois Gothic SC, PT Serif Caption and PT Sans Caption (Apache License 2.0 or SIL Open Font License 1.1).

## Libraries the application links against

- Qt 6 and KDE Frameworks 6 (LGPL 3).
- libmpv (GPL 2 or later in most distributions, LGPL 2.1 or later when built that way). Because of it, a
  GlassTube binary linked against a GPL libmpv is distributed under the GPL as a whole; GlassTube's own
  source stays MIT.

## Built, not shipped

- The engine is compiled against the Android SDK's `android.jar`, which is under Google's Android SDK terms
  and is never shipped. At run time the engine instead uses `zz-android-stubs.jar`, which
  `engine/tools/StubGen.java` makes from it: only the declarations (names, signatures and constant values) of
  the Android API classes listed in `engine/android-api.txt`, with every method body replaced by
  `throw new RuntimeException("Stub!")`. Those declarations are Android's public API, which the Android Open
  Source Project publishes under the Apache License 2.0.

## In the packages

- yt-dlp (Unlicense), the official release, which includes yt-dlp-ejs (Unlicense).
- Deno (MIT), which yt-dlp uses to answer YouTube's JavaScript challenges.
- The Flatpak and AppImage also carry libmpv and its libraries (GPL 2 or later, LGPL), Qt and KDE
  Frameworks (LGPL 3), and an OpenJDK runtime (GPL 2 with the Classpath Exception). Their licence files are
  included in each package. The Debian package uses the system's copies of these instead.


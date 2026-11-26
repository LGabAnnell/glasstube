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

- The engine is compiled against the Android SDK's `android.jar`, and `engine/build.sh` copies it into
  `engine/build/dist/lib`. It is under Google's Android SDK terms and must not be included in packages.
- yt-dlp (Unlicense), ffmpeg (LGPL or GPL) and mpv are used as installed on the system.


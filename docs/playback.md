# Playback

From a click on a card to a frame on screen, a video passes through four parts:

1. **`StreamResolver`** (`src/youtube/`) asks yt-dlp where the video's streams are and remembers the answer.
2. It chooses one picture stream and one sound stream for the size being shown.
3. **`MediaCache`** (`src/media/`) fetches those streams in pieces, ahead of time, and hands them to mpv.
4. **`VideoSurface`** (`src/media/`) runs libmpv and draws its frames into the window with OpenGL.

`WatchPage::startStream` (`src/watch/WatchPage.cpp`) ties them together. Shorts (`ShortCell`) and the silent
previews on cards (`CardPreview`) use the same path with smaller pictures.

## Finding the streams: a long-lived yt-dlp

Starting yt-dlp for each video costs seconds before it does anything: Python starting, yt-dlp importing, and
YouTube's player script being fetched and its signature code solved. GlassTube pays that once.
`src/youtube/resolver_worker.py` runs for the whole session:

```sh
python3 -I resolver_worker.py /path/to/yt-dlp
```

It imports the yt-dlp that is installed (the zipapp is importable as a Python path), so updating yt-dlp updates
GlassTube's lookups too. If that yt-dlp cannot be imported, a compiled build for example, the worker says so and
`StreamResolver` falls back to running `yt-dlp` as a program for each video.

### The protocol

One JSON object per line each way, on stdin and stdout. Nothing else may write to stdout, so the worker points
Python's `sys.stdout` at stderr.

| Direction | Line | Meaning |
|---|---|---|
| out | `{"ready":"2026.11.20"}` | Started; the yt-dlp version |
| out | `{"fatal":"…"}` | yt-dlp could not be imported; the worker exits |
| in | `{"warm":true}` | Look one video up now, so the player script and signature solver are ready before the first click |
| in | `{"id":7,"video":"aqz-KE-bpKQ","urgent":true}` | Look a video up. `urgent` for what was clicked; without it, it is a guess at what comes next |
| out | `{"id":7,"result":{…}}` | The answer: details and formats (below) |
| out | `{"id":7,"error":"…"}` | yt-dlp's error, shortened |

Asking for a video that is already waiting only adds the id to its answer; asking for it urgently moves it to
the front. Three threads do the work: one only ever takes urgent requests, so a click never waits behind
guesses, and two take both.

Each lookup first tries one fast client (`player_client=visionos`, HLS and translated subtitles skipped), which
has every format and answers about twice as fast as asking several. If that gives no usable formats, a full
lookup with yt-dlp's defaults follows.

The answer keeps only what GlassTube uses: id, title, channel, duration, counts, upload date, description,
chapters, the "most replayed" heat map, live status, subtitles and automatic captions (WebVTT addresses only)
and, for each format, its address, codecs, size, frame rate, bit rates, language, dynamic range and the HTTP
headers it must be fetched with.

### Remembering answers, and working ahead

- An answer is kept until its stream addresses expire: the `expire` in the addresses, less ten minutes, and at most
  three hours. For a live stream, one minute. At most 200 answers are kept.
- While a video plays, the next one in line is looked up ahead (`prefetch`), and its first seconds fetched too
  (`prefetchMedia`). Guesses are limited to 18 a minute, 30 for Shorts.
- When YouTube pushes back ("not a bot", HTTP 429), guessing stops for fifteen minutes. Only what you click is
  looked up.

## Choosing a picture and a sound

`StreamResolver::streams(info, maxHeight)` picks among the formats that can be fetched over HTTPS:

- **Picture**: not larger than the size asked for, measured on the short side, so a 1080 × 1920 Short counts as
  1080p. Then the larger, then the higher frame rate, then the newer codec: AV1 over VP9 over H.264. HDR comes
  last, since it looks washed out on a screen that is not HDR.
- **Sound**: the video's own language first; "DRC" (dynamic range compressed) tracks last, since they flatten the
  sound; then the higher bit rate.
- Separate picture and sound are preferred, both served from `MediaCache`. A format with both is used only when
  there is no separate pair. With neither (a live stream, or something only yt-dlp knows how to play), mpv is
  given the watch address and plays it with its own yt-dlp hook.

The size asked for is 1080 unless you pick another quality in the player. A Short asks for the smallest picture
that is still sharp at the width it is shown, so it starts several times sooner. A card preview asks for 480.

If mpv cannot open an address (refused or expired), the page forgets the answer and looks the video up again, up
to twice. After that it hands mpv the watch address and lets mpv's yt-dlp try.

## The media cache

mpv's own network reading fetches one range at a time, in order. `MediaCache` sits between YouTube and mpv
instead:

- Streams are fetched in **256 KiB pieces**, up to **six at once**, with four priorities: what mpv is reading now,
  what comes right after it, what will probably be wanted (a seek being dragged to, the next video's start), and
  idle guesses.
- It reads each stream's **index**: the `sidx` box of an MP4, the `Cues` of a WebM. With it, the bytes for any
  moment are known before mpv asks for them. Resting the pointer on the seek bar for 70 ms, or on a chapter,
  fetches that moment before you click (`prepareSeek`), and the next video's header, index and first segment are
  fetched while this one plays (`prepareStart`).
- What was fetched is kept, up to **512 MiB** in all, so seeking back needs no network. Over that, the stream
  untouched for longest gives up pieces first, from its end, so its beginning stays. Leaving Shorts drops what
  was fetched only in case (`dropGuesses`).
- mpv reads it through a stream protocol registered with libmpv: a stream known to the cache has an address
  `gt://…`, and mpv's reads and seeks become calls on mpv's threads into `MediaCache::read` and `seekTo`.

The network side runs on a thread of its own, so a busy window never slows a download.

## mpv

`VideoSurface::start` creates mpv with these options:

| Option | Value | Why |
|---|---|---|
| `vo` | `libmpv` | GlassTube draws the frames itself (below) |
| `video-timing-offset` | `0` | Avoid blocking the interface thread while waiting to present a frame |
| `hwdec` | `nvdec,vaapi,nvdec-copy,vaapi-copy` | Decode on the graphics card where it can, NVIDIA first, then VA-API; the processor otherwise |
| `hwdec-codecs` | `all` | Including AV1 and VP9 |
| `keep-open` | `yes` | The last frame stays at the end, under the end screen |
| `cache`, `demuxer-max-bytes`, `demuxer-max-back-bytes`, `cache-secs` | `yes`, `150MiB`, `50MiB`, `90` | Read up to 90 seconds ahead, keep some behind for seeking back |
| `cache-pause-wait` | `0.3` | Resume quickly after running out |
| `sub-visibility`, `sid` | `no` | Captions are drawn by GlassTube (`src/captions/`), not by mpv |
| `osd-level` | `0` | Controls are GlassTube's own |
| `ytdl` | `yes` | For the fallback above |

The player's settings menu says who decodes, "Decoded by the graphics card (nvdec)" or "by the processor", and
what: codec, size, frame rate.

Zoom, panning and the picture's colors are mpv properties (`video-zoom`, `video-pan-x`/`-y`, `contrast`,
`brightness`, `saturation`, `gamma`, `hue`), so they cost nothing extra. Speed is mpv's `speed`.

## Drawing the picture

`VideoSurface` is a `QOpenGLWidget`. mpv renders each frame through its render API (`mpv_render_context`) into a
framebuffer, which is then drawn into the widget with a small shader that rounds its corners. It is always opaque,
even when the window around it is translucent glass, so the desktop never shows through a dark scene.
Rendering runs on the interface thread, so mpv's video timing offset is zero: it schedules frames for their
presentation time instead of making that thread wait for it.

mpv is only created the first time a surface is shown. A tab opened in the background costs nothing until it is
visited.

Several videos can play at once: one per tab, a Short, a preview. A video playing in a hidden tab stops
decoding its picture and keeps its sound, freeing resources for the visible page
(`MainWindow::limitDecoding`). The current tab and picture in picture always decode.

A screenshot (`S`) saves the decoded picture without anything drawn over it. With **best quality** on (the
default), the same moment is then fetched again in the best quality there is and saved from that.

## Environment variables for debugging

| Variable | Effect |
|---|---|
| `GLASSTUBE_TRACE=1` | Prints the milliseconds from a click to the streams being known (`resolved`) and to the first picture (`picture`) |
| `GLASSTUBE_MPV=key=value,…` | Extra mpv options, set after GlassTube's own |
| `GLASSTUBE_MUTE=1` | No sound (`ao=null`), as the tests use |

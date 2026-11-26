# Architecture

GlassTube is one Qt Widgets application that leans on three helpers: **mpv** plays video, **yt-dlp** knows
formats, captions and downloads, and **the engine** (SmartTube's code on a Java VM) knows everything an
account sees: feeds, channels, comments, likes. Each of them is replaceable on its own, and the
application keeps working, with less, when one is missing.

```
                    ┌─────────────────────────── GlassTube (C++, Qt Widgets) ───────────────────────────┐
                    │                                                                                    │
  you ──────────────┤  app/MainWindow ── TabPage ──┬── pages/*        (Home, channels, search, ...)       │
                    │        │                     └── watch/WatchPage (the video and its panels)        │
                    │        │                              │                                            │
                    │  theme/ (glass, motion)        player/PlayerOverlay  media/VideoSurface ───────────┼── libmpv
                    │                                                                                    │
                    │  library/ notes/ transcripts/ comments/ downloads/   (what is kept on this computer)│
                    │                                                                                    │
                    │  youtube/Engine ── JSON lines over stdin/stdout ───────────────────────────────────┼── engine (Kotlin, JVM)
                    │  youtube/StreamResolver ── youtube/resolver_worker.py ─────────────────────────────┼── yt-dlp (as a library)
                    │  youtube/YouTube (yt-dlp as a program), downloads/Download ────────────────────────┼── yt-dlp, ffmpeg
                    │  sponsorblock/, net/Network (SponsorBlock, Return YouTube Dislike, pictures) ──────┼── the web
                    └────────────────────────────────────────────────────────────────────────────────────┘
```

## Where things are

`src/` is grouped by subject. A new feature usually lives in one folder.

| Folder | What is in it |
|---|---|
| `app/` | `main.cpp`, the window (`MainWindow`), a tab (`TabPage`: its history and its pages), the sidebar shell, signing in |
| `pages/` | `Page` (base of every page), `PageFactory.cpp` (which section opens which page); `youtube/` pages filled by the engine, `library/` pages of what is kept here, `sample/` pages of made-up content |
| `watch/` | `WatchPage`: the video, its info, and the tabbed panels beside it (next, queue, chapters, chat) |
| `player/` | Everything over the video: `PlayerOverlay` (controls, seek bar, previews, menus in `PlayerMenus.cpp`), picture in picture, the end screen, zoom and colors |
| `media/` | `VideoSurface` (mpv drawn into OpenGL), `MediaCache` (streams fetched ahead), `Thumbnails` (pictures, decoded off the main thread), storyboards, screenshots |
| `captions/` | Plain captions in our look, and `TimedText`, which draws YouTube's own caption format as youtube.com does |
| `comments/`, `notes/`, `transcripts/`, `downloads/`, `sponsorblock/` | One subject each: data, panels, pages and dialogs |
| `youtube/` | The engine's client, yt-dlp, links, channels, subscriptions, recommendations |
| `library/` | `Library`: queue, history, playlists, progress, downloads list (all in `library.json`) |
| `cards/` | Video cards: `VideoView`, `VideoModel`, `VideoDelegate`, the hover menu and previews |
| `folders/` | Windows that open over a page like a folder (a playlist, a transcript, a picture) |
| `model/` | Plain data shared everywhere: `Video`, `Comment`, `VideoInfo`, `Duration` |
| `settings/` | `Settings.h`, every setting by name, and the settings page |
| `theme/` | Glass, glyphs, metrics, springs and the frame clock that drives animations |
| `widgets/` | Small reusable widgets and helpers |
| `desktop/`, `notifications/` | Single instance, MPRIS, the application menu entry; the notification service |
| `sample/` | Made-up content, so the interface can be worked on without a network |

## How a video plays

1. A card is clicked: its `VideoView` emits `openVideo`, the page passes it up, and `TabPage` puts the video
   on its history and shows its `WatchPage`.
2. `WatchPage::play` resets the page and starts the picture: a downloaded copy if there is one, else
   `StreamResolver` (yt-dlp inside a long-lived Python worker, so a lookup takes about a second, and often
   was done ahead), else the sample clip.
3. The chosen streams go through `MediaCache`, which serves mpv from what it already fetched; mpv decodes,
   on the graphics card where it can, and `VideoSurface` draws its frames.
4. Meanwhile the engine sends the details an account sees (likes, comments, what comes next, chat), yt-dlp
   sends formats, captions and chapters, and SponsorBlock its segments. Each arrives when it arrives;
   the page fills in as they do, and drops answers for a video that is no longer playing.

## Threads

Everything runs on the main thread except: mpv's own threads, picture decoding and scaling in
`Thumbnails`' thread pool, saving large screenshots, and the helper processes (engine, yt-dlp, ffmpeg).
Results always come back to the main thread through queued calls or signals, and callbacks check that
what asked for them still exists.

## Conventions worth knowing

- **No style sheets and no hard-coded theme colors.** Widgets use the palette, so every Qt style and color
  scheme works, including Kvantum's translucent ones. The exception is what is drawn over video: white on
  a dark shade, in any theme (`player/OverlayStyle.h`).
- **Menus are real `QMenu`s**, so the desktop's menu effects apply. Hover panels are the exception, because
  Wayland refuses popups that open without a click (see [decisions](decisions.md)).
- **Settings** are read and written by name through `Settings::...` (`settings/Settings.h`), never by key
  string.
- **Made-up content** comes from `sample/`, never from code paths that would also run for real videos.
  `YouTube::isReal(id)` tells the two apart.

# Command line

```
glasstube [options] [link…]
```

| Option | What it does |
|---|---|
| `link` | A YouTube link to open: a video, a Short, a playlist, a channel, a handle, a hashtag or a search. More than one opens each in turn. |
| `--new-window` | Start another GlassTube even if one is running, instead of handing the links to it. |
| `--background` | The notification service: no window, only looking for new videos now and then. Does nothing unless notifications are on. The systemd user service runs this (see [MPRIS, notifications, one instance](desktop.md)). |
| `--sample` | Made-up content and no network: feeds, comments and transcripts from `src/sample/`, every video playing one local clip. For working on the interface offline. |
| `--clip <file>` | The video file every made-up video plays. Default: `../sample.mp4` from the program's folder, which the build makes ([building](building.md)). |
| `--no-glass` | A solid window: no translucency, no blur. |
| `--glass <percent>` | The glass amount for this run, 0 to 100, instead of the setting. |
| `--size <W>x<H>` | The window's size, for example `1600x1000`. |
| `--screen <name>` | Start on a section, named as in the sidebar (`Home`, `Subscriptions`, `Transcripts`, `Settings`, …). For tests, one of these states, with made-up videos: `watch`, `controls` (the player's controls showing), `pip`, `theater`, `fullscreen`, `tabs` (five videos in five tabs). The last tabs are not restored. |
| `--panel <n>` | With one of those states: which tab of the side panel is open, counting from 0. |
| `-h`, `--help` | The list above. |

Most options beyond the link are for tests and for looking at one screen; see [testing](testing.md).

## Links

A link given here is read the way the app reads every link, pasted or clicked (`Link::fromUrl`,
`src/widgets/Links.cpp`):

| Link | Opens |
|---|---|
| `youtube.com/watch?v=…`, `youtu.be/…`, `/shorts/…`, `/live/…`, `/embed/…`, `/v/…` | The video, at `t=` if given (`90`, `90s`, `1m30s`, `1:30`) |
| `youtube.com/playlist?list=…` | The playlist |
| `youtube.com/channel/UC…` | The channel |
| `youtube.com/@handle` | The channel with that handle, found with a channel search, since the engine has no lookup by handle |
| `youtube.com/hashtag/…` | A search for the hashtag |
| `youtube.com/results?search_query=…` | The search, as copied from a browser |
| `youtube.com/redirect?q=…` | Unwrapped: the address it points to is read instead |
| Any other `http`, `https` or `mailto` address | Your default browser or mail program |

`youtube-nocookie.com` counts as YouTube, and `https://` may be left out. An address with a user part
(`https://name@host/…`) is never opened: such addresses only exist to mislead.

## One instance

When GlassTube is already running, a second `glasstube <link>` hands its links to the running window over D-Bus
and exits. The window comes to the front and opens them. `--sample` and `--new-window` always start a new
instance. The details are in [MPRIS, notifications, one instance](desktop.md).

## Environment variables

| Variable | Effect |
|---|---|
| `GLASSTUBE_TRACE=1` | Prints the milliseconds from a click to the streams being known and to the first picture ([playback](playback.md)) |
| `GLASSTUBE_MPV=key=value,…` | Extra mpv options |
| `GLASSTUBE_MUTE=1` | No sound |
| `GLASSTUBE_SPONSORBLOCK=<url>` | Another SponsorBlock server, as the tests use |
| `JAVA_HOME` | The Java (17 or newer) the engine runs on, if not the one on the path ([the engine](engine.md)) |

The standard Qt and KDE variables apply too, for example `QT_STYLE_OVERRIDE=kvantum` to try a style, or
`QT_SCALE_FACTOR`.

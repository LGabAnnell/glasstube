# MPRIS, notifications, one instance

Where GlassTube meets the rest of the desktop: the session bus, the notification service, systemd and the
application menu. The code is in `src/desktop/` and `src/notifications/`.

## One instance

A running GlassTube owns the name **`org.glasstube.App`** on the session bus, with one object at
**`/org/glasstube/App`** (`AppObject`) and one method:

```
Open(link: s, token: s)
```

`link` may be empty, to bring the window to the front. `token` is an XDG activation token, so that on Wayland the
window is allowed to take focus.

When `glasstube` starts, it first tries to hand its links to that name (`Desktop::handOver`). If a GlassTube
answers, the new process exits; otherwise it takes the name itself (`Desktop::claim`). `--new-window` and
`--sample` skip the hand-over. To open a video in a running GlassTube from a script:

```sh
busctl --user call org.glasstube.App /org/glasstube/App org.glasstube.App Open ss \
    "https://www.youtube.com/watch?v=aqz-KE-bpKQ" ""
```

or simply `glasstube <link>`, which does the same.

## MPRIS

GlassTube is an MPRIS media player, so media keys, Plasma's media controls, KDE Connect and `playerctl` all reach
it. It registers **`org.mpris.MediaPlayer2.glasstube`**, or `org.mpris.MediaPlayer2.glasstube.instance<pid>` when
that name is taken (by a `--new-window` instance), at the standard path `/org/mpris/MediaPlayer2`.

It always speaks for **the current tab's player**, or one floating in picture in picture or playing as sound only:
the same player the keyboard's player keys act on.

| Interface | What GlassTube offers |
|---|---|
| `org.mpris.MediaPlayer2` | `Raise`, `Quit`; `Identity` "GlassTube", `DesktopEntry` "glasstube"; opens `https` links; no track list |
| `org.mpris.MediaPlayer2.Player` | `Play`, `Pause`, `PlayPause`, `Stop` (pauses), `Next` and `Previous` (as in the player), `Seek`, `SetPosition`, `OpenUri` (opens the link as if clicked); `Rate` 0.25 to 2, `Volume`, `Position`; signal `Seeked` |

`Metadata` carries the title (`xesam:title`), the channel (`xesam:artist`), the length, the video's address
(`xesam:url`) and its picture (`mpris:artUrl`, from `i.ytimg.com`). With nothing playing, `PlaybackStatus` is
`Stopped` and the track id is MPRIS's `NoTrack`.

```sh
playerctl -p glasstube metadata
playerctl -p glasstube position 30
```

## Notifications

`Notifier` (`src/notifications/Notifier.cpp`) tells about new videos from subscribed channels, live streams,
premieres, Shorts, and whatever else YouTube's bell holds, such as replies. Each kind can be turned off, channels
can be muted, and quiet hours keep it silent at night: the `notify/` settings.

It shows them through the freedesktop notification service (`org.freedesktop.Notifications`), with:

- the hints `desktop-entry=glasstube` (so Plasma names and groups them as GlassTube's), `category=x-gnome.video`,
  and `image-path`, the video's picture, fetched first;
- the actions **Watch**, which opens the video in GlassTube (starting it if needed, with the activation token the
  click gave), and **Watch later**, which adds it to your first playlist on this computer, or to a new one
  called "Watch later".

What was already announced is remembered in `~/.local/share/glasstube/notifier.json`, so nothing is announced
twice.

### The background service

While GlassTube is open, it looks for news itself, starting 90 seconds after launch. To keep looking while it is
closed, turning notifications on writes a **systemd user unit**, `~/.config/systemd/user/glasstube-notify.service`,
and enables it:

```ini
# Written by GlassTube when notifications are turned on; removed when they are turned off.
[Unit]
Description=GlassTube notifications
After=graphical-session.target
PartOf=graphical-session.target

[Service]
ExecStart="/path/to/glasstube" --background
Environment=QT_QPA_PLATFORM=offscreen
Restart=on-failure
RestartSec=60
Nice=10
MemoryHigh=600M

[Install]
WantedBy=graphical-session.target
```

`glasstube --background` has no window. It looks every `notify/minutes`, starting the engine for each look and
stopping it after, so between looks it holds almost nothing in memory. Turning notifications off runs
`systemctl --user disable --now` on the unit and deletes it.

```sh
systemctl --user status glasstube-notify
journalctl --user -u glasstube-notify
```

## The application menu

GlassTube writes its menu entry itself, to `~/.local/share/applications/glasstube.desktop`, when you choose to add
it in Settings, and when notifications are turned on, since notifications name the application they come from by
its entry. It starts the program at the path it is running from (`Exec="/path/to/glasstube" %U`), in the
categories AudioVideo, Video and Player. A distribution package would ship its own entry instead.

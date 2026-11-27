# What it talks to

Every connection GlassTube makes, what goes out on it, and when. GlassTube's own code contacts only the services
below. The engine runs SmartTube's YouTube library, which talks to YouTube's and Google's servers.

| Service | When | What is sent |
|---|---|---|
| YouTube's private endpoints (`youtube.com`)<small>through the engine</small> | Opening Home, a feed, search, a channel, comments, chat, playlists; liking, subscribing, commenting | What that page asks for, as YouTube's TV app would. Signed in, with your account's tokens |
| YouTube's watch page and player script (`youtube.com`)<small>through yt-dlp, in the resolver worker</small> | For each video clicked, and for a few guessed ahead (the next in line) | The video id. Never signed in: no cookies are given to yt-dlp |
| YouTube's stream servers (`*.googlevideo.com`)<small>through `MediaCache` and mpv</small> | While a video plays, and the first seconds of the next | Range requests for the chosen streams, with the user agent yt-dlp used to find them |
| YouTube's caption files (`youtube.com/api/timedtext`)<small>through `Network`</small> | When captions are turned on, a transcript is opened or kept | The caption address yt-dlp found, asking for YouTube's own format (`fmt=srv3`) and, for a translation, the language (`tlang`) |
| YouTube's picture servers (`i.ytimg.com` and others)<small>through `Thumbnails`, `Network`</small> | Cards, channel pictures, seek-bar previews | The picture's address; user agent `glasstube` |
| SponsorBlock (`sponsor.ajay.app`)<small>through `Network`</small> | For each video watched, while SponsorBlock is on (`sponsorblock/enabled`) | The first 4 hex digits of the SHA-256 of the video id, so the server cannot tell which video it is |
| SponsorBlock, submitting<small>through `Network`</small> | Only when you submit a part or vote | The video id, the part, and your private id (below) |
| Return YouTube Dislike (`returnyoutubedislikeapi.com`)<small>through `Network`</small> | For each video watched, while dislike counts are on (`ryd/enabled`) | The video id |
| YouTube, downloading<small>through yt-dlp as a program, then ffmpeg on this computer</small> | When you download | The video id; yt-dlp fetches the streams, subtitles and pictures it needs |

Requests made by GlassTube itself share one connection pool (`src/net/Network.cpp`), and a stalled one is given up
after 15 seconds. Pictures are kept in `~/.cache/glasstube/images/`, at most 200 MB, so a card seen before needs
no network.

## Your account

- **Signing in** is done the way TV apps do it: the engine shows a code, and you enter it at google.com/device in
  any browser. GlassTube never sees your password. The tokens are kept in `~/.local/share/glasstube/engine/`,
  readable by you only. See [the engine](engine.md).
- **Watch history**: while you are signed in and a video plays, its position is sent to your account every 25
  seconds, and when it pauses or its page closes, so YouTube's history and "continue watching" stay right on your
  other devices. Nothing is sent for the first 3 seconds of a video, nor while history is paused.
- **Pausing history** has two switches. **Do not record what I watch on this computer** (Settings) pauses
  GlassTube's own history and also stops it sending positions to your account. **Pause** on the account's History
  page also turns off history on YouTube itself, for all your devices.

## SponsorBlock's private id

Submitting a part or a vote needs an id that is the same each time, so SponsorBlock can count your work. GlassTube
makes a random one the first time it is needed and keeps it in `sponsorblock/userID` in `glasstube.ini`.
SponsorBlock only ever publishes a hash of it. Anyone who has the id itself can submit as you, so treat it like a
password. The optional public name (`sponsorblock/name`) is what the leaderboard shows.

## When nothing is open

Notifications are off by default. Turning them on installs a systemd user service that runs
`glasstube --background` with your graphical session, with no window (see
[MPRIS, notifications, one instance](desktop.md)). It looks at your subscriptions through the engine every few
minutes (`notify/minutes`, default 10, 5 to 240), then stops the engine, so nothing stays in memory between
looks. Turning notifications off removes the service. With them off, nothing of GlassTube runs while it is
closed.

## For testing

`GLASSTUBE_SPONSORBLOCK=https://…` points SponsorBlock at another server, as the tests do with a local one, so
that they never submit or vote on the real one.

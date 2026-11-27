# File formats

Everything GlassTube keeps is plain JSON or INI, in the folders listed in [files and folders](settings.md). The
files are written through `QSaveFile`: to a temporary file first, then renamed over the old one, so a crash or a
full disk never leaves a half-written file. They are read once at start and written again after a change. Edit
them with GlassTube closed.

The examples below are shortened and their values made up. Times written as "seconds since 1970" are Unix
times.

## A video, wherever one is stored

Most files store videos as the same small object, enough to show a card without asking YouTube:

```json
{ "id": "aqz-KE-bpKQ", "title": "Big Buck Bunny 60fps 4K", "channel": "Blender", "channelId": "UCSMOQeBJ2RAnuFungnQOxLg",
  "views": "15M views", "age": "10 years ago", "seconds": 635, "live": false }
```

`views` and `age` are text as YouTube shows them. Some files keep only `id`, `title`, `channel`, `channelId`
and `seconds`.

## `library.json`

`~/.local/share/glasstube/library.json`, readable by you only (mode 0600). One object (`src/library/Library.cpp`):

| Key | What |
|---|---|
| `queue`, `queueAt` | The queue, as videos, and the index of the one playing (-1: none) |
| `history` | What was watched on this computer, by day: `{"2026-11-27": [video, …], …}`, kept for 60 days. Nothing is added while `historyPaused` |
| `historyPaused` | True when Do not record what I watch is on |
| `playlists` | Playlists on this computer: `[{"name": "Watch later", "videos": [video, …]}, …]`. There is always at least one |
| `progress` | Where each video was left: a video plus `at` (seconds in), `of` (its length) and `when` (seconds since 1970). The latest 800 are kept |
| `written` | Comments you wrote from GlassTube, for the My comments page: a video plus `comment` (its id), `parent` (the comment it answers), `text`, `when`. Newest first, at most 1000 |
| `drafts` | Comments started and not sent yet, by the video or comment they answer, so closing a page loses nothing |
| `downloads` | The downloads list (below) |

Each entry of `downloads`:

```json
{ "id": "aqz-KE-bpKQ", "title": "…", "channel": "Blender", "channelId": "UC…", "seconds": 635,
  "options": { "audioOnly": false, "height": 1080, "codec": "", "container": "mp4", "audioFormat": "m4a",
               "subtitles": ["en"], "embedSubtitles": true, "metadata": true, "thumbnail": true,
               "thumbnailFile": false, "removeSponsors": false, "folder": "/home/you/Videos" },
  "state": 3, "progress": 1.0, "total": 418112512, "file": "/home/you/Videos/Big Buck Bunny 60fps 4K.mp4",
  "error": "", "added": 1795000000, "finished": 1795000120, "partial": [] }
```

`state` is 0 downloading, 1 paused, 2 failed, 3 done, 4 working (merging or converting), 5 waiting its turn.
`progress` is 0 to 1 and `total` is in bytes. `partial` lists the part files of an unfinished download, so they
can be removed with it.

## `session.json`

`~/.local/share/glasstube/session.json`: the tabs that were open, for **Open the tabs I had** (`look/restore`):

```json
{ "tabs": [ { "id": "aqz-KE-bpKQ", "title": "…", "channel": "…", "channelId": "…", "seconds": 635, "list": "",
              "at": 212.4, "current": true },
            { "section": "Subscriptions", "current": false } ],
  "geometry": "<the window's size and place, base64>" }
```

A tab on a video stores the video, its playlist if any, and where it was (`at`). Any other tab stores its section.
Only the current tab loads at start, paused; the others wait until they are looked at.

## `notes.json`

`~/.local/share/glasstube/notes.json` (`src/notes/Notes.cpp`):

```json
{ "version": 1,
  "notes": [ { "id": "…", "time": 6.2, "text": "Linus Torvalds, Helsinki, 1991.", "tags": ["history"], "color": 4,
               "made": 1795000000, "changed": 1795000000,
               "video": { "id": "rrB13utjYV4", "title": "Linux in 100 Seconds", "channel": "Fireship", "channelId": "…", "seconds": 161 } } ] }
```

`time` is the moment in the video, in seconds. `color` is 0 to 7: yellow, orange, red, pink, purple, blue, teal,
green. `made` and `changed` are seconds since 1970.

## `transcripts/`

`~/.local/share/glasstube/transcripts/`, one file per kept transcript, named `<video id>.<language>.json`
(characters other than letters, digits and `-` in the language become `_`):

```json
{ "id": "AlWgZhMtlWo", "title": "Introducing Steam Deck", "channel": "Valve", "channelId": "…", "seconds": 120,
  "language": "en", "languageName": "English", "note": "", "tags": [], "saved": "2026-11-27T10:12:00",
  "cues": [ [0.0, 3.2, "This is Steam Deck"], [3.2, 6.9, "a fully featured gaming PC"] ] }
```

Each cue is `[start, end, text]`, in seconds. `note` and `tags` are what you gave it on the Transcripts page.

`groups.list` in the same folder holds the groups, in their order:

```json
[ { "id": "…", "name": "Linux", "keys": ["rrB13utjYV4.en", "AlWgZhMtlWo.en"] } ]
```

A key is a transcript's file name without `.json`. The same key may be in several groups.

## `comments/`

`~/.local/share/glasstube/comments/`, one file per saved comment section, named `<video id>.json`:

```json
{ "id": "rrB13utjYV4", "title": "Linux in 100 Seconds", "channel": "Fireship", "channelId": "…",
  "saved": "2026-11-27T10:15:00", "whole": false,
  "comments": [ { "id": "…", "author": "@someone", "text": "…", "age": "4 years ago", "likes": "1.2K",
                  "photo": "https://yt3.ggpht.com/…", "replyCount": "12 replies",
                  "replies": [ { "id": "…", "author": "@other", "text": "…", "age": "…", "likes": "" } ] } ] }
```

`whole` is true when the entire section was saved, not the first part of it. `likes` and `replyCount` are text as
YouTube shows them. Comments are in YouTube's order, best first, with each one's replies inside it.

## `notifier.json`

`~/.local/share/glasstube/notifier.json`: `{"ready": true, "seen": ["<video id>", …]}`. These are the videos
already announced, so none is announced twice; `ready` is false until the first look has noted what was there
before notifications were turned on.

## `glasstube.ini`

The settings: Qt's INI format, one key per setting. Every key, with its type and default, is in the Settings
reference on the website, which is made from `src/settings/Settings.h` each time the site is built.

## Made-up content

With `--sample`, transcripts and comments go to `transcripts-sample/` and `comments-sample/` instead, and
`library.json` and `session.json` are neither read nor written, so trying things never mixes with what you kept.

# Downloads

A download is yt-dlp run as a program, once per video, with arguments built from the options you chose.
`src/downloads/` holds the options and their arguments (`DownloadOptions`), the running download (`Download`,
in `Downloader.cpp`), the dialog (`DownloadDialog`) and the page (`DownloadsPage`, `DownloadRow`).

## The arguments

`DownloadOptions::arguments(id)` always passes:

```
--newline --no-playlist --no-warnings --no-colors --progress
--progress-template "download:GT|%(progress.downloaded_bytes)s|%(progress.total_bytes)s|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.eta)s"
--print "before_dl:FILE|%(filename)s" --print "after_move:DONE|%(filepath)s" --no-simulate
-P <folder> -o <name> … -- https://www.youtube.com/watch?v=<id>
```

The file name says what is in it: `<title> [<id>] 1080p VP9 mp4.mp4`, `<title> [<id>] audio opus.opus`, with
` cut` added when sponsors were cut out. Titles are cut at 150 bytes.

GlassTube reads yt-dlp's standard output line by line. A line starting with `GT|` is progress: bytes done, total
(or its estimate), speed and time left. `FILE|` names the file being written, and `DONE|` the finished file after
merging and moving. This way nothing depends on the wording of yt-dlp's own messages.

Then, by option:

| Option | Arguments |
|---|---|
| Video, up to a height | `-f "bv*[height<=H]+ba/b[height<=H]/b"` and `-S res:H`; with no height, the best |
| A codec (AV1, VP9, H.264) | `-S vcodec:av01`, `vp9` or `h264`; without one, the container's own: `-S ext:mp4:m4a` or `ext:webm:webm` |
| Container MP4, MKV | `--merge-output-format <c> --remux-video <c>` |
| Container WebM | WebM streams first: `-f "bv*[ext=webm]+ba[ext=webm]/…"`, `--merge-output-format webm/mkv` |
| Sound only | `-f "bestaudio[ext=m4a]/bestaudio/best"` (`webm` for formats other than M4A), `-x --audio-format <f> --audio-quality 0` |
| Subtitles | `--sub-langs <codes>`, `--write-subs` and/or `--write-auto-subs` (automatic ones carry `·auto` in GlassTube), `--embed-subs` when embedding |
| Title, channel, chapters | `--embed-metadata --embed-chapters` |
| The picture as cover | `--embed-thumbnail`, except into WAV or WebM, which cannot hold one |
| The picture as a file | `--write-thumbnail --convert-thumbnails jpg` |
| Cut sponsors | `--sponsorblock-remove sponsor,selfpromo` |
| Speed limit | `--limit-rate <bytes per second>`, per download |

Sound-only M4A and Opus keep YouTube's own stream, so nothing is converted; MP3, FLAC and WAV are converted by
ffmpeg. Embedding subtitles alone writes no separate subtitle files.

## Running

- Downloads wait in line and **at most `downloads/atOnce` run at a time** (default 2, 1 to 8), oldest first. A
  running one counts while it downloads and while it merges or converts; when it finishes, pauses or fails, the
  next one starts (`Library::pump`).
- **Pausing** ends yt-dlp gently (SIGTERM). Resuming starts it again with the same arguments, and yt-dlp
  continues from the `.part` files it left.
- **Removing** an unfinished download deletes its `.part` and `.ytdl` files, which GlassTube tracks as `partial`.
  A finished file is never deleted this way.
- A video you downloaded **plays from the file**, wherever you open it, before any lookup on the network.

Each download and its options are kept in `library.json` ([formats](formats.md)), so the list, and what was
unfinished, survive a restart.

## Adding many

**Add links…** on the Downloads page takes links, one per line. A playlist adds all its videos, read with
`yt-dlp --flat-playlist`. They use the options of the last download.

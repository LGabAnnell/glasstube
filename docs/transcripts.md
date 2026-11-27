# Transcripts

A transcript is a video's captions read as text. `src/transcripts/` shows them beside the player
(`TranscriptPanel`), keeps them on disk (`Transcripts`), and lists, searches and exports the kept ones
(`TranscriptsPage`, `TranscriptMenu`).

## Where the text comes from

The captions a video offers come with its yt-dlp lookup ([playback](playback.md)): written ones under
`subtitles`, YouTube's speech recognition under `automatic_captions`, each with an address on
`youtube.com/api/timedtext`. GlassTube does not ask yt-dlp to download them. It fetches that address itself
(`YouTube::captions`), with two changes:

- `fmt=srv3`, YouTube's own caption format, which has word timings and the styling the player draws
  (`src/captions/TimedText`);
- `tlang=<code>` when a translation is wanted. YouTube translates any track into any language it offers.

If the address is somewhere else, or the answer is not captions, `yt-dlp` runs once as a program to write the
track instead. Answers in WebVTT are read by `YouTube::parseVtt`, ported from `ytsubs.py`, which removes the
rolling duplicates automatic captions repeat from one cue to the next.

A transcript is then a list of cues, `[start, end, text]` in seconds.

### Choosing a language

`YouTube::bestTranscript` ranks what is offered. With no language asked for: a written English track, then any
written track, then the automatic one in the spoken language (`-orig`), then automatic English, then the rest.
With a language asked for (`transcripts/language`): that language first, preferring written over spoken over
translated.

## Beside the player

`TranscriptPanel` is a list of cues. A click seeks the video to that cue. The player tells the panel its
position, and the panel highlights the current cue and scrolls it to the middle, unless the pointer is over the
list or a filter is typed. The filter hides lines that do not contain it, without case.

Copying and saving go through `YouTube::render(cues, format)`: plain text, text with times, SubRip or WebVTT.

## Keeping

`Transcripts` (a singleton) holds every kept transcript in memory and writes each to its own file:
`~/.local/share/glasstube/transcripts/<video>.<language>.json` ([formats](formats.md)). Groups are in
`groups.list` in the same folder. A transcript is kept:

- from the panel, with **Keep in Transcripts**;
- from a card's menu, **Save transcript**, which looks the video up without opening it;
- from **Add links…** on the Transcripts page: any text with YouTube links or playlists. Playlists are expanded
  with `yt-dlp --flat-playlist` (at most 500 videos);
- automatically, with `transcripts/automatic` on: 20 seconds into a video that has captions, its transcript is
  kept quietly, if it was not already.

Fetching without opening is a queue (`Transcripts::fetch`): one video at a time, each given two minutes before it
counts as failed, and stoppable from the page.

## Search

`Transcripts::search(text)` splits the text into words and, for each kept transcript, returns at most one hit:

1. the whole transcript, when every word is in its title, channel, note or tags;
2. otherwise the first line where every word appears, in that line or running on into the next one, since
   automatic captions break sentences anywhere.

Matching ignores case. With no words, every transcript is a hit. The page shows hits as the transcript, opened
at that line.

## Export

`Transcripts::markdown` writes a transcript as Markdown: its title, channel, a link, the note as a quote, and
every cue as a list item whose time links to that second of the video. The page also exports a group or every
transcript, to one file (text, text with times, Markdown or SubRip) or to one file each.

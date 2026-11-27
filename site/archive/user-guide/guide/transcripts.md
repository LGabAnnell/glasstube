---
title: Transcripts
description: Read a video as text beside the player, keep transcripts on your disk, and search every one you kept.
---

## Beside the video

Open the **Transcript** tab next to the player. Every line starts with its moment: click a line and the video
plays from there. As the video plays, the line being spoken is lit and the list scrolls to keep it in view,
unless your pointer is over the list.

![The Transcript tab beside Valve's Introducing Steam Deck, searched for “deck”.](../../../assets/shots/transcript-panel.jpg)

Type in **Search transcript** to show only the lines with those words. Clear it to see them all again.

The language box at the top picks the transcript: one the channel wrote, or one generated from speech. Where a
video does not offer a language, YouTube can translate one.

### Copy and save

- **Copy** puts the transcript on the clipboard. Turn on the clock button to include the times.
- **Save transcript…** writes it to a file: plain text, text with times, SubRip (`.srt`) or WebVTT (`.vtt`).

## Keeping transcripts

A kept transcript is a file on your disk, in `~/.local/share/glasstube/transcripts/`. It stays readable and
searchable when you are offline and after the video is gone. There are four ways to keep one:

- the **Keep in Transcripts** button in the Transcript tab, while watching;
- **Save transcript** when you right-click any video in a list;
- **Add links…** on the Transcripts page: paste YouTube links or playlists, one per line, and GlassTube keeps their
  transcripts without opening the videos;
- **Keep the transcript of everything I watch**, in the Transcripts page's menu, to keep them all as you go.

## The Transcripts page

Open **Transcripts** in the sidebar. Kept transcripts are listed on the left, latest first; the one you pick opens
on the right, where you can play it, give it tags and a note, or find a word in it with **Find in this
transcript**. A double-click on a line plays the video from there.

### Search every transcript

The box at the top, **Search in every transcript**, finds the lines that contain all of your words across every
transcript you kept, and shows each line with its video and moment.

### Groups

Groups keep transcripts together in an order of their own, a playlist's for example. Make one with **New group…**,
add transcripts with **Group…**, move them up and down, and **Play all** to watch the group in order. A transcript
can be in more than one group.

### Export

- **Export…** writes the open transcript, in the same formats as the Transcript tab.
- **Export group…** writes a whole group to one file.
- From the menu, **Export all in one file…** or **Export as separate files…**.

Whole-group and all-in-one exports can be one text file, one text file with times, Markdown with links back to
each moment, or SubRip subtitles.

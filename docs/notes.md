# Notes

A note is a few words pinned to a moment of a video. `src/notes/` keeps them (`Notes`), shows the current video's
beside the player (`NotesPanel`) and on its seek bar, edits them (`NoteEditor`) and lists all of them
(`NotesPage`).

## A note

| Field | What |
|---|---|
| `time` | The moment, in seconds |
| `text` | What you wrote |
| `tags` | Its tags |
| `color` | One of eight: yellow, orange, red, pink, purple, blue, teal, green |
| `made`, `changed` | When, in seconds since 1970 |
| `video` | Enough of the video to list it without asking YouTube: id, title, channel, length |

All notes are in one file, `~/.local/share/glasstube/notes.json` ([formats](formats.md)). Changes are written
400 ms after the last one, so typing never waits on the disk.

## Writing one

<kbd>N</kbd>, or **New note** in the Notes tab, opens `NoteEditor` at the current moment. <kbd>N</kbd> works
wherever the video is: from picture in picture it goes back to the page first, and it leaves full screen.

- The time button sets the moment to what is playing now, so a note can be started and then placed.
- A new note takes the color of the last one (`notes/color`).
- With **Pause while I write** on (`notes/pause`, the default), the video pauses while the editor is open.
- <kbd>Ctrl</kbd>+<kbd>Enter</kbd> saves.

Tags come from two places, combined without repeats: words written as `#tag` in the text (`Notes::tagsIn`: a
`#` at the start or after a space, then a letter, digit or `_`, then those or `-`, and not starting with a digit),
and the tags field, separated by commas or spaces, with or without `#` (`Notes::parseTags`).

## On the seek bar

Each note of the playing video is a small flag on the seek bar in its color (`WatchPage::showMarks`). With the
pointer within 5 pixels of one, the preview above the seek bar shows its text, or its tags when it has no text.

## All notes

`NotesPage` lists every note, grouped by video, latest first or by channel. It narrows them by:

- words, with **Search notes**: every word must be in the note's text, tags, video title, channel or color name
  (a leading `#` is ignored);
- tags, from the row of tags in use, most used first (`Notes::tags`): a note must have all that are chosen;
- colors, from the row of colors.

What is shown can be copied, or exported as Markdown or plain text.

## Export

`Notes::markdown` writes one section per video, its channel in italics, then one line per note: the moment as a
link to that second of the video, the color's name, the text, and the tags as code.

```markdown
## Linux in 100 Seconds

*Fireship*

- **[0:06](https://www.youtube.com/watch?v=rrB13utjYV4&t=6s)** · Purple: Linus Torvalds, Helsinki, 1991. `#history`
```

`Notes::plain` writes the same as plain text.

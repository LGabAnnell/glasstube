# SponsorBlock and dislikes

Two community services add to what YouTube gives: [SponsorBlock](https://sponsor.ajay.app) marks the parts of
videos that are sponsors, intros, reminders to subscribe and so on, and
[Return YouTube Dislike](https://returnyoutubedislike.com) estimates dislike counts. SponsorBlock lives in
`src/sponsorblock/`; dislike counts are one call, `YouTube::dislikes`.

## Looking parts up

For each video, `SponsorBlock::segments` asks `GET /api/skipSegments/<prefix>`, where the prefix is the first 4
hex digits of the SHA-256 of the video id. The server answers with the parts of every video whose hash starts the
same way, and GlassTube keeps those of its own video. So the server never learns which video is playing. The
request names every category GlassTube knows and the action types `skip`, `mute` and `poi`.

## Categories and what is done with them

Each category has an action, chosen in the player's settings menu under SponsorBlock and kept as
`sponsorblock/<category>`: 0 **off**, 1 **mark** (shown on the seek bar only), 2 **ask** (a skip button),
3 **skip** (automatically). A highlight can be asked about but never skipped to on its own.

| Category | Seek-bar color | Default |
|---|---|---|
| `sponsor` Sponsor | green `#00d400` | skip |
| `selfpromo` Self-promotion | yellow `#ffff00` | skip |
| `interaction` Subscribe reminder | purple `#cc00ff` | ask |
| `intro` Intro | cyan `#00ffff` | ask |
| `outro` Credits | blue `#0202ed` | ask |
| `preview` Preview or recap | `#008fd6` | ask |
| `music_offtopic` Non-music section | orange `#ff9900` | skip |
| `filler` Filler | violet `#7300ff` | mark |
| `poi_highlight` Highlight | pink `#ff1684` | ask |

## During playback

`SponsorSkipper` follows the video's position:

- **Skip**: on entering a part, the video jumps to its end, and **Skipped: Sponsor · Undo** is offered for 5
  seconds. Undo goes back and leaves that part alone. Playing a part again from before it skips it again, unless
  it was undone.
- **Ask**: while inside the part, **Skip: Intro** is offered; <kbd>Enter</kbd> takes it.
- **Mute** parts (a type of their own) mute the sound while inside them, when their category is set to ask or
  skip.
- A **highlight** is offered once, in the first 10 seconds, as **Jump to highlight (3:12)**, for 8 seconds.
- Parts end 0.3 seconds early, so a skip never lands just before the end of one.
- Nothing is skipped while you drag the seek bar.

## Giving back

Every call in `SponsorContrib` is something you did; nothing is sent on its own.

- **Marking a part**: <kbd>;</kbd> starts a part where the video is, the next <kbd>;</kbd> ends it. The part
  panel lets you adjust the ends and pick a category, says why a part cannot be sent as it is, links to
  [SponsorBlock's guidelines](https://wiki.sponsor.ajay.app/w/Guidelines), and sends it
  (`POST /api/skipSegments`). Before the first submission, a note explains that submissions are public. A part
  just sent is in effect at once, before the server has it.
- **Voting** on parts others marked: `POST /api/voteOnSponsorTime`, up or down; also for changing a part's
  category. Votes are kept as `sponsorblock/votes/<part id>`.
- **Your name** on the leaderboard: `POST /api/setUsername`.
- **Your numbers** (parts, views, minutes saved, reputation): `GET /api/userInfo`.

Submissions carry a private id, made once at random (36 letters and digits, `sponsorblock/userID`). SponsorBlock
publishes only its public id: the private id hashed with SHA-256 5000 times, each round hashing the hex of the
last. GlassTube computes the same hash (`SponsorContrib::publicId`) to ask for your numbers, so the private id
only travels when you submit or vote.

The tests never touch the real server: `GLASSTUBE_SPONSORBLOCK` points them at a local one.

## Dislike counts

With `ryd/enabled` on (the default), the watch page asks Return YouTube Dislike for the video
(`GET https://returnyoutubedislikeapi.com/votes?videoId=<id>`) and shows its likes and dislikes. Unlike
SponsorBlock, this request names the video.

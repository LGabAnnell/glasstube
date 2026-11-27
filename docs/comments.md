# Comments

`src/comments/` shows a video's comments beside it (`CommentsPanel`), threads the replies (`ReplyTree`), lets you
write (`Composer`), saves whole sections to disk (`CommentArchive`) and shows saved ones (`SavedCommentsView`,
`MyCommentsPage`). Everything YouTube-side goes through the engine.

## Loading

The engine's `metadata` answer for a video carries its comments **key**, a continuation token. `comments` with a
key returns a page of comments and the key of the next page. An empty key means comments are turned off.

`CommentsPanel` loads pages as you scroll. YouTube's two orders, **Top** and **Newest**, are two different keys.
The other three, **Oldest**, **Most liked** and **Most replies**, are sorts of what is loaded, so the panel first
loads at least eight more pages to have something worth sorting. Oldest reads the "4 years ago" texts back into
an age (`CommentArchive::ageSeconds`).

## Searching

The search box splits into words; a comment matches when it has all of them, ignoring case. A word starting with
`@` must be in the author's name; other words may be in the text or the name. A thread whose replies match but
whose first comment does not is shown with its replies opened at the match. The count says how many of how many
match, "loaded so far" while more pages remain.

## Threads

YouTube gives a comment's replies as one flat list in which people name each other with `@`. `ReplyTree` rebuilds
the conversations from those names: two people answering each other stay together on one level, and someone new
who joins in gets a thread of their own under the reply they answered.

## Timed comments

A comment that names a moment ("1:23", "at 4:05") has those times (`CommentItem::times`). The panel collects them,
sorted, as **timed comments**:

- **Timed** in the panel keeps only those, and follows playback, marking the one about the current moment;
- **Comments over the video** (<kbd>Shift</kbd>+<kbd>C</kbd>, `comments/over`) shows each one over the picture
  when the video reaches its moment.

## Writing

`Composer` is a text box that opens into Cancel and Post (<kbd>Ctrl</kbd>+<kbd>Enter</kbd> posts,
<kbd>Esc</kbd> cancels), and offers to insert the video's current time. Unsent words are kept as a draft in
`library.json`, under the video or comment they answer, so closing the page loses nothing.

Posting calls the engine's `commentCreate` or `commentReply`; liking, `commentLike` and `commentDislike`;
deleting, `commentDelete`. The engine has no way to edit a comment, so **Edit** asks first, then posts the new
text and deletes the old comment. Until the comments are loaded again, your new comment is shown as written
(`ownComment`).

Everything written from GlassTube is listed in `library.json` (`written`) and shown on the Comments page under
**Written by you**, with links back to each video.

## Saving a section

`CommentArchive` saves a comment section, whole or in part:

| Option | Meaning |
|---|---|
| `from`, `to` | Which top-level comments, counting from 1; `to` 0 means to the end |
| `replies` | Whether to fetch replies |
| `repliesEach` | At most this many replies per comment; 0 means all |
| `file` | Also write it to this file |

Jobs run one after another. Comments come in YouTube's order, about 40 a second, replies more slowly, since each
thread's replies are a request of their own. A page that fails is asked for again after a growing pause
(1.2 or 1.5 seconds times the attempt), and stopping keeps what has arrived. The result is
`~/.local/share/glasstube/comments/<video>.json` ([formats](formats.md)), with `whole` true only if the entire
section came.

`CommentArchive::write` exports a saved section by the file's extension: `.txt`, `.md`, `.csv` or `.json`.

## Saved sections

The Comments page lists saved sections. `SavedCommentsView` opens one as a table that searches the same way as
the panel, sorts by any column, and exports all of it or only what the search shows.

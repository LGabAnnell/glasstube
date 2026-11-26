# Contributing

Thank you for wanting to help. This page says how the code is written and how to send a change.

## Before you start

Build it ([docs/building.md](docs/building.md)) and run the tests ([docs/testing.md](docs/testing.md)).
`build/bin/glasstube --sample` gives you the whole interface with made-up content and no network.
[docs/architecture.md](docs/architecture.md) tells you where things are.

## How the code is written

**Readable first.** Someone who has never seen the code should be able to follow a function from its name
and its first lines.

- A function does one thing and fits on a screen: aim for 40 lines. More than 60 needs a reason written
  next to it.
- Return early instead of nesting. Three levels of indentation inside a function is a lot.
- Names say what a thing is, in the words of the subject: `Playlist`, `Note`, `SponsorSegment`,
  `downloadFolder()`, not `data`, `info2` or `doStuff()`.
- One class per file, named after the class. A small type that only exists for one class may share its
  file.
- A new file goes into the folder of its subject (`notes/`, `comments/`, ...), not into a folder for its
  kind.
- Settings are read and written through `Settings::...`, never by key string. A new setting gets a line
  in `settings/Settings.h` with a comment.
- No style sheets and no fixed colors except over video; see [the decisions](docs/decisions.md).

**Comments say why.** The code already says what it does. A comment is for what the code cannot say: the
reason for an odd choice, what a number stands for, what would break if it changed. Every class has one
line above it saying what it is for.

**Write plainly**, in comments, interface text and documents: short sentences, the words people use, no
em dashes (use a colon, a comma or a full stop).

**Style is the formatter's job.** Run `tools/format.sh` before committing; `tools/lint.sh` reports long
functions, clang-tidy findings and em dashes.

## Sending a change

1. One subject per change. Behavior changes and clean-ups go in separate commits.
2. Add or update a test for what you changed, and run the suites that cover it.
3. Write the commit message for someone reading the history in a year: what changed and why, in plain
   sentences.
4. Open a pull request saying what to look at and how you tested it.

## Licence

By contributing you agree that your contribution is under the [MIT licence](LICENSE), like the rest of
GlassTube's own code.

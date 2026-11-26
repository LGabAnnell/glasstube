# The 2026 clean-up

Before GlassTube was published, its code was reorganised so that a newcomer can find their way around,
change it with confidence and want to contribute. Behavior did not change; every test suite passed after
every step, and each step is its own commit.

## What changed

| | Before | After |
|---|---|---|
| Folders | by kind (app, data, dialogs, services, watch, widgets) | by subject (captions, comments, notes, player, sponsorblock, youtube, ...) |
| Classes hidden inside `.cpp` files | 41, 26 of them in three page files | 5, each a private helper of its file |
| Functions longer than 80 lines | 30 (the longest 242) | none (the longest 77) |
| Functions longer than 60 lines | 67 | 23 |
| Functions longer than 40 lines | 129 | 95 |
| Functions with a cyclomatic complexity over 20 | 47 | 25 |
| Settings read by key string at the place of use | 34 keys, 15 places opening the file themselves | none: `settings/Settings.h` names all of them |
| Licence, README, guides | none | MIT, README, building, architecture, engine, testing, settings, decisions, contributing |
| Running the tests | scripts with one machine's paths | `tests/run.sh` and `ctest`, anywhere |

Along the way the clean-up found and fixed a few real problems: the download folder had three different
defaults depending on where it was read; one test depended on what the tests before it left behind; the
settings page showed the wrong choice for "When I leave a playing video"; and the clip the tests need was
not in the repository.

## How it was done

1. Tooling: `.clang-format` (KDE's style), `.clang-tidy`, `tools/format.sh`, `tools/lint.sh`, SPDX headers.
2. Folders by subject, then one class per file, with the includes each file needs.
3. Domain concepts: typed settings; `Video`, `Comment` and friends in `model/`; one home for helpers that
   had been written several times (file names, rounded pictures, the floating panel over the video,
   network requests, the loading line).
4. Long functions split into named steps, the longest first.
5. A line above every class saying what it is for; comments that give reasons.
6. Test fakes in `tests/support`, a portable runner, CTest.
7. The documents in `docs/`.

## What is left

These functions are still longer than 60 lines. Most build a small screen in one go and read top to
bottom; a few (`EndScreen::paintEvent`, `ShortFace::paintEvent`, `CommentItem::addReply`,
`ChannelIndex::get`, `parseWebm`) would gain from being split like the others were:

`NotesPage::fill`, `CommentItem::addReply`, `EndScreen::paintEvent`, `ShortFace::paintEvent`,
`VideoView::contextMenuEvent`, `MainWindow::buildActions`, `ChannelIndex::get`, `CardPreview::start`,
`ShortsView::more`, `DownloadsPage::addLinks`, `parseWebm`, `MainWindow::follow`, `Transcripts::next`,
`ShortsPool::subscriptions`, `BellMenu::BellMenu`, `NoteRow::NoteRow`, `SaveMenu::fill`,
`SignInDialog::SignInDialog`, `CommentsPanel::rebuild`, `DownloadRow::DownloadRow`, `BellMenu::load`,
`PictureFolder::PictureFolder`, `Composer::Composer`.

`tools/lint.sh` lists them, and anything new that grows past the limits.

Bigger moves that were left for later, because they change how parts talk to each other rather than how
they read:

- `PlayerOverlay` (about 1,200 lines) and `WatchPage` (about 1,600) are still large classes. Their controls bar,
  seek preview and side panels could become classes of their own.
- `features_test` covers many subjects in one program; splitting it by subject needs a shared fixture.
- The pages for made-up content (`pages/sample`) and for YouTube (`pages/youtube`) are parallel
  hierarchies; one page per section that takes its content from either source would halve them.

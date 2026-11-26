# Clean-up plan

GlassTube grew fast. This plan makes it a codebase a newcomer can find their way around, change with
confidence and want to contribute to. Behaviour does not change at any stage, and every test suite has
to pass before a stage is committed.

## What was measured (before)

- About 37,000 lines in 129 C++ files, plus the Kotlin engine bridge and one Python helper.
- 1,699 functions: 129 longer than 40 lines, 30 longer than 80, the longest 242 lines
  (`TimedText::paintWindow`, cyclomatic complexity 95).
- 41 classes hidden inside `.cpp` files; `Pages.cpp`, `LivePages.cpp` and `ToolPages.cpp` hold 26 of them.
- `services/YouTube.h` mixes four subjects: video details, links, SponsorBlock and thumbnails.
- 34 settings keys written as strings at the place they are used, and 15 places that open the
  settings file themselves.
- About 1.5 % of lines are comments, and there was no README, licence or contributor guide.

## Rules the code follows afterwards

- A function does one thing and fits on a screen: aim for 40 lines, never more than 60 without a reason
  written next to it.
- Return early instead of nesting; three levels of indentation inside a function is a lot.
- Names say what something is in the words of the domain: `Playlist`, `Note`, `SponsorSegment`,
  not `Data`, `Info2` or `m_x`.
- One class per file, named after the class. Small helper types may share a file with their owner.
- Comments explain why something exists or why it is done this way; the code itself says what.
- Style is the formatter's job (`.clang-format`, KDE style). Readability checks are `tools/lint.sh`.
- No em dashes anywhere, in code, comments, interface text or documents.

## Stages

1. **Tooling and licence.** `.clang-format`, `.clang-tidy`, `.editorconfig`, `tools/format.sh`,
   `tools/lint.sh`, MIT `LICENSE`, SPDX headers, the code formatted once.
2. **Folder layout and one class per file.** Folders by subject instead of by kind of widget;
   the page collections and `YouTube.h` taken apart.
3. **Domain concepts.** Typed settings in one place; the model types (`Video`, `Comment`, ...) out of
   `Sample.h`, which keeps only the made-up content; repeated little helpers gathered.
4. **Short, focused functions.** The long functions split into named steps, worst first:
   captions, player overlay, watch page, pages, cards, services.
5. **Prose.** A short header per file saying what it is for; comments rewritten to give reasons.
6. **Tests.** `features_test` (almost 2,000 lines) split by subject, shared helpers and fake servers in
   `tests/support`.
7. **Documentation.** README, architecture, building, testing, the engine, settings, contributing and
   the decisions behind the less obvious choices.

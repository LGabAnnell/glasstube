# Testing

The tests drive the real application: they open windows, click, scroll, play video and take
screenshots. To keep that off your screen, every test program runs inside a KWin of its own that draws
nothing visible (`kwin_wayland --virtual`), in its own D-Bus session, with settings, data and caches in a
private folder that is deleted afterwards. Your own GlassTube, its settings and its sign-in are never
touched.

## Running them

```sh
ctest --test-dir build -LE network        # everything that needs no network, a few minutes
ctest --test-dir build -L network         # the tests that talk to YouTube (and SponsorBlock, yt-dlp)
tests/run.sh features_test                 # one program
tests/run.sh features_test notesAndLengths # one test in it
```

`tests/run.sh` needs `kwin_wayland` and `dbus-run-session`. It makes `build/sample.mp4` when it is missing.
Other knobs: `GLASSTUBE_SHOTS=dir` keeps the screenshots the tests take, `KEEP=1` keeps the private
folder, `BUILD=dir` for a build elsewhere, `TIMEOUT=seconds`.

When pictures seem slow, run the app with `GLASSTUBE_THUMBS_TRACE=1`: every thumbnail is logged
when it is asked for, sent, received (and whether from the disk cache) and decoded, with the queues
at that moment. If they all arrive quickly and the cards still look empty, the wait is in drawing,
not in the network.

## The programs

| Program | What it covers | Network |
|---|---|---|
| `player_test` | Playing, the controls, keys, captions, picture in picture, zoom and colors, screenshots, downloads | only with `GLASSTUBE_NET=1` |
| `features_test` | Shorts, comments and threads, notes, transcripts, SponsorBlock (against a fake server), notifications (against a fake desktop), playlists, tabs, settings | no |
| `layout_test` | Every page at many window sizes, from 360 px wide to 3440; screenshots of each | no |
| `motion_test` | Animations: frame pacing while scrolling, springs, nothing left running | no |
| `captions_test` | YouTube's caption format drawn as youtube.com draws it | no (needs caption files, see below) |
| `engine_test` | The engine and yt-dlp for real: feeds, channels, Shorts, streams, decoding on the graphics card | yes |

`tests/support/` has the fakes: a notification service (`FakeDesktop`) and a SponsorBlock server
(`FakeSponsorBlock`) that records what it was sent. Nothing a test does may reach the real SponsorBlock,
or any account.

## Captions against youtube.com

`captions_test` compares with caption files of one video that uses every feature of YouTube's format.
Fetch them once and point the test at them:

```sh
mkdir -p ~/glasstube-subs/subs && cd ~/glasstube-subs/subs
yt-dlp --skip-download --write-subs --sub-langs "en.*" --sub-format srv3 -o "%(id)s" https://youtu.be/8Oos6D4_Bjo
GLASSTUBE_SUBS=~/glasstube-subs/subs QT_QPA_PLATFORM=offscreen build/bin/captions_test
```

`tests/nested/captions_reference.py ~/glasstube-subs` lays the same frames out in Chromium with
youtube.com's styles, to compare pictures by eye.

## Looking at the real thing

Tests use KWin without its effects. To see the glass and blur as on your desktop, without opening a window
on it:

```sh
tests/look.sh shot.png wallpaper.jpg --screen watch
```

## Memory errors

Build the tests with AddressSanitizer in a separate folder and run them the same way:

```sh
cmake -B build-asan -G Ninja -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address
cmake --build build-asan --target player_test features_test
ASAN_OPTIONS=detect_leaks=0 BUILD=build-asan tests/run.sh features_test
```

Leak detection is off because Qt and Mesa keep memory until the process ends.

## Writing a test

- Drive the app as a user would where you can: `QTest` clicks and keys on the real widgets.
- Give every new screen a screenshot (`shot(u"name"_s)`), and look at it.
- A test sets up the state it checks; it does not rely on what the tests before it left.
- Anything that would act for an account (posting, liking, subscribing) is tested against a fake, or not
  at all.

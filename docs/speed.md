# How the speed numbers were measured

Measured on 2026-11-26 on one computer: Intel Core i5-12400F, NVIDIA GeForce RTX 3070, 15 GB RAM, Ubuntu 26.04,
on a home connection. The browser is Helium 0.20.1.1 (Chromium 156) with its built-in ad blocker on, which helps
youtube.com rather than GlassTube.

## Method

`tools/showcase/speed-runs.sh` starts each app cold and signed out in a hidden KWin at 1600x1000, three times per
task, alternating which app goes first so a slow moment of the connection does not land on one app only:

- the browser with a new, empty profile (`tools/showcase/bench.sh browser`)
- GlassTube with empty settings, data and cache folders (`tools/showcase/bench.sh glasstube`)

Both are given the same address on the command line. The screen is recorded at 30 frames a second from just
before the app is started, and every time below is from the start of the app.

- **Search**: `https://www.youtube.com/results?search_query=blender+open+movie`. The time is when the screen last
  changed, after which every frame stays the same: the results and their pictures are all there
  (`tools/showcase/timing.py`). Checked by eye against contact sheets.
- **Video**: `https://www.youtube.com/watch?v=aqz-KE-bpKQ&t=60` (Big Buck Bunny). The time is the first frame of the
  film on screen, not a cover picture or a spinner, read by eye from strips of the video area every tenth of a
  second (`tools/showcase/strip.py`).

## Results

| Task | Run | GlassTube | youtube.com |
|---|---|---|---|
| Search | 1 | 2.57 s | 6.63 s |
| Search | 2 | 2.33 s | 6.90 s |
| Search | 3 | 2.57 s | 6.90 s |
| Video | 1 | 3.2 s | 6.6 s |
| Video | 2 | 3.4 s | 5.5 s (then the player restarted; steady from 7.6 s) |
| Video | 3 | 3.3 s | 5.5 s (then the player restarted; steady from 6.9 s) |

Medians: search 2.6 s against 6.9 s; first frame of a video 3.3 s against 5.5 s.

Not measured against youtube.com: moving to the next Short, because the hidden desktop has no way to press a key
in the browser.

## Second measurement (26 November, evening): GlassTube themed

The first GlassTube runs had empty settings, which also left out the desktop's theme files, so it drew
with Qt's fallback style and light-theme icons. The runs were repeated with GlassTube given the desktop's
Kvantum theme, colour scheme and Fluent-dark icons (theme files only: its own data and cache still empty,
settings empty but for `glass=100`), the browser as before. Same method, same machine.

| Task | Run | GlassTube | youtube.com |
|---|---|---|---|
| Search | 1 | 2.47 s | 7.60 s |
| Search | 2 | 2.73 s | 6.53 s |
| Search | 3 | 3.57 s | 6.70 s |
| Video | 1 | 3.2 s | 4.6 s (then the player restarted; steady from 6.1 s) |
| Video | 2 | 3.1 s | 4.6 s (then the player restarted; steady from 5.7 s) |
| Video | 3 | 3.2 s | 6.3 s (the cover picture first, from 4.1 s) |

Medians: search 2.7 s against 6.7 s; first frame of a video 3.2 s against 4.6 s. These are the numbers the
advert uses; its race shows search run 2 (GlassTube) and run 3 (youtube.com), the median runs.

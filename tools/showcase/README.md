# Showcase recordings

Tools that record GlassTube for its showcase (the advert, screenshots), each in a hidden KWin with your
effects and themes, and never on your screen. Build the scene player first: `cmake --build build --target showcase`.

| Tool | What it does |
|---|---|
| `signin.sh` | Signs a separate profile (`~/.local/share/glasstube-showcase`) in to a YouTube account, so recordings never show yours. Prints a code for youtube.com/activate; no window opens. |
| `scene.sh SCENE OUT.mp4` | Records one scene of `showcase.cpp` (`home`, `glass`, `player`, `sponsor`, `comments`, `transcript`, `notes`, `picture`, `shorts`, `downloads`, `still`, ...). `SIGNED=1` uses a private copy of the showcase profile; `SCALE`, `SCREEN`, `WINDOW`, `THEME`, `ICONS`, `WALL` change the look. |
| `scenes.sh`, `stills.sh` | Several scenes or stills in a row. |
| `record.py`, `encode.py`, `wall.py` | The recorder (KWin's ScreenShot2 at 30 fps), the encoder (draws the pointer back in, or writes its path as JSON), the wallpaper. |
| `bench.sh`, `speed-runs.sh`, `timing.py`, `strip.py` | Cold-start timings of GlassTube against youtube.com in a browser. |
| `mem.sh`, `mem.py` | Memory (PSS of the app and everything it started) while playing a video, for both. |

Nothing a scene does is sent to the account: history is paused, and scenes only look (no likes,
subscriptions, comments or votes). Run one session at a time: each is a full compositor on the GPU.

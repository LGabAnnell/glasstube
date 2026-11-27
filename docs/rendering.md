# Glass, theme and motion

GlassTube has no look of its own. The Qt style draws its widgets, the color scheme colors them, the icon theme
gives their icons, and KWin blurs the desktop behind them. What GlassTube adds is in `src/theme/`: how
translucent each layer is, sizes that follow the font, and motion that follows the desktop's animation speed.

## A translucent, blurred window

`Glass::install(window)` (`src/theme/Glass.cpp`) runs once per top-level window, before it is first shown:

1. If the compositor offers no blur (no KWin, or the off-screen platform the tests use), the window stays solid
   and nothing else happens.
2. The window is polished first. A translucent **Kvantum** theme turns on `Qt::WA_TranslucentBackground` itself
   while polishing; then the style paints the window background and GlassTube leaves it alone.
3. With any other style (Breeze, Fusion, an opaque Kvantum theme), GlassTube turns the attribute on and paints the
   window's background itself, in the palette's `Window` color made partly transparent.
4. When the window is shown, and whenever its native window changes, GlassTube asks for blur behind it with
   `KWindowEffects::enableBlurBehind` (KWindowSystem). KWin then blurs whatever is behind the window. The request
   waits for the show, because the platform surface only exists from then.

### How much shows through

The **Glass** slider in the main menu (`look/glass`, 0 to 100, default 50) sets how much of the desktop shows
through. It takes effect as you drag it.
Each translucent layer has a **density**, the opacity it keeps even at 100, and its opacity is

```
alpha = 1 - (glass / 100) * (1 - density)
```

| Layer | Palette role | Density |
|---|---|---|
| The window, when GlassTube paints it | `Window` | 0.45 |
| A page's background (`Page`), the watch page (`WatchPage`) | `Base` | 0.35 |
| The pane under the window's content when the style already paints the window | `Window` | 0.10 |

So at 0 every layer is opaque, and a window shown at 0 asks KWin for no blur; at 100 each layer keeps only its
density. These layers are
`GlassPane`s: plain widgets that fill themselves with `Glass::layer(palette, role, density)`.

The video is never translucent: `VideoSurface` draws an opaque picture with rounded corners, so the desktop
never shows through a dark scene.

## Following the theme

- **No style sheets, and no colors of GlassTube's own.** Style sheets switch off parts of the Qt style and break
  Kvantum's theming of the widgets they touch. Everything paints with the palette. Why, and what would change it:
  [the decisions](decisions.md).
- **Menus are real `QMenu`s**, so the style draws them and KWin's menu effects apply.
- **Icons come from the icon theme by name** (`Glyphs::theme("view-refresh", fallback)`), so Breeze, Papirus or
  Fluent icons appear as the desktop has them. The few that no icon theme has (thumbs up and down, theater, picture
  in picture, captions) are drawn by `GlyphIconEngine` in the palette's current text color, at any size.
- **Over the video** the background is a picture, not the theme. There, text and icons are white on a dark
  shade in every theme (`src/player/OverlayStyle.h`), and theme icons are flattened to white with
  `Glyphs::tinted`.

## Sizes that follow the font

Every size in pixels goes through `Metrics::px(v)` (`src/theme/Metrics.h`). It multiplies by `Metrics::unit()`:
the height of the interface font divided by 18, between 0.8 and 2.5. A larger font in System Settings makes
every margin, panel and card larger with it, not only the text.

The window's width puts it in one of five **width classes**, measured in those units:

| Class | Width |
|---|---|
| `mini` | under 560 |
| `compact` | 560 to 840 |
| `medium` | 840 to 1200 |
| `wide` | 1200 to 1800 |
| `ultra` | 1800 and more |

A class is left 12 pixels later than it was entered, so a window resized right at an edge does not flicker
between two layouts. The sidebar remembers how it was left per class (`sidebar/<class>`): hidden, icons only,
full, or a drawer over the page.

Video cards fill as many columns as fit comfortably, at the card scale chosen with <kbd>Ctrl</kbd>+<kbd>+</kbd>
and <kbd>Ctrl</kbd>+<kbd>-</kbd> (`look/cards`, 0.5 to 2.2).

## Motion

Qt Widgets have no animation system to speak of, so GlassTube has a small one
([why Widgets anyway](decisions.md)).

- **`Motion::ms(base)`** scales a duration by Plasma's animation speed: `AnimationDurationFactor` in the `[KDE]`
  group of `kdeglobals`. With animations set to instant (factor 0), nothing moves: everything jumps to where it
  ends.
- **`FrameClock`** calls its users back once per screen refresh while anything is moving, and not at all
  otherwise. It runs one precise timer at the refresh rate of the fastest screen (at least 60 Hz), and gives each
  tick the seconds since the last one, scaled by the animation speed.
- **`Spring`** is how almost everything moves: a value pulled toward a target (stiffness 260, damping 26 unless
  chosen otherwise). It is integrated in fixed 4 ms steps, at most 64 ms per frame, so stiff springs stay steady
  when a frame comes late. Because it keeps its speed, a spring can be sent somewhere else mid-way without a jump:
  a panel that is closed while it is still opening simply turns around.
- **`Hero`** draws the things that fly between places: a thumbnail growing from its card into the player, a card
  hopping into the queue, a picture shrinking back into its card, a small burst of sparks.

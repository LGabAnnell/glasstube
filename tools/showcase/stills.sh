#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# The pictures for the "any size" and "your theme" galleries: one still each, under a private copy of your
# sign-in and themes.   tools/showcase/stills.sh OUT_DIR
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?folder}; mkdir -p "$out"
bunny="https://youtu.be/aqz-KE-bpKQ?t=95"
still() { # name, then VAR=value... for scene.sh
    local name=$1; shift
    env SIGNED=1 SHOWCASE_SETTLE=6000 ENCODE="--poster $out/$name.jpg --no-cursor" "$@" "$here/scene.sh" still "$out/$name-still.mp4" 2>&1 | tail -1
    rm -f "$out/$name-still.mp4"
}
still size-narrow SCREEN=720x1000 WINDOW=440x900 SHOWCASE_SECTION="$bunny"
still size-medium SCREEN=1300x940 WINDOW=1100x800 SHOWCASE_SECTION=Home
still size-ultrawide SCREEN=2760x1200 WINDOW=2560x1080 SHOWCASE_SECTION=Shorts SHOWCASE_STILL_WAIT=9000
still size-scaled SCALE=1.5 SCREEN=2000x1300 WINDOW=1800x1140 SHOWCASE_SECTION="$bunny"
still theme-latte THEME=catppuccin-latte-mauve ICONS=Fluent-light SHOWCASE_SECTION=Home
still theme-nordic THEME=Nordic ICONS=Papirus-Dark SHOWCASE_SECTION=Home
still theme-dracula THEME=Dracula-purple ICONS=Papirus-Dark SHOWCASE_SECTION=Home
still theme-whitesur THEME=WhiteSur ICONS=Fluent-light SHOWCASE_SECTION=Home

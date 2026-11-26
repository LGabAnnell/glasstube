#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# A screenshot of GlassTube with KWin's real effects (blur, the Kvantum glass), over a wallpaper,
# without opening anything on your screen. Uses your KWin and Kvantum settings, copied to a private folder.
#
#   tests/look.sh NAME.png wallpaper.jpg [glasstube arguments, such as --screen watch]
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:?output picture}") wall=$(realpath "${2:?wallpaper}")
shift 2
work=$(mktemp -d "${TMPDIR:-/tmp}/glasstube-look.XXXXXX")
mkdir -p "$work/config"
cp -r ~/.config/kwinrc ~/.config/kdeglobals ~/.config/Kvantum "$work/config/" 2>/dev/null
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
timeout 60 dbus-run-session -- bash -c '
    socket=glasstube-look-$$
    kwin_wayland --virtual --width 1600 --height 1000 --socket $socket --no-lockscreen >/dev/null 2>&1 & kwin=$!
    for _ in $(seq 50); do [ -S "$XDG_RUNTIME_DIR/$socket" ] && break; sleep 0.2; done
    sleep 1
    export WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland
    python3 "$0/tests/nested/wall.py" "$1" & wall=$!
    sleep 1.5
    GLASSTUBE_MUTE=1 "$0/build/bin/glasstube" --sample "${@:3}" & app=$!
    sleep ${WAIT:-6}
    python3 "$0/tests/nested/shot.py" "$2"
    kill $app $wall; sleep 0.5; kill $kwin
' "$root" "$wall" "$out" "$@"
rm -rf "$work"
[ -f "$out" ] && echo "$out"

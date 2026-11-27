#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Starts a packaged GlassTube in a KWin of its own that draws nothing on your screen, with private settings,
# data and caches, opens a video and takes screenshots. Nothing of yours is touched.
#
#   packaging/smoke.sh OUT_DIR COMMAND...      e.g. packaging/smoke.sh /tmp/shots /tmp/deb/usr/bin/glasstube
#   (flatpak: packaging/smoke.sh /tmp/shots flatpak run io.github.musabalbahry.GlassTube)
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:?output folder}"); shift
mkdir -p "$out"
work=$(mktemp -d "${TMPDIR:-/tmp}/glasstube-smoke.XXXXXX")
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
# your look (Kvantum, colours, icons), as the tests use it; only copies, in the private folder
cp -r ~/.config/kdeglobals ~/.config/Kvantum "$XDG_CONFIG_HOME/" 2>/dev/null
for d in icons color-schemes; do [ -e ~/.local/share/$d ] && ln -s ~/.local/share/$d "$XDG_DATA_HOME/$d"; done
link=${SMOKE_LINK:-https://www.youtube.com/watch?v=aqz-KE-bpKQ}
cat >"$work/inner.sh" <<EOF
socket=glasstube-smoke-\$\$
kwin_wayland --virtual --width 1600 --height 1000 --socket "\$socket" --no-lockscreen >"$work/kwin.log" 2>&1 &
kwin=\$!
for _ in \$(seq 50); do [ -S "\$XDG_RUNTIME_DIR/\$socket" ] && break; sleep 0.2; done
sleep 1
WAYLAND_DISPLAY=\$socket QT_QPA_PLATFORM=wayland GLASSTUBE_MUTE=1 "\$@" "$link" >"$work/app.log" 2>&1 &
app=\$!
for t in 12 30; do
    sleep \$((t == 12 ? 12 : 18))
    WAYLAND_DISPLAY=\$socket python3 "$root/tests/nested/shot.py" "$out/at-\${t}s.png" >/dev/null 2>&1
done
kill \$app 2>/dev/null; sleep 1; kill \$kwin
EOF
dbus-run-session -- bash "$work/inner.sh" "$@" </dev/null
cp "$work/app.log" "$out/app.log" 2>/dev/null
# helpers that outlive the session (the engine) belong to this folder only: stop them by it
for p in /proc/[0-9]*; do
    [ -O "$p" ] || continue
    tr '\0' '\n' <"$p/environ" 2>/dev/null | grep -qx "XDG_CONFIG_HOME=$XDG_CONFIG_HOME" && kill "${p#/proc/}" 2>/dev/null
done
rm -rf "$work"
ls "$out"

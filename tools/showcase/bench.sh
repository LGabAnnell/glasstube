#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Records an app from the moment it starts, in a hidden KWin, to time how long a page takes to look ready.
# Both start cold and signed out: a new browser profile (Helium, a Chromium; the Firefox snap will not
# start outside a snap's own session), or GlassTube with empty folders.
#
#   tools/showcase/bench.sh browser|glasstube URL OUT_DIR [seconds]
#
# OUT_DIR gets raw.mkv, start.txt (the first frame's time) and launch.txt (when the app was started),
# both on the monotonic clock; timing.py reads them.
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
app=${1:?firefox or glasstube} url=${2:?url} out=$(realpath -m "${3:?folder}") secs=${4:-25}
mkdir -p "$out" ~/.cache/glasstube-showcase
work=$(mktemp -d ~/.cache/glasstube-showcase/bench.XXXXXX)
mkdir -p "$work/config" "$work/data" "$work/cache"
profile=$work/profile
cat >"$work/place.js" <<'JS'
// every app window fills the screen the same way, so both show the page at the same size
workspace.windowAdded.connect(function (w) {
    if (w.normalWindow)
        w.frameGeometry = {x: 0, y: 0, width: 1600, height: 1000};
});
JS
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
timeout $((secs + 40)) dbus-run-session -- bash -c '
    socket=wayland-gtbench-$$
    kwin_wayland --virtual --width 1600 --height 1000 --socket $socket --no-lockscreen >"'"$work"'/kwin.log" 2>&1 & kwin=$!
    for _ in $(seq 50); do [ -S "$XDG_RUNTIME_DIR/$socket" ] && break; sleep 0.2; done
    sleep 1
    dbus-send --session --print-reply --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript string:"'"$work"'/place.js" string:place >/dev/null
    dbus-send --session --print-reply --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.start >/dev/null
    export WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland
    python3 "'"$here"'/record.py" "'"$out"'" & rec=$!
    sleep 1
    python3 -c "import time; print(\"%.4f\" % time.monotonic())" >"'"$out"'/launch.txt"
    if [ '"$app"' = browser ]; then
        "${BROWSER:-helium}" --user-data-dir="'"$profile"'" --no-first-run --no-default-browser-check --ozone-platform=wayland --disable-features=Vulkan --password-store=basic \
            --autoplay-policy=no-user-gesture-required --disable-session-crashed-bubble --mute-audio "'"$url"'" >"'"$work"'/app.log" 2>&1 & a=$!
    else
        GLASSTUBE_MUTE=1 "'"$root"'/build/bin/glasstube" --new-window "'"$url"'" >"'"$work"'/app.log" 2>&1 & a=$!
    fi
    sleep '"$secs"'
    kill $rec; wait $rec; kill $a; sleep 1; kill -9 $a 2>/dev/null; kill $kwin
' </dev/null >"$work/session.log" 2>&1
for p in /proc/[0-9]*; do
    { tr '\0' '\n' <"$p/environ"; } 2>/dev/null | grep -qx "XDG_CONFIG_HOME=$work/config" && kill "${p#/proc/}" 2>/dev/null
done
pkill -f -- "--user-data-dir=$profile" 2>/dev/null
sleep 1
[ -n "${KEEP:-}" ] && echo "kept $work" || rm -rf "$work"
echo "$out"

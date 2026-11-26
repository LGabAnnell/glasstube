#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# How much memory an app uses while playing a video: GlassTube, or youtube.com in a browser (Helium, a
# Chromium). Both start cold and signed out in a hidden KWin, in a 1600x1000 window, play the same
# address, settle for WARM seconds, then mem.py samples the PSS of the app and everything it started.
#
#   tools/showcase/mem.sh browser|glasstube URL [WARM] [SECONDS]   -> one line from mem.py
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
app=${1:?browser or glasstube} url=${2:?url} warm=${3:-30} secs=${4:-60}
mkdir -p ~/.cache/glasstube-showcase
work=$(mktemp -d ~/.cache/glasstube-showcase/mem.XXXXXX)
mkdir -p "$work/config" "$work/data" "$work/cache"
profile=$work/profile
cat >"$work/place.js" <<'JS'
workspace.windowAdded.connect(function (w) {
    if (w.normalWindow)
        w.frameGeometry = {x: 0, y: 0, width: 1600, height: 1000};
});
JS
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache
timeout $((warm + secs + 60)) dbus-run-session -- bash -c '
    socket=wayland-gtmem-$$
    kwin_wayland --virtual --width 1600 --height 1000 --socket $socket --no-lockscreen >"'"$work"'/kwin.log" 2>&1 & kwin=$!
    for _ in $(seq 50); do [ -S "$XDG_RUNTIME_DIR/$socket" ] && break; sleep 0.2; done
    sleep 1
    dbus-send --session --print-reply --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript string:"'"$work"'/place.js" string:place >/dev/null
    dbus-send --session --print-reply --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.start >/dev/null
    export WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland
    if [ '"$app"' = browser ]; then
        "${BROWSER:-helium}" --user-data-dir="'"$profile"'" --no-first-run --no-default-browser-check --ozone-platform=wayland --disable-features=Vulkan --password-store=basic \
            --autoplay-policy=no-user-gesture-required --disable-session-crashed-bubble --mute-audio "'"$url"'" >"'"$work"'/app.log" 2>&1 & a=$!
    else
        GLASSTUBE_MUTE=1 "'"$root"'/build/bin/glasstube" --new-window "'"$url"'" >"'"$work"'/app.log" 2>&1 & a=$!
    fi
    sleep '"$warm"'
    python3 "'"$here"'/mem.py" $a '"$secs"' >"'"$work"'/mem.txt"
    kill $a; sleep 1; kill -9 $a 2>/dev/null; kill $kwin
' </dev/null >"$work/session.log" 2>&1
cat "$work/mem.txt" 2>/dev/null || { echo "no measurement; see $work/session.log"; exit 1; }
for p in /proc/[0-9]*; do
    { tr '\0' '\n' <"$p/environ"; } 2>/dev/null | grep -qx "XDG_CONFIG_HOME=$work/config" && kill "${p#/proc/}" 2>/dev/null
done
pkill -f -- "--user-data-dir=$profile" 2>/dev/null
sleep 1
rm -rf "$work"

#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Records one scene of the showcase in a hidden KWin with your real effects and theme, and makes it a video.
#
#   tools/showcase/scene.sh SCENE OUT.mp4
#
# SIGNED=1   signed in: a private copy of the showcase account (see PROFILE below and signin.sh)
# SAMPLE=1   made-up content instead of YouTube
# SCREEN=1600x1000  WINDOW=1400x860  WALL=picture  TIMEOUT=seconds  THEME=kvantum-theme  ICONS=icon-theme
# SCALE=1.5  the app at another display scale
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
scene=${1:?scene} out=$(realpath -m "${2:?output video}")
IFS=x read -r SW SH <<<"${SCREEN:-1600x1000}"
IFS=x read -r WW WH <<<"${WINDOW:-1400x860}"
WX=$(( (SW - WW) / 2 )) WY=$(( (SH - WH) / 2 ))
default_wall=/usr/share/wallpapers/Flow/contents/images/5120x2880.jpg
[ -f ~/Pictures/wallpapers/garuda-wallpapers/Mokka-tree.jpg ] && default_wall=~/Pictures/wallpapers/garuda-wallpapers/Mokka-tree.jpg
wall=$(realpath "${WALL:-$default_wall}")
mkdir -p ~/.cache/glasstube-showcase # on the disk: /tmp is often memory
work=$(mktemp -d ~/.cache/glasstube-showcase/scene.XXXXXX)
mkdir -p "$work/config/glasstube" "$work/data/glasstube" "$work/cache" "$work/frames"
cp -r ~/.config/kwinrc ~/.config/kdeglobals ~/.config/Kvantum "$work/config/" 2>/dev/null
# THEME=kvantum-theme ICONS=icon-theme: the same app under another look (only in this private copy)
[ -n "${THEME:-}" ] && sed -i "s/^theme=.*/theme=$THEME/" "$work/config/Kvantum/kvantum.kvconfig"
[ -n "${ICONS:-}" ] && sed -i "/^\[Icons\]/,/^\[/ s/^Theme=.*/Theme=$ICONS/" "$work/config/kdeglobals"
for d in icons color-schemes fonts aurorae plasma; do # your themes, as installed for you only
    [ -e ~/.local/share/$d ] && ln -s ~/.local/share/$d "$work/data/$d"
done
# PROFILE=folder (default: the showcase account signin.sh made): its sign-in, settings, library and notes;
# PROFILE=home: yours. Either way a private copy, deleted afterwards.
if [ "${SIGNED:-0}" = 1 ]; then
    profile=${PROFILE:-$HOME/.local/share/glasstube-showcase}
    if [ "$profile" = home ]; then pdata=~/.local/share pconf=~/.config; else pdata=$profile/data pconf=$profile/config; fi
    [ -d "$pdata/glasstube/engine" ] || { echo "no sign-in in $pdata/glasstube: run signin.sh first" >&2; exit 1; }
    cp -r "$pdata/glasstube/engine" "$work/data/glasstube/"
    cp "$pdata/glasstube/library.json" "$pdata/glasstube/notes.json" "$work/data/glasstube/" 2>/dev/null
    cp "$pconf/glasstube/glasstube.ini" "$work/config/glasstube/" 2>/dev/null
fi
cat >"$work/place.js" <<JS
// The window's content (below its title bar) at exactly $WX,$WY and ${WW}x$WH, so pointer positions line up.
let placed = false; // only the main window; picture in picture is placed by KWin
function place(w) {
    if (placed || !w.normalWindow || !/showcase|glasstube/i.test(w.resourceClass))
        return;
    placed = true;
    print("placing " + w.resourceClass + " " + JSON.stringify(w.frameGeometry) + " " + JSON.stringify(w.clientGeometry));
    const f = w.frameGeometry, c = w.clientGeometry;
    w.frameGeometry = {x: $WX - (c.x - f.x), y: $WY - (c.y - f.y), width: $WW + (f.width - c.width), height: $WH + (f.height - c.height)};
}
workspace.windowAdded.connect(place);
JS
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
# with SCALE the app works in logical pixels: its window is the screen size divided by the scale
SC=${SCALE:-1}
export SHOWCASE_LOG=$work/log.txt SHOWCASE_W=$(python3 -c "print(round($WW / $SC))") SHOWCASE_H=$(python3 -c "print(round($WH / $SC))") SHOWCASE_X=$WX SHOWCASE_Y=$WY SHOWCASE_SCALE=$SC
[ "${SAMPLE:-0}" = 1 ] && export SHOWCASE_SAMPLE=1
timeout "${TIMEOUT:-240}" dbus-run-session -- bash -c '
    socket=glasstube-scene-$$
    QT_LOGGING_RULES="kwin_scripting*=true" kwin_wayland --virtual --width '"$SW"' --height '"$SH"' --socket $socket --no-lockscreen >"'"$work"'/kwin.log" 2>&1 & kwin=$!
    for _ in $(seq 50); do [ -S "$XDG_RUNTIME_DIR/$socket" ] && break; sleep 0.2; done
    sleep 1
    export WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland GLASSTUBE_MUTE=1 '"${SCALE:+QT_SCALE_FACTOR=$SCALE}"'
    [ -z "$QT_SCALE_FACTOR" ] && unset QT_SCALE_FACTOR
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript string:"'"$work"'/place.js" string:place | awk "{print \$2}")
    dbus-send --session --type=method_call --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.start
    python3 "'"$here"'/wall.py" "'"$wall"'" '"$SW $SH"' & wallp=$!
    sleep 1.2
    python3 "'"$here"'/record.py" "'"$work"'/frames" & rec=$!
    "'"$root"'/build/bin/showcase" '"$scene"' >"'"$work"'/app.log" 2>&1
    kill $rec; wait $rec; kill $wallp; sleep 0.3; kill $kwin
' </dev/null >"$work/session.log" 2>&1
# services the session started (portal, wallet) outlive it; they would keep this script's output open
for p in /proc/[0-9]*; do
    { tr '\0' '\n' <"$p/environ"; } 2>/dev/null | grep -qx "XDG_CONFIG_HOME=$work/config" && kill "${p#/proc/}" 2>/dev/null
done
python3 "$here/encode.py" "$work/frames" "$work/log.txt" "$out" --offset "$WX,$WY" --cursor-scale "$SC" ${ENCODE:-}
status=$?
[ -n "${KEEP:-}" ] && echo "kept $work" || rm -rf "$work" 2>/dev/null
exit $status

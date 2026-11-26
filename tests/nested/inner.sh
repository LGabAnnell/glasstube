#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
export WAYLAND_DISPLAY=wl-glass QT_QPA_PLATFORM=wayland
export XDG_DATA_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/data XDG_CACHE_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/cache
kwin_wayland --virtual --width 1600 --height 1000 --socket wl-glass --no-lockscreen >kwin.log 2>&1 & K=$!
for i in $(seq 50); do [ -S $XDG_RUNTIME_DIR/wl-glass ] && break; sleep 0.2; done
sleep 1
python3 wall.py "$WALL" >wall.log 2>&1 & W=$!
sleep 1.5
GLASSTUBE_MUTE=1 $APP --clip $CLIP $APPARGS >app.log 2>&1 & A=$!
sleep ${WAIT:-5}
echo "effects: $(gdbus call --session -d org.kde.KWin -o /Effects -m org.freedesktop.DBus.Properties.Get org.kde.kwin.Effects loadedEffects | grep -oE 'liquid_glass|liquid_popups|blur' | tr '\n' ' ')"
python3 shot.py $OUT
sleep 1; ps -eo rss,comm,args | grep -E "MainKt|bin/glasstube" | grep -v grep | awk "{printf \"%d MB %s\\n\",\$1/1024,\$2}"
kill $A $W; sleep 0.5; kill $K; wait 2>/dev/null

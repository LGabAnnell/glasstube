#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
export WAYLAND_DISPLAY=wl-glass QT_QPA_PLATFORM=wayland
export XDG_DATA_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/data XDG_CACHE_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/cache
kwin_wayland --virtual --width 3600 --height 2000 --socket wl-glass --no-lockscreen >kwin.log 2>&1 & K=$!
for i in $(seq 50); do [ -S $XDG_RUNTIME_DIR/wl-glass ] && break; sleep 0.2; done; sleep 1
GLASSTUBE_MUTE=1 GLASSTUBE_CLIP=$HOME/Projects/glasstube/build/sample.mp4 timeout 280 $HOME/Projects/glasstube/build/bin/${TESTBIN:-player_test} "$@" >test.log 2>&1; echo "exit $?" >>test.log
kill $K

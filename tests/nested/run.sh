#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# run.sh NAME "app args" wallpaper
cd /tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk
env KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 XDG_CONFIG_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/cfg/cfg WALL="$3" APP=/home/musab/Projects/glasstube/build/bin/glasstube CLIP=/home/musab/Projects/glasstube/build/sample.mp4 OUT=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/$1.png APPARGS="$2" timeout 40 dbus-run-session ./inner.sh >$1.log 2>&1 </dev/null
grep -E '^effects|True|False' $1.log
./clean.sh >/dev/null

#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# stop only processes whose environment points at this test's private config dir
for p in /proc/[0-9]*; do
  [ -O $p ] || continue
  if { tr '\0' '\n' < $p/environ; } 2>/dev/null | grep -qx "XDG_CONFIG_HOME=/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk/cfg/cfg"; then
    pid=${p#/proc/}
    case "$(cat $p/comm 2>/dev/null)" in xdg-*|ksecretd|kwin*|glasstube|player_test|engine_test|layout_test|motion_test|captions_test|features_test|java|dbus-*|gvfs*|at-spi*|kwallet*|python3) kill $pid 2>/dev/null;; esac
  fi
done
exit 0

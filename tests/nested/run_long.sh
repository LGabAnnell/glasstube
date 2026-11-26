#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# run1.sh BINARY [test…]: one test program in the hidden compositor; output in BINARY.log
cd /tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk; b=$1; shift
h=./itest_long.sh; [ $b = layout_test ] && h=./ltest.sh
GLASSTUBE_SHOTS=$PWD TESTBIN=$b XDG_CONFIG_HOME=$PWD/cfg/cfg timeout 860 dbus-run-session $h "$@" >/dev/null 2>&1 </dev/null; XDG_CONFIG_HOME=/nonexistent ./clean.sh; cp test.log $b.log
echo "== $b"; grep -E '^(FAIL|SKIP|QFATAL|QINFO)|Totals|^exit|Received signal|Loc:' $b.log | cut -c1-260

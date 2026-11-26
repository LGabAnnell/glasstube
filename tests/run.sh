#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Runs one test program inside a KWin of its own that draws nothing on your screen, with settings,
# data and caches in a private folder that is deleted afterwards. Your own GlassTube is not touched.
#
#   tests/run.sh player_test                      every test in it
#   tests/run.sh features_test notesAndLengths    one test
#   GLASSTUBE_NET=1 tests/run.sh engine_test      tests that talk to YouTube too
#
# Also: GLASSTUBE_SHOTS=dir keeps the screenshots tests take; KEEP=1 keeps the private folder;
# BUILD=dir if the build is not in ./build; TIMEOUT=seconds (default 900).
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
build=${BUILD:-$root/build}
program=${1:?which test program? for example: tests/run.sh player_test}
shift
[ -x "$build/bin/$program" ] || { echo "no $build/bin/$program: build first (cmake -B build && cmake --build build)"; exit 2; }
[ -f "$build/sample.mp4" ] || "$root/tools/make-sample-clip.sh" "$build/sample.mp4" || exit 2
work=$(mktemp -d "${TMPDIR:-/tmp}/glasstube-test.XXXXXX")
size=1600x1000
[ "$program" = layout_test ] && size=3600x2000 # room for the largest window sizes it tries
export GLASSTUBE_TEST_WORK=$work GLASSTUBE_TEST_SIZE=$size GLASSTUBE_TEST_PROGRAM=$build/bin/$program GLASSTUBE_CLIP=$build/sample.mp4
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data XDG_CACHE_HOME=$work/cache
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
timeout "${TIMEOUT:-900}" dbus-run-session -- "$root/tests/nested/session.sh" "$@" </dev/null
status=$?
# Helpers that outlive the session (portals, the engine) belong to this folder only: stop them by it.
for p in /proc/[0-9]*; do
    [ -O "$p" ] || continue
    if tr '\0' '\n' <"$p/environ" 2>/dev/null | grep -qx "XDG_CONFIG_HOME=$XDG_CONFIG_HOME"; then
        kill "${p#/proc/}" 2>/dev/null
    fi
done
[ "${KEEP:-0}" = 1 ] && echo "kept: $work" || rm -rf "$work"
exit $status

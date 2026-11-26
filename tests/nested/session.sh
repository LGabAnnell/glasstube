#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Inside the test's own D-Bus session (tests/run.sh starts it): a KWin that draws nothing on screen,
# then the test program in it.
socket=glasstube-test-$$
kwin_wayland --virtual --width "${GLASSTUBE_TEST_SIZE%x*}" --height "${GLASSTUBE_TEST_SIZE#*x}" --socket "$socket" --no-lockscreen \
    >"$GLASSTUBE_TEST_WORK/kwin.log" 2>&1 &
kwin=$!
for _ in $(seq 50); do
    [ -S "$XDG_RUNTIME_DIR/$socket" ] && break
    sleep 0.2
done
sleep 1 # KWin answers before it has loaded its effects
WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland GLASSTUBE_MUTE=1 "$GLASSTUBE_TEST_PROGRAM" "$@"
status=$?
kill $kwin
exit $status

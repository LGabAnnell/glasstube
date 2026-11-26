#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Signs a separate showcase profile in to a YouTube account, so recordings never show your own.
# No window opens: it prints a code to enter at google.com/device, in a browser signed in to that account.
#
#   tools/showcase/signin.sh            the profile in ~/.local/share/glasstube-showcase
#   PROFILE=folder tools/showcase/signin.sh
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
profile=${PROFILE:-$HOME/.local/share/glasstube-showcase}
mkdir -p "$profile/config" "$profile/data" "$profile/cache"
chmod 700 "$profile"
[ -x "$root/build/bin/showcase" ] || cmake --build "$root/build" --target showcase
XDG_CONFIG_HOME=$profile/config XDG_DATA_HOME=$profile/data XDG_CACHE_HOME=$profile/cache QT_QPA_PLATFORM=offscreen \
    "$root/build/bin/showcase" signin
status=$?
sleep 1 # the engine has written the tokens; it outlives the tool, so it is stopped here
for pid in $(pgrep -f glasstube.MainKt); do
    tr '\0' ' ' <"/proc/$pid/cmdline" 2>/dev/null | grep -qF "$profile/data" && kill "$pid"
done
exit $status

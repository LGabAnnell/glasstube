#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Starts the engine: run.sh DATA_DIR CACHE_DIR
here=$(dirname "$(readlink -f "$0")")
d=$here/build/dist
[ -d "$d" ] || d=$here
[ -f "$d/engine.jar" ] && [ -f "$d/shim.jar" ] && [ -d "$d/lib" ] || {
    echo "SmartTube engine is not built. Initialize the git submodules, install Gradle 8 and Android SDK platform 35, then run engine/build.sh (see docs/building.md)." >&2
    exit 3
}
for j in "$JAVA_HOME/bin/java" "$HOME/.sdkman/candidates/java/current/bin/java" "$(command -v java)" /usr/bin/java; do
    [ -x "$j" ] || continue
    v=$("$j" -version 2>&1 | sed -n 's/.*version "\([0-9]*\).*/\1/p' | head -n 1)
    [ "${v:-0}" -ge 17 ] && java=$j && break
done
[ -n "$java" ] || { echo "Java 17 or newer is needed." >&2; exit 3; }
native=
[ "$v" -ge 22 ] && native=--enable-native-access=ALL-UNNAMED
umask 077 # the sign-in is kept in its files
exec "$java" $native -Xmx384m -XX:+UseSerialGC -XX:TieredStopAtLevel=1 -Dfile.encoding=UTF-8 \
  -cp "$d/shim.jar:$d/engine.jar:$d/lib/*" glasstube.MainKt "$@"

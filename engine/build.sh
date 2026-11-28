#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Builds the engine into build/dist. Needs JDK 17-21, Gradle 8 and Android SDK platform 35 (compile only).
cd "$(dirname "$(readlink -f "$0")")" || exit 1
# Gradle 8 cannot run on Java 25. Prefer a compatible JAVA_HOME, then look for
# a compatible JDK without changing the user's system-wide Java selection.
compatible_jdk() {
    [ -x "$1/bin/java" ] && [ -x "$1/bin/javac" ] || return 1
    version=$("$1/bin/java" -version 2>&1 | sed -n 's/.*version "\([0-9]*\).*/\1/p' | head -n 1)
    [ "${version:-0}" -ge 17 ] && [ "${version:-0}" -le 21 ]
}
path_java=$(command -v java)
path_jdk=
if [ -n "$path_java" ]; then
    path_jdk=$(dirname "$(dirname "$(readlink -f "$path_java")")")
fi
jdk=
for candidate in "${JAVA_HOME:-}" "$path_jdk" "$HOME/.local/share/glasstube/jdk-21" \
    "$HOME/.sdkman/candidates/java/current" /usr/lib/jvm/java-21-openjdk* /usr/lib/jvm/java-17-openjdk*; do
    if [ -n "$candidate" ] && compatible_jdk "$candidate"; then
        jdk=$candidate
        break
    fi
done
[ -n "$jdk" ] || { echo "JDK 17 to 21 is required to build with Gradle 8. Install one or set JAVA_HOME (see docs/building.md)." >&2; exit 1; }
JAVA_HOME=$jdk
export JAVA_HOME
g=$(ls -d "$HOME"/.gradle/wrapper/dists/gradle-8.1*/*/gradle-*/bin/gradle 2>/dev/null | tail -n 1)
if [ -z "$g" ]; then
    candidate=$(command -v gradle)
    if [ -n "$candidate" ] && "$candidate" --version 2>/dev/null | grep -q '^Gradle 8\.'; then
        g=$candidate
    fi
fi
[ -n "$g" ] || { echo "Gradle 8 not found (see docs/building.md)" >&2; exit 1; }
# A running engine keeps the files it has open; never change them under it.
rm -rf build/dist.old; [ -d build/dist ] && mv build/dist build/dist.old
"$g" -q --console=plain dist || { rm -rf build/dist; [ ! -d build/dist.old ] || mv build/dist.old build/dist; exit 1; }

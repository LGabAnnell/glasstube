#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Builds the engine into build/dist. Needs JDK 17+, Gradle 8 and the Android SDK's platform 35 (compile only).
cd "$(dirname "$(readlink -f "$0")")" || exit 1
g=$(command -v gradle || ls -d "$HOME"/.gradle/wrapper/dists/gradle-8.1*/*/gradle-*/bin/gradle 2>/dev/null | tail -n 1)
[ -n "$g" ] || { echo "Gradle 8 not found" >&2; exit 1; }
# A running engine keeps the files it has open; never change them under it.
rm -rf build/dist.old; [ -d build/dist ] && mv build/dist build/dist.old
"$g" -q --console=plain dist || { rm -rf build/dist; mv build/dist.old build/dist; exit 1; }

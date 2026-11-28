#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Builds packaging/out/GlassTube-<version>-x86_64.AppImage inside an Ubuntu 22.04 container, so that it runs on
# glibc 2.35 and anything newer. It carries GlassTube with Qt, the KDE Frameworks it uses, libmpv and FFmpeg,
# the Kvantum and Breeze styles, a small Java runtime, Python, yt-dlp and Deno.
#
# Needs Docker or Podman and the engine built (engine/build.sh). The first run builds the dependencies into
# build-pkg/appimage-jammy/ (about an hour; later runs reuse them). packaging/appimage/clean.sh removes it all.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
[ -f "$root/engine/build/dist/engine.jar" ] || { echo "Build the engine first: engine/build.sh" >&2; exit 1; }
if command -v docker >/dev/null && docker info >/dev/null 2>&1; then run=docker user=(-u "$(id -u):$(id -g)")
elif command -v podman >/dev/null; then run=podman user=(--userns=keep-id)
else echo "Docker or Podman is needed." >&2; exit 1; fi

tag=glasstube-appimage-jammy:$(sha256sum "$here/Dockerfile" | cut -c1-12)
"$run" image inspect "$tag" >/dev/null 2>&1 || "$run" build -t "$tag" "$here"
work=$root/build-pkg/appimage-jammy
mkdir -p "$work/deps" "$work/qt" "$root/packaging/cache/jammy" "$root/packaging/out"
"$run" run --rm "${user[@]}" -e HOME=/tmp -e JOBS="${JOBS:-6}" \
    -v "$root:/glasstube" -v "$work/deps:/opt/deps" -v "$work/qt:/opt/qt" -v "$root/packaging/cache/jammy:/src" \
    -w /glasstube "$tag" bash -c "packaging/appimage/deps.sh && packaging/appimage/inside.sh"

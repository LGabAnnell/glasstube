#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# test-old.sh [APPIMAGE]: starts the AppImage in plain Ubuntu 22.04 and 24.04 containers, offline (as
# AppImageHub tests it), on a virtual X display. Passes when a GlassTube window appears within 40 seconds;
# screenshots and logs go to build-pkg/appimage-jammy/test/.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
version=$(sed -n 's/^project(glasstube VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
image=$(readlink -f "${1:-$root/packaging/out/GlassTube-$version-x86_64.AppImage}")
out=$root/build-pkg/appimage-jammy/test
mkdir -p "$out"
run=docker; command -v docker >/dev/null || run=podman
status=0
for base in ubuntu:22.04 ubuntu:24.04; do
    tag=glasstube-appimage-test:${base#ubuntu:}
    t64=; [ "$base" = ubuntu:22.04 ] || t64=t64 # 24.04 renamed a few libraries
    # what a desktop has: the AppImage expects the libraries on AppImage's excludelist from the system
    "$run" image inspect "$tag" >/dev/null 2>&1 || printf '%s\n' \
        "FROM $base" "ENV DEBIAN_FRONTEND=noninteractive" \
        "RUN apt-get update && apt-get install -y --no-install-recommends xvfb x11-utils x11-apps imagemagick \
            libgl1 libegl1 libopengl0 libglx-mesa0 libgl1-mesa-dri libfontconfig1 fonts-dejavu-core libx11-6 libx11-xcb1 libxcb1 \
            libxkbcommon0 libxkbcommon-x11-0 libdbus-1-3 libglib2.0-0$t64 libasound2$t64 libpulse0 libwayland-client0 \
            libwayland-egl1 libwayland-cursor0 libxext6 libxrender1 libxi6 libxfixes3 libxrandr2 libxss1 libxv1 \
            libsm6 libice6 libfreetype6 libharfbuzz0b libgnutls30$t64 libexpat1 libuuid1 zlib1g && rm -rf /var/lib/apt/lists/*" \
        | "$run" build -t "$tag" - >/dev/null
    name=${base#ubuntu:}
    echo "== $base"
    if "$run" run --rm --network none -v "$image:/GlassTube.AppImage:ro" -v "$out:/out" -e name="$name" "$tag" bash -c '
        Xvfb :99 -screen 0 1600x1000x24 >/dev/null 2>&1 &
        sleep 2
        export DISPLAY=:99 QT_QPA_PLATFORM=xcb APPIMAGE_EXTRACT_AND_RUN=1 HOME=/tmp/home
        mkdir -p $HOME
        cd /tmp && /GlassTube.AppImage >/out/$name.log 2>&1 &
        for i in $(seq 40); do
            sleep 1
            if xwininfo -root -tree | grep -qi "glasstube"; then
                sleep 4
                xwd -root -silent | convert xwd:- /out/$name.png
                echo "window after ${i}s"
                exit 0
            fi
        done
        exit 1'; then
        echo "   ok: $out/$name.png"
    else
        echo "   FAILED, no window. Log ($out/$name.log):"
        tail -20 "$out/$name.log"
        status=1
    fi
done
exit $status

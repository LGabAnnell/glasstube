#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Removes what build.sh keeps between runs: the container image, the built dependencies and the sources.
root=$(cd "$(dirname "$0")/../.." && pwd)
run=docker; command -v docker >/dev/null || run=podman
"$run" images --format '{{.Repository}}:{{.Tag}}' | grep '^glasstube-appimage-jammy:' | xargs -r "$run" rmi
rm -rf "$root/build-pkg/appimage-jammy" "$root/packaging/cache/jammy"

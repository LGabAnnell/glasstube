#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Records several scenes, one after another, into a folder, each with a poster picture.
#   tools/showcase/scenes.sh OUT_DIR scene...
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?folder}; shift
mkdir -p "$out"
for s in "$@"; do
    ENCODE="--poster $out/$s.jpg ${ENCODE:-}" "$here/scene.sh" "$s" "$out/$s.mp4" 2>&1 | tail -1
done

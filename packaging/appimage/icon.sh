#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Makes packaging/glasstube-256.png from packaging/glasstube.svg (run again after changing the icon).
set -eu
cd "$(dirname "$0")/.."
if command -v rsvg-convert >/dev/null; then rsvg-convert -w 256 -h 256 -o glasstube-256.png glasstube.svg
else inkscape -w 256 -h 256 -o glasstube-256.png glasstube.svg 2>/dev/null; fi

#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Builds the Flatpak into packaging/out/GlassTube-<version>.flatpak, a bundle anyone can install with
#   flatpak install --user GlassTube-<version>.flatpak
# Needs (for your user): flatpak install flathub org.flatpak.Builder org.kde.Sdk//6.10
#   org.freedesktop.Sdk.Extension.openjdk17//25.08 ; and the engine built (engine/build.sh).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
id=io.github.musabalbahry.GlassTube
version=$(sed -n 's/^project(glasstube VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
[ -f "$root/engine/build/dist/engine.jar" ] || { echo "Build the engine first: engine/build.sh" >&2; exit 1; }
work=${FLATPAK_WORK:-$HOME/.cache/glasstube-flatpak}
mkdir -p "$work" "$root/packaging/out"
builder="flatpak run --user --no-documents-portal org.flatpak.Builder"
$builder --user --force-clean --disable-rofiles-fuse --state-dir="$work/state" --repo="$work/repo" \
    "$work/app" "$here/$id.yml"
flatpak build-bundle --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
    "$work/repo" "$root/packaging/out/GlassTube-$version.flatpak" "$id"
echo "packaging/out/GlassTube-$version.flatpak"

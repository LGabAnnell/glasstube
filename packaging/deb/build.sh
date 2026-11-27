#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Builds packaging/out/glasstube_<version>_amd64.deb for the system it runs on (Kubuntu, KDE neon, Debian
# with Qt 6.8+ and KDE Frameworks 6). Needs the engine built (engine/build.sh) and dpkg-dev.
# yt-dlp's release and Deno come with it (in /usr/share/glasstube/bin), as in the Flatpak.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
version=$(sed -n 's/^project(glasstube VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
ytdlp=2026.11.23 ytdlp_sha=e8665ed64d6b9172773e812f891fb707a0cb1ee8d9ef4fc1acb00cabee4c5256
deno=2.9.8 deno_sha=e890975bc2549807bbcc0b584ffafda72cc7c93349dd99c80483dd784f6c4609
[ -f "$root/engine/build/dist/engine.jar" ] || { echo "Build the engine first: engine/build.sh" >&2; exit 1; }

cache=$root/packaging/cache
mkdir -p "$cache" "$root/packaging/out"
fetch() { # url file sha256
    [ -f "$cache/$2" ] && echo "$3  $cache/$2" | sha256sum -c --quiet - 2>/dev/null && return
    curl -fsSL -o "$cache/$2" "$1"
    echo "$3  $cache/$2" | sha256sum -c --quiet -
}
fetch "https://github.com/yt-dlp/yt-dlp/releases/download/$ytdlp/yt-dlp" yt-dlp "$ytdlp_sha"
fetch "https://github.com/denoland/deno/releases/download/v$deno/deno-x86_64-unknown-linux-gnu.zip" deno-x86_64-unknown-linux-gnu.zip "$deno_sha"

build=$root/build-pkg/deb
stage=$build/stage
rm -rf "$stage"
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DGLASSTUBE_TESTS=OFF -DGLASSTUBE_APP_ID=io.github.musabalbahry.GlassTube >/dev/null
cmake --build "$build"
DESTDIR=$stage cmake --install "$build" >/dev/null
strip --strip-unneeded "$stage/usr/bin/glasstube"
install -Dm755 "$cache/yt-dlp" "$stage/usr/share/glasstube/bin/yt-dlp"
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extract('deno', sys.argv[2])" \
    "$cache/deno-x86_64-unknown-linux-gnu.zip" "$stage/usr/share/glasstube/bin"
chmod 755 "$stage/usr/share/glasstube/bin/deno"

# the libraries it links against, as package names, by Debian's own tool
mkdir -p "$build/debian"
printf 'Source: glasstube\n\nPackage: glasstube\nArchitecture: any\n' >"$build/debian/control"
libs=$(cd "$build" && dpkg-shlibdeps -O "$stage/usr/bin/glasstube" 2>/dev/null | sed 's/^shlibs:Depends=//')

mkdir -p "$stage/DEBIAN"
size=$(du -sk "$stage/usr" | cut -f1)
cat >"$stage/DEBIAN/control" <<EOF
Package: glasstube
Version: $version
Architecture: amd64
Maintainer: Musab <https://github.com/musabalbahry/glasstube/issues>
Installed-Size: $size
Depends: $libs, python3 (>= 3.10), default-jre-headless (>= 2:1.17) | java17-runtime-headless | java21-runtime-headless, ffmpeg
Recommends: qt6-style-kvantum
Section: video
Priority: optional
Homepage: https://github.com/musabalbahry/glasstube
Description: YouTube client for KDE Plasma
 A desktop YouTube client written in C++ with Qt Widgets. It plays with mpv,
 follows your Qt style, colour scheme and icons (including Kvantum's
 translucent themes), and gets YouTube's data through SmartTube's engine
 instead of a web page. Searchable transcripts, timed notes, SponsorBlock,
 Return YouTube Dislike and downloads through yt-dlp.
EOF
out=$root/packaging/out/glasstube_${version}_amd64.deb
dpkg-deb --root-owner-group -Zxz --build "$stage" "$out" >/dev/null
echo "$out"

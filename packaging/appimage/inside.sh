#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Runs inside the Ubuntu 22.04 workshop after deps.sh (build.sh starts both): builds GlassTube against
# /opt/qt and /opt/deps and packs packaging/out/GlassTube-<version>-x86_64.AppImage.
set -euo pipefail
root=/glasstube
version=$(sed -n 's/^project(glasstube VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
id=io.github.musabalbahry.GlassTube
qt=/opt/qt/6.10.2/gcc_64
deps=/opt/deps
ytdlp=2026.11.23 ytdlp_sha=e8665ed64d6b9172773e812f891fb707a0cb1ee8d9ef4fc1acb00cabee4c5256
deno=2.9.8 deno_sha=e890975bc2549807bbcc0b584ffafda72cc7c93349dd99c80483dd784f6c4609
python_url=https://github.com/astral-sh/python-build-standalone/releases/download/20261124/cpython-3.12.16+20261124-x86_64-unknown-linux-gnu-install_only.tar.gz
jdk_url=https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_x64_linux_hotspot_21.0.13.1_2.tar.gz
jdk_sha=bb8a93f9ae6e7a693b2b721e85dbeff26ae1a77447985a8d7afcdd9c7cf6222e
export PATH=$deps/bin:$qt/bin:$PATH
export LD_LIBRARY_PATH=$deps/lib:$qt/lib
export PKG_CONFIG_PATH=$deps/lib/pkgconfig:$deps/share/pkgconfig

cache=$root/packaging/cache
mkdir -p "$cache" "$root/packaging/out"
fetch() { # url file [sha256]
    if [ ! -s "$cache/$2" ]; then curl -fsSL --retry 3 -o "$cache/$2" "$1"; fi
    [ -z "${3:-}" ] || echo "$3  $cache/$2" | sha256sum -c --quiet -
}
fetch "https://github.com/yt-dlp/yt-dlp/releases/download/$ytdlp/yt-dlp" yt-dlp "$ytdlp_sha"
fetch "https://github.com/denoland/deno/releases/download/v$deno/deno-x86_64-unknown-linux-gnu.zip" deno-x86_64-unknown-linux-gnu.zip "$deno_sha"
fetch "$python_url" python-standalone.tar.gz
fetch "$jdk_url" temurin21.tar.gz "$jdk_sha"
fetch https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage linuxdeploy-x86_64.AppImage
fetch https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage linuxdeploy-plugin-qt-x86_64.AppImage
fetch https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage appimagetool-x86_64.AppImage
chmod +x "$cache"/*.AppImage
export APPIMAGE_EXTRACT_AND_RUN=1 # no FUSE in a container

build=$root/build-pkg/appimage-jammy/build
app=$build/AppDir
rm -rf "$app" "$build/jre" "$build/jdk"
# linuxdeploy-plugin-qt packs every image format plugin; TIFF's needs a libtiff this system doesn't have, and
# GlassTube never shows TIFF images. Its CMake entries go too, or Qt's CMake package refuses to load.
rm -f "$qt/plugins/imageformats/libqtiff.so" "$qt"/lib/cmake/Qt6Gui/Qt6QTiffPlugin*.cmake
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_PREFIX_PATH="$qt;$deps" -DGLASSTUBE_TESTS=OFF -DGLASSTUBE_APP_ID=$id >/dev/null
cmake --build "$build" -j"${JOBS:-6}"
DESTDIR=$app cmake --install "$build" >/dev/null

# yt-dlp, Deno and Python (not every system has Python 3.10 or newer, which yt-dlp needs), first on PATH (Files::usePackagedTools)
bin=$app/usr/share/glasstube/bin
install -Dm755 "$cache/yt-dlp" "$bin/yt-dlp"
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extract('deno', sys.argv[2])" "$cache/deno-x86_64-unknown-linux-gnu.zip" "$bin"
chmod 755 "$bin/deno"
mkdir -p "$app/usr/share/glasstube/python"
tar -xzf "$cache/python-standalone.tar.gz" -C "$app/usr/share/glasstube/python" --strip-components=1
(cd "$app/usr/share/glasstube/python/lib/python3.12" && rm -rf test idlelib tkinter turtledemo ensurepip lib2to3 site-packages/pip* \
    lib-dynload/_crypt.* lib-dynload/_tkinter.*) # _crypt needs a libcrypt.so.1 not every system has; yt-dlp uses neither
rm -rf "$app/usr/share/glasstube/python/share" "$app/usr/share/glasstube/python/include"
find "$app/usr/share/glasstube/python" -name __pycache__ -prune -exec rm -rf {} +
ln -s ../python/bin/python3 "$bin/python3"

# a Java runtime with only what the engine uses (added after linuxdeploy, which must not rearrange it)
mkdir -p "$build/jdk" && tar -xzf "$cache/temurin21.tar.gz" -C "$build/jdk" --strip-components=1
"$build/jdk/bin/jlink" --add-modules java.base,java.instrument,java.management,java.sql,java.naming,java.logging,java.xml,jdk.unsupported,jdk.crypto.ec \
    --strip-debug --no-man-pages --no-header-files --compress=zip-6 --output "$build/jre"

# styles (Kvantum, Breeze) and KWindowSystem's plugins (without them KWin is never asked for the blur)
plugin() { find "$deps/lib" "$qt/plugins" -name "$1" -print -quit; }
mkdir -p "$app/usr/plugins/styles" "$app/usr/plugins/kf6/kwindowsystem"
cp "$(plugin libkvantum.so)" "$(plugin breeze6.so)" "$app/usr/plugins/styles/"
cp "$(dirname "$(plugin 'KF6WindowSystemX11Plugin.so')")"/*.so "$app/usr/plugins/kf6/kwindowsystem/"

cat >"$build/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
export JAVA_HOME="$here/usr/lib/jre"
# The C++ library GlassTube was built with, only when the system's is older: a newer one must win, since the
# system's graphics drivers may need it.
need=$(cat "$here/usr/optional/GLIBCXX")
sys=$(ldconfig -p 2>/dev/null | sed -n 's/.*libstdc++\.so\.6 (libc6,x86-64) => //p' | head -n 1)
have=$( [ -n "$sys" ] && grep -ao 'GLIBCXX_3\.4\.[0-9]*' "$sys" | sed 's/GLIBCXX_//' | sort -V | tail -n 1)
if [ -z "$have" ] || [ "$(printf '%s\n%s\n' "$have" "$need" | sort -V | head -n 1)" != "$need" ]; then
    export LD_LIBRARY_PATH="$here/usr/optional${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
for hook in "$here"/apprun-hooks/*.sh; do [ -f "$hook" ] && . "$hook"; done
exec "$here/usr/bin/glasstube" "$@"
EOF
chmod +x "$build/AppRun"

cd "$build"
export QMAKE=$qt/bin/qmake
export EXTRA_PLATFORM_PLUGINS="libqwayland.so" EXTRA_QT_MODULES="waylandcompositor;svg"
"$root/packaging/cache/linuxdeploy-x86_64.AppImage" --appdir "$app" \
    --desktop-file "$app/usr/share/applications/$id.desktop" \
    --icon-file "$app/usr/share/icons/hicolor/scalable/apps/$id.svg" \
    --custom-apprun "$build/AppRun" \
    --deploy-deps-only "$app/usr/plugins/styles" --deploy-deps-only "$app/usr/plugins/kf6/kwindowsystem" \
    --plugin qt >"$build/linuxdeploy.log" 2>&1 || { tail -30 "$build/linuxdeploy.log"; exit 1; }

# libass needs fribidi: AppImage's excludelist counts it as present everywhere, but lean systems lack it
cp -L /usr/lib/x86_64-linux-gnu/libfribidi.so.0 "$app/usr/lib/"

# GCC 13's C++ runtime goes aside; AppRun decides whether to use it
mkdir -p "$app/usr/optional"
for l in libstdc++.so.6 libgcc_s.so.1; do
    src=$(g++-13 -print-file-name="$l")
    rm -f "$app/usr/lib/$l"
    cp -L "$src" "$app/usr/optional/$l"
done
grep -ao 'GLIBCXX_3\.4\.[0-9]*' "$app/usr/optional/libstdc++.so.6" | sed 's/GLIBCXX_//' | sort -V | tail -n 1 >"$app/usr/optional/GLIBCXX"

mkdir -p "$app/usr/lib" && cp -a "$build/jre" "$app/usr/lib/jre"
# .DirIcon, the icon file managers and AppImage catalogs show: it must be a PNG (made from glasstube.svg by
# packaging/appimage/icon.sh), and appimagetool only makes it from <Icon>.png at the top of the AppDir
png=$app/usr/share/icons/hicolor/256x256/apps/$id.png
install -Dm644 "$root/packaging/glasstube-256.png" "$png"
ln -sf "usr/share/icons/hicolor/256x256/apps/$id.png" "$app/$id.png"
cp "$png" "$app/.DirIcon"

"$root/packaging/appimage/audit.sh" "$app"
out=$root/packaging/out/GlassTube-$version-x86_64.AppImage
# Update information: AppImageUpdate (and tools like it) look for the newest GitHub release's .zsync file, which
# appimagetool writes beside the AppImage; publish both. Override with GLASSTUBE_UPDATE_INFO, or set it empty for none.
update=${GLASSTUBE_UPDATE_INFO-gh-releases-zsync|musabalbahry|glasstube|latest|GlassTube-*-x86_64.AppImage.zsync}
rm -f "$out" "$out.zsync"
# run from the output folder: appimagetool writes the .zsync into the folder it runs in
(cd "$(dirname "$out")" && ARCH=x86_64 "$cache/appimagetool-x86_64.AppImage" --no-appstream ${update:+-u "$update"} "$app" "$out") \
    >"$build/appimagetool.log" 2>&1 || { tail -20 "$build/appimagetool.log"; exit 1; }
[ -z "$update" ] || [ -f "$out.zsync" ] || { echo "appimagetool made no $out.zsync" >&2; exit 1; }
echo "$out"

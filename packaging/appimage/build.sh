#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Builds packaging/out/GlassTube-<version>-x86_64.AppImage: GlassTube with Qt, KDE Frameworks, libmpv, the
# Breeze and Kvantum styles, KDE's platform theme, a small Java runtime, yt-dlp and Deno inside. It needs
# python3 (3.10 or newer) on the system it runs on, and a glibc as new as the one it was built with.
# Needs the engine built (engine/build.sh), a JDK 17+ with jlink, and the Kvantum and KDE platform theme
# plugins installed here (qt6-style-kvantum, plasma-integration).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
version=$(sed -n 's/^project(glasstube VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
id=io.github.musabalbahry.GlassTube
ytdlp=2026.11.23 ytdlp_sha=e8665ed64d6b9172773e812f891fb707a0cb1ee8d9ef4fc1acb00cabee4c5256
deno=2.9.8 deno_sha=e890975bc2549807bbcc0b584ffafda72cc7c93349dd99c80483dd784f6c4609
[ -f "$root/engine/build/dist/engine.jar" ] || { echo "Build the engine first: engine/build.sh" >&2; exit 1; }

cache=$root/packaging/cache
mkdir -p "$cache" "$root/packaging/out"
fetch() { # url file [sha256]
    if [ ! -s "$cache/$2" ]; then curl -fsSL -o "$cache/$2" "$1"; fi
    [ -z "${3:-}" ] || echo "$3  $cache/$2" | sha256sum -c --quiet -
    chmod +x "$cache/$2"
}
fetch "https://github.com/yt-dlp/yt-dlp/releases/download/$ytdlp/yt-dlp" yt-dlp "$ytdlp_sha"
fetch "https://github.com/denoland/deno/releases/download/v$deno/deno-x86_64-unknown-linux-gnu.zip" deno-x86_64-unknown-linux-gnu.zip "$deno_sha"
fetch https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage linuxdeploy-x86_64.AppImage
fetch https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage linuxdeploy-plugin-qt-x86_64.AppImage
fetch https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage appimagetool-x86_64.AppImage
export APPIMAGE_EXTRACT_AND_RUN=1 # no FUSE needed to run the tools

build=$root/build-pkg/appimage
app=$build/AppDir
rm -rf "$app" "$build/jre"
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DGLASSTUBE_TESTS=OFF -DGLASSTUBE_APP_ID=$id >/dev/null
cmake --build "$build"
DESTDIR=$app cmake --install "$build" >/dev/null
install -Dm755 "$cache/yt-dlp" "$app/usr/share/glasstube/bin/yt-dlp"
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extract('deno', sys.argv[2])" \
    "$cache/deno-x86_64-unknown-linux-gnu.zip" "$app/usr/share/glasstube/bin"
chmod 755 "$app/usr/share/glasstube/bin/deno"

# a Java runtime with only what the engine uses (added after linuxdeploy, which must not rearrange it) (jdeps --print-module-deps, plus TLS and DNS)
jlink=${JAVA_HOME:+$JAVA_HOME/bin/}jlink
"$jlink" --add-modules java.base,java.instrument,java.management,java.sql,java.naming,java.logging,java.xml,jdk.unsupported,jdk.crypto.ec \
    --strip-debug --no-man-pages --no-header-files --compress=zip-6 --output "$build/jre"

# the styles and KDE's platform theme, so it follows your desktop's look as the other packages do
qtplugins=$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null || echo /usr/lib/x86_64-linux-gnu/qt6/plugins)
mkdir -p "$app/usr/plugins/styles" "$app/usr/plugins/platformthemes"
cp "$qtplugins/styles/libkvantum.so" "$qtplugins/styles/breeze6.so" "$app/usr/plugins/styles/"
cp "$qtplugins/platformthemes/KDEPlasmaPlatformTheme6.so" "$app/usr/plugins/platformthemes/"
# KWindowSystem's plugins: without them KWin is never asked for the blur behind the window
mkdir -p "$app/usr/plugins/kf6/kwindowsystem"
cp "$qtplugins"/kf6/kwindowsystem/*.so "$app/usr/plugins/kf6/kwindowsystem/"

cat >"$build/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
export JAVA_HOME="$here/usr/lib/jre"
for hook in "$here"/apprun-hooks/*.sh; do [ -f "$hook" ] && . "$hook"; done
exec "$here/usr/bin/glasstube" "$@"
EOF
chmod +x "$build/AppRun"

cd "$build"
export QMAKE=$(command -v qmake6 || echo /usr/lib/qt6/bin/qmake)
export EXTRA_PLATFORM_PLUGINS="libqwayland.so" EXTRA_QT_MODULES="waylandcompositor"
"$cache/linuxdeploy-x86_64.AppImage" --appdir "$app" \
    --desktop-file "$app/usr/share/applications/$id.desktop" \
    --icon-file "$app/usr/share/icons/hicolor/scalable/apps/$id.svg" \
    --custom-apprun "$build/AppRun" \
    --deploy-deps-only "$app/usr/plugins/styles" --deploy-deps-only "$app/usr/plugins/platformthemes" --deploy-deps-only "$app/usr/plugins/kf6/kwindowsystem" \
    --plugin qt >"$build/linuxdeploy.log" 2>&1 || { tail -30 "$build/linuxdeploy.log"; exit 1; }
mkdir -p "$app/usr/lib" && cp -a "$build/jre" "$app/usr/lib/jre"
out=$root/packaging/out/GlassTube-$version-x86_64.AppImage
ARCH=x86_64 "$cache/appimagetool-x86_64.AppImage" --no-appstream "$app" "$out" >"$build/appimagetool.log" 2>&1 \
    || { tail -20 "$build/appimagetool.log"; exit 1; }
echo "$out"

#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Runs inside the Ubuntu 22.04 workshop (see Dockerfile; build.sh starts it). Builds everything GlassTube's
# AppImage carries that Ubuntu 22.04 has too old or not at all, into /opt/deps, and installs Qt into /opt/qt.
# Each part leaves a stamp in /opt/deps/.done, so running this again only builds what is missing.
# Sources are kept in /src (packaging/cache/jammy on the host) and checked against the sums below.
set -euo pipefail
jobs=${JOBS:-6}
prefix=/opt/deps
qtver=6.10.2
qt=/opt/qt/$qtver/gcc_64
mkdir -p "$prefix/.done" /src /tmp/b
export PATH=$prefix/bin:$qt/bin:$PATH
export PKG_CONFIG_PATH=$prefix/lib/pkgconfig:$prefix/lib/x86_64-linux-gnu/pkgconfig:$prefix/share/pkgconfig
export LD_LIBRARY_PATH=$prefix/lib:$prefix/lib/x86_64-linux-gnu:$qt/lib
export CMAKE_PREFIX_PATH="$qt;$prefix"
export CFLAGS="-O2 -fPIC" CXXFLAGS="-O2 -fPIC"

# name | url | sha256
sources='
wayland             https://gitlab.freedesktop.org/wayland/wayland/-/releases/1.24.0/downloads/wayland-1.24.0.tar.xz
wayland-protocols   https://gitlab.freedesktop.org/wayland/wayland-protocols/-/releases/1.47/downloads/wayland-protocols-1.47.tar.xz
plasma-wayland-protocols https://download.kde.org/stable/plasma-wayland-protocols/plasma-wayland-protocols-1.23.0.tar.xz
xcb-util-cursor     https://xcb.freedesktop.org/dist/xcb-util-cursor-0.1.5.tar.xz
libva               https://github.com/intel/libva/releases/download/2.22.0/libva-2.22.0.tar.bz2
nv-codec-headers    https://github.com/FFmpeg/nv-codec-headers/releases/download/n13.0.19.0/nv-codec-headers-13.0.19.0.tar.gz
dav1d               https://code.videolan.org/videolan/dav1d/-/archive/1.5.2/dav1d-1.5.2.tar.bz2
ffmpeg              https://ffmpeg.org/releases/ffmpeg-8.0.1.tar.xz
libass              https://github.com/libass/libass/releases/download/0.17.5/libass-0.17.5.tar.gz
uchardet            https://www.freedesktop.org/software/uchardet/releases/uchardet-0.0.8.tar.xz
mpv                 https://github.com/mpv-player/mpv/archive/refs/tags/v0.42.0.tar.gz
extra-cmake-modules https://download.kde.org/stable/frameworks/6.24/extra-cmake-modules-6.24.0.tar.xz
kcoreaddons         https://download.kde.org/stable/frameworks/6.24/kcoreaddons-6.24.0.tar.xz
kconfig             https://download.kde.org/stable/frameworks/6.24/kconfig-6.24.0.tar.xz
kwindowsystem       https://download.kde.org/stable/frameworks/6.24/kwindowsystem-6.24.0.tar.xz
karchive            https://download.kde.org/stable/frameworks/6.24/karchive-6.24.0.tar.xz
kguiaddons          https://download.kde.org/stable/frameworks/6.24/kguiaddons-6.24.0.tar.xz
ki18n               https://download.kde.org/stable/frameworks/6.24/ki18n-6.24.0.tar.xz
kwidgetsaddons      https://download.kde.org/stable/frameworks/6.24/kwidgetsaddons-6.24.0.tar.xz
kcolorscheme        https://download.kde.org/stable/frameworks/6.24/kcolorscheme-6.24.0.tar.xz
kcodecs             https://download.kde.org/stable/frameworks/6.24/kcodecs-6.24.0.tar.xz
kconfigwidgets      https://download.kde.org/stable/frameworks/6.24/kconfigwidgets-6.24.0.tar.xz
kiconthemes         https://download.kde.org/stable/frameworks/6.24/kiconthemes-6.24.0.tar.xz
knotifications      https://download.kde.org/stable/frameworks/6.24/knotifications-6.24.0.tar.xz
frameworkintegration https://download.kde.org/stable/frameworks/6.24/frameworkintegration-6.24.0.tar.xz
breeze              https://download.kde.org/stable/plasma/6.6.5/breeze-6.6.5.tar.xz
kvantum             https://github.com/tsujan/Kvantum/archive/refs/tags/V1.1.6.tar.gz
'
# Git sources (they carry submodules): name | url | tag | commit
gits='
luajit      https://github.com/openresty/luajit2.git v2.1-20261117 2769af8852a4b32687dfdfc55040c4cb4e6a8417
libplacebo  https://github.com/haasn/libplacebo.git  v7.387.0      275f7dea27924cdd34ab2e6c20e448b6bc4fab65
'
sums=/glasstube/packaging/appimage/sources.sha256 # written on the first download, checked on every later one; committed

fetch() { # name -> unpacked source dir on stdout
    local name=$1 url file
    url=$(awk -v n="$name" '$1 == n {print $2}' <<<"$sources")
    if [ -n "$url" ]; then
        file=/src/$(basename "$url")
        [ "$name" = mpv ] && file=/src/mpv-$(basename "$url")
        [ "$name" = kvantum ] && file=/src/kvantum-$(basename "$url")
        if [ ! -s "$file" ]; then curl -fsSL --retry 3 -o "$file.part" "$url" && mv "$file.part" "$file"; fi
        if grep -q " $(basename "$file")\$" "$sums" 2>/dev/null; then
            (cd /src && grep " $(basename "$file")\$" "$sums" | sha256sum -c --quiet -) >&2
        else
            (cd /src && sha256sum "$(basename "$file")" >>"$sums")
        fi
        rm -rf "/tmp/b/$name" && mkdir -p "/tmp/b/$name"
        tar -xf "$file" -C "/tmp/b/$name" --strip-components=1
    else
        read -r _ url tag commit < <(awk -v n="$name" '$1 == n' <<<"$gits")
        if [ ! -d "/src/$name.git" ]; then
            git clone -q --recursive --branch "$tag" "$url" "/src/$name.git" >&2
        fi
        [ "$(git -C "/src/$name.git" rev-parse HEAD)" = "$commit" ] || { echo "$name: not commit $commit" >&2; exit 1; }
        rm -rf "/tmp/b/$name" && cp -a "/src/$name.git" "/tmp/b/$name"
    fi
    echo "/tmp/b/$name"
}

step() { # name command... ; runs once
    local name=$1; shift
    [ -f "$prefix/.done/$name" ] && return
    echo "==== $name" >&2
    mkdir -p /opt/deps/.logs
    # in a job of its own: `set -e` still stops it at the first failing command (it would not on the left of ||)
    "$@" >"/opt/deps/.logs/$name.log" 2>&1 &
    if ! wait $!; then tail -40 "/opt/deps/.logs/$name.log" >&2; echo "FAILED: $name" >&2; exit 1; fi
    rm -rf "/tmp/b/$name"
    touch "$prefix/.done/$name"
}

meson_build() { # name [meson options]
    local d; d=$(fetch "$1"); shift
    meson setup "$d/build" "$d" --prefix="$prefix" --libdir=lib --buildtype=release "$@"
    ninja -C "$d/build" -j"$jobs" install
}
cmake_build() { # name [cmake options]
    local d; d=$(fetch "$1"); shift
    cmake -S "$d" -B "$d/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
        -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_TESTING=OFF -DBUILD_QCH=OFF -DBUILD_PYTHON_BINDINGS=OFF \
        -DKDE_INSTALL_USE_QT_SYS_PATHS=OFF -DKDE_INSTALL_PLUGINDIR=lib/plugins -DKDE_INSTALL_QTPLUGINDIR=lib/plugins "$@"
    cmake --build "$d/build" -j"$jobs"
    cmake --install "$d/build"
}
kf() { step "$1" cmake_build "$@"; }

qt_install() {
    cd /tmp && python3 -m aqt install-qt -O /opt/qt linux desktop "$qtver" linux_gcc_64 -m qtimageformats
}
step qt qt_install

# ---- display: newer Wayland (KWindowSystem's protocols need it) and xcb-util-cursor (Qt's xcb plugin needs it)
step wayland meson_build wayland -Ddocumentation=false -Dtests=false
step wayland-protocols meson_build wayland-protocols -Dtests=false
kf extra-cmake-modules
kf plasma-wayland-protocols
xcbcursor() { local d; d=$(fetch xcb-util-cursor); (cd "$d" && ./configure --prefix="$prefix" --libdir="$prefix/lib" && make -j"$jobs" install); }
step xcb-util-cursor xcbcursor

# ---- mpv and what it plays with (versions follow packaging/flatpak's manifest)
step libva meson_build libva -Dwith_x11=yes -Dwith_wayland=yes -Dwith_glx=no
nvheaders() { local d; d=$(fetch nv-codec-headers); make -C "$d" PREFIX="$prefix" install; }
step nv-codec-headers nvheaders
step dav1d meson_build dav1d -Denable_tools=false -Denable_tests=false
ffmpeg_build() {
    local d; d=$(fetch ffmpeg)
    (cd "$d" && ./configure --prefix="$prefix" --cc="$CC" --cxx="$CXX" --enable-shared --disable-static \
        --disable-programs --disable-doc --disable-debug --disable-avdevice --disable-encoders \
        --enable-encoder=png,mjpeg --enable-gnutls --enable-libdav1d --enable-vaapi --enable-nvdec \
        --enable-ffnvcodec --disable-vulkan --disable-libxcb --disable-sdl2 --disable-xlib \
     && make -j"$jobs" && make install)
}
step ffmpeg ffmpeg_build
luajit_build() { local d; d=$(fetch luajit); make -C "$d" -j"$jobs" PREFIX="$prefix" CC="$CC" && make -C "$d" PREFIX="$prefix" install; }
step luajit luajit_build
step libplacebo meson_build libplacebo -Ddemos=false -Dvulkan=disabled -Dtests=false -Dshaderc=disabled -Dglslang=disabled
step libass meson_build libass -Dfontconfig=enabled -Dlibunibreak=disabled
step uchardet cmake_build uchardet -DBUILD_STATIC=OFF -DBUILD_BINARY=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5
step mpv meson_build mpv -Dlibmpv=true -Dcplayer=false -Dlua=luajit -Ddebug=false -Dbuild-date=false \
    -Dpipewire=disabled -Djack=disabled -Dsndio=disabled -Dpulse=enabled -Dalsa=enabled -Dmanpage-build=disabled \
    -Dvulkan=disabled -Ddrm=disabled -Dcdda=disabled -Ddvdnav=disabled -Dlibbluray=disabled -Dlibarchive=disabled \
    -Drubberband=disabled -Dzimg=disabled -Dlcms2=disabled -Djavascript=disabled -Dsdl2-audio=disabled \
    -Dvaapi=enabled -Dcuda-hwaccel=enabled -Dcuda-interop=enabled

# ---- KDE Frameworks GlassTube uses, and what the Breeze style needs
kf kcoreaddons -DKCOREADDONS_USE_QML=OFF -DENABLE_PROCSTAT=OFF -DUSE_DBUS=ON
kf kconfig -DKCONFIG_USE_QML=OFF -DKCONFIG_USE_GUI=ON
kf kwindowsystem -DKWINDOWSYSTEM_QML=OFF -DKWINDOWSYSTEM_X11=ON -DKWINDOWSYSTEM_WAYLAND=ON
kf karchive -DWITH_LIBZSTD=OFF -DWITH_OPENSSL=OFF -DCMAKE_DISABLE_FIND_PACKAGE_OpenSSL=ON # OpenSSL comes from the system, for Qt too
kf kguiaddons -DWITH_WAYLAND=ON -DWITH_X11=ON -DBUILD_GEO_SCHEME_HANDLER=OFF -DUSE_DBUS=ON
kf ki18n -DBUILD_WITH_QML=OFF
kf kwidgetsaddons
kf kcolorscheme
kf kcodecs
kf kconfigwidgets
kf kiconthemes -DKICONTHEMES_USE_QTQUICK=OFF -DUSE_BreezeIcons=OFF
kf knotifications -DUSE_DBUS=ON -DBUILD_WITH_QML=OFF
kf frameworkintegration -DBUILD_KPACKAGE_INSTALL_HANDLERS=OFF
kf breeze -DBUILD_QT5=OFF -DBUILD_QT6=ON -DWITH_DECORATIONS=OFF -DWITH_WALLPAPERS=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Qt6Quick=ON -DCMAKE_DISABLE_FIND_PACKAGE_KF6KCMUtils=ON # GlassTube is Qt Widgets only: no Kirigami, no settings module
kvantum_build() {
    local d; d=$(fetch kvantum)
    cmake -S "$d/Kvantum" -B "$d/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
        -DENABLE_QT5=OFF -DCMAKE_INSTALL_LIBDIR=lib
    cmake --build "$d/build" -j"$jobs"
    cmake --install "$d/build"
}
step kvantum kvantum_build
echo "==== all built" >&2

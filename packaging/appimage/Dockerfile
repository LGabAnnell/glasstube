# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# The workshop the AppImage is built in: Ubuntu 22.04 (glibc 2.35), so the AppImage runs there and on anything
# newer. Only the toolchain and Ubuntu's own development files live in this image; Qt, KDE Frameworks, the styles
# and the mpv stack are built by deps.sh into build-pkg/appimage-jammy/ on the host, so a failed step can be
# resumed without rebuilding everything.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8
RUN apt-get update && apt-get install -y --no-install-recommends software-properties-common gpg-agent ca-certificates \
 && add-apt-repository -y ppa:ubuntu-toolchain-r/test \
 && apt-get update && apt-get install -y --no-install-recommends \
    gcc-13 g++-13 make nasm yasm pkg-config gettext gperf bison flex git curl xz-utils bzip2 unzip file patchelf \
    desktop-file-utils squashfs-tools zsync \
    libgl1-mesa-dev libegl1-mesa-dev libgles2-mesa-dev libgbm-dev libdrm-dev \
    libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxinerama-dev libxss-dev libxv-dev libxpresent-dev \
    libxfixes-dev libxrender-dev libxcursor-dev libxi-dev libxkbcommon-dev libxkbcommon-x11-dev \
    libxcb1-dev libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 libxcb-xinerama0 libxcb-xkb1 \
    libxcb-shape0 libxcb-randr0 libxcb-sync1 libxcb-xfixes0 libxcb-shm0 libxcb-util1 libxcb-render0-dev \
    libxcb-util-dev libxcb-image0-dev libxcb-render-util0-dev libxcb-dri3-dev libxcb-present-dev libxcb-sync-dev \
    libxcb-xfixes0-dev libxcb-randr0-dev libxcb-shm0-dev libxcb-xkb-dev libxcb-icccm4-dev libxcb-keysyms1-dev \
    libxcb-res0-dev libxcb-shape0-dev libxcb-ewmh-dev libxcb-composite0-dev libxcb-damage0-dev libxshmfence-dev \
    libsm-dev libice-dev libudev-dev libcanberra-dev \
    libfontconfig1-dev libfreetype6-dev libharfbuzz-dev libfribidi-dev libpng-dev libjpeg-dev \
    libdbus-1-dev libglib2.0-dev libasound2-dev libpulse-dev libgnutls28-dev zlib1g-dev libbz2-dev liblzma-dev \
    libzstd-dev libxml2-dev libexpat1-dev libffi-dev libssl-dev libcap-dev iso-codes \
 && rm -rf /var/lib/apt/lists/*
ENV CC=gcc-13 CXX=g++-13
# A current Python for the build tools (Meson, CMake, aqtinstall); the same build goes into the AppImage
ARG PYTHON_URL=https://github.com/astral-sh/python-build-standalone/releases/download/20261124/cpython-3.12.16+20261124-x86_64-unknown-linux-gnu-install_only.tar.gz
RUN curl -fsSL "$PYTHON_URL" | tar -xz -C /opt && /opt/python/bin/python3 -m pip install --no-cache-dir \
    cmake==3.31.6 meson==1.9.1 ninja==1.13.0 aqtinstall==3.3.0 jinja2 glad2
ENV PATH=/opt/python/bin:$PATH

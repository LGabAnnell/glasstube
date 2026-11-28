#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# audit.sh APPDIR: fails when a program or library in the AppDir needs a glibc newer than the oldest system
# the AppImage is for (Ubuntu 22.04, glibc 2.35), or a library that is neither inside nor one every system has
# (AppImage's excludelist, which linuxdeploy also follows).
set -euo pipefail
app=${1:?usage: audit.sh APPDIR}
max=${GLIBC_MAX:-2.35}
here=$(cd "$(dirname "$0")" && pwd)
list=$here/../cache/excludelist
[ -s "$list" ] || curl -fsSL -o "$list" https://raw.githubusercontent.com/AppImageCommunity/pkg2appimage/master/excludelist
allowed=$(sed 's/#.*//; s/[[:space:]]//g; /^$/d' "$list")
# also expected from the system: the C runtime's own parts and what AppRun chooses between
allowed+=$'\n'"libc.so.6"$'\n'"libm.so.6"$'\n'"libpthread.so.0"$'\n'"libdl.so.2"$'\n'"librt.so.1"$'\n'"ld-linux-x86-64.so.2"
allowed+=$'\n'"libstdc++.so.6"$'\n'"libgcc_s.so.1"$'\n'"libmvec.so.1"$'\n'"libutil.so.1"$'\n'"libresolv.so.2"

inside=$(find "$app" \( -type f -o -type l \) -name '*.so*' -printf '%f\n' | sort -u)
bad=0
while IFS= read -r -d '' f; do
    head -c 4 "$f" 2>/dev/null | grep -q $'\x7fELF' || continue
    need=$(readelf -V --wide "$f" 2>/dev/null | grep -o 'Name: GLIBC_[0-9.]*' | sed 's/Name: GLIBC_//' | sort -uV | tail -n 1 || true)
    if [ -n "$need" ] && [ "$(printf '%s\n%s\n' "$need" "$max" | sort -V | tail -n 1)" != "$max" ]; then
        echo "needs glibc $need: ${f#"$app"/}"
        bad=1
    fi
    for lib in $(readelf -d "$f" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | sed 's|.*/||'); do # a few name a path ($ORIGIN/...)
        grep -qxF "$lib" <<<"$inside" || grep -qxF "$lib" <<<"$allowed" || { echo "missing $lib (needed by ${f#"$app"/})"; bad=1; }
    done
done < <(find "$app" -type f -print0)
# OpenSSL must be the system's: Qt loads libssl from there, and a bundled libcrypto of another version breaks TLS
if find "$app" -name 'libssl.so*' -o -name 'libcrypto.so*' | grep -q .; then
    echo "OpenSSL is inside; it must come from the system:"; find "$app" -name 'libssl.so*' -o -name 'libcrypto.so*'
    bad=1
fi
[ "$bad" = 0 ] && echo "audit: everything runs with glibc $max and finds its libraries"
exit "$bad"

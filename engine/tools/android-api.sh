#!/bin/sh
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
# Rewrites android-api.txt: every android.* class the engine's jars refer to that the shim does not provide.
# Run after engine/build.sh when the upstream modules change; then build again.
cd "$(dirname "$(readlink -f "$0")")/.." || exit 1
d=build/dist
jars=$(ls $d/lib/*.jar | grep -v android-stubs)
cp=$(echo $jars | tr ' ' ':'):$d/shim.jar
{
    echo "# Android API classes the engine's code refers to (jdeps over engine.jar, shim.jar and lib/)."
    echo "# StubGen turns these, with their parents, into build/dist/lib/zz-android-stubs.jar. Regenerate with tools/android-api.sh."
    jdeps -verbose:class -cp "$cp" --multi-release 17 $d/engine.jar $d/shim.jar $jars 2>/dev/null \
        | grep -E -- '-> android\.' | grep 'not found' | awk '{print $3}' | sort -u
} > android-api.txt.new
# classes seen loading at run time stay listed even if jdeps misses them
grep -v '^#' android-api.txt 2>/dev/null >> android-api.txt.new
{ grep '^#' android-api.txt.new | head -2; grep -v '^#' android-api.txt.new | sort -u; } > android-api.txt
rm android-api.txt.new
echo "$(grep -vc '^#' android-api.txt) classes in android-api.txt"

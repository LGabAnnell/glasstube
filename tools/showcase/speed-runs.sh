#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# The speed measurements (website/SPEED.md): each task, three cold runs of each app, alternating so a slow moment
# of the connection does not land on one app only. Recordings go to OUT_DIR/<task>-<app>-<n>.
#   tools/showcase/speed-runs.sh OUT_DIR
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?folder}
search="https://www.youtube.com/results?search_query=blender+open+movie"
watch="https://www.youtube.com/watch?v=aqz-KE-bpKQ&t=60"
for n in 1 2 3; do
    for app in glasstube browser; do
        [ $n = 2 ] && app=$([ $app = glasstube ] && echo browser || echo glasstube) # the other one first, next time
        "$here/bench.sh" $app "$search" "$out/search-$app-$n" 18 >/dev/null 2>&1
        "$here/bench.sh" $app "$watch" "$out/watch-$app-$n" 25 >/dev/null 2>&1
        echo "run $n $app done"
    done
done

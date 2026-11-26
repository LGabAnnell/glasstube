#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
#
# Makes the clip every made-up video plays (--sample, and the tests): two minutes of a slow gradient
# with the time in the middle, a quiet tone, and 24 subtitle lines. Tests read its length and subtitles.
#   tools/make-sample-clip.sh build/sample.mp4
set -eu
out=${1:-build/sample.mp4}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for i in $(seq 0 23); do
    printf '%d\n00:%02d:%02d,000 --> 00:%02d:%02d,000\nSample subtitle line %d\n\n' \
        $((i + 1)) $((i * 5 / 60)) $((i * 5 % 60)) $(((i * 5 + 4) / 60)) $(((i * 5 + 4) % 60)) $((i + 1))
done >"$work/subs.srt"
ffmpeg -v error -y \
    -f lavfi -i "gradients=s=1920x1080:r=60:d=120:c0=0xb87850:c1=0x5a8a86:c2=0x1d3a52:nb_colors=3:speed=0.004" \
    -f lavfi -i "sine=frequency=330:sample_rate=44100:duration=120" \
    -i "$work/subs.srt" \
    -filter_complex "[0:v]drawtext=text='%{pts\:hms}':fontsize=84:fontcolor=0xe8eef2:x=(w-tw)/2:y=(h-th)/2[v];[1:a]volume=0.05[a]" \
    -map "[v]" -map "[a]" -map 2:s -c:v libx264 -preset veryfast -crf 28 -pix_fmt yuv420p -c:a aac -ac 1 -c:s mov_text -t 120 "$out"
echo "$out"

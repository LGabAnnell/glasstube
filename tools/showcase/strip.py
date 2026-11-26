# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""One area of a bench.sh recording, every tenth of a second, with times: to read by eye when something
first appeared (timing.py's guesses are checked against these).

    strip.py DIR x,y,w,h FROM TO OUT.jpg
"""
import os, subprocess, sys
from PIL import Image, ImageDraw
d, box, t_from, t_to, out = sys.argv[1], tuple(map(int, sys.argv[2].split(','))), float(sys.argv[3]), float(sys.argv[4]), sys.argv[5]
t0, fps, W, H = open(os.path.join(d, 'start.txt')).read().split()
t0, fps, W, H = float(t0), float(fps), int(W), int(H)
launch = float(open(os.path.join(d, 'launch.txt')).read())
p = subprocess.Popen(['ffmpeg', '-v', 'quiet', '-i', os.path.join(d, 'raw.mkv'), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE)
tiles, k, next_t = [], 0, t_from
while True:
    b = p.stdout.read(W * H * 3)
    if len(b) < W * H * 3: break
    t = t0 + k / fps - launch
    k += 1
    if t < next_t: continue
    if t > t_to: break
    tiles.append((t, Image.frombuffer('RGB', (W, H), b, 'raw', 'RGB', 0, 1).crop((box[0], box[1], box[0] + box[2], box[1] + box[3])).resize((160, 92))))
    next_t += 0.1
p.kill()
cols = 10
sheet = Image.new('RGB', (cols * 160, ((len(tiles) + cols - 1) // cols) * 108), (25, 25, 25))
dr = ImageDraw.Draw(sheet)
for i, (t, im) in enumerate(tiles):
    x, y = (i % cols) * 160, (i // cols) * 108
    sheet.paste(im, (x, y)); dr.text((x + 4, y + 93), '%.1f' % t, fill=(255, 255, 0))
sheet.save(out, quality=85)

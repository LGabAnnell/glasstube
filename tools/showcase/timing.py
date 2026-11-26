# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""Reads a bench.sh recording and says how long the page took, from the moment the app was started.

    timing.py DIR [--moving x,y,w,h] [--sheet OUT.jpg]

done:    when the screen last changed: after it, every frame is within a hair of the last one
         (for a page of pictures, the moment it looks finished)
moving:  when the given area first showed a picture in colour that kept changing over the next second:
         a video playing (not a grey placeholder, a spinner, or a still cover picture)
--sheet  a picture of the recording every half second, with times, to check the numbers by eye
"""
import argparse, os, subprocess
from PIL import Image, ImageDraw, ImageChops, ImageStat

p = argparse.ArgumentParser()
p.add_argument('dir'); p.add_argument('--moving'); p.add_argument('--sheet'); p.add_argument('--every', type=float, default=0.5)
a = p.parse_args()
t0, fps, W, H = open(os.path.join(a.dir, 'start.txt')).read().split()
t0, fps, W, H = float(t0), float(fps), int(W), int(H)
launch = float(open(os.path.join(a.dir, 'launch.txt')).read())
proc = subprocess.Popen(['ffmpeg', '-v', 'quiet', '-i', os.path.join(a.dir, 'raw.mkv'), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE)
small, region, shots = [], [], []
box = tuple(map(int, a.moving.split(','))) if a.moving else None
k = 0
next_shot = 0.0
while True:
    b = proc.stdout.read(W * H * 3)
    if len(b) < W * H * 3: break
    img = Image.frombuffer('RGB', (W, H), b, 'raw', 'RGB', 0, 1)
    t = t0 + k / fps - launch
    small.append((t, img.resize((320, 200)).convert('L')))
    if box:
        r = img.crop((box[0], box[1], box[0] + box[2], box[1] + box[3])).resize((160, 90))
        region.append((t, r.convert('L'), ImageStat.Stat(r.convert('HSV')).mean[1]))
    if a.sheet and t >= next_shot:
        shots.append((t, img.resize((400, 250))))
        next_shot += a.every
    k += 1

def diff(x, y): return ImageStat.Stat(ImageChops.difference(x, y)).mean[0]
final = small[-1][1]
done = None
for t, im in reversed(small):
    if diff(im, final) > 1.5:
        break
    done = t
print('done   %.2f s' % done if done is not None else 'done   ?')
if box:
    moving = None
    half = int(fps / 2)
    for i in range(len(region) - 2 * half):
        t, im, sat = region[i]
        if sat > 35 and diff(im, region[i + half][1]) > 2.5 and diff(region[i + half][1], region[i + 2 * half][1]) > 2.5:
            moving = t
            break
    print('moving %.2f s' % moving if moving is not None else 'moving ?')
if a.sheet:
    cols = 6
    rows = (len(shots) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * 400, rows * 270), (30, 30, 30))
    d = ImageDraw.Draw(sheet)
    for i, (t, im) in enumerate(shots):
        x, y = (i % cols) * 400, (i // cols) * 270
        sheet.paste(im, (x, y))
        d.text((x + 6, y + 252), '%.1f s' % t, fill=(255, 255, 0))
    sheet.save(a.sheet, quality=80)

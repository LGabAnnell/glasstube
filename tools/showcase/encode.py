# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""Recorded frames to a video at an even pace, with the scene's pointer drawn in.

    encode.py FRAMES LOG OUT.mp4 --offset X,Y [--crop x,y,w,h] [--fps 30] [--scale 1.0] [--poster OUT.jpg]

The log (from showcase) has the scene's start and end marks and every pointer position, in the
window's coordinates; --offset is where the window was on the screen.
"""
import argparse, bisect, math, os, subprocess
from PIL import Image, ImageDraw, ImageFilter

p = argparse.ArgumentParser()
p.add_argument('frames'); p.add_argument('log'); p.add_argument('out')
p.add_argument('--offset', default='0,0'); p.add_argument('--crop'); p.add_argument('--fps', type=float, default=30)
p.add_argument('--scale', type=float, default=1.0); p.add_argument('--poster'); p.add_argument('--lead', type=float, default=0.3)
p.add_argument('--no-cursor', action='store_true')
p.add_argument('--crf', default='20', help='x264 quality: lower is better (14 for footage that is edited further)')
p.add_argument('--cursor-scale', type=float, default=1.0, help='the app ran at this display scale: its logged (logical) positions are multiplied by it')
p.add_argument('--cursor-json', help='also write the pointer path and clicks here, in the output picture\'s pixels and seconds from its start')
a = p.parse_args()
ox, oy = map(float, a.offset.split(','))
cs = a.cursor_scale

t0, rec_fps, RW, RH = open(os.path.join(a.frames, 'start.txt')).read().split()
t0, rec_fps, RW, RH = float(t0), float(rec_fps), int(RW), int(RH)
marks, cursor, clicks = {}, [], []
for line in open(a.log):
    parts = line.split()
    if len(parts) < 2: continue
    t, what = float(parts[0]), parts[1]
    if what == 'mark': marks[parts[2]] = t
    elif what == 'cursor': cursor.append((t, float(parts[2]) * cs + ox, float(parts[3]) * cs + oy))
    elif what == 'click': clicks.append((t, float(parts[2]) * cs + ox, float(parts[3]) * cs + oy))
start, end = marks['begin'] - a.lead, marks['end']

def arrow(scale=1.0):
    """A plain arrow pointer, white with a dark edge and a soft shadow, drawn large then made small."""
    k = 4
    pts = [(0, 0), (0, 17), (4.2, 13.2), (7, 19.6), (9.8, 18.4), (7.1, 12.2), (12.5, 12.2)]
    size = (int(22 * scale * k), int(26 * scale * k))
    img = Image.new('RGBA', size, (0, 0, 0, 0))
    sh = Image.new('RGBA', size, (0, 0, 0, 0))
    q = [((x + 2) * scale * k, (y + 2) * scale * k) for x, y in pts]
    ImageDraw.Draw(sh).polygon([(x + 1.5 * k, y + 2 * k) for x, y in q], fill=(0, 0, 0, 90))
    sh = sh.filter(ImageFilter.GaussianBlur(2 * k))
    img.alpha_composite(sh)
    d = ImageDraw.Draw(img)
    d.polygon(q, fill=(255, 255, 255, 255), outline=(20, 20, 20, 255), width=int(1.3 * k * scale))
    return img.resize((size[0] // k, size[1] // k), Image.LANCZOS)
ARROW = arrow(1.4 * cs)

def where(t):
    if not cursor: return None
    i = bisect.bisect_right([c[0] for c in cursor], t)
    if i == 0: return cursor[0][1:]
    if i >= len(cursor): return cursor[-1][1:]
    (t0, x0, y0), (t1, x1, y1) = cursor[i - 1], cursor[i]
    f = (t - t0) / max(1e-6, t1 - t0)
    return x0 + (x1 - x0) * f, y0 + (y1 - y0) * f

class Reader:
    """The recording, decoded in order; frame_at only ever moves forward."""
    def __init__(self):
        self.p = subprocess.Popen(['ffmpeg', '-v', 'quiet', '-i', os.path.join(a.frames, 'raw.mkv'), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE)
        self.k, self.img = -1, None
    def frame_at(self, t):
        want = max(0, int(round((t - t0) * rec_fps)))
        while self.k < want:
            b = self.p.stdout.read(RW * RH * 3)
            if len(b) < RW * RH * 3: break
            self.img = Image.frombuffer('RGB', (RW, RH), b, 'raw', 'RGB', 0, 1)
            self.k += 1
        return self.img.copy()
reader = Reader()
frame_at = reader.frame_at

crop = tuple(map(int, a.crop.split(','))) if a.crop else None
W, H = (crop[2], crop[3]) if crop else (RW, RH)
W, H = int(W * a.scale) // 2 * 2, int(H * a.scale) // 2 * 2
enc = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % (W, H), '-r', str(a.fps), '-i', '-',
                        '-c:v', 'libx264', '-preset', 'slow', '-crf', a.crf, '-pix_fmt', 'yuv420p', '-movflags', '+faststart', a.out], stdin=subprocess.PIPE)
n = int((end - start) * a.fps)
poster = None
for k in range(n):
    t = start + k / a.fps
    img = frame_at(t).convert('RGBA')
    if not a.no_cursor:
        for (tc, x, y) in clicks:
            age = t - tc
            if 0 <= age < 0.45:
                r = (6 + 26 * age / 0.45) * cs
                ring = Image.new('RGBA', img.size, (0, 0, 0, 0))
                ImageDraw.Draw(ring).ellipse((x - r, y - r, x + r, y + r), outline=(255, 255, 255, int(200 * (1 - age / 0.45))), width=3)
                img.alpha_composite(ring)
        c = where(t)
        if c and t >= (cursor[0][0] if cursor else 0) - 0.2:
            img.alpha_composite(ARROW, (int(round(c[0] - 2)), int(round(c[1] - 2))))
    img = img.convert('RGB')
    if crop: img = img.crop((crop[0], crop[1], crop[0] + crop[2], crop[1] + crop[3]))
    if a.scale != 1.0 or img.size != (W, H): img = img.resize((W, H), Image.LANCZOS)
    enc.stdin.write(img.tobytes())
    if a.poster and k == n - 1: img.save(a.poster, quality=90)
enc.stdin.close(); enc.wait()
reader.p.kill()
if a.cursor_json:
    import json
    k = W / (crop[2] if crop else RW)
    def place(x, y):
        return round(((x - crop[0]) if crop else x) * k, 1), round(((y - crop[1]) if crop else y) * k, 1)
    json.dump({'fps': a.fps, 'size': [W, H], 'duration': n / a.fps,
               'cursor': [[round(t - start, 4), *place(x, y)] for t, x, y in cursor],
               'clicks': [[round(t - start, 4), *place(x, y)] for t, x, y in clicks]}, open(a.cursor_json, 'w'))
print('%s: %d frames, %.1f s' % (a.out, n, n / a.fps))

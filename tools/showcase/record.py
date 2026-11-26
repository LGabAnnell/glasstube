# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""Records KWin's whole picture (effects included) at an even 30 frames a second, until stopped.

    record.py OUT_DIR

The frames go straight into OUT_DIR/raw.mkv (near lossless; raw frames would be half a gigabyte a
second), and OUT_DIR/start.txt holds the time of the first frame on the monotonic clock, so encode.py
can line the video up with the scene's log. A frame that takes too long to capture repeats the last one.
"""
import os, signal, subprocess, sys, time
import dbus

FPS = 30
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
shot = dbus.SessionBus().get_object('org.kde.KWin', '/org/kde/KWin/ScreenShot2')
stop = False
def done(*_):
    global stop
    stop = True
signal.signal(signal.SIGTERM, done)
signal.signal(signal.SIGINT, done)

def capture():
    r, w = os.pipe()
    try:
        m = shot.CaptureWorkspace({'include-cursor': False}, dbus.types.UnixFd(w), dbus_interface='org.kde.KWin.ScreenShot2')
    except dbus.DBusException:
        os.close(r); os.close(w)
        return None
    os.close(w)
    W, H, st = int(m['width']), int(m['height']), int(m['stride'])
    chunks, got = [], 0
    while got < st * H:
        c = os.read(r, 1 << 22)
        if not c: break
        chunks.append(c); got += len(c)
    os.close(r)
    return W, H, st, b''.join(chunks)

first = None
while first is None and not stop:
    first = capture()
    if first is None: time.sleep(0.05)
W, H, st, data = first
enc = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'bgra', '-s', '%dx%d' % (W, H), '-r', str(FPS), '-i', '-',
                        '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '10', '-pix_fmt', 'yuv444p', os.path.join(out, 'raw.mkv')], stdin=subprocess.PIPE)
t0 = time.monotonic()
open(os.path.join(out, 'start.txt'), 'w').write('%.4f %d %d %d\n' % (t0, FPS, W, H))
k = 0
while not stop:
    enc.stdin.write(data if st == W * 4 else b''.join(data[y * st:y * st + W * 4] for y in range(H)))
    k += 1
    # the next frame is due at t0 + k / FPS: capture then (or now, when late); late frames repeat the last
    due = t0 + k / FPS
    wait = due - time.monotonic()
    if wait > 0: time.sleep(wait)
    if time.monotonic() - due < 1.0 / FPS:
        c = capture()
        if c: W2, H2, st, data = c
enc.stdin.close(); enc.wait()

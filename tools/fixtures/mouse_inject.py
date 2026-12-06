#!/usr/bin/env python3
"""Moves the X pointer to the right through XTest (relative motion, like a mouse) once the game logs
"[mouse_test] ready": 4 px every 10 ms for 12 s, about 4800 px in all, far past any window edge.
Usage: mouse_inject.py <engine log>; DISPLAY = the game's X server."""
import ctypes, sys, time

log = sys.argv[1]
x11 = ctypes.CDLL("libX11.so.6")
xtst = ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
deadline = time.time() + 600
dpy = None
while time.time() < deadline:
    try:
        with open(log, errors="replace") as f:
            if "[mouse_test] ready" in f.read():
                break
    except OSError:
        pass
    time.sleep(0.5)
else:
    sys.exit("mouse_inject: the game never got ready")
dpy = x11.XOpenDisplay(None)
if not dpy:
    sys.exit("mouse_inject: cannot open the X display")
time.sleep(2)
end = time.time() + 12
n = 0
while time.time() < end:
    xtst.XTestFakeRelativeMotionEvent(ctypes.c_void_p(dpy), 4, 0, 0)
    x11.XFlush(ctypes.c_void_p(dpy))
    n += 1
    time.sleep(0.01)
print(f"mouse_inject: sent {n} moves of 4 px", flush=True)

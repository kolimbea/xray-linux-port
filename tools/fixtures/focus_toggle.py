"""Alt-tab during a load (test helper, not part of GAMMA). Takes the keyboard focus away from the game's window
and gives it back at random 0.2-1.2 s intervals, from the moment the game starts loading until the level runs
(the shooting test's "[shoot_test] armed" line), a fatal error, or 120 s, so a load runs through focus losses
as when a player tabs out and in. Usage: focus_toggle.py <engine log>; DISPLAY = the game's X server."""
import ctypes
import os
import random
import sys
import time

log = sys.argv[1]
x11 = ctypes.CDLL("libX11.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XDefaultRootWindow.restype = ctypes.c_ulong
x11.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
x11.XSetInputFocus.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
x11.XGetInputFocus.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_int)]
x11.XFlush.argtypes = [ctypes.c_void_p]

dpy = None
while not dpy:
    dpy = x11.XOpenDisplay(None)
    if not dpy:
        time.sleep(0.5)


def log_text():
    try:
        with open(log, "rb") as f:
            return f.read().decode("latin-1")
    except OSError:
        return ""


# The game's window holds the focus once the engine is up and loading.
while "oading" not in log_text():
    time.sleep(0.5)
time.sleep(1)
win = ctypes.c_ulong(0)
rev = ctypes.c_int(0)
x11.XGetInputFocus(dpy, ctypes.byref(win), ctypes.byref(rev))
game = win.value
root = x11.XDefaultRootWindow(dpy)
print(f"focus_toggle: game window {game:#x}, root {root:#x}", flush=True)

# Under a window manager (FOCUS_WM=1) focus goes through it, as with alt-tab: a helper window and the game are
# activated in turn with _NET_ACTIVE_WINDOW (source 2, a pager: no focus-stealing prevention). Without one
# (gamescope) the focus is set directly.
use_wm = os.environ.get("FOCUS_WM") == "1"
if use_wm:
    x11.XCreateSimpleWindow.restype = ctypes.c_ulong
    x11.XCreateSimpleWindow.argtypes = [ctypes.c_void_p, ctypes.c_ulong] + [ctypes.c_int] * 4 + [ctypes.c_uint] + [ctypes.c_ulong] * 2
    x11.XMapWindow.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
    x11.XInternAtom.restype = ctypes.c_ulong
    x11.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    x11.XSendEvent.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_long, ctypes.c_void_p]
    other = x11.XCreateSimpleWindow(dpy, root, 50, 50, 300, 200, 0, 0, 0)
    x11.XMapWindow(dpy, other)
    x11.XFlush(dpy)
    active_atom = x11.XInternAtom(dpy, b"_NET_ACTIVE_WINDOW", 0)

    # The focused window is not the game when the desktop had the focus: find its window by process id.
    x11.XGetWindowProperty.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_long, ctypes.c_long,
                                       ctypes.c_int, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
                                       ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_ulong),
                                       ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_void_p)]

    def prop(w, name):
        t, f, n_, rest, data = ctypes.c_ulong(), ctypes.c_int(), ctypes.c_ulong(), ctypes.c_ulong(), ctypes.c_void_p()
        x11.XGetWindowProperty(dpy, w, x11.XInternAtom(dpy, name, 0), 0, 4096, 0, 0, ctypes.byref(t), ctypes.byref(f),
                               ctypes.byref(n_), ctypes.byref(rest), ctypes.byref(data))
        if not data.value or not n_.value:
            return []
        return list(ctypes.cast(data, ctypes.POINTER(ctypes.c_ulong))[:n_.value])

    game_pid = int(os.popen("pidof -s xray_vk").read().strip() or 0)
    for w in prop(root, b"_NET_CLIENT_LIST"):
        if prop(w, b"_NET_WM_PID")[:1] == [game_pid]:
            game = w
    print(f"focus_toggle: game pid {game_pid}, window {game:#x}", flush=True)

    class ClientMessage(ctypes.Structure):
        _fields_ = [("type", ctypes.c_int), ("serial", ctypes.c_ulong), ("send_event", ctypes.c_int),
                    ("display", ctypes.c_void_p), ("window", ctypes.c_ulong), ("message_type", ctypes.c_ulong),
                    ("format", ctypes.c_int), ("data", ctypes.c_long * 5), ("pad", ctypes.c_long * 12)]


def activate(w):
    if use_wm:
        ev = ClientMessage(type=33, send_event=1, display=dpy, window=w, message_type=active_atom, format=32)
        ev.data[0], ev.data[1] = 2, 0
        x11.XSendEvent(dpy, root, 0, (1 << 19) | (1 << 20), ctypes.byref(ev))  # SubstructureRedirect|Notify
    else:
        x11.XSetInputFocus(dpy, w, 1, 0)  # RevertToPointerRoot, CurrentTime
    x11.XFlush(dpy)


n = 0
end = time.time() + 120
while time.time() < end:
    activate(other if use_wm else root)  # the game loses the focus
    time.sleep(random.uniform(0.2, 1.2))
    activate(game)
    n += 1
    time.sleep(random.uniform(0.2, 1.2))
    text = log_text()
    if "[shoot_test] armed" in text or "FATAL" in text or "fatal error" in text:
        break
activate(game)
print(f"focus_toggle: {n} focus losses", flush=True)

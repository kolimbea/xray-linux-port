"""Types a console command into the game through XTest (test helper, not part of GAMMA): waits until the engine
log contains <wait text>, waits <delay> s more, opens the console (grave key), types <command>, presses Enter and
closes the console. Used to start a save from the main menu as a player does (the load dialog runs the same
"start server(...)" command). Usage: console_type.py <engine log> <wait text> <delay s> <command>;
DISPLAY = the game's X server."""
import ctypes
import sys
import time

log, wait_text, delay, command = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]
x11 = ctypes.CDLL("libX11.so.6")
xtst = ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
x11.XFlush.argtypes = [ctypes.c_void_p]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]

deadline = time.time() + 300
while time.time() < deadline:
    try:
        with open(log, "rb") as f:
            if wait_text.encode() in f.read():
                break
    except OSError:
        pass
    time.sleep(0.5)
else:
    sys.exit("console_type: '%s' not seen in the log" % wait_text)
time.sleep(delay)

dpy = x11.XOpenDisplay(None)
if not dpy:
    sys.exit("console_type: no X display")
# shifted symbols by their base key: XKeysymToKeycode("parenleft") finds the keypad's KP_LeftParen key
NAMES = {" ": "space", "(": "9", ")": "0", "/": "slash", "_": "minus", ".": "period",
         "-": "minus", ",": "comma", "`": "grave", "\n": "Return"}
SHIFTED = set("()_" ) | set("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
shift = x11.XKeysymToKeycode(dpy, x11.XStringToKeysym(b"Shift_L"))


def key(name, shifted=False):
    code = x11.XKeysymToKeycode(dpy, x11.XStringToKeysym(name.encode()))
    if not code:
        sys.exit("console_type: no key for %r" % name)
    # the console reads Shift as a key state once per frame: hold it over a few frames
    for keycode, down in ([(shift, 1)] if shifted else []) + [(code, 1), (code, 0)] + ([(shift, 0)] if shifted else []):
        xtst.XTestFakeKeyEvent(dpy, keycode, down, 0)
        x11.XFlush(dpy)
        time.sleep(0.08)


key("grave")
time.sleep(0.5)
for ch in command:
    key(NAMES.get(ch, ch.lower()), ch in SHIFTED)
key("Return")
print("console_type: typed '%s'" % command)

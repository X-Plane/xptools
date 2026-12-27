#!/usr/bin/env python3
"""Drags with real mouse input, between two copies of XWinQtTest: what QTest can't do on Wayland, Windows and the Mac.

usage: drag_real_input.py <path to XWinQtTest>
       drag_real_input.py --commands        for treeDragsWithARealMouse of WEDQtTest, which starts it. Each line it reads is a list, "move 10 10; down; glide 90 90 20; up":
                                            it does all of that, and prints "done" when KWin has handled it. Also: key <code of linux/input-event-codes.h>.

Run it INSIDE a virtual KWin, with a D-Bus of its own; it refuses to touch a real screen:
    dbus-run-session kwin_wayland --virtual --no-lockscreen --xwayland --exit-with-session "drag_real_input.py <XWinQtTest>"
Needs libei, python3-dbus and python3-gobject. QT_QPA_PLATFORM=xcb tests X11.

By hand, on Windows and the Mac: start one copy with "--services-child source" and one with "--services-child target" or
"--services-child text-target", each in its own terminal. Drag from the point 100,100 in the source window. Then end the input of both
(Ctrl+Z and Return on Windows, Ctrl+D on the Mac); each prints what happened in its window. It must be what CASES says.
"""
import ctypes as C, json, os, queue, subprocess, sys, tempfile, threading, time
import dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

ESCAPE, LEFT = 1, 0x110

# name, other program, where to go, Escape before the release, log of the source, log of the other program
CASES = [
    ("drop in the same window", "target", "own", False, "down enter over drop result 1 down end up", ""),
    ("Escape in the same window", "target", "own", True, "down enter over leave result 0 down end up", ""),
    ("selection to another WED", "target", "other", False, "down enter over leave result 0 down end up", "enter over leave"),
    ("text to another program", "text-target", "other", False, "down enter over leave result 1 down end up", "enter over drop"),
    ("Escape over another program", "text-target", "other", True, "down enter over leave result 0 down end up", "enter over leave"),
    ("drop outside", "text-target", "outside", False, "down enter over leave result 0 down end up", "enter over leave"),
]

class Input:
    """libei's sender, on KWin's own interface for it"""
    def __init__(self):
        eis = dbus.SessionBus().get_object("org.kde.KWin", "/org/kde/KWin/EIS/RemoteDesktop")
        fd = eis.connectToEIS(dbus.Int32(7), dbus_interface="org.kde.KWin.EIS.RemoteDesktop")[0].take()
        L = self.L = C.CDLL("libei.so.1")
        for f in ("ei_new_sender", "ei_get_event", "ei_event_get_seat", "ei_event_get_device", "ei_device_ref", "ei_new_ping"):
            getattr(L, f).restype = C.c_void_p
        L.ei_now.restype = C.c_uint64
        self.ei = C.c_void_p(L.ei_new_sender(None))
        L.ei_configure_name(self.ei, b"drag_real_input")
        assert L.ei_setup_backend_fd(self.ei, fd) == 0
        self.dev = {}                                       # by capability: 2 absolute pointer, 4 keyboard, 32 button
        for _ in range(100):
            L.ei_dispatch(self.ei)
            while e := L.ei_get_event(self.ei):
                e = C.c_void_p(e)
                kind = L.ei_event_get_type(e)
                if kind == 3:                               # seat added
                    L.ei_seat_bind_capabilities(C.c_void_p(L.ei_event_get_seat(e)), *[C.c_int(c) for c in (1, 2, 4, 16, 32)], C.c_void_p(None))
                if kind == 8:                               # device resumed
                    d = C.c_void_p(L.ei_device_ref(C.c_void_p(L.ei_event_get_device(e))))
                    L.ei_device_start_emulating(d, 1)
                    self.dev.update({c: d for c in (2, 4, 32) if L.ei_device_has_capability(d, C.c_int(c))})
                L.ei_event_unref(e)
            if len(self.dev) == 3: return
            time.sleep(.02)
        raise SystemExit("no input devices from KWin")
    def _send(self, d):
        self.L.ei_device_frame(d, C.c_uint64(self.L.ei_now(self.ei)))
        self.L.ei_dispatch(self.ei)
        time.sleep(.03)
    def move(self, x, y):
        self.L.ei_device_pointer_motion_absolute(self.dev[2], C.c_double(x), C.c_double(y))
        self._send(self.dev[2])
    def button(self, down):
        self.L.ei_device_button_button(self.dev[32], C.c_uint32(LEFT), C.c_bool(down))
        self._send(self.dev[32])
    def key(self, code):
        for down in (True, False):
            self.L.ei_device_keyboard_key(self.dev[4], C.c_uint32(code), C.c_bool(down))
            self._send(self.dev[4])
    def sync(self):
        """until KWin has handled all that was sent"""
        ping = C.c_void_p(self.L.ei_new_ping(self.ei))
        self.L.ei_ping(ping)
        end = time.time() + 30
        while time.time() < end:
            self.L.ei_dispatch(self.ei)
            while e := self.L.ei_get_event(self.ei):
                kind = self.L.ei_event_get_type(C.c_void_p(e))
                self.L.ei_event_unref(C.c_void_p(e))
                if kind == 90: return                       # pong
            time.sleep(.005)
        raise SystemExit("no answer from KWin")
    def glide(self, a, b, steps):
        for i in range(1, steps + 1):
            self.move(a[0] + (b[0] - a[0]) * i / steps, a[1] + (b[1] - a[1]) * i / steps)

class Answer(dbus.service.Object):
    @dbus.service.method("xptools.test", in_signature="s")
    def Tell(self, text):
        self.text = str(text)
        self.loop.quit()

def kwin(js):
    """runs a KWin script; returns what it passes to tell()"""
    bus = dbus.SessionBus(mainloop=DBusGMainLoop(), private=True)
    answer = Answer(bus, "/answer")
    answer.text, answer.loop = "null", GLib.MainLoop()
    with tempfile.NamedTemporaryFile("w", suffix=".js") as f:
        f.write("function tell(x) { callDBus('%s', '/answer', 'xptools.test', 'Tell', JSON.stringify(x)); }\n%s" % (bus.get_unique_name(), js))
        f.flush()
        scripting = bus.get_object("org.kde.KWin", "/Scripting")
        n = scripting.loadScript(f.name, dbus_interface="org.kde.kwin.Scripting")
        bus.get_object("org.kde.KWin", "/Scripting/Script%d" % n).run(dbus_interface="org.kde.kwin.Script")
        GLib.timeout_add(30000, answer.loop.quit)
        answer.loop.run()
        scripting.unloadScript(f.name, dbus_interface="org.kde.kwin.Scripting")
    return json.loads(answer.text)

class Program:
    def __init__(self, binary, mode, x):
        self.p = subprocess.Popen([binary, "--services-child", mode], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.log, self.answers = "", queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()
        self.answers.get(timeout=30)
        mine = "workspace.windowList().filter(w => w.pid == %d && w.normalWindow)" % self.p.pid
        kwin("%s.forEach(w => { let g = w.frameGeometry; w.frameGeometry = {x: %d, y: 300, width: g.width, height: g.height};"
             "workspace.activeWindow = w; }); tell(0)" % (mine, x))
        time.sleep(.4)
        self.x, self.y = kwin("tell(%s.map(w => [Number(w.clientGeometry.x), Number(w.clientGeometry.y)])[0])" % mine)
    def read(self):
        for l in self.p.stdout:
            if l.startswith("log "): self.log = l[4:].strip()
            if l.startswith("> "): self.answers.put(l[2:].strip())
        self.answers.put("ended without an answer")
    def wait(self, word):
        """until the word is in the log. A busy compositor can take seconds. If it never comes, the logs at the end tell."""
        end = time.time() + 30
        while word not in self.log.split() and time.time() < end: time.sleep(.01)
        time.sleep(.2)                                      # for the answer to reach the compositor
    def end(self):
        self.p.stdin.close()
        log = self.answers.get(timeout=30)
        self.p.wait(30)
        return log

def only_virtual():
    screens = kwin("tell(workspace.screens.map(s => String(s.name)))")
    if not screens or not all(s.startswith("Virtual") for s in screens):
        raise SystemExit("not in a virtual KWin (screens: %s)" % screens)

def commands():
    only_virtual()
    ei, at = Input(), (0, 0)
    ei.sync()
    print("ready", flush=True)
    for line in sys.stdin:
        for what, *n in (c.split() for c in line.split(";") if c.strip()):
            n = [float(x) for x in n]
            if what == "move": at = n; ei.move(*at)
            elif what == "glide": ei.glide(at, n[:2], int(n[2])); at = n[:2]
            elif what in ("down", "up"): ei.button(what == "down")
            elif what == "key": ei.key(int(n[0]))
            else: raise SystemExit("what is %s?" % what)
        ei.sync()
        print("done", flush=True)

def main(binary):
    only_virtual()
    x11 = os.environ.get("QT_QPA_PLATFORM") == "xcb"
    ei, failures = Input(), 0
    for name, mode, where, escape, want_source, want_other in CASES:
        if x11 and escape:
            print("SKIP", name + ": KWin keeps this key from X11 programs during a drag")
            continue
        other, source = Program(binary, mode, 900), Program(binary, "source", 200)
        start = (source.x + 100, source.y + 100)
        near = (start[0] + 60, start[1] + 20)
        over = (other.x + 150, other.y + 120)
        ei.move(*start)
        time.sleep(.2)
        ei.button(True)
        source.wait("down")
        ei.glide(start, near, 6)
        source.wait("over")
        if where != "own":
            ei.glide(near, over, 20)
            other.wait("over")
        if where == "outside":
            ei.glide(over, (over[0], over[1] + 580), 10)
            other.wait("leave")
        if escape:
            ei.key(ESCAPE)
            source.wait("result")
        ei.button(False)
        source.wait("up")
        if where != "own": other.wait("drop" if "drop" in want_other else "leave")
        got = source.end(), other.end()
        ok = got == (want_source, want_other)
        failures += not ok
        print("PASS" if ok else "FAIL", name, "" if ok else "\n  got  %s\n  want %s" % (got, (want_source, want_other)), flush=True)
    print("%d failure(s)" % failures)
    return 1 if failures else 0

if __name__ == "__main__":
    if len(sys.argv) != 2: raise SystemExit(__doc__)
    if sys.argv[1] == "--commands": sys.exit(commands())
    sys.exit(main(sys.argv[1]))

#!/usr/bin/env python3
"""Checks that a window's picture has room for the title bar that Qt draws itself on Wayland (GNOME, weston).

Usage: title_bar.py <program> [arguments]. Starts the program for 5 seconds on WAYLAND_DISPLAY and reads from libwayland's log how
large the last picture is, and how large the program says the window is. Exit code: 0 ok, 1 wrong, 77 not tested.
Use weston's headless mode, at scale 1: with a mouse or keyboard the window gets activated and drawn again, which hides the fault.
"""
import os, re, subprocess, sys

env = dict(os.environ, WAYLAND_DEBUG="client", QT_QPA_PLATFORM="wayland")
proc = subprocess.Popen(sys.argv[1:], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
try:
    log = proc.communicate(timeout=5)[1]
except subprocess.TimeoutExpired:
    proc.kill()
    log = proc.communicate()[1]

buffers, pictures, window = {}, {}, None        # by object id; pictures: the last one of each surface
main = None                                     # the surface of the first window
for line in log.decode(errors="replace").splitlines():
    # with software rendering, or on a GPU
    if m := re.search(r"create_(?:buffer\(new id wl_buffer[@#](\d+), \d+|immed\(new id wl_buffer[@#](\d+)), (\d+), (\d+),", line):
        buffers[m[1] or m[2]] = (int(m[3]), int(m[4]))
    elif m := re.search(r"get_xdg_surface\(new id xdg_surface[@#]\d+, wl_surface[@#](\d+)\)", line):
        main = main or m[1]
    elif m := re.search(r"wl_surface[@#](\d+)\.attach\(wl_buffer[@#](\d+),", line):
        pictures[m[1]] = buffers.get(m[2])
    elif m := re.search(r"set_window_geometry\(-?\d+, -?\d+, (\d+), (\d+)\)", line):
        window = (int(m[1]), int(m[2]))

picture = pictures.get(main)
print("%s: window %s, picture %s" % (os.path.basename(sys.argv[1]), window, picture))
if not window or not picture:
    print("not tested: no window or no picture")
    sys.exit(77)
sys.exit(0 if picture == window else 1)

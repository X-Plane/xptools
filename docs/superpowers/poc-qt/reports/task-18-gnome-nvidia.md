# Task 18: a real GNOME desktop with NVIDIA (2026-12-24)

At 2acc3a9c3, Release, built on the machine itself. No code was changed.

| | |
|---|---|
| System | Ubuntu 26.10, GNOME 51.0 on Wayland, a real session on a real screen: 5120x1440, 120 Hz, scale 1, dark mode |
| Graphics | GeForce RTX 5060, driver 620.73.04, OpenGL 4.6 |
| X11 | only Xwayland (24.1.14) with `QT_QPA_PLATFORM=xcb`; this Ubuntu has no X11 session |
| Input | real clicks and keys: a virtual mouse and keyboard made with `/dev/uinput`. Pictures of the whole screen through the desktop portal |

## For whoever fixes things

1. **On X11 with NVIDIA, WED and ObjView show only black.** Start window and documents, menu bar included, in every start that was looked at (10 of WED, 1 of ObjView). WED
   itself draws the right picture (`capture_screenshot`), and system popups are visible. So `XWinQtTest` and `WEDQtTest` pass and don't notice.
   - XGrinder, which has no OpenGL, is fine. WED with Mesa's software driver over EGL is fine.
   - Small programs without Qt, one with GLX and one with EGL, show their picture on NVIDIA. So it takes Qt, EGL, NVIDIA and X11 together.
   - `QT_XCB_GL_INTEGRATION=xcb_glx`, `QT_WIDGETS_RHI=0` and `__GL_SYNC_TO_VBLANK=0` didn't help. Qt's log says that `xcb_egl` is used.
   - Cause unknown. Not tried: a real X server, another driver. All pictures were taken after the screen had been off once (see below), so
     it isn't known whether it was black before that.
   - On Wayland, which Qt chooses by itself here, everything is drawn.
2. **The close box does nothing visible while a popup or menu is open** (Wayland, 3 of 3 each). The popup stays open. After Escape, WED asks whether to
   save. Clicks on the title bar, the map or GNOME's top bar close the popup. Nothing is lost.
3. **An item of a system popup that opens under the pointer can't be picked until the pointer has moved about 10 pixels** (Wayland): 0, 2, 5 and 8
   pixels: the popup closes and nothing changes; 11, 14 and 20: picked, 3 of 3 each. Not compared with X11, KDE or native.
4. **Several WEDs started at the same moment can abort**, old shared code: see `docs/bug-punch-list.md`.
5. **Title bar and menus are light in dark mode**, and a double-click on the title bar does nothing. Both come from Qt's own title bar and from Qt without D-Bus.

## Popups and menus (Wayland, real clicks)

| What | Result |
|---|---|
| "Edge Lights" in the property table | 10 of 10: right value, one undo step |
| "Markings" of the Taxiway tool, drawn by WED | 10 of 10 |
| Library filter | 10 picks; "All" and "Laminar" always right. "Newly Released Items" was missed as long as the pointer moved only 5 pixels (point 3), 3 of 3 with more |
| Menu bar, Select > None and Parent | 10 of 10 |
| A second popup directly after the first | 10 of 10, both values right |
| Without a fresh click | WED has none: all its popups open in a mouse press |

So the popups that fail in `XWinQtTest` are a matter of the test. Its clicks are made inside the program. Traced for `popupReturnsIndex(pick)`: Qt asks for
the popup with the number of a "pointer entered" event, and GNOME answers with `popup_done` at once. The other popup tests weren't traced, but fail in
the same way. No test was run with real clicks.

## Which window has the keyboard (Wayland, read from Wayland's log)

| After | Keyboard |
|---|---|
| start; opening a package | start window; the document, maximised. Ctrl+A works at once |
| choosing a package that is already open, its window minimised | that document, 8 of 8 |
| File > Exit with two unsaved documents, one minimised | the question, above the window in front |
| Cancel, or Escape (4 of 4) | the document that was in front; Ctrl+D works at once |
| Discard for the first | the question about the second |

`quitCancelled` and `closeByBoxShortcutAndQuit` fail because they bring an *older* window to the front from inside the program. GNOME gives new windows the
keyboard, but refuses this without a fresh click. No place was found where WED needs it without a click, but only the cases above were tried.

## The rest

| Check | Result |
|---|---|
| Hierarchy: reorder, 3 times | pass, one undo step each, undo restores the order |
| Hierarchy: into a group | pass, seen once |
| Hierarchy: Escape; released on the map; released on GNOME's dock, 3 times each | pass, nothing changed |
| Clipboard with a GTK program, both ways | pass. Accents and the euro sign right; Japanese is shown as boxes, its text wasn't checked |
| Moving a window by its title bar, minimise, close | pass |
| Drawing on NVIDIA, Wayland | pass, looked at |
| Panning 900 runways with the right button, 5120 pixels wide | median 14.7 ms per frame, close up 8.2 ms (the screen's 120 Hz). No native WED to compare |
| Screen off for 4 s and on again (through Mutter, no lock, no suspend) | pass, draws and pans as before |
| Logout with two unsaved documents | **unverified.** Simulated only: when a GNOME without a screen was ended, WED ended by itself with exit code 255 and without asking. The edits were lost, the files on disk stayed intact |
| Not tried | maximise button, resizing by the border, files dropped from the file manager, two screens, other scales |

## Automatic tests

| Test | Wayland | X11 (Xwayland) |
|---|---|---|
| `XWinQtTest` | **458 passed, 22 failed**, 16 skipped | 490 passed, 0 failed, 6 skipped |
| `WEDQtTest` | **51 passed, 2 failed**, 4 skipped | 56 passed, 0 failed, 1 skipped |
| `test_phase1-3.py` | 15, 12 and 10 passed, 0 failed | the same |
| `test_parity.py` | 0 differences from `baseline/linux` and `baseline/win` | the same |

- Of the 22, 21 fail every time (3 runs). `clipboardBetweenPrograms(copy here, paste there)` failed in 1 of 3.
- `lostReleaseEndsGesture(window deactivated)` is one of the 21. Its cause wasn't looked at.
- Phases 1 and 3 aborted in their first run on Wayland (point 4 above) and passed after that.

# Task 14: Linux verification (2026-12-24)

WED, ObjView and XGrinder on Qt 6.12.1, on Wayland and X11. One row per check is in `verification.md`. The clean systems and GNOME are
in `task-14-clean-systems.md`.

**Result:** the automatic tests, parity and panning pass on both. One check of the gate fails, and others are unverified, so by the
rule in `verification.md` the native code could not be deleted yet when this was written. It has been removed since: `decisions.md`, 23.

| | Wayland | X11 |
|---|---|---|
| fail | none | mouse: wheel |
| unverified | quit: logout, a real taskbar | quit: logout, a real taskbar; drags: a real Escape |

## Failures and differences, most important first

1. **Fixed: on Wayland, period did nothing in the 3D preview under Plasma 6.8.** Held keys, 15 of 15 tries, Release and `DEV=1`. Plasma's
   on-screen keyboard, which KWin starts without any setting, wants to offer accents and takes the held key; WED got press and
   release in the same moment. It does this to every window that accepts text input, also in a plain Qt program. The preview now has
   no input method (7746dfb57, `XWin::HasTextInput`), with a test that failed first. By hand on Wayland and X11: period, comma, left
   and up move the camera, and then dead keys and AltGr in a cell of the document still give `éàü€`.
2. **X11: wheel notches get lost under Xwayland.** Often the first one after the pointer has moved. A plain PySide6 window loses 10
   of 24 too, on Wayland none, so this is Qt's. Native lost none, but was only tried once. Not tried on a real X server.
3. **GNOME 42 (Ubuntu 22.04): document windows open too small.** From the other report; open.
4. **Fixed: a hierarchy drag from one document into another reordered the objects selected in the second.** Native Linux
   does nothing. Fixed in 85447fbf8 with a test that failed first (`dragToOtherWindowOfOurs`). **This changes code that Windows and the Mac use too, and was only built and tested on Linux.** Their results for a drag between documents are older. To do there: run
   `XWinQtTest` and try that drag once.
5. **Fixed: `resizeReportsAtOnce` failed now and then on Wayland** (5 of 60). The test was wrong: the compositor's first size could cross
   the test's own. 100 of 100 since 0afbc98c5.
6. **Ctrl+W didn't close the document once** in 19 tries (Wayland, `DEV=1`, while another test ran). It could not be repeated. WED asked no save question; the cause is unknown.
7. **X11 under KWin: Escape during a drag ends in a drop.** KWin keeps the key. Native does the same.
8. **A double-click now and then doesn't open a cell.**
   - X11: Qt 9 of 50 and 3 of 27 missed, native 5 of 50 and 1 of 27. Cause found later, see below.
   - Wayland: 0 of 50 and 0 of 27, but in some sessions the first ones failed. KWin had stalled there and sent both clicks at the same
     moment. With such clicks none of the builds opens the cell (0 of 6 each, native included).
   - **Cause in Qt, open:** a table waits in `XWin::TrackDragClick` to see whether a click becomes a drag. If the release and the second press
     arrive together there, `XWinQtImpl::Press` drops that press, because the first gesture is still running. Opening a cell doesn't use
     double-click detection, so Qt's own (decision 21) doesn't change this. Logged misses: this, or input that came half a second late.
   - Again on 2026-12-24, 81 each: X11 6 missed before decision 21 and 1 after, Wayland 2 and 0. Nothing in the change explains the difference.
   - Possible fix: keep a press that comes while `TrackDragClick` is ending, and deliver it when the first gesture has finished.
9. **X11: a dialog of WED's own, such as the Gateway export, has no parent window** as far as KWin sees; native's has, and Qt's on Wayland too, although
   `XWinQtImpl::ShowWindow` sets one. Under KWin it still stays on top, also after going to another program and back. Other window managers were not tried.
10. Ctrl+arrows move the 3D camera in Qt, but not in native on X11. A sideways wheel leaves the map alone, native zooms.

In shared code, native too, on the punch list: the visible map area drifts a little at each open and save, and without a network both the Gateway
export and the metadata update can crash WED (SIGSEGV, seen in Qt on both and in the native build, which ends with 0 then).

## Automatic tests

At b324e5cc1, one at a time, load 0.7 to 1.7. 0 failures in all twelve runs. Again at 7746dfb57, Release, scale 1: XWinQtTest 479
passed on Wayland and 489 on X11, WEDQtTest 52 and 55, 0 failed. In a run just before, `helpTip` failed once on Wayland. That was the test: the
window became active late, and Qt hides a tooltip then. It also failed before the change to the preview. Since it waits for the activation: 700 of 700.

| | XWinQtTest passed / skipped | WEDQtTest passed / skipped |
|---|---|---|
| Wayland, Release, 1 and 1.5 | 478 / 10, twice | 52 / 4, twice |
| X11, Release, 1 and 1.5 | 488 / 0, twice | 55 / 1, twice |
| Wayland, `DEV=1`, 1 | 478 / 10 | 52 / 4 |
| X11, `DEV=1`, 1 | 488 / 0 | 55 / 1 |

- The ten skipped tests on Wayland need a real mouse button. `drag_real_input.py` does the drops and cancels with one: Wayland 6 pass, X11 4 pass and 2
  skipped (Escape, see 7). Keys released during a drag and a window deleted during its own drag were **not** tried on Wayland.
- `nestedLoopInDraw`, `popupReturnsIndex`, `maximizedAtOnceIsStored` and `storedPlaceStays` never failed here.
- `test_phase1-3.py`: 15, 12 and 10 pass on both. Parity: 0 differences from the Windows and Linux baselines, 4 from the Mac's, the same
  4 as between native Windows and native Mac (first line of apt.dat and DSF text, and -0.0 twice).

## Panning

At fea765a96, the test airport, map of the same size in all, four rounds taking turns. A round with a load of 4.2 was left out.
Median time per frame:

| | native X11 | Qt X11 | Qt Wayland |
|---|---|---|---|
| whole airport | 79.9 ms | 79.3 ms | 80.9 ms |
| close | 41.9 ms | 42.5 ms | 42.8 ms |

An earlier round was thrown away: the map was wider in Qt because of a bug that 11aecf213 fixed.

## By hand

Mouse, keys and wheel came through KWin's libei, so they took the way of real input, in a headless KWin 6.8.4 on an AMD GPU (Mesa
26.3.2). Dialogs were tested without `--mcp`, which would answer them. WED had only scratch folders and no network.
Most was done on b324e5cc1, and most of the list again in `DEV=1`: no asserts. Older results are marked with their commit in the table.

- **Quitting with an open dialog** (this code changed last): a file dialog or the save question open, then all windows closed from
  outside, with and without the dialog itself. Nothing is written or lost, and File > Exit then asks for both documents.
- **Size, position and splitters** (airport with 61457 objects, saved at 2560 wide, 4 cycles of open, save and reopen): all panes visible, the stored size stays
  until the user resizes, then the new size is stored and comes back. The splitters don't creep, native's do. On Wayland positions aren't stored.
  40 of 40 documents opened at the right size on Wayland.
- **Ctrl+Shift+B** needed two polygons with a common edge; it equals the menu command.
- **Scripts that expected too much:** some checks print FAIL for correct behaviour, such as the 58 objects that WED tidies when it first loads the
  large airport (native: the same file, byte for byte), or an export that stops at a validation error.

## Screenshots next to native

Same content everywhere. The differences:

| Difference | Why |
|---|---|
| Icon in the title bar is red, native blue | Qt is right: the file is red, native swaps red and blue |
| Menu bar a little less high, other font | Qt's own menu bar and the system font |
| `*` in the title of a changed document | decision 9 |
| Start window in the middle, native in the corner; dialogs a little higher | KWin places the windows |
| X11: the document isn't dimmed behind a dialog | KWin doesn't know the parent window, see 9 above |

The Gateway's import shows "could not connect" and the metadata dialog "Downloading", in both. Their content after a download is
unverified, as is anything about uploading.

## Unverified

- The Qt workflow on GitHub for the last push. NVIDIA; a real high-resolution screen; two screens; a touchpad; a real X server; logout; suspend; a full Plasma session.
- An input method for Chinese or Japanese. Files from a real file manager.
- The programs that CI builds, on any clean system.

`XWinQtTest` was twice started outside the headless compositor, with `-help` and `--version`. It printed its usage and ended.

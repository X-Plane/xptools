# Task 13: XGrinder and ObjView

Done on macOS 27.2 (Apple silicon), Qt 6.12.1, 2026-12-24. Windows: see "On Windows" at the end. Linux: see "Fix round 1 (Linux)";
ObjView ran with Qt on Wayland only, XGrinder was only built.

## What was done

- **Step 1, tests.** `test/qt/test_tools.cpp`, class `ToolTests`, 8 tests: the two of the plan, and others for submenus, check marks,
  disabled items, Mac menu roles, a window deleted by its own menu command, text, and that a program that didn't ask for it
  goes on without windows. Failing first: undefined symbols for all new functions.
- **Step 2, implementation.** `src/UI/XWinTools.qt.cpp`: menus by index and `PaintText`. `XQtApp`: `XQt_QuitAfterLastWindow` and
  `XQt_Arguments` (UTF-8). One `main` per tool. No GLEW set-up in ObjView. Bundles with identifier, icon,
  `NSHighResolutionCapable` and minimum system version, for Qt builds on the Mac only.
- **Step 3.** Tests run; the checks were driven from inside the programs, see below. `XGrinderShell.cpp` needed no change.

## Results

| Check | Result |
|---|---|
| `XWinQtTest`, `XWINQT_EXPECT_PLATFORM=cocoa`, scale 1 and 2 | 9 classes, 0 failed; 5 tests of `test_services.cpp` skipped, as before |
| ObjView, Qt against native, 13 views of an object given as argument and 8 after drops | same picture; only the title bar differs, as the native program was not active |
| ObjView, Qt at `QT_SCALE_FACTOR` 1 and 2 | same picture (13 views); window twice the size, lines in wire frame thicker |
| ObjView, native before and after | same picture |
| XGrinder, Qt against native | same menus, and the same text for a converted DSF |
| Exit code, crash reports | 0 and none, each time |

How: a small library, not in the repo, was loaded into both programs. It sent AppKit events and drops to their own windows and
picked menu items, so **no real mouse, keyboard or Finder was involved**. In ObjView: an object and two textures, by argument and by
drop, from a folder with a space and `ü`; rotate, also with Ctrl; pan; wheel; resize; the keys `f n l c a m M 1 2 = -`; closing the last
window. In XGrinder: every item listed, three options picked (Qt only: picking had no effect in the native program, which was not
active); a file without a converter, a PNG twice with other settings, a DSF; settings kept after a restart; closing the window.

Also with Qt: both bundles started with `open` and a document, so through `open_files`: ObjView showed the object, XGrinder converted the
PNG. With a second copy of DDSTool in `tools/`, choosing the other converter in "Convert" ran that one. Its conversion failed, as two tools
with the same option names give every option twice; that is old code in `XGrinderShell.cpp`.

## Differences from the plan

- The menus don't use `XMenuModel`: there are no shortcuts, command numbers or states to ask for.
- ObjView takes texture ids from `glGenTextures`, **in native builds too**. It counted from 1, which with Qt can be a texture of Qt.
- `XQtMenus.qt.cpp` is in both source lists although nothing in them uses it yet: `XWin.qt.cpp` may need it after Task 9.
- Windows: a program without a console needs `/ENTRY:mainCRTStartup` for `main`. Works.

## Differences from native

- Files given as arguments to ObjView now open on every platform; natively only on the Mac (by reading). XGrinder ignores arguments, as before.
- Closing ObjView's last window is meant to end it on every platform.
- XGrinder's text has the system's font and colours, so it is light on dark in dark mode; the native Mac window is always white.
- One wheel event that stands for five lines zoomed less in Qt than natively. Steps of one line are the same. Probably Qt itself limits
  the event; then WED's map does the same (not tried).
- `=` and `-` zoom around the last position that the window was told of; natively on the Mac, around the pointer wherever it is (by reading).
- The Mac app menu is Qt's, with "About" and "Settings" disabled. A start without a file has the title "Drag Obj Here", which the native
  Mac window leaves empty.

Noticed, the same natively, not changed: a dropped texture shows only at the next redraw;
`XGrinder_ShowMessage` writes into 1024 bytes without a limit, so long output of a converter can overflow it; on Windows
`OBJVIEW` is never defined, so ObjView may fail on paths with `ü` (by reading; it did, and is fixed, see below).

## To check by hand

1. **Mac:** start `build_qt/ObjView.app`. Drag an `.obj` from the Finder onto the window. (Its plist names no document types, as
   before, so the Dock icon probably takes none.) Rotate with the right button, pan with the left, zoom with wheel and trackpad. Press each of `f n l c a` twice: on, then off again. Quit with Cmd+Q.
2. **Mac:** put `XGrinder.app` next to a folder `tools` with `DDSTool` in it and start it from the Terminal in a scratch folder, as it
   writes `log.txt` there. Click through both menus; drag a PNG onto the window and onto the Dock icon. Quit from the Dock.
3. **Windows and Linux:** build both with Qt, then the same, and `ObjView "a folder/ü.obj"`.

## For other tasks

- **9:** small edits in shared files: `XWinQtImpl::RequestClose` in `XWin.qt.cpp`, `PaintText` in `XWin.h`, two functions in `XQtApp.qt.*`.
  `XWinTools.qt.cpp` defines `XWin::GetMenuBar` and `DrawMenuBar`. Don't define them again in `XWin.qt.cpp`.
- **15:** on the Mac the files to upload are `ObjView.app` and `XGrinder.app`; the zip needs `tools/` next to them.

## Fix round 1 (Linux)

1. **XGrinder compiles with Qt on Linux.** `<stdarg.h>` is now included on every platform.
2. **Windows are always opaque.** After `GLDraw`, `XWinGL.qt.cpp` sets alpha to 1 for the whole window and restores the colour mask, clear colour and
   scissor test. Between frames Qt may change such state, and on Windows it does; WED and ObjView don't need it, as they set theirs in every frame. Test `windowIsOpaque`, failing first (alpha 0) on Wayland and X11. ObjView with an alert on Wayland, by screenshot: black before, only
   dimmed now. `GUI_Window`'s capture reads inside `GLDraw`, so before this, and is unchanged.
3. **ObjView ignores the sideways wheel**, with Qt and in native Windows and Mac builds (those by reading). Native Linux still zooms, as `XWin.lin.cpp` reports every
   wheel event as a vertical one. With Qt on Wayland: same pixels after three sideways notches, zoomed after three vertical ones.
4. **No empty window next to a file argument** (Qt). An object gives one window; no arguments, or only textures, give the empty one. An object that can't be
   read still gives one window with its path as title. Objects open first and textures after them, as textures need a window's OpenGL context;
   texture first and object first give the same picture.
5. The texture id is freed if loading fails, the animation timer stops in `Closed()`, and the comment in `XWin.qt.cpp` points to `XWinTools.qt.cpp`. By reading only.

| Check on Linux | Result |
|---|---|
| Qt: WED, ObjView, XGrinder | build |
| Native: WED, ObjView, XGrinder | build; not run |
| ToolTests, Wayland and X11 | 10/10 on both |
| XWinGLTests, Wayland | 59/59 |
| XWinGLTests, X11 | one `Open()` failure in the first run (load 13), then 59/59 twice |

Not run: Qt XGrinder on Linux, ObjView on X11, the whole XWinQtTest, ASan with the alpha change.

## On Windows

Windows 11, one screen at 100%, 2026-12-24. Both tools, Qt against native, with real mouse and keyboard and real drags from
Explorer: start, arguments, drops, menus, ObjView's mouse and keys, conversions, exit. They work alike except
for the list below. This was before fix round 1, which removed two more differences: an empty window next to a file argument, and zooming on
the sideways wheel. No later run on Windows is recorded for these two.

- ObjView opens files given as arguments (natively ignored there). A missing `.obj` gives an empty window with the path as title.
- Two half notches of a wheel add up, natively they are lost.
- XGrinder's text area is about 67 pixels high instead of 99, as the menu bar takes its place from the 100 of the window.
- F10 doesn't open the menu bar in Qt; Alt does.
- Dark window and menus in dark mode; new windows are centred, natively they cascade.

### Output lost at exit

`printf` output of ObjView was missing from a redirected file, with exit code 0, and so was the last line of `XWinQtTest` (task 9).

**Cause:** the C library is a DLL and writes what is left in open files only when Windows shuts the DLLs down, in reverse load
order. A static Qt makes the program import `UIAutomationCore.dll`, which loads before `OLEAUT32.dll` (it names that one only as
delay-loaded). At exit OLEAUT32 goes first, then UIAutomationCore's destructors call `SafeArrayDestroy` in it, which enters
a deleted lock. Windows ends the process at that point (`NtTerminateProcess` from `RtlEnterCriticalSection`), before the C library's turn. A small debugger
showed the same stack in ObjView and in `XWinQtTest`. Native programs don't use UIAutomationCore. It needs a program that has used
UI Automation on the window: a drag from Explorer over it is enough, every time.

**What was skipped:** only the shutdown of the DLLs loaded earlier. `main`, `XQt_Shutdown`, static destructors and `atexit` functions
had all run. Files that were closed were complete, and WED closes its log and preferences itself.

**Fix:** `/DELAYLOAD:UIAutomationCore.dll` in `xpt_use_qt`, so for every program with Qt. It then loads last and goes first.
ObjView after a drag: 0 bytes before, all of them after. `XWinQtTest` without its `fflush`: the last line was missing in 3 of 4 runs before,
in 0 of 4 after. `AppTests::uiAutomationIsLoadedLate` failed first. It checks the program's import table; no test makes the loss
itself happen, as that takes a drag from Explorer. The `fflush` is gone.

### Textures on paths with `ü`

`OBJVIEW=1` is now defined for ObjView, native too. It is used in one place, `XDefs.h`, on Windows only: it turns on
`SUPPORT_UNICODE`, as in WED. That switches `fopen` and `ofstream` to UTF-8 names, and `TIFFOpen` to `TIFFOpenW` in `BitmapUtils.cpp`
(ObjView uses no `ofstream`, and doesn't compile the other users, `GISUtils.cpp` and `WED_OrthoExport.cpp`). All paths in ObjView are UTF-8 already.

An object and its texture as PNG, BMP, TIFF and DDS, by argument with Qt and by a drag from Explorer natively:

| Folder | Before, Qt and native | After, Qt and native |
|---|---|---|
| ASCII; with a space | texture shown | texture shown |
| `ü`; space and `ü`; `漢字 ж` | object without texture | texture shown |

No automated test: `XWinQtTest` compiles none of this code, and has `WED=1`.

**Not fixed:** XGrinder can't convert files on such paths (punch list).

**To check elsewhere:** that everything still builds; both changes only have an effect on Windows.

**Results**, merged with fix round 1: WED, ObjView, XGrinder and `WEDQtTest` build with Qt, and natively WED, ObjView and XGrinder. `XWinQtTest`
in Release and Debug: 472 passed, 7 skipped, 1 failed. The failure, `XWinGLTests::windowIsOpaque` (fix round 1, item 2: the colour mask isn't the one
the frame before left), is the same without the changes here, every time. The test was wrong and has been changed since; not yet run on Windows. Before the merge: 459 passed, 5 skipped, 0 failed. `WEDQtTest`: 14 passed,
1 skipped. WED with Qt: `test_phase1.py` 15 and `test_phase2.py` 12 passed.

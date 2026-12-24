# Task 9: menus and the application object

Part A (what does not need `XWin`), done on Windows 11 (VS 2026 with the v143 toolset, US International keyboard),
2026-12-23. Part B is described further down.

## What part A has

- `src/UI/XMenuModel.h`: the menu as data, as in the plan, and `XMenu_SetItems`, which fills it from a `GUI_MenuItem_t` table
  (`-` is a separator, `;` in front means disabled; separators count in the index).
- `src/UI/XQtMenus.qt.h/.cpp`: `XQt_SetMenus` gives a `QMainWindow` a menu bar, or only the shortcuts. `XQt_Shortcut` maps
  the keys. The owner answers through three functions: `query`, `picked` and `refused_arrow`.
- `test/qt/test_menus.cpp`.

**Failing first:** `error LNK2019: unresolved external symbol` for `XQt_SetMenus` and `XQt_Shortcut`, then
`fatal error LNK1120: 2 unresolved externals`. After that five tests failed because of the tests themselves: they counted the
press of Control as a key, and formatted a `GUI_VK_*` as a character.

**Results** of `ctest --test-dir <dir> -C <config> -R XWinQtTest --output-on-failure -V`, `XWINQT_EXPECT_PLATFORM=windows`,
Release and Debug the same: `AppTests` 18 passed, `KeyTests` 106, `MenuTests` 35, `PixelScaleTests` 10, 0 failed. Release also
passed 15 times in a row. Native WED Release builds; no file that it compiles was changed.

## Compared with native

- **The 48 shortcuts in the test are those of `WED_Menus.cpp`**, in the same order, and the nine submenu indices of
  `WED_MakeMenus` point at the right rows. A script outside the repository compared them for the Windows build flags; no
  shortcut occurs twice.
- **Windows:** window messages for 58 keys with 6 combinations of modifiers give the same command as an accelerator table
  made as in `GUI_Application::RebuildMenu`.
- **Mac, by reading:** the same modifiers, Command for `gui_ControlFlag`. Command+Q is both Quit and Orthogonalize natively and
  stays so: Qt gives Command+Q to its own Quit item, in the first menu.
- **Labels:** a new one counts also when the command is refused, an empty one changes nothing, as on both.
- **Different:** Ctrl with a digit or `/` on the keypad also works in Qt, not natively on Windows. "Duplicate" keeps its
  `&` from the table; natively Windows takes the title of the submenu.
- **Two shortcuts on one key**, as `[` and `5` on a French keyboard: the first one wins, as natively. Qt alone would run neither.

## Do the tests catch anything?

Broken on purpose in 30 ways, one at a time; at least one test failed for 29 of them. Not caught: leaving out the upper
case on Windows, where the key lookup already gives capitals. On the Mac and Linux `shortcutMapping` needs it.


## Deviations from the plan, part A

- **`XQt_SetMenus` with an `XQtMenuHandler`** stands between `XWin` and Qt, so that menus can be built and tested without
  `XWin`. `XWin::SetMenuBarModel` calls it.
- **Shortcuts go by key on Windows** (above). The plan did not mention it. Without it, WED's `[`, `]` and `/` would change or stop
  working on German and similar keyboards. The menu shows the key that works, natively it shows the character.
- **Roles are set on every platform.** Only the Mac uses them, and so the test runs everywhere.
- **Only the first of two equal shortcuts is set** (above).

## Part B

Done on the same machine, with Tasks 7, 10, 11 and 13 merged (4ea183623).

- **`XWin`:** `SetMenuBarModel`, `TrackPopupModel`, `MenuQuery`, `MenuPicked`. `TrackPopupCommands` takes an `XMenuModel` too, so the
  popup functions of `GUI_Window` needed no change.
- **`XWinQtLoop`** (in `XWin.qt.h`): the guard for popups and drags. It is an `XWinQtBusy` that also refuses menu commands and refused
  arrows. `TrackDragClick` uses it, and since the merge also `StartDrag` of Task 10. In a plain gesture commands still arrive.
- **`GUI_Application`** has one Qt block instead of a guard round each native piece. It expects that `main` has called `XQt_Init`
  (Task 12), and `~GUI_Application` calls `XQt_Shutdown`. `GUI_Window` updates its menu bar when the application's menus change.
- **Quit during a logout:** `XQtApp` holds the request back while `XWin::IsBusy()`, refuses the logout and asks once later.
- **`GUI_Window.cpp/.h`:** the native Windows and Mac blocks got `&& !TOOLKIT_QT`. Task 7 had done that for Linux only.
- **All WED files compile with Qt on Windows except `WED_AppMain.cpp`**, which passes `lpCmdLine` to the constructor (Task 12).

**Failing first:** `error C2039: 'TrackPopupModel': is not a member of 'XWin'`, the same for `SetMenuBarModel`, and `'XWinQtLoop': is not
a class or namespace name`. The tests then found two mistakes in the new code: a hidden window kept its popup open, and the content
got the wrong size when menus were set several times in a row.

### The failure on Wayland (`menuBarWithTheMouse`)

**A real defect on every platform, now fixed.** The code took every refused arrow command for the key, also a mouse pick, because "a
disabled item can't be picked". But an item can be enabled and refused: when the menu closed before the click arrived, or when the
command was allowed as the menu opened and not any more at the pick. `refusedPickIsNoKey` gave the same `key 30 38 12` on Windows
before the fix. Now the shortcut's own event tells them apart. On the Mac, where the system's menu bar sends no such event, the
code asks whether that arrow key is down.

**Not settled:** why the popup is gone on Wayland. Presumably the compositor closes it, as Qt warns that it could not grab. Then the
test may go on to fail at a later line, such as `menu->isVisible()`. The test was not changed.

### Results

`XWinQtTest` with Tasks 7, 10, 11 and 13 merged: `AppTests` 18 passed, `XWinTests` 102, `XWinGLTests` 56, `KeyTests` 120, `MenuTests` 36,
`XWinMenuTests` 42, `DialogTests` 24, `ServiceTests` 24 (5 skipped, they want a real mouse button), `PixelScaleTests` 26, `ToolTests` 10.
With `QT_SCALE_FACTOR=1.5` 0 failed, but before Tasks 10 and 13 were merged. Two tests of other tasks fail:

- **`XWinGLTests::keepInExpose` crashes in Debug, every time**, and so ends the program. The mistake is in the test: `GLWin::GLDraw` runs
  `on_draw` itself, and the captures of the lambda die with the window. With a copy, `if (auto f = on_draw) f();`, all classes pass in
  Debug. Left to Task 7.
- **`XWinTests::quitInsideUpdateNow(window deleted)`** takes about 250 ms instead of less than 100 when the machine is slow. In 8 full runs
  `XWinTests` took 42 to 49 s instead of 22, and it failed in all of them; in 28 others never. The quit does arrive.
- **The last line of the output ("... test classes, 0 failed") was sometimes missing.** No crash: the exit code was 0 and everything at
  shutdown ran, but the C library did not write its buffer. `XWinQtTest.cpp` now calls `fflush`.
  *Later (2026-12-24):* the cause is found and fixed for all Qt programs, and the `fflush` is gone. See task-13.md, "On Windows".

- **`WEDQtTest`** links since Task 10: 14 passed, among them the new `menusAndCommands`. `dragsReachPanes` failed at first, as windows have a
  menu bar once the menu test has run; it now maps its positions.
  `menusAndCommands` failed once, in such a slow run, and not in 25 others; it now waits until its window is active again.
- **Native, Release:** WED, ObjView and XGrinder build. `test_phase1.py` 15 passed, `test_phase2.py` 12 passed, 0 failures. With real
  input, Ctrl+Z and a click on Redo in the Edit menu worked.
- **Broken on purpose in 26 ways**, each caught by at least one test (two by a crash). Two were missed at first, and tests were added:
  the guard for refused arrows in nested loops, and the note about the shortcut that was not cleared. Not tried: `Detach` without
  closing the popup (`deleteXWinInPopup` covers that case, but hiding the window closes it as well), and `StartDrag` as an `XWinQtLoop`,
  which no test covers.

**Real mouse and keyboard** (`SendInput`, on a test window, once): pick by click and by press-drag-release, Escape, a click outside,
a menu of the bar with a submenu. Each popup gave the right index or -1 and one `ClickUp`, and Ctrl+N worked right afterwards.
Ctrl+N during a popup or an open menu did nothing, and the popup stayed open. The click outside also arrives in the window; a native
popup menu (tried with Tk) does the same.

### Deviations from the plan, part B

- **The wait for `IsBusy()` is in `XQtApp`**, not in `try_quit`, so it can be tested without WED.
- **`GUI_Application` doesn't call `XQt_Init`;** `main` does, as OpenGL must be set up before (Task 12).
- **A popup during another popup or a drag returns -1** without opening.
- **On the Mac only:** the popup opens with its current item at the click, and a click outside is swallowed, as natively.
- **`TrackPopupCommands` stays**, as a wrapper, to leave `GUI_Window` alone.

### To check elsewhere

- **Linux:** `menuBarWithTheMouse` on Wayland; popups there at all, as Qt could not grab; `unshiftedKeyOnLinux` in `KeyTests`
  (needs the US layout), which has never run.
- **Mac:** nothing of part B was compiled there. `ArrowIsDown` in `XQtMenus.qt.cpp`; a refused Command+Up against a mouse pick of the
  same item; shortcuts during a popup and a drag; roles; the menu bar while a dialog is open; the popup's position.
- **Everywhere:** a shortcut during a drag of Task 10.

## For `decisions.md`

- **What is Ctrl+`[` on a keyboard without that key?** Options: Qt's character; the key, as native Windows. Choice: the key on
  Windows, Qt's way elsewhere. Reverse: `KeyForChar` in `XQtMenus.qt.cpp`.
- **Shortcuts from the keypad:** left as Qt does it. Reverse: ignore them in the action's shortcut event.
- **Dark menus and a taller menu bar** than native (seen in the prototype on Windows): not changed. Forcing the light scheme
  would be one call at start-up.

## Not verified

- **Linux and macOS:** see part B.
- macOS: role merging, shortcuts through the native menu bar (`[`, `]`, `/` with Shift; a refused Command+Up), and whether
  a menu opening always reports its closing.
- Real German or French keyboards: only characters that need Shift, and dead keys, on this one. No AltGr character was tried.
- AddressSanitizer: not run.

## Fix round 1 (Linux)

Fedora, KWin 6.8, everything in a headless session, 2026-12-24.

### 1. A refused Ctrl+arrow changed the selection

`XWin::WantsRefusedArrows()`, false by default, decides whether a refused arrow goes to `KeyPressed`. Only `WED_MapPreviewWindow`
returns true. `XQtMenus.qt.cpp` still reports every refused arrow, and `XWin` drops it. The fault was real. With a `GUI_TextTable`,
and then in WED itself with "Hangar" selected in the hierarchy (that test was written later, and run without the check):

```
FAIL!  : WEDTests::refusedArrowKeepsTheSelection()      Actual (cells.row): 3   Expected: 4
FAIL!  : RunningWEDTests::refusedArrowsInWED()          'GetSelectionCount() == 1 && IsSelected(Find("Hangar"))' returned FALSE
FAIL!  : XWinMenuTests::refusedArrows(bar, not wanted)  Actual (w.TakeLog()): "key 30"   Expected: ""
```

If nobody gets the key, `refusedArrowsInWED` fails at `height() > before`: the camera of the real preview no longer rises. All pass
now. `refusedArrows` also checks that the key arrives once if wanted, that it counts as down while held and as up afterwards, and that
a plain arrow and Ctrl+Left, which is no shortcut, still arrive.

### 2. The menu tests on Wayland

- **a.** `headless.sh` (not in the repository) starts `fake_pointer`, whose source is `test/qt/fake_pointer.c`. `POINTER=0` turns it off.
- **b.** Both menu classes check in `initTestCase` for real input, with a maximised window. With `POINTER=0`, once per class:
  `'CanOpenPopups()' returned FALSE. (no real input device in this session; popups can't open (see fake_pointer.c))`.
- **c.** Before, without the mouse: `deleteXWinInPopup() '!im' returned FALSE`, then `ToolTests::closingLastWindowQuitsTool() '!late' returned
  FALSE`. The tests now hold their window in a `unique_ptr`. In the same session without a mouse `ToolTests` then passes.
- **d.** When a popup has closed, KWin gives no window the focus for a moment, while `QApplication::activeWindow()` is still the old one.
  Waiting for `activeWindow()` alone still failed in 3 of 25 runs with `key 0`. `MenuWin::WaitActive` asks for `focusWindow()` too: no
  failure in 30 runs.

**CI needs no change, as far as can be seen:** in run 51476376658 all menu tests passed on Wayland. KWin 5.24 there seems to have a mouse of
its own. The new check has not run there yet. If it fails: install `libwayland-dev`, start KWin with
`KWIN_WAYLAND_NO_PERMISSION_CHECKS=1`, compile `fake_pointer.c`, start it in the background with `WAYLAND_DISPLAY=wl-test`, wait for "ready".

### 3. No commands during `StartDrag`

Two new rows in `noCommandsInNestedLoops`: `drag, Escape` and `drag, normal`. Both also check that the shortcut works afterwards. With an
`XWinQtBusy` instead of the `XWinQtLoop`: `'XWinQtLoop::IsRunning()' returned FALSE`, twice. X11 only; elsewhere a test can't start a drag.

### 4 and 5. Clicks outside a popup, and the menu bar

- `gui-framework.md` is corrected. The basis is the reviewer's run with real pointer events on Wayland and X11.
- `setNativeMenuBar(false)` outside the Mac. **No failing test:** the bar was not a global one in the reviewer's session either, although a
  registrar ran there. So this is a precaution.

### Results

Menu classes and `ToolTests` (passed, failed, skipped), with the state of Task 12 merged. PLACEHOLDER

| | `MenuTests` | `XWinMenuTests` | `ToolTests` |
|---|---|---|---|
| Wayland, scale 1 and 1.5 | 34, 0, 0 | 43, 0, 2 | 10, 0, 0 |
| X11, scale 1 and 1.5 | 34, 0, 0 | 45, 0, 0 | 10, 0, 0 |

The two skipped are the drags. `WEDQtTest` with 0 failed in all four. The whole `XWinQtTest` was run there too; other classes failed in places,
none because of this round:

- **`XWinTests::position` fails on X11** in most runs (height 472 instead of 520), with the code from before this round as well.
- **`w.Open()`, `closeWaitsForGesture`, `resizeReportsAtOnce` and `clipboardBetweenPrograms` fail now and then on Wayland**, with and without the fake
  mouse. In six runs of `XWinTests` each, 7 failures without it and 1 with it, on a busy machine.
- **X11 at 1.5:** in two of five runs of the whole program, windows stopped being activated and everything after that failed, once with the
  old `headless.sh`. Presumably KWin's Xwayland; not looked into.

### Not verified

- Windows and the Mac: nothing of this round was compiled there.
- Native WED was not built. Its changed files give the same preprocessed text as before (`WED_MapPreviewWindow.cpp`, which includes both
  headers), as all changes are inside `#if TOOLKIT_QT` or in `*.qt.*` files.
- A real keyboard: the arrows were sent with QTest.

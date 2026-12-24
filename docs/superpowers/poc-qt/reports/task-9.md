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
- **Mac, by reading:** the same modifiers, Command for `gui_ControlFlag`. What stood here about Command+Q was wrong, see "Part B on the
  Mac".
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

## Part B on the Mac

2026-12-24, macOS 27.2 on Apple silicon, Retina screen of 2056x1329 units. Keys and clicks were events given to the program itself,
not real input.

| Fault | Cause | Fix | Before, after |
|---|---|---|---|
| Cmd+Q orthogonalized | Qt gives the key to its Quit item and to ours, and AppKit took ours. Natively AppKit removes it from Orthogonalize | `XQt_SetMenus` reserves it. Cmd+`,`, Cmd+H and Option+Cmd+H are not among WED's 48 shortcuts | `everyWEDShortcutFiresItsOwnCommand`: `Ctrl+Q: pick 2020`, then passes |
| About, Preferences and Quit did nothing after a package was opened, or in the 3D preview | All windows share these items. They belonged to the preview, whose commands don't reach the application | `GUI_Window` sends the three to `gApplication`. Quit is refused while `XWin::IsBusy()` | In WED: no window opened, then both do. Quit asks about the unsaved document, and is refused with the mouse button down |
| The same three disabled while the Validation Result List is open | Qt doesn't note the menu bar of an item that has its role from the start (`QCocoaMenu::insertNative`), and takes it for one of a blocked window | The role is set once the action is in its menu | `appMenuWorksInModalWindow`: `isEnabled` false, then passes. In WED Cmd+Q quits from there |
| The 3D preview refused its own three commands | No `CanHandleCommand`; Qt asks first | Added, with the list of `HandleCommand`. Native asks only the application, so nothing changes there | In WED: the three items disabled and Shift+Cmd+P without effect, then enabled and it closes the preview |
| Preferences opened over a file panel | The Mac's menus work on during a native panel | `RunDialog` holds an `XWinQtLoop`, so all commands are refused | `noCommandsWhileAlertIsOpen`: `pick 2000`, then passes. In WED Preferences opened, then not |
| "Emoji & Symbols" and "Start Dictation" piled up in Edit | AppKit adds them again each time Qt sets the menu bar | Both turned off with `registerDefaults:`, so for this process only and not saved | `systemItemsInEditMenuDontPileUp`: 12 items instead of 9, then passes. In WED 68 items after opening two packages and switching, then always 30 |
| A window whose menus were set again had none | `QMainWindow::setMenuBar` takes the window from the new bar when it drops the old one. WED does this only at the start, so it was never seen there | The old bar goes first | The same test: 0 items instead of 4, then passes |

- **Ctrl+Cmd+Space is lost with "Emoji & Symbols".** The key belonged to that item, natively too. To check by hand, in a text field of
  WED: the Globe key with E.
- **Native really refuses Preferences over a file panel:** nothing in the panel takes `menu_picked:` (`targetForAction:` gives nil), and AppKit
  disables About and Settings. With Qt they look enabled there, but do nothing.
- **Quit over a file panel is different:** natively it closes the panel, and WED goes on. With Qt it does nothing.
- **The popup tests hung because of the tests.** QTest calls `processEvents()` after each event without an `XWinQtBusy`, which takes the wake-up of
  the loop that should end. Every nested loop in the program has one: `XWin.qt.cpp` (`TrackDragClick`, `TrackPopupModel`, `StartDrag`,
  `UpdateNow`) and `RunDialog`. `InPopup` and `Later` now wake the loops, which also cured `noCommandsInNestedLoops`.
- **`maximisedWindowKeepsItsSize` at scale 2:** the screen has 1028 units, 996 of them next to the Dock, and the test wanted more than 1000. It
  now goes by the size of the screen.
- **Tests that don't get the focus after `cleanExit`:** `raise()` calls `[NSApp activateIgnoringOtherApps:YES]`, `activateWindow()` only
  `makeKeyWindow` (`qcocoawindow.mm` of 6.12.1). With another program brought to the front when `cleanExit` ended,
  `trackerSeesRealShortcut` and 16 of the `MenuTests` failed; with `raise()` none did. The result in CI is still open.
- **`XWinGLTests::throwInDraw` ends the program on this Mac, every time**, also without these changes: `terminating due to uncaught exception
  of type int`. Qt's Widgets code has no unwind information there (encoding 0 in the program's unwind table), so no exception gets
  through it. An assert that fails inside `GLDraw` would end WED in the same way (inferred). Left to Task 7. The results below are
  from a build in which that test is skipped.

**Results**, merged with b20d2dfbc, `XWINQT_EXPECT_PLATFORM=cocoa`, the same at scale 1 and 2, alone and with `ctest`: `AppTests` 17 passed,
`XWinTests` 101 (2 failed), `XWinGLTests` 58 (1 skipped, see above), `KeyTests` 115, `MenuTests` 33, `XWinMenuTests` 41, `DialogTests` 43
(1 failed), `PixelScaleTests` 26, `ServiceTests` 30 (7 skipped), `ToolTests` 10. The failures are the same without these changes:

- **`quitInsideUpdateNow`:** `!slept` is false. "window stays" fails every time, "window deleted" in some runs. Left to Task 6.
- **`dialogWhileQuittingIsLogged`:** on the Mac the question is the `informativeText` of the box, and `RunDialog` logs only `text`. So the log
  doesn't tell which package it was about. Left to Task 11.
- **`WEDQtTest`:** `WEDTests` 14 passed, 1 skipped. `RunningWEDTests` stops at `gestureLeavesNothingBehind`, which hangs. One by one,
  `commaDecimalLocale` hangs too, and so did `closeDuringPopup` before the last merges. Probably the same cause as in the popup tests above (not
  checked). `savedSizeStays` finds a width of 1992, the whole screen, instead of 900. Left to Task 12.

**Native**, Release for macOS 12.0: `test_phase1.py` 15 passed, `test_phase2.py` 12, `test_phase3.py` 10, 0 failed; parity with the Mac baseline
0 differences. With Qt, ObjView and XGrinder quit with Cmd+Q, exit code 0.

**Quit with two unsaved documents**, in WED with the real alerts, with Cmd+Q and with the menu item; right after opening the packages, with
the 3D preview active, with a polygon selected and with the Validation Result List open:

- **Cancel at the first question:** both stay open, unchanged and unsaved.
- **Discard or Save, then Cancel:** WED goes on, but the first document is closed, with Save after it was saved. The second is unchanged
  and unsaved. Native does the same: `WED_Document::TryCloseAll` closes each document as soon as it has its answer.
- **Save or Discard for both:** the files are right, exit code 0.
- **Native loses changes here, Qt doesn't.** With the Validation Result List open, "Discard" for its package also closed the other one,
  without a visible question and without saving (3 of 3 runs). Probably `~XWin` in `XWin.mac.mm`: its `stopModal` for the list ends the next
  alert, and `DoSaveDiscardDialog` takes any unknown answer for Discard. Not fixed. (Later confirmed; see the punch list.)

### The failures that were left

Looked into later on 2026-12-24, on the same Mac.

| Test | Cause | What was done |
|---|---|---|
| `quitInsideUpdateNow` | The test. Cocoa reports `aboutToBlock` for every wait of its run loop, also one that ends after 1 to 3 ms because the wake-up is already on its way. The whole quit took 1 to 15 ms, most of it deleting the window. With the wake-up taken out of `UpdateNow`, "window stays" hung until the watchdog came (4 of 4) | On the Mac only the limit of 1 s counts. WED on Qt ends 44 to 139 ms after Quit, native 18 to 78 ms |
| `dialogWhileQuittingIsLogged` | The program: `RunDialog` logged only `text`, and on the Mac the question is the `informativeText` | Both are logged |
| `throwInDraw` | macOS: no exception gets out of a draw callback, see below | Skipped on the Mac |
| `gestureLeavesNothingBehind`, `commaDecimalLocale`, later also `refusedArrowsInWED` and `closeDuringPopup` | The test: a click on a table cell waits in `XWin::TrackDragClick` (`XWin.qt.cpp:450`). The release comes through `QTest::mouseRelease`, whose `processEvents()` takes the wake-up of that loop, as in the popup tests | The timers of the tests wake the loops |
| `savedSizeStays` | The test: it stores no position. The default one of a zoomed window has its bottom edge at the screen bottom, which `SetBoundsSafe` rejects, so the window stays zoomed. Native does the same | A position that fits, and a size that fits at scale 2. The test now also checks that opening and closing changes nothing in the file |
| `refusedArrowKeepsTheSelection` (new) | Probably the test: it doesn't wait until the window is `ready`. Failed in all 5 full runs without the wait, never alone, and in none of 9 full runs with it | It waits |

- **All of `WEDQtTest` passes on the Mac**, at scale 1 and 2: `WEDTests` 17 passed, 5 skipped, `RunningWEDTests` 19 passed, 2 skipped.
- **Two new tests** in `WEDQtTest.cpp`, as `XWinQtTest` has no `GUI_Window`. `appCommandsReachTheApplication` fails without 9c1a44b16
  (`MenuQuery` false for 1000, active and hidden), `previewTakesItsOwnCommands` without 3a41c3b1b (no command taken instead of three) and also
  when the preview forwards every command.
- **`XWinQtTest`**, alone and with `ctest`, at scale 1 and 2: 10 classes, 0 failed. Native `test_phase1.py` to `test_phase3.py`: 15, 12 and 10 passed.
- **CI:** in run 51487188441 the Mac job still ended at `throwInDraw`, before `KeyTests` and `MenuTests`. So whether `raise()` helps there is still open.
  `nestedLoopInDraw(same draws)` failed there too (`a_draws > 0`), but not on this Mac. Not looked into.
- **Licences:** with the maps of this build, `list_linked_licenses.py` ends with 0 for WED, ObjView and XGrinder, and `write_license_notices.py --check` too.
  `b64.c` is linked in WED only, Apple's `libclang_rt.osx.a` in all three, as the notices say. The three programs contain `QT_QPA_PLATFORM`, the native ones don't.
- **An assert or exception in `GLDraw`**, tried in WED with a temporary change: native and Qt both end with SIGABRT, for a failed `Assert` and for
  a `throw`, native also in a Release build with `DEV=1`. Before that Qt shows WED's message about the bug. Native doesn't: `runModal` returns
  -1001 after 5 ms, probably as AppKit refuses alerts while it draws, so the message is only in the log. `DebugAssert` does nothing with `DEV=0` and the same as `Assert` with `DEV=1`.
- **The saved size**, the same in native and Qt with no position, one that fits, and one near the bottom of the screen: opening and closing
  changes neither the file nor the dirty state nor the global prefs. In the first and the last case the window is zoomed, and a later save
  writes the zoomed size (1992 x 1258 here) to the file and to the global prefs. With a position that fits, the size stays.

## For `decisions.md`

- **Quit with two unsaved packages, Save or Discard for the first and Cancel for the second:** the first stays closed, as in native WED.
  It stays that way.
- **"Emoji & Symbols" and "Start Dictation" are missing on the Mac**, and with them Ctrl+Cmd+Space no longer opens the emoji panel in WED on
  Qt. Globe+E is still to be checked by hand, as it needs a real key.
- **Differences from native on the Mac that stay:** "Preferences..." instead of "Settings…"; titles on the start window and About; an active
  minimise button on About; centred windows sit lower; no Window menu; a separator at the end of Help.
- **Which commands does the active 3D preview take?** Its own three, and About, Preferences and Quit. The punch list has an older
  decision to route commands to the document window; all others are refused, as `HandleCommand` always did.

- **What is Ctrl+`[` on a keyboard without that key?** Options: Qt's character; the key, as native Windows. Choice: the key on
  Windows, Qt's way elsewhere. Reverse: `KeyForChar` in `XQtMenus.qt.cpp`.
- **Shortcuts from the keypad:** left as Qt does it. Reverse: ignore them in the action's shortcut event.
- **Dark menus and a taller menu bar** than native (seen in the prototype on Windows): not changed. Forcing the light scheme
  would be one call at start-up.

## Not verified

- **Linux:** see part B.
- macOS: a refused Command+Up with a real key, and any real mouse or keyboard input.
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

Menu classes and `ToolTests` (passed, failed, skipped), with the Mac's fixes to the menus merged:

| | `MenuTests` | `XWinMenuTests` | `ToolTests` |
|---|---|---|---|
| Wayland, scale 1 and 1.5 | 34, 0, 0 | 44, 0, 2 | 10, 0, 0 |
| X11, scale 1 and 1.5 | 34, 0, 0 | 46, 0, 0 | 10, 0, 0 |

The two skipped are the drags. `WEDQtTest` with 0 failed in all four. The whole `XWinQtTest` was run before that merge; other classes failed in places,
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

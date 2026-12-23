# Task 11: file pickers and alerts

Done on macOS 27.2 (Apple silicon), Qt 6.12.1, 2026-12-23. Not built or run on Windows. Linux: see "Fix round 1" at the end.

## What was done

- **Step 1, tests.** `test/qt/test_dialogs.cpp`, class `DialogTests`: the five tests of the plan, and others for button
  order and keys, a dialog inside a click, closing a window while a dialog is open, another thread, each kind of picker,
  overwriting, and (Mac only) four against the real macOS panels. Failing first: undefined symbols for the five functions.
- **Step 2, implementation.** `src/Utils/PlatformUtils.qt.cpp`. In the three OS files the dialogs are inside
  `#if !TOOLKIT_QT`. Dialogs follow the rules at the top of `XWin.qt.h`, with `LoseAnyGrab()` from Task 7.
- **Step 3, second round.** Three faults of the first commit (54514684d), each with a test that failed first:

| Test | Failure |
|---|---|
| `timerLeavesNativeDialogOpen`, 2 of 6 rows | `closed by the timer, at tick 11` (alert), `at tick 10` (picker) |
| `openPanelShowsPrompt`, 3 of 4 rows | `Actual (message): ""`, `Expected: "Pick ü"` |
| `nativeFolderHasNoTrailingSlash` | `.../ü/` |

  The rows with a plain timer and with the mouse button held passed from the start. With the button held, a trace showed that
  the gesture had already ended at the fifth timer call with the panel open. The test tells "closed by the timer"
  from "closed by the test" with a flag that it sets just before it closes the dialog itself.

## Results

| Check | Result |
|---|---|
| `XWinQtTest`, `XWINQT_EXPECT_PLATFORM=cocoa`, scale 1 and 2 | 7 classes, 0 failed; `DialogTests` 35, `XWinTests` 103, `XWinGLTests` 47 |
| `ctest` | passed |
| Native `WED`, `ObjView`, `XGrinder`, `DSFTool` | build |
| `test_phase1.py` to `test_phase3.py`, native WED | 15, 12, 10 ok; 0 failures |
| `compare_parity.py test/mcp/baseline/mac <new>` | 0 differences |
| `WED` with Qt | `GUI_Application.cpp` and `WED_Application.cpp` don't compile yet (Task 9, part B); no other errors |

The native build, the MCP tests and parity ran before the last merge, which changed only files of the Qt build. No code was
broken on purpose to test the tests, beyond the failures above. On a Mac, `ctest` now opens real panels for a moment (11 rows).

**Added after the review:** `nativeAlertKeys` (4 rows) opens the real alert, reads title and key of each button, clicks the one with
that key and checks the result. Return is on Save or the confirm button, Escape on Cancel, also when that button has another title.
With wrong expectations, once for the keys and once for the result, it failed. A native `NSAlert` in a separate program
gave Escape only to a button called "Cancel".

## The timer rule

No `XWinQtBusy` and no `UpdateNow` from a timer while a native panel is open; reasons in `gui-framework.md`. By reading:

- Only refresh or change their own window: `GUI_TextField`, `GUI_ScrollBar`, `WED_SlippyMap`, `WED_Sign_Editor`,
  `WED_AboutBox`, `WED_MetadataUpdate`. `GUI_DestroyableTask` deletes windows; Task 10 makes it wait.
- The MCP timer opens no panel, as its hooks answer.
- `WED_GatewayImportDialog` and `WED_GatewayExportDialog` can show an alert from their timer. With another panel open that would
  be the fault above, but no way to get there was found: the import dialog hides "Select with File" during a download.
- Progress: no GUI code shows any during a long operation. `WED_StartWindow::ShowMessage` calls `UpdateNow`, not from a timer.
- `GUI_Window::Timer` calls `UpdateNow` only in a native Mac drag. Task 10 has to keep to the rule there.

## Native and Qt panels side by side (Mac)

Both versions of the functions ran in a small program that operated the open panel from a timer.

- Same: button text, "New Folder" only where native has it, files or folders, multiple selection allowed, returned value on
  cancel.
- Folders with a composed and a decomposed `é`: both versions gave back the bytes of the name that was passed in as
  `initialPath`. That isn't a folder found by browsing, which is untested. For the decomposed one native gave `/tmp/...` and
  Qt `/private/tmp/...`, the same place; why is not known.
- The prompt was not visible in Qt's open, multiple and folder panels (screenshots); it is now. Save shows it as the title.
- **Different, accepted:** the name field of a save panel is empty with Qt, with no name filled in, and the button is disabled until
  one is typed. Natively on the Mac it says "Untitled" and the button works at once. The Windows code gives no name either (by reading).
- Not compared: choosing files, several files, and typed names. macOS ignored both when set from inside the process,
  natively too. See the checks by hand.

## Differences from the plan and from native

- No file filters: no platform uses `inID`. Plan corrected.
- The two native versions disagree in places. Chosen: Escape and the close box always cancel; the buttons read
  Save, Discard and Cancel; the button of a picker has the caller's text; saving over a file asks first.
- On cancel the buffer is emptied (the Mac left it alone), as two callers use it without looking at the result.
- A path that doesn't fit gives 0 and an alert; natively it was cut off and returned as valid.
- Callers put a name such as `apt.dat` in the buffer before saving, but no platform shows it. Kept.
- Without a `QApplication`, or on another thread, an alert only goes to the log and stderr, and questions are cancelled.
- `PlatformUtils.qt.cpp` includes `XWin.qt.h`, which says that it is private to `src/UI`.
- Accepted: Qt keeps the last folder in its own settings (`com.qtproject.plist` on the Mac), shared with the user's other Qt programs.

## To check by hand

1. **Mac, accept** (after Task 12, in WED on Qt and in native WED, both with a scratch X-Plane folder). In a scratch folder run
   `mkdir $'comp \xc3\xa9' $'deco e\xcc\x81'` and put two valid apt.dat files, `a.dat` and `b.dat`, in each.
   - Multiple: File > Import apt.dat..., select both files in `comp é`, then the same in `deco é`. All airports must appear.
   - Single: with a file `é.txt` of airport IDs, use "Select with File" in File > Import from Airport Scenery Gateway... The
     airports in it must be selected. This uses the network.
   - Save: File > Export apt.dat..., type `é.dat`. `ls | xxd` must show the same bytes for the name from both programs.
2. **Mac, keys:** covered by `nativeAlertKeys` since the review, except for real key presses.
3. **Windows and Linux:** build, run `XWinQtTest`, then open each kind of dialog. It must stay in front of WED's window.

## For other tasks

- **12:** `WED_AppMain` can show an alert before `XQt_Init` or after `XQt_Shutdown`; that is then only logged.
- **13:** ObjView and XGrinder need `PlatformUtils.qt.cpp` in their source lists.
- **5:** the key tracker doesn't see a release that goes to a native panel. Fixed in fix round 1.

## Fix round 1 (Linux)

Fedora 45, Qt 6.12.1, in a headless KWin, 2026-12-24. The new tests have not run on Windows or the Mac.

| Finding | Change | Test in `test_dialogs.cpp` |
|---|---|---|
| 1. A dialog after another could vanish behind the window | `XWinQtImpl::DialogParent()`, `XWin.qt.cpp:168`; used in `ShowWindow` (181) and `RunDialog` (`PlatformUtils.qt.cpp:38`) | `dialogsInARowKeepParent`, 3 rows |
| 2. A path that is too long failed silently | `DoUserAlert` with the path, `PlatformUtils.qt.cpp:128`. Still returns 0 | `longPathDoesNotOverflow`, extended |
| 3. A key stayed down after a native panel | `RunDialog` calls `XQtKeyTracker::Clear()`, `PlatformUtils.qt.cpp:56`. The function was there already, from Task 10 | `keyIsUpAfterDialog`, also with auto-repeat |
| 4. Dialogs return at once between `XQt_Quit()` and the end of the loop | `RunDialog` logs the question that was lost, `PlatformUtils.qt.cpp:34`; new `XQt_IsQuitting()` in `XQtApp.qt.h`; `gui-framework.md` | `dialogWhileQuittingIsLogged` |
| 5. An alert inside `GLDraw` took away the context of the window | `RunDialog` goes back to `XWinQtBusy::drawing` if it is set, `PlatformUtils.qt.cpp:58` | `alertInDraw` in `test_xwingl.cpp` |

**Different from the finding:** not one remembered window in a `QPointer`, but the order in which the windows were active. When
several unsaved documents are closed, the last active window is the one that was just deleted, and the next question would again
have no parent. The rows "deleted" and "hidden" test that the window before it is taken.

**Before**, the new tests on the old sources, the same on Wayland and X11:

```
FAIL!  : DialogTests::dialogsInARowKeepParent(nothing) Compared QObject pointers are not the same
   Actual   (parent): <null>
   Expected (want)  : QWidgetWindow/"QMainWindowClassWindow"
FAIL!  : DialogTests::dialogsInARowKeepParent(deleted)	(the same)
FAIL!  : DialogTests::dialogsInARowKeepParent(hidden)	(the same)
FAIL!  : DialogTests::keyIsUpAfterDialog() '!XWin::IsKeyDown(GUI_VK_A)' returned FALSE. ()
FAIL!  : DialogTests::dialogWhileQuittingIsLogged() 'strstr(text, "Save package <x>?")' returned FALSE. ()
FAIL!  : DialogTests::longPathDoesNotOverflow() Compared values are not the same
   Actual   (mShown)            : 1
   Expected (size > len ? 1 : 2): 2
FAIL!  : XWinGLTests::alertInDraw() 'same' returned FALSE. ()
FAIL!  : XWinGLTests::alertInDraw() Compared values are not the same
   Actual   (glGetError())       : 1280
   Expected (GLenum(GL_NO_ERROR)): 0
```

**After**, on Wayland and X11: all `PASS`.

The reviewer's program for finding 1 (two alerts in a row, then KWin activates the WED window) ran again on Wayland: the second
alert now has a parent, and a screenshot shows it in front of the window. With the WED window minimised, an alert is still visible,
on Wayland and X11.

Full `XWinQtTest`:

| Run, after the last merge | Wayland, 1 | Wayland, 1.5 | X11, 1 | X11, 1.5 |
|---|---|---|---|---|
| `DialogTests`, `alertInDraw` and `nestedLoopInDraw` alone | passed | passed | passed | passed |
| All 10 classes | failures, see below | failures, see below | 0 failed | stopped after 10 minutes, see below |

None of the failures in the full runs is explained by these changes, but the full runs are **not clean**:

- **Windows that don't open in time.** `Open()` returns false in a random test, in all configurations but not in every run, while other
  agents used the machine. Tests that then return early leave their window behind, and the tests after it fail too. On X11 at 1.5 that
  used up the 10 minutes, so `DialogTests` didn't get its turn in that run. In the full run on Wayland at 1, three rows of `DialogTests`
  failed in this way (`qWaitForWindowExposed`, `qWaitForWindowActive`). The sources without these changes fail in the same way, on
  Wayland (2 of 3 runs side by side) and on X11 at 1.5. The cause is not known; load is a guess.
- **Popup menus on Wayland** (Task 9): `popupReturnsIndex`, `noCommandsInNestedLoops(popup, ...)`, `openMenuIsBusy` and others in
  `XWinMenuTests`, and `closingLastWindowQuitsTool` in `ToolTests`. They fail on Wayland without these changes too, and pass on X11.
- `menuBarWithTheMouse` on Wayland was known.

**Not from this task:** `XGrinder` doesn't compile here with GCC 16: `XGrinderApp.cpp:147: 'va_start' was not declared`. `WED` was not
built.

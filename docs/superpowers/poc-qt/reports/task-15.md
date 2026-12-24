# Task 15: Windows

## Step 1: the workflow (2026-12-24)

Windows and Linux. The macOS job is described in `ci-macos.md`.

- **A step for each program:** XWinQtTest, ObjView, XGrinder, WED, WEDQtTest. The steps after `Prepare the tests` run even if
  an earlier one failed. The job is still red then, but shows which part failed. No `continue-on-error`.
- **Test runs:** XWinQtTest with `XWINQT_EXPECT_PLATFORM`, and WEDQtTest. Failed tests, skips and totals become an annotation,
  because logs can't be read without a login.
  - Windows: with Mesa's software OpenGL next to the program, as the runner has only OpenGL 1.1.
  - X11: Xvfb with openbox, as the tests need windows that become active.
  - Wayland: `kwin_wayland --virtual`. Weston's headless mode has no mouse or keyboard; it stays for QtProbe. `QT_QPA_PLATFORM`
    is not set for XWinQtTest, so the program has to choose Wayland itself.
- **glibc:** `objdump -T` on WED, ObjView, XGrinder and QtProbe. A symbol above 2.35 fails the step, and the error names the
  program, the symbols and their versions. Tried locally with made-up `objdump` output, with and without newer symbols. The runner
  itself has glibc 2.35, so this can only fail when the image changes.
- **Uploads:** `qt-windows-2022` and `qt-ubuntu-22.04`, with a `README.txt`: Windows needs the Visual C++ runtime; on Linux the
  download loses the executable bit.
- **Conan:** with only conan-center as remote, every package of the lockfile is found for Windows and Linux.

### Results

| | 803829f3d | 2af809451, with WED's new start-up |
|---|---|---|
| Windows: build | WED fails (`WED_AppMain.cpp`) | all pass |
| Windows: XWinQtTest, WEDQtTest | pass, 5 skipped | pass, 5 skipped |
| Linux: build | WED and XGrinder fail | XGrinder fails (`va_start`; fixed since in e91b8ebbf) |
| Linux X11: XWinQtTest, WEDQtTest | pass | pass |
| Linux Wayland: XWinQtTest | 1 failed | 1 failed |
| Linux Wayland: WEDQtTest | 2 failed | 2 failed |
| glibc check | passes for ObjView and QtProbe | passes for WED, ObjView and QtProbe |

The same three tests failed on Wayland both times:

- `ServiceTests::clipboardBetweenPrograms(copy there, paste here)`: "no text"
- `WEDTests::menusAndCommands`: the shortcut in a dialog doesn't arrive (`WEDQtTest.cpp:410`)
- `WEDTests::dragsReachPanes`: dropped at y 221 instead of 240

Whether the cause is in our code, in the tests or in this old KWin (5.24) is not known.

### Open

- **Notarising on manual runs**, which the plan asks for, is not there: the workflow uses no secrets.
- XGrinder on Windows and Linux is uploaded without its converters (`tools/`); on macOS they are in the zip.
- The uploaded programs were not downloaded and started.
- XGrinder's glibc symbols have not been checked in a run yet.

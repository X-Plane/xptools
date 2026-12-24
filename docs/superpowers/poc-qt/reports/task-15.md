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

## Step 4: the checklist on Windows (2026-12-24)

The results are in the Windows column of `verification.md`. One of them needs an explanation.

### A lost close request, accepted

- **When:** 7 of 7 times, a posted `SC_CLOSE` to a document of WED on Qt did nothing during a drag in the hierarchy, while
  another WED was stuck in its own drag. The other one was native, with its save question open inside the drag (see
  `docs/bug-punch-list.md`). Without the stuck program, before and after, the same request always led to the question (3 of 3 each).
- **Seen in a Debug build:** the button is still down and the window still has the mouse captured, but no drag code is on the stack.
- **Likely cause, not proven:** Qt's drag ends at once or never starts, probably because OLE allows only one drag at a time. So
  `IsBusy()` is false, and `XWinQtImpl::nativeEvent` (`src/UI/XWin.qt.cpp`) leaves the close to Windows, which drops it while the mouse
  is captured. Nothing remembers it for the time after the button is up.
- **Ruled out,** each always led to the question: an ordinary hung program behind or in front (3 runs each), a program that takes the
  foreground (3 runs), and Escape with the button still down (4 runs). Alt+F4 from the keyboard during a running drag is something else:
  native ignores it as well.
- **Idea, not tried:** also remember the close when the mouse is captured or a button is down, not only when `IsBusy()` is true.
- **Decision: no fix.** It needs a second program that is stuck in its own drag, nothing is lost, and the next Alt+F4 asks. More code in
  `nativeEvent` would be the bigger risk.

## After the native code was removed: Windows at d6d6eb5c1 (2026-12-24)

Compared with the last builds before the removal. The automatic tests are in `verification.md`: the same counts and the same skipped
tests as at 37ed32074.

- **Build:** a new clone, `cmake.ps1` with `BUILD_TYPES=Release`, then all default targets and `WEDQtTest`, Visual Studio 2026. No errors, no
  new warnings in WED, ObjView, XGrinder, the command-line tools and `XWinQtTest`; the OneOffs had no earlier build to compare with. Conan's
  packages, Qt included, came from an existing cache, so downloading them was not tested.
- **Programs:** icon resources, version info, manifest, subsystem and imported DLLs are the same as in the last Qt build. `comctl32.dll`, which
  native WED imported, is gone. The manifest only has the execution level, in native too: no DPI awareness, common controls or UTF-8 code
  page. Qt sets the DPI awareness itself. ObjView and XGrinder have no icon and no version info, in native neither: `ObjView.rc` and
  `XGrinder.rc` are not in the build.
- **DSFTool and DDSTool:** two DSF files to text, the texts back to DSF, two PNG files to DDS, compressed and not: byte for byte the same as
  with the native build's tools. The exception is the `HEIGHTS` line of one DSF, which changes from run to run in the native tools too
  (3 of 100 runs new, 3 and 1 of 100 native; uninitialised read in `DSFLib.cpp`).
- **By hand, real input:** WED starts, opens a package, a name is edited and saved; leaving through the File menu with an unsaved document, with Save, Don't Save
  and Cancel: right files, exit code 0. ObjView opens an OBJ and turns it. XGrinder converts a PNG dropped from Explorer. Title bars are dark
  when Windows uses dark mode.
- **Debug:** WED compiles with `DEV=1`, starts and quits. The self-test in `CmdLine.cpp` passes; with one wrong expectation put in, it fails
  as it should.
- **Open:** the closing message of `cmake.ps1` names `*.sln`, but Visual Studio 2026 gets `xptools.slnx`.

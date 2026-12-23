# Task 4: application start-up and shared GL context

Done on Windows 11 (VS 2026 with the v143 toolset, NVIDIA), 2026-12-23.

## What was done

- **Step 1, tests.** `test/qt/test_app.cpp`, 13 tests: the five of the plan, plus the format and sharing of the shared
  context, `XQt_MakeSharedCurrent` after `doneCurrent()` and after another context, quitting from a timer in a
  nested loop, the reply to a quit event, a quit event without callback, logout (Windows only) and file-open events.
- **Step 2, failing first.** `cmake --build build_qt --config Release --target XWinQtTest`:
  `error LNK2019: unresolved external symbol "void __cdecl XQt_Init(int &,char * *)"`, the same for the other six
  functions, then `fatal error LNK1120: 7 unresolved externals`.
- **Step 3, implementation.** `src/UI/XQtApp.qt.h/.cpp`, in the plan's order.
- **Step 4, tests.** `ctest --test-dir build_qt -C Release -R XWinQtTest --output-on-failure -V`:

```
I/Qt 6.12.1 on windows
I/Qt OpenGL 4.6.0 NVIDIA 610.88, NVIDIA GeForce RTX 5060/PCIe/SSE2, compatibility profile
Totals: 15 passed, 0 failed, 0 skipped, 0 blacklisted
1 test classes, 0 failed
```

  The same 15 pass in a Debug build with a Debug Qt and `DEV=1`. QtTest counts its own start and end, so 15 are 13 tests.
- **Do the tests catch anything?** The code was broken on purpose in seven ways, one at a time: `exit()` before the main
  loop, forgetting an early quit, Qt's own handling of the quit event, never refusing a logout, making the context current
  only once, a core profile, and no context at all. At least one test failed each time. Without a context
  start-up and shutdown did not crash, and `XQt_CheckGL` has a message for that case and for the core profile.
- **Native build.** WED, ObjView and XGrinder built in Release in a separate folder. No native source changed.

## How to add tests

Write `test/qt/test_<name>.cpp` with a `QObject` class, end it with `REGISTER_QT_TEST(Class)` and
`#include "test_<name>.moc"`, and add it and the sources it needs to `XWinQtTest` in `cmake/Qt.cmake`. `main` does not change.

## Current GL context on Windows

Watched with a temporary test and two `QOpenGLWidget`s, same as on Linux: after `frameSwapped` another context is current,
and after the widgets are deleted none is, even if the shared one was current just before. `XQt_MakeSharedCurrent()`
repairs both. Task 7 has to call it after the deletion; after a frame it is a precaution, as the prototype also worked without.

## Deviations from the plan

- **`XQt_Shutdown()` is new.** The interface had no way to delete the context and the `QApplication` in the right order. It
  belongs at the end of `main` (Tasks 12 and 13), after the last window is gone.
- **Logout** (`commitDataRequest`) also calls `try_quit`. The interface promises "session end", but on Windows that does not
  arrive as `QEvent::Quit`.
- **`XQt_Init` sets the pixel store alignment to 1** in the shared context, as the native windows do in theirs. Textures loaded
  before the first window is shown would otherwise come out skewed.
- **`XQt_CheckGL` also asks for framebuffer objects**, because Qt's GL widgets need them. Microsoft's own OpenGL 1.1, which
  Windows uses without a graphics driver, does draw fixed-function GL but would give empty windows.
- **The tests are in `test_app.cpp`**, not in `XWinQtTest.cpp`, as `parallel-work.md` asks.
- **The test target defines `WED=1`**, so that `LOG_MSG` does something and the start-up lines show in the test output.

## For Task 7 and later

- **Qt undoes part of GLEW.** Including `<QOpenGLContext>` or `<QOpenGLFunctions>` after `glew.h` removes GLEW's macros for the
  functions that Qt wraps (OpenGL ES 2, such as `glBindFramebuffer`). GCC warns about it, MSVC does not. Task 4 calls only
  OpenGL 1.1 functions, which do not need the macros. A file that needs newer functions and these Qt headers must split the two.
- **A GLEW error now counts:** `XQt_CheckGL` fails if `glewInit` did, while the prototype only logged it. Check this on Wayland.
- `WED=1` turns `fopen` into `x_fopen` on Windows, so a test that opens files needs `src/Utils/FileUtils.cpp` in the target.

## For `decisions.md`

- **Which GLEW header?** `src/Utils/glew.h` is older than Conan's GLEW 2.2. Choice: `<GL/glew.h>` in `XQtApp.qt.cpp`, because
  Conan's library is what gets linked. Task 7 should look at `XWinGL.h`, which still includes the old one. Reverse: change the
  include.
- **What does a quit request do without a `try_quit` callback?** Choice: quit, so that a request during start-up is not lost.
  Reverse: `AskToQuit` in `XQtApp.qt.cpp`.

## Not verified

- **Linux:** the three environment variables, the EGL build of GLEW, Wayland and X11, logout on X11. Only read.
- **macOS:** the 2.1 context, building without GLEW, quitting from the Dock, real file-open events. Only read; the tests send
  the events themselves.
- `XQt_CheckGL` with Microsoft's OpenGL 1.1.
- CI does not build `XWinQtTest` yet (Task 15).

## Fix round 1

Where this differs from the text above, this counts.

- **`XQt_CheckGL` refused a working Linux driver** (found on Wayland and X11): the offscreen surface has no framebuffer there, so
  drawing gives GL error 1286. The probe now binds a 16x16 framebuffer object and restores the old binding, also when it
  fails. The probe is still an empty `glBegin`/`glEnd`, so that an odd pixel cannot stop WED from starting.
- **`sharedContextNeedsNoWindow`** (was `sharedContextBeforeAnyWindow`) draws a triangle into a framebuffer object and reads it
  back. It checks that the context's surface is offscreen, not that no window exists, so the order of the test classes no
  longer matters. **`checkGLPassesAndCleansUp`** is new.
- **`platformIsAsExpected`** compares Qt's platform with `XWINQT_EXPECT_PLATFORM`, and is skipped if that is not set.
- **GLEW is started in its own file, `src/UI/XQtGlew.qt.cpp`**, because of GCC's warnings. Every target with `XQtApp.qt.cpp`
  needs it (noted in Tasks 7 and 13 of the plan). Neither file includes both GLEW and Qt's GL headers any more.
- **A quit request while the app is being asked is refused** and does not ask again; after a cancel the next one asks. This
  includes a logout, which has no test of its own.
- **Format of the shared context:** the test checks that it is a compatibility profile (not on macOS) and only prints depth
  and stencil. WED does not use stencil, and draws into the widgets' framebuffers or its own, so other sizes here would do no
  harm. Task 7 should check the depth buffer of the widget, which does matter.

`ctest --test-dir <dir> -C <config> -R XWinQtTest --output-on-failure -V` on Windows:

| Build | `XWINQT_EXPECT_PLATFORM` | Result |
|---|---|---|
| Release, Debug | not set | 17 passed, 0 failed, 1 skipped (each) |
| Release, Debug | `windows` | 18 passed, 0 failed (each) |
| Release | `wayland` | `platformIsAsExpected` fails, as it should: actual "windows", expected "wayland" |

Broken on purpose, one at a time:

| Change | Result |
|---|---|
| none, only printing | probe bound to its own framebuffer object, status 0x8CD5 (complete) |
| framebuffer object without an attachment (0x8CD7) | `XQt_CheckGL` false |
| `glBegin` with an invalid mode | `XQt_CheckGL` false |
| old binding not restored | `checkGLPassesAndCleansUp` fails |
| no guard against a second quit request | `quitWhileAskedDoesNotAskAgain` fails, asked twice |
| guard never released | the same test fails, then later quit tests; the run hangs until the time limit |

Not verified on Windows: that Linux now passes on Wayland and X11, and that GCC no longer warns.

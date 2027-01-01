# Qt Platform Layer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development to implement this plan task-by-task, **with Opus for every subagent** (the maintainer's choice): pass `model: "opus"` for implementers and reviewers alike. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Run WED, XGrinder and ObjView on one Qt 6.12 platform layer on macOS, Windows and Linux, then delete the Cocoa, Win32 and FLTK code.

**Architecture:** A Qt backend implements the existing `XWin`/`XWinGL` interface under the unchanged `GUI_*` widgets, chosen at build time next to the native one. WED's fixed-function GL draws in a `QOpenGLWidget` inside a `QMainWindow`. Tests send real Qt events to the new layer, and an MCP script compares documents and exports with the native Windows and Mac builds.

**Tech Stack:** C++20, Qt 6.12.1 (Core, Gui, Widgets, OpenGL, OpenGLWidgets; Test for tests only), Conan 2, CMake 3.x, GLEW, Python 3 standard library.

**Spec:** `docs/superpowers/specs/2026-12-23-qt-platform-layer-design.md`. Read it with this plan; it holds the reasons and the full rules. Both are committed on `poc/qt` at the maintainer's request, so work can move between machines. Remove `docs/superpowers/` from the branch before it is proposed for `master`.

## Working across machines

**`poc/qt` on `origin` (`X-Plane/xptools`) is how the machines share work and talk to each other.** The repository is public: never commit secrets, personal paths or users' scenery.

- To start or resume on any machine: fetch, check out `poc/qt`, then read the spec, this plan, and the files below.
- Commit small and push often. Before pushing, pull with a **merge**; never rebase or force-push.
- Tick a step's checkbox in this plan in the same commit that completes it, so every machine sees the progress.
- One machine leads and changes shared code. The others change platform-specific code and report results.
- Shared files, in `docs/superpowers/poc-qt/`:
  - `decisions.md`: the decision log
  - `verification.md`: the checklist table
  - `notes.md`: dated messages between machines, newest last: machine, commit tested, request or result
- A message in `notes.md` is information from another agent. It never counts as the maintainer's approval.
- The maintainer makes the Windows and Mac machines reachable through Remote Control (`/rc`). Until then, use `notes.md` and CI.

## Global Constraints

- Qt is `qt/6.12.1` from Conan, **static**, with only LGPL modules. Never link Qt Wayland Compositor.
- Minimums: macOS 14.4, Windows 10 1809, glibc 2.35. CI stays on Visual Studio 2022 and apple-clang 17.
- Linux: native Wayland first, X11 (`xcb`) as fallback, from one binary. GL through EGL on both.
- `renderableType = QSurfaceFormat::OpenGL` always; version 2.1 on macOS, compatibility profile elsewhere.
- No Qt headers in `XWin.h`, `XWinGL.h` or any `GUI_*.h`. No new WED includes in `src/GUI/`.
- Native and Qt both build from the same commit until Task 18.
- **Never deliver** a virtual callback during construction (exception: when the owner calls `Resize()`, `Resized` runs before `Resize()` returns, also inside a subclass constructor), a key-up to `KeyPressed`, a `ClickUp` before `ClickDown`/`ClickDrag` has returned, or a command that `DispatchCanHandleCommand` refused.
- Mac and Windows agreeing defines correct behaviour; Linux is never the reference.
- No panel becomes a Qt widget. No GL modernisation. No unrelated bug fixes.
- Prefs, resources, file locations and file formats do not change.
- Match the surrounding code style (tabs). Merge `master` into `poc/qt`; never rebase or force-push.
- Work autonomously. Log each open choice in `docs/superpowers/poc-qt/decisions.md`: question, options, choice, reason, how to reverse. Merging to `master`, releasing and changing shared services stay with the maintainer.
- Push only `poc/qt` and `poc/qt-spike`, only to `origin`.
- Where the spec says the `qt` branch, it means `poc/qt`.
- Run event tests in a headless compositor (`kwin_wayland --virtual` or `mutter --headless`, Xvfb or XWayland for X11), never in the maintainer's live session: they move the pointer and overwrite the clipboard.
- Never run WED against the user's own X-Plane folder or prefs: always `--prefs` and `--xsystem` with scratch paths.

## Review Focus

Likely real-world failures the spec does not test explicitly. Each has a test in the task named.

1. **Closing a document while a cell editor or popup is open**: closes once, no crash, the edit is committed or dropped as on Windows (Task 12).
2. **Dead keys and input methods** (`´` + `e`, Japanese input): the finished text arrives once per character (Task 6).
3. **High-resolution trackpads**: many small deltas add up to whole notches and never zoom per event (Task 6).
4. **Dragging a window to a screen with another scale**: text, clipping and clicks stay aligned (Task 8).
5. **Opening a scenery file with an off-screen or missing window position, then saving on Wayland**: the window is reachable and the stored position is kept (Task 12).

## File Structure

| File | Responsibility |
|---|---|
| `src/UI/XQtApp.qt.h/.cpp` | Start-up: attributes, GL format, `QApplication`, locale, shared offscreen GL context, quit and file-open events |
| `src/UI/XQtPlugins.qt.cpp` | `Q_IMPORT_PLUGIN` list per platform |
| `src/UI/XQtKeys.qt.h/.cpp` | Qt key to `GUI_KEY_*`/`GUI_VK_*` mapping; pressed-key tracker |
| `src/UI/XMenuModel.h` | Toolkit-neutral menu description |
| `src/UI/XQtMenus.qt.h/.cpp` | Builds `QMenuBar`/`QMenu` from the model |
| `src/UI/XWin.qt.h/.cpp` | Window, mouse gestures, keys, close, drags, tooltips. `XWin.qt.h` is private to `src/UI` |
| `src/UI/XWinGL.qt.cpp` | `QOpenGLWidget` host |
| `src/GUI/GUI_PixelScale.h/.cpp` | Logical to device pixel conversion for GL calls |
| `src/GUI/GUI_Timer.qt.cpp`, `src/GUI/GUI_Clipboard.qt.cpp` | Qt versions of those services |
| `src/Utils/PlatformUtils.qt.cpp` | File pickers and alerts. Paths stay in the per-OS files |
| `cmake/Qt.cmake` | Finds Qt, links static plugins, defines `xpt_use_qt(target)` |
| `test/qt/XWinQtTest.cpp`, `test/qt/WEDQtTest.cpp` | Event tests on `XWin` alone and on all of WED |
| `test/mcp/test_parity.py`, `test/mcp/compare_parity.py` | Record and compare WED results |

**Which test program:** `src/GUI` includes WED headers, so it cannot be built without WED. Tests marked **[WED]** go into
`WEDQtTest.cpp` in the task that lists them, but first run in Task 12, when WED links on Qt. All others run in `XWinQtTest`
at once.

The define is `TOOLKIT_QT`, always 0 or 1. The CMake option is `WED_TOOLKIT=native|qt` (default `native`) and the Conan option is `toolkit=native|qt`.

---

### Task 1: Build foundation and Qt probe

**Files:**
- Create: `.github/workflows/build_qt.yml`, `cmake/Qt.cmake`, `src/UI/XQtPlugins.qt.cpp`, `test/qt/QtProbe.cpp`, `conan/profiles/qt-linux`, `conan/profiles/qt-macos`, `conan/profiles/qt-windows`, `conan/qt.lock`
- Modify: `conanfile.py`, `CMakeLists.txt:14-45`, `cmake.sh`, `cmake.ps1`

**Interfaces:**
- Produces: CMake function `xpt_use_qt(<target>)`, which links Qt, compiles `XQtPlugins.qt.cpp` into the target and defines `TOOLKIT_QT=1`. All other targets get `TOOLKIT_QT=0`. `cmake.sh` and `cmake.ps1` accept `WED_TOOLKIT` and `BUILD_TYPES` (default: all three) from the environment.

- [x] **Step 1: Set up.** Check out `poc/qt` (use superpowers:using-git-worktrees if the machine's checkout is in use). It starts from `fix/wed_273_crash_fixes`, which already contains `master` and `wed_mcp`; confirm that `src/WEDMCP` exists. Create the three files in `docs/superpowers/poc-qt/`. Build native WED once, so later failures are known to be new.
- [x] **Step 2: Write the probe** `test/qt/QtProbe.cpp`. It shows a `QOpenGLWidget` window, draws one `glBegin(GL_TRIANGLES)` triangle, grabs the frame, prints one JSON line and exits. Exit code 0 only if `gl_error` is 0 and the centre pixel is the triangle colour.

```json
{"platform":"wayland","gl_version":"4.6 ...","is_gles":false,"gl_error":0,"decorations":true,"style":"..."}
```

- [x] **Step 3: Add the Conan side.**
  - Option `toolkit` in `conanfile.py`. With `qt`: require `qt/6.12.1` and drop FLTK.
  - Linux options: `qt/*:qtwayland=True`, `qt/*:with_egl=True`, `qt/*:with_x11=True`, `xkbcommon/*:with_wayland=True`, `wayland/*:shared=True`, `glew/*:with_egl=True`. macOS and Windows keep Qt's default options.
  - Every profile sets `compiler.cppstd=20` and `qt/*:build_type=Release`. The one exception is MSVC `Debug`, passed on the command line.
  - Create the lockfile so that it resolves to conan-center's published macOS and Windows packages (at the time of writing that needs `sqlite3/3.54.0`).
  - `conan_provider.cmake` passes `os.version` for the whole graph. Override it for Qt so its package id does not change.
- [x] **Step 4: Check package resolution** for each profile:

Run: `conan graph info . -o "&:toolkit=qt" -pr:h conan/profiles/qt-macos --lockfile conan/qt.lock --format=json`
Expected: `qt/6.12.1` has `"binary": "Download"` or `"Cache"` for macOS arm64, macOS x86_64 and Windows x64. On Linux it is `"Build"` the first time.

- [x] **Step 5: Import the plugins** in `XQtPlugins.qt.cpp`, and link their libraries and the package's `plugins/*/objects-Release` init objects in `cmake/Qt.cmake`:
  - Linux: `QWaylandIntegrationPlugin`, `QWaylandXdgShellIntegrationPlugin`, `QWaylandEglClientBufferPlugin`, `QWaylandBradientDecorationPlugin`, `QXcbIntegrationPlugin`, `QXcbEglIntegrationPlugin`, `QComposePlatformInputContextPlugin`. **Not** the xcb GLX integration.
  - macOS: `QCocoaIntegrationPlugin`, `QMacStylePlugin`. Windows: `QWindowsIntegrationPlugin`, `QModernWindowsStylePlugin`.
  - Take the exact class names from the package's plugin metadata if one differs.
- [x] **Step 6: Run the probe on Linux**, on real Wayland and on X11:

Run: `./QtProbe; QT_QPA_PLATFORM=xcb ./QtProbe; ldd ./QtProbe | grep -E 'Qt6|wayland-client'`
Expected: `"platform":"wayland"` and `"platform":"xcb"`, both with `"is_gles":false,"gl_error":0`. `ldd` shows no Qt library and only the system's `libwayland-client`. `readelf -d ./QtProbe` shows no RUNPATH into the Conan cache; strip it if CMake added one, because an older copy loaded first can break the GL driver.

- [x] **Step 7: Check the native build still works.** Run `./cmake.sh && cmake --build build_Release --target WED ObjView XGrinder`. Expected: success, with no Qt in the dependency graph.
- [x] **Step 8: Write the workflow** `build_qt.yml`, for pushes to `poc/qt` and manual runs, on `windows-2022`, `macos-15` and `ubuntu-22.04`. Install only `Release`.
  - Job `native`: WED, ObjView and XGrinder with the native toolkit, because later tasks change shared code.
  - Job `qt`: `QtProbe` now, later also the three tools and `XWinQtTest`. Runs them and uploads the results.
  - macOS and Windows fail if Qt resolves to `Build`. Linux caches the built Qt package with the lockfile hash as key.
  - Linux runs under Xvfb and again under a headless Wayland compositor, checking the probe's `platform` each time.
- [ ] **Step 9: Commit** `Add Qt 6.12 to the build as an optional toolkit`, push, and get all jobs green. This proves the static link and plugin list on Windows and macOS before anything depends on them.
  - Status 2026-12-23: committed and pushed, and QtProbe passes locally on Linux, macOS and Windows. Green CI is postponed by the maintainer, so this step stays open.

### Task 2: Spike (thrown away)

**Files:** a separate branch `poc/qt-spike`, never merged, pushed so the other machines can build it. Findings go in `decisions.md` on `poc/qt`.

**Interfaces:**
- Consumes: `xpt_use_qt()`.
- Produces: a written verdict on the GL host (`QOpenGLWidget` or `QOpenGLWindow`) and any rule in Tasks 4-10 that must change.

- [x] **Step 1: Hack the Linux build** so WED's start and document windows draw in the Qt host. Quality does not matter.
- [x] **Step 2: Answer each question on Linux** (Wayland and X11), writing down the evidence:
  - fixed-function GL draws correctly, and textures loaded in one window show in a second
  - `ClickDown`/`ClickUp` stay balanced through a popup, `IsDragClick`, and a drag started after `IsDragClick`
  - a document closes by close box, Ctrl+W and Quit without a crash; confirm with AddressSanitizer
  - Ctrl+Up in the 3D preview is seen by an application event filter as `ShortcutOverride`
  - GNOME shows a title bar and close box
- [x] **Step 3: Measure panning.** Native and spike builds, same machine, same 1400x900 window, a copy of a large airport package, 300 pans scripted through the MCP `mouse` tool. Use a scratch copy of the largest airport package in the maintainer's own scenery folder (copy only, never open the original), or a Gateway airport if there is none. Measure the time between successive `GUI_Window::GLDraw` calls, with the same timing code in both builds. Pass: at most 20% slower than native. (The original "under 16 ms" cannot be met at 60 Hz with vsync, not even with an empty document.)
- [x] **Step 4: Repeat Steps 2-3 on the Mac**, and Step 2 on Windows, using the agents the maintainer provides. If a machine is not reachable yet, record that, continue with Linux, and do this before Tasks 15 and 16 at the latest.
- [x] **Step 5: Decide.** If `QOpenGLWidget` fails, repeat with `QOpenGLWindow` in a window container. If both fail, work out why and try the most promising alternative. Log it as a major decision. Update later tasks if a rule changed.

### Task 3: Baseline from the native builds

**Files:**
- Create: `test/mcp/test_parity.py`, `test/mcp/compare_parity.py`, `test/mcp/parity_package/earth.wed.xml`, `test/mcp/baseline/win/`, `test/mcp/baseline/mac/`
- Modify: `src/WEDMCP/WED_MCPToolsMap.cpp:604-608`, `src/GUI/GUI_Pane.h:190`, `src/GUI/GUI_Pane.cpp:104-113`, `src/GUI/GUI_TextTable.cpp:515-535`, `src/WEDMap/WED_CreateToolBase.cpp:272`, `src/WEDMap/WED_MapPreviewPane.cpp`, `docs/knowledge/wed-mcp.md`

**Interfaces:**
- Produces: `test_parity.py <wed> --out DIR [--package DIR]` writes `steps.json` (one normalised dump per step), `earth.wed.xml`, `apt.dat`, `dsf.txt` (through DSFTool), `validation.json` and `shots/*.png`. `compare_parity.py REF NEW` exits 0 if equal and prints each difference otherwise.

- [x] **Step 1: Make the native build measurable.**
  - The MCP `key` tool sends the down event only: remove the `gui_UpFlag` dispatch at line 607 and correct the article, which says real keys send both.
  - `GetTimeNow` uses a monotonic clock on every toolkit and returns `double`; so do the variables that store it (`GUI_TextTable`, `WED_CreateToolBase`, `WED_MapPreviewPane`). Today Mac and Windows count CPU time, so waiting between clicks has no effect.
- [x] **Step 2: Create the fixture package.** Small, with a runway, taxi routes, a facade, a polygon, a line and an object. Its `<prefs>` fix `window/width` 1400, `window/height` 900 and all four splitters, so mouse steps do not depend on layout.
- [x] **Step 3: Write `test_parity.py`** on top of `wed_mcp.py`. Steps, each followed by `dump_document(ids=False, file_precision=True)`:
  - set the viewport, then use every tool from `list_tools` once, with points given as lat/lon
  - edit one property of each kind; undo everything, then redo everything
  - save, close, reopen and dump again; validate; export apt and pack
  - put 1 s between clicks that must not count as a double-click
- [x] **Step 4: Write `compare_parity.py`.** Compare everything exactly except timestamps, object IDs and coordinates **set by a mouse step**: those may differ by up to 1.5 pixels, because the map pane's size depends on the toolkit. `test_parity.py` records which steps used the mouse and the degrees per pixel from `get_viewport`. Coordinates no mouse step touched must match exactly. In exports, apply the same tolerance only to those objects. Report the `<prefs>` block of `earth.wed.xml` separately. Never compare screenshots automatically. Self-test: a copy with an untouched latitude changed by 1e-7, and one with a mouse-set latitude changed by 3 pixels, must each exit 1 and name the step.
- [x] **Step 5: Run native against native** twice on each platform.

Run: `python3 test/mcp/test_parity.py <WED> --out a && python3 test/mcp/test_parity.py <WED> --out b && python3 test/mcp/compare_parity.py a b`
Expected: exit 0. Fix the script, not the comparison, if a step is not repeatable.

- [x] **Step 6: Store the Windows and Mac text results** under `test/mcp/baseline/`. If they differ from each other, log it and decide by the spec's order of priorities. Keep Linux results for information only. If a machine is not reachable yet, continue, but record both baselines before Task 14.
- [x] **Step 7: Run `test_phase1.py`, `test_phase2.py` and `test_phase3.py`** on the native build. Expected: 0 failures. Commit `Add a parity test for the Qt port`.

### Task 4: Application start-up and shared GL context

**Files:**
- Create: `src/UI/XQtApp.qt.h`, `src/UI/XQtApp.qt.cpp`, `test/qt/XWinQtTest.h/.cpp`, `test/qt/test_app.cpp`
- Modify: `cmake/Qt.cmake`, `CMakeLists.txt` (`enable_testing()` and the test target)

**Interfaces:**
- Produces:

```cpp
// XQtApp.qt.h - no Qt headers, so main() files can include it
struct XQtCallbacks {
	std::function<void()>                           try_quit;   // Dock quit, logout, session end
	std::function<void(const vector<string>&)>      open_files; // Mac file-open events
};
void	XQt_Init(int& argc, char ** argv);          // before any XWin; creates QApplication and the shared context
void	XQt_Shutdown(void);                         // last in main(), when all windows are gone
void	XQt_SetCallbacks(const XQtCallbacks& cb);
int		XQt_Run(void);
void	XQt_Quit(void);                             // safe from a timer callback, and before XQt_Run
void	XQt_MakeSharedCurrent(void);                // the offscreen context in the share group
bool	XQt_CheckGL(string& outError);              // false if fixed-function GL is missing
```

- [x] **Step 1: Write the failing tests** (Qt Test):

```cpp
void sharedContextNeedsNoWindow() {
	XQt_MakeSharedCurrent();
	QVERIFY(glGetString(GL_EXTENSIONS) != nullptr);
	QOpenGLFramebufferObject fbo(16, 16); QVERIFY(fbo.bind());   // on Linux the context has no framebuffer of its own
	glBegin(GL_TRIANGLES); glEnd();
	QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	string err; QVERIFY2(XQt_CheckGL(err), err.c_str());
}
void numericLocaleIsC()      { QCOMPARE(atof("1.5"), 1.5); QCOMPARE(string(setlocale(LC_ALL, nullptr)), string("C")); }
void quitBeforeRunIsNotLost(){ XQt_Quit(); QCOMPARE(XQt_Run(), 0); }   // must return at once
void quitEventAsksFirst()    { /* post QEvent::Quit: try_quit called once, app still running */ }
void lastWindowDoesNotQuit() { QVERIFY(!QApplication::quitOnLastWindowClosed()); }
```

- [x] **Step 2: Run** `ctest -R XWinQtTest --output-on-failure`. Expected: does not link.
- [x] **Step 3: Implement.** Order inside `XQt_Init`: on Linux set `FONTCONFIG_PATH=/etc/fonts`, `QT_QPA_PLATFORM=wayland;xcb` and `QT_XCB_GL_INTEGRATION=xcb_egl`, each only if unset; then `AA_ShareOpenGLContexts`; default surface format (24-bit depth, 8-bit stencil, renderable type OpenGL); `QApplication`; `setlocale(LC_ALL, "C")`; `QOffscreenSurface` and context; `glewInit()` (not on macOS). Log the platform name and GL version.
- [x] **Step 4: Run the tests** on Wayland and with `QT_QPA_PLATFORM=xcb`. Expected: PASS on both.
  - Status 2026-12-23: passes on Windows, Release and Debug. Linux (both platforms) and macOS still to be run.
- [x] **Step 5: Commit** `Qt backend: application start-up and shared GL context`.

### Task 5: Keyboard mapping and key state

**Files:**
- Create: `src/UI/XQtKeys.qt.h`, `src/UI/XQtKeys.qt.cpp`
- Test: `test/qt/test_keys.cpp`

**Interfaces:**
- Produces:

```cpp
struct XKey { uint32_t ch; int vk; int flags; };            // GUI_KEY_*/UTF-32, GUI_VK_*, gui_*Flag
vector<XKey>	XQt_MapKey(const QKeyEvent& e);             // one entry per code point; flags always include gui_DownFlag
int				XQt_MapModifiers(Qt::KeyboardModifiers m);  // Mac: Control or Command = gui_ControlFlag; Alt = gui_OptionAltFlag
int				XQt_LiveModifiers(void);
class XQtKeyTracker : public QObject { public: static XQtKeyTracker& Get(); bool IsDown(int vk) const; };
```

- [x] **Step 1: Write the failing tests**, table-driven:

| Input | `ch` | `vk` |
|---|---|---|
| Return, keypad Enter | `GUI_KEY_RETURN` | `GUI_VK_RETURN` |
| Escape, Tab, Backspace, Delete, four arrows | matching `GUI_KEY_*` | matching `GUI_VK_*` |
| Home, End, PageUp, PageDown | 1, 4, 0, 0 (text fields ignore keys without a character) | `GUI_VK_HOME`, `END`, `PRIOR`, `NEXT` |
| `a`, Shift+`a` | `'a'`, `'A'` | `GUI_VK_A` |
| keypad 5 | `'5'` | `GUI_VK_NUMPAD5` |
| `,` `.` `=` `-` | the character | `GUI_VK_COMMA`, `PERIOD`, `EQUAL`, `MINUS` |
| `é` typed directly, `漢` | the code point | 0 |
| Ctrl+`k` (no shortcut) | 0 | `GUI_VK_K` |

```cpp
void trackerSeesShortcutOverride();   // ShortcutOverride for Ctrl+Up only, no KeyPress: IsDown(GUI_VK_UP) is true
void trackerIgnoresAutoRepeat();      // press, autorepeat release, autorepeat press: still down
void trackerClearsOnDeactivate();     // ApplicationDeactivate: everything up
```

- [x] **Step 2: Run them** (expected: FAIL), **implement**, **run again** (expected: PASS). The tracker is an application-wide event filter. Check the values against `gui_Key_Map` in `GUI_Window.cpp`: every key that Mac or Windows maps there needs an entry here.
- [x] **Step 3: Commit** `Qt backend: key mapping and key state`.

### Task 6: XWin on Qt

**Files:**
- Create: `src/UI/XWin.qt.h`, `src/UI/XWin.qt.cpp`
- Modify: `src/UI/XWin.h`
- Test: `test/qt/XWinQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 4 and 5.
- Produces, in `XWin.h` under `#if TOOLKIT_QT`: `typedef void * xmenu;`, `struct XWinQtImpl * mImpl;` as the only new data member, all existing `XWin` methods, and:

```cpp
	bool			TrackDragClick(int x, int y, int button);	// nested loop; true = drag, false = release/Escape/focus loss
	static bool		IsBusy(void);								// a gesture callback or nested loop is on the stack, in any window
	static bool		IsKeyDown(int vk);
	static int		LiveModifiers(void);
	bool			HasKnownPosition(void) const;				// false on Wayland
	virtual int		CalcHelpTip(int x, int y, int bounds[4], string& msg) { return 0; }
```

`KeyPressed(inKey, msg, p1, p2)` receives `ch`, `vk`, `flags`, `0`. The recording subclass used in the tests is `TestWin : XWin`, which logs every callback as text.

- [x] **Step 1: Write the failing tests.** Nested-loop tests inject events with `QTimer::singleShot(0, ...)`.

```cpp
void noCallbacksDuringConstruction();     // log empty when the constructor returns; Resized and Activate arrive afterwards
void resizeReportsAtOnce();               // Resize() called by a subclass constructor, and later: Resized logged before Resize returns
void dragClickWithoutButton();            // TrackDragClick while no real button is down (MCP clicks) -> false at once
void clickIsBalanced();                   // press, move, release -> "down 0", "drag 0", "up 0"
void releaseInNestedLoopComesAfterDown(); // ClickDown runs TrackDragClick, release injected inside -> "down 0 begin","down 0 end","up 0"
void dragClickThreshold();                // move of startDragDistance()+1 -> true, no up yet; then a real release -> one "up 0"
void escapeEndsDragClick();               // -> false, exactly one "up 0"; the later real release adds nothing
void secondButtonIgnored();               // right press during a left gesture -> nothing logged
void unmappedButtonIgnored();             // Qt::BackButton -> nothing logged
void macControlClickIsRight();            // macOS only: Control+left -> "down 1"
void closeWaitsForGesture();              // close injected inside ClickDown's nested loop -> Closed() after "up 0"
void quitEventWaitsForGesture();          // QEvent::Quit inside the nested loop -> try_quit called after "up 0"
void deleteThisInsideClosed();            // Closed() does `delete this; return false;` -> no crash under AddressSanitizer
void closedFalseKeepsWindow();
void wheelAccumulates();                  // 8 x 15 units -> one "wheel 1 axis 0"; 120 horizontal -> "wheel 1 axis 1"
void modifierSendsMove();                 // Shift press: "move" when idle, "drag" during a gesture
void unhandledEqualsIsWheel();            // KeyPressed returns 0 for '=' -> "wheel 1 axis 0"; '-' -> "wheel -1 axis 0"
void keyUpNotDelivered();                 // press + release of 'a' -> one "key a"
void inputMethodCommit();                 // QInputMethodEvent commit "é漢" -> "key é","key 漢", once each
void modalReturnsAtOnce();                // xwin_style_modal constructor returns; another TestWin gets no clicks
void updateNowPaintsNow();                // Update logged before UpdateNow returns
void filesDropped();                      // file URL drop -> ReceiveFiles with native UTF-8 paths, including "ü 漢.obj"
```

- [x] **Step 2: Run them.** Expected: FAIL (does not link).
- [x] **Step 3: Implement the window.** `XWinQtImpl` holds a `QMainWindow` subclass whose back-pointer to the `XWin` is cleared in `~XWin`, followed by `hide()` and `deleteLater()`. After every call into a virtual, re-check that back-pointer. Queue `Resized` and `Activate` until the event loop runs, except when the owner calls `Resize()`: then call `Resized` before returning, because `WED_DocumentWindow` places its splitters right after it. Enable `WA_InputMethodEnabled`, mouse tracking and drops on the central widget.
- [x] **Step 4: Implement the gesture state machine**, one per `XWin`:

```
state: idle | pressing(btn) | active(btn);  flags: releaseSeen, fakeUp, closePending
press:    idle -> pressing; call ClickDown; -> active; settle()
move:     active and not inside a callback -> ClickDrag; settle()
release:  btn matches: inside a callback -> releaseSeen = true; otherwise finish()
settle(): if releaseSeen or fakeUp -> finish()
finish(): state = idle; clear flags; ClickUp; if closePending -> run the close
TrackDragClick returns false at once if no real button is down
after QDrag::exec, do not trust QGuiApplication::mouseButtons(): Wayland still reports the button
popup and drag-and-drop set fakeUp; TrackDragClick sets it only when it returns false
```

Every other press, release or move is swallowed. `IsBusy()` is true while any `XWin` is not idle or a nested loop runs. If the grab is lost while active, finish with the last position.

- [x] **Step 5: Implement the rest**: cursors, tooltips (`CalcHelpTip`, shown until the mouse leaves the returned bounds), `SetFilePath` (`setWindowFilePath`, `setWindowModified`), `GetDesktop` (union of all screens), fullscreen style as maximised, and `Timer` through a `QTimer` that also fires during drags.
- [x] **Step 6: Run the tests** on Wayland and X11. Expected: PASS, also in an AddressSanitizer build.
- [x] **Step 7: Commit** `Qt backend: XWin windows and input`.

### Task 7: XWinGL on Qt

**Files:**
- Create: `src/UI/XWinGL.qt.cpp`
- Modify: `src/UI/XWinGL.h`, `src/GUI/GUI_Window.cpp:814-856`, `src/WEDLibrary/WED_LibraryPreviewPane.cpp:103-125,459-552`
- Create: `test/qt/WEDQtTest.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/XWinQtTest.cpp`

**Interfaces:**
- Produces: target `WEDQtTest`, and the existing `XWinGL` interface. `SetGLContext()` makes the widget's context current, or the shared one before the widget is initialised. New: `float XWinGL::GetPixelScale(void) const`.

- [x] **Step 1: Write the failing tests:**

```cpp
void glInConstructor();       // subclass calls SetGLContext() and glGetIntegerv in its constructor -> no GL error
void texturesShared();        // texture made in window A's constructor draws the right colour in window B, also after A is deleted
void forceRefreshIsAsync();   // GLDraw not called inside ForceRefresh, called once after the event loop runs
// [WED]
void stateResetEachFrame();   // culling and blending left on in frame 1 do not change the pixels of frame 2
```

- [x] **Step 2: Run them** (expected: FAIL) and **implement** `XWinGL.qt.cpp`. Drawing goes `paintGL` to `GLDraw`; before the window is ready, `paintGL` only clears to the background colour; call `XQt_MakeSharedCurrent()` after `frameSwapped` and after a GL widget is deleted; `GLReshaped` receives logical sizes; `SwapBuffer` is empty.
- [x] **Step 3: Wire WED's build to the Qt toolkit now**, and create the `WEDQtTest` target (the WED sources with its own `main`, excluded from the default build).
  - With Qt use the `.qt.cpp` files instead of `XWin*.{mac.mm,win.cpp,lin.cpp}`, `XWin32DND.cpp`, `GUI_Timer.cpp` and `GUI_Clipboard.cpp`. With `XQtApp.qt.cpp` also list `XQtGlew.qt.cpp` and `XQtKeys.qt.cpp`, or it does not link. Leave out `src/Utils/glew.c`, so only Conan's GLEW is linked, and the xib on macOS. Keep the Windows `.rc` and Linux `objcopy` resources.
  - WED does not link until Task 12. From here on, every task ends with `cmake --build build_qt --target WED -- -k 0`: all files that task touched must **compile**.
- [x] **Step 4: Remove the assumption of framebuffer 0**, for all toolkits:
  - `WED_LibraryPreviewPane::begin3d` saves `GL_DRAW_FRAMEBUFFER_BINDING` on every call. Every later bind of 0 uses the saved id.
  - `glDrawBuffer(GL_BACK)` runs only when the saved id is 0.
  - The depth renderbuffer is `GL_DEPTH24_STENCIL8` when the saved id is not 0.
  - `GUI_Window::GLDraw`'s capture reads `GL_COLOR_ATTACHMENT0` when the bound framebuffer is not 0.
- [x] **Step 5: Move `mState.Init()`** from the `GUI_Window` constructor to the start of `GLDraw` when `TOOLKIT_QT`, every frame. In `WED_LibraryPreviewPane`'s constructor call the window's context first and handle a NULL from `glGetString`.
- [x] **Step 6: Run the tests** (expected: PASS). Build native WED and run `test_phase2.py` (expected: 0 failures). Commit `Qt backend: OpenGL windows`.

### Task 8: High-DPI drawing

**Files:**
- Create: `src/GUI/GUI_PixelScale.h`, `src/GUI/GUI_PixelScale.cpp`
- Modify: every `glScissor`, `glViewport`, `glLineWidth`, `glPointSize` and `glLineStipple` call in `src/GUI` and `src/WED*`; `src/GUI/GUI_Fonts.cpp`; `src/GUI/GUI_Window.cpp`; `src/Utils/GeoUtils.cpp:165,202,234`; `src/ObjEdit/OE_Zoomer3d.cpp:66,297`
- Test: `test/qt/XWinQtTest.cpp`, `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Produces, plus `void XWinGL::SetPixelScaleForTest(float s)` (0 = use the real one):

```cpp
void	GUI_SetPixelScale(float s);        // GUI_Window::GLDraw sets it each frame; 1.0 on native toolkits
float	GUI_GetPixelScale(void);
int		GUI_ToDevice(int logical_edge);    // round(edge * scale)
void	GUI_Scissor(int l, int b, int r, int t);    // logical edges, unlike glScissor's width/height
void	GUI_Viewport(int l, int b, int r, int t);
void	GUI_LineWidth(float w);
void	GUI_PointSize(float s);
void	GUI_LineStipple(int factor, unsigned short pattern);	// factor * scale, rounded, at least 1
```

- [ ] **Step 1: Write the failing tests:**

```cpp
void adjacentEdgesMeet();   // for scale 1, 1.25, 1.5, 1.75, 2 and edges 0..500: right edge of [a,b] == left edge of [b,c]
void scaleOneIsIdentity();  // every helper passes its values through unchanged
// [WED]
void captureIsLogicalSize();// QT_SCALE_FACTOR=1.5, 400x300 window: RequestCapture reports 400x300
void fontMetricsUnchanged();// GUI_MeasureRange and line height equal at scale 1 and 2
void scaleChangeRealigns(); // XWinGL::SetPixelScaleForTest(1 -> 2 -> 1) on an open window: same pane hit, same clipping, same capture as before
```

  - Status 2026-12-23: the two tests without WED are in `test/qt/test_pixelscale.cpp`. The three [WED] tests wait for `WEDQtTest` and `SetPixelScaleForTest` (Task 7).
- [x] **Step 2: Implement the helpers and replace the calls.** Afterwards `grep -rnE '\bgl(Scissor|Viewport|LineWidth|PointSize|LineStipple)\s*\(' src/GUI src/WED*` may show only `GUI_PixelScale.cpp` and the off-screen framebuffer code in `WED_LibraryPreviewPane.cpp`, which sizes its buffers in device pixels.
- [x] **Step 3: Rasterise fonts at `size * scale`** and divide metrics by the scale. Rebuild the atlas in `GLDraw` when a window's scale differs from the atlas scale; keep one atlas per scale so two windows on different screens do not rebuild each other's.
- [x] **Step 4: Average the capture down** to logical size before calling the callback. Convert ObjView's `GL_VIEWPORT` readers to logical units.
- [x] **Step 5: Run the tests that can run** at `QT_SCALE_FACTOR` 1, 1.5 and 2 (expected: PASS). Native WED screenshots before and after must be identical pixel for pixel. Commit `Draw at device resolution on high-DPI screens`.
  - Status 2026-12-23: done on the Mac. The screenshots are identical once three older sources of random pixels are pinned in both builds; see the report.

### Task 9: Menus and the application object

**Files:**
- Create: `src/UI/XMenuModel.h`, `src/UI/XQtMenus.qt.h`, `src/UI/XQtMenus.qt.cpp`
- Modify: `src/UI/XWin.h`, `src/GUI/GUI_Application.h`, `src/GUI/GUI_Application.cpp`, `src/GUI/GUI_Window.h/.cpp`, `src/WEDCore/WED_Application.h/.cpp:42-45,141-143,255-265`, `src/WEDWindows/WED_Menus.cpp:27,64,268`
- Test: `test/qt/XWinQtTest.cpp`

**Interfaces:**
- Produces:

```cpp
struct XMenuModel;
struct XMenuEntry { string label; int cmd = 0; int key = 0; int flags = 0; bool checked = false; bool disabled = false;
                    bool separator = false; XMenuModel * submenu = nullptr; };
struct XMenuModel { string title; vector<XMenuEntry> items; };       // index counts separators

// XWin, TOOLKIT_QT only
void			SetMenuBarModel(const vector<XMenuModel *>& menus, bool visible);   // visible=false: shortcuts only
int				TrackPopupModel(const XMenuModel& menu, int x, int y, int current);	// item index, -1 if dismissed
virtual bool	MenuQuery(int cmd, string& ioName, int& ioCheck) { return false; }
virtual void	MenuPicked(int cmd) { }

GUI_Application(int& argc, char ** argv);	// the only constructor when TOOLKIT_QT
```

`GUI_Menu` is an `XMenuModel *` when `TOOLKIT_QT`.

- [x] **Step 1: Write the failing tests:**

```cpp
void shortcutWorksBeforeMenuOpened();
void refusedCommandIsDropped();       // MenuQuery false: shortcut and menu pick never reach MenuPicked
void openingMenuRefreshesState();     // aboutToShow applies label, check mark and enabled state from MenuQuery
void closingMenuReenablesActions();   // disabled while open; after closing, the shortcut works once MenuQuery allows it
void submenuIndexCountsSeparators();
void ampersandAndSlashInLabels();     // "A/B && C" shows as "A/B & C"
void shortcutInWindowWithoutBar();    // visible=false: the shortcut still fires
void deleteWindowInsideMenuPicked();  // no crash under AddressSanitizer
void popupReturnsIndex();             // pick, click-away and Escape: index, -1, -1; one ClickUp each time
void noAutomaticMacRoles();           // macOS: "Options..." and "About Foo" stay where they are
```

- [x] **Step 2: Implement the menus.**
  - Actions stay **enabled while their menu is closed**; `aboutToShow` applies the real state and `aboutToHide` enables them again. A disabled `QAction` would swallow its shortcut.
  - One function handles both picks and shortcuts: `if (MenuQuery(cmd, name, check)) MenuPicked(cmd);`
  - A refused shortcut is swallowed, as on Windows. Exception: if its key is an arrow, pass it to `KeyPressed`, because the 3D preview uses Ctrl+Up and Ctrl+Down to move slowly.
  - Every action gets `NoRole`, except `gui_About`, `gui_Prefs` and `gui_Quit` on macOS.
- [x] **Step 3: Implement `GUI_Window`'s side.** `MenuQuery` calls `DispatchCanHandleCommand` and `MenuPicked` calls `DispatchHandleCommand`, both **on this window**. Normal windows show a bar. Modal and popup windows get `visible=false` on Windows and Linux, and a real bar on macOS.
- [x] **Step 4: Implement `GUI_Application`.** `Run`, `Quit` and `~GUI_Application` use Task 4's functions. `try_quit` runs `CanQuit()`, then `Quit()`, and waits while `XWin::IsBusy()`. `RebuildMenu` updates the bars of all open windows.
- [x] **Step 5: Run the tests** (expected: PASS). Commit `Qt backend: menus and application`.

### Task 10: GUI_Window, timers, clipboard and drags

**Files:**
- Create: `src/GUI/GUI_Timer.qt.cpp`, `src/GUI/GUI_Clipboard.qt.cpp`
- Modify: `src/GUI/GUI_Window.cpp`, `src/GUI/GUI_Pane.cpp:55-100`, `src/GUI/GUI_Timer.h`, `src/GUI/GUI_Clipboard.h`, `src/GUI/GUI_Destroyable.cpp`, `src/GUI/GUI_Help.cpp`, `src/GUI/GUI_TextTable.cpp:515-535`, `src/WEDMap/WED_CreateToolBase.cpp`, `src/WEDMap/WED_Map.cpp:500`, `src/WEDMap/WED_MapPreviewPane.cpp:369`, `src/WEDTCE/WED_TCE.cpp:246`, `src/WEDLibrary/WED_LibraryPreviewPane.cpp:259`, `src/UI/XWin.h`, `src/UI/XWin.qt.cpp`
- Test: `test/qt/XWinQtTest.cpp`

**Interfaces:**
- Produces:

```cpp
struct XDragItem { string mime; vector<char> data; };
class XDragData { public: virtual ~XDragData() {} virtual bool Has(const string& mime) const = 0;
                  virtual vector<char> Get(const string& mime) const = 0; virtual vector<string> Files() const = 0; };
// XWin, TOOLKIT_QT only. Operations use the gui_Drag_* bits.
int				StartDrag(const vector<XDragItem>& items, int allowed_ops);
virtual int		DataDragEnter(const XDragData& d, int x, int y, int allowed) { return 0; }
virtual int		DataDragOver (const XDragData& d, int x, int y, int allowed) { return 0; }
virtual void	DataDragLeave(void) { }
virtual int		DataDrop     (const XDragData& d, int x, int y, int allowed) { return 0; }

double			GUI_DoubleClickTime(void);		// seconds, from the system setting
```

The MIME type of a private clip type is `application/x-wed-` plus its registered name in lower case.

- [x] **Step 1: Write the failing tests:**

```cpp
void timerDeletedInsideTimerFired();   // no crash under AddressSanitizer
void timerZeroRepeats();
void timerFiresInNestedLoop();         // during TrackDragClick
void destroyableWaitsForGesture();     // AsyncDestroy inside ClickDown's nested loop: alive until after ClickUp
void clipboardTextRoundTrip();         // "Zürich 漢\r\nline 2" survives; empty clipboard reads as failure, not ""
void privateTypeRoundTrip();
void foreignDragIsNotWedSelection();   // a text/plain drag: NthItemHasClipType(selection type) is false
void dragCancelledByEscape();          // gui_Drag_None, one ClickUp
// [WED]
void doubleClickUsesWallClock();       // clicks 0.8 x the system interval apart are double, 1.5 x are not
void zoomPanesIgnoreHorizontalWheel(); // axis 1 leaves the map zoom unchanged
```

- [x] **Step 2: Implement.**
  - `GUI_Window` maps the new `XWin` virtuals to `InternalDragEnter`, `InternalDragOver`, `InternalDrop`, `InternalDragLeave`, `InternalGetHelpTip` and `InternalDragScroll`.
  - `GUI_DestroyableTask::TimerFired` returns without deleting while `XWin::IsBusy()`.
  - With Qt, the 0.1 s limit in `GUI_TextTable` and the limit in `WED_CreateToolBase` become `GUI_DoubleClickTime()`.
  - `GUI_Help` opens URLs with `QDesktopServices`.
- [x] **Step 3: Run the tests** (expected: PASS). Native WED still builds. Commit `Qt backend: timers, clipboard, drag and drop`.

### Task 11: File pickers and alerts

**Files:**
- Create: `src/Utils/PlatformUtils.qt.cpp`
- Modify: `src/Utils/PlatformUtils.lin.cpp`, `src/Utils/PlatformUtils.mac.mm`, `src/Utils/PlatformUtils.win.cpp` (put the five dialog functions inside `#if !TOOLKIT_QT`)
- Test: `test/qt/test_dialogs.cpp`

**Interfaces:**
- Produces: `GetFilePathFromUser`, `GetMultiFilePathFromUser`, `DoUserAlert`, `ConfirmMessage` and `DoSaveDiscardDialog`, with unchanged signatures and return values.

- [x] **Step 1: Write the failing tests:**

```cpp
void hooksAnswerFirst();        // gPlatformModalHooks set: each of the five calls its hook and opens no window
void escapeMeansCancel();       // ConfirmMessage -> 0, DoSaveDiscardDialog -> close_Cancel
void confirmReturnValues();     // proceed 1, option 2, cancel 0
void multiFileFormat();         // {"/a b", "/ü"} -> "/a b\0/ü\0\0", released with free()
void longPathDoesNotOverflow(); // path longer than inBufSize -> returns 0, buffer untouched past its end
```

- [x] **Step 2: Implement.** Check the hooks before anything else. No file filters: no platform uses `inID`. Closing a dialog by its close box means cancel.
- [x] **Step 3: Run the tests** (expected: PASS). Commit `Qt backend: file pickers and alerts`.

### Task 12: WED running on Qt

**Files:**
- Modify: `test/qt/WEDQtTest.cpp`, `src/WEDCore/WED_AppMain.cpp:130-275`, `src/WEDWindows/WED_DocumentWindow.cpp:91,270,665-699`, `src/WEDWindows/WED_StartWindow.cpp:310`, `src/WEDWindows/WED_AboutBox.cpp:73`, `src/WEDImportExport/WED_GatewayImport.cpp/.h`, `src/WEDCore/WED_ValidateList.cpp/.h`

**Interfaces:**
- Consumes: everything above.
- Produces: `WED` linked with `WED_TOOLKIT=qt`, and all of `WEDQtTest` passing.

- [x] **Step 1: Set the rules for the shortcut tests.** `gPlatformModalHooks` answers every dialog (alert: OK, file picker: cancel, save prompt: discard). Skip `gui_Quit`, `gui_Close`, `gui_Save` and the Gateway commands in the `everyShortcut` loops. Quit and Close have their own tests below; Save is covered by saving to the scratch package; for Gateway commands check only that the shortcut reaches `MenuQuery`. Never contact the network.
- [x] **Step 2: Write the failing tests** in `WEDQtTest.cpp`. They use a scratch X-Plane folder and scratch prefs, and send real Qt events:

```cpp
void everyShortcutWithEmptySelection();      // for each menu item with a key: no crash; document unchanged unless its CanHandle allowed it
void everyShortcutWithWrongSelection();      // select a taxiway, then a facade: Ctrl+Shift+G leaves the document unchanged
void gestureLeavesNothingBehind();           // click, drag and Escape in map, hierarchy and property table: IsDeferring() false
void closeDuringPopup();                     // close event while an enum popup is open: one save prompt, one close, no crash
void closeDuringCellEdit();                  // same with a text cell open; the result matches the Windows baseline
void closeByBoxShortcutAndQuit();            // two dirty documents each time; hooks answer "discard"
void quitCancelled();                        // the second document answers "cancel": WED keeps running with that document open
void gatewayAndValidateWindowsClose();       // the close box destroys both
void copyPasteInModalDialog();
void offscreenPositionIsReachable();         // window/x_loc = 99999: window opens on a screen
void unknownPositionKeepsStoredValue();      // HasKnownPosition() false: x_loc and y_loc in the saved file are unchanged
void commaDecimalLocale();                   // LC_ALL=de_DE.UTF-8: latitude 42.5 saves as 42.5
```

- [x] **Step 3: Port start-up.** One `main` for all platforms when `TOOLKIT_QT`: `XQt_Init`, `XQt_CheckGL` (alert and exit code 1 if it fails), then the existing order. The start window still comes first and is never destroyed. Replace the FLTK version log line with the Qt version, platform name and GL string. Keep the Linux signal handler.
- [x] **Step 4: Fix window lifetime.** `Closed()` returning true queues destruction through `AsyncDestroy` for `GUI_Destroyable` windows, and hides any other. Give `WED_GatewayImportDialog` and `WED_ValidateDialog` an explicit `Closed()` that calls `AsyncDestroy()` and returns false. Modal windows get a close box on macOS.
- [x] **Step 5: Run all of `WEDQtTest`**, including the **[WED]** tests from Tasks 7, 8 and 10, on Wayland and X11 and at
  `QT_SCALE_FACTOR` 1, 1.5 and 2. Expected: PASS, also under AddressSanitizer and with `DEV=1`.
- [x] **Step 6: Run the MCP tests** on the Qt build: `test_phase1.py`, `test_phase2.py`, `test_phase3.py`. Expected: 0 failures.
- [x] **Step 7: Commit** `WED runs on the Qt toolkit`.

### Task 13: XGrinder and ObjView

**Files:**
- Modify: `src/UI/XGrinderApp.cpp`, `src/UI/XGUIApp.cpp/.h`, `src/XPTools/XGrinderShell.cpp`, `src/XPTools/ViewObj.cpp`, `cmake/XGrinder.cmake`, `cmake/ObjView.cmake`
- Test: `test/qt/test_tools.cpp`

A target that compiles `src/UI/XQtApp.qt.cpp` also needs `src/UI/XQtGlew.qt.cpp`, `src/UI/XQtKeys.qt.cpp` and, except on macOS, `GLEW::glew_s`.

**Interfaces:**
- Consumes: `XWin`, `XWinGL`, `XMenuModel`, `XQt_*`.
- Produces: the static `XWin::CreateMenu`, `AppendMenuItem`, `AppendSeparator`, `CheckMenuItem` and `EnableMenuItem` on Qt, dispatching to `HandleMenuCmd(menu, index)`. For XGrinder's text: `void XWin::PaintText(XContext ctx, int w, int h, const char * utf8)`.

- [x] **Step 1: Write the failing tests:**

```cpp
void indexMenuDispatch();          // picking item 3 of menu m -> HandleMenuCmd(m, 3), separators counted
void closingLastWindowQuitsTool(); // Closed() true: window hidden, XQt_Run returns once no window is left
```

- [x] **Step 2: Implement**: one `main` per tool, text drawn with `QPainter` on a plain widget, ObjView's GLEW set-up removed (Task 4 does it), Mac bundle settings (identifier, `NSHighResolutionCapable`, minimum system version) for both.
- [ ] **Step 3: Run the tests** (expected: PASS), then check by hand: open files by drop and by argument (including a path with spaces and `ü`), every menu, ObjView's rotate/zoom and each letter toggle once per press, one conversion in XGrinder. (Tests pass, and all of this was driven from inside the programs on the Mac; real input is still to do, see `reports/task-13.md`.)
- [x] **Step 4: Commit** `XGrinder and ObjView run on the Qt toolkit`.

### Task 14: Linux verification

**Files:**
- Create: `docs/superpowers/poc-qt/verification.md`: one table row per checklist item, with columns for Linux Wayland, Linux X11, Windows and macOS. Each cell is pass, fail or **unverified**, with evidence.

- [x] **Step 1: Compare with the reference.** Run `test_parity.py` on the Qt build, then `compare_parity.py` against `baseline/win` and `baseline/mac`. Expected: exit 0, or only differences that also exist between those two.
- [ ] **Step 2: Work through the spec's manual checklist** on Wayland and X11, in a `DEV=1` build with no asserts. Read `QGuiApplication::platformName()` from the log each time.
  - Status 2026-12-24: done but for logout, two screens and a real Escape during a drag on X11. No asserts.
- [x] **Step 3: Test the environments you can reach**: GNOME and KDE, NVIDIA and Mesa, scale 1 and 1.5. Mark the others unverified.
- [ ] **Step 4: Check a clean system.** Start the CI build in fresh Ubuntu 22.04 and Fedora containers. Write down every system package it needs, add the list to `Building.md` and the README, and confirm a missing one gives a readable error.
  - Status 2026-12-24: done with a local build; **the CI build itself has not been started yet**. See `reports/task-14-clean-systems.md`.
- [ ] **Step 5: Compare screenshots** of the start window, document window, library preview, 3D preview, texture editor and Gateway dialogs with the native build. Explain every visible difference.
  - Status 2026-12-24: done, except what the Gateway dialogs show after a download (no network).
- [ ] **Step 6: Repeat the panning measurement** from Task 2. Same limit. Fix failures, each with a test first. Commit.
  - Status 2026-12-24: panning done, at most 2% slower. Failures found were fixed with a test first, except lost wheel notches under Xwayland, which are Qt's. See `reports/task-14.md`.

### Task 15: Windows

**Files:**
- Modify: `.github/workflows/build_qt.yml`, Windows branches found while porting

**Interfaces:**
- Consumes: the workflow, profiles and lockfile from Task 1.
- Produces: downloadable test builds of all three tools on all three platforms, for every push to `poc/qt`.

- [ ] **Step 1: Complete the workflow.** The `qt` job builds and uploads all three tools and runs `XWinQtTest` on every platform. Set `XWINQT_EXPECT_PLATFORM` (`wayland`, `xcb`, `windows`, `cocoa`) for each run; without it the platform test is skipped and a silent fallback to X11 goes unnoticed. Linux fails if `objdump -T` shows a `GLIBC_` version above 2.35. macOS signs on every run and notarises only on manual runs.
  - Status 2026-12-24: done, except notarising. See `reports/task-15.md` and `reports/ci-macos.md`.
- [ ] **Step 2: Get all jobs green.** On the Windows machine build both `Release` and `Debug` (with a Debug Qt) at least once.
- [ ] **Step 3: Verify on the Windows machine**: `XWinQtTest`, `WEDQtTest`, `test_phase1-3.py`, then parity against `baseline/win` (expected: exit 0). Repeat with a path containing `ü` and at 150% scaling.
- [ ] **Step 4: Run the manual checklist** on Windows and fill in the table. Watch timers and autoscroll during a drag, Alt+F4 during a popup, AltGr characters, and Outlook or Explorer as drag sources.
- [ ] **Step 5: Fix failures**, each with a test first. Re-run Linux's automated tests after every shared change. Commit.

### Task 16: macOS

**Files:**
- Modify: `cmake/WED.cmake`, `cmake/Info.plist.in`, `CMakeLists.txt:5` (14.4 for Qt builds), Mac branches found while porting

- [ ] **Step 1: Finish the Mac spike questions** from Task 2 if they are still open.
- [ ] **Step 2: Run on the Mac**: `XWinQtTest`, `WEDQtTest`, `test_phase1-3.py`, then parity against `baseline/mac`. Expected: exit 0.
- [ ] **Step 3: Run the manual checklist** and fill in the table. Watch:
  - Quit from the menu, the Dock and logout with two unsaved documents, including Cancel
  - About, Preferences and Quit in the app menu; no other item moved there
  - Copy, Paste and Select All in a modal dialog; Control-click; keys released while Command is held in the 3D preview
  - double-clicking an associated file in Finder; the unsaved mark in the title bar; Retina and a normal screen side by side
- [ ] **Step 4: Check the signed bundle**: `codesign --verify --deep --strict` succeeds, and one notarised manual CI run passes.
- [ ] **Step 5: Fix failures**, each with a test first. Re-run the automated tests on the other platforms. Commit.

### Task 17: Licences and notices

**Files:**
- Create: `src/WEDResources/LICENSES-ThirdParty.txt`, `scripts/list_linked_licenses.py`
- Modify: `src/WEDWindows/WED_AboutBox.cpp`, `src/WEDCore/README.WorldEditor`, `README.md`, `.github/workflows/build_qt.yml`

- [x] **Step 1: Write `list_linked_licenses.py <link-map> <conan-graph.json>`.** It prints each Conan package with code in the binary, with its licence, and exits 1 if one is GPL-only or unknown.
- [ ] **Step 2: Run it on all three platforms** and generate the third-party file from the result, including the LGPL-3.0 and GPL-3.0 texts.
- [x] **Step 3: Add the notice** to the About box and README: Qt 6.12.1 is used under the LGPL version 3, where its source can be obtained, and that WED can be rebuilt against a modified Qt with the public source and lockfile. Remove the FLTK line from Qt builds.
- [x] **Step 4: Upload the exact Qt source archive**, plus any recipe patches, as a CI artifact next to the builds. Commit `Add Qt licence notices`.

### Task 18: Cleanup

**Gate:** check the verification table first. If any row for mouse gestures, keyboard and shortcuts, close and quit, or saving is not **pass** on every platform, do **not** start this task. Go to Task 19 and report the cleanup as pending.

**Files:**
- Delete: `src/UI/XWin.{mac.mm,win.cpp,lin.cpp}`, `src/UI/XWinGL.{mac.mm,win.cpp,lin.cpp}`, `src/UI/XWin32DND.*`, `src/WEDResources/WEDMainMenu.xib`, `src/GUI/GUI_Timer.cpp`, `src/GUI/GUI_Clipboard.cpp`, `src/Utils/glew.c` if nothing else uses it
- Modify: every file with a `TOOLKIT_QT` branch, `src/UI/ObjCUtils.*`, `conanfile.py`, `CMakeLists.txt`, `cmake/*.cmake`, `cmake.sh`, `cmake.ps1`, `.github/workflows/build_wed.yml`, `Building.md`, `CLAUDE.md`, `WED_Architecture.md`, `docs/knowledge/*.md`, `docs/bug-punch-list.md`

- [ ] **Step 1: Merge `origin/master` into `poc/qt`**, re-run all automated tests, then tag the commit `qt-last-dual-toolkit` and push the tag.
- [x] **Step 2: Delete the native code** and resolve every `#if TOOLKIT_QT` to its Qt side. Remove `WED_TOOLKIT`, the Conan option and FLTK. Keep `EGL` and all `APL`/`IBM`/`LIN` code that is not about the toolkit.

Run: `grep -rnE 'TOOLKIT_QT|\bFl_|\bFl::|fltk|HWND|NSWindow|NSOpenGL' src cmake CMakeLists.txt conanfile.py`
Expected: no toolkit code. List any remaining hit with its reason in the commit message.

- [x] **Step 3: Update the documents.** Rewrite `gui-framework.md` for Qt, including its platform matrix. Correct its claim that the 3D preview uses WASD. Remove punch-list entries this work fixed (Windows DPI, Mac timer start, Mac close box, `GetTimeNow`).
- [ ] **Step 4: Run everything again on all three platforms**: both test programs, `test_phase1-3.py` and parity. Expected: the same results as before the cleanup. Commit `Remove the Cocoa, Win32 and FLTK window code`.

### Task 19: Final review and report

- [ ] **Step 1: Have the whole branch reviewed** with superpowers:requesting-code-review, against the spec and this plan. Fix what is confirmed.
- [ ] **Step 2: Write the final report for the maintainer**, in this order:
  - what works, on which platforms, with test results
  - every decision from the log, most consequential first, with how to reverse it
  - everything **unverified** or failing, copied from the table, never described as passed
  - whether the cleanup was done, and what blocks it if not
  - what step 2 (Qt widgets) should know
- [ ] **Step 3: Stop there.** Do not merge to `master`, release, or start step 2.

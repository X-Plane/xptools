# Qt platform layer for WED, XGrinder and ObjView (step 1 of the Qt move)

Date: 2026-12-23. Committed on `poc/qt` so work can move between machines. Revised after two adversarial reviews.
Items marked **(call)** were proposed by Claude. The maintainer approved this design, including
static linking, on 2026-12-23.

## Why

Two goals (the maintainer, 2026-12-23):

- Modernise WED and unify it across platforms. Today the window layer exists three times: Cocoa, Win32 and FLTK.
- Open the door to far more visual, WYSIWYG rendering, eventually a 3D world to place objects in instead of the 2D map.

Feature parity comes first; the UX revamp comes after it.

| Step | Content | Design |
|---|---|---|
| **1** | Qt replaces Cocoa, Win32 and FLTK under the existing `GUI_*` widgets | **this document** |
| 2 | `GUI_*` panels, tables and dialogs become Qt widgets, like for like | later, own design |
| 3+ | UX revamp, QRhi renderer, 3D editing | later |

**Steps 1 and 2 ship together.** There is no public release after step 1.

## Goals

- WED, XGrinder and ObjView run on Qt 6.12 on macOS, Windows and Linux from one platform layer.
- WED behaves as it does now: same layout, commands, shortcuts, tools and files.
- FLTK, the Cocoa/Win32 window code and their build plumbing are deleted once Qt works on all three platforms.

## Non-goals

- Qt widgets in place of `GUI_*` widgets, or any redesign.
- Renderer changes: the fixed-function GL stays.
- Unrelated fixes from `docs/bug-punch-list.md`. Some platform entries disappear with the code (Windows DPI, Mac timer
  start). Update their entries and knowledge articles when that happens.
- Installers and final release signing **(call)**: they belong to the release after step 2.

## What counts as parity

- **Mac and Windows agreeing defines correct behaviour; Linux is never the reference** (design rule 10). Linux therefore
  gains real typed drag and drop and clipboard data, and complete key mapping.
- Where Mac and Windows disagree and the difference is visible to users, decide as described under
  [Working autonomously](#working-autonomously).
- Deliberate exceptions:
  - Sharper drawing on high-DPI screens. Qt 6 always scales, while WED today renders at 1x.
  - Menus, file pickers and alerts are Qt's or the OS's, so they may look slightly different.
- Decided (the maintainer):
  - Horizontal scroll works on all platforms: it scrolls scroller panes. Panes that zoom (map, texture editor, both
    previews) ignore axis 1; today they would zoom on it. Accumulate wheel deltas into whole notches, or trackpads zoom
    far too fast.
  - The close box really closes and destroys the Gateway import and validation windows, safely (later, not inside the event).
    Mac modal windows have no close box today, so this adds one.
  - Double-click uses a monotonic real-time clock and the system's double-click interval, in the tables and create tools.
- OS conventions stay: Mac has a global menu bar with About, Preferences and Quit in the app menu, and Command maps to
  `gui_ControlFlag`.

## Constraints

- **Qt 6.12** (the maintainer: "latest qt"). Minimums: macOS 14.4 (10.15 today; change it in `CMakeLists.txt` and `Info.plist.in`),
  Windows 10 1809, and glibc 2.35 on Linux: Ubuntu 22.04, the current build image, as today. macOS builds need Xcode 16.
  Qt 6.12 is the last version to support Windows 10.
- **Qt from Conan, linked statically (call).** Each tool stays one file, as today, and Mac signing does
  not change. Use only LGPL modules: Core, Gui, Widgets, OpenGL, OpenGLWidgets, the Wayland *client* plugin, and on Linux
  DBus. Never link the Wayland *Compositor* module, which is GPL.
- On Linux, libdbus is linked too. It offers the AFL-2.1 or the GPL, and we use it under the AFL-2.1. The notices say so and quote it.
- LGPLv3 allows static linking if users can relink the program with a modified Qt (section 4d0). WED's MIT source and public
  build make that possible. Each release must therefore:
  - come from a public tag that builds, with the Conan lockfile and options used
  - offer the exact Qt source, including any patches
  - list the notices of everything actually linked, taken from the link map (static dependencies bring their own licences)
  - include the LGPL and GPL texts and a notice in the About box and README (replaces the FLTK line)
  Laminar should confirm this reading before release; it is not legal advice.
- C++20 and the existing Conan + CMake build. `qt/6.12.1` is on conan-center, with binaries for MSVC 194, apple-clang 17
  and gcc 13.
- `master` must stay able to ship 2.7.x throughout.
- WED layers strictly on GUI (design rule 8). Add no new WED includes to `GUI/`.

## Approaches

**Order of work** (the maintainer chose the first):

1. **Backend behind the existing interface, bring-up on all three platforms, then cleanup. Chosen.**
2. Renderer first, panels alongside: reaches 3D sooner, but the maintainer wants parity before a UX revamp.
3. A new Qt application on the WED core: cleanest, but two editors to maintain until parity.

**GL host** (Claude's call, put to the maintainer without objection):

1. **`QOpenGLWidget` in a `QMainWindow`. Chosen.** Step 2 can put Qt panels round it. It draws into an offscreen
   framebuffer, so code that assumes framebuffer 0 must change.
2. `QOpenGLWindow` in a window container: closest to `XWinGL` today and draws straight to the window, but stacking,
   focus and docking round an embedded native window are awkward in step 2. **Fallback if the spike fails.**

## Design

### Branch

- The branch is `poc/qt`, called the `qt` branch below. It starts from `fix/wed_273_crash_fixes`, which contains `master` and
  `wed_mcp`.
- It is long-lived **(call)**. Merge `master` in regularly; never rebase.
- `qt` merges into `master` only when steps 1 and 2 are both ready to release **(call)**. Cleanup happens on `qt` at the end
  of step 1. Tag the last commit that builds both toolkits, so step 2 still has a native reference.
- After cleanup, a `master` fix to deleted native code conflicts on merge. Check whether the Qt code needs the same fix, then
  keep the deletion.

### Toolkit switch

- A CMake option, `WED_TOOLKIT=native|qt`, sets a define that is separate from `APL`/`IBM`/`LIN`. Those three also guard
  code that has nothing to do with UI (paths, GL headers, resources) and stay.
- Sort every platform `#if` in `GUI/`, `UI/` (including `XGUIApp.cpp` and `XGrinderApp.cpp`), `Utils/PlatformUtils*`,
  `WED_AppMain.cpp`, `WED_Application.*`, `WED_Menus.cpp`, `WED_DocumentWindow.cpp`, `WED_StartWindow.cpp`,
  `WED_AboutBox.cpp`, `WED_LibraryPreviewPane.cpp`, `XGrinderShell.cpp` and `ViewObj.cpp` into *toolkit* or *OS*. Only
  toolkit ones get a Qt branch.
- Both toolkits build until cleanup, so old and new can be compared from the same commit. Cleanup removes the option.

### Window layer

- New `XWin.qt.cpp` and `XWinGL.qt.cpp` implement the existing `XWin`/`XWinGL` interface.
- `XWin` **owns** a Qt window object; it does not inherit from one (on Linux today it *is* an `Fl_Window`). No Qt headers
  in `XWin.h`, and `xmenu` becomes an opaque pointer. This keeps Qt macros and names out of WED code.
- Behaviour that must carry over (details in `docs/knowledge/gui-framework.md`):
  - One button gesture at a time, enforced here. `GUI_Window` asserts if a second button gets through. Buttons that WED
    does not map are ignored.
  - **The `XWin` can be deleted inside its own event.** Closing a document runs `delete this` on the window before `Closed()`
    returns **false**; menu Close and Quit do the same inside a menu action. So `~XWin` clears the Qt object's back-pointer,
    hides it and calls `deleteLater()`, never `delete`. After any callback into WED, check that the `XWin` still exists.
  - `Closed()` returning true: in WED, destroy through the deferred path, not inside the handler. `WED_AptImportDialog` also
    calls `AsyncDestroy()`; that is safe because the list is a set. XGrinder and ObjView have no `GUI_Destroyable`: hide, and
    quit after the last window.
  - **No virtual callback before construction has finished.** Deliver the current size and activation afterwards.
    Exception (from the spike): when the owner itself calls `Resize()`, `Resized` runs before it returns.
  - Pressing or releasing a modifier sends a synthetic move or drag, so tools update without mouse motion.
  - An unhandled `=` or `-` key acts as a wheel notch.
  - Tooltips follow the bounds from `InternalGetHelpTip`. `SetFilePath` drives the Mac document icon and unsaved mark.
    `xwin_style_fullscreen` means maximised.
  - `xwin_style_modal` returns at once: use window modality and `show()`, never `exec()`.
  - `ForceRefresh` always schedules (`update()`), never draws synchronously. `UpdateNow` is the exception that does.
  - `Timer()` keeps firing during drags, for autoscroll.
  - `WED_StartWindow::ShowMessage` paints before `Run()`. A quit during that time must not be lost: check `mDone` first.

### OpenGL

- Set before `QApplication` is created: `AA_ShareOpenGLContexts` and a default surface format with
  **`renderableType = OpenGL`**, version 2.1 on macOS or a compatibility profile elsewhere, and 24-bit depth. Without the
  renderable type, Qt picks OpenGL ES on NVIDIA under EGL and `glBegin` fails (tested).
- **Start-up check:** log the GL version and profile obtained. If fixed-function GL is not available, show a clear error and
  exit.
- **Current context:** `QOpenGLWidget::makeCurrent()` silently does nothing before the first show, but WED uses GL in
  constructors: `GUI_Window` (`mState.Init()`), `WED_LibraryPreviewPane.cpp:103-111`, and ObjView's `XGrindInit`.
  - Create one application-level offscreen surface and context in the share group right after `QApplication`. Initialise
    GLEW there. `SetGLContext()` falls back to it until the widget is ready.
  - Per-context state is set in `initializeGL`, not in constructors.
  - Audit GL calls in constructors, message handlers, timers and destructors, including font rebuilds.
  - The shared context now keeps textures alive. The start window still may not be destroyed: other code relies on it.
- **Framebuffer 0 does not exist for us.** `XWinGL` exposes the current default framebuffer id; it can change on resize, so
  never cache it. Known places to fix:
  - `WED_LibraryPreviewPane.cpp:480-551`: binds 0, uses `glDrawBuffer(GL_BACK)`, and blits depth, which needs matching
    depth formats. Qt always uses a combined buffer, so use `GL_DEPTH24_STENCIL8`.
  - `GUI_Window::GLDraw` (MCP capture): `glReadBuffer(GL_BACK)`.
- **State:** Qt may change GL state between frames. `GLDraw` must set all the state it relies on at the start of each frame,
  including what `GUI_GraphState::Init` sets only once (culling, winding).

### High DPI

- Panes, mouse coordinates, layout and the map zoomer stay in **logical** pixels. Only the GL boundary converts to device
  pixels: `glViewport`, `glScissor`, `glReadPixels`, blits, and the preview's framebuffer size.
- Search all of WED for those calls, not only `GUI/`. Scale factors can be fractional, so round edges, not widths, to avoid
  gaps between panes.
- Rasterise fonts at device resolution, with metrics unchanged in logical pixels. Rebuild the atlas when a window moves to a
  screen with another scale.
- ObjView reads `GL_VIEWPORT` back and mixes it with mouse coordinates (`GeoUtils.cpp:165`, `OE_Zoomer3d.cpp:66`). Convert.
- Line widths, stipple patterns and point sizes scale with the device ratio, so they look the same size as today.
- MCP screenshots and mouse coordinates keep their contract: window points, top-left origin. Downscale the capture.

### Events and nested loops (highest risk)

| Today | Qt |
|---|---|
| `TrackPopupCommands` | `QMenu::exec`; returns the pick |
| `DoDragAndDrop` | `QDrag::exec`; returns the real effect. Sources must still not act on it. |
| `IsDragClick` | local `QEventLoop`, ends on move past the system drag distance, release, Escape or loss of focus |
| Fake mouse-up | one shared implementation in the Qt `XWin`, for all three cases above |

- **Invariant:** every `ClickDown` is followed by exactly one `ClickUp`, delivered only **after** `ClickDown` or `ClickDrag`
  has returned. A release seen inside a nested loop is recorded, not dispatched. `GUI_Window` stores the focus pane after the
  handler returns, so an earlier `ClickUp` loses the `MouseUp`, replays deferred commands too soon and leaves a stale pane.
  Fake an up only if a gesture on that button is still active. The Linux code allows the early order; do not copy it.
- **Close and quit requests during a gesture or nested loop are remembered and handled afterwards.** Otherwise the document
  is deleted while its table or map is still on the stack. `GUI_Destroyable` deletion waits as well.
- `GUI_Timer` becomes a `QTimer`. It keeps firing in nested loops, as now, and must survive deletion of its owner
  inside `TimerFired`. An interval of 0 repeats, as on Windows and Linux.
- Drag and clipboard data use registered private MIME types for WED data, plus text and file URLs.

### Keyboard, mouse and menus

- Map Qt keys to the existing `GUI_KEY_*` and `GUI_VK_*` codes on all platforms, covering everything Mac and Windows map now,
  with text as UTF-32.
- **Send key-down only**, as all three platforms do today. Text fields, forms, table cells and ObjView ignore the up flag and
  would act twice. Auto-repeat sends further downs with `gui_DownFlag`, as on Windows.
- `IsKeyPressedNow` has no Qt equivalent. Track keys in an application-wide event filter that also sees `ShortcutOverride`,
  because Ctrl+Up is both a menu shortcut and "move slowly" in the 3D preview. Clear the state when the app loses focus.
- `GetModifiersNow` must be live, because tools poll it mid-drag. Mac Control-click arrives as button 1, as today.
- Menus are built from the existing `GUI_MenuItem_t` tables into `QMenuBar`/`QAction`, and `WEDMainMenu.xib` goes.
  - Keep the rule that submenus attach by item index **counting separators**.
  - Enable state, check marks and labels refresh when a menu opens (`aboutToShow`).
  - **Every menu pick and shortcut first asks `DispatchCanHandleCommand` on the same focus chain and is dropped if the answer
    is 0.** `HandleCommand` does not check. Without this, Ungroup dismantles whatever is selected, such as a taxiway, and
    Group with nothing selected crashes. Shortcuts must work even if their menu was never opened.
  - Commands dispatch from the window that received them, including from modal windows and the 3D preview.
  - Menu shortcuts always win and go to the focused commander as commands; text fields handle Copy, Paste and Select All that
    way. Only keys without a matching shortcut reach `KeyPressed`.
  - Shortcuts must also work in windows without a menu bar, such as the 3D preview.
  - On Mac every window, modal ones included, has its own `QMenuBar`; otherwise Qt disables the menus in modal dialogs. Set
    `NoRole` on everything but About, Preferences and Quit, because Qt moves items by their text.

### Application, dialogs and services

- One `main` and one `GUI_Application` constructor for all platforms. Command-line flags (`--mcp`, `--prefs`, `--xsystem`)
  behave as now, and Windows arguments arrive as UTF-8.
- **Quit** from the menu, the Dock or logout goes to `CanQuit()`, then `Quit()`, and never to Qt's own close-every-window
  handling, which stops at the first window that says no. Turn off `quitOnLastWindowClosed` in WED.
- `QFileOpenEvent` on Mac goes to `OpenFiles`. `Quit` works from a timer callback, which MCP needs.
- Reset the C locale (`LC_ALL`) after `QApplication` starts, as Linux does today: WED parses numbers with C functions.
- The Qt `PlatformUtils` covers file pickers, alerts, confirm and save/discard. **It must check `gPlatformModalHooks` first**,
  or MCP runs will hang.
- Paths, resources and prefs stay as they are: same prefs files, same locations, same embedded resources. The spike or
  bring-up must not migrate or rename user files.

### XGrinder and ObjView

Both use `XWin` directly and move with it. XGrinder paints text natively per platform; in Qt that is one `QPainter` path. They
keep their index-based menus, file drops and command-line arguments.

Scope **(call)**: they build and run from the CMake build on all three platforms and pass their own short manual check (open
by drop and by argument, every menu, view controls in ObjView, a conversion in XGrinder). Neither has Mac bundle settings in
CMake; add what a Qt app needs to run. `build_xptools.yml` still calls build files that no longer exist; repairing that
release job is separate work. Their Qt versions are not released before WED's.

### Linux

**Native Wayland is required, with X11 as a fallback** (the maintainer). One binary does both.

- Qt picks the platform plugin at run time: prefer `wayland`, then `xcb`. `QT_QPA_PLATFORM` still overrides it.
- At build time the Conan package needs `qtwayland=True`, `with_egl=True`, `with_x11=True`, `with_dbus=True` (added later, for the
  desktop's colours), and `xkbcommon` with Wayland.
  No published binary has these, so Linux builds Qt from source.
- **Static builds must link and import every run-time plugin**, on all platforms. The recipe does not wire them up, and does not
  declare most of these:
  - Linux: `wayland` and `xcb`; Wayland's `xdg-shell`, `wayland-egl` client buffer and `bradient` decorations; `xcb-egl`;
    the compose input context
  - macOS: `cocoa` and the `macos` style. Windows: `windows` and its style.
  - If a Wayland plugin is missing, Qt quietly falls back to X11 and looks fine. Tests must check
    `QGuiApplication::platformName()`.
- Use the system's shared `libwayland-client`: set `wayland/*:shared=True`, ship no copy, and check the binary's library list.
  The GL driver uses that library too, and two copies are unsafe.
- GL goes through EGL on both. Link only Qt's `xcb-egl` integration, never `xcb-glx`. WED and ObjView link GLEW twice today
  (`src/Utils/glew.c` and Conan's): keep one, built for EGL.
- Conan's static fontconfig looks in the wrong folder and picks odd fonts. Set `FONTCONFIG_PATH=/etc/fonts` if it is unset.
- Wayland does not let an app place its windows or read global positions. Saved window sizes are restored, positions are
  not, and popups are placed relative to their window. Nothing may depend on global coordinates. Never write an unknown
  position into the scenery file: Mac and Windows users of that file would lose theirs.
- `origin/enable_linux_wayland_support` (Marco Auer) does this for FLTK. Reuse its findings: pixel-scaled scissor and viewport,
  and no GL context during construction in `WED_LibraryPreviewPane`.

### Build and packaging

- CI builds all three tools on all three platforms on the `qt` branch and uploads **runnable** test builds: an
  `.app` on Mac, one file per tool on Windows and Linux. Mac builds must still pass the current signing and notarising.
- **macOS and Windows use conan-center's prebuilt static Release packages**, at default options. By default this does *not*
  resolve to them, so:
  - commit a Conan lockfile: a newer `sqlite3` alone already forces a source build
  - set `compiler.cppstd=20` in the profiles; the detected 14 is rejected by Qt
  - use Release Qt for every build type (`-s "qt/*:build_type=Release"`), except MSVC Debug, which needs a Debug Qt built once
  - do not pass the macOS minimum version to Qt's package settings, and keep CI on Visual Studio 2022 and apple-clang 17
  - CI installs only the build type it builds, and fails if Qt would be built from source on macOS or Windows
- Linux builds Qt from source, and the job clears the Conan cache today. Cache the built package between runs. Check the
  highest glibc symbol in the result, and list the system packages the binary needs (such as `libxcb-cursor`).

## Order of work

1. **Spike, thrown away.** On Linux, macOS and, more briefly, Windows, before anything is built on it. Host the current start and document windows
   in the Qt window and answer:
   - Does fixed-function GL draw correctly in `QOpenGLWidget`, and are textures shared across windows?
   - Do popup, drag and `IsDragClick` keep `ClickDown`/`ClickUp` balanced, also when a drag starts after the `IsDragClick`
     loop on Wayland?
   - Can a document be closed by close box, shortcut and Quit without a crash?
   - Is map panning as smooth as today? Same large airport, window size and machine in both builds: the median frame time
     is at most 20% slower than native **(call)**.
   - On Linux, all of this on native Wayland and on X11, from one statically linked binary, on
     NVIDIA and Mesa, and on GNOME (no server-side title bars) as well as KDE.
   If GL or speed fails, try `QOpenGLWindow`. If both fail, work out why, try the most promising alternative and
   record it as a major decision.
2. **Baseline.** Make the MCP `key` tool send key-down only, extend the MCP tests with the parity script, and record results
   from the native **Windows and Mac** builds. Those are the reference; the FLTK results are only for information.
3. **Backend on Linux**, then **Windows**, then **macOS**, for all three tools. Each is checked against the Windows and Mac
   baseline and passes verification before the next is called done.
4. **Cleanup**, only after all three pass, and **not while anything in the mouse-gesture, keyboard and shortcut, close and quit,
   or save groups is unverified** on any platform. In that case leave the native code, and say so in the final report:
   - Delete `XWin*.mac.mm`, `XWin*.win.cpp`, `XWin*.lin.cpp`, `XWin32DND.*`, the native parts of `GUI_*`, unused
     `ObjCUtils` code, the xib, and the FLTK dependency. EGL stays.
   - Remove the toolkit option.
   - Update `Building.md`, `CLAUDE.md` and the knowledge articles.

## Verification

- **MCP, old against new, on each platform:** `test_phase1-3.py`, plus a script that opens an airport, uses every map tool,
  edits properties, undoes and redoes, saves, validates and exports.
  - Set window size and viewport first, and place points by latitude and longitude, so mouse steps do not depend on layout.
  - Run native against native first. Only differences that also appear there are acceptable; do not invent exclusions.
  - Document dumps, apt.dat and DSF output must match. So must `earth.wed.xml` outside its `<prefs>` block, which stores window
    and splitter positions; compare that block separately.
  - Screenshots are compared by eye or with a tolerance: scaling and fonts will differ slightly.
- **Qt event test, automated:** send real Qt mouse, key, shortcut and close events to the window, since MCP input enters above
  this layer. Cover a release inside each nested loop, a second button, Escape and close during a popup, and every shortcut
  with an empty selection and with a wrong-type selection. After each: defer level 0, no focus pane, document unchanged
  unless the command was allowed.
- **MCP input enters above the layer being replaced**, so this list is checked by hand on each platform. The maintainer will
  provide agents on a Windows and a Mac machine, reachable through Remote Control; whatever they cannot operate or judge is listed as unverified in the final
  report:
  - mouse: all buttons, wheel and horizontal scroll, drags that leave the window, a second button during a drag
  - popups dismissed by click-away, Escape and pick; drags dropped, cancelled, and into another window
  - hierarchy drag and drop, files dropped from the desktop, copy and paste with other apps
  - every menu shortcut, typing in cells with non-US layouts and accents, arrows, comma and period in the 3D preview
  - tooltips, cursors, modal dialogs, close boxes, quitting with two
    unsaved documents from the menu, the Dock and logout; Copy and Paste inside modal dialogs
  - two documents open; two screens with different scaling; on Linux, both Wayland and X11; screen sleep and wake
- DEV builds must run the whole list without asserts.

## Working autonomously

The maintainer wants this built without stopping for questions (2026-12-23): think hard, pick the most logical answer, and he reviews
the choices in the final report.

- Weigh, in this order: safety of user data, what Mac and Windows users have today, OS convention, simplicity.
- Log each decision when it is made, in `docs/superpowers/poc-qt/decisions.md`: the question, options, choice, reason, how to reverse it.
- The final report lists every decision, the most consequential first, and everything not verified. Never report an unchecked
  item as passed.
- Prefer choices that are easy to reverse. Keep each contested one in its own commit.
- This covers design and implementation choices. Merging to `master`, releasing, and changing shared services stay with the maintainer.

## Notes for later steps

All GL and QRhi widgets in one window must use the same graphics API. The later renderer switch to Metal or Direct3D therefore
happens for a whole window at once, not pane by pane.

## Failure looks like

- Any lost or altered user scenery.
- A `qt` branch that drifts so far from `master` that it cannot be merged.
- Step 1 growing into step 2: no panel is converted here.

## Left to the builder

File layout inside the Qt backend, CMake target structure, the script's exact fixtures, and how CI caches Qt.

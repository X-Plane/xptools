# Decision log

One entry per open choice: question, options, choice, reason, how to reverse.

## C1. `GATEWAY_IMPORT_MODE` is 0 on `poc/qt` (2026-12-23, coordinator; approved by Stefan)

- **Question:** `poc/qt` inherited 1 from 9d8b656a2; `master` has 0. With 1, exports skip validation and a pack export
  can change the open document. Five checks of `test_phase3.py` failed on Windows and Mac with 1, none with 0.
- **Choice:** 0, in its own commit (5f471cf57). `wed_270_release` still has 1; that is Stefan's to decide.
- **Reverse:** revert 5f471cf57 and record the parity baselines again.

## C2. Parity test details (2026-12-23, Task 3)

- **Objects are named by labels** (n1, n2...) and not with `dump_document(ids=False)`, whose references are positions and
  shift with every insert. Reverse: `Recorder.dump`.
- **Shapes are finished with Return**, not a double-click, so nothing depends on timing. Double-clicks are therefore not
  covered here; the event tests and the manual checklist must cover them. Reverse: `use_tools`.
- **`doc/*` prefs count as differences**, window and layout prefs are only printed: the first are data of the document, the
  second depend on the toolkit. Reverse: `Comparison.xml`.
- **Two runs fail if their map scales differ by more than a factor 1.3**, because the scale sets the tolerance for mouse
  steps, and a layout bug must not loosen its own test. Reverse: `Comparison.scale`.
- **Linux results are committed too** (`test/mcp/baseline/linux`), for information only.

## C3. The native Windows and Mac baselines differ in three small ways (2026-12-23, coordinator)

- **Question:** both are the reference, so which one counts where they disagree?
- **Differences:** the header letter (`I` on Windows, `A` on Mac) in apt.dat and in the DSF text; `-0.0` for `0.0` in two
  DSF text lines on Mac; the `HEIGHTS` line of the DSF text, -1.0 on Windows and 0.0 on Mac and Linux. Everything else is
  equal.
- **Choice:** each Qt build must match the native baseline of its own OS. Qt on Linux may differ from either one only on
  these lines. No code changes: none of this comes from the window layer.
- **Cause of the `HEIGHTS` difference:** not the platform. DSFTool reads past the end of an array when it guesses these
  values, so they are random (`docs/bug-punch-list.md`, "`PointPoolInfo_f` reads out of bounds"). The .dsf itself is not
  affected. `compare_parity.py` ignores the values on that line, but the line must be there. The bug is not fixed on this
  branch. Reverse: `Comparison.dsf`.

## C4. Window placement may follow the platform (2026-12-23, Stefan)

- **Question:** must window size, position and zoom rules stay exactly as in the native versions?
- **Choice:** no. Minor changes are fine, especially towards what is native on each platform.
- **Still required:** windows are always reachable on a screen, and an unknown position (Wayland) never overwrites the one
  stored in a scenery file.

## C5. Local builds come before CI (2026-12-23, Stefan)

- **Choice:** first get local builds working on Linux, Mac and Windows; CI may stay red until Task 15.

## C6. GL host: `QOpenGLWidget` (2026-12-23, Task 2, spike on Linux)

- **Options:** `QOpenGLWidget`; `QOpenGLWindow` in a window container (not tried, because nothing failed).
- **Reason:** WED ran in it on Wayland and X11 (AMD GPU) with correct drawing (about 0.01% of the pixels differ from native),
  textures shared between windows, balanced clicks through popups and drags, clean closing under AddressSanitizer, and panning
  medians within about 3% of native.
- **macOS and Windows:** the spike ran on both, with the same answers. Panning a large airport on the Mac: median 188 ms per
  frame, native 192-194 ms. Two problems, both to be solved in Task 6: a crash at the end of a quit on macOS (windows deleted
  after the event loop), and on Windows a lost close request (`SC_CLOSE`) during a popup or a row press.
- **Open:** NVIDIA on Linux is unverified. GNOME: see `reports/task-14-clean-systems.md`.
- **Reverse:** replace the widget class in `XWinGL.qt.cpp`.

## C7. Rules changed by the spike (2026-12-23, Task 2)

- **`Resize()` reports the new size at once**, also inside a subclass constructor; otherwise nothing is reported during
  construction. `WED_DocumentWindow` places its panes right after resizing, and with a queued size they were squeezed away.
- **The panning limit is only "at most 20% slower than native".** Under 16 ms is impossible at 60 Hz with vsync.
- **`TrackDragClick` returns false if no real button is down**, or clicks sent through MCP would wait forever.
- **Reverse:** see the changed lines in the plan and spec in this commit.

## 1. Which packages does Qt's lockfile cover? (2026-12-23, Task 1)

- **Options:** a lockfile for Qt builds only, or one for the native build as well.
- **Choice:** `conan/qt.lock` is used only with the `qt` toolkit. It covers Linux, macOS (arm64, x86_64) and Windows.
- **Reason:** the native build has never had one, and pinning it is not part of this work. The Qt build needs it: with
  the newest `sqlite3` (3.55) conan-center has no matching Qt package; with 3.54.0 it has.
- **To remake it** (after changing a version in `conanfile.py`): `conan lock add --requires=sqlite3/3.54.0
  --build-requires=sqlite3/3.54.0 --lockfile-out=conan/qt.lock`, then for `qt-macos`, `qt-macos -s:h arch=x86_64`,
  `qt-windows` and `qt-linux`: `conan lock create . -o "&:toolkit=qt" -pr:a conan/profiles/<name>
  --lockfile=conan/qt.lock --lockfile-partial --lockfile-out=conan/qt.lock`. Use a `CONAN_HOME` that has only the
  conancenter remote.
- **Reverse:** drop `--lockfile` from `cmake.sh` and `cmake.ps1`.

## 2. `os.version` in the Conan profiles (2026-12-23, Task 1)

- **Question:** the plan asks to override `os.version` for Qt, because a CMake Conan provider passes it for every package.
- **Choice:** no override. The committed profiles and scripts never set `os.version`.
- **Reason:** Conan cannot unset a setting for one package (`qt/*:os.version=` is refused as an invalid value), and with
  `os.version=14.4` for the whole graph no prebuilt package matches. The provider file is git-ignored and not used by
  the scripts. Whoever needs the setting can give it to this project alone, which keeps the prebuilt Qt:
  `-s:h "&:os.version=14.4"`. The prebuilt macOS Qt itself targets 14.4.
- **Instead**, `qt-macos` sets `MACOSX_DEPLOYMENT_TARGET=14.4` in the build environment. Without it, packages compiled
  on the spot target the machine's own macOS (found on the Mac: 27.2) and may not run on 14.4. It leaves package ids
  alone, so a machine that compiled them earlier must rebuild them once. `cmake.sh` gives WED the same target, and CI
  checks every library.
- **Reverse:** add `&:os.version=14.4` to `conan/profiles/qt-macos`, drop the `[buildenv]` section.

## 3. Linux compiler in the Qt profile (2026-12-23, Task 1)

- **Options:** name one gcc version, or detect the machine's own.
- **Choice:** detect. Linux builds Qt from source anyway, so there is no prebuilt package to match.
- **Also:** `compiler.cppstd` is `gnu20` here and not the planned `20`. With `-std=c++20` GCC hides its 128-bit integer
  type and Qt stops with an error. The native build already compiles as gnu++20.
- **Reverse:** write `compiler` and `compiler.version` into `conan/profiles/qt-linux`.

## 4. Build folders of the Qt toolkit (2026-12-23, Task 1)

- **Options:** reuse `build_<Type>`/`vs_build`, or separate folders.
- **Choice:** separate. macOS and Linux: `build_qt` for Release, `build_qt_Debug` and `build_qt_RelWithDebInfo` for the
  others. Windows: one multi-config `build_qt`.
- **Reason:** both toolkits are compared from one commit, so both must exist side by side. The plan's commands use
  `build_qt`. Qt builds also stay out of `CMakeUserPresets.json`, because two presets of the same name break it.
- **Reverse:** `build_dir` in `cmake.sh`, `$BuildDir` in `cmake.ps1`.

## 5. WED, ObjView and XGrinder in a Qt build folder (2026-12-23, Task 1)

- **Options:** leave them out until ported, or keep the targets.
- **Choice:** keep them. They link FLTK only if it is there, so configuring works. Until they are ported, build the
  targets you need by name; building everything in `build_qt` fails on Linux.
- **Reason:** the plan compiles WED's files in `build_qt` task by task, before the program links.
- **Reverse:** put the three `include()` lines in `CMakeLists.txt` behind the toolkit option.

## 6. The package's plugin `_init` objects are not linked (2026-12-23, Task 1)

- **Question:** the plan asks for both `Q_IMPORT_PLUGIN` and the objects in the package's `plugins/*/objects-Release`.
- **Choice:** only `Q_IMPORT_PLUGIN`, in `src/UI/XQtPlugins.qt.cpp`.
- **Reason:** each of those objects contains nothing but the same `Q_IMPORT_PLUGIN` call. One list in one file is enough,
  and it needs no knowledge of the package's folder names. The objects that do matter, the resources in
  `lib/objects-Release`, are linked by the Conan recipe.
- **Reverse:** add the object files to `QT_PLUGIN_FILES` in `cmake/Qt.cmake`; registering a plugin twice is harmless.

## 7. Application start-up (2026-12-23, Task 4)

- **GLEW header:** `<GL/glew.h>` from Conan, because that library gets linked; `src/Utils/glew.h` is older. Reverse: the include.
- **A quit request without a `try_quit` callback** quits, so that a request during start-up is not lost. Reverse: `AskToQuit`.
- **A second quit request, or a logout, while "save changes?" is open** is refused; the open question comes first.
  Reverse: the guard in `AskToQuit`.

## 8. Keyboard (2026-12-23, Task 5)

- **`GUI_VK_*` on other keyboard layouts:** the layout's key without Shift, and the place on the keyboard where that gives nothing
  (Linux, Mac); the system's VK on Windows. This needs a private Qt header, `private/qkeymapper_p.h`, which can change in any Qt
  version. Reverse: `VKForTypingKey` in `XQtKeys.qt.cpp`.
- **French layout, "up" in the 3D preview:** the `:` key on Linux, the `;` key on Windows, because the systems name those keys
  differently.
- **Home and End** carry characters 1 and 4, because text fields ignore 0. Form windows let them through by VK, only with Qt:
  Ctrl+A and Ctrl+D can produce the same characters. Reverse: `XQt_MapKey`, `GUI_FormWindow::HandleKeyPress`.

## 9. Windows and mouse (2026-12-23, Task 6)

- **Start position of windows:** the system chooses, or centred; the constructor's x and y are ignored. Reverse: `XWin::XWin`.
- **Unsaved mark:** the title shows Qt's `*` on Windows and Linux too; natively only the Mac has a mark.
  Reverse: `setWindowModified` only on `APL`.
- **No minimum window size**, unlike native Mac (512x384) and Windows. Reverse: `setMinimumSize` in `XWinQtImpl`.
- **One mouse gesture over all windows**, not one per window, because GUI's defer level is shared. Reverse: `Press`.
- **Help tips stay until the mouse leaves** (coordinator). Native Windows hides them after about 5 seconds.
  Reverse: the duration given to `QToolTip`.
- **On macOS the first click in an inactive window also acts, as Qt does by default** (Stefan). Native WED only activates the window.
- **A gesture ends when its window or the application becomes inactive**, because the release may never arrive.
  Reverse: `XWinQtImpl::event` and the application state handler.

## 10. Glyph advances come from the logical font size (2026-12-23, Task 8)

- **Options:** divide the advances of the enlarged font by the scale, or load them at the logical size.
- **Choice:** the logical size, because otherwise the layout depends on the screen. Letter spacing is rounded as at scale 1.
- **Reverse:** `GUI_Fonts.cpp`, where the atlas is made.

## 11. Timers, clipboard and drags (2026-12-23, Task 10)

- **Copy instead of move in a drag:** if both are allowed, Option on the Mac and Control elsewhere ask for a copy; otherwise the pane
  chooses. Native Windows passes on only what the keys say, so nothing without a key. Reverse: `RecommendedDragOp`.
- **A sideways wheel no longer zooms** the map, the 3D preview, the texture editor and the library preview. This holds for native
  WED too, as the brief doesn't limit it to Qt. Reverse: the first line of the four `ScrollWheel` functions.
- **Line ends on Windows:** text from other programs arrives with `\n` instead of `\r\n`. Qt does this; WED's own copies keep theirs
  within one WED. Reverse: read `CF_UNICODETEXT` directly.
- **A hierarchy drag from a second WED is refused.** Native WED takes it for a drag of its own and moves its own selected objects.
  Copy and paste between two WEDs works as before. Reverse: `ours` in `XWinQtDragData`.
- **A pane that calls a finished move a copy** (`GUI_Pane.h`; the hierarchy does) counts as a move for the sender if that offers no
  copy. If the sender only offers a copy, it never hears "move". Reverse: the end of `XWinQtImpl::DataDrag`.
- **On X11, Escape during a drag can end in a drop**, seen under KWin's Xwayland: KWin keeps the key to itself, so Qt goes on until the
  button is released. This is not ours; nothing done about it. On Wayland Escape works.
- **Waiting deletions** are tried every 0.05 s while a gesture or nested loop runs. Reverse: `GUI_DestroyableTask::TimerFired`.

## 12. On macOS a drag that another program takes returns "none" (2026-12-24, Task 16, coordinator)

- **Difference:** `XWin::StartDrag` returns 0 when another program takes the drop, and Linux returns 1. The other program does get the drop.
  Seen 3 times of 3 with `XWinQtTest --services-child source` and `text-target`. Drops within WED return the right value.
- **Cause, by reading Qt 6.12.1:** `draggingSession:endedAtPoint:operation:` in `qnsview_dragging.mm` takes over the operation only if no drag
  of its own is running, and `QCocoaDrag::drag` clears that only after the drag has ended. So the answer of the other program is lost.
- **Choice:** leave it. The only caller is `WED_DoDragSelection`, and `WED_PropertyTable::DoDrag` ignores its result.
- **Reverse:** correct the condition in Qt, or read the operation from the drag session in our own code. Needed as soon as a caller uses the result,
  for example to delete what was moved.

# Decision log

One entry per open choice: question, options, choice, reason, how to reverse.

Entries 1, 4, 5 and 18 describe the time with both toolkits, up to the tag `qt-last-dual-toolkit`.

## C1. `GATEWAY_IMPORT_MODE` is 0 on `poc/qt` (2026-12-23, coordinator; approved by the maintainer)

- **Question:** `poc/qt` inherited 1 from 9d8b656a2; `master` has 0. With 1, exports skip validation and a pack export
  can change the open document. Five checks of `test_phase3.py` failed on Windows and Mac with 1, none with 0.
- **Choice:** 0, in its own commit (5f471cf57). `wed_270_release` still has 1; that is the maintainer's to decide.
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

## C4. Window placement may follow the platform (2026-12-23, the maintainer)

- **Question:** must window size, position and zoom rules stay exactly as in the native versions?
- **Choice:** no. Minor changes are fine, especially towards what is native on each platform.
- **Still required:** windows are always reachable on a screen, and an unknown position (Wayland) never overwrites the one
  stored in a scenery file.

## C5. Local builds come before CI (2026-12-23, the maintainer)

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
- **On macOS the first click in an inactive window also acts, as Qt does by default** (the maintainer). Native WED only activates the window.
- **A gesture ends when its window or the application becomes inactive**, because the release may never arrive.
  Reverse: `XWinQtImpl::event` and the application state handler.
- **On macOS a trackpad zooms and scrolls at about half of native's speed**, on purpose: 20 pixels are one step, as for a line of a
  mouse wheel. **It stays that way** (the maintainer, 2026-12-24): on a real trackpad, next to native, Qt feels more natural. That covers only the feel of
  the speed, by comparison, not a slowly turned mouse wheel. Reverse: `kPixelsPerNotch` in `XWin.qt.cpp`.

## 10. Glyph advances come from the logical font size (2026-12-23, Task 8)

- **Options:** divide the advances of the enlarged font by the scale, or load them at the logical size.
- **Choice:** the logical size, because otherwise the layout depends on the screen. Letter spacing is rounded as at scale 1.
- **Reverse:** `GUI_Fonts.cpp`, where the atlas is made.

## 11. Timers, clipboard and drags (2026-12-23, Task 10)

- **Copy instead of move in a drag:** if both are allowed, Option on the Mac and Control elsewhere ask for a copy; otherwise the pane
  chooses. Native Windows passes on only what the keys say, so nothing without a key. Reverse: `RecommendedDragOp`.
- **A sideways wheel no longer zooms** the map, the 3D preview, the texture editor and the library preview. This holds for native
  WED too, as the brief doesn't limit it to Qt, but not on Linux: `XWin.lin.cpp` reports every wheel event as a vertical one, so there it still
  zooms, in ObjView too. Reverse: the first line of the four `ScrollWheel` functions.
- **Line ends on Windows:** text from other programs arrives with `\n` instead of `\r\n`. Qt does this; WED's own copies keep theirs
  within one WED. Reverse: read `CF_UNICODETEXT` directly.
- **A hierarchy drag from a second WED, or from another document, is refused.** Otherwise WED takes it for a drag of its own and moves
  the objects that are selected in the document under the mouse (Task 14 for documents; native Linux WED does nothing there).
  Copy and paste between two WEDs works as before. Reverse: `ours` in `XWinQtDragData`.
- **A pane that calls a finished move a copy** (`GUI_Pane.h`; the hierarchy does) counts as a move for the sender if that offers no
  copy. If the sender only offers a copy, it never hears "move". Reverse: the end of `XWinQtImpl::DataDrag`.
- **On X11, Escape during a drag can end in a drop**, seen under KWin's Xwayland: KWin keeps the key to itself, so Qt goes on until the
  button is released. This is not ours; nothing done about it. On Wayland Escape works.
- **Waiting deletions** are tried every 0.05 s while a gesture or nested loop runs. Reverse: `GUI_DestroyableTask::TimerFired`.

## 12. OpenGL windows (2026-12-23, Task 7)

- **Tests at another scale:** `SetPixelScaleForTest` gives the widget a real framebuffer of that scale. Reverse: `metric()` in
  `XWinGL.qt.cpp`.
- **`GLDraw` doesn't run inside Qt's own resize.** That frame is only cleared, and a real one follows. Reverse: `resizeEvent` in
  `XWinGL.qt.cpp`.
- **Before a window is ready** it shows the palette's window colour. Reverse: the end of `paintGL`.
- **The shared context becomes current after `~QWidget`**, through `XWinQtLast`, the first base class of `XWinQtImpl`; the signal
  `destroyed` comes too early. Reverse: remove that base class and find another moment after `~QWidget`.
- **`WEDQtTest` compiles WED's sources a second time**, so that WED itself stays without test code. Reverse: make a library of them
  in `cmake/WED.cmake`.
- **A screenshot reads only what the framebuffer has** and repeats its last row and column, as Qt can round to a pixel less.
  Reverse: the capture in `GUI_Window::GLDraw`.
- **One constructor for `GUI_Application` with Qt**, on all platforms. Reverse: `GUI_Application.h`.
- **Alpha is set to 1 after every frame**, or Wayland shows what is behind the window (Task 13). Reverse: the end of the drawing part
  of `paintGL`.

## 13. Menus and commands (2026-12-24, Task 9)

- **"Emoji & Symbols" and "Start Dictation" are missing on the Mac**, and Ctrl+Cmd+Space with them. AppKit added copies of them to the
  Edit menu for every window. Reverse: the two `NSDisabled...` keys in `XQtApp.qt.cpp`.
- **Differences from native on the Mac that stay:** "Preferences..." instead of "Settings…"; titles on the start window and About; an
  active minimise button on About; centred windows sit lower; no Window menu; a separator at the end of Help. Reverse: each by itself,
  in `XQtMenus.qt.cpp` and the constructors of the windows.
- **The active 3D preview takes its own three commands, and About, Preferences and Quit.** All others are refused, as
  `HandleCommand` always did. Reverse: `WED_MapPreviewWindow::CanHandleCommand`.
- **A refused Ctrl+arrow goes on as a key only in the 3D preview**, which moves with it. Elsewhere it would change the selection.
  Reverse: `XWin::WantsRefusedArrows`.
- **The 3D preview has no input method**, because Plasma's takes held keys such as period to offer accents. All other windows keep theirs.
  Reverse: `XWin::HasTextInput`.
- **Ctrl+`[` on a keyboard without that key:** the key at that place on Windows, as natively; Qt's way elsewhere. Reverse: `KeyForChar`
  in `XQtMenus.qt.cpp`.
- **Shortcuts from the keypad** work as Qt does it. Reverse: ignore them in the action's shortcut event.
- **Dark menus and a taller menu bar** than native are kept. Reverse: force the light colour scheme at start-up, one call.

## 14. File pickers and alerts (2026-12-23, Task 11)

All in `src/Utils/PlatformUtils.qt.cpp`, which is also where to reverse them.

- **No file filters:** no platform used `inID`.
- **Where the native versions disagree:** Escape and the close box always cancel; the buttons read Save, Discard and Cancel; the
  button of a picker has the caller's text; saving over a file asks first.
- **On cancel the buffer is emptied**, as two callers use it without looking at the result. The Mac left it alone.
- **A path that doesn't fit** gives 0 and an alert. Natively it was cut off and returned as valid.
- **A suggested file name isn't shown**, as on every platform before. On the Mac the name field is therefore empty instead of
  "Untitled".
- **Without a `QApplication`, on another thread or while WED quits**, an alert only goes to the log and stderr, and questions are
  cancelled. Inside `GLDraw` on the Mac: see 22.
- **Qt remembers the last folder in its own settings**, shared with the user's other Qt programs.

## 15. WED on Qt (2026-12-24, Task 12)

- **A document without a saved size opens maximized** and stays so. Reverse: `WED_DocumentWindow`'s constructor.
- **On Wayland the window position is neither used nor stored;** the file keeps what another system stored. Reverse:
  `HasKnownPosition`.
- **Closed dialogs are destroyed**, form windows only with Qt. Reverse: `GUI_FormWindow::Closed`.
- **Closing the window drops text in an open table cell**, without counting it as a change. From reading the code native Windows does
  the same; no baseline for it is recorded. Reverse: end the edit in `WED_DocumentWindow::Closed`.
- **Linux takes the window icon from `WED_icon.png`**, Windows from the .rc file. Reverse: `XQt_SetIcon`.
- **On Linux a signal ends WED with that signal**, not with exit code 0; no temp-file clean-up and no log flush then. Reverse:
  `Initializer::_handle_signal`.
- **Menus and dialogs look as Qt draws them.** Reverse: a style or colour scheme at start-up.

## 16. XGrinder and ObjView (2026-12-24, Task 13)

- **Their menus don't use `XMenuModel`**, as they have no shortcuts, command numbers or states. Reverse: `XWinTools.qt.cpp`.
- **ObjView takes texture ids from `glGenTextures`**, natively too. Counting from 1 could hit a texture of Qt. Reverse: ObjView's
  texture loading.
- **Files given as arguments to ObjView open on every platform**, natively only on the Mac; no empty window next to them. XGrinder
  ignores arguments, as before. Reverse: `main` in `ViewObj.cpp`.
- **Closing ObjView's last window ends it** on every platform. Reverse: `XQt_QuitAfterLastWindow`.
- **XGrinder's text has the system's colours**, so it is light on dark in dark mode. Reverse: `PaintText` in `XWinTools.qt.cpp`.
- **ObjView ignores a sideways wheel.** Reverse: its `MouseWheel` in `ViewObj.cpp`.
- **ObjView is built with `OBJVIEW=1` on every platform**, which gives it UTF-8 paths on Windows, natively too. Reverse:
  `cmake/ObjView.cmake`.

## 17. The Qt job for macOS uses Xcode 26.3 on `macos-15` (2026-12-24, Mac)

- **Options:** Xcode 26 on `macos-15`; the `macos-26` image; building Qt from source with the 15.5 SDK.
- **Reason:** the smallest change, the same compiler version as in the profile, and the programs still run on a system older than the
  SDK.
- **Side effect, not checked:** programs linked with SDK 26 get the new look of macOS 26 there, unlike the native WED from CI (SDK 15.5).
- **Reverse:** the step "Use Xcode 26".

## 18. Licence notices (2026-12-24, Task 17)

- **Qt's third-party parts are listed by library, not by object file.** Options: only what the map proves; everything Qt names for a
  linked library; everything in Qt. Reason: the map can't show code that is compiled into Qt's own objects, and an entry too many does
  less harm than one missing. Reverse: `list_qt_parts` in `scripts/list_linked_licenses.py`.
- **Microsoft's static libraries have an entry without a licence text.** Options: leave them out; name them without a text; copy a text
  of Microsoft's. Reason: the file should name what is linked; which text applies is question 9 in `reports/task-17.md`. Reverse:
  `microsoft_entry` in `scripts/write_license_notices.py`, then run it again for Windows.
- **The Qt downloads get the notices file through `results/`.** Options: the path list of "Upload the results", which all six jobs share;
  a copy into `results/` in the Qt jobs. Reason: the native downloads stay as they are. Reverse: one line in "Show the probe results" in
  `build_qt.yml`.
- **`bundle.sh` learns from `WED_TOOLKIT` that a build uses Qt.** Options: the variable that `cmake.sh` already uses; a new argument;
  looking into the program. Reason: the arguments stay as they are, and native packages can't change by accident. Reverse: the `if`
  before "cd" in `scripts/bundle.sh`.

## 19. On macOS a drag that another program takes returns "none" (2026-12-24, Task 16, coordinator)

- **Difference:** `XWin::StartDrag` returns 0 when another program takes the drop, and Linux returns 1. The other program does get the drop.
  Seen 3 times of 3 with `XWinQtTest --services-child source` and `text-target`. Drops within WED return the right value.
- **Cause, by reading Qt 6.12.1:** `draggingSession:endedAtPoint:operation:` in `qnsview_dragging.mm` takes over the operation only if no drag
  of its own is running, and `QCocoaDrag::drag` clears that only after the drag has ended. So the answer of the other program is lost.
- **Choice:** leave it. The only caller is `WED_DoDragSelection`, and `WED_PropertyTable::DoDrag` ignores its result.
- **Reverse:** correct the condition in Qt, or read the operation from the drag session in our own code. Needed as soon as a caller uses the result,
  for example to delete what was moved.

## 20. Popups on macOS open in Qt's way (2026-12-24, Task 16, coordinator)

- **Difference:** the arrow keys start at the top of the list, native starts at the current item. Near the bottom of the screen Qt moves the whole list
  up, so the current item is no longer under the pointer; native scrolls the list.
- **Cause:** `XWin::TrackPopupModel` gives Qt the current item with `menu.exec(pos, at)`. That sets only the position, not the active item. That Qt then
  fits the menu on the screen is inferred.
- **Choice:** leave it. It is Qt's own behaviour, the item under the pointer is the one that is set, and a quick click sets nothing.
- **Reverse:** for the arrow keys probably `menu.setActiveAction(at)`, not tried. The position needs a menu of our own, or fewer items.

## 21. Qt says what a double-click is (2026-12-24, asked for by the maintainer)

- **Before:** tables and create tools compared the time at which WED handled two clicks with the system's double-click time, and allowed 3 pixels.
- **Choice:** take Qt's answer, `XWin::IsDoubleClick()`. It goes by the times of the events and the system's settings. It holds only inside the
  `ClickDown` for that press, so `ClickDown` needs no new parameter. Tables still want both clicks in the same cell.
- **Except when the table or tool didn't get the first press.** That needs two rules:
  - Popups that WED draws itself (lines, lights, signs, roads) close on a press that `ClickDown` does get. So presses are numbered, and
    `GUI_Pane::IsDoubleClickNow(io_press)` wants the caller to have got the one before.
  - Presses that never reach `ClickDown` have no number: one that closed a menu or was blocked by a dialog. So `XWinQtImpl::Press` remembers
    the button and event time of the last press it accepted, and the double-click counts only if that one was recent enough.
- **Not taken:** comparing the place with the last point of the tool. A double-click on the first point closes the shape with its first press,
  so the place must outlive the shape, and then an old place could swallow a click.
- **Stays as it is:** where Qt passes on the press that closed a system popup (Windows), that press adds a point. A quick second click adds
  another one at the same spot and the shape stays open, if Qt calls it an ordinary press. Native does the same for slower clicks.
- **Different now:** the third of three quick clicks is an ordinary click. The distance is Qt's, usually 5 pixels, so a first point dragged less than
  that still counts as clicked.
- **Not taken:** a parameter for `ClickDown` and `MouseDown`: it would change every pane, native too.
- `GUI_DoubleClickTime()` stays only for the MCP server, whose clicks don't pass through Qt.
- **Reverse:** remove `IsDoubleClickNow` and `CountPresses`, and take the clock again in `GUI_TextTable::CellMouseDown` and `WED_CreateToolBase::CreationDown`.

## 22. Alerts inside `GLDraw` on macOS are shown by the system (2026-12-24, coordinator)

- **Before:** AppKit suppresses modal dialogs in a frame that it asked for itself. A native alert, which WED uses, was lost: only the log
  had it. Qt's own dialog made the program spin forever (`alertInDraw` in CI). So did a native alert whose text looks like rich text, as Qt
  then shows its own. All seen on macOS 27.2; AppKit's message is in `docs/knowledge/gui-framework.md`.
- **Possible, not seen:** the alert of a failed assert contains the C++ condition, and one with `<` and a later `>` may look like rich text.
- **Choice:** while `GLDraw` runs, `DoUserAlert` uses `CFUserNotificationDisplayAlert`. It blocks, which a failed assert needs: its handler
  throws after the alert, and on the Mac that ends WED. Questions and file pickers in there count as cancelled, as while quitting.
- **In every frame**, not only in those that AppKit asks for: `GLDraw` can't tell them apart.
- **Different from other alerts:** it looks like an alert of the system, has no parent window, and WED's windows stand still until OK.
- **Not taken:** showing the alert after the frame. A failed assert would end WED before that.
- **Reverse:** `ShowSystemAlert` and the two `drawing` conditions in `PlatformUtils.qt.cpp`.

## 23. The native code is removed although some checks are open (2026-12-24, gaps accepted by the maintainer, recorded by the coordinator)

- **Question:** the rule in `verification.md` wants every check of mouse, popups, drags, keyboard, close, quit and save to pass on every platform first. Some
  need a person, another machine or a logout.
- **Choice:** remove it, in d6d6eb5c1. The last version with both toolkits is the tag `qt-last-dual-toolkit` (37ed32074).
- **Accepted by the maintainer on 2026-12-24**, the open gaps that he was told about:
  - logout with unsaved documents
  - "Close all windows" on the taskbar
  - other keyboard layouts
  - Escape during a drag on X11
  - the wheel on X11, a fault in Qt
  - the feel of the trackpad
- The coordinator judged the remaining condition of the rule met.
- **Not covered by this acceptance:** the keys that were never sent as real input on the Mac: Shift+Cmd+Q, Shift+Cmd+/ and Ctrl+arrow. They are still
  unverified, and their rows in `verification.md` say so.
- **Reverse:** `git revert -m 2 d6d6eb5c1`, or start a branch at the tag. At 5be78c750 the revert conflicts only in
  `Building.md` and `docs/knowledge/log.md` (tried without committing). Then build and test all three systems with both toolkits again.

## 24. We correct Qt's window id for EGL on X11 (2026-12-24, Task 18)

- **Before:** on X11 with NVIDIA's driver all OpenGL windows were black. `QXcbEglWindow::create()` in Qt 6.12.1 gives
  `eglCreatePlatformWindowSurfaceEXT` a pointer to its 32-bit window id, but `EGL_EXT_platform_x11` wants one to a `Window`, which has 64 bits.
  NVIDIA reads the next field too and answers `EGL_BAD_NATIVE_WINDOW`; Qt doesn't check. Native drew normally there, through GLX.
- **Choice:** the linker sends calls of `eglGetProcAddress` to us (`--wrap` in `cmake/Qt.cmake`). On X11 `XQtPlugins.qt.cpp` then hands out a
  function that passes a 64-bit id. Qt itself stays unpatched. Mesa takes this path too.
- **Not taken:** GLX. Our GLEW is built for EGL (`glewInit` returns 1 with GLX), and it would change Mesa as well.
- **Not covered by a test:** ours read WED's own picture. One that reads the window from the X server (`XGetImage`) on NVIDIA would notice.
- **Reverse:** remove the `--wrap` line and the last `#if LIN` block with its includes. Do that once Qt fixes it; look at each Qt update.

## 25. Qt on Linux is built with D-Bus (2026-12-25, asked for by the maintainer)

- **Before:** WED's menus and dialogs were always light on Linux. Qt's KDE theme, and what asks the desktop portal, only exist with D-Bus, which
  conan-center's recipe leaves out.
- **Choice:** `with_dbus` in `conanfile.py`, Linux only. Now Qt's part follows the desktop's colours, also when they change while WED runs. WED's own panes keep
  theirs. The style stays Fusion.
- **libdbus is linked statically**, as the recipe has it, so the programs need nothing new from the system. They start without a session bus: with the
  same colours on KDE, but a warning on stderr, and changes are not followed. GNOME's theme also warns if there
  is a bus but no portal. We use libdbus under the AFL-2.1.
- **Two things that would come along are off** (`disabled_features`):
  - The portal for dropped files. When a program offers it, as Dolphin does, Qt 6.12 waits 10 ms for its answer and then finds no files. Read in Qt's
    code, not tried.
  - Accessibility over AT-SPI. Qt includes it only if the machine that compiles has the headers, so builds would differ. We didn't have it before.
    So screen readers still can't read WED's menus and dialogs on Linux: a known gap.
- **Changed by decision 260:** the workaround for GNOME, the name `ReplaceOldKDEColors` (now `TakeColorsOfStyle`), and the file dialogs.
- **A fault in Qt 6.12.1 is worked around:** on GNOME the answer "dark" arrives after Qt has made its colours, and Qt keeps the old ones. `XQt_Init` makes it drop
  them, on each change. No automatic test covers this; checked by hand on GNOME 51, on Wayland and Xwayland, at start-up and while WED runs.
- **KDE without colours in its settings**, as when nobody ever chose a scheme: Qt has fixed light colours for that, even if the name of the scheme is dark. We take
  Fusion's instead, light or dark by the name, light without one. We recognise Qt's by their values; reading KDE's files ourselves would repeat Qt's search.
  The test `followsTheColoursOfKDE` checks the colours at start-up only; changes while WED runs were checked by hand.
- **No global menu bar for any of our programs.** WED had that already. XGrinder would now have lost its menu to one.
- **Different on KDE**, besides colours:
  - Menus and dialogs use KDE's font, with the usual settings 10 points instead of 9, so they are larger.
  - In questions with three buttons the first two change places: "New, Old, Cancel" for the pavement. Return still means the same button.
    Save, Discard, Cancel stays.
  - Qt also follows KDE's settings for the double-click time, drag distance, wheel lines, cursor blinking and single click in file dialogs.
- **Links to help pages now go through the portal**, on every desktop that has one, and Qt waits for its answer. A portal that hangs can freeze WED for a while:
  about 25 seconds, D-Bus's usual limit (inferred, not tried).
- **The same as before:** file dialogs are Qt's own, not the portal's. Title bars, start-up time.
- **Not nice in the dark:** the file dialog's arrows are black, on KDE and on GNOME, as their pictures don't change with the colours.
- **Reverse:** remove the two options in `conanfile.py`, `dbus` and `pkgconf/2.1.0` in `conan/qt.lock`, the `colorSchemeChanged` part in `XQt_Init`, `ReplaceOldKDEColors`, and the test
  `followsTheColoursOfKDE`; then write the notices again. Only light: `setColorScheme(Qt::ColorScheme::Light)` at start-up instead.

## 260. File pickers on Linux are the desktop's own (2026-12-29, asked for by the maintainer)

- **Before:** Qt's own file dialog on every desktop, as Qt's themes for KDE and GNOME have none.
- **Choice:** Qt's theme plugin `xdgdesktopportal`, which was in our Qt package already. File pickers then come from the desktop's portal: KDE's on KDE, GNOME's on GNOME.
  All else is still that of Qt's theme for the desktop, and widgets are still drawn by Fusion. `XQt_Init` sets `QT_QPA_PLATFORMTHEME` only if the user hasn't, and
  removes it again, so that programs which WED starts don't get it.
- **Colours:** at start-up GNOME's light or dark is now right without help. The old workaround for changes, `setColorScheme`, does nothing with this theme. Now one
  function, `TakeColorsOfStyle`, does it for GNOME and for KDE without colours in its settings. With the latter the portal says light or dark, no longer the name.
- **A portal that ends while its picker is open**, or loses its name to another: Qt would wait for ever, and WED hang. `ExecFileDialog` ends that.
- **A portal that answers before Qt listens,** as KDE's does if its backend is gone: the same, and Qt's own dialog comes. WED asks the portal if its request is still open, as the answer can be that to another one.
- **A portal that can't show its picker** (it refuses, its backend fails, it ends, or it "accepts" without a file): a line in the log, and Qt's own dialog instead. Else "Choose X-Plane
  folder" would do nothing, without a word. We can't tell this from a user who closes the picker, except by the time: half a second. A failure that takes longer counts as cancelled.
- **Qt's own dialog from the start**, all else as before:
  - without a portal, or with one before version 3 of its file chooser, which can't pick folders;
  - with a portal that doesn't answer within 2 seconds. `XQt_Init` asks first, as Qt itself would wait for 25 seconds at each start;
  - over `ssh -X` (`SSH_CONNECTION`), where the picker could open on the screen of the other machine;
  - if the user has set `QT_QPA_PLATFORMTHEME`, as many have for `qt6ct`, `qt5ct` or `gtk3`. Our static Qt has none of those, so it then takes its own theme for the desktop.
- **Tests:** `test_portal.cpp`, with a portal of its own. KDE's real portal was tried by hand on a virtual display: open, folder and save, the start folder, and each part of the portal
  killed while the picker is open. A real GNOME still has to be looked at by hand.
- **Not taken:** Breeze for the widgets. A static Qt can't load the system's, and to build it in needs a good part of KDE's libraries.
- **Reverse:** the plugin in `cmake/Qt.cmake` and `XQtPlugins.qt.cpp`, the variable and `PortalAnswers` in `XQtApp.qt.cpp`, `ExecFileDialog` and `test_portal.cpp`. `TakeColorsOfStyle` works without the plugin too.

# Qt Widgets Part 11: Cleanup Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Nothing is left in the code that only the old controls needed, the developer articles and the user manual describe WED as it is now, and the branch is reviewed and ready for the maintainer's check on Windows and macOS.

**Architecture:** No new design. `GUI_Pane` and `GUI_Window` stay as the host of the map and of the 3D preview, but lose what only controls used. `XWin` loses the calls behind it. The long article on the GUI is split in two.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts, Markdown, Python for the link check.

**Spec:** part 11 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` and all about part 11 and "tasks of their own" in `docs/superpowers/qt-widgets/slice-report.md`.

**State of the earlier parts:** when this was written, parts 1-4 and 7 were built, 5 mostly, and 6, 8, 9 and 10 only planned. The lists below are what will be left by those plans. Check each entry in the code first.

## Global Constraints

The maintainer's words, binding:
- "one of the goals is to remove local UI logic, and move towards idiomatic qt code in the UI layers. This new tasks is an example of that, if there are more opportunities like it, take them!"
- Qt's default behaviour over workarounds that mimic the old WED. Differences are logged, not avoided. Real bugs (crash, lost work, wrong output) are fixed.
- Panels hidden and shown as in the JetBrains IDEs, with the strip that exists.
- "as long as the preview location gets fixed": the preview stays under the library, no wasted room.
- Good looks matter. Fusion stays on Linux. Palette roles, no fixed colours, no assumed text size.
- "you can keep going, no need to stop for my review in between": no stops for approval. Choices go into `docs/superpowers/qt-widgets/decisions.md`, with how to reverse them.
- Gateway: "Importing an airport is fine, just make sure not to submit any new versions". Never submit, never use credentials.

Rules for the code:
- Branch `feat/qt_widgets`. No push, no rebase, nothing to `master`. One commit per task, or more. WED builds and works after each.
- Qt headers only in `*.qt.h` and `*.qt.cpp`; other headers may forward-declare Qt classes. No `Q_OBJECT` in `src/`: connect with lambdas. So `qobject_cast` and `findChild` don't compile for our own widget classes: use `dynamic_cast`.
- Link only Qt Core, Gui, Widgets, OpenGL, OpenGLWidgets.
- `earth.wed.xml` keeps its format. One user action is one undo step. **Tool options aren't document data: changing one makes no undo step and doesn't make the document dirty.** The prefs keys `map_<tool>_<property>` stay.
- No `WED_Thing *` is kept across a command: IDs, and a fresh `Fetch`, which can return null.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`: `XWinQtKeep` round Qt code that calls WED, then a check of `owner`; `XWinQtLoop` round what runs an event loop.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Unrelated bugs go into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages.
- Read first: `docs/knowledge/wed-design-principles.md`, `wed-object-model.md`, `wed-entities.md`, `wed-ui-panes.md`, `gui-framework.md` ("Qt panels"), `wed-map-and-tce.md`, `wed-mcp.md`.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest name` runs one test, `"name:row"` one row.
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only. No `pkill` or `killall`.
- `W` is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores. `W/baseline-WED` is the old WED, `W/ref2` the parity reference, `W/real-xp` an X-Plane folder with the real library.
- **Go by names, not line numbers.** Numbers and line counts are those of commit d1ba70cb5, before parts 6, 8 and 9. If a named thing isn't there, look with `git log -S`.
- "Both systems" means `wayland` and `x11`. "0 new failures" means compared with a run before your change.

## Review Focus

1. **Code that looks dead on Linux is used on Windows or the Mac, or by ObjView, XGrinder or a test:** it stays. No test here can show a mistake, so Task 1 has a search with a fixed list of places for each name, and the Windows and Mac list begins with "it compiles and links".
2. **A damaged `.agp` in a scenery that the user opens:** WED shows the object as missing, and doesn't crash. `damagedAgp` (Task 3).
3. **A drag in the map, and then a menu command, an undo or a lost release:** still held back until the button is up, after `GUI_Window` lost its trap and drag code. `commandInPlainGestureArrives`, `lostReleaseEndsGesture`, `closeWaitsForGesture` in XWinQtTest and `gestureLeavesNothingBehind` in WEDQtTest must pass unchanged (Task 1).
4. **A link in an article, in the bug list or in CLAUDE.md points to a section that moved:** found by a script, not by readers. `check_links.py` (Task 4).
5. **A picture in the manual shows somebody's name or folder in a title bar:** none does. Task 5 takes them with a neutral path and looks at each.

## Design

**1. `GUI_Pane` and `GUI_Window` shrink, they don't go.** `WED_Map`, `WED_MapPreviewPane` and `WED_TCE` are panes, and handle tools and MCP rely on the host's capture and on commands that wait for the end of a drag. Replacing the host by an `XWinQtCanvas` in the map would touch capture, deferral, timers, MCP's input and all tools, for no gain that a user sees. It belongs to the plan for a new 3D view, if one comes.

**2. What isn't clearly ours to delete is listed, not deleted.** The project's rule: "Do not delete code that looks dead". The files with a decision by the maintainer go (punch list, "Delete dead files"), and what parts 5-10 left without a user. Others go into the punch list for the maintainer to decide.

**3. The manual gets text and pictures for the new window,** in the style it has. No new chapters. Pictures on x-plane.com can't be replaced from here; where one shows an old window, a local picture takes its place.

**4. The article on the GUI has more than 700 lines about two layers.** `gui-framework.md` keeps the framework (`src/GUI`), a new `qt-window-layer.md` gets the Qt side (`src/UI`, `*.qt.cpp`, dialogs, panels). Many links point into it, so a script checks all of them.

### Deferred, by name

| What | Why, and where it is noted |
|---|---|
| Pictures of a folder in the library preview as a `QListView` with thumbnails | New behaviour (drawing thumbnails offscreen, a cache), a plan of its own. Slice report, "Tasks of their own" |
| The 3D preview window in Qt | Has no controls. With the plan for a new 3D view |
| `GUI_PixelScale` as one number for all screens | After part 10 only frames use it, and each sets it before it draws. Punch list, if a second screen shows a fault |
| 29 tool icons as vectors | A designer's work. Only `ToolIcon` in `WED_MapFrame.qt.cpp` changes then |
| "Damaged facades and objects can crash the previews", the damaged layout that hangs, two WEDs started at once, the Wayland entries | Not caused by this port, or not seen by users. They stay in the punch list |
| Keys and commands of the texture editor | If part 9 didn't do it. Punch list |
| `master` in place of `feat/qt_widgets` in `build_qt.yml` | Only when the branch is merged. In the handover |
| Whether `docs/superpowers` goes to `master` | The maintainer's choice at the merge. In the handover |

---

### Task 1: What only controls needed goes from GUI_Pane, GUI_Window and XWin

**Files:**
- Modify: `src/GUI/GUI_Pane.{h,cpp}`, `GUI_Window.{h,cpp}`, `GUI_Clipboard.h`, `GUI_Clipboard.qt.cpp`, `GUI_DrawUtils.{h,cpp}`, `GUI_Fonts.{h,cpp}`, `GUI_Resources.{h,cpp}`, `GUI_Messages.h`; `src/UI/XWin.h`, `XWin.qt.h`, `XWin.qt.cpp`; `test/qt/WEDQtTest.cpp`, `test_xwin.cpp`, `test_menus.cpp`, `test_services.cpp`, `test_xwingl.cpp`

**Candidates.** One group, one commit. In brackets: users that were left at d1ba70cb5 besides classes that parts 6 to 10 delete.

| Group | Names |
|---|---|
| Popups | `GUI_Pane`, `GUI_Window`: `PopupMenu`, `PopupMenuDynamic`. `XWin`: `TrackPopupCommands`, `TrackPopupModel` (tests) |
| Focus trap | `GUI_Pane`: `TrapFocus`, `TrapNotify`, `mTrap`, and the test for it in the mouse code |
| Drag and drop of panes | `GUI_Pane`, `GUI_Window`: `IsDragClick`, `DoDragAndDrop`, `DragEnter`, `DragOver`, `DragScroll`, `DragLeave`, `Drop`, `InternalDrag*`, `DataDrag*`, `DataDrop`. `XWin`: `StartDrag`, `TrackDragClick`, `DataDrag*`. `GUI_Clipboard`: `GUI_DragData`, `GUI_DragData_Adapter`, `GUI_DragPart`. (`WED_ToolUtils`, which part 8 cleans; tests) **Not `XWin`'s file drops:** `DragEnter`, `DragOver`, `DragLeave`, `ReceiveFiles`, which XGrinder and ObjView override; only the functions of these names in `GUI_Pane` go |
| Tool tips and cursors of panes | `GUI_Pane`: `GetHelpTip`, `InternalGetHelpTip`, `GetCursor`, `InternalGetCursor`. `GUI_Window`, `XWin`: `CalcHelpTip`, `HelpTip`, `SetCursorShape`, `gui_Cursor_*` |
| Small things of `GUI_Pane` | `FindByID`, `SetID`, `GetSticky`; `Enable`/`Disable`/`IsEnabled` only if no user is left (`WED_FacadeNode` and `WED_CreatePointTool` have a `Disable` of their own) |
| Drawing | `GUI_DrawCentered`, `GUI_DrawHorizontalStretch`, `GUI_DrawVerticalStretch`, `GUI_PositionRect`; `GUI_TileToST` stays if `GUI_DrawStretched` calls it. `GUI_FitForward`, `GUI_FitReverse`, `GUI_TruncateText`. `GUI_GetImageResourceWidth`, `GUI_GetImageResourceHeight` |
| Messages | constants in `GUI_Messages.h` that nobody sends or hears |

**Stay:** `IsDoubleClickNow` (create tools), `BeginDefer`, `EndDefer` and `PreCommandNotification` (handle tools), `GUI_PlotIcon*`, `GUI_DrawStretched` (library preview), `GUI_GetImageResourceSize` (map layers), `XWin::SetTimerInterval` and `Timer` (ObjView), `PanelButton` (document window), `ReceiveFiles`.

- [ ] **Step 1: For each name, search** `git grep -nw <name> -- src test cmake`, and look at each hit: also in `#if APL`, `#if IBM`, `#if WITHNWLINK`, `ROAD_EDITING`, `.mm` files, ObjView (`src/XPTools/ViewObj.cpp`), XGrinder, `src/OneOffs`. Any use outside of the name's own chain and its tests: it stays, and gets a line in the report. An override without `override` counts: search the name with other parameters, too.
- [ ] **Step 2: Per group: delete** the name, what only it called, and the tests that tested only it. In `test_menus.cpp`, `test_services.cpp` and `test_xwin.cpp` some tests of closing and quitting open a popup or drag only as a nested loop (`closeWaitsForPopup`, `quitWaitsForPopup`, `deleteXWinInPopup`). Their point stays: give them a `QMenu::exec` or `QDrag` in an `XWinQtLoop` of the test, if no other test covers it.
- [ ] **Step 3: Per group: build all targets and run** all tests on both systems. Expected: 0 new failures. The four tests named in Review Focus 3 are unchanged.
- [ ] **Step 4: Commit** per group, for example `Panes don't open popups any more`. Count: `git diff --shortstat` from the first to the last.

---

### Task 2: Dead files

**Files:**
- Delete, decided by the maintainer on 2026-09-25: `src/Utils/CarbonMemMap.h`, `src/Utils/MemIStreamBuf.h`, `src/WEDWindows/WED_GroupCommands.cpp.better`, `src/WEDMap/WED_TerraserverLayer.{h,cpp}` (its include in `WED_MapPane.cpp` goes too)
- **Not deleted, only listed** for the maintainer in the punch list, as they had no user before the port either: `src/WEDMap/WED_UIMeasurements.{h,cpp}` (compiled, 86 lines), `checkbutton.png`, `pushbutton.png`, `radiobutton.png`
- Modify: `cmake/WED.cmake`, `docs/bug-punch-list.md`, articles that name them

- [ ] **Step 1: Search** each file name and class in `src`, `cmake`, `docs`, `scripts`.
- [ ] **Step 2: Pictures and sources without a user after parts 5-10.** List them with a small script: for each file in `src/WEDResources`, is its name in `src/**/*.{cpp,h}`? For each `src/GUI/*.h` and `src/WED*/**/*.h`: does another file include it? For each line in `WED.rc` and `WED.cmake`: is the file there? Names that are put together at run time (search `".png"` and `+ ".png"`) are used. Delete only what parts 5-10 orphaned. Everything else, among it the art sources `map_tools.psd`, `map_tools_blank.png`, `map_tools2_blank.png`, `tce_tools_blank.png`, and the four above, goes as one entry into the punch list for the maintainer.
- [ ] **Step 3: Build all, run all** on both systems. Remove "Delete dead files" from the punch list. **Commit** `Remove files that nothing uses`.

---

### Task 3: Damaged .agp files don't crash WED

**Files:**
- Modify: `src/WEDCore/WED_ResourceMgr.cpp` (`GetAGP`), `docs/bug-punch-list.md`, `docs/knowledge/wed-core-services.md`
- Test: `test/qt/WEDQtTest.cpp`

It is in this plan because opening a document is enough to crash. Details: punch list, "An `.agp` without tiles can crash WED when it is placed, drawn or validated".

- [ ] **Step 1: Write the failing test `damagedAgp`,** one row per file, written into the package's folder: only a header; `TILE_ID` and no tile; `END_CUTS` in a `SUB_GRID` without `CUT_H`; the same without `CUT_V`; `ANCHOR_PT` before the first tile; `CROP_POLY` before it; `OBJ_DRAPED`, `OBJ_GRADED`, `OBJ_SCRAPER`, `OBJ_DELTA`, `FAC` and `FAC_WALLS` before it, a row each; `ROTATION` and nothing else. For each: `GetAGP` is false, also at the second call, and the pointer is null.
  Files that must load, also at the second call: one tile; a `SUB_GRID` without `END_CUTS`; an `OBJ_DRAPED` whose object number is out of range; **the last object of a tile missing on the disk, the first of two missing, and the same for facades;** `#object_wed` before any `OBJECT`. They load without what is missing, and the log names the missing file, not its neighbour.
  Then a document with an object placement of it is drawn, zoomed to it, validated and "Break Apart APG's" is called: no crash.
- [ ] **Step 2: Run it.** Expected: crash or FAIL in most rows. Write down which rows really crash; run it once with AddressSanitizer too, as reads past the end often go well.
- [ ] **Step 3: Implement.** `GetAGP` reads into a local `agp_t`. A line that needs a tile but has none, `END_CUTS` without both kinds of cuts, or no tile at the end: log the file with `LOG_MSG("E/Agp ...")` as its neighbours do, close the file, set `info` to null and return false. **Remember the failure:** an `agp_t` without tiles goes into `mAGP`, and the search at the top returns false for it. The map asks for each object in each frame, and would read the file and write the log each time. An object with a wrong number is still only skipped.
  **Done in part 8 (2026-12-28), with `agpWithMissingObject` and `agpWithMissingFacades`; the rest of this step is still to do:** in `setup_tile`, twice: `o = agp->objs.erase(o)` and then `o->name` in the message, and the same for facades. That reads past the end if it was the last, and else names the wrong one. Log first, then erase. **A healthy `.agp` with one missing object is enough for this.** `#object_wed` calls `obj_paths.back()`: ignore and log it if there is no object yet. No checks in the callers. See that each caller handles false; it does so for a missing file today.
- [ ] **Step 4: Real files.** `GetAGP` also reads `.ags` and `.agb`. A script over the 640 files of X-Plane's own library (567 `.agp`, 52 `.ags`, 21 `.agb`) found none without a tile, and none with one of these faults. Check it with the real function: a loop over the library of `W/real-xp`, before and after, the same number loads. **Never refuse a file that X-Plane ships.**
  **For the punch list, not for this task:** `GetAGP` calls `setup_tile` for the finished tile when the next `TILE` begins, and at the end for all tiles again. So all but the last tile of an `.agp` are moved by their anchor and turned twice. From the source; a fix changes what users see, so it needs a comparison with X-Plane.
- [ ] **Step 5: Run** all on both systems, and the parity run. Remove the punch list entry, add the one above. **Commit** `A damaged .agp no longer crashes WED`.

---

### Task 4: Articles

**Files:**
- Create: `docs/knowledge/qt-window-layer.md`, `scripts/check_links.py`
- Modify: `docs/knowledge/*.md`, `docs/knowledge/index.md`, `docs/bug-punch-list.md`, `CLAUDE.md`, `src/README.txt`

- [ ] **Step 1: `check_links.py`** (Python 3, no packages): for each `[text](path#anchor)` in the files given, or in all `*.md` below `docs/` plus `CLAUDE.md` and `Building.md`: the file exists, and a heading of it gives the anchor by GitHub's rule (lower case; letters, digits, `-`, `_` stay; spaces become `-`; the rest goes; a second equal heading gets `-1`). It skips code blocks and `http`. Exit code 1 and `file:line: target` for each broken one. Run it on the tree now: fix what was broken before, in a commit of its own, `Docs: broken links`.
- [ ] **Step 2: Split.** To `qt-window-layer.md`: "Qt start-up", "Qt OpenGL windows", "Qt panels", "Qt timers, clipboard and drags", "Qt keyboard", "Qt menus", "Qt dialogs", "HiDPI and scaling", "XGrinder and ObjView", "Platform Matrix", "Platform input differences", and the rules above `XWinQtImpl`; also what parts 5-10 added on dialogs, models, delegates, popup editors and `WED_MapFrame`'s places. In `gui-framework.md` stay: panes, capture, deferral, re-entrance, closing, broadcaster, focus, layout, OpenGL state, text, resources. Each begins with "Things That Will Bite You" and links to the other. Move text, don't rewrite it; then remove what is no longer true.
- [ ] **Step 3: What is gone.** `git grep -nE` over `docs/knowledge` and `src/README.txt` for each class and function deleted in parts 5-11 (get them from `git diff --name-status` against the commit before part 5, and from Task 1). A mention stays only as history that explains something. Look at these with care: `wed-ui-panes.md` (window assembly, cell editors, "own text fields"), `wed-map-and-tce.md` (ownership, recipe for a tool, zoomer), `wed-entities.md` (what shows a property), `wed-design-principles.md` rule 8 (layers), `wed-validation.md` and `wed-import-export.md` (dialogs), `wed-mcp.md` (which tools reach widgets).
- [ ] **Step 4: Index.** Source map: number of files per directory, no OGLE, `UI` and the Qt files to the new article; the concept index to the new places. `log.md`: one entry.
- [ ] **Step 5: Check.** `python3 scripts/check_links.py`: exit 0. Read both articles once from the top as a newcomer. **Commit** `Docs: the window layer has an article of its own`.

---

### Task 5: User manual

**Files:**
- Modify: `src/WEDDocs/index.markdown`, pictures below `src/WEDDocs/images/`

**What is out of date,** by chapter of `index.markdown`:

| Chapter | Text | Picture |
|---|---|---|
| Introduction and Setup (first start) | buttons of the start window | `New_20/Uninitialized.png` |
| The Scenery Package List | columns, buttons, rename, double-click | `New_20/LibraryChooser.png` |
| The WED Scenery Editing Window | list of parts; "All panes are user adjustable", side panes that open by hovering: now panels with strips, that float and close | `New_20/MapWindow.jpg`, with a clickable map in pixels of the picture |
| The Map Pane | tilt buttons; no scrollbar: how to move the map; Escape in a panel, then a tool's letter | |
| The Toolbar | two tools have number 25; the keys of Boundary (B), Airport Beacon (E), Windsock (W), Tower Viewpoint (A) are missing; so are Shapes and Roads, if this WED has them | `New_20/map_tools.jpg`, with numbers |
| The Tool Defaults Pane | options are always open; ">>" in a narrow window | |
| The Library Pane, The Library Preview Pane | tree, search, right drag, variant button | |
| The Hierarchy Pane | search, drag, rename | picture on x-plane.com |
| The Attributes Pane, The Editing Tabs | short names of the modes, "apply to all" with Ctrl or Alt | `intro/editing_tabs.png` |
| The Taxi Sign Editor (two places) | palette, front and back, keys | `intro/taxi_sign_editor.png` |
| Preferences | | `New_20/PreferencesWindow.jpg` |
| Creating a package, an airport, metadata | | `intro/new-package.jpg`, `updates/editing_airport.png`, `updates/metadata.png`, `updates/current_airport.jpg` |
| Importing, validating, submitting | dialogs of part 6 | none |
| Menu Reference | against the real menus: Restore Frames, the map modes, "Undo ... not available for text editing" (it is now), "Change X-System Folder" | |

One picture link was broken before: `![...][images/updates/current_airport.jpg]` has the wrong brackets.

- [ ] **Step 1: List the menus** with MCP's list of commands, or from `WED_Menus.cpp`, and compare with the Menu Reference line by line. Read each chapter above beside the running WED.
- [ ] **Step 2: Pictures.** On the virtual display, light, scale 1, at 1366x800 where a whole window is shown. Package and folders with neutral names ("Demo Airport") below `/tmp/X-Plane 12`, because the title bar shows the whole path. The example airport is made in WED, or imported from the Gateway (reading only). The same file names, but `.png` where a new one isn't a photograph; delete a picture that nothing links to any more. Numbers go into the picture of the tools and of the window with a small script, 14 points, white on dark. Each picture is looked at before the commit: no user name, no home folder, nothing cut off.
- [ ] **Step 3: Text.** Same headings, as other pages link to them. New coordinates for `usemap`; its `width` attribute is written wrong (`max-width=`): correct it. No word on "the new Qt version"; the manual describes WED as it is. Name keys for Windows and Linux, and Cmd and Option where the Mac differs.
- [ ] **Step 4: Check.** Each `images/...` in the text exists, each file below `images/` is used or was unused before; internal links exist. `check_links.py` can't do it, as MultiMarkdown makes headings into anchors without dashes: a few lines of Python by hand, not committed. If `multimarkdown` isn't installed here, say so in the report; don't install it.
- [ ] **Step 5:** **Commit** `Manual: the new window`.

---

### Task 6: Split WEDQtTest.cpp, and make its tests cheaper

Asked for by the maintainer: when the file is split, look too for tests that can be removed or packed together, so that a run takes less time **without losing coverage**.

**Files:** `test/qt/WEDQtTest.cpp` (about 29,000 lines) and new files beside it; `cmake/` where the target is; `test/qt/run_wed_tests.py`, `run_wed_tests_here.py` if they need it; `docs/knowledge/gui-framework.md`, `CLAUDE.md` where they describe the tests.

- [ ] **Step 1: Split, and nothing else.** One file per area (documents and saving; import and export; DSF; Gateway; hierarchy; properties and signs; texture editor; library and preview; validation; panels and windows; keys, menus and commands; MCP), shared helpers in a header. No test changes in this commit. The list of tests with their rows (`-datatags`) is the same before and after; both systems pass. One test can still be named on the command line, and the runner still spreads the tests over its parts.
- [ ] **Step 2: Measure.** Time per function and per row, from the median of three quiet runs per system: what is setup (a new document, opening a window, waiting) and what is the check itself. The table goes into the report.
- [ ] **Step 3: A list of candidates,** before anything is changed. For each: what it checks, which test covers the same (function and row, not "covered elsewhere"), and the seconds gained. Kinds:
  - the same path through the code as another test, or a row that differs in nothing the code looks at: remove;
  - several tests that each open a document for one short check: one test with one document, where each check still names itself if it fails and doesn't depend on what the one before left behind;
  - a row for each member of a list where the code treats all alike: a few members in WED, all of them in a test without a window;
  - fixed waits and long timeouts that a passing test sits out: wait for the event;
  - the same behaviour tested here and in `XWinQtTest`: keep the cheaper one, unless WED's own code is in between.
- [ ] **Step 4: Prove that coverage stays.** Line and branch coverage of `src/` (gcov or llvm-cov, build folder of its own) before and after: no line or branch that was covered is lost, or the report names it with the reason. Coverage doesn't show whether a result is still checked, so for each removed or merged test also break the code it guarded (one small change, not committed) and see that a remaining test fails.
- [ ] **Step 5: Not to be touched for the sake of time:** tests that guard users' files (saving, backups, damaged files, export that breaks off), undo, and tests of a fault that was once there, unless another test demonstrably fails for the same fault. In doubt the test stays.
- [ ] **Step 6: Full runs** on both systems, and CI on all three. Report: tests, rows, lines and duration, before and after, per system. **Commit** in steps: the split, then one commit per area.

---

### Task 7: Full run, review, handover

**Files:** `docs/superpowers/qt-widgets/{slice-report,decisions}.md`, `docs/superpowers/plans/2026-12-24-qt-widgets.md`, `docs/bug-punch-list.md`

- [ ] **Step 1: Everything from scratch.** All targets (`WED`, `DSFTool`, `DDSTool`, `ObjView`, `XGrinder`, tests) with `--clean-first`: no new warnings. `XWinQtTest` and `WEDQtTest` on both systems, phases 1-3, `test/licenses`. Parity against `W/ref2` with the default layout and with all panels closed: no difference in documents. ObjView opens an `.obj`, XGrinder converts a picture. The results go into a table as in the slice report.
- [ ] **Step 2: AddressSanitizer** once for both test programs, in a build folder of your own below `W`; see part 10, Task 12, Step 2. No report that isn't known.
- [ ] **Step 3: Weight.** Size of the program, time to start, time to open the largest scenery in `W/real-xp`, frames while dragging, against `W/baseline-WED`. More than 10 % worse: explain or fix.
- [ ] **Step 4: Review of the whole branch** by a fresh pair of eyes: `git diff $(git merge-base master HEAD)..HEAD`, by area (window layer; dialogs; library; hierarchy; properties; map frame; tests; build). Look for: a `WED_Thing *` kept across a command; WED called from Qt without `XWinQtKeep`; loops without `XWinQtLoop`; two undo steps for one action; `earth.wed.xml` or prefs keys changed (then `doc/xml_compatibility`); Qt headers in plain headers; fixed colours and sizes; private paths and names in files **and commit messages**; platform code never compiled here. Fix what is wrong, each with a test. The rest goes into the punch list.
- [ ] **Step 5: Decisions,** from the next free number: host stays; what was listed and not deleted; the split of the article.
- [ ] **Step 6: Report and main plan.** Part 11 done. Table with lines added and removed per part from `git diff --shortstat`. The slice report's open points: each done, or in the punch list, or in "Deferred, by name".
- [ ] **Step 7: The handover list** below goes into the report, corrected by what parts 5 to 10 really built. The separate lists of the parts go, so that one is left.
- [ ] **Step 8: Commit** `Docs: the Qt port is complete on Linux`. **Don't push.**

## Handover: the check on Windows and macOS

Only Linux was available and nothing was pushed, so the acceptance "full test run on all platforms" is met only with these steps, which need the maintainer.

**How.** Pushing `feat/qt_widgets` starts `.github/workflows/build_qt.yml`, which builds on Windows, macOS and Linux and runs the test programs as far as it does so today. That is the cheapest first step: errors of the compiler and linker show there. Then a person with each system goes through the list, with scratch `--prefs`, `--xsystem` and `--cache` (the user's own cache must stay untouched), never with their own X-Plane folder, and never submits to the Gateway. The next release needs an entry in `src/WEDCore/README.WorldEditor`; "What users notice" of the slice report has the points.

**At the merge.**

- **`build_qt.yml` starts for `master`** instead of `feat/qt_widgets`, and no longer for `poc/qt`. Otherwise nothing builds or tests `master` by itself: `build_wed.yml` starts only for release branches and runs no tests, and the code for Windows and macOS depends on this CI.
- **`docs/superpowers` can't simply be deleted.** The first plan says to remove it before the branch goes to `master`. But the articles in `docs/knowledge`, `docs/bug-punch-list.md` and two comments in `WEDQtTest.cpp` refer to "decision N" or to its paths, in about 180 lines, and `log.md` most of all. Find them with `grep -rnE 'docs/superpowers|[Dd]ecisions? [0-9]+' docs/knowledge docs/bug-punch-list.md test src`. Two ways:
  1. Put the reasons that are still needed into the articles and the punch list, take the references out, and delete the folder. More work, and nothing is left that only this port explains.
  2. Keep the two `decisions.md`, here or next to the articles, and delete plans, specs and reports. The numbers stay valid; paths need a change if the files move. The two logs count on their own, so a number can be in both: say which one is meant.

  Names are out of the folder. Some commit messages of the branch still have them: a squash merge leaves those behind.

**A. Both systems, first**

1. All targets compile and link; each picture named in `WED.rc` exists. `XWinQtTest`, `WEDQtTest`, `test_phase1.py` to `3`. `test_parity.py` against its own older run on that system, on a screen with room for 1750 points. Tests that know sizes of the Linux style may need tolerances: `panelTakesRoomFromContent`, `previewPanel`, `test_library_panel`.
2. The map shows at once after opening, resizing, minimizing, without the old scroller. It was brought back in 2019 on Windows, and for AMD graphics on the Mac, because the map stayed blank.
3. Light and dark, and the change while WED runs: start window, dialogs, strips, tree, table, tool icons, variant and tilt buttons, a selected row in each list with its icons and pictures.
4. 100, 150 and 200 %, and two screens with different scale: move the window, a floating panel, the floating preview and an open popup. Pictures stay sharp, the map doesn't change.
5. Panels: drag by the title to each side, float, close, open by the strip; close the document and open it again. The floating panel is in front of its window. Restore Frames. Float the preview **with nothing selected**: its strip button hides it and shows it again (Qt's source says this could fail, and Linux can't show it).
6. A typed value, or name in the hierarchy, isn't lost by: a click in the map, the strip, a title, a menu, another tool, Ctrl/Cmd+S, the close box, quit, logout.
7. Text fields: undo, cut, copy, paste, select all, by keys and by the Edit menu, act on the text and not on the scenery. With the focus in a tree, undo acts on the scenery.
8. Drag in the tree with a real mouse: between rows, into a folder, scrolling at the edge, Escape, to another document. Nothing disappears.
9. Previews: smooth edges, right drag, wheel and trackpad zoom at the map's speed, hidden and shown again never black. The texture editor too, also on a Retina screen. With an old graphics driver or a virtual machine a picture without smooth edges is fine, none is not; the buttons over the map don't flicker.
10. An input method in the search field, docked and floating; "ä", "é" and Japanese in names, paths and comments. An import from a path that isn't ASCII, a reference image too.
11. Dialogs stay in front of their window, and WED is in front again when they close. The validation list doesn't cover a file picker. The start-up messages appear, and the start window doesn't jump. Popups of sets and signs close with a click outside, also into another window or program, and save once.
12. A narrow window: ">>" opens the second row, and a popup in it works.
13. Escape in each panel, docked and floating, goes to the map, and a tool's letter works then. Cut texts in lists end in "…", or as the system does it. With large text icons and arrows grow.
14. A screen reader: names of tools, options, properties and tree rows are read. Lock, eye and sign pictures have only tool tips.

**B. Windows**

1. Alt and arrows in the start window's menu; Alt+F4 closes only the dialog, and does nothing during an upload; Ctrl+Y and Alt+Backspace in fields.
2. Rename a package that Explorer or X-Plane has open: one alert, the old name stays.
3. Proxy variables reach curl (`nothingLeavesThisComputer`). An upload to a local server: its folder is always `tempXXXXXX` (known), nothing old gets into the zip.
4. Logout with a typed name. Num Lock on and off with the arrows in the sign editor.
5. The style of Windows 11 rounds and colours a selected row in its own way: the marks of the library and the icons are readable.

**C. macOS**

1. The menu bar: all menus with the start window, a document, a dialog and the validation list in front; About, Preferences and Quit from the app menu in each. Commands of the document are grey while a dialog is active. Cmd+Q during an upload.
2. Cmd+X, C, V, A, Z in fields of dialogs, search, table, tool options. Cmd+W with an open list does nothing to the document.
3. Return renames in lists and trees, Cmd+O or Cmd+Down opens. The buttons must do it in any case.
4. Buttons take no focus there: with an open field click a strip button, the variant button, a tool. The value stays. After a list or check box the letters pick tools.
5. Cmd and Option with Return, a check box and a choice apply to all; Option with letters and arrows in the sign editor; a long press for accents; Ctrl+click on locks and in the tree selects and toggles nothing.
6. The first drag of a panel may only float it. Cmd+Z during the drag.
7. Right drag with a mouse, two fingers, and Ctrl with a drag. A slow wheel zooms one step per notch.
8. Dialogs are windows, not sheets. Cmd+. and Esc cancel.

**D. Linux, for completeness:** GNOME, another window manager, real X11 without Xwayland, several screens, input methods other than IBus.

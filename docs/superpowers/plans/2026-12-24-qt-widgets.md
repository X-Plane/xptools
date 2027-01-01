# WED Qt Widgets Implementation Plan (step 2)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace WED's custom GUI code with native Qt controls. Files, commands, shortcuts and undo stay as they are.

**Architecture:** Qt dock panels sit round the old OpenGL area, which gets smaller with each part. A Qt model reads the existing `GUI_TextTableProvider` classes, so the WED logic behind the tables stays. A bridge keeps Qt's focus and the `GUI_Commander` chain together.

**Tech Stack:** C++20, Qt 6.12.1 Widgets, CMake, Conan, QtTest, the MCP parity scripts.

**Spec:** the two design sections below, and `docs/superpowers/specs/2026-12-23-qt-platform-layer-design.md` for the window layer. This plan replaces its rule that steps 1 and 2 ship together.

**What is detailed:** Tasks 1-7 are parts 1-4 and end at your review of the first slice. Parts 5-11 have a scope and an acceptance test only. Each gets its own detailed plan after that review, because the slice will change them.

**Where this goes:** Task 1 commits this file as `docs/superpowers/plans/2026-12-24-qt-widgets.md` on the new branch.

---

## Approved design

- QWidgets for the main window. Keep views thin; logic goes in models and commands that a later QML user interface can also use.
- The property panel stays a table with one column per selected object. An inspector with "Multiple values" comes later.
- Order: a thin slice (the library list), then the dialogs, then the other panels.
- A new branch from `poc/qt`, so that `poc/qt` can still ship on its own.

**Approaches considered**
- *Main window:* QWidgets now (chosen); QML now, which does not go well with the old OpenGL map; a new map renderer first, which delays every visible gain.
- *Order:* slice first (chosen, it tests focus and undo early); dialogs first; the full main window first.

## Calls, not confirmed by the maintainer

- Native style on each platform, with the light or dark mode of the system. The map keeps its colours.
- Standard Qt dock panels, with a layout per user and not per document. No KDDockWidgets.
- The hierarchy starts as a flat Qt table with indents. A true Qt tree can come later.
- ObjView and XGrinder do not change. There is no new map or 3D drawing code.
- In the first slice, the library preview is a fixed 200-pixel column left of the map.
- The library side no longer becomes wider by itself when the mouse moves over a narrow panel.
- The library list starts with "Laminar Library" only, as its filter already says. Today the code of the list starts with all libraries.

## Global Constraints

- Work in the main checkout, on `feat/qt_widgets` from `poc/qt`. Step 1 fixes go to `poc/qt`; merge that in, never rebase or force-push. Do not merge to `master` or release.
- WED must build and run after each task, on Linux, macOS and Windows.
- Link only LGPL Qt modules, static as now: Core, Gui, Widgets, OpenGL, OpenGLWidgets. No KDDockWidgets.
- Qt headers only in `*.qt.h` and `*.qt.cpp`. Other headers may forward-declare `QWidget`.
- The `WED` target has no AUTOMOC: no `Q_OBJECT` in `src/`. Connect with lambdas.
- `earth.wed.xml` keeps its format. `window/*` values that a user did not change stay as stored.
- A command runs only after `DispatchCanHandleCommand` allowed it. No command runs inside a popup, drag or dialog loop.
- Follow the `XWinQtKeep` rules in `src/UI/XWin.qt.h` wherever Qt code calls WED.
- No unrelated bug fixes. Put them in `docs/bug-punch-list.md`.
- Run event tests in a headless session only, and WED only with scratch `--prefs` and `--xsystem`.
- Log open choices in `docs/superpowers/qt-widgets/decisions.md`: question, options, choice, reason, how to reverse.

## Review Focus

1. **A cell editor is open in the old hierarchy and the user clicks the library:** the edit ends as with a click elsewhere today: a name is saved in one undo step, a road or line choice is cancelled (Task 3).
2. **Ctrl+Z, Delete or a letter while the user types in the search field:** only the text changes, never the scenery or the map tool (Task 3).
3. **The document closes while the library panel has the focus:** no crash, and no call into the deleted document (Task 5).
4. **A filter or an opened folder rebuilds a long list:** the scroll position stays (Task 4).
5. **A user closes or floats the panel, then opens another document:** the panel can be restored, and the stored window size stays correct (Task 2).

## File Structure

- `src/UI/XWinPanels.qt.cpp` (new): dock panels, their saved layout, and the size of the window with docks
- `src/UI/XQtPanelKeys.qt.h/.cpp` (new): passes keys that a Qt panel does not use to its window
- `src/GUI/GUI_QtFocus.qt.h/.cpp` (new): the bridge between Qt focus and `GUI_Commander`
- `src/GUI/GUI_TableModel.qt.h/.cpp` (new): Qt model on a `GUI_TextTableProvider`
- `src/GUI/GUI_TableView.qt.h/.cpp` (new): table view and delegate with WED's click and key rules
- `src/WEDLibrary/WED_LibraryPanel.h`, `WED_LibraryPanel.qt.cpp` (new): the library list and its filter
- `src/WEDWindows/WED_DocumentWindow.*`, `src/WEDLibrary/WED_LibraryListAdapter.*`, `src/WEDMCP/WED_MCPToolsMap.cpp`, `cmake/WED.cmake` (changed)
- `WED_LibraryPane.*`, `WED_LibraryFilterBar.*` (deleted in Task 5)

**Test command.** Task 1 adds `test/qt/headless.sh`. `RUN <names>` below means:

```bash
cmake --build build_Release --config Release --target WED WEDQtTest
test/qt/headless.sh wayland build_Release/WEDQtTest <names>
test/qt/headless.sh x11 build_Release/WEDQtTest <names>
```

New tests go in `test/qt/WEDQtTest.cpp`: class `WEDTests` if they need no document, else `RunningWEDTests`.

---

### Task 1: Branch and baseline

**Files:** Create `docs/superpowers/plans/2026-12-24-qt-widgets.md`, `docs/superpowers/qt-widgets/decisions.md`, `docs/superpowers/qt-widgets/baseline.md`, `test/qt/headless.sh`. Modify `.github/workflows/build_qt.yml`.

- [ ] **Step 1:** Fetch, then create `feat/qt_widgets` from `origin/poc/qt`. Add this plan and the empty decision log.
- [ ] **Step 2:** Add `feat/qt_widgets` to the `branches` list of `build_qt.yml`.
- [ ] **Step 3:** Write `test/qt/headless.sh <wayland|x11> <program> [args]`. It starts a virtual KWin on a socket `wl-...` in its own `XDG_RUNTIME_DIR` and D-Bus session, as `build_qt.yml` does, with `KWIN_WAYLAND_NO_PERMISSION_CHECKS=1` and `fake_pointer`. For `x11` it adds `--xwayland`. It returns the exit code of the program and stops only what it started. This machine has KWin and Xwayland, but no Xvfb or openbox.
- [ ] **Step 4:** Run `BUILD_TYPES=Release ./cmake.sh`, because `build_qt` is an old folder. Build `WED`, `WEDQtTest` and `XWinQtTest`. Run both test programs in full. Write the commit, totals and any failure in `baseline.md`, so that later failures are known to be new.
- [ ] **Step 5:** Run `test/mcp/test_parity.py build_Release/WED --out <scratch>/ref` twice and compare with `compare_parity.py`. Expected: exit 0. Keep `ref` outside the repo, for later tasks.
- [ ] **Step 6:** Save screenshots of the document window and each dialog, for comparison by eye. Ask the Windows and Mac agents for the same results.
- [ ] **Step 7:** Commit `Plan and baseline for the Qt widgets`. Push only after the maintainer agrees; the repository is public.

### Task 2: Dock panels in the window layer

**Files:** Create `src/UI/XWinPanels.qt.cpp`. Modify `src/UI/XWin.h`, `src/UI/XWin.qt.h/.cpp`, `src/GUI/GUI_Window.cpp` (`GetBoundsToStore`, `SetBoundsSafe`), `cmake/WED.cmake`, `cmake/Qt.cmake`. Test: `test/qt/test_xwin.cpp`.

**Interfaces (produces, all on `XWin`):**

```cpp
enum { xwin_panel_left, xwin_panel_right };
void   AddPanel(const char * id, const char * title, int side, int width, QWidget * widget);  // the window owns widget
void   ShowAllPanels(void);                 // back to the first layout, closed panels too
string GetPanelLayout(void) const;          // base64 of QMainWindow::saveState(1)
bool   SetPanelLayout(const string& layout);  // false and no change if it doesn't fit
void   GetClientSize(int * w, int * h);     // under the menu bar, docks included
```

`GetBounds` stays the size of the OpenGL area. `Resize(w, h)` means the client size. Without panels both are equal, so other windows do not change.

- [ ] **Step 1: Write the failing tests** in `test_xwin.cpp`, for an 800x600 window:
  - `panelTakesRoomFromContent`: after `AddPanel("lib", "Library", xwin_panel_left, 200, w)`, `GetClientSize` is 800x600, `GetBounds` width is less than 600, and `Resized` reported that width.
  - `resizeWithPanel`: `Resize(1000, 700)` gives client size 1000x700. `GetBounds` equals the real size of the central widget at once.
  - `panelLayoutRoundTrip`: move the panel to the right, read the layout, call `ShowAllPanels()`, then `SetPanelLayout(saved)`. The panel is on the right again. `SetPanelLayout("nonsense")` returns false.
  - `closedPanelComesBack`: close the dock, then `ShowAllPanels()`. It is visible on its first side.
  - `floatingPanelKeepsClientSize`: float the dock. `GetClientSize` stays 800x600.
- [ ] **Step 2:** Build and run `XWinQtTest`. Expected: does not compile.
- [ ] **Step 3: Implement.** Use `QDockWidget` with `objectName` = id. After a resize with panels, activate the layout and take `size[]` from the central widget, not from the arguments. Use the client size in `GetBoundsToStore` and `SetBoundsSafe`.
- [ ] **Step 4:** Run all of `XWinQtTest` and `WEDQtTest`. Expected: PASS, with the same totals as the baseline plus the new tests.
- [ ] **Step 5:** Commit `Qt: windows can have dock panels`.

### Task 3: Focus, keys and commands

**Files:** Create `src/GUI/GUI_QtFocus.qt.h/.cpp`, `src/UI/XQtPanelKeys.qt.h/.cpp`. Modify `src/GUI/GUI_TextTable.h/.cpp`, `cmake/WED.cmake`. Test: `test/qt/WEDQtTest.cpp`.

**Interfaces:**
- Consumes: `XWin::AddPanel`; `XWinQtImpl::SendKey`; `XQt_MapKey`.
- Produces:

```cpp
// One per panel. The focused commander while Qt's focus is on `panel` or a child of it.
class GUI_QtFocus : public QObject, public GUI_Commander {
public:
	GUI_QtFocus(GUI_Commander * parent, QWidget * panel);
	int HandleCommand(int command) override;
	int CanHandleCommand(int command, string& ioName, int& ioCheck) override;
	int AcceptTakeFocus(void) override { return 1; }      // the default refuses
};
static void GUI_TextTable::EndOpenEdits(void);            // as a click outside the editor, for all tables
void XQt_PassKeyToWindow(QWidget * from, QKeyEvent * e);   // to KeyPressed of the XWin around from
```

**Rules:**
- Focus enters the panel: first `EndOpenEdits()`, then `TakeFocus()`. The order matters: `TerminateEdit` does nothing once its field has lost the focus.
- `EndOpenEdits` does what a click elsewhere does today. A plain text field: `KillEditing(true)`, as in `GUI_Table::TrapNotify`. A popup editor: as for `GUI_MOUSE_OUTSIDE_BOUNDS`, so a sign is saved, and a road or line choice is cancelled.
- Focus goes to the OpenGL area: `LoseFocus(1)`.
- While a `QLineEdit` in the panel has the focus, Cut, Copy, Paste, Clear and Select All act on it. Undo and Redo do too if it has something to undo or redo. All else goes up the chain.
- A focused text field never passes a key to the window. Other panel widgets pass each key that they do not use.

- [ ] **Step 1: Write the failing tests** in `RunningWEDTests`, with a test panel that holds a `QLineEdit` and a plain focusable widget:
  - `panelFocusEndsOldEdit`: open the name cell of "Taxi" in the hierarchy, type `X`, click the plain widget. The name has changed, and one Undo restores `doc.Content()`. With the line editor open instead, the content does not change and the editor is gone.
  - `textFieldKeepsItsKeys`: select "Taxi", type `ab` in the field, then Backspace, Delete, Ctrl+Z and `v`. `doc.Content()` and the current map tool do not change.
  - `textFieldGetsEditCommands`: with `ab` selected, `MenuQuery(gui_Copy)` is true and `MenuPicked(gui_Copy)` puts `ab` on the clipboard. `MenuPicked(gui_Clear)` empties the field, and "Taxi" still exists.
  - `plainPanelPassesKeys`: with "Taxi" selected and focus on the plain widget, Delete removes "Taxi" once. A tool key changes the map tool, as from the map.
  - `focusReturnsToMap`: click the map after the panel. The `GUI_QtFocus` object is no longer focused, and Ctrl+A selects as in the baseline.
- [ ] **Step 2:** `RUN` these five. Expected: does not compile.
- [ ] **Step 3: Implement** with `QApplication::focusChanged`. Ignore a change to null, which comes when a popup opens or the program loses the focus.
- [ ] **Step 4:** `RUN` the five, then all of `WEDQtTest`. Expected: PASS.
- [ ] **Step 5:** Commit `Qt: panels take part in WED's focus chain`.

### Task 4: Table model and view

**Files:** Create `src/GUI/GUI_TableModel.qt.h/.cpp`, `src/GUI/GUI_TableView.qt.h/.cpp`. Modify `cmake/WED.cmake`. Test: `test/qt/WEDQtTest.cpp`.

**Interfaces:**
- Consumes: `XQt_PassKeyToWindow`.
- Produces:

```cpp
class GUI_TableModel : public QAbstractTableModel, public GUI_Listener {
public:
	enum { IndentRole = Qt::UserRole, CanDiscloseRole, IsOpenRole, SelectedRole };   // text: DisplayRole; PNG names: DecorationRole
	GUI_TableModel(GUI_TextTableProvider * cells, GUI_TableGeometry * size, GUI_Broadcaster * source, QObject * parent);
	void                    Detach(void);         // no rows from now on; for when the provider goes first
	GUI_TextTableProvider * Provider(void) const;
	int                     Flip(int row) const;  // provider rows count from the bottom, Qt rows from the top
};
class GUI_TableView : public QTableView {
public:
	explicit GUI_TableView(QWidget * parent);
	std::function<bool(int x, int provider_y, string& tip)> on_tip;
};
```

**Rules:**
- The provider owns the selection. The view uses `NoSelection`, and the delegate paints `SelectedRole` with the style's selected state.
- `GUI_TABLE_CONTENT_RESIZED` resets the model; the view keeps its scroll position. `GUI_TABLE_CONTENT_CHANGED` emits `dataChanged` for all cells.
- Clicks and arrow keys make the same provider calls, in the same order, as `GUI_TextTable::CellMouseDown` and `HandleKeyPress`. A click on the triangle calls `ToggleDisclose` on release.
- Letters do not start Qt's search in the list; they go to the window. Tab leaves the table.
- **Editing, checkboxes, enums and drag and drop are not in this task.** They come with their first user, in parts 6, 8 and 9.

- [ ] **Step 1: Write the failing tests** in `WEDTests`, with a provider that logs its calls and has 100 rows of text `row N`:
  - `modelFlipsRows`: `index(0, 0)` shows `row 99`, and `index(99, 0)` shows `row 0`.
  - `modelFollowsProvider`: after the provider goes to 50 rows and broadcasts `GUI_TABLE_CONTENT_RESIZED`, `rowCount()` is 50. After `Detach()` it is 0, and a further broadcast makes no provider call.
  - `viewSelects`: a click on `row 40` logs `SelectionStart(1)`, `SelectRange(0,40,0,40,0)`, `SelectionEnd`. With Ctrl it logs `SelectionStart(0)` and toggle 1. Down then selects `row 39`.
  - `viewDiscloses`: a click on the triangle of a row with indent 2 logs only `ToggleDisclose(0, y)`.
  - `viewKeepsScroll`: scroll to the middle, broadcast `GUI_TABLE_CONTENT_RESIZED`. The scrollbar value stays.
  - `viewAsksOnlyWhatItShows`: with 100000 rows, one repaint asks for the content of fewer than 200 rows.
- [ ] **Step 2:** `RUN` them. Expected: does not compile.
- [ ] **Step 3: Implement.** Load icons with `GUI_LoadResource` and `QPixmap::loadFromData`, and cache them by name. `text_val` can hold several names with commas between them. Give all rows one fixed height.
- [ ] **Step 4:** `RUN` them, then all of `WEDQtTest`. Expected: PASS.
- [ ] **Step 5:** Commit `Qt: a table view on WED's table providers`.

### Task 5: The library panel

**Files:** Create `src/WEDLibrary/WED_LibraryPanel.h`, `src/WEDLibrary/WED_LibraryPanel.qt.cpp`. Modify `WED_LibraryListAdapter.h/.cpp`, `WED_DocumentWindow.h/.cpp`, `cmake/WED.cmake`. Delete `WED_LibraryPane.*`, `WED_LibraryFilterBar.*`. Test: `test/qt/WEDQtTest.cpp`.

**Interfaces:**
- Consumes: Tasks 2-4.
- Produces:

```cpp
class WED_LibraryPanel {                       // no Qt in this header
public:
	WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr);   // adds itself as panel "library"
	~WED_LibraryPanel();                       // detaches the model, then deleteLater() on the widget
	WED_LibraryListAdapter * GetAdapter(void);
};
bool WED_LibraryListAdapter::GetTip(int cell_x, int cell_y, string& tip);   // moved from WED_LibraryTextTable
```

**Rules:**
- The filter row has a `QLineEdit` with a clear button and the text "Search", and a `QComboBox` with the entries of the old `GetEnumDictionary`. Each change calls `SetFilter(text, pack)` at once. Refresh the combo box on `msg_LibraryChanged`.
- The combo box starts at "Laminar Library", as now. Call `SetFilter("", pack_Default)` at the start, so that the list agrees with it.
- For now the library preview stays in the OpenGL area, 200 pixels wide, left of the map. `mLibSplitter` goes.
- `window/main_split` and `window/prev_split` are written back as stored. `main_split2` and `prop_split` keep working; convert them between client and canvas positions with the dock's width.
- Save the panel layout per user, not per document: pref section `qt`, key `document_panels`. Read it for each new document window, and write it when one closes.
- `wed_RestorePanes` also calls `ShowAllPanels()`. Remove the automatic widening of the library side (`wed_autoOpenLibPane`).

- [ ] **Step 1: Add test content** in `RunWED`: a scratch library `xp/Custom Scenery/TestLib` whose `library.txt` exports `test/a/one.obj`, `test/a/two.obj` and `test/b/three.fac`, with minimal valid files.
- [ ] **Step 2: Write the failing tests** in `RunningWEDTests`. Set the combo box to "All Libraries" first where the test needs TestLib:
  - `libraryPicksTool`: open `Library`, `test` and `a` with their triangles, then click `one.obj`. The object tool is current, its resource is `test/a/one.obj`, and `doc.Content()` has not changed.
  - `libraryFilter`: type `three`. The rows are `Local`, `Library`, `test`, `b`, `three.fac`, as the old pane would show for the same filter; record its rows from the baseline build if they differ. Clear the text: the folders are closed again.
  - `previewClickMarksRow`: broadcast a click on a preview tile. The row is painted as selected at once. This needs a new `BroadcastMessage(GUI_TABLE_CONTENT_CHANGED, 0)` in `ReceiveMessage` after `SetSel`.
  - `closeWithPanelFocused`: focus the search field, then close the document. It is gone, and a later `msg_LibraryChanged` does not crash.
  - `libraryLayoutIsPerUser`: move the panel to the right, close, open another document. The panel is on the right. `wed_RestorePanes` puts it on the left. Write the prefs to a file and read them back: the layout text, which can contain `=`, `+` and `/`, is the same.
  - `oldWindowPrefsStay`: open and save a file with the stored values of the existing splitter tests. All eight `window/*` attributes are equal before and after. Repeat with the panel on the right, closed, and floating.
- [ ] **Step 3:** `RUN` them. Expected: FAIL.
- [ ] **Step 4: Implement**, then change existing tests only where they look for the library in the OpenGL area. Explain each change in the commit message.
- [ ] **Step 5:** `RUN` all of `WEDQtTest`. Then run `test_phase1.py`, `test_phase2.py`, `test_phase3.py` and the parity test against `ref`. Expected: PASS and exit 0.
- [ ] **Step 6:** Build with AddressSanitizer and run `closeWithPanelFocused` and `libraryLayoutIsPerUser`. Expected: no report.
- [ ] **Step 7:** Commit `The library list is a Qt panel`.

### Task 6: MCP tools see Qt panels

**Files:** Modify `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp`, `docs/knowledge/wed-mcp.md`. Test: `test/mcp/test_phase2.py`.

**Interfaces (produces):**
- `capture_screenshot`: `region` also accepts `"full"`, the window with its panels and menu bar.
- `mouse`: new optional `"space": "canvas" | "full"`, default `"canvas"`. With `"full"`, points are pixels of the full image.
- `bool XWin::GrabWindow(int& w, int& h, vector<unsigned char>& rgba)`: rows from the bottom up, in window points.
- `bool XWin::SynthWidgetMouse(int x, int y, int button, int phase, int flags)`: phase 0 down, 1 drag, 2 up, 3 move. False if (x, y) is in the OpenGL area; the tool then uses `SynthMouse` with canvas coordinates.

Existing calls must give the same results as before.

- [ ] **Step 1: Write the failing test** `test_library_panel` in `test_phase2.py`: with a scratch library, take a `full` image, check that it is wider than the `window` image, click a library row with `space: "full"`, and check with `list_tools` that the matching tool is current.
- [ ] **Step 2:** Run it. Expected: `invalid_argument` for `region`.
- [ ] **Step 3: Implement.** Check that the OpenGL area is not black in the full image, on X11 and Wayland.
- [ ] **Step 4:** Run the three phase tests and the parity test. Expected: PASS and exit 0.
- [ ] **Step 5:** Update `wed-mcp.md`. Commit `MCP: screenshots and clicks reach Qt panels`.

### Task 7: Check the slice on all platforms, then stop

**Files:** Create `docs/superpowers/qt-widgets/slice-report.md`. Modify `docs/knowledge/gui-framework.md`, `docs/knowledge/wed-ui-panes.md`, `docs/knowledge/log.md`.

- [ ] **Step 1:** Run both test programs, the phase tests and parity on Linux (X11 and Wayland), Windows and macOS. Get CI green.
- [ ] **Step 2:** Check by hand on each platform, in light and dark mode and at 100% and 150% or 200% scale: panel move, float, close and restore; focus between map, search field and hierarchy; every menu shortcut with each of them focused; an input method in the search field.
- [ ] **Step 3:** With a large installed library, compare filter and scroll speed with the baseline build. Write down both.
- [ ] **Step 4:** Update the two articles: dock panels, the focus bridge, the model, and client size against canvas size.
- [ ] **Step 5:** Write `slice-report.md`: results, screenshots before and after, decisions, what was not checked, and what changes for parts 5-11. Commit.
- [ ] **Step 6: Stop for the maintainer's review.** Do not start part 5.

---

## Parts 5-11: scope and acceptance (detailed plan after the review)

- **5. Simple dialogs (done).** About, Settings, start window. Detailed plan: [2026-12-25-qt-part5-dialogs.md](2026-12-25-qt-part5-dialogs.md). *Accept:* the same prefs values are written, and packages open, are created and change folder as before.
- **6. Table dialogs (done).** Validation, `apt.dat` import, Gateway import and export, metadata update. Adds multi-selection and header clicks to the view. *Accept:* the same selection and zoom from a validation row, the same imported document, and no upload in tests. The detailed plan is [2026-12-25-qt-part6-tables.md](2026-12-25-qt-part6-tables.md), the results are in the [report](../qt-widgets/slice-report.md#part-6-dialogs-with-tables-and-forms-done).
- **7. The library preview (done).** It has a panel of its own under the library: a drawing class without a window system, and a small Qt widget round it (`XWinQtCanvas` is the base for OpenGL widgets). There is no host for old OpenGL panes. *Accept:* the library preview works in its own panel, and textures are shared.
- **8. Hierarchy (done).** A `QTreeView` in a panel, a tab behind the library until part 9, with name edits, lock and eye, and drag and drop. Detailed plan: [2026-12-25-qt-part8-hierarchy.md](2026-12-25-qt-part8-hierarchy.md), results in the [report](../qt-widgets/slice-report.md#part-8-the-hierarchy-done). *Accept:* each drag and edit gives the same document and one undo step, and `PropertyPane0/Closed` keeps its meaning. Speed was measured with a real large airport.
- **9. Properties (done).** One table in a panel below the hierarchy, tabs above it for the map's mode, all editors, "apply to all" with the modifier key and in a menu. The texture editor is a page of the same panel, rewritten like the preview, without a host for old panes. Detailed plan: [2026-12-25-qt-part9-properties.md](2026-12-25-qt-part9-properties.md), results in the [report](../qt-widgets/slice-report.md#part-9-the-properties-done). *Accept:* the parity test's property edits are identical, and a command during an open edit first ends the edit.
- **10. Map frame (done).** Tools, their options and the tilt buttons are Qt widgets round the map; the scrollbar is gone, and no menu lists the panels, as the strips do. The old controls are deleted. Detailed plan: [2026-12-25-qt-part10-map-frame.md](2026-12-25-qt-part10-map-frame.md), results in the [report](../qt-widgets/slice-report.md#part-10-the-map-frame-done). *Accept:* every tool in `test_parity.py` gives the same document.
- **11. Cleanup (done).** What only the old controls needed is gone, the article on the GUI is three, the user manual shows the new window, and the whole branch was reviewed. Detailed plan: [2026-12-25-qt-part11-cleanup.md](2026-12-25-qt-part11-cleanup.md), which says what is left of its tests, results in the [report](../qt-widgets/slice-report.md#part-11-cleanup-done). *Accept:* full test run on all platforms, and a review of the whole branch. What only a person can check is [one list](../qt-widgets/slice-report.md#to-check-by-hand).

**Later, separate plans:** the property inspector, and a prototype for the 3D view.

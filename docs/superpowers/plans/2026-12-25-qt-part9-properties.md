# Qt Widgets Part 9: Properties Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The property pane with its seven tabs becomes a Qt table in a dock panel at the right, below the hierarchy. The texture editor lives on in the same panel, and the old panes and splitters go.

**Architecture:** What a property's value is, how it reads and how it is written sits in plain functions without Qt (`WED_PropertyEdit`). `WED_PropertyModel` shows them as a table with one column per selected object. `WED_PropertyDelegate` makes the editors. `WED_PropertyPanel` puts them together with the tabs for the map mode and the texture editor. The document stays the truth; the model keeps only IDs and names.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts.

**Spec:** part 9 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11", "Approved design") and everything about part 9 in `docs/superpowers/qt-widgets/slice-report.md`. Part 8 (`docs/superpowers/plans/2026-12-25-qt-part8-hierarchy.md`) is built. **Its code is the pattern for this part:** `WED_HierarchyPanel.{h,qt.cpp}` and `WED_HierarchyModel.qt.{h,cpp}` in `src/WEDProperties`, with decisions 85 to 133.

**State:** written on 2026-12-25, brought up to date on 2026-12-28 against the code after part 8. Task 1 is done.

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
- `earth.wed.xml` keeps its format. **One user action is one undo step, and an action that changes nothing is none.** The exceptions are those that decisions log: a held key is one step (132), "Smart Runway Rename" is a second one, and Task 20 joins the steps of a walk through a list.
- No `WED_Thing *` is kept across a command: IDs, and a fresh `Fetch`, which can return null.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`: `XWinQtKeep` round Qt code that calls WED, then a check of `owner`; `XWinQtLoop` round what runs an event loop.
- **What part 8 has learnt, for each view with editors:**
  - A typed value is never lost, and never saved unseen. F2 scrolls to the cell first. Undo and Redo drop what is typed (97, 133).
  - A write can show an alert, and that runs an event loop. While one is on the stack nothing ends an edit, closes an editor or resets a model. Qt's delegate itself queues what Return does, so also Qt's own `closeEditor` must be refused then.
  - The press that ended such an edit may never get its release: `XQt_IsReleaseLost(this, e)`, then send the release yourself, as `HierarchyView::mousePressEvent` does it.
  - Note the modifiers at the event. `QGuiApplication::keyboardModifiers()` are those of the last event, and a question may have come in between.
  - A second mouse button is ignored while the left one is down. A repeat of a held key changes nothing (`isAutoRepeat`).
  - When a refill closes an editor that has the focus, give the focus to the view. Qt gives it to whatever comes next.
  - A context menu is a `QMenu` with `WA_DeleteOnClose`, `im->popup = menu` and `popup()`, not `exec()`, and none if `XWinQtLoop::IsRunning()`.
  - After `XQt_Shutdown` the widgets are gone: a `QPointer` to the panel's widget, and the connections have the panel's `GUI_QtFocus` as context.
- **Look for Qt first.** Before you write a class, a filter or a timer, look if a Qt class or default does it, and say in the report what you found.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Unrelated bugs go into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages.
- The code must also build with MSVC and Apple's clang: no `?:` with a `QString` or `QByteArray` on one side and a char array on the other; no `#if` inside the arguments of a macro (`QCOMPARE`), use `if (APL)` or a lambda. Include what you use. Each commit builds by itself.
- Fixing something in the punch list: its entry and the knowledge article change in the commit of the fix.
- Decisions get the next free number in `decisions.md`; look there, as other work adds some too. `layout_version` in `XWin.qt.h` goes up by one from what it is then (3 on 2026-12-28).
- Read first: `docs/knowledge/wed-design-principles.md`, `wed-object-model.md`, `wed-entities.md`, `wed-ui-panes.md`, `gui-framework.md` ("Qt panels"), `wed-map-and-tce.md` ("WEDTCE"), `wed-mcp.md`.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- **All of `WEDQtTest`:** only `nice test/qt/run_wed_tests.py --jobs 8`, both systems in about 5 minutes, one run at a time and nothing else on a display beside it. Read the last line and both "Totals" lines; exit code 0 isn't enough.
- **Single tests, `XWinQtTest` and the MCP phases:** `test/qt/headless.sh <wayland|x11> <program> [args]`, one at a time. `build_Release/WEDQtTest name` runs one test, `"name:row"` one row. Several side by side only with `SOFTWARE=1`.
- During the work run only the tests you touch. The full run once at the end of a task, `XWinQtTest` if `src/UI` or `src/GUI` changed, phases 1 to 3 if a task says so. If a test fails in the full run, repeat that one and its neighbours.
- **A test that measures time** compares with plain Qt, measured at the same moment, as `bigHierarchy` does (`measure`, limit 1.6 times the usual ratio, twice that under `CI`, three tries). No limits in milliseconds. It goes into `measure_time` in `TakePart` in `WEDQtTest.cpp`.
- **Tests run on Windows in CI too, and are to run on the Mac.** Return opens an editor on the Mac (`APL ? Qt::Key_Return : Qt::Key_F2`), drags with a synthetic mouse work only where part 8's tests make them. Document windows have 800 x 500 unless a test calls `SetDefaultWindow`. No fixed waits where `QTRY_` does it.
- WED only with scratch `--prefs` and `--xsystem`, and with `--gateway_api_url=http://127.0.0.1:<port>/`, always through `headless.sh`. X-Plane read-only. No `pkill` or `killall`; stop only what you started, by its number.
- `W` is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores. `W/baseline-WED` is the old WED, `W/ref2` the parity reference, `W/real-xp` an X-Plane folder with the real library.
- **Prototypes in `W/run-plan9/`,** on a stand-in for the document: `props.inc` (model, delegate, popup editor), `keys.cpp` (view), `behave.cpp` and `guard.cpp` (what was tried), `look.cpp`, `style.inc` (check boxes), `limit.cpp` (widths), `speed.cpp`. Sources, not rules; where they differ, this plan is right.
- **Go by names, not line numbers.** If a named thing isn't there, look with `git log -S`.
- "Both systems" means `wayland` and `x11`. "0 new failures" means compared with a run before your change.

## Review Focus

1. **A typed value, and then Ctrl+S, the close box, a quit from the Dock, another map mode or a change of the length unit comes before Return:** the value is in the document, as one step, in the unit it was typed in. `typedValueIsKept`, `unitChangeEndsOpenEdits` (Task 16).
2. **A field is opened, looked at and left:** nothing is saved, no step, and 45.1234 m stays 45.1234. But Ctrl+Return in it still gives its full value to all others. `openedFieldSavesNothing` (Task 6), `applyToAll` (Tasks 7 to 9).
3. **"45,5" is typed or pasted where a number belongs:** it is 45.5, not 45 and not 455. `numbersAsTyped` (Task 6).
4. **The selection changes while an editor or its popup is open, or a runway's rename asks a question in the middle of the write:** what was typed goes to the object it was typed for, or is dropped by Undo and Redo. Nothing crashes. `selectionChangesUnderEditor` (Task 15), `runwayRenameAsks` (Tasks 4 and 7), `renameAsks` (Tasks 4 and 15).
5. **A command, a hidden panel or a lost release in the middle of a drag in the texture editor:** the undo operation is closed, the drag is one step, and the next command works. `textureDragIsInterrupted` (Task 12).

## Design

**1. The table stays: a property per row, a selected object per column.** That is what the approved design says, and what users know: they compare runway ends, nodes and signs side by side. A form for the whole selection ("Multiple values") is the later property inspector. It can use `WED_PropertyEdit` and `WED_PropertyDelegate::MakeEditor` as they are, because neither knows the table.

**2. One table instead of six.** The six data tabs are identical `propPane_Selection` tables with an empty filter. They differ only in what the map shows and locks. WED builds all six again at each change of the document. Now there is one table, and the tab is what it always was: a mode of the map.

**3. The mode is a `QTabBar` above the table,** with short names so that most of them fit: Selection, Pavement, Taxi, Lights, 3D, Exclusion, Texture. The full names are the tool tips. Qt's scroll buttons reach the rest (`look-right.png`). **The mode belongs to the map.** A tab sends a command, the map does it, and the window tells the tabs. Today `wed_MapATC` and its likes, which moderators use, change the map and leave the tab wrong. The seven commands are also a group with a check mark in the View menu, for narrow panels and the keyboard.
A box "Show" would always fit but takes two clicks and hides what modes there are. **The maintainer has chosen the tabs for now and may change that later.** So one place in `WED_PropertyPanel.qt.cpp` knows what the control is: a small class or two functions next to each other, one that makes it from the table of modes and one that shows a mode. Tests choose a mode by its command; only `modeIsTheMaps` touches the tabs. The report names it as cheap to change.

**4. The texture editor is a page of the same panel,** shown when the mode is Texture. It gets no host for old panes. `WED_TCE` and its tools stay, drawn by an `XWinQtCanvas` as the library preview is. Its toolbar becomes two `QToolButton`s, its two options a box and a check box. Not chosen: a panel of its own, as it is of use only in that mode.

**5. Place.** At the right, hierarchy above, properties below, as it has always been. Without a stored layout the panels get what the right side had (`window/main_split2`, `window/prop_split`), minus Qt's separator. Until this part the hierarchy is a tab behind the library (89). After that the layout is the user's, as with the library, and not the document's. `QMainWindow` replaces the last two splitters and all width rules of `WED_DocumentWindow` but one: **if a window opens, or Restore Frames is chosen, with a right side wider than the map, the right side gets 2/5 of what both have.** That keeps the room of today when a document or a layout comes from a larger screen; Qt alone takes everything from the map.

**6. Editors,** all from one delegate:

| Property | Shown as | Editor |
|---|---|---|
| text | text | `QLineEdit` |
| whole number, number | rounded, with unit | `QLineEdit` with a validator, without the unit |
| yes/no | check box | the check box itself |
| Locked, Hidden | check box, half checked if a parent has it | the same. Never for rings of polygons |
| choice, road type | text | `QComboBox` |
| line or light | picture | `QComboBox` with pictures |
| several choices | texts with commas | list of check boxes in a popup, one step when it closes |
| taxi sign | picture | sign editor in a popup. A text field if the code can't be read |
| file | path | the system's file dialog |

There is no colour property. `QDoubleSpinBox` isn't used: it rounds what is typed to the shown digits, and its wheel and arrows change values by accident. Roads were two lists, one for the kind and one for its sidewalks; the real `roads.net` has about 75 names, sorted by kind, and typing "prim" jumps there, so one box does it.

**7. What starts and ends an edit.** A click opens the editor, also the list of a choice, as today. F2 and typing do it too; both are Qt's. Return and Tab save, Escape drops, and any loss of the focus saves: all Qt's. So does each command, save, close and quit, as in part 8. Undo and Redo drop. Letters open the current cell because that is Qt's default; `AnyKeyPressed` in the view's edit triggers is the one line to take away if users type into it by mistake.
**A write can open a dialog:** renaming a runway asks "Really use new name ?", or commits, starts a second command "Smart Runway Rename" and tells what it changed (`WED_Runway::PropEditCallback`). While a write is on the stack, nothing ends an edit or resets a model; that waits until the write is done. `WED_IsWriting()` says so, one count for the whole program: the dialog blocks all windows, so there is only one such write at a time. A view that hears of a change meanwhile does its work when the count is 0 again (`WED_AfterWriting`), whoever has begun the write.

**8. Tab goes where Qt goes:** to the same property of the next object, then to the next row. With one object that is down. It stops at check boxes, where Space acts, and typing opens the field after it. The old one went down first and skipped check boxes and choices.

**9. Apply to all** stays Ctrl or Alt with Return, Tab, a click on a check box, or a choice. Nobody finds that, and the manual doesn't have it. So the right mouse button on a cell also offers "Copy to All Selected Objects". It writes only where the property has the same name and kind and may be edited.

**10. Changes from outside.** Values are read when they are drawn, so a change of the document only redraws. During a drag on the map the archive sends `msg_ArchiveChangedEphemerally`; the table redraws then, so coordinates move along as before. `msg_ArchiveChanged` comes after a commit, an undo or a redo. Only then the columns and rows are looked at, from a timer, never inside the message: ending an edit there would start a command inside another one. If they are the same, nothing is reset. If they differ, the open edit is saved first, then the model is reset.

**11. What the old tabs did not have,** so nothing is ported: sorting, a filter, closed groups (only the hierarchy had them), stored column widths, selecting or dragging in the table, and copying outside an open field.

### What was tried

Offscreen, with throwaway programs on a stand-in for the document, by the author and by the check of this plan. Nothing was built or run in WED.

| Columns (objects), about 30 rows | 1 000 | 10 000 | 50 000 |
|---|---|---|---|
| reset | 3.0 ms | 7.1 | 31.5 |
| look, nothing changed | 0.7 | 5.5 | 28.5 |
| first paint / later paint | 6.4 / 0.9 | 3.9 / 0.8 | 4.0 / 0.9 |
| one value for all | 0.1 | 1.6 | 8.0 |

Qt is no problem here. Real objects cost more: `GetNthPropertyInfo` copies a string for each property of each object. `bigSelection` (Task 5) measures that.

- **Return saves only from the event loop** (`handleEditorEvent` in Qt's `qabstractitemdelegate.cpp` queues it). So the modifier keys must be noted when the key arrives, not when the value is written. Tests must wait.
- Ctrl+Return in an untouched field gave 91.256789 to all, not 91.26. Ctrl+Tab isn't taken by anything.
- An empty number: Return leaves the field open; when it loses the focus, the old value stays.
- **The C locale's validator takes "45,5"** as a group separator. With `RejectGroupSeparator` alone the comma is dropped silently, which gives 455. A validator that turns the comma into a point works.
- **A reset with an open editor loses the text without a word.** A reset inside the commit of Return or Tab was harmless.
- `dataChanged` over an open editor makes Qt call `setEditorData` again, which would overwrite what is typed.
- **A `Qt::Popup` window as the editor itself doesn't work:** closed from outside, nothing was saved, and Qt warned about the tab order. A widget in the cell that owns the popup works: outside click, Escape, Return, Ctrl+Return, and `EndEdit` twice in a row.
- Tab into such an editor left the focus in the table until the popup opens. So it opens at once, however the edit began.
- A list opened in the same click stays open. A letter typed on a choice opened the list instead of changing the value, if the event isn't passed on.
- **A dialog inside the write:** Qt alone survives it, for Return, Tab and loss of the focus. If our code sends `commitData` and `closeEditor` in the dialog's loop, all three crash: the editor is deleted while `QAbstractItemView::commitData` still uses it. With the guard of Design 7 all three work, and the refill runs afterwards.
- `QDoubleValidator` refuses " 5.00". The old cell text is padded with spaces (`%N.Mlf`), so it must be trimmed.
- **Tabs** with these names want 460 pixels at 10 point in Noto Sans, 783 at 20 point. Whole tabs in the panel (it has margins): 4 of 7 at 344 wide, 6 at 449, 7 at 634. These are the right sides of the parity window, of 1366 and of 1920. The full names in a monospaced font wanted 784. The old tabs are cut off too: at about 340 the sixth is clipped and Texture out of sight. `QTabBar` draws only the first line of a label with two.
- **Widths** (panels as `AddPanel` makes them, hierarchy above, properties below, equally high):

| Window | Qt alone: map, right | with the rule of Design 5 |
|---|---|---|
| 1366, nothing stored | 632, 449 | the same |
| 1366, document from 2560 with `main_split2` 1700 | 227, 854 | 649, 432 (today about 640, 435) |
| 1366, a user's layout from 2560 | 200, 748 | 569, 379 |
| 1366, a user's layout from 1920 | 336, 634 | 582, 388 |
| 1024, the same one | 200, 531 | 439, 292 |

- **The rule must run after `Show()`:** `restoreState` in a hidden window gives the panels their sizes only when it is shown. Before that the rule found nothing to do.
- Panels that are made in a window of 1024 x 768 which then gets its real size are squeezed (854 became 712, and the library 100). So the window gets its size first.
- At 1366 x 768 the table has 10 rows, with text twice as large in the parity window 7.
- **Check boxes in dark mode** (`checks.png`): contrast of the frame to its base 1.6 with Breeze's colours and 2.1 with Fusion's own, radio buttons 1.0. With Task 1: 3.3 to 5.2. Light stays as it is.

**Nobody has tried yet,** with the task that meets it first:
- times with real objects (Task 5), and how often the archive's message for a change comes in a drag (Task 15);
- pictures of signs and lines from WED's resources, sharp at 150 % (Tasks 8 and 10);
- the texture tools outside a `GUI_Window` (Task 12);
- `WED_TCE` as a pane without a parent, and a canvas that lies under the table, in a floating panel too (Tasks 12 and 14);
- a real runway rename from the table, with its alerts (Tasks 7 and 15); in the tree it is built and tested;
- a press on the map while a popup of the table is open: Qt sends it on after the popup has closed (Task 15, on X11 with a drag);
- whether a menu shortcut arrives while a popup of the table is open (Task 16);
- a popup below a floating panel, on Wayland and X11 (Task 15);
- these widths in WED, also in a window that starts maximized (Task 17);
- the file dialog from a cell (Task 14);
- the tab bar in the Mac's style; a screen reader.

### What goes, and what stays until part 10

Goes in Tasks 15 and 18: `WED_PropertyPane`, `WED_PropertyTable`, `WED_TCEPane`, `GUI_TabPane`, `GUI_TabControl`, `GUI_ChangeView`, `GUI_Splitter`, `GUI_SimpleTableGeometry`, `GUI_Side`, `GUI_TextTableSide`, `GUI_TextTableHeaderProvider` and `GUI_HeaderContent` (decision 121 kept them for the names at the left of the tabs), `tabs.png`, `sider.png`, `tce_tools.png`; `PlaceSplitters`, `KeepMovedSplitters`, `RightWidth`, `WidthOnScreen`, `WantedWidth`, `mAutoOpen`, `wed_autoOpenPropPane`, `wed_autoClosePane`. `gradient.png` stays, the map and the library preview draw it.

**Stays, as the map's tool options use it (`WED_ToolInfoAdapter` in `WED_MapPane`):** `GUI_Table`, `GUI_TextTable` with all its pictures, `GUI_TextField`, OGLE, `WED_Sign_Editor` (the sign tool), `WED_Line_Selector`, `WED_Road_Selector` (the road tool, `WED_CreateEdgeTool`; the comment at `prop_RoadType` that says only `WED_RoadEdge` has it is wrong), `GUI_QtFocus` with `EndOpenEdits`, `GUI_TextTable::EndAllEdits`, the strip button that ends an edit. `GUI_QtFocus` itself stays for good. Also `GUI_ScrollerPane`, `GUI_ToolBar`, `GUI_Packer`, `GUI_Button`. `OldSplit` stays until the maintainer drops old versions.

**What of part 8 this part shares or changes:**
- `HierarchyView::writing`, `mMissed` and the `closeEditor` override: the guard round a write that asks. Task 4 puts `WED_IsWriting` in the place of `writing`, and `WED_AfterWriting` replays `mMissed`.
- `WED_HierarchyPanel::Rename`: writes with `WED_WriteProperty` from Task 4 on.
- `WED_HierarchyPanel::EndEdit` and `HierarchyView::Editor`: use `WED_EndCellEdit` and `WED_GetCellEditor` from Task 7 on. `Editor` looks only for a `QLineEdit`, which the sign editor of Task 19 isn't.
- `HasTypedName`, `msg_DocWillClose`, `WED_DocumentWindow::PanelButton`, `gui_Save` in `CanHandleCommand` and the switch at the start of `HandleCommand`: Tasks 15 and 16 add the properties to each.
- `Toggle` stays as it is: it writes for what is marked in the tree, not for the selection, and with a ring of a polygon it also takes a lock away, which `WED_WriteProperty` refuses.

**Deferred by name, from the slice report:** the focus on a panel's title and the library's click on its margin in `AddPanel`, and `FocusMoved`: with part 10, as they end edits in the tool options. `PanelsChanged`, `BarHeight`, `GetClientSize`, `XQt_WindowAround`: part 10. A panel at the bottom that loses its side: part 10. `AddPanel` shares the height only between the new and the last panel of a side: enough for two, so nothing to do here. Keys and stored view of the texture editor: punch list. "Apply to all" for names in the tree: not planned; the table has it (126).

### What users notice (for the report)

- The properties are a panel that can be hidden, moved and floated. The panel layout is forgotten once more. The hierarchy is at the right again, above them, and no tab behind the library.
- The width of the right side belongs to the user, not to the document. If it is wider than the map when a window opens, it gets 2/5 of the room.
- Restore Frames brings back the widths that the window had when it opened, no longer a third of its width now.
- The tabs have shorter names, with the full ones as tool tips, and are also in the View menu. Commands that change the mode change the tab too.
- Names of properties stay in view while scrolling, and so do names of objects.
- A field that is only opened changes nothing. A value that is set to what it was makes no undo step.
- Numbers take a comma as the decimal point, and no letters.
- Several choices are ticked in one go, and are one step. Before, each tick opened the menu again and was a step.
- Tab goes to the next object first, and stops at check boxes.
- Return with no field open does nothing on Linux and Windows (F2 opens); before it opened the first cell. Letters open the current cell instead of choosing a tool (decision 24).
- Apply to all skips values that can't be edited, as the name of a taxi route on a runway. Before, it wrote them.
- A click outside an open list of roads or lines still changes nothing; one outside a list of several choices or a sign saves.
- "Keep old" in the question about a runway's name leaves no undo step.
- Locked and Hidden are check boxes. The lock and eye are in the hierarchy.
- Removing a metadata key is on the right mouse button, not a cross in the cell. With several objects selected it now removes the right one.
- "Copy to All Selected Objects" on the right mouse button.
- Roads are one list. Lines are one list with pictures; plain and black-edged ones were two columns.
- Going to another program or window saves and closes an open field. Before, it stayed open. For a runway that can open its question while WED is in the background, as in the tree.
- Column widths go back to normal with each new selection.
- Walking through the hierarchy or a list of problems with the keys is one undo step, not one for each row.
- Taxi signs have their picture and their editor in the hierarchy again.
- In the texture editor the scrollbars go. The wheel zooms and the right button moves, as before.

---

### Task 1: Check boxes that can be seen in dark mode (done)

Done with part 6: commits 0bfd39c2c, 81ad9283d and 0af7c1151, decision 62, test `checksCanBeSeen` in `test/qt/test_app.cpp`. The class is `XQtStyle` in `src/UI/XQtApp.qt.cpp`; part 10 adds to it. Nothing to do.

---

### Task 2: The map's modes as commands

**Files:**
- Modify: `src/WEDMap/WED_MapPane.{h,cpp}`, `src/WEDWindows/WED_Menus.{h,cpp}`, `src/WEDMCP/WED_MCPCommandNames.cpp`, `docs/knowledge/wed-ui-panes.md` (the submenu indices), `docs/knowledge/wed-map-and-tce.md` (the `tab_*` enum)
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
// WED_MapPane.h. The enum moves here from the .cpp. tab_Count is new.
enum { tab_Selection, tab_Pavement, tab_ATC, tab_Lights, tab_3D, tab_Exclusions, tab_Texture, tab_Count };
int		GetTabFilterMode(void) const;

// WED_Menus.h, directly after wed_MapSelection; the same lines in WED_MCPCommandNames.cpp, after C(wed_MapSelection). So each mode has a
// command. That place is in none of the ranges that other files count on (exports, metadata keys).
wed_MapLights, wed_MapExclusions, wed_MapTexture,
```

- [ ] **Step 1: Write the failing test.** `mapModes`: at first `wed_MapSelection` has the check mark. Each of the seven commands through `DispatchHandleCommand`: `DispatchCanHandleCommand` gives 1 and `ioCheck` 1 for it alone, `GetTabFilterMode` is its `tab_*`. The View menu has a submenu "Map Mode" with seven entries, and "Pavement Transparency", "Object Density", "Slippy Map" and "3D Preview Window" still have their own ones.
- [ ] **Step 2: Run it.** Expected: it doesn't compile.
- [ ] **Step 3: Implement.** `SetTabFilterMode` keeps its mode. `Map_HandleCommand` knows four `wed_Map*` commands today and `Map_CanHandleCommand` none of them: both get all seven. Submenu "&Map Mode" behind "&Object Density", in the way of `kPavementMenu`, with the names Selection, Pavement, Taxi Routes, Lights and Markings, 3D Objects, Exclusions and Boundaries, Texture; no shortcuts. **The submenus behind it are attached by a counted index:** the new one is 8, "Slippy Map" 13 becomes 14, and `preview_window_parent` goes up by one in both cases (16 to 17, with `WITHNWLINK` 17 to 18). The old tabs don't follow a command yet, as today; Task 15 replaces them.
- [ ] **Step 4: Run** all of `WEDQtTest` and phase 1. `EveryShortcut` too. Expected: 0 new failures.
- [ ] **Step 5: Commit** `The map's modes are in the View menu`.

---

### Task 3: Reading and writing a property, without a UI

**Files:**
- Create: `src/WEDProperties/WED_PropertyEdit.h`, `src/WEDProperties/WED_PropertyEdit.cpp`
- Modify: `cmake/WED.cmake`, `src/Interfaces/IPropertyObject.h`, `src/WEDEntities/WED_LinePlacement.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced; part 10 uses the names `WED_PropertyCell`, `WED_PropertyText`, `WED_PropertyChoices` and `WED_SameValue`):**

```cpp
// One property of one object, as a user sees and edits it. No UI in here, so the map's tool options and an inspector can use it too.
struct WED_PropertyCell {
	int				index = -1;			// in the object, now. Changes with its properties.
	PropertyInfo_t	info;
	PropertyVal_t	val;
	bool			can_edit = false;
	bool			inherited = false;	// Locked or Hidden: not set, but a parent is. Always so for rings of polygons.
};

bool	WED_ReadProperty(WED_Thing * t, const string& name, WED_PropertyCell& out);	// false if it has none, or hides it now
// "45.12 m", without spaces at the ends. Sets: joined with ", ", or "None"
string	WED_PropertyText(const IPropertyObject * t, const WED_PropertyCell& cell, bool with_unit);
void	WED_PropertyChoices(const IPropertyObject * t, const WED_PropertyCell& cell, PropertyDict_t& out);	// 0 is "None" for exclusive sets
bool	WED_SameValue(const PropertyVal_t& a, const PropertyVal_t& b);
vector<string>	WED_PropertyNames(const vector<WED_Thing *>& things);				// "Name" first, then as they come. Without hidden and nameless ones.

// One command "Change <name>", for those that have the property with this kind, may be edited, and have another value. False, and no undo
// step, if in the end nothing has another value.
bool	WED_WriteProperty(const vector<WED_Thing *>& things, const string& name, const PropertyVal_t& val);
void	WED_DeleteProperty(WED_Thing * t, const string& name);						// a metadata key
```

- [ ] **Step 1: Write the failing tests.**
  - `propertyWrites_data`: one row per kind: whole number, number, meters (once with `gIsFeet`), frequency, `Length` of a runway, yes/no, text, sign, choice, several choices, exclusive line set to one, exclusive line set to 0, Locked. Objects and values as in `EDITS` of `test/mcp/test_parity.py`; make them with `AddTo`, as `runwayRename` does.
  - `propertyWrites`: two documents with the same objects. In A `WED_PropertyTable::AcceptEdit` writes, on a table made in the test (`vertical`, `dynamic_cols`, `sel_only` = 1); in B `WED_WriteProperty`. The JSON of both documents is equal except for IDs, and so are the names from `NewSteps`. The same with three objects of different classes selected and `apply_all`. **Also compare with a literal expected value in each row:** Task 18 deletes the table and its half of the test.
  - `writeChangesNothing`: writing the value that is there: false, no step, and the document isn't dirty. For three objects of which one has it: one step. Frequency 123.02 over 123.025, which is rounded to that: no step.
  - `writeRespectsRules`: Locked on a ring of a polygon, a hidden property (`"."`) of a draped orthophoto, "Name" and "Width" of a taxi route that has a runway (read-only, `RouteOnRunway` makes one), a property of the same name and another kind: unchanged, no step.
  - `propertyTexts`: 5.0 with 5 digits and 2 decimals is "5.00" and "5.00 m". A key of the airport that WED doesn't know has no row. A line placement with a custom line, whose value is -1, reads as an empty text, and writing an empty set to it changes nothing.
  - `deletesTheRightKey`: two airports with three keys each in different order; `WED_DeleteProperty(second, <its middle key>)` removes that one, one step "Delete Meta Data Key".
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Take the rules from `GetCellContent`, `GetEnumDictionary`, `AcceptEdit` and `DoDeleteCell` in `WED_PropertyTable.cpp`; find properties by name with `FindProperty`. `units` may lack a zero end: at most 6 characters. A value 0 in a set isn't shown. `can_edit` is false for the world, for hidden properties and for Locked and Hidden of a child of a `WED_GISPolygon`. The command is started on the first object that is really written.
  `PropertyInfo_t` and `PropertyVal_t` get initial values (`units` is `""`), as several getters set only some members. The comment at `prop_RoadType` there is wrong: `WED_CreateEdgeTool` has it too. `WED_ReadProperty` sets `val.prop_kind` from `info`: `WED_Airport::GetNthProperty` doesn't for metadata.
  **The setter can change the value** (a frequency is rounded), so read each value back after writing. If none differs from before: `AbortCommand`, else `CommitCommand`. Not an empty `CommitCommand`: that makes no step but counts as a change of the document (`mSavedGone`).
  `WED_LinePlacement::SetNthProperty` reads the first element of the set: return if there is none, so that "None" does nothing there.
  Runways are Task 4; here their name isn't tested.
- [ ] **Step 4: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Properties: reading and writing without a user interface`.

---

### Task 4: Writes that ask, orthophotos, and commands that are given up

**Files:**
- Modify: `src/WEDProperties/WED_PropertyEdit.{h,cpp}`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`, `src/WEDEntities/WED_DrapedOrthophoto.cpp`, `src/WEDCore/WED_UndoMgr.cpp`, `docs/knowledge/wed-entities.md`, `wed-object-model.md`, `docs/bug-punch-list.md`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Task 3; from part 8 `HierarchyView::writing`, `mMissed`, `Rename`.
- Produces, in `WED_PropertyEdit.h`:

```cpp
// true while WED_WriteProperty is on the stack. It can show a dialog, and for a runway's name it can be two commands. End no edit, close no
// editor and reset no model then: Qt still uses the editor after it.
bool	WED_IsWriting(void);
// Runs `then` once, when no write is on the stack any more: at once if there is none. For a view that got a message in the middle of one,
// also of one that another view has begun. A write need not end with a message, so don't wait for that.
void	WED_AfterWriting(std::function<void(void)> then);
```

- [ ] **Step 1: Write the failing tests.**
  - `runwayRenameAsks`: runway "09/27" with a taxi route and a sign that refer to it (`RunwayInUse`, `RouteOnRunway`). `WED_WriteProperty` to "10/28": the JSON and the two steps, "Change Name" and "Smart Runway Rename", that the old table makes. To "Main" with the answer "Rename": one step. With "Keep old": the old name and no step; the old table leaves one, so compare only the JSON. `WED_IsWriting()` is true in the dialog (`sWhileAsked`) and false afterwards.
  - **`runwayRename` stops using the old table as its measure:** write down its steps, alerts and questions for each row as literal values, from a run before your change, and let both the function and the tree be compared with those. "Keep old" has no step now.
  - `orthophotoEditIsUndone`: change "Texture Top" of a draped orthophoto, undo: value and nodes are as before. Redo.
  - `treeHearsOfOtherWrites`: `WED_WriteProperty` for a name, for Locked, and for a runway with its question, not called by the tree: the tree shows the new values when it returns. A tree that is deleted in between isn't called.
  - `abortTellsTheViews`: a listener on the archive hears `msg_ArchiveChangedEphemerally` once more at the end of `AbortCommand`, and by then the objects are as before.
- [ ] **Step 2: Run them.** Expected: FAIL, or they don't compile.
- [ ] **Step 3: The write that asks.** `WED_Runway::PropEditCallback` can commit the command that is open and start "Smart Runway Rename". The one that is open at the end is closed as in Task 3, and what the first one did counts as a change. Take the IDs first and `Fetch` each thing anew, as a dialog can run in between. `WED_IsWriting` is a count that a small struct raises and lowers; at 0 it takes the list of `WED_AfterWriting` and calls it.
- [ ] **Step 4: The hierarchy** renames with `WED_WriteProperty({ thing }, "Name", ...)`. `HierarchyView::writing` goes: `closeEditor`, `EndEdit` and `ReceiveMessage` ask `WED_IsWriting()`. **The commit's message comes while the write is still on the stack, and the write can be one of the table.** So the replay leaves `Rename`: `ReceiveMessage` notes the mask in `mMissed`, and the first time asks `WED_AfterWriting` to replay it, if the panel is still alive (a `QPointer`, as in `on_rename`). `renameAsks`, `treeRenames`, `typedNameIsKept`, `closeWithEditor` and `quitWithTypedName` must pass unchanged. A rename to the same name makes no step now, in the tree too.
- [ ] **Step 5: The orthophoto.** `if (before) StateChanged(wed_Change_Properties);` first in `WED_DrapedOrthophoto::PropEditCallback`. Without it an edit in the new panel isn't an undo step. A commit of its own, `Edits of a draped orthophoto can be undone`; remove "Property edits of a draped orthophoto can't be undone" from the punch list and correct `wed-entities.md`.
- [ ] **Step 6: `WED_UndoMgr::AbortCommand`** tells nobody, so a drag that is given up (moving an airport, "Cancel") would leave moved coordinates in the new table. Let it send `msg_ArchiveChangedEphemerally` with `wed_Change_Any` as its last line. The 3-D preview, its only other listener, redraws then. In the punch list, "`AbortCommand` doesn't broadcast `msg_ArchiveChanged`" now says what is sent and which views still don't hear of it.
- [ ] **Step 7: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 8: Commit** `Properties: a write can ask, and one that changes nothing is no step`.

---

### Task 5: The model

**Files:**
- Create: `src/WEDProperties/WED_PropertyModel.qt.h`, `src/WEDProperties/WED_PropertyModel.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 3 and 4.
- Produces:

```cpp
// The selected objects as columns, their properties as rows. Keeps IDs and names; values are read when Qt asks. An ID can be of
// something that is gone: then its column is empty.
class WED_PropertyModel : public QAbstractTableModel {
public:
	enum { AllRole = Qt::UserRole };	// setData only: for all columns. An invalid QVariant means the value that is there.
	WED_PropertyModel(WED_Archive * archive, IResolver * resolver, QWidget * view);	// view: for its colors, font and scale. Is empty until Fill.

	bool			WouldChange(void) const;			// Fill would reset it
	void			Fill(void);
	void			Detach(void);						// from WED. Empty from then on.

	int				GetID(int column) const;
	const string&	GetName(int row) const;
	QModelIndex		Find(int id, const string& name) const;
	bool			GetCell(const QModelIndex& at, WED_PropertyCell& out) const;
	WED_Thing *		GetThing(const QModelIndex& at) const;		// for the length of one call
	// and the overrides: rowCount, columnCount, data, setData, flags, headerData
};
```

- [ ] **Step 1: Write the failing tests.**
  - `propertyModel`: with "Hangar" and a runway selected: columns in the order of the tree, rows as `WED_PropertyNames`; a property that only the runway has is empty and has no flags in the other column. Texts equal `WED_PropertyText`. Yes/no has `Qt::CheckStateRole` and no text; Hidden of an object in a hidden group is `PartiallyChecked`. The name of a taxi route on a runway has no `ItemIsEditable`, and its `ForegroundRole` is paler; not the palette's disabled text, which is hard to read in KDE's dark theme (131): the text's colour at 60 %, as in the tree. The tool tip is the full text. `headerData`: names of the properties, names of the objects (a sign's is its text).
  - A node of a taxiway, and the airport, can be selected and have a column. Nothing selected: 0 columns, 0 rows.
  - `propertyModelIsSound`: `QAbstractItemModelTester` through select, undo, redo, delete, with `Fill` after each. Between a delete and `Fill`, `data` gives nothing and doesn't crash.
  - `bigSelection`, in `measure_time`: 10 000 objects of four classes, all selected. `Fill`, `WouldChange` without a change, and `setData` with `AllRole` for Heading, each as a ratio to a plain `QStandardItemModel` with as many columns, measured at the same moment. Take the usual ratios from your own runs, and compare once by hand with what the old six tables need for the same selection: write both into the report. If `Fill` is slower than one old table, first look at `WED_PropertyNames`: remember for each class (`GetClass`) the last list of names and compare before inserting.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Order of the columns: walk the tree from the world, but only into parents of selected things; children of polygons and lines count. `WED_GetSelectionInOrder` gives the same order but walks the whole document: use it only if one selected object among 50 000 costs no more than a redraw of the map. `WouldChange` computes IDs and names and compares. `setData` takes: a string for texts and numbers, an int for choices, a `QVariantList` of ints for sets, a check state for yes/no; numbers are read with `QLocale::c()`, and text that is no number is refused. It ends in `WED_WriteProperty`. It never calls `Fill`.
- [ ] **Step 4: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Properties: a table model of the selection`.

---

### Task 6: The view, with text, numbers and check boxes

**Files:**
- Create: `src/WEDProperties/WED_PropertyDelegate.qt.h`, `src/WEDProperties/WED_PropertyDelegate.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 3 to 5.
- Produces (part 10 uses `MakeEditor`, `SetEditor` and `GetEditor`):

```cpp
class WED_PropertyDelegate : public QStyledItemDelegate {
public:
	explicit WED_PropertyDelegate(QObject * parent);
	// done(save): the user has chosen, the edit can end. SetEditor and GetEditor carry the value. GetEditor is false if it is as SetEditor left it.
	static QWidget *	MakeEditor(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done);
	static void			SetEditor(QWidget * editor, const IPropertyObject * t, const WED_PropertyCell& cell);
	static bool			GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out);
	// and the overrides: createEditor, setEditorData, setModelData, editorEvent
};

class WED_PropertyView : public QTableView {
public:
	explicit WED_PropertyView(WED_PropertyModel * model);
	bool	edit(const QModelIndex& at, EditTrigger trigger, QEvent * e) override;
	void	closeEditor(QWidget * editor, QAbstractItemDelegate::EndEditHint hint) override;	// not while WED_IsWriting: Qt queues what Return does
};
```

- [ ] **Step 1: Write the failing tests.** A `WED_PropertyView` as a window of its own, on a document of the test. `Cell(name, column)` clicks into a cell. Wait after Return: Qt saves from the event loop.
  - `openedFieldSavesNothing`: a runway 45.1234 m wide: click, then Return, Tab, or the focus elsewhere: no step, still 45.1234. The same for a name with a byte that isn't UTF-8.
  - `numbersAsTyped_data`: "50.505" is 50.505; "45,5" typed and pasted is 45.5; "12ab" is 12; an empty field with Return stays open, and after the focus goes elsewhere the old value is there. In `de_DE` too (`commaDecimalLocale` shows how).
  - `checkBoxCells`: a click and Space each make one step; a held Space (press, three repeats, release) makes one; a press that moves to another cell makes none; Locked of a ring and an inherited one don't change; the right button while the left one is down does nothing.
  - `keysInTheTable`: arrows move the current cell and make no step. F2 (Return on the Mac) on a current cell that is scrolled out of view scrolls there first. A press that moves away from a cell opens nothing and makes no step.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The delegate.**
  - `setEditorData` acts only the first time (a dynamic property on the editor). What Qt does on `dataChanged` would overwrite typed text.
  - `setModelData`: nothing if `GetEditor` is false.
  - Numbers start with the rounded text that the cell shows, without the unit, all selected. The full value isn't shown; it counts only as "unchanged". `QDoubleValidator` in standard notation, `QLocale::c()` with `RejectGroupSeparator`; its `validate` first replaces ',' by '.'. No limit on decimals. Whole numbers: `QIntValidator`. No frame, `autoFillBackground`.
  - Check boxes: Qt's `editorEvent`, but not for a repeated key.
  - All other kinds aren't editable yet: `createEditor` gives null.
- [ ] **Step 4: The view.** `NoSelection`, no word wrap, no grid, alternating rows, no corner button. Row height is the font's height plus 8, fixed, set again on `FontChange`; default column 20 average characters; last column stretched; columns scroll by pixels. Headers don't highlight and aren't clickable, property names left. Triggers: `EditKeyPressed` and `AnyKeyPressed`; `clicked` opens the editor if the cell is editable, so a double click must not begin a second edit. The current cell must be visible as such, as keys act on it.
  Mouse: the release that never comes and the second button as the Global Constraints say.
- [ ] **Step 5: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Properties: a Qt table with editors for text and numbers`.

---

### Task 7: How an edit ends, and apply to all

**Files:**
- Modify: `src/WEDProperties/WED_PropertyDelegate.qt.{h,cpp}`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 4 to 6.
- Produces, in `WED_PropertyDelegate.qt.h`:

```cpp
QWidget *	WED_GetCellEditor(const QAbstractItemView * view);			// null if none is open
bool		WED_EndCellEdit(QAbstractItemView * view, bool save);		// at once. false if none is open, or if WED_IsWriting. Also for the hierarchy
```

- [ ] **Step 1: Write the failing tests.**
  - `applyToAll`: runway, taxiway and sign selected. Ctrl+Return, Alt+Return and Ctrl+Tab after typing a heading; Ctrl+Return in an untouched 91.256789; Ctrl+click on a check box, Alt+Space on it: all have the value, in one step. What can't be edited and other kinds stay as they are. Ctrl released between the key and the write still counts; Ctrl pressed after the key doesn't.
  - `endCellEdit`: `WED_EndCellEdit(v, true)` has made the step when it returns, and the second call is false. With `false`: no step.
  - `runwayRenameAsks` in the table, by Return, Tab and a click elsewhere: as in Task 4. In the dialog's loop a timer calls `WED_EndCellEdit(v, true)`: it does nothing, and nothing crashes. A click on a check box that ends such an edit, with its release lost in the dialog: the box changes once, and the next click works. `W/run-check9/nest2.cpp` shows the crash, `W/run-plan9/guard.cpp` that the guard helps.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Modifiers.** An override of `eventFilter` in the delegate notes Ctrl or Alt at Return, Enter, Tab and Backtab, before Qt's; it passes all else to Qt's, `ShortcutOverride` too (part 10 needs that for Escape). `editorEvent` looks at the event itself for check boxes. `setModelData` uses `WED_PropertyModel::AllRole` if so, and forgets it. If `GetEditor` is false: with "all" `setData` with an invalid `QVariant`, else nothing.
- [ ] **Step 4: `WED_EndCellEdit`:** nothing while `WED_IsWriting()`, as Qt still uses the editor then. Else emit the delegate's own signals `commitData` and `closeEditor(NoHint)`; both are public. A `QPointer` to the editor between them. The editor is deleted later and hidden until then: `WED_GetCellEditor` skips hidden ones, as `HierarchyView::Editor` does it, but takes any widget that the view has as an editor, not only a `QLineEdit`.
- [ ] **Step 5: The hierarchy** uses both in `EndEdit`, `Editor` and `HasTypedName`, in place of its own code. All its tests with an editor pass unchanged.
- [ ] **Step 6: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 7: Commit** `Properties: apply to all, and one way to end an edit`.

---

### Task 8: Editors for choices, roads, lines and files

**Files:**
- Modify: `src/WEDProperties/WED_PropertyDelegate.qt.{h,cpp}`, `src/WEDProperties/WED_PropertyModel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 3 to 7.
- Produces, in `WED_PropertyDelegate.qt.h`:

```cpp
QPixmap		WED_LinePicture(const set<int>& lines, int height, qreal scale);	// one beside the other. Null for none, and for -1
// in WED_PropertyView:
std::function<void(const QModelIndex& at, bool all)>	on_file;	// a file is wanted for it. From the event loop
```

- [ ] **Step 1: Write the failing tests.**
  - `choices`: a click opens the list. Down and Return choose. F2 and a letter open the list and change nothing. Escape: nothing, no editor left. An entry whose `second` is false in the dictionary is disabled. A value that isn't in the list shows as text, and leaving it changes nothing.
  - `lines`: the cell shows a picture per line, the list has pictures and names. "None" takes the line away. A taxiway whose nodes have different lines: the box shows nothing chosen, and leaving it changes nothing.
  - `fileCells`: a click asks for a file once, from the event loop, and opens no editor.
  - `applyToAll`, `openedFieldSavesNothing` and `endCellEdit` get rows for a choice (Ctrl held while it is picked), a line and a road. For `endCellEdit` the list is open: no popup is left.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The editors.**
  - Choices: `QComboBox`, filled from `WED_PropertyChoices`, the enum value as item data, road types sorted by text. `activated` is `done(true)`; `done` notes the modifiers of the event that chose.
  - Line pictures: the resource `ENUM_Name(line) + ".png"` (`src/WEDResources/line_types`), with `GUI_LoadResource` and `QPixmap::loadFromData`, as `XQt_SetIcon` does it. A line placement with a custom line has the value -1: no `ENUM_Name` for that. The model gives `WED_LinePicture` as `DecorationRole` for sets of the domain `LinearFeature`, and no text; for None and lines without a picture the text.
- [ ] **Step 4: The view's `edit`:** for a file property queue `on_file` and return false. Else Qt's; for choices pass no event for `EditKeyPressed` and `AnyKeyPressed`. Afterwards open the list of a `QComboBox` for a click, F2 or a letter, but not for Tab. `showPopup` runs a loop on the Mac: `XWinQtLoop`, and the view can be gone after it. `WED_EndCellEdit` first hides the list.
- [ ] **Step 5: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Properties: editors for choices, roads, lines and files`.

---

### Task 9: An editor in a popup, and several choices

**Files:**
- Modify: `src/WEDProperties/WED_PropertyDelegate.qt.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 6 to 8.
- Produces, in `WED_PropertyDelegate.qt.h` (part 10 uses all of it):

```cpp
// An editor that needs more room than a cell. It fills the cell and owns a popup with the content below it. Closing the popup ends the edit.
class WED_PopupEditor : public QWidget {
public:
	WED_PopupEditor(QWidget * parent, QWidget * content);
	void						Open(void);			// below the cell, or above it if there is no room; inside the screen
	void						Close(void);		// without a call of on_end
	std::function<void(bool save)>	on_end;			// from the event loop, once. false after Escape
	QWidget *					Content(void) const;
};
```

- [ ] **Step 1: Write the failing tests.**
  - `severalChoices`: two ticks and a click outside: one step. Return and Space work; a held Space ticks once. Escape drops both ticks. Tab into the cell opens it, and Tab leaves it with saving.
  - `keepsUnknownValues`: a set with a value that isn't in the dictionary: tick another one, and it is still there.
  - `popupStaysOnTheScreen`: cells at the lower and right edge of the screen, on systems that tell where a window is.
  - `popupTakesEscape`: a `QEvent::ShortcutOverride` for Escape in the popup is accepted, so no shortcut of the window gets the key.
  - `applyToAll`, `openedFieldSavesNothing` and `endCellEdit` get rows for a set (Ctrl+Return): no popup is left.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Several choices: `QListWidget` with check boxes in a `WED_PopupEditor`, at most 20 rows high. `GetEditor` adds the values of the cell that aren't in the list.
  `WED_PopupEditor`: an event filter on frame and content for Escape (its `ShortcutOverride` too), Return and Tab, and for `Hide` of the frame. `on_end` goes through a queued call. `Close` first switches it off. The view opens one always, however the edit began, and passes no event for keys. `WED_EndCellEdit` calls `Close` before it saves.
- [ ] **Step 4: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Properties: several choices are ticked in one go`.

---

### Task 10: Taxi signs: their code and their picture

**Files:**
- Create: `src/WEDWindows/WED_SignModel.{h,cpp}`, `src/WEDWindows/WED_SignWidget.qt.h`, `src/WEDWindows/WED_SignWidget.qt.cpp`
- Modify: `src/WEDWindows/WED_Sign_Editor.{h,cpp}`, `src/WEDMap/WED_PreviewLayer.cpp` and `src/WEDWindows/WED_GroupCommands.cpp` (their include), `src/WEDProperties/WED_PropertyModel.qt.cpp`, `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced; part 10 uses them):**

```cpp
// WED_SignModel.h, no UI: moved here as they are: sign_token, sign_data, glyph_tex_info, lookup_glyph. New, from WED_Sign_Editor:
struct sign_edit {
	sign_data		data;
	int				side = 0, start = 0, end = 0;		// front or back; the selection. end is where the caret is
	parser_color_t	color = sign_color_yellow;
	void	Moved(void);								// was selection_changed
	void	Erase(void);								// was delete_selection
	void	Insert(parser_glyph_t g, parser_color_t c);	// was replace_selection, with its rules for the separator
};

// WED_SignWidget.qt.h
QPixmap	WED_SignPicture(const string& code, int height, qreal scale);	// both sides. Null if the code can't be read
```

- [ ] **Step 1: Write the failing tests.**
  - `signModel`: for ten codes, among them one with a back side, one with arrows, `{@L}A{@Y,^r}B-C`, a critical area and one with a separator: `from_code` then `to_code` gives what the old functions give (write the strings down from a run before moving them). `Insert`, `Erase` and `Moved` on them, by the same way.
  - `signPicture`: at height 16 and scale 2 it is 32 device pixels high, has the aspect of `calc_width`, and yellow and black in it. Null for "no {sign".
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Split `WED_Sign_Editor.cpp`.** The old editor uses `sign_edit` from now on; the sign tool still needs it until part 10. It keeps `plot_token`, `RenderSign` and its drawing.
- [ ] **Step 4: The picture.** `taxi_sign.png` once as a `QImage` through `GUI_LoadResource`; each glyph with `QPainter::drawImage` and `SmoothPixmapTransform`. Rows of `glyph_tex_info` count from the top of the picture; the 4 pixels of an inner border are cut as `plot_token` does it. Compare one with the old drawing in a picture that you look at. `QPixmapCache` for what the table and later the tree ask for at each paint. The model's `DecorationRole` gives the picture (height of the font) and the text goes; if it is null, the text stays.
- [ ] **Step 5: Run** all of `WEDQtTest`. Expected: 0 new failures; the sign tool's tests too.
- [ ] **Step 6: Commit** `Taxi signs: their code without a user interface, and their picture in Qt`.

---

### Task 11: The sign editor

**Files:**
- Modify: `src/WEDWindows/WED_SignWidget.qt.h`, `src/WEDWindows/WED_SignWidget.qt.cpp`, `src/WEDProperties/WED_PropertyDelegate.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `sign_edit` and `WED_SignPicture` (Task 10), `WED_PopupEditor` (Task 9).
- Produces, in `WED_SignWidget.qt.h`:

```cpp
class WED_SignWidget : public QWidget {
public:
	bool	SetCode(const string& code);			// false if it can't be read
	string	GetCode(void) const;
	bool	IsChanged(void) const;
};
```

- [ ] **Step 1: Write the failing tests.**
  - `signEditor`: a click on a sign's cell opens it. Type "a", then "b": the code has AB in the present colour. Alt+R and "3": a red 3. Alt+Left: an arrow. Numpad 9: right-up. Left, Shift+Left, Backspace, Delete, Down and typing on the back side. A click on a glyph of the palette inserts it. Return saves in one step; Escape drops; a click outside saves. Opened and closed: no step, also for a code that `to_code` would write differently.
  - A sign with an unreadable code gets a text field.
  - `applyToAll` and `endCellEdit` get a row for a sign.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The widget.** Above, a field with front and back, labelled; caret by a `QBasicTimer` with `QApplication::cursorFlashTime()`; selection in the palette's highlight. Below, the palette: a `QListWidget` in icon mode, all legal glyphs by colour, with the parser's names as tips and no focus of its own. It needs no hit test of ours. Keys from `WED_Sign_Editor::HandleKeyPress`, with `QKeyEvent::key()`, as Option changes the text on a Mac. Accept `ShortcutOverride` for the keys with Alt that it uses, else a menu opens or a shortcut runs. A mouse drag that selects ends at a move without the button.
- [ ] **Step 4: The delegate** puts it into a `WED_PopupEditor`.
- [ ] **Step 5: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Taxi signs: an editor in Qt`.

---

### Task 12: The texture editor

**Files:**
- Create: `src/WEDTCE/WED_TextureEditor.qt.h`, `src/WEDTCE/WED_TextureEditor.qt.cpp`
- Modify: `cmake/WED.cmake`; `src/WEDTCE/WED_TCE.{h,cpp}` only if needed
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `XWinQtCanvas` and the pattern of `WED_LibraryPreviewWidget.qt.cpp`.
- Produces (part 10 replaces its two option widgets):

```cpp
// Shows the texture of the selected draped orthophoto, and moves its corners. An undo operation is open during a drag.
class WED_TextureEditor : public QWidget {
public:
	WED_TextureEditor(WED_Archive * archive, IResolver * resolver);
	~WED_TextureEditor();
	void	EndDrag(void);				// closes the operation: what was dragged so far is one step. Nothing if there is no drag
	void	Detach(void);				// from WED. Draws nothing from then on
};
```

- [ ] **Step 1: Write the failing tests,** with a draped orthophoto of the test library (`WriteTestLibrary` has none: add a small `.pol` with a PNG of one colour; it writes text files only so far. Look which tests count what is in the library).
  - `textureEditor`: with it selected, the canvas shows the texture (a pixel of the PNG's colour); with nothing selected, the window's colour. A drag of a corner with the Vertex tool: one step "UVmap Modification", and the node's UV changed. With the Marquee tool: "UVbounds Modification". Wheel and right drag change the view, not the document. "Snap To Grid" and "Click selects Subtexture" change the tools' properties.
  - `textureDragIsInterrupted_data`: a command (`wed_ZoomAll` through `DispatchHandleCommand`), `EndDrag()`, `hide()`, a move without a button, the window loses the focus, the other tool, the right button pressed as well. Each after a press on a corner and a move: one step, no open operation (`gui_Undo` works and takes exactly that back), and the later release does nothing.
  - `textureHover`: a move over a corner without a button, and Ctrl pressed and released there without a move, each paint the canvas again.
  - `textureDragAndMap`: after an interrupted drag, a drag on the map is one step.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** In the `.qt.cpp` a class derived from `WED_TCE`, without a parent, that overrides `Refresh` (`canvas->update()`) and `GetMouseLocNow` (the last place). The canvas sets its bounds in logical pixels, starts each frame with `GUI_GraphState::BeginFrame`, and flips y as the preview does. Its `Draw` starts no event loop and changes no layout: Qt also calls it inside `resizeEvent`. Buttons: left 0, right 1, middle 2. `setMouseTracking(true)`: `WED_TCE::MouseMove` redraws the handles under the mouse, and a modifier key changes them too, so redraw on `KeyPress` and `KeyRelease` of one as well (an event filter on `qApp`, as the canvas needn't have the focus; look if `XQtKeyTracker` can tell it). Wheel through `XQt_WheelDelta`.
  Tools, layer and wiring come from the constructor of `WED_TCEPane` without its toolbar, table and scroller: both tool adapters and `WED_TCEDebugLayer` are layers, `SetMapLogicalBounds(0,0,1,1)`, `ZoomShowAll`, `archive->AddListener`. Marquee is first active, as today. Two checkable `QToolButton`s with text in a `QButtonGroup`; beside them the option of the tool, a `QComboBox` or `QCheckBox` made from its only property through `IPropertyObject`.
  **A command can come during a drag,** as our canvas has no `BeginDefer` as `GUI_Window` has it. The tools are ready for that: `WED_HandleToolBase::PreCommandNotification` runs before each dispatched command and commits what was dragged. After it the tool has no drag, so further moves and the release do nothing. Not chosen: holding the command back, because that queue belongs to the window's own gesture and may not nest.
  `EndDrag` is for all that isn't a dispatched command: the panel hides, the release is lost, the window loses the focus, a quit from the Dock. If the left button is down for the tool: `KillOperation(true)`, which commits a drag of a handle and unregisters the tool, also after `PreCommandNotification`. Then ignore moves and the release until the next press. `XQt_IsReleaseLost` at the press: then don't begin.
- [ ] **Step 4: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Texture editor: a Qt widget round the old tools`.

---

### Task 13: Tests that need an old text field use the map's tool options

Many tests reach WED's own cell editor through the old Selection tab. That editor lives on in the map's tool options until part 10. This task moves the tests that are about it, before the tab goes, so that Task 15 changes only what is about properties.

**Files:**
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced, part 10 uses it):** `EditOption(doc)` in `RunningWEDTests`: chooses the Taxi Routes tool and opens its "Name" option, all text selected.

- [ ] **Step 1: Write `EditOption`.** `Collect` finds the table of the options by its `WED_ToolInfoAdapter`, as `doubleClickFinishesShape` does it. If WED draws the options wider than the map of a small window, use `SetDefaultWindow`.
- [ ] **Step 2: Move these to it,** each with the same point as before: `panelFocusEndsOldEdit`, `otherFocusChangesLeaveEditOpen`, `clickInLibraryEndsEdit`, `floatingPanelEndsEditOfItsDocument`, `mousePanelEndsEachEdit`, `clickInOldAreaKeepsItsEdit`. Their rows for line and sign use the options of the Taxilines and Sign tools. "The value is kept" now means the tool's property, not the document's.
- [ ] **Step 3: `unitChangeEndsOpenEdits`** gets a row on a tool option with a length, if a tool has one; its rows on "Width" and "Length" stay until Task 15.
- [ ] **Step 4: Write down in the report** what `git grep -n "FindCell(\|EditName(\|GUI_Splitter\|GUI_TabPane"` still finds, with the task that takes it (the lists in Tasks 15 and 17). A use that is in neither list: name it.
- [ ] **Step 5: Run** all of `WEDQtTest`. Expected: 0 new failures. No change outside the test.
- [ ] **Step 6: Commit** `Tests: the old text field is tested in the map's tool options`.

---

### Task 14: The panel

A class with tests of its own. WED doesn't use it yet, so the old tabs stay as they are until Task 15.

**Files:**
- Create: `src/WEDProperties/WED_PropertyPanel.h`, `src/WEDProperties/WED_PropertyPanel.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 2 to 12; `XWin::AddPanel`; `GUI_QtFocus`.
- Produces:

```cpp
// WED_PropertyPanel.h, no Qt. The properties of the selected objects in a panel "properties" at the right, with the choice of the map mode.
// Who deletes it, and when: as WED_HierarchyPanel.
class WED_PropertyPanel : public GUI_Listener {
public:
					WED_PropertyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver, int width, int height);
	virtual			~WED_PropertyPanel();
	void			EndEdit(bool save);				// a value that is typed becomes a command, or is dropped. Also ends a drag in the texture editor
	bool			HasTypedValue(void) const;		// an editor is open, and has another value than the object
	void			ShowMode(int mode);				// tab_*. Only shows it; the map has it already
	virtual	void	ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam);
	...
};
```

- [ ] **Step 1: Write the failing tests,** each with a panel in a window that the test makes, on a document of the test. `bigHierarchy` and `treeCommandsOfModerator` do that with the hierarchy.
  - `propertyPanelRefills`: another selection, undo, redo, delete: columns and rows are those of the model for the new selection, and no step comes from the panel. If nothing about the rows and columns has changed, the model isn't reset.
  - `propertyPanelModes`: a click on each tab sends its command to the parent; a parent that refuses it: the old tab is shown again. The names are short, the tool tips full. `ShowMode` sends nothing. "Texture" shows the texture editor, the others the table. The panel floats, then "Texture" is chosen for the first time: it stays where it is, open and with its size, and the canvas shows the picture. Leaving "Texture" ends a drag there.
  - `copyToAll`, `removeKey`: the two entries of the context menu; "Copy" is missing for one object and disabled for a read-only property; "Remove" is there only for metadata keys. With several airports it removes the key of the one that was clicked.
  - `fileProperty`: a reference image chosen for one object, and with Ctrl for all: one step, the path as the old table wrote it. While the dialog is open another object is selected: the path goes to the first one. Cancel: no step.
  - `writesOfOthers`: `WED_WriteProperty` is called from outside for a runway's name, with a question; in its loop another object is selected. The panel fills itself once the write is done, not before.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The panel.** Margins, spacing, struct `Widgets`, signal context and destructor as in `WED_HierarchyPanel.qt.cpp`. One `GUI_QtFocus`; the focus proxy of the panel's widget is the table.
  - Tabs: a `QTabBar` named `"mode"`, `setExpanding(false)`, `setDocumentMode(true)`, `setDrawBase(false)`, `setElideMode(Qt::ElideNone)`, `setUsesScrollButtons(true)`, from one table of command, short name and full name (Design 3; the full ones as in the menu). `currentChanged` sends the command: `DispatchCanHandleCommand`, then `DispatchHandleCommand`; if it is refused, `ShowMode` with the old one. The window can be gone after it: `XWinQtKeep`. `ShowMode` blocks the signal. Making the control, reading and showing it stand together in one place; nothing else knows what it is, as it may become a box later.
  - Below, table and texture editor in a `QStackedLayout` with `StackAll`: the canvas lies under the table and is never hidden by the mode. Qt can make a floating panel's window anew when its first OpenGL widget appears; `WED_LibraryPreviewWidget.qt.cpp` avoids that in the same way. `setEnabled(false)` for the one below, so that Tab doesn't go there. Leaving "Texture" calls `EndDrag`.
  - `ReceiveMessage`: `viewport()->update()` for `msg_ArchiveChanged` and `msg_ArchiveChangedEphemerally` (which comes once per changed object, so do no more there). For `msg_ArchiveChanged` also start a single-shot timer of 0 ms. Its slot is `Refill`: if `WED_IsWriting()`, `WED_AfterWriting` starts the timer again, once. If the panel can't be seen, note it and do it on `Show`. If `WouldChange`: `WED_EndCellEdit(true)`, `Fill`, then the current cell again by `Find`, with the property's row alone if the object is gone; the focus goes to the table if the editor had it.
  - `on_file`: as `AcceptEdit` does it for `gui_Cell_FileText` (`LookupPath`, `GetFilePathFromUser`, `ReducePath`), with the ID and the name noted before and fetched again after, in `XWinQtLoop`.
  - The context menu as the Global Constraints say: "Copy to All Selected Objects" (`AllRole` with an invalid `QVariant`), and "Remove <key>" (`WED_DeleteProperty`). It notes ID and name, not an index. An open editor is saved before the menu shows.
- [ ] **Step 4: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Properties: a panel with the table and the modes of the map`.

---

### Task 15: The panel replaces the old panes

**Files:**
- Modify: `src/UI/XWin.qt.h` (`layout_version`, one more), `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDWindows/WED_Menus.h`, `src/WEDMCP/WED_MCPCommandNames.cpp`, `src/WEDMap/WED_MapPane.cpp`, `src/WEDMap/WED_Map.cpp`, `src/WEDProperties/WED_PropertyPane.{h,cpp}` (`MouseMove`)
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:** Consumes: Tasks 13 and 14. Produces: `WED_DocumentWindow::GetProperties()` for the tests, as `GetHierarchy()`, and `struct Properties` in the test.

- [ ] **Step 1: A helper for the tests,** `struct Properties { Doc doc; QDockWidget * dock; QTabBar * mode; WED_PropertyView * table; QRect Cell(const string& name, int column = 0) const; void Click(...); void Edit(const string& name); QWidget * Editor(void) const; }`, as `struct Hierarchy`. `EditName(doc, what)` goes through it, so most tests that use it need no change.
- [ ] **Step 2: Port what uses the old table.**
  - With `Properties`: `closeDuringPopup` (its rows for the close box and Windows' `SC_CLOSE` stay), `closeDuringCellEdit`, `commaDecimalLocale`, `gestureLeavesNothingBehind`, `alertTakesTheFocus`, `editorSurvivesTheMouse`, `unitChangeEndsOpenEdits` (Task 16 finishes it), and `updateMetadataKeepsTypedText`, `aptImportKeepsTypedText`, `gatewayImportKeepsTypedText`, `gatewayExportKeepsTypedText`, `validateClickKeepsTypedText`. In the last one the value is saved when the other window gets the focus, no longer at the click: check only that it isn't lost.
  - `dragFromTheProperties` keeps "does nothing, and the next click edits"; its splitter part goes.
  - Delete `propertiesHaveTheWholeHeight`, `splittersFitAfterResize`, `splittersComeBack`. In `storedPlaceStays`, `oldWindowPrefsStay` and `libraryLayoutIsPerUser` take out what looks for a `GUI_Splitter` or drags it; Task 17 writes new checks of widths there. `oldHierarchySplitterStays` is about the file only and stays.
- [ ] **Step 3: Write the failing tests.**
  - `propertiesFollowSelection`: Ctrl+click in the tree, a pick on the map, Revert: columns and rows are those of the model for the new selection; no step comes from the panel.
  - `panelEditsAreCommands`: for each kind in `EDITS`: edit in the panel of document A, `WED_MCP_SetProperties` in a command in B: same JSON, one step each. **This is the acceptance check of the main plan;** parity itself never touches the pane.
  - `treeFollowsTheTable`: Name, Locked and Hidden edited in the table show in the tree at once, and the other way round.
  - `selectionChangesUnderEditor`: with typed text, then with an open list and with an open set: select another object with `doc.Select`, or delete the object through its archive, then wait: the value is in the old object or nowhere, never in the new one; no popup is left; the focus is in the table; the next click works.
  - `renameAsks` gets the table as a second place to rename from, with its rows for Return, Tab, map, row, command, strip, close box: in the question's loop another object is selected and `msg_DocWillClose` is sent. The refill comes once the write is done, then the table shows the other one.
  - `modeIsTheMaps`: each tab gives the filter's title (`SetTabFilterMode`); each `wed_Map*` command sets tab and map; "Texture" shows the texture editor. An edit that is open is saved by a change of the mode. A command in a drag in the texture editor: the drag is one step, then the command. In moderator mode a click in the tree changes map and tab.
  - `hiddenPropertiesWait`: with the panel closed, 100 changes of the selection reset the model not once; opened, it shows the last. The same behind another tab.
  - `valuesFollowDrag`: a node selected, dragged on the map: before the release `data` gives the new latitude and the table has been painted (count paint events of the viewport, as `Paints` does), the model isn't reset, and an aborted command (`StartCommand`, change, `AbortCommand`) paints it again. Count the messages of a drag of 1000 objects once, for the report.
  - `clickOutsidePopup`, on X11 by a real press through the window: a set is open with a tick, the press goes down on a node on the map and drags it. The set's step is made first, then the drag's, and no command starts inside another.
  - `popupsOfAFloatingPanel`: the panel floats: a list and a set open beside their cell, and close with a press in the document's window.
- [ ] **Step 4: Run them.** Expected: they don't compile.
- [ ] **Step 5: The window.** `prop_tabs`, the six panes, `mTCEPane` and `mMainSplitter2` go; `mMapPane` takes the centre of the packer, sticky at all sides. The panel is made last of all, width `zw[0] - main_split2 - <PM_DockWidgetSeparatorExtent>`. **For that the window must have its size before any panel is made:** move the block that reads `window/x_loc` to `window/height` and calls `SetBoundsSafe`, and the one that reads the splits, in front of `mLibraryPanel`. `SetPanelLayout`, `PositionWasNotStored` and `Show` stay where they are, after all panels.
  In `HandleCommand`, `ReceiveMessage` (`msg_DocWillClose`) and `PanelButton`, beside `mHierarchy->EndEdit`: the same for the properties. `delete` it beside `mHierarchy`.
  `PlaceSplitters`, `KeepMovedSplitters`, `RightWidth`, `WidthOnScreen`, `WantedWidth`, `GLReshaped`, `mPlacedRight`, `mOpenedWidth`, `mRoom`, `MIN_RIGHT_WIDTH` go with the splitter. `mStoredSplit` keeps what was read or its default (`width / 5`, `width * 2 / 3`, half and a third of the height), and all four are written through `OldSplit`; `mOldSplitRoom` has a value for each. Restore Frames is `ShowAllPanels()`. `SetMinContentSize` gets the map's minimum: 200 x 200.
  `wed_autoOpenPropPane`, `wed_autoClosePane` and `mAutoOpen` go, in `WED_Menus.h` and `WED_MCPCommandNames.cpp`, in both switches of `HandleCommand` and in `CanHandleCommand`. Three places send them: `WED_MapPane.cpp` and `WED_Map.cpp`, and `WED_PropertyPane::MouseMove`, which goes although its file stays until Task 18. Without them `editorSurvivesTheMouse` checks that a move over the map sends no command at all.
  After `Map_HandleCommand` has done a `wed_Map*` command: `ShowMode(mMapPane->GetTabFilterMode())`. In `WED_MapPane::ReceiveMessage` the branch that takes any message for a tab goes: nothing sends one any more, and an archive message would else become a mode. If the old tabs' first message has set the mode at the start, the constructor of `WED_MapPane` does that now.
- [ ] **Step 6: Run** all of `WEDQtTest`, `XWinQtTest` and phases 1 to 3. Expected: 0 new failures.
- [ ] **Step 7: Commit** `Properties: the panel replaces the old tabs`.

---

### Task 16: Typed values that aren't lost

Part 8 did this for names, and Task 15 has put the properties beside them. This makes one function for all panels, finds the gaps, and does the unit of length.

**Files:**
- Modify: `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDWindows/WED_SettingsDialog.qt.cpp`, `src/WEDCore/WED_ValidateList.qt.cpp`, `src/WEDImportExport/WED_MetadataUpdate.cpp`, `WED_AptIE.cpp`, `WED_GatewayImportDialog.qt.cpp`, `WED_GatewayExportDialog.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_PropertyPanel::EndEdit`, `HasTypedValue`; from part 8 `WED_HierarchyPanel::EndEdit`, `HasTypedName`, `msg_DocWillClose`, `WED_DocumentWindow::PanelButton`.
- Produces, in `WED_DocumentWindow` (part 10 uses both):

```cpp
void			EndEdits(bool save);				// in all its panels
static void		EndAllEdits(void);					// in all documents, also in the map's tool options
```

- [ ] **Step 1: Write the failing tests.**
  - `typedValueIsKept_data`: the rows of `typedNameIsKept`, and "map" (a click), "tree", "mode" (a command), each after typing 33 into Width without Return: the width is 33, where the document is saved also in the file, and after "Duplicate" both have it. One helper for both tests, not a copy. "Close box" also with a runway's illegal new name: the question comes, then the one about saving.
  - `undoDropsTypedValue`, `redoUnderTableEditor`: as `redoUnderEditor` and `undoUnderEditor`.
  - `shortcutUnderPopup`: Ctrl+S and Ctrl+Z while a list, a set and a sign are open. Either the command comes, then the rules above hold; or Qt keeps the key, then nothing changes. Write down which, for each system.
  - `unitChangeEndsOpenEdits` in the table: 30 typed in the old unit, then the other one is chosen: the width is 30 in the old unit. The documents that aren't in front also have an editor: Qt closes it when the window loses the focus, so check values and steps only. The texts in all tables are in the new unit at once.
- [ ] **Step 2: Run them.** Expected: "Ctrl+S, saved before" FAILS (`gui_Save` is refused, as the document isn't dirty), and `EndAllEdits` doesn't compile. If others fail, they are gaps of Task 15.
- [ ] **Step 3: Implement.** `HandleCommand`: Undo and Redo `EndEdits(false)`, all others `EndEdits(true)`. `EndEdits(true)` also at `msg_DocWillClose` and in `PanelButton`. `gui_Save` can be done if `HasTypedValue()`, too.
- [ ] **Step 4: Preferences.** `WED_SettingsDialog.qt.cpp` calls `WED_DocumentWindow::EndAllEdits()` before `gIsFeet` changes. It goes through a static set of the document windows, calls `EndEdits(true)` in each, then `GUI_TextTable::EndAllEdits()`. One of them can close a window: copy the set, and look each one up again. Afterwards the tables redraw (`RedrawAll` redraws only OpenGL widgets: add the viewports of `QAbstractItemView`s).
- [ ] **Step 5: The five calls of `GUI_TextTable::EndOpenEdits`** in the list of problems, Update Metadata, and the imports and the upload. They protected the old table from a new selection. The four commands come through `HandleCommand` now, and a click in the list of problems takes the focus, which saves. A tool option isn't changed by a selection. So they go, in `WED_ValidateList.qt.cpp` with the `FocusChain` in front of it, if the five `*KeepsTypedText` tests pass without them, on both systems. If one is still needed, it becomes `EndEdits(true)` of that document. The ones in `GUI_QtFocus` and `GUI_Window::PanelButton` stay until part 10.
- [ ] **Step 6: Run** all of `WEDQtTest`. Expected: 0 new failures.
- [ ] **Step 7: Commit** `Properties: typed values aren't lost`.

---

### Task 17: Hierarchy at the right, widths, stored windows

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`, `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/UI/XWin.qt.h` (`layout_version`, one more)
- Test: `test/qt/WEDQtTest.cpp`, `test/qt/test_xwin.cpp`, `test/mcp/test_phase2.py`

**Interfaces (produced):**
- `WED_HierarchyPanel`'s constructor gets `int width` at its end, and calls `AddPanel("hierarchy", "Hierarchy", xwin_panel_right, width, box)` without `behind`. That parameter of `AddPanel` stays, with its tests.
- `void XWin::LeaveRoomForContent(int side);	// after Show. If the panels at that side are wider than the content, they get 2/5 of what both have`

- [ ] **Step 1: Write the failing tests.**
  - `roomForContent` in `test_xwin.cpp`: panels at the right 700 of 1000: 2/5 after the call, those at the left as before; 300 of 1000: nothing changes; a floating or closed panel doesn't count.
  - `rightPanels`: `NEED_SCREEN(1750, 1000)`; new document, stored with that size and `main_split2` 1400: hierarchy above the properties, each about half as high, both 350 wide (give or take 10); with `prop_split` 300 the properties are 300 high; library and preview at the left as before; the content ends at 1400, give or take 2, as in the old window. Close and open each, float each, Restore Frames: the first layout is back.
  - `rightPanelsOnSmallScreen_data`, with the window made as if the screen had that size: a document stored 2560 wide with `main_split2` 1700, at 1366 x 768: **the map (content) is at least 600 wide,** and still so after Restore Frames. A user's layout from a window of 2560, at 1366: at least 500. A document without a stored size: the right side is a third of the 1024 that the window is made with, as today, and the map gets the rest when it is maximized. At 1024 x 768 and 800 x 600 nothing is outside the window, and at 1024 the table shows at least 5 rows. Made larger again, the panels keep their widths and the map gets the rest. A document at its own size, 1750 with `main_split2` 1400, isn't changed.
  - `oldWindowPrefsStay`: a file with all four values has the same ones after saving, also with each panel closed, floating or moved. A file with values beyond the window, or without any, gets values that leave 100 pixels for each pane. `storedPlaceStays`: the widths of the docks instead of the dragged splitter; dragging the separator between the panels changes nothing in the file.
  - Look at each test that stores `main_split2` and say in the report what it still checks: `documentAppearsAtItsSize`, `libraryLayoutOfLargerWindow`, `offscreenPositionIsReachable`, `savedSizeStays`, `maximizedAtOnceIsStored`, `missingPositionIsStoredAsShown`, `oldHierarchySplitterStays`.
  - The tests of the hierarchy that need it behind the library make that themselves with `tabifyDockWidget` in their helper: `hiddenTreeGetsNoKeys`, `treeRenames` (its last part), `typedNameIsKept`, `renameAsks` ("library" and "tab of the library"). `treeSelects` in both places.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: The window.** The hierarchy is made before the properties, so it is the upper one; the properties' height is `window/prop_split`, so a file from an old WED opens as it was left. `AddPanel` gives a height only if another panel is at that side already, which is so now.
  `LeaveRoomForContent(xwin_panel_right)` right after `Show()`: before it, a layout from `SetPanelLayout` hasn't its sizes yet. Only with `HasStoredSize(inDocument)`: else the window becomes maximized later, and the rule would see 1024. And after `ShowAllPanels` in Restore Frames, as the first layout is from before the rule. It is one `resizeDocks` with a docked panel of that side, then `PanelsChanged`.
- [ ] **Step 4: Phase 2.** The strip has two buttons at each side now. `find_strip(scratch, "left")` expects two, in the block that part 8 wrote for three; add the same for the right side, with hierarchy and properties. **`find_strip` was never really tested at the right:** with a layout changed by hand it once found 5 buttons for 3. A likely reason: it takes each new look of the area for a button, and there the tree or the table changes too. Find the reason, repair it, and check it on both systems with one of the two closed and with the library moved to the right.
- [ ] **Step 5: Run** all of `WEDQtTest`, `XWinQtTest` and phases 1 to 3. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Hierarchy and properties at the right, and one rule for their width`.

---

### Task 18: The old code goes

**Files:**
- Delete: `src/WEDProperties/WED_PropertyPane.{h,cpp}`, `WED_PropertyTable.{h,cpp}`, `src/WEDTCE/WED_TCEPane.{h,cpp}`, `src/GUI/GUI_TabPane.{h,cpp}`, `GUI_TabControl.{h,cpp}`, `GUI_ChangeView.{h,cpp}`, `GUI_Splitter.{h,cpp}`, `GUI_SimpleTableGeometry.{h,cpp}`, and the pictures `tabs.png`, `sider.png`, `tce_tools.png` with their lines in `WED.rc` and `WED.cmake`
- Modify: `src/GUI/GUI_Table.{h,cpp}` (`GUI_Side`), `src/GUI/GUI_TextTable.{h,cpp}` (`GUI_TextTableSide`, `GUI_TextTableHeaderProvider`, `GUI_HeaderContent`), `cmake/WED.cmake`, `test/qt/WEDQtTest.cpp`

- [ ] **Step 1: Delete.** Before each deletion, `git grep -nw` over `src`, `cmake` and `test`. If there is another user, leave it and say so in the commit. `propertyWrites` loses the half with the old table and keeps the literal values. The test's own helpers and includes for the old table go: `FindCell` if only the tool options still use it is reduced to those, `FindPane<GUI_Splitter>`.
  **Leave the rest of `GUI_TextTable` alone,** also what looks unused now: part 10 deletes the file. `WED_ToolInfoAdapter` stays too.
- [ ] **Step 2: Run** all of `WEDQtTest`, `XWinQtTest` and phases 1 to 3, and build all targets. Expected: 0 new failures.
- [ ] **Step 3: Commit** `The old property panes and splitters are gone`.

---

### Task 19: Signs in the hierarchy

Part 8 left this to part 9 (decision 126).

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyModel.qt.cpp`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:** Consumes: Tasks 7, 10 and 11.

- [ ] **Step 1: Write the failing test.** `treeSigns`: the row of a `WED_AirportSign` shows the picture and no text, its tool tip is the code; an unreadable code shows as text. A search still finds the code, and letters still jump to it. Double-click and F2 (Return on the Mac) open the sign editor; a letter and Return save one step "Change Name"; `EndEdit(true)` while it is open saves, `EndEdit(false)` drops, and `gui_Save` is possible while it holds a change. Rows with a sign are as high as the others. In `namesNotToEdit` the sign's row goes; the taxi route on a runway stays. A row for a sign in `typedNameIsKept`.
- [ ] **Step 2: Run it.** Expected: FAIL.
- [ ] **Step 3: Implement.** `WED_SignPicture` as `DecorationRole` of the name column, its height that of the row's text. The text stays available to the search and to `keyboardSearch`; the tree's delegate leaves it out when it draws. That delegate uses `WED_PropertyDelegate::MakeEditor`, `SetEditor` and `GetEditor` for signs and Qt's own for all else, and opens the popup however the edit began. `HasTypedName` and all else that asks the editor for its text goes through `GetEditor`.
- [ ] **Step 4: Run** all of `WEDQtTest`; `bigHierarchy` is in it and must not become slower. Look at a picture of the tree in light and dark. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Hierarchy: signs as pictures, with their editor`.

---

### Task 20: A walk through a list is one undo step

Each arrow key or letter in the hierarchy is a step "Change Selection", and each row in the list of problems a "Select Invalid". WED keeps 100 steps, so a walk pushes the user's edits out. A held key is one step already (132).

**Files:**
- Modify: `src/WEDCore/WED_UndoMgr.{h,cpp}`, `src/WEDCore/WED_UndoLayer.h`, `src/WEDCore/WED_Archive.{h,cpp}`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`, `src/WEDCore/WED_ValidateList.qt.cpp`, `docs/knowledge/wed-object-model.md`, `wed-ui-panes.md`, `wed-validation.md`, `docs/bug-punch-list.md`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
// WED_Archive, and the same in WED_UndoMgr. Directly after a commit (nothing if that made no step, or anything came after it): that step was one of a walk through a list. If the one before it was too,
// has the same name, and both only change the selection, they become one: undo goes back to the selection from before the walk.
void	JoinWalk(void);
```

**Only who asks for it is joined.** Clicks, picks on the map, the MCP server and commands stay a step each: a selection that somebody has built up with ten Ctrl+clicks must come back with one undo.

- [ ] **Step 1: Write the failing tests.**
  - `walkIsOneStep`: in the tree a click, then Down, Down, "h", Shift+Down: two steps, the click and the walk. One undo gives the selection of the click, one redo that of the end. The same with five rows in the list of problems, and letters in its search.
  - `walkEnds_data`: a rename, a click, a pick on the map, a click in the tree between two presses: each begins a new walk. A click on the row before the last, Down, Down (nothing to select any more), Up: the click is a step of its own, and the walk one.
  - `walkKeepsTheRest`: 150 presses after one edit: the edit can still be undone. **Save in the middle of a walk, one more press, undo: the document counts as changed; undo and redo to the saved state: it doesn't.** `MarkUndo`, two presses, `UndoToMark`: exactly the state at the mark. A redo list goes at the first press. A 100-step list is still full of what was there.
  - `GetUndoNames` and the menu's "Undo Change Selection" are right after each.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement.** `CommitCommand` stays as it is: it counts, purges the redo list and sends `msg_ArchiveChanged`. `JoinWalk` comes after it. It marks the newest layer. It joins only if the layer below is marked too, both hold nothing but the one `WED_Select` (look at the objects in the layer, not at the change flags), and the names are equal. Joining is: delete the newer layer, as the older one has the state from before the walk, and take one from `mOpCount` and from `mUndoSinceMark`. **Not across a save or a mark:** if `mOpCount` or `mUndoSinceMark` is 1 after the commit, the state between the two was the saved or the marked one: then leave both, and the newest begins the next walk. An undo or redo makes new layers: without a mark, so a walk ends there.
  The hierarchy calls it in `Select`, behind its own `CommitOperation` and nowhere else, as `Select` returns early if nothing changes: a call from `Settle` would then mark an older step. It does so if a key made the selection (`mKeyHeld` in `Settle` tells it), not for the mouse and not for the step that Tab makes after a rename. The list of problems calls it for each "Select Invalid".
- [ ] **Step 4: Adapt the tests that count such steps** (24 places name "Change Selection"), but only where keys follow keys: name each in the commit.
- [ ] **Step 5: Run** all of `WEDQtTest` and phases 1 to 3. Expected: 0 new failures. Parity in Task 21 compares the newest undo step's name and isn't touched by this.
- [ ] **Step 6: Commit** `Undo: a walk through the hierarchy or a list of problems is one step`, with the punch list entry "Walking through the list of problems, or the hierarchy" gone.

---

### Task 21: MCP, phases, parity

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/WEDProperties/WED_PropertyDelegate.qt.cpp`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp` (descriptions), `docs/knowledge/wed-mcp.md`
- Test: `test/mcp/test_phase2.py`, `test/qt/WEDQtTest.cpp`

**Interfaces (produced):** `static bool XWin::IsSynthetic(void);	// inside MousePanel or KeyPanel`

- [ ] **Step 1: Write the failing tests.**
  - `syntheticClickOpensNoPopup`: `MousePanel` on a choice, a line, a set, a sign and a file opens nothing and returns, with no editor left behind; `KeyPanel` with F2 or a letter on such a cell neither. On a text or number cell a click opens the field, `KeyPanel` types into it, and Return saves. A check box changes with a click. The same for a sign in the tree.
  - Phase 2, new block: select a runway with `set_selection`, find the row "Width" by clicking down the table until `dump_document` shows the change after `key` "3", "3", return; one step in the undo list. `execute_command wed_MapTexture`, `wed_MapLights`, `wed_MapSelection`: the picture of the map changes and `get_state` is alive after each. A `mouse` drag in the texture editor changes a UV in the dump.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement.** `MousePanel` and `KeyPanel` refuse a `QComboBox` and other widgets that open popups (123), but they can't see that a cell would make one. On a Mac the list of a box runs an event loop inside the click, which would hang the server, and with a box in the focus `KeyPanel` refuses all keys. So the view's `edit` returns false for these kinds and for files while `XWin::IsSynthetic()`; the tree's delegate for signs as well. The tool's description says: for these kinds use `set_properties`. The tabs can be clicked; for one behind the scroll buttons use the command.
- [ ] **Step 4: Run** phases 1 to 3 on both systems. Expected: `0 failure(s)`.
- [ ] **Step 5: Parity:** `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Once with the default layout, once with all panels closed (a copy of `W/run-plan7/wed-closed.sh` with a new `closed.prefs`, as the layout's version changed). Expected: `0 difference(s)` in both. With the default layout `map_rect` in `steps.json` must be as wide as in `W/ref2` (319 to 1400) or wider, give or take 2. The panels are made in a window that has its size already (Task 15), so look at the left edge too. All WEDs start as the rules above say, with the address of a local Gateway.
- [ ] **Step 6: Commit** `MCP: the properties panel`.

---

### Task 22: A real airport, checks by hand, documents

**Files:**
- Modify: `docs/knowledge/` `wed-ui-panes.md`, `gui-framework.md`, `wed-map-and-tce.md`, `wed-entities.md`, `wed-mcp.md`, `wed-design-principles.md`, `index.md`, `log.md`; `docs/bug-punch-list.md`; `docs/superpowers/qt-widgets/decisions.md`, `slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 9 only)

- [ ] **Step 1: A real large airport,** the copy that part 8 used (`.superpowers/sdd/2026-12-25-qt-part8-hierarchy/run-task11/klax-base`, copied again; nothing is loaded from the Gateway, and nothing of it is committed), with `W/real-xp`. Times against `W/baseline-WED`: click on one object, everything in the airport selected, one heading for all of them, a drag of 1000 objects with the panel open. Write down counts and times. The commit at the end of a drag must not take longer than in the old WED, which built six tables then.
- [ ] **Step 2: By hand,** with real mouse events and pictures that you look at: dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11; text twice as large.
  - Each kind of property once, its popup near the lower and right edge of the screen, and in a floating panel. Shortcuts (Ctrl+S, Ctrl+Z) while a list and a sign editor are open.
  - Signs, lines and lights: sharp, readable in light and dark, the same as in the old WED side by side. Signs in the tree too.
  - The texture editor docked, floating and after a drag of the panel (on X11 the preview was black then), with a wrapping and a plain texture.
  - The same ten edits in the old and the new WED: the saved files differ only in the window's values.
  - A window of 1366 x 768, with a new document and with one from a larger screen: put pictures into the report.
  - Rename a runway that a taxi route and a sign refer to, from the table and from the tree: "Rename", "Keep old", and a new legal name.
  - Moderator mode: a click in the tree changes map and tab together.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 3: AddressSanitizer,** if a build is at hand (slice-report.md says how): the tests of Tasks 3 to 20. If not, say so.
- [ ] **Step 4: Knowledge articles.** Each task has kept its own up to date; here search for `WED_PropertyTable`, `WED_PropertyPane`, `WED_TCEPane`, `GUI_TabPane`, `GUI_Splitter`, `mAutoOpen`, `WidthOnScreen`, `PlaceSplitters`. New in `wed-ui-panes.md`: the three layers and who may use which; why `Fill` runs from a timer and ends the edit first; that Return saves from the event loop; that modifiers are noted at the key; how a popup editor is built and why it isn't the popup itself; the map's mode and its commands; `WED_IsWriting` and what may not happen then; `LeaveRoomForContent`. In `wed-map-and-tce.md`: `EndDrag` and why there is no defer. In `wed-entities.md` `PropertyInfo_t`, and that a setter can show a dialog and replace the command (`WED_Runway`). `index.md` and one line per article in `log.md`.
- [ ] **Step 5: Punch list.** Remove, each only if a test shows it: text typed in a table cell without Enter; a property that should be hidden shows garbage; the strip button under a screen reader. **Rewrite for the map's tool options, where they stay until part 10:** typed text, the shared double-click state, raw pointers in the cell trap, the WED editors in `GUI_TextTable.cpp`. In "Large documents" the six tables go, with new numbers. The Texture tab's keys and stored view stay open, with the new names: `v` and `e`, and `tce/*`, whose code went with `WED_TCEPane`.
- [ ] **Step 6: Decisions,** what the tasks haven't logged yet, from the next free number, in the form Question, Options, Choice, Reason, Reverse: table and not a form (Design 1); one table, and tabs with short names for the mode, for now, with the place to change it (2, 3); the mode belongs to the map, with a command for each (3); the texture editor as a page, no host for old panes (4, answers 31); a command ends a drag there (Task 12); the order at the right, widths that belong to the user, and one rule for a right side wider than the map, also if the user wanted it so (5, Task 17); line edits, not spin boxes (6); sets in one step (6); roads and lines as one list (6); a click opens the editor, letters too (7); Tab as Qt does it (8); "Copy to All" in a menu (9); equal values make no step (Task 3); check boxes for Locked and Hidden (6); a field closes when the window loses the focus, Qt's default (7); walks as one step, and only walks (Task 20). In 14, 31, 89, 117, 118, 121 and 126 one line that says which entry changes them.
- [ ] **Step 7: Report.** Mark part 9 as done in `slice-report.md`, with results, times and "What users notice". **Name the tabs as cheap to change into a box, with the place.** Its points for part 9 are done; the pane widths that snap back and the small panes of a shrunken window went with the splitter. A right side that was narrowed on a small screen stays so on a larger one, as the layout is the user's. New for part 10: tool options with `WED_PropertyDelegate::MakeEditor`; then `GUI_TextTable`, `WED_Sign_Editor`, `WED_Line_Selector`, `WED_Road_Selector`, `EndOpenEdits`, `EndAllEdits` and `FocusMoved`'s bridge go. New for part 11: the manual's chapter "The Editing Tabs", apply to all, and its pictures. Later: the property inspector. Put the list below in.
- [ ] **Step 8: Commit** `Docs: part 9, the properties panel`.

**To check on Windows and on a Mac (goes into the report):**

1. All MCP scripts, and the test programs where CI doesn't run them.
2. Mac: the list of a choice opens with the click, in the native style, and Cmd+W does nothing while it is open. Return opens a cell there (Qt's default).
3. Mac: Command and Option with Return, a check box and a choice apply to all. Option with a letter and arrows in the sign editor.
4. The sign editor and the list of check boxes close with a click outside, also on another window and another program, and save once.
5. A typed value, then the Dock's Quit, a logout, the close box.
6. The tabs, with their scroll buttons, rows and check boxes in the styles of Windows 11 and the Mac, light and dark; the label column's width.
7. The texture editor on a Retina screen and with an old graphics driver.
8. Popups at the edge between two screens with different scale.
9. The file dialog for a reference image, with a path that isn't ASCII, on Windows.
10. A screen reader: property, object and value are read; pictures of signs have only a tool tip.
11. Numpad arrows in the sign editor with Num Lock on and off.
12. A runway renamed in the table by a click on the map or on a check box, with the question answered: nothing is dragged, and the box changes once.

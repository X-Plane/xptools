# Qt Widgets Part 9: Properties Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The property pane with its seven tabs becomes a Qt table in a dock panel at the right, below the hierarchy. The texture editor lives on in the same panel, and the old panes and splitters go.

**Architecture:** What a property's value is, how it reads and how it is written sits in plain functions without Qt (`WED_PropertyEdit`). `WED_PropertyModel` shows them as a table with one column per selected object. `WED_PropertyDelegate` makes the editors. `WED_PropertyPanel` puts them together with the tabs for the map mode and the texture editor. The document stays the truth; the model keeps only IDs and names.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts.

**Spec:** part 9 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11", "Approved design") and everything about part 9 in `docs/superpowers/qt-widgets/slice-report.md`. Part 8 (`docs/superpowers/plans`, or `W/run-plan8`) is built and is the model for this part.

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
- `earth.wed.xml` keeps its format. **One user action is one undo step, and an action that changes nothing is none.**
- No `WED_Thing *` is kept across a command: IDs, and a fresh `Fetch`, which can return null.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`: `XWinQtKeep` round Qt code that calls WED, then a check of `owner`; `XWinQtLoop` round what runs an event loop.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Unrelated bugs go into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages.
- Read first: `docs/knowledge/wed-design-principles.md`, `wed-object-model.md`, `wed-entities.md`, `wed-ui-panes.md`, `gui-framework.md` ("Qt panels"), `wed-map-and-tce.md` ("WEDTCE"), `wed-mcp.md`.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest name` runs one test, `"name:row"` one row.
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only. No `pkill` or `killall`.
- `W` is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores. `W/baseline-WED` is the old WED, `W/ref2` the parity reference, `W/real-xp` an X-Plane folder with the real library.
- **Prototypes in `W/run-plan9/`,** on a stand-in for the document: `props.inc` (model, delegate, popup editor), `keys.cpp` (view), `behave.cpp` and `guard.cpp` (what was tried), `look.cpp`, `style.inc` (check boxes), `limit.cpp` (widths), `speed.cpp`. Sources, not rules; where they differ, this plan is right.
- **Go by names, not line numbers.** They are from before parts 5, 6 and 8. If a named thing isn't there, look with `git log -S`.
- "Both systems" means `wayland` and `x11`. "0 new failures" means compared with a run before your change.

## Review Focus

1. **A typed value, and then Ctrl+S, the close box, a quit from the Dock, another map mode or a change of the length unit comes before Return:** the value is in the document, as one step, in the unit it was typed in. `typedValueIsKept`, `unitChangeEndsOpenEdits` (Task 10).
2. **A field is opened, looked at and left:** nothing is saved, no step, and 45.1234 m stays 45.1234. But Ctrl+Return in it still gives its full value to all others. `openedFieldSavesNothing`, `applyToAll` (Tasks 5 and 6).
3. **"45,5" is typed or pasted where a number belongs:** it is 45.5, not 45 and not 455. `numbersAsTyped` (Task 5).
4. **The selection changes while an editor or its popup is open, or a runway's rename asks a question in the middle of the write:** what was typed goes to the object it was typed for, or is dropped by Undo and Redo. Nothing crashes. `selectionChangesUnderEditor` (Task 9), `runwayRenameAsks` (Tasks 3, 5 and 9).
5. **A command, a hidden panel or a lost release in the middle of a drag in the texture editor:** the undo operation is closed, the drag is one step, and the next command works. `textureDragIsInterrupted` (Task 8).

## Design

**1. The table stays: a property per row, a selected object per column.** That is what the approved design says, and what users know: they compare runway ends, nodes and signs side by side. A form for the whole selection ("Multiple values") is the later property inspector. It can use `WED_PropertyEdit` and `WED_PropertyDelegate::MakeEditor` as they are, because neither knows the table.

**2. One table instead of six.** The six data tabs are identical `propPane_Selection` tables with an empty filter. They differ only in what the map shows and locks. WED builds all six again at each change of the document. Now there is one table, and the tab is what it always was: a mode of the map.

**3. The mode is a `QTabBar` above the table,** with short names so that most of them fit: Selection, Pavement, Taxi, Lights, 3D, Exclusion, Texture. The full names are the tool tips. Qt's scroll buttons reach the rest (`look-right.png`). **The mode belongs to the map.** A tab sends a command, the map does it, and the window tells the tabs. Today `wed_MapATC` and its likes, which moderators use, change the map and leave the tab wrong. The seven commands are also a group with a check mark in the View menu, for narrow panels and the keyboard.
A box "Show" would always fit but takes two clicks and hides what modes there are. **The maintainer has been asked and may still choose it.** So only two places in `WED_PropertyPanel.qt.cpp` know what the control is: where it is made, and `ShowMode`.

**4. The texture editor is a page of the same panel,** shown when the mode is Texture. It gets no host for old panes. `WED_TCE` and its tools stay, drawn by an `XWinQtCanvas` as the library preview is. Its toolbar becomes two `QToolButton`s, its two options a box and a check box. Not chosen: a panel of its own, as it is of use only in that mode.

**5. Place.** At the right, hierarchy above, properties below, as it has always been. Without a stored layout the panels get what the right side had (`window/main_split2`, `window/prop_split`), minus Qt's separator. After that the layout is the user's, as with the library, and not the document's. `QMainWindow` replaces the last two splitters and all width rules of `WED_DocumentWindow` but one: **if a window opens with a right side wider than the map, the right side gets 2/5 of what both have.** That keeps the room of today when a document or a layout comes from a larger screen; Qt alone takes everything from the map.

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

**7. What starts and ends an edit.** A click opens the editor, also the list of a choice, as today. F2 and typing do it too; both are Qt's. Return and Tab save, Escape drops, and any loss of the focus saves: all Qt's. So does each command, save, close and quit, as in part 8. Undo and Redo drop.
**A write can open a dialog:** renaming a runway asks "Really use new name ?", or commits, starts a second command "Smart Runway Rename" and tells what it changed (`WED_Runway::PropEditCallback`). While a write is on the stack, nothing ends an edit or resets a model; that waits until the write is done.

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

Qt is no problem here. Real objects cost more: `GetNthPropertyInfo` copies a string for each property of each object. `bigSelection` (Task 4) measures that.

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
- **Check boxes in dark mode** (`checks.png`): contrast of the frame to its base 1.6 with Breeze's colours and 2.1 with Fusion's own, radio buttons 1.0. With Task 1: 3.9 to 5.2. Light stays as it is.

**Nobody has tried yet,** with the task that meets it first:
- the frame of check boxes on a real dark desktop (Task 1);
- times with real objects (Task 4), and how often the archive's message for a change comes in a drag (Task 9);
- pictures of signs and lines from WED's resources, sharp at 150 % (Tasks 6 and 7);
- the texture tools outside a `GUI_Window` (Task 8);
- `WED_TCE` as a pane without a parent, and a canvas that lies under the table, in a floating panel too (Tasks 8 and 9);
- a real runway rename from the table and the tree, with its alerts (Tasks 3, 5 and 9);
- a press on the map while a popup of the table is open: Qt sends it on after the popup has closed (Task 9, on X11 with a drag);
- whether a menu shortcut arrives while a popup of the table is open (Task 10);
- a popup below a floating panel, on Wayland and X11 (Task 9);
- these widths in WED, also in a window that starts maximized (Task 11);
- the file dialog from a cell (Task 9);
- the tab bar in the Mac's style;
- Windows, Mac, a screen reader.

### What goes, and what stays until part 10

Goes in Tasks 9 to 12: `WED_PropertyPane`, `WED_PropertyTable`, `WED_TCEPane`, `GUI_TabPane`, `GUI_TabControl`, `GUI_ChangeView`, `GUI_Splitter`, `GUI_SimpleTableGeometry`, `GUI_Side` and `GUI_TextTableSide`, `tabs.png`, `sider.png`, `tce_tools.png`; `PlaceSplitters`, `KeepMovedSplitters`, `RightWidth`, `WidthOnScreen`, `WantedWidth`, `mAutoOpen`, `wed_autoOpenPropPane`, `wed_autoClosePane`. `GUI_FormWindow` and `GUI_FilterBar` go with parts 6 and 8.

**Stays, as the map's tool options use it (`WED_ToolInfoAdapter` in `WED_MapPane`):** `GUI_Table`, `GUI_TextTable` with all its pictures, `GUI_TextField`, OGLE, `WED_Sign_Editor` (the sign tool), `WED_Line_Selector`, `WED_Road_Selector` (the road tool, `WED_CreateEdgeTool`; the comment at `prop_RoadType` that says only `WED_RoadEdge` has it is wrong), `GUI_QtFocus` with `EndOpenEdits`, `GUI_TextTable::EndAllEdits`, the strip button that ends an edit. Also `GUI_ScrollerPane`, `GUI_ToolBar`, `GUI_Packer`, `GUI_Button`. `OldSplit` stays until the maintainer drops old versions.

**What part 8 leaves for this part to share** (its Task 5, found by name; if a name isn't there, look at how it was built):
- the guard round the rename of a runway in `WED_HierarchyPanel`: the write is counted, the refill is only noted, `EndEdit` does nothing. Task 3 moves it into `WED_PropertyEdit`, so that both panels ask the same function, and `on_rename` writes with `WED_WriteProperty`;
- the code in `WED_HierarchyPanel::EndEdit` that ends an open editor: becomes `WED_EndCellEdit` (Task 5);
- `HasTypedName`, `msg_DocWillClose`, `WED_DocumentWindow::PanelButton` and the switch at the start of `HandleCommand`: Task 10 adds the properties to each.

**Deferred by name, from the slice report:** the focus on a panel's title and the library's click on its margin in `AddPanel`, and `FocusMoved`: with part 10, as they end edits in the tool options. `PanelsChanged`, `BarHeight`, `GetClientSize`, `XQt_WindowAround`: part 10. A panel at the bottom that loses its side: part 10. Keys and stored view of the texture editor: punch list. "Apply to all" for names in the tree: not planned.

### What users notice (for the report)

- The properties are a panel that can be hidden, moved and floated. The panel layout is forgotten once more. The hierarchy is at the right again, above them.
- The width of the right side belongs to the user, not to the document. If it is wider than the map when a window opens, it gets 2/5 of the room.
- Check boxes and radio buttons have a visible frame in dark mode.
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
- Going to another program or window saves and closes an open field. Before, it stayed open.
- Column widths go back to normal with each new selection.
- In the texture editor the scrollbars go. The wheel zooms and the right button moves, as before.

---

### Task 1: Check boxes that can be seen in dark mode

Fusion draws the frame of a check box or radio button in a darker colour of the window, in dark mode nearly that of the base. Only `QPalette::Window` decides it (`outline()` in Qt's `qfusionstyle_p_p.h`, and `PE_IndicatorRadioButton`), so no palette role can repair it without changing the windows. A frame with the keyboard's focus is drawn in the highlight colour, though, and that can be used.

**Files:**
- Modify: `src/UI/XQtApp.qt.cpp`, `docs/knowledge/gui-framework.md`
- Test: `test/qt/XWinQtTest.cpp`

- [ ] **Step 1: Write the failing test,** Linux only. `checksCanBeSeen`, rows "check box", "radio button", "check box in a list" (`QTreeWidget`), each with a dark palette (`QPalette(QColor(32, 35, 38))`, Base 20, 22, 24, Text 252, 252, 252, set on the widget) and with a light one. Grab the widget, off and enabled. In the dark one a pixel of the frame has a contrast of at least 3 to the base (WCAG's formula, as in `W/run-plan9/style.cpp`). In the light one the picture equals that of `QStyleFactory::create("Fusion")`. A dark one that has the keyboard's focus keeps the highlight colour.
- [ ] **Step 2: Run it:** `test/qt/headless.sh wayland build_Release/XWinQtTest checksCanBeSeen`. Expected: FAIL in the dark rows.
- [ ] **Step 3: Implement.** `#if LIN`, as only there WED uses Fusion. After the `XQtApplication` is made and before `ReplaceOldKDEColors`: `QApplication::setStyle(new XQtStyle("Fusion"));`

```cpp
// Fusion draws the frame of check boxes and radio buttons in a darker colour of the window. On a dark one nobody sees that. No palette
// role changes only this. A frame with the focus gets the highlight colour, so ask for that one, in a grey.
class	XQtStyle : public QProxyStyle {
public:
	using QProxyStyle::QProxyStyle;
	void	drawPrimitive(PrimitiveElement element, const QStyleOption * option, QPainter * painter, const QWidget * widget) const override;
};
```

  For `PE_IndicatorCheckBox` and `PE_IndicatorRadioButton` with a `QStyleOptionButton`, if the base is darker than the text (`lightness()`) and `State_HasFocus | State_KeyboardFocusChange` aren't both set: a copy of the option with both set and `QPalette::Highlight` the middle between Base and Text, `lighter(125)` as Fusion darkens it by that. Else Qt's. Boxes in lists and tables come through the same primitive.
- [ ] **Step 4: Run** both test programs on both systems. Expected: 0 new failures.
- [ ] **Step 5: Look at Preferences** in light and dark, as `W/merge-dbus/dark.sh` starts WED.
- [ ] **Step 6: Commit** `Check boxes and radio buttons can be seen in dark mode`.

---

### Task 2: The map's modes as commands

**Files:**
- Modify: `src/WEDMap/WED_MapPane.{h,cpp}`, `src/WEDWindows/WED_Menus.{h,cpp}`, `src/WEDMCP/WED_MCPCommandNames.cpp`, `docs/knowledge/wed-ui-panes.md` (the submenu indices)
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

- [ ] **Step 1: Write the failing test.** `mapModes`: at first `wed_MapSelection` has the check mark. Each of the seven commands through `DispatchHandleCommand`: `DispatchCanHandleCommand` gives 1 and `ioCheck` 1 for it alone, `GetTabFilterMode` is its `tab_*`. The View menu has a submenu "Map Mode" with seven entries, and "Slippy Map" and "3D Preview Window" still have their own ones.
- [ ] **Step 2: Run it.** Expected: it doesn't compile.
- [ ] **Step 3: Implement.** `SetTabFilterMode` keeps its mode. `Map_HandleCommand` and `Map_CanHandleCommand` know all seven. Submenu "&Map Mode" behind "&Object Density", in the way of `kPavementMenu`, with the names Selection, Pavement, Taxi Routes, Lights and Markings, 3D Objects, Exclusions and Boundaries, Texture. **The submenus behind it are attached by a counted index:** "Slippy Map" 13 becomes 14, and `preview_window_parent` goes up by one in both cases. The old tabs don't follow a command yet, as today; Task 9 replaces them.
- [ ] **Step 4: Run** all of `WEDQtTest` and phase 1 on both systems. Expected: 0 new failures.
- [ ] **Step 5: Commit** `The map's modes are in the View menu`.

---

### Task 3: Reading and writing a property, without a UI

**Files:**
- Create: `src/WEDProperties/WED_PropertyEdit.h`, `src/WEDProperties/WED_PropertyEdit.cpp`
- Modify: `cmake/WED.cmake`, `src/Interfaces/IPropertyObject.h`, `src/WEDEntities/WED_DrapedOrthophoto.cpp`, `src/WEDEntities/WED_LinePlacement.cpp`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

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
// step, if in the end nothing has another value. It can show a dialog, and for a runway's name it can be two commands.
bool	WED_WriteProperty(const vector<WED_Thing *>& things, const string& name, const PropertyVal_t& val);
bool	WED_IsWriting(void);				// one of these two is on the stack. End no edit and reset no model then
void	WED_DeleteProperty(WED_Thing * t, const string& name);						// a metadata key
```

- [ ] **Step 1: Write the failing tests.**
  - `propertyWrites_data`: one row per kind: whole number, number, meters (once with `gIsFeet`), frequency, `Length` of a runway, yes/no, text, sign, choice, several choices, exclusive line set to one, exclusive line set to 0, Locked. Objects and values as in `EDITS` of `test/mcp/test_parity.py`; make them with `WED_MCP_InjectObjects`, as `unitChangeEndsOpenEdits` does.
  - `propertyWrites`: two documents with the same objects. In A `WED_PropertyTable::AcceptEdit` writes, on a table made in the test (`vertical`, `dynamic_cols`, `sel_only` = 1); in B `WED_WriteProperty`. The JSON of both documents is equal except for IDs, and so are the names from `NewSteps`. The same with three objects of different classes selected and `apply_all`. **Also compare with a literal expected value in each row:** Task 12 deletes the table and its half of the test.
  - `writeChangesNothing`: writing the value that is there: false, no step. For three objects of which one has it: one step. Frequency 123.02 over 123.025, which is rounded to that: no step.
  - `writeRespectsRules`: Locked on a ring of a polygon, a hidden property (`"."`) of a draped orthophoto, "Name" and "Width" of a taxi route that has a runway (read-only), a property of the same name and another kind: unchanged, no step.
  - `runwayRenameAsks`: runway "09/27" with a taxi route and a sign that refer to it. To "10/28": the old table and the new function give the same JSON and the same two steps, "Change Name" and "Smart Runway Rename". To "abc" with the answer "Rename": one step. With "Keep old": the old name and no step; the old table leaves an empty one, so compare only the JSON. `WED_IsWriting()` is true in the dialog (ask in the answer's hook) and false afterwards. The same rename in the hierarchy.
  - `propertyTexts`: 5.0 with 5 digits and 2 decimals is "5.00" and "5.00 m". A key of the airport that WED doesn't know has no row. A line placement with a custom line, whose value is -1, reads as an empty text, and writing an empty set to it changes nothing.
  - `deletesTheRightKey`: two airports with three keys each in different order; `WED_DeleteProperty(second, <its middle key>)` removes that one, one step "Delete Meta Data Key".
  - `orthophotoEditIsUndone`: change "Texture Top" of a draped orthophoto, undo: value and nodes are as before. Redo.
- [ ] **Step 2: Run them.** `test/qt/headless.sh wayland build_Release/WEDQtTest propertyWrites writeChangesNothing`. Expected: they don't compile.
- [ ] **Step 3: Implement.** Take the rules from `GetCellContent`, `GetEnumDictionary` and `AcceptEdit` in `WED_PropertyTable.cpp`; find properties by name with `FindProperty`. `units` may lack a zero end: at most 6 characters. A value 0 in a set isn't shown. `can_edit` is false for the world, for hidden properties and for Locked and Hidden of a child of a `WED_GISPolygon`. The command is started on the first object that is really written.
  `PropertyInfo_t` and `PropertyVal_t` get initial values (`units` is `""`), as several getters set only some members. `WED_ReadProperty` sets `val.prop_kind` from `info`: `WED_Airport::GetNthProperty` doesn't for metadata.
  **The setter can change the value** (a frequency is rounded, a runway asks), so read each value back after writing. If none differs from before: `AbortCommand`, else `CommitCommand`. A runway's rename commits the command that is open and starts "Smart Runway Rename"; the one open at the end is closed the same way, and what it did counts as a change. Take the IDs first and `Fetch` each thing anew, as a dialog can run in between.
  `WED_LinePlacement::SetNthProperty` reads the first element of the set: return if there is none, so that "None" does nothing there.
  `WED_IsWriting` is a count that a small struct raises and lowers. The guard that part 8 made in `WED_HierarchyPanel` for a runway's rename goes; the panel asks `WED_IsWriting` instead and renames with `WED_WriteProperty({ thing }, "Name", ...)`. Its own tests must pass unchanged.
- [ ] **Step 4: The orthophoto.** `if (before) StateChanged(wed_Change_Properties);` first in `WED_DrapedOrthophoto::PropEditCallback`. Without it an edit in the new panel isn't an undo step. A commit of its own, `Edits of a draped orthophoto can be undone`; remove "Property edits of a draped orthophoto can't be undone" from the punch list and correct `wed-entities.md`.
- [ ] **Step 5: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Properties: reading and writing without a user interface`.

---

### Task 4: The model

**Files:**
- Create: `src/WEDProperties/WED_PropertyModel.qt.h`, `src/WEDProperties/WED_PropertyModel.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Task 3.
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
  - `propertyModel`: with "Hangar" and a runway selected: columns in the order of the tree, rows as `WED_PropertyNames`; a property that only the runway has is empty and has no flags in the other column. Texts equal `WED_PropertyText`. Yes/no has `Qt::CheckStateRole` and no text; Hidden of an object in a hidden group is `PartiallyChecked`. The name of a taxi route on a runway has no `ItemIsEditable`, and its `ForegroundRole` is the palette's disabled text. The tool tip is the full text. `headerData`: names of the properties, names of the objects (a sign's is its text).
  - A node of a taxiway, and the airport, can be selected and have a column. Nothing selected: 0 columns, 0 rows.
  - `propertyModelIsSound`: `QAbstractItemModelTester` through select, undo, redo, delete, with `Fill` after each. Between a delete and `Fill`, `data` gives nothing and doesn't crash.
  - `bigSelection`: 10 000 objects of four classes, all selected. Print and check: `Fill` below 100 ms, `WouldChange` without a change below 50 ms, `setData` with `AllRole` for Heading below 500 ms. If the first two fail, first look at `WED_PropertyNames`: remember for each class (`GetClass`) the last list of names and compare before inserting. Write the numbers into the commit message.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Order of the columns: walk the tree from the world, but only into parents of selected things; children of polygons and lines count. `WouldChange` computes IDs and names and compares. `setData` takes: a string for texts and numbers, an int for choices, a `QVariantList` of ints for sets, a check state for yes/no; numbers are read with `QLocale::c()`, and text that is no number is refused. It ends in `WED_WriteProperty`. It never calls `Fill`.
- [ ] **Step 4: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Properties: a table model of the selection`.

---

### Task 5: The view, with text, numbers and check boxes

**Files:**
- Create: `src/WEDProperties/WED_PropertyDelegate.qt.h`, `src/WEDProperties/WED_PropertyDelegate.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 3 and 4.
- Produces:

```cpp
class WED_PropertyDelegate : public QStyledItemDelegate {
public:
	explicit WED_PropertyDelegate(QObject * parent);
	// done(save): the user has chosen, the edit can end. SetEditor and GetEditor carry the value. GetEditor is false if it is as SetEditor left it.
	static QWidget *	MakeEditor(QWidget * parent, const IPropertyObject * t, const WED_PropertyCell& cell, std::function<void(bool save)> done);
	static void			SetEditor(QWidget * editor, const IPropertyObject * t, const WED_PropertyCell& cell);
	static bool			GetEditor(const QWidget * editor, const WED_PropertyCell& cell, PropertyVal_t& out);
	// and the overrides: createEditor, setEditorData, setModelData, editorEvent, eventFilter
};

class WED_PropertyView : public QTableView {
public:
	explicit WED_PropertyView(WED_PropertyModel * model);
	std::function<void(const QModelIndex& at, bool all)>	on_file;	// a file is wanted for it. From the event loop
	bool	edit(const QModelIndex& at, EditTrigger trigger, QEvent * e) override;
	bool	open_lists = true;									// see Task 14. Used from Task 6 on
};

QWidget *	WED_GetCellEditor(const QAbstractItemView * view);			// null if none is open
bool		WED_EndCellEdit(QAbstractItemView * view, bool save);		// at once. false if none is open, or if WED_IsWriting. Also for the hierarchy
```

- [ ] **Step 1: Write the failing tests.** A `WED_PropertyView` as a window of its own, on a document of the test. `Cell(name, column)` clicks into a cell. Wait after Return.
  - `openedFieldSavesNothing`: a runway 45.1234 m wide: click, then Return, Tab, or the focus elsewhere: no step, still 45.1234. The same for a name with a byte that isn't UTF-8.
  - `numbersAsTyped_data`: "50.505" is 50.505; "45,5" typed and pasted is 45.5; "12ab" is 12; an empty field with Return stays open, and after the focus goes elsewhere the old value is there. In `de_DE` too (`commaDecimalLocale` shows how).
  - `applyToAll`: runway, taxiway and sign selected. Ctrl+Return, Alt+Return and Ctrl+Tab after typing a heading; Ctrl+Return in an untouched 91.256789; Ctrl+click on a check box, Alt+Space on it: all have the value, in one step. What can't be edited and other kinds stay as they are.
  - `endCellEdit`: `WED_EndCellEdit(v, true)` has made the step when it returns, and the second call is false. With `false`: no step.
  - `runwayRenameAsks` in the table, by Return, Tab and a click elsewhere: as in Task 3. In the dialog's loop a timer calls `WED_EndCellEdit(v, true)`: it does nothing, and nothing crashes. The same in the hierarchy. `W/run-check9/nest2.cpp` shows the crash, `W/run-plan9/guard.cpp` that this helps.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The delegate.**
  - Modifiers: `eventFilter` notes Ctrl or Alt at Return, Enter, Tab and Backtab, before Qt's; `done` notes `QGuiApplication::keyboardModifiers()`; `editorEvent` looks at the event itself for check boxes. `setModelData` uses `WED_PropertyModel::AllRole` if so, and forgets it. If `GetEditor` is false: nothing, or with "all" `setData` with an invalid `QVariant`.
  - `setEditorData` acts only the first time (a dynamic property on the editor). What Qt does on `dataChanged` would overwrite typed text.
  - Numbers start with the rounded text that the cell shows, without the unit, all selected. The full value isn't shown; it counts only as "unchanged". `QDoubleValidator` in standard notation, `QLocale::c()` with `RejectGroupSeparator`; its `validate` first replaces ',' by '.'. No limit on decimals. Whole numbers: `QIntValidator`. No frame, `autoFillBackground`.
  - All other kinds aren't editable yet: `createEditor` gives null.
- [ ] **Step 4: The view.** `NoSelection`, no word wrap, no grid, alternating rows, no corner button. Row height is the font's height plus 8, fixed, set again on `FontChange`; default column 20 average characters; last column stretched; columns scroll by pixels. Headers don't highlight and aren't clickable, property names left. `clicked` opens the editor if the cell is editable.
  `WED_EndCellEdit`: nothing while `WED_IsWriting()`, as Qt still uses the editor then. Else send the delegate's own signals `commitData` and `closeEditor(NoHint)`; both are public. The editor is deleted later, so mark it, and let `WED_GetCellEditor` skip it.
- [ ] **Step 5: Use `WED_EndCellEdit` in `WED_HierarchyPanel::EndEdit`,** in place of its own code.
- [ ] **Step 6: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 7: Commit** `Properties: a Qt table with editors for text and numbers`.

---

### Task 6: Editors for choices, lines, roads, sets and files

**Files:**
- Modify: `src/WEDProperties/WED_PropertyDelegate.qt.{h,cpp}`, `src/WEDProperties/WED_PropertyModel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 3 to 5.
- Produces, in `WED_PropertyDelegate.qt.h`:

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

QPixmap		WED_LinePicture(const set<int>& lines, int height, qreal scale);	// one beside the other. Null for none, and for -1
```

- [ ] **Step 1: Write the failing tests.**
  - `choices`: a click opens the list. Down and Return choose. F2 and a letter open the list and change nothing. Escape: nothing, no editor left. An entry whose `second` is false in the dictionary is disabled. A value that isn't in the list shows as text, and leaving it changes nothing.
  - `severalChoices`: two ticks and a click outside: one step. Return and Space work; Escape drops both ticks. Tab into the cell opens it, and Tab leaves it with saving.
  - `lines`: the cell shows a picture per line, the list has pictures and names. "None" takes the line away. A taxiway whose nodes have different lines: the box shows nothing chosen, and leaving it changes nothing.
  - `keepsUnknownValues`: a set with a value that isn't in the dictionary: tick another one, and it is still there.
  - `applyToAll` and `openedFieldSavesNothing` get rows for a choice (Ctrl held while it is picked), a line, a road, a set (Ctrl+Return) and `endCellEdit` for a choice with its list open and for a set: no popup is left.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: The editors.**
  - Choices: `QComboBox`, filled from `WED_PropertyChoices`, the enum value as item data, road types sorted by text. `activated` is `done(true)`.
  - Line pictures: the resource `ENUM_Name(line) + ".png"` (`src/WEDResources/line_types`), with `GUI_LoadResource` and `QPixmap::loadFromData`, as `XQt_SetIcon` does it. A line placement with a custom line has the value -1: no `ENUM_Name` for that. The model gives `WED_LinePicture` as `DecorationRole` for sets of the domain `LinearFeature`, and no text; for None and lines without a picture the text.
  - Several choices: `QListWidget` with check boxes in a `WED_PopupEditor`, at most 20 rows high. `GetEditor` adds the values of the cell that aren't in the list.
  - Signs get a `QLineEdit` until Task 7.
  - `WED_PopupEditor`: an event filter on frame and content for Escape, Return and Tab, and for `Hide` of the frame. `on_end` goes through a queued call. `Close` first switches it off.
- [ ] **Step 4: The view's `edit`:** for a file property queue `on_file` and return false. Else Qt's; for choices and popups pass no event for `EditKeyPressed` and `AnyKeyPressed`. Afterwards open the list of a `QComboBox` for a click, F2 or a letter, but not for Tab; open a `WED_PopupEditor` always. `showPopup` runs a loop on the Mac: `XWinQtLoop`. `WED_EndCellEdit` first hides the list or calls `Close`.
- [ ] **Step 5: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Properties: editors for choices, lines, roads, sets and files`.

---

### Task 7: Taxi signs

**Files:**
- Create: `src/WEDWindows/WED_SignModel.{h,cpp}`, `src/WEDWindows/WED_SignWidget.qt.h`, `src/WEDWindows/WED_SignWidget.qt.cpp`
- Modify: `src/WEDWindows/WED_Sign_Editor.{h,cpp}`, `src/WEDMap/WED_PreviewLayer.cpp` and `src/WEDWindows/WED_GroupCommands.cpp` (their include), `src/WEDProperties/WED_PropertyDelegate.qt.cpp`, `WED_PropertyModel.qt.cpp`, `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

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
class WED_SignWidget : public QWidget {
public:
	bool	SetCode(const string& code);			// false if it can't be read
	string	GetCode(void) const;
	bool	IsChanged(void) const;
};
```

- [ ] **Step 1: Write the failing tests.**
  - `signModel`: for ten codes, among them one with a back side, one with arrows, `{@L}A{@Y,^r}B-C`, a critical area and one with a separator: `from_code` then `to_code` gives what `W/baseline-WED`'s code gives (write the strings down from a run of the old functions before moving them).
  - `signPicture`: at height 16 and scale 2 it is 32 device pixels high, has the aspect of `calc_width`, and yellow and black in it. Null for "no {sign".
  - `signEditor`: a click on a sign's cell opens it. Type "a", then "b": the code has AB in the present colour. Alt+R and "3": a red 3. Alt+Left: an arrow. Numpad 9: right-up. Left, Shift+Left, Backspace, Delete, Down and typing on the back side. A click on a glyph of the palette inserts it. Return saves in one step; Escape drops; a click outside saves. Opened and closed: no step, also for a code that `to_code` would write differently.
  - A sign with an unreadable code gets a text field.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Split `WED_Sign_Editor.cpp`.** The old editor uses `sign_edit` from now on; the sign tool still needs it until part 10. It keeps `plot_token`, `RenderSign` and its drawing.
- [ ] **Step 4: The widget.** `taxi_sign.png` once as a `QImage` through `GUI_LoadResource`; each glyph with `QPainter::drawImage` and `SmoothPixmapTransform`. Rows of `glyph_tex_info` count from the top of the picture; the 4 pixels of an inner border are cut as `plot_token` does it. Above, a field with front and back, labelled; caret by a `QBasicTimer` with `QApplication::cursorFlashTime()`; selection in the palette's highlight. Below, the palette: a `QListWidget` in icon mode, all legal glyphs by colour, with the parser's names as tips and no focus of its own. It needs no hit test of ours. Keys from `WED_Sign_Editor::HandleKeyPress`, with `QKeyEvent::key()`, as Option changes the text on a Mac.
- [ ] **Step 5: Use both.** The model's `DecorationRole` gives the picture (height of the font) and the text goes; if it is null, the text stays. The delegate puts `WED_SignWidget` into a `WED_PopupEditor`.
- [ ] **Step 6: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures; the sign tool's tests too.
- [ ] **Step 7: Commit** `Taxi signs: picture and editor in Qt`.

---

### Task 8: The texture editor

**Files:**
- Create: `src/WEDTCE/WED_TextureEditor.qt.h`, `src/WEDTCE/WED_TextureEditor.qt.cpp`
- Modify: `cmake/WED.cmake`; `src/WEDTCE/WED_TCE.{h,cpp}` only if needed
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `XWinQtCanvas` and the pattern of `WED_LibraryPreviewWidget.qt.cpp`.
- Produces:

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

- [ ] **Step 1: Write the failing tests,** with a draped orthophoto of the test library (`WriteTestLibrary` has none: add a small `.pol` with a PNG of one colour).
  - `textureEditor`: with it selected, the canvas shows the texture (a pixel of the PNG's colour); with nothing selected, the window's colour. A drag of a corner with the Vertex tool: one step "UVmap Modification", and the node's UV changed. With the Marquee tool: "UVbounds Modification". Wheel and right drag change the view, not the document. "Snap To Grid" and "Click selects Subtexture" change the tools' properties.
  - `textureDragIsInterrupted_data`: a command (`wed_ZoomAll` through `DispatchHandleCommand`), `EndDrag()`, `hide()`, a move without a button, the window loses the focus, the other tool. Each after a press on a corner and a move: one step, no open operation (`gui_Undo` works and takes exactly that back), and the later release does nothing.
  - `textureHover`: a move over a corner without a button, and Ctrl pressed and released there without a move, each paint the canvas again.
  - `textureDragAndMap`: after an interrupted drag, a drag on the map is one step.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** In the `.qt.cpp` a class derived from `WED_TCE`, without a parent, that overrides `Refresh` (`canvas->update()`) and `GetMouseLocNow` (the last place). The canvas sets its bounds in logical pixels, starts each frame with `GUI_GraphState::BeginFrame`, and flips y as the preview does. Buttons: left 0, right 1, middle 2. `setMouseTracking(true)`: `WED_TCE::MouseMove` redraws the handles under the mouse, and a modifier key changes them too, so redraw on `KeyPress` and `KeyRelease` of one as well (an event filter on `qApp`, as the canvas needn't have the focus). Wheel through `XQt_WheelDelta`.
  Tools, layer and wiring come from the constructor of `WED_TCEPane` without its toolbar, table and scroller; both tools stay layers, and Marquee is first active, as today. Two checkable `QToolButton`s with text in a `QButtonGroup`; beside them the option of the tool, a `QComboBox` or `QCheckBox` made from its only property through `IPropertyObject`.
  **A command can come during a drag,** as our canvas has no `BeginDefer` as `GUI_Window` has it. The tools are ready for that: `WED_HandleToolBase::PreCommandNotification` runs before each dispatched command and commits what was dragged. After it the tool has no drag, so further moves and the release do nothing. Not chosen: holding the command back, because that queue belongs to the window's own gesture and may not nest.
  `EndDrag` is for all that isn't a dispatched command: the panel hides, the release is lost, the window loses the focus, a quit from the Dock. If the left button is down for the tool: `KillOperation(true)`, which commits a drag of a handle and unregisters the tool, also after `PreCommandNotification`. Then ignore moves and the release until the next press.
- [ ] **Step 4: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Texture editor: a Qt widget round the old tools`.

---

### Task 9: The panel replaces the old panes

**Files:**
- Create: `src/WEDProperties/WED_PropertyPanel.h`, `src/WEDProperties/WED_PropertyPanel.qt.cpp`
- Modify: `cmake/WED.cmake`, `src/UI/XWin.qt.h` (`layout_version`, one more), `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDWindows/WED_Menus.h`, `src/WEDMCP/WED_MCPCommandNames.cpp`, `src/WEDMap/WED_MapPane.cpp`, `src/WEDMap/WED_Map.cpp`, `src/WEDProperties/WED_PropertyPane.{h,cpp}` (`MouseMove`), `src/WEDCore/WED_UndoMgr.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 2 to 8; `XWin::AddPanel`; `GUI_QtFocus`.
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

- [ ] **Step 1: A helper for the tests,** `struct Properties { Doc doc; QDockWidget * dock; QTabBar * mode; WED_PropertyView * table; QRect Cell(const string& name, int column = 0) const; void Click(...); }`, as `struct Hierarchy`.
- [ ] **Step 2: Port the tests that use the old table.**
  - `FindCell` with `false`, `EditName` and `Collect` were for the old Selection tab. The tests of WED's own editor go on with a cell of the map's tool options, whose `WED_ToolInfoAdapter` is there until part 10: a new `EditOption(doc)` chooses the Taxi Routes tool and opens its "Name". That is `panelFocusEndsOldEdit`, `otherFocusChangesLeaveEditOpen`, `clickInLibraryEndsEdit`, `floatingPanelEndsEditOfItsDocument`, `mousePanelEndsEachEdit`, `clickInOldAreaKeepsItsEdit`. Their rows for line and sign use the options of the Taxilines and Sign tools.
  - `closeDuringPopup`, `closeDuringCellEdit`, `commaDecimalLocale`, `gestureLeavesNothingBehind` use `Properties`. `unitChangeEndsOpenEdits` stays on a cell of the tool options here, and Task 10 adds the table.
- [ ] **Step 3: Write the failing tests.**
  - `propertiesFollowSelection`: select, Ctrl+click in the tree, undo, redo, delete, Revert: columns and rows are those of the model for the new selection; no step comes from the panel.
  - `panelEditsAreCommands`: for each kind in `EDITS`: edit in the panel of document A, `WED_MCP_SetProperties` in a command in B: same JSON, one step each. **This is the acceptance check of the main plan;** parity itself never touches the pane.
  - `editorSurvivesTheMouse` gets a row for the table.
  - `selectionChangesUnderEditor`: with typed text, then with an open list and with an open set: select another object with `doc.Select`, or delete the object through its archive, then wait: the value is in the old object or nowhere, never in the new one; no popup is left; the next click works. And with a rename of a runway from the table: select another object in the dialog's loop. The refill waits until the write is done, then the table shows the other one.
  - `valuesFollowDrag`: a node selected, dragged on the map: before the release `data` gives the new latitude and the table has been painted (count paint events of the viewport), the model isn't reset, and an aborted command (`StartCommand`, change, `AbortCommand`) paints it again.
  - `clickOutsidePopup`, on X11 by a real press through the window: a set is open with a tick, the press goes down on a node on the map and drags it. The set's step is made first, then the drag's, and no command starts inside another.
  - `modeIsTheMaps`: each tab gives the filter's title (`SetTabFilterMode`); each `wed_Map*` command sets tab and map; the names are short, the tool tips full; "Texture" shows the texture editor, the others the table. An edit that is open is saved by a change of the mode. A command in a drag in the texture editor: the drag is one step, then the command. The panel floats, then "Texture" is chosen for the first time: it stays where it is, open and with its size, and the canvas shows the picture.
  - `copyToAll`, `removeKey`: the two entries of the context menu; "Copy" is missing for one object and disabled for a read-only property; "Remove" is there only for metadata keys.
  - `hiddenPropertiesWait`: with the panel closed, 100 changes of the selection reset the model not once; opened, it shows the last.
- [ ] **Step 4: Run them.** Expected: they don't compile.
- [ ] **Step 5: The panel.** Margins of 4, struct `Widgets`, signal context and destructor as in `WED_LibraryPanel.qt.cpp`. One `GUI_QtFocus`; the focus proxy of the panel's widget is the table.
  - Tabs: a `QTabBar` named `"mode"`, `setExpanding(false)`, `setDocumentMode(true)`, `setDrawBase(false)`, `setElideMode(Qt::ElideNone)`, `setUsesScrollButtons(true)`, from one table of command, short name and full name (Design 3; the full ones as in the menu). `currentChanged` sends the command: `DispatchCanHandleCommand`, then `DispatchHandleCommand`; if it is refused, `ShowMode` with the old one. `ShowMode` blocks the signal. Nothing else knows what the control is.
  - Below, table and texture editor in a `QStackedLayout` with `StackAll`: the canvas lies under the table and is never hidden. Qt can make a floating panel's window anew when its first OpenGL widget appears; `WED_LibraryPreviewWidget.qt.cpp` avoids that in the same way. `setEnabled(false)` for the one below, so that Tab doesn't go there. Leaving "Texture" calls `EndDrag`.
  - `ReceiveMessage`: `viewport()->update()` for `msg_ArchiveChanged` and `msg_ArchiveChangedEphemerally` (which comes once per changed object, so do nothing else there). For `msg_ArchiveChanged` also start a single-shot timer of 0 ms. Its slot, `Refill`: while `WED_IsWriting()`, start the timer again with 50 ms. If the panel can't be seen, note it and do it on `Show`. If `WouldChange`: `WED_EndCellEdit(true)`, `Fill`, then the current cell again by `Find`, with the property's row alone if the object is gone.
  - `WED_UndoMgr::AbortCommand` tells nobody, so a drag that is given up (moving an airport, "Cancel") would leave moved coordinates in the table. Let it send `msg_ArchiveChangedEphemerally` with `wed_Change_Any` at its end. The 3-D preview, its only other listener, redraws then.
  - `on_file`: as `AcceptEdit` does it for `gui_Cell_FileText` (`LookupPath`, `GetFilePathFromUser`, `ReducePath`), with the ID and the name noted before and fetched again after, in `XWinQtLoop`.
  - Context menu with `popup()`, not `exec()`: "Copy to All Selected Objects", and "Remove <key>" (`WED_DeleteProperty`).
  - Double click must not reach the view as a second edit; the first click has opened the editor.
- [ ] **Step 6: The window.** `prop_tabs`, the six panes, `mTCEPane` and `mMainSplitter2` go; `mMapPane` takes the centre of the packer, sticky at all sides. The panel is made last of all, width `zw[0] - main_split2 - <PM_DockWidgetSeparatorExtent>`, height `prop_split`. **For that the window must have its size before any panel is made:** move the block that reads `window/x_loc` to `window/height` and calls `SetBoundsSafe`, and the one that reads the splits, in front of `mLibraryPanel`. `SetPanelLayout` stays where it is.
  In `HandleCommand`, beside part 8's `mHierarchy->EndEdit`: the same for the properties.
  `wed_autoOpenPropPane`, `wed_autoClosePane` and `mAutoOpen` go, in `WED_Menus.h` and `WED_MCPCommandNames.cpp` too, and in part 8's switch. Three places send them: `WED_MapPane.cpp` and `WED_Map.cpp`, and `WED_PropertyPane::MouseMove`, which goes although its file stays until Task 12. The "hover" rows of the tests go. The width rules go in Task 11; until then let them do nothing.
  After `Map_HandleCommand` has done a `wed_Map*` command: `ShowMode(mMapPane->GetTabFilterMode())`.
- [ ] **Step 7: Run** all of `WEDQtTest` and phases 1 to 3 on both systems. Expected: 0 new failures, except tests of widths and splitters that Task 11 replaces: name them in the commit.
- [ ] **Step 8: Commit** `Properties: a panel with a Qt table`.

---

### Task 10: Typed values that aren't lost

Part 8 did this for names (its Task 5). This adds the properties everywhere, and one function for all panels.

**Files:**
- Modify: `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDWindows/WED_SettingsDialog.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_PropertyPanel::EndEdit`, `HasTypedValue`; from part 8 `WED_HierarchyPanel::EndEdit`, `HasTypedName`, `msg_DocWillClose`, `WED_DocumentWindow::PanelButton`.
- Produces, in `WED_DocumentWindow`:

```cpp
void			EndEdits(bool save);				// in all its panels
static void		EndAllEdits(void);					// in all documents, also in the map's tool options
```

- [ ] **Step 1: Write the failing tests.**
  - `typedValueIsKept_data`: "Ctrl+S", "Ctrl+S, saved before", "close box", "quit" (`TryCloseAll`), "Duplicate", "strip", "library", "map" (a click), "tree", "mode" (a tab), each after typing 33 into Width without Return: the width is 33, for the first four in the file, and after "Duplicate" both have it. "Close box" also with a runway's illegal new name: the question comes, then the one about saving.
  - `undoDropsTypedValue`, `redoUnderTableEditor`: as part 8's tests for names.
  - `shortcutUnderPopup`: Ctrl+S and Ctrl+Z while a list and a set are open. Either the command comes, then the rules above hold; or Qt keeps the key, then nothing changes. Write down which, for each system.
  - `unitChangeEndsOpenEdits` gets the table: 100 typed in meters, then feet are chosen: the width is 100 m. The documents that aren't in front also have an editor: Qt closes it when the window loses the focus, so check values and steps only.
- [ ] **Step 2: Run them.** Expected: "Ctrl+S, saved before", "close box", "quit" and "strip" FAIL, `EndAllEdits` doesn't compile.
- [ ] **Step 3: Implement.** `HandleCommand`: Undo and Redo `EndEdits(false)`, all others `EndEdits(true)`. `EndEdits(true)` also at `msg_DocWillClose` and in `PanelButton`. `gui_Save` can be done if `HasTypedValue()`, too.
- [ ] **Step 4: Preferences.** `WED_SettingsDialog.qt.cpp` calls `WED_DocumentWindow::EndAllEdits()` before `gIsFeet` changes. It goes through a static set of the document windows, calls `EndEdits(true)` in each, then `GUI_TextTable::EndAllEdits()`. Afterwards the tables redraw (`allWidgets()` redraws only OpenGL ones there: add the viewports of `QAbstractItemView`s).
- [ ] **Step 5: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Properties: typed values aren't lost`.

---

### Task 11: Hierarchy at the right, widths, stored windows

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`, `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/UI/XWin.qt.h` (`layout_version`, one more)
- Test: `test/qt/WEDQtTest.cpp`, `test/qt/XWinQtTest.cpp`, `test/mcp/test_phase2.py`

**Interfaces (produced):**
- `WED_HierarchyPanel`'s constructor gets `int width` at its end, and calls `AddPanel("hierarchy", "Hierarchy", xwin_panel_right, width, box)` without `behind`. That parameter of `AddPanel` stays, with its test.
- `void XWin::LeaveRoomForContent(int side);	// after Show. If the panels at that side are wider than the content, they get 2/5 of what both have`

- [ ] **Step 1: Write the failing tests.**
  - `rightPanels`: new document, window 1750 x 1000, `main_split2` 1400: hierarchy above the properties, each about half as high, both 350 wide (give or take 10); with `prop_split` 300 the properties are 300 high; library and preview at the left as before; the content ends at 1400, give or take 2, as in the old window. Close and open each, float each, Restore Frames: the first layout is back.
  - `rightPanelsOnSmallScreen_data`, always with the window made as if the screen had that size: a document stored 2560 wide with `main_split2` 1700, at 1366 x 768: **the map (content) is at least 600 wide.** A user's layout from a window of 2560, at 1366: at least 500. A new document at 1366: at least 600, and the right side a third. At 1024 x 768 and 800 x 600 nothing is outside the window, and at 1024 the table shows at least 5 rows. Made larger again, the panels keep their widths and the map gets the rest. A document at its own size, 1750 with `main_split2` 1400, isn't changed.
  - `oldWindowPrefsStay`: a file with all four values has the same ones after saving. A file with values beyond the window, or without any, gets values that leave 100 pixels for each pane.
  - `treeStillWorksAtTheRight`: `treeSelects`, `hiddenTreeGetsNoKeys` with the properties made a tab in front of the tree by `tabifyDockWidget`.
  - Delete `splittersFitAfterResize`, `splittersComeBack`, and in `storedPlaceStays` and `libraryLayoutIsPerUser` what looks for a `GUI_Splitter`; compare widths of docks there instead.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: The window.** Remove `PlaceSplitters`, `KeepMovedSplitters`, `RightWidth`, `WidthOnScreen`, `WantedWidth`, `GLReshaped`, `mPlacedRight`, `mPlacedProp`, `mOpenedWidth`, `mRoom`, `MIN_RIGHT_WIDTH`. `SetMinContentSize` gets the map's minimum: 200 x 200. `mStoredSplit` keeps what was read or its default (`width / 5`, `width * 2 / 3`, half and a third of the height), and all four are written through `OldSplit`; `mOldSplitRoom` has a value for each. Restore Frames is `ShowAllPanels()` alone.
  The hierarchy is made before the properties, so it is the upper one; the properties' height is `window/prop_split` (Task 9), so a file from an old WED opens as it was left.
  `LeaveRoomForContent(xwin_panel_right)` right after `Show()`: before it, a layout from `SetPanelLayout` hasn't its sizes yet. Only with `HasStoredSize(inDocument)`: else the window becomes maximized later, and the rule would see 1024. It is one `resizeDocks` with a docked panel of that side, then `PanelsChanged`.
- [ ] **Step 4: Phase 2.** The strip has two buttons at each side now. In the block that part 8 wrote for three buttons at the left, expect two; add the same search at the right edge, for hierarchy and properties.
- [ ] **Step 5: Run** both test programs and phases 1 to 3 on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Hierarchy and properties at the right, and no splitters any more`.

---

### Task 12: The old code goes

**Files:**
- Delete: `src/WEDProperties/WED_PropertyPane.{h,cpp}`, `WED_PropertyTable.{h,cpp}`, `src/WEDTCE/WED_TCEPane.{h,cpp}`, `src/GUI/GUI_TabPane.{h,cpp}`, `GUI_TabControl.{h,cpp}`, `GUI_ChangeView.{h,cpp}`, `GUI_Splitter.{h,cpp}`, `GUI_SimpleTableGeometry.{h,cpp}`, and the pictures `tabs.png`, `sider.png`, `tce_tools.png` with their lines in `WED.rc` and `WED.cmake`
- Modify: `src/GUI/GUI_Table.{h,cpp}` (`GUI_Side`), `src/GUI/GUI_TextTable.{h,cpp}` (`GUI_TextTableSide` with its provider), `cmake/WED.cmake`, tests

- [ ] **Step 1: Delete.** If `src/WEDImportExport/WED_GatewayImport.{h,cpp}` still name `WED_PropertyPane` (an include, a forward declaration), remove that. Before each deletion, `grep -rn` over `src`, `cmake` and `test`. If there is another user, leave it and say so in the commit. `propertyWrites` loses the half with the old table and keeps the literal values. Also `gui_Split_*`, prefs `PropertyPane1` and up if anything still names them, and the empty methods of the drag and drop that part 8 left in `WED_PropertyTable`.
  **Leave the rest of `GUI_TextTable` alone,** also what looks unused now: part 10 deletes the file.
- [ ] **Step 2: Run** both test programs and phases 1 to 3 on both systems, and build all targets. Expected: 0 new failures.
- [ ] **Step 3: Commit** `The old property panes and splitters are gone`.

---

### Task 13: Signs in the hierarchy

Part 8 left this to part 9.

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyModel.qt.cpp`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

- [ ] **Step 1: Write the failing test.** `treeSigns`: the row of a `WED_AirportSign` shows the picture and no text, its tool tip is the code; an unreadable code shows as text. A search still finds the code. Double-click and F2 open the sign editor; a letter and Return save one step "Change Name"; `EndEdit(true)` while it is open saves. In `namesNotToEdit` the sign's row goes; the taxi route on a runway stays.
- [ ] **Step 2: Run it.** Expected: FAIL.
- [ ] **Step 3: Implement.** `WED_SignPicture` as `DecorationRole` of the name column, its height that of the row's text. The tree gets a delegate for that column that uses `WED_PropertyDelegate::MakeEditor`, `SetEditor` and `GetEditor` for signs and Qt's own for all else.
- [ ] **Step 4: Run** all of `WEDQtTest` on both systems, with `bigHierarchy`: no slower than before. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Hierarchy: signs as pictures, with their editor`.

---

### Task 14: MCP, phases, parity

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/WEDProperties/WED_PropertyPanel.qt.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp` (descriptions), `docs/knowledge/wed-mcp.md`
- Test: `test/mcp/test_phase2.py`, `test/qt/WEDQtTest.cpp`

**Interfaces (produced):** `static bool XWin::IsSynthetic(void);	// inside MousePanel or KeyPanel`

- [ ] **Step 1: Write the failing tests.**
  - `syntheticClickOpensNoPopup`: `MousePanel` on a choice opens the box in the cell without its list, and returns; on a set or a sign it opens nothing. `KeyPanel` then types into a text or number cell, and Return saves.
  - Phase 2, new block: select a runway with `set_selection`, find the row "Width" by clicking down the table until `dump_document` shows the change after `key` "3", "3", return; one step in the undo list. `execute_command wed_MapTexture`, `wed_MapLights`, `wed_MapSelection`: the picture of the map changes and `get_state` is alive after each. A `mouse` drag in the texture editor changes a UV in the dump.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement.** On a Mac the list of a box runs an event loop inside the click, which would hang the server. So `WED_PropertyPanel` sets `open_lists` of the view to `!XWin::IsSynthetic()` where an edit begins, and `edit` refuses popup editors and files then. The tool's description says: for these kinds use `set_properties`. The tabs can be clicked; if a test needs one behind the scroll buttons, it uses the command.
- [ ] **Step 4: Run** phases 1 to 3 on both systems. Expected: `0 failure(s)`.
- [ ] **Step 5: Parity:** `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Once with the default layout, once with all panels closed (a copy of `W/run-plan7/wed-closed.sh` with a new `closed.prefs`, as the layout's version changed). Expected: `0 difference(s)` in both. With the default layout `map_rect` in `steps.json` must be as wide as in `W/ref2` (319 to 1400) or wider, give or take 2. The panels are made in a window that has its size already (Task 9), so look at the left edge too.
- [ ] **Step 6: Commit** `MCP: the properties panel`.

---

### Task 15: A real airport, checks by hand, documents

**Files:**
- Modify: `docs/knowledge/` `wed-ui-panes.md`, `gui-framework.md`, `wed-map-and-tce.md`, `wed-entities.md`, `wed-mcp.md`, `wed-design-principles.md`, `index.md`, `log.md`; `docs/bug-punch-list.md`; `docs/superpowers/qt-widgets/decisions.md`, `slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 9 only)

- [ ] **Step 1: A real large airport,** imported from the Gateway in part 8 or now (reading only), with `W/real-xp`. Times against `W/baseline-WED`: click on one object, everything in the airport selected, one heading for all of them, a drag of 1000 objects with the panel open. Write down counts and times. The commit at the end of a drag must not take longer than in the old WED, which built six tables then.
- [ ] **Step 2: By hand,** with real mouse events and pictures that you look at: dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11; text twice as large.
  - Each kind of property once, its popup near the lower and right edge of the screen, and in a floating panel. Shortcuts (Ctrl+S, Ctrl+Z) while a list and a sign editor are open.
  - Signs, lines and lights: sharp, readable in light and dark, the same as in the old WED side by side.
  - The texture editor docked, floating and after a drag of the panel (on X11 the preview was black then), with a wrapping and a plain texture.
  - The same ten edits in the old and the new WED: the saved files differ only in the window's values.
  - A window of 1366 x 768, with a new document and with one from a larger screen: put pictures into the report.
  - Rename a runway that a taxi route and a sign refer to, from the table and from the tree: "Rename", "Keep old", and a new legal name.
  - Moderator mode: a click in the tree changes map and tab together.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 3: AddressSanitizer,** if a build is at hand (slice-report.md says how): the tests of Tasks 3 to 11. If not, say so.
- [ ] **Step 4: Knowledge articles.** Search for `WED_PropertyTable`, `WED_PropertyPane`, `WED_TCEPane`, `GUI_TabPane`, `GUI_Splitter`, `mAutoOpen`, `WidthOnScreen`, `PlaceSplitters`. New in `wed-ui-panes.md`: the three layers and who may use which; why `Fill` runs from a timer and ends the edit first; that Return saves from the event loop; that modifiers are noted at the key; how a popup editor is built and why it isn't the popup itself; the map's mode and its commands; `WED_IsWriting` and what may not happen then; `LeaveRoomForContent`. In `wed-map-and-tce.md`: `EndDrag` and why there is no defer. In `wed-entities.md` the orthophoto, `PropertyInfo_t`, and that a setter can show a dialog and replace the command (`WED_Runway`). `index.md` and one line per article in `log.md`.
- [ ] **Step 5: Punch list.** Remove, each only if a test shows it: text typed in a table cell without Enter; a property that should be hidden shows garbage; the strip button under a screen reader. **Rewrite for the map's tool options, where they stay until part 10:** typed text, the shared double-click state, raw pointers in the cell trap, the WED editors in `GUI_TextTable.cpp`. The Texture tab's keys and stored view stay open, with the new names: `v` and `e`, and `tce/*`, whose code went with `WED_TCEPane`.
- [ ] **Step 6: Decisions,** from the next free number, in the form Question, Options, Choice, Reason, Reverse: table and not a form (Design 1); one table, and tabs with short names for the mode, or what the maintainer has chosen (2, 3); the mode belongs to the map, with a command for each (3); the texture editor as a page, no host for old panes (4, answers 31); a command ends a drag there (Task 8); the order at the right, widths that belong to the user, and one rule for a right side wider than the map, also if the user wanted it so (5, Task 11); the frame of check boxes in dark mode (Task 1); line edits, not spin boxes (6); sets in one step (6); roads and lines as one list (6); a click opens the editor, letters too (7); Tab as Qt does it (8); "Copy to All" in a menu (9); equal values make no step (Task 3); check boxes for Locked and Hidden (6); a field closes when the window loses the focus, Qt's default (7). In 14 and 31 one line that says which entry answers them.
- [ ] **Step 7: Report.** Mark part 9 as done in `slice-report.md`, with results, times and "What users notice". Its points for part 9 are done; `mMainSplitter2`'s name, the pane widths that snap back and the small panes of a shrunken window went with the splitter. A right side that was narrowed on a small screen stays so on a larger one, as the layout is the user's. New for part 10: tool options with `WED_PropertyDelegate::MakeEditor`; then `GUI_TextTable`, `WED_Sign_Editor`, `WED_Line_Selector`, `WED_Road_Selector`, `EndOpenEdits`, `EndAllEdits` and `FocusMoved`'s bridge go. New for part 11: the manual's chapter "The Editing Tabs", apply to all, and its pictures. Later: the property inspector. Put the list below in.
- [ ] **Step 8: Commit** `Docs: part 9, the properties panel`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts.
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

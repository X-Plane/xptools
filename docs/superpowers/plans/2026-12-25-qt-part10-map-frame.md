# Qt Widgets Part 10: Map Frame Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The map's tool buttons, the options of the current tool and the tilt buttons become Qt widgets, the scrollbar goes, and WED's OpenGL area holds the map alone.

**Architecture:** `XWin` gets two places for widgets: a bar across the top of the window, and a strip at the left of the content with a small widget over the content's corner. `WED_MapFrame` fills them: a grid of `QToolButton`s, one `WED_ToolOption` per property of the current tool, four tilt buttons. The tools stay the truth: the widgets read and write `IPropertyObject`. `WED_MapPane` stops being a pane and only owns the map, its layers and its tools.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts.

**Spec:** part 10 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11", "Approved design") and all about part 10 in `docs/superpowers/qt-widgets/slice-report.md`.

**State of the earlier parts:** when this was written, parts 1-4 and 7 were built, 5 mostly, and 6, 8 and 9 only planned. All names marked "part 9" come from `docs/superpowers/plans/2026-12-25-qt-part9-properties.md`, not from code. If one has another name now, use the one in the code and say so in the commit message.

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
- **Prototypes in `W/run-plan10/`,** on stand-ins for the tools: `bars.inc` (icons, grid, options), `style.inc` (frames, ellipsis), `escape.cpp`, `look.cpp` (layouts), `narrow.cpp` (narrow windows), `behave.cpp` (focus, letters, order of events). `bash build.sh NAME`, run with `QT_QPA_PLATFORM=offscreen`. Pictures: `look-*.png`, `options-all.png`. Sources, not rules; where they differ, this plan is right.
- **Go by names, not line numbers.** Numbers and line counts are those of commit d1ba70cb5, before parts 6, 8 and 9. If a named thing isn't there, look with `git log -S`.
- "Both systems" means `wayland` and `x11`. "0 new failures" means compared with a run before your change.

## Review Focus

1. **A value is typed into an option, and without Return the user clicks into the map, presses Ctrl+S or picks another tool:** the value counts, also for the object that this click creates. `typedOptionIsUsed` (Task 8).
2. **An option is chosen from a list, and then a tool's letter is pressed:** the tool changes; the letter doesn't search in the list. After a click on a tool button, too. In a panel, Escape leads back to the map, so "click in the hierarchy, Escape, R" picks Runway. `lettersAfterOptions` (Task 6), `escapeGoesToTheMap` (Task 9).
3. **Something else changes the tool or its options while a field, a list or a popup is open:** a click in the library, MCP's `set_tool`, another airport under Taxi Routes' "Runway". Nothing crashes, nothing goes to the wrong tool, a half-typed resource doesn't overwrite the one that was just picked, and the bar shows the new state. `optionsFollowTheTool` (Task 6).
4. **The window is narrow, or the system's text is large:** no option is unreachable, the window can still be made small, and the map doesn't change its size with the tool. `narrowOptions` (Task 5), `mapKeepsItsSize` (Task 6).
5. **The document is closed, also from code, while an option's popup is open or its value is typed:** no crash. `closeWithOpenOption` (Task 8).

## Design

**1. What GUI_* still draws after part 9.** In `WED_MapPane`: the tool grid (`GUI_ToolBar`), the info bar with the options (`GUI_Table`, `GUI_TextTable`, `WED_ToolInfoAdapter`, and inside it `GUI_TextField` with OGLE and the three pickers), one horizontal `GUI_ScrollBar` in a `GUI_ScrollerPane`, and four `GUI_Button`s that tilt the map. All of them go. The texts on the map (tool, filter, airport, status, coordinates, scale bar) belong to the map: they stay, drawn by `WED_Map`, as they need no room of their own.

**2. Places.** The options are a `QToolBar` across the whole width at the top, as today. The tools are two columns at the left of the map, inside the central widget. So the way from tool to map stays short also with an open library panel. `look-C-light.png`, `look-C-dark-1366.png`. With a window of 1750x900 the map has 930x843 points, at 1366x740 696x683. The grid is 64 wide (was 79), the bar 34 high. The icons are 24 points, and grow with the text up to 36, so that all still fit into a window of 740 (`look-C-big-text.png`, `look-C-dark-big-text.png`).

**3. Tools: a grid of `QToolButton`s in a `QButtonGroup`,** no `QToolBar`: that has only one row or column, and 29 buttons in one column need 870 points. No `QAction`s either, see 5. **The icons are the old picture, used as a mask:** the brightness of each cell of `map_tools.png` becomes the alpha, filled with `ButtonText`, or `HighlightedText` on `Highlight` for the current tool. Sharp in light and dark at scale 1 and 2, as a cell has 39 pixels and is shown with 24 points. Drawing 29 new icons as vectors is a job for a designer; it only changes `ToolIcon`.

**4. Options: one widget per property, always there.** Not a table with cells that open. Check boxes for yes/no, `QComboBox` for one of several, `QLineEdit` for text and numbers, a button with a popup for sets and signs. The editors are those of part 9. Long bars shrink their lists first; what still doesn't fit is behind Qt's ">>" button. `options-all.png` shows all.
Values apply at once, without a command. Text applies with Return, Tab, or when the focus leaves. Return and Escape give the focus back to the map. If a number has a unit, it stands in the label: "Height (m)".

| Tool | Options, in this order |
|---|---|
| Vertex | Snap To Vertices, Show Node Numbers: check boxes |
| Marquee | none |
| Shapes | Property Text: text |
| Roads | Name: text. Slop, Layer: whole numbers. Type: list if the resource is a road network that can be read, else whole number. Resource: text |
| Autogen | Resource: text. Autogen Height: number |
| Truck Parking | Truck Type: list. Baggage Cars: whole number, only for the baggage train |
| Truck Destination | Truck Types: set |
| Exclusion Zones, Exclusion Polys | Exclusions, or Exclusion: set |
| Lines | Resource: text |
| Polygons | Heading: number. Resource: text. Use Texture Map - Orthophoto: check box, which `SetResource` presets from the `.pol` |
| Forests | Resource: text. Density: number |
| Strings | Resource: text. Spacing: number |
| Objects | Object: text. Show with: list. min Heading, max Heading: numbers |
| Facades | Resource: text. Height: number. Pick Walls: check box. `SetResource` also changes how many points it needs |
| Boundary, Taxilines, Hole | Markings, Lights: one-of sets with pictures of lines |
| Taxi Routes | Allowed Vehicles: list; Runway, Departure, Arrival, ILS and Size are hidden for trucks. Oneway: check box. Runway: list, of the current airport. Departure, Arrival, ILS: sets. Size: list. Name: text. Slop: whole number |
| Tower Viewpoint | Tower Height: number |
| Ramp Start | Ramp Start Type: list. Equipment Type: set. Size, Ramp Operation Type: lists. Airlines: text |
| Airport Beacon | Kind: list |
| Windsock | Lit: check box |
| Light Fixture | Fixture Type: list. Approach Angle: number |
| Sign | Style, Size: lists. Text: sign |
| Taxiway | Pavement: list. Roughness, Heading: numbers. Markings, Lights: one-of sets |
| Helipad | Surface, Markings, Shoulder: lists. Roughness: number. Edge Lights: list |
| Runway | Surface, Shoulder: lists. Rough: number. Center: check box. Edge: list. Dist: check box. Marks, Appch: lists. TDZL: check box. REIL: list |
| Sealane | Buoys: check box |

The order is that of the property's index, which is the order of the members in the tool's class. The code only looks at the kind of each property, so a new one needs nothing. Resources are picked in the library: a click there calls `WED_MapPane::SetResource`, which picks the tool and sets its property; typing one works too. The table is from reading the tools; Task 6 checks it against the running WED.

**Looks.** Three things of Fusion need help, all with Qt's means. In dark mode the frame of a text field is nearly the colour of the base, and lists cut their text without "…": both are repaired for all of WED in `XQtStyle`, the `QProxyStyle` that part 9, Task 1 makes for check boxes in the dark. **That class is the right place, and Task 2 adds to it;** part 9's own task stays as planned. The third: `Qt::UpArrow` and the like stay at 8 points whatever the text's size, so the tilt buttons get a small painted triangle as icon.

**5. Letters stay in `WED_MapPane::Map_KeyPress`** (decision 24): the tool gets the key first, then the letters pick tools. As window-wide `QAction` shortcuts they would work in every panel, but tried in `behave.cpp` they take each letter from the search by typing in library and hierarchy. They would also pass by WED's rule that commands wait while a mouse button is down, and by MCP's `key`. The tool tips show the letters: "Runway [R]".
Instead, **Escape in a panel gives the focus back to the map,** as in the JetBrains IDEs: a `QShortcut` per dock. Without it one had to click into the map after each click in the hierarchy, and a left click there selects or creates something. An open editor, list or popup uses the first Escape itself. In a search field with text the first Escape clears it. It works from a floating panel too.

**6. No scrollbar.** The horizontal one had been taken away and came back within a week of December 2019, one system after the other: 389ae8ec1, on Windows, "to make map show. Can't figure why its needed"; c4f884b2b, "fix map not showing on OSX with AMD graphics"; and 69995be41, "fix compile on Linux", with the comment "no scroll bar will not work under any OS". Nobody wrote down the cause. One that would fit, not proven: a map of height 0 at its first zoom, which divides by it. So sizes of 0 are ignored now, the map gets its size before its first zoom, and a test looks at a captured picture of a new document's first frame. 3D preview, library preview and texture editor run the same zoomer without a scrollbar. Panning is with the right button, on the Mac also with Ctrl or two fingers. **The tilt buttons** become four arrow buttons over the map's top right corner, like the preview's variant button.

**7. No menu that lists the panels.** The strip lists them, with pressed state and tool tips, and `View > Restore Frames` brings all back. Reverse: `QMainWindow::createPopupMenu` gives such a menu for nothing.

**8. Where values follow.** One function, `WED_MapFrame::Sync`. It compares and changes only what differs: values, lists (runways of the current airport), and which options there are (Allowed Vehicles, Truck Type and a road's Resource hide or change others). It is called after the frame's own writes, a change of tool, `SetResource`, `FromPrefs`, `msg_ArchiveChanged`, a change of the length unit and MCP's `set_tool`. New widgets are only made from the event loop, never inside a signal of an old one.

**9. The host stays:** `GUI_Window` with a tree of `GUI_Pane`s, now `WED_Map` alone in it. The 3D preview window uses the same and has no controls, so it stays as it is until the plan for a new 3D view. What gets simpler with one pane:
   - Capture, `FindByPoint` and sticky sizes are trivial: a press always goes to the map, a resize only sets its size.
   - Cursors and tool tips come from Qt. No pane has one any more.
   - Focus: `GUI_QtFocus` for panels and bar, else the map. No old field can hold it, so "end all open edits" has only Qt's widgets to ask.
   - MCP: mouse and key tools reach the map as before; clicks outside of it go to widgets through `MousePanel`, which now also reaches tools and options. It refuses a button with a menu (part 8). Screenshots take the whole window with `GrabWindow`, no change.

   Part 11 removes what then has no user: popups, focus trap, drag and drop, tool tips and cursors of panes. `GUI_QtFocus` stays: Edit > Copy in a field, and commands from panels, need it.

### What was tried

- Four places for tools and options (`look.cpp`). Tools in `QMainWindow`'s left tool bar area are 350 points away from the map, outside the library. Options inside the map's frame have 994 points at most, and Runway wants 1455. One row of tools at the top takes 38 points of height more and needs 784 of width.
- Runway's ten options fit at 1366, the largest set. At 1024 two are behind ">>", with text twice as large more. `narrow.cpp`.
- A bar with check boxes only is 31 high, others 34, so the map would jump. A spacer as high as a field solves it.
- **Escape** (`escape.cpp`, offscreen, docked and floating): from the tree, and from a search field at the second press, the focus is on the map; an open name editor and an open list use the first press. **Part 9's popup editor doesn't:** a popup counts as a child of its dock, so the shortcut took the key, the focus went to the map and the popup stayed open. It must accept `ShortcutOverride` for Escape; then it closes without saving. From a floating panel the main window must be activated.
- Frames, "…" and larger icons, in light and dark: `style.inc`, `options-all.png`, `look-C-dark-runway.png`.
- The ">>" arrow is a dark picture of Qt's, invisible in dark mode; tinted it is fine.
- After a pick with the mouse from a `QComboBox` with `Qt::TabFocus`, the focus is on the map. A line edit's `editingFinished` comes before the map gets the click. A tool button without focus leaves the focus where it was, so the code must move it. The wheel over a list changes it: Qt's way, kept.

### Nobody has tried yet, in the real WED

- The frame round the OpenGL widget, on Wayland and X11, and `restoreState` with a new bar: Task 1.
- The popups of part 9 opened from a button in a bar, also behind ">>": Task 4.
- The second row of the ">>" button above the OpenGL map: Task 5.
- The map without `GUI_ScrollerPane`: Task 6 has a test for its size and its zoom. Windows: list in Task 12.
- Buttons over the map: they must not make each frame slow, or flicker on X11: Task 6.
- Escape on Wayland and X11, and from a floating panel, where the system decides if a window may be activated: Task 9.
- The focus after a list closes on real Wayland and X11; `behave.cpp` ran offscreen only: Task 6.
- The width of the real lists (custom lines, runways of a large airport): Task 6.

### What goes, what stays

**Goes in Task 10** (lines of .cpp and .h together): `GUI_TextTable` 2313, `ogle` 1425, `GUI_Table` 1345, `GUI_TextField` 735, `GUI_ScrollBar` 484, `GUI_ScrollerPane` 453, `GUI_ToolBar` 245, `GUI_Button` 227, `GUI_Packer` 215, `GUI_SimpleScroller` 213, `GUI_PopupButton` 197, `GUI_Control` 142; `WED_Sign_Editor` 1117 (part 9 moves some of it to `WED_SignModel`, which stays), `WED_ToolInfoAdapter` 559, `WED_Road_Selector` 443, `WED_Line_Selector` 332. Together 10445. None is in another target than WED and WEDQtTest.
**Pictures that go with them:** `tilt_tool.png`, `property_bar.png`, `scrollbar_h.png`, `scrollbar_v.png`, `scroll_btn_h.png`, `scroll_btn_v.png`, `scrollbar_corner.png`, `check.png`, `lock.png`, `eye.png`, `disclose.png`, `arrows.png`, `delete.png`. `checkbutton.png`, `pushbutton.png` and `radiobutton.png` are named by no code, but were not before the port either: they stay, and part 11 lists them for the maintainer. `GUI_SimpleScroller` and `GUI_PopupButton` had no user before, too; they go, as local UI logic that needs `GUI_Control`. `map_tools.png` (icons), `taxi_sign.png` (part 9's sign widget), `gradient.png` and `gradient_light.png` (`WED_LibraryPreview`) stay.
**Went in parts 6 to 9,** not counted here: `GUI_FormWindow`, `GUI_Label`, `GUI_FilterBar`, `GUI_TabPane`, `GUI_TabControl`, `GUI_ChangeView`, `GUI_Splitter`, `GUI_SimpleTableGeometry`.
**Stays, all other 22 of `src/GUI`:**

| Files | Users |
|---|---|
| `GUI_Window`, `GUI_Pane` | map, 3D preview; `GUI_Pane` also the texture editor's `WED_TCE` |
| `GUI_GraphState`, `GUI_Fonts`, `GUI_DrawUtils`, `GUI_Resources` | all that draws with OpenGL: map layers, tools, previews |
| `GUI_Commander`, `GUI_Application`, `GUI_Menus`, `GUI_Defs`, `GUI_QtFocus` | windows, panels, menus, MCP |
| `GUI_Broadcaster`, `GUI_Listener`, `GUI_Messages` | archive, library, documents |
| `GUI_Clipboard`, `GUI_Timer`, `GUI_Destroyable` | WED, XWinQtTest |
| `GUI_PixelScale` | WED, ObjView, XWinQtTest |
| `GUI_Unicode` | WED, ObjView, XGrinder, DSFTool, DDSTool |
| `GUI_Prefs`, `GUI_Help`, `GUI_MemoryHog` | start of WED, Help menu, undo when memory is short |

No shader belongs to a deleted class.

### What users notice (for the report)

- Tools and options look like the rest of the system, in light and dark. Options are always open: one click on a check box or a list, no cell to open first.
- No scrollbar under the map; the map is 15 points wider and about 12 higher. **It can't be moved sideways with the bar any more.** Drag it with the right mouse button, on the Mac also with Ctrl or two fingers. A sideways wheel does nothing, as before.
- Escape in a panel goes back to the map, so that letters pick tools again. In a search field with text it first clears the text.
- A set of choices is a list of check boxes instead of a menu that closes after each pick.
- Heading, spacing and other numbers of a tool keep their decimals across sessions, and lengths stay right if feet or metres were chosen in between. Options that are hidden when WED saves (a taxi route's runway and size while Ground Trucks is chosen, the baggage cars of a truck parking while another truck is) start with their default next time.
- The panel layout is reset once, as the window has a new part (`layout_version`).

---

### Task 1: Places for widgets round the map

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWin.qt.h`, `src/UI/XWin.qt.cpp`, `src/UI/XWinPanels.qt.cpp`
- Test: `test/qt/test_xwin.cpp`, where the tests of `AddPanel` are

**Interfaces (produced), in `class XWin`, beside `AddPanel`:**

```cpp
// Widgets round the content, for windows that draw with OpenGL. The window owns them. Call both before AddPanel, once.
// left: beside the content, as high as it, as wide as it wants. corner: over the content's top right corner. Either can be null.
void	AddContentTools(QWidget * left, QWidget * corner);
// A bar across the whole window, above panels and content. The user can't move or hide it. id names it in the layout.
void	AddTopBar(const char * id, QToolBar * bar);
```

- [ ] **Step 1: Write the failing tests.** A test window with OpenGL content and two panels, `left` a widget of 64 points, `corner` one of 60x60, a bar of 34.
  - `contentTools`: `Resized` told a content that is 64 narrower than without `left`, and `GetContentRect` has the same width and height. Its left, top is where `content->mapTo(window, {0,0})` is. A click sent to the middle of that rectangle arrives in `ClickDown` with the middle's coordinates. `GetClientSize` is as without both.
  - `cornerIsOnTop`: a click in the corner widget doesn't reach `ClickDown`; one 5 points left of it does. After a resize it is again at the top right.
  - `topBar`: it is above panels and strips, as wide as the window; its context menu can't hide it (`toggleViewAction()->isVisible()` is false). A layout saved with it can be restored; after `SetPanelLayout` with a layout saved by a window without the bar, the bar is visible at the top.
  - `panelsStillTakeRoom`: hiding a panel gives its width to the content, at once (`PanelsChanged`), also in a hidden window.
- [ ] **Step 2: Run:** `test/qt/headless.sh wayland build_Release/XWinQtTest contentTools`. Expected: doesn't compile.
- [ ] **Step 3: Implement.** `AddContentTools` makes a plain `QWidget` as central widget with a `QGridLayout` without margins and spacing: `left` in column 0, `content` in column 1 (stretch), `corner` in the same cell as `content`, aligned top right, and raised. `takeCentralWidget` first, or `setCentralWidget` deletes `content`. **`content` stays the pointer to the canvas everywhere.** `PanelsChanged` must also activate the new layout before it reads the size of `content`. `GetContentRect` maps `content->rect()` to the window. `SetMinContentSize` stays on `content`.
  `AddTopBar`: top area, not movable or floatable, `Qt::PreventContextMenu`, `objectName` = id. `layout_version` goes up by one. The completeness check in `SetPanelLayout` includes the bar.
  Go through every use of `content->geometry()`, `centralWidget()`, `childAt` and `size[]` in `src/UI/*.qt.cpp` (`HelpTip`, `MousePanel`, `UpdateNow`) and check it with a frame.
- [ ] **Step 4: Run** XWinQtTest and WEDQtTest on both systems. Expected: 0 new failures.
- [ ] **Step 5: Commit** `Window layer: places for widgets round the content`.

---

### Task 2: Text fields and lists that can be read

**Files:**
- Modify: `src/UI/XQtApp.qt.cpp` (`XQtStyle`, from part 9, Task 1), `docs/knowledge/gui-framework.md`
- Test: `test/qt/XWinQtTest.cpp`

Fusion draws the frame of a `QLineEdit` in a darker colour of the window, so on a dark one nobody sees it. And a `QComboBox` that is narrower than its text cuts it off. Both are for all fields and lists of WED, not only the tool options. If `XQtStyle` isn't there yet, make it as part 9, Task 1 says, with only this in it.

- [ ] **Step 1: Write the failing tests,** Linux only, as `checksCanBeSeen` of part 9.
  - `fieldsCanBeSeen`: a `QLineEdit` with that dark palette, without the focus: the frame has a contrast of at least 3 to the base and to the window. With the focus, and in the light palette, the picture equals that of `QStyleFactory::create("Fusion")`. A field without a frame, as in a table cell, has none.
  - `listsCutWithEllipsis`: a `QComboBox` with "Non-Precision (US)", 110 wide: the picture equals that of one whose entry is the text from `elidedText` for the room. With room for all, and an editable one: as Fusion's. With an icon too.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement** in `XQtStyle`; `style.inc` has both.
  - `drawPrimitive`, `PE_FrameLineEdit` with a `QStyleOptionFrame`, base darker than text, no `State_HasFocus`: a rounded rectangle, radius 2, one point, 3 parts Base and 2 parts Text. Not the trick of the check boxes: a focused field gets a second, softer line.
  - `drawControl`, `CE_ComboBoxLabel` that isn't editable: a copy of the option with `currentText` elided at the right to `SC_ComboBoxEditField`'s width less 2, and less the icon's width plus 4 if there is one.
- [ ] **Step 4: Run** both test programs on both systems. Expected: 0 new failures. **Look** at Preferences and the dialogs of parts 5 and 6 in the dark.
- [ ] **Step 5: Commit** `Text fields have a frame in dark mode, and long choices end in an ellipsis`.

---

### Task 3: Options as widgets: yes/no, choices, text and numbers

**Files:**
- Create: `src/WEDMap/WED_ToolOption.qt.h`, `src/WEDMap/WED_ToolOption.qt.cpp`
- Modify: `cmake/WED.cmake`, `src/WEDTCE/WED_TextureEditor.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes (part 9): `WED_PropertyCell`, `WED_PropertyText`, `WED_PropertyChoices`, `WED_SameValue` in `src/WEDProperties/WED_PropertyEdit.h`; `WED_PropertyDelegate::MakeEditor`, `SetEditor`, `GetEditor` in `WED_PropertyDelegate.qt.h`. `WED_ReadProperty` and `WED_WriteProperty` are for objects of the document only, not for tools.
- Produces:

```cpp
// A label and a control for one property of a map tool. The control is always there; a table's cell editor isn't.
class WED_ToolOption : public QWidget {
public:
			WED_ToolOption(QWidget * parent, IPropertyObject * tool, int index);
	std::function<void(void)>	on_change;		// the user has set a value. The tool has it already. Other options may have changed with it
	std::function<void(void)>	on_leave;		// Return, Escape, a choice from a list or a click on a check box: the keyboard belongs to the map again
	static bool	IsShown(IPropertyObject * tool, int index);		// false for names that begin with "." and for empty ones
	bool	Matches(void) const;				// the tool still has this property here, of the same kind. Else make a new option
	void	Sync(void);							// shows the tool's value and list. Leaves alone what is being typed
	void	EndEdit(bool save);
	bool	HasTypedValue(void) const;
};
```

- [ ] **Step 1: Write the failing tests** with an `IPropertyObject` of the test (`StOptions`: one property per kind, counts its `SetNthProperty` calls), as windows of their own.
  - `optionWrites_data`/`optionWrites`: check box, a choice, whole number 12, "45,5" as 45.5, text "Alpha": exactly one `SetNthProperty` with that value, one `on_change`. Setting it as it was: none.
  - `optionTyping`: typed and Return: written, `on_leave` once. Typed and Escape: old text, not written, `on_leave`. Typed and focus elsewhere: written once, no `on_leave`. Empty number and focus elsewhere: the old number is there again. `Sync` while typing keeps the text; `HasTypedValue` is true then.
  - `optionLists`: `Sync` after the tool's list grew shows the new entries, keeps the value and writes nothing.
  - `optionMatches`: false after the property's kind, name or domain changed, true after its value did.
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Fill a `WED_PropertyCell` from `GetNthPropertyInfo` and `GetNthProperty`; `can_edit` is `info.can_edit`.
  - Yes/no: `QCheckBox` with the property's name, no label, `Qt::TabFocus`. After a click with the mouse `on_leave`; after Space it keeps the focus. Others: `QLabel` with the name, and the unit in brackets if `info.units` has one (buddy: the control), 4 points between them, 12 after the option.
  - Choice, road type and **exclusive** sets: `MakeEditor`'s `QComboBox`, with `Qt::TabFocus`, `AdjustToMinimumContentsLengthWithIcon`, at most 12 characters as contents length, minimum width of about 5 characters. Write on `activated`, not on `currentIndexChanged`.
  - Text and numbers: `MakeEditor`'s `QLineEdit`, with a frame. Numbers have a fixed width of 7 digits; text 20 characters; "Resource" and "Object" may grow to 60 and show the tool tip with the whole text. Write on `editingFinished` if `GetEditor` is true.
  - Tool tips that spell out the runway's short names: Rough "Surface roughness", Center "Centerline lights", Edge "Edge lights", Dist "Distance-remaining signs", Marks "Markings", Appch "Approach lights", TDZL "Touchdown zone lights", REIL "Runway end identifier lights". They are only tips; the property names are also prefs keys.
  - Several-choice sets and signs: a disabled `QToolButton` with the text of `WED_PropertyText` for now.
- [ ] **Step 4: The texture editor** (part 9) makes a combo box and a check box of its own for its two tools' one property each: use `WED_ToolOption` there. `textureEditor` passes unchanged.
- [ ] **Step 5: Run** all of WEDQtTest on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Tool options as Qt widgets: check boxes, lists and fields`.

---

### Task 4: Options with a popup: sets and signs

**Files:**
- Modify: `src/WEDMap/WED_ToolOption.qt.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:** Consumes (part 9): `WED_PopupEditor` with `Open()`, `Close()`, `on_end(bool save)`; `MakeEditor` returns one for `prop_EnumSet` with several choices and for `prop_TaxiSign`; `WED_SignPicture(const string&, int height, qreal scale)`. Produces: the class of Task 3, complete.

- [ ] **Step 1: Write the failing tests.**
  - `optionPopup`: a click on "Departure" opens the list of check boxes under the button; two boxes, then a click outside: one `SetNthProperty` with both, the button reads "09, 27", `on_leave` once. Escape: nothing written. A click on the button while it is open closes it and doesn't open it again.
  - `optionSign`: the button shows the picture of `{@L}A`; a glyph is added, Return: one write. A code that can't be read is a text field, as in part 9.
  - `optionPopupIsLost`: the option is deleted with its popup open, and so is its window: no crash, nothing written.
- [ ] **Step 2: Run them.** Expected: FAIL, the button is disabled.
- [ ] **Step 3: Implement.** `QToolButton`, `TabFocus`, at most 20 characters, cut at the end with "…", the whole text as tool tip, "None" if empty. A click makes the editor with the button as parent, `SetEditor`, `Open`. At the end `GetEditor`, write, `deleteLater`. Keep it in a `QPointer`. `HasTypedValue` is also true for an open popup with another value; `EndEdit` closes it.
- [ ] **Step 4: Run** on both systems. Expected: 0 new failures. Run `optionPopup` also with the option behind ">>" of a narrow `QToolBar`: if a popup there closes the second row and so its own button, open it at the bar instead, and say so in the report.
- [ ] **Step 5: Commit** `Tool options: sets of choices and signs`.

---

### Task 5: Tool grid, options bar and tilt buttons

**Files:**
- Create: `src/WEDMap/WED_MapFrame.h` (no Qt headers), `src/WEDMap/WED_MapFrame.qt.cpp`
- Modify: `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: Tasks 1, 3 and 4; `GUI_QtFocus(GUI_Commander * parent, QWidget * panel)`; `GUI_LoadResource`/`GUI_GetImageResource` for the picture.
- Produces:

```cpp
// The widgets round the map: a grid of tools, the options of the current one, and the buttons that tilt the view. Knows no document and no WED_Map.
class WED_MapFrame {
public:
	struct Tool { string name; char key; IPropertyObject * options; };		// no name: no button. key 0: none
			WED_MapFrame(XWin * window, GUI_Commander * parent, const vector<Tool>& tools);
			~WED_MapFrame();
	std::function<void(int tool)>				on_tool;		// clicked, also if it is the current one
	std::function<void(float x, float y)>		on_tilt;		// 0, 0: from above
	void	ShowTool(int n);			// marks it and shows its options. Doesn't call on_tool. Ends an open edit with its value
	void	Sync(void);					// something may have changed: values, lists, which options there are
	void	EndEdit(bool save);
	bool	HasTypedValue(void) const;
};
```

- [ ] **Step 1: Write the failing tests** on a plain `XWin` of the test with OpenGL content, two tools with options of the test and one without.
  - `toolGrid`: tool n of 30 is in column n % 2 and row 14 - n / 2 from the top; an empty name leaves its cell free. A click calls `on_tool(n)` once, a second click on the same calls it again. `ShowTool` checks exactly one button and calls nothing. Tip: "Runway [R]". The accessible name is the tool's name.
  - `toolIcons`: in light and in dark (`QApplication::setPalette`) the icon's opaque pixels are `ButtonText`, those of the checked one `HighlightedText`; at scale 2 the pixmap has 48 pixels. After a change of the palette the icons are new.
  - `narrowOptions`: ten options in a window of 700 points: Qt's `qt_toolbar_ext_button` is visible, a click on it shows the rest, and a value set there arrives. The window's minimum width isn't larger than without the bar plus 171. The same with a font twice as large.
  - `optionsRebuildLater`: an option whose `SetNthProperty` hides another one, set by a real click: the other is gone after the event loop ran, the first still exists during its own signal.
  - `tiltButtons`: up gives (0, 0.6), left (-0.6, 0), and so on; the same again gives (0, 0); only one is pressed. These are the signs of the old buttons: right minus left, top minus bottom (`xTilt`, `yTilt` in `WED_Map::Draw`).
- [ ] **Step 2: Run them.** Expected: they don't compile.
- [ ] **Step 3: Implement.** Struct `Widgets` with `QPointer`s and a context object for connections, as in `WED_LibraryPanel.qt.cpp`.
  - Grid: `QToolButton`s, checkable, auto-raise, `Qt::NoFocus`, exclusive `QButtonGroup`; connect `clicked` of the group. Icon size: 4/3 of the font's height, but at least 1.5 times and at most 2.25 times `PM_SmallIconSize` (24 and 36); a button 6 more. Also renewed on `FontChange`. Its 454 points must not become the window's minimum height: put it into a `QScrollArea` without frame, scrollbars off, which the wheel scrolls.
  - Icons: `QPixmap ToolIcon(int n, bool current, qreal scale)`: the cell of `map_tools.png` (columns 0 and 1 of 4, 15 rows), without 2 pixels at each side; alpha = brightness, with the background's gray as 0 and 226 as 255. `bars.inc` has it. Renewed on `PaletteChange` and `DevicePixelRatioChange`.
  - Tilt buttons: `QToolButton`s with a triangle painted with `QPainter` in `ButtonText` as icon, as high as the font, at least 16. Not `setArrowType`: Fusion's arrows don't grow.
  - Bar: a `QToolBar` with id "tool_options"; each option a `QWidgetAction` through `addWidget`; a spacer as high as the larger of a `QComboBox` and a `QLineEdit`, so that the bar always has the same height; an expanding one at the end unless an option grows. The ">>" button gets the arrow of `SP_ToolBarHorizontalExtensionButton` tinted with `ButtonText`, renewed with the icons.
  - **Lifetime:** options hold a raw pointer to their tool, and the window owns the widgets. `~WED_MapFrame` closes popups, deletes the options and the context object, and with it the timer for new options. `WED_MapPane` deletes the frame before its tools. Grid, bar and tilt buttons may outlive the frame, without any connection to it.
  - One `GUI_QtFocus` for the bar. After `on_tool` and an option's `on_leave`: `window->FocusContent()`.
  - `Sync`: for each option `Matches`, else note that new ones are needed; these come from a single 0 ms timer. If the list of shown indices differs, also. The focus moves to the map if its option goes.
- [ ] **Step 4: Run** on both systems. Expected: 0 new failures.
- [ ] **Step 5: Look** at it: grab light and dark, scale 1 and 2, and with text of 15 points. Compare with `look-C-light.png`, `look-C-dark-runway.png`, `look-C-dark-big-text.png` and `options-all.png`. Fields have a visible frame, cut texts an ellipsis, icons and arrows have grown.
- [ ] **Step 6: Commit** `Map frame: tool grid, options bar and tilt buttons`.

---

### Task 6: The switch: the map alone in its OpenGL area

**Files:**
- Modify: `src/WEDMap/WED_MapPane.{h,cpp}`, `src/WEDMap/WED_Map.{h,cpp}`, `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDMap/WED_MapZoomerNew.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp`, `src/WEDWindows/WED_SettingsDialog.qt.cpp` (the options follow a change of the unit), `test/qt/WEDQtTest.cpp`, `test/mcp/test_phase2.py`

**Interfaces:**
- Consumes: `WED_MapFrame`.
- Produces: `WED_MapPane : GUI_Listener` with `WED_MapPane(GUI_Commander * cmdr, XWin * window, GUI_Pane * root, double map_bounds[4], IResolver *, WED_Archive *)` (the present ones, plus `window` and `root`; `root` becomes the map's parent); `WED_MapFrame * GetFrame(void)`; `int GetCurrentTool(void) const` and `void SetCurrentTool(int)` as now; `void SyncOptions(void)`; `void WED_Map::SetTilt(float x, float y)`: replaces `mTiltButton`; `Draw` uses the two numbers in place of `xTilt` and `yTilt`; calls `Refresh`.

- [ ] **Step 1: Write down what is.** With the WED before this task, run a test `everyOption` that isn't committed: for each tool and property, the value after `SetNthProperty` with a second legal value, and the list of property names shown for each value of Allowed Vehicles, Truck Type and a road's Resource. Keep the output as a table in the test of Step 2. The start tool is Vertex (28).
- [ ] **Step 2: Write the failing tests.**
  - `optionEditsLikeProperties`: for each tool in `mTools` and each shown property, a value set through its widget equals the one from `SetNthProperty`, compared with Step 1's table. No undo step (`NewSteps`), the document isn't dirty.
  - `optionsFollowTheTool`: a click in the library on a facade shows Facades with the resource; on an orthophoto `.pol` "Use Texture Map" is checked. With "Name" of Taxi Routes half typed, a click in the library: the typed name is in Taxi Routes, the bar shows the new tool. With Departure's popup open, `set_tool` over MCP to Runway: the popup is gone, no crash. "Runway" of Taxi Routes has the new runway after one is made, and after another airport becomes the current one. After Preferences changes the unit, labels and numbers that have one follow. **Half-typed text in Facades' "Resource", and then another facade is picked while the focus stays in the field** (`SetResource` called by the test, and MCP's `set_tool` with `props` for the current tool): the new one is there, not the typed one.
  - `commitKeepsMapMode`: with each map mode set, a commit, an undo and a redo leave it as it is.
  - `lettersAfterOptions`: choose Surface with the mouse, press T: the tool is Taxiway. The same after a check box, after Return in a field, and after a click on a tool button with the focus in the hierarchy before. In a field, T is a letter.
  - `sameToolAgain`: two points of a taxiway set, a click on Taxiway's button: the shape is dropped, as before (`SetTool` calls `KillOperation`).
  - `mapKeepsItsSize`: the content has the same size with every tool.
  - `mapWithoutScroller`: **the first frame of a new document, captured, isn't blank:** more than 10 colours in it, for an empty package and for one with an airport, with the world map on. After opening with the smallest window, and after `SetBounds` with height 0 and back, the visible area is finite and the picture there. Its bounds are the whole content after opening, resizing and hiding a panel; wheel, right drag and `ZoomShowAll` give the same visible area as `W/baseline-WED` with a map of the same size, within 1 %.
  - `cornerButtonsTilt`: with a 20 m high facade, each button gives the picture that the old button gave (compare captures of the same area with `W/baseline-WED`, by eye), and a second click the one from above; pictures of the five states all differ.
  - `test_phase2.py`: `set_tool` with `props` returns them, and a screenshot of the bar changes. `test_library_panel` clicks down the panel's middle from y = 0, so it would now toggle options in the bar: begin at `top`, where the panels begin too. Its `panels()` picture must end before the tool grid: `left` is the canvas, 64 or more to the right of the panel.
- [ ] **Step 3: Run them.** Expected: FAIL or don't compile.
- [ ] **Step 4: Implement.** In this order in `WED_DocumentWindow`'s constructor: map pane with its frame, then the panels, then the layout from the prefs. `mMap` becomes a direct child of the window's pane: `SetParent(root)`, **`SetBounds` to the root's bounds,** sticky at all four sides, all before `SetMapLogicalBounds` and `ZoomShowAll`. A new pane is 0, 0, 0, 0, a resize only adds differences, and the zoom divides by the size. `WED_MapZoomerNew::SetPixelBounds` ignores a width or height <= 0, and `ZoomShowArea` then only moves the centre. `SetCurrentTool(n)`: index, `mMap->SetTool`, `mFrame->ShowTool`; always, also for the same tool. `on_tool` calls it.
  `WED_MapPane` is deleted by the window: after the panels that hold a pointer to it (library panel), before the pane tree with `mMap`. Its layers and tools go first, as now.
  **`ReceiveMessage` handles `msg_ArchiveChanged` and nothing else.** Today each message that isn't the toolbar's goes to `SetTabFilterMode(inParam)`; that branch goes, or a commit's flags would become a map mode. Modes come as commands since part 9. `archive->AddListener(this)` in the constructor: today only the map listens. `SyncOptions` runs then, at most once per turn of the event loop, and only while the window is there; MCP's `set_tool` calls it at once after `WED_MCP_SetDisplayProperties`. **`SetResource` and `set_tool` call `mFrame->EndEdit(true)` first,** before they set a property.
  `CenterOnPoint` calls the pane's own `Refresh()`: it becomes `mMap->Refresh()`. `MouseMove` with `wed_autoClosePane` goes, if part 9 hasn't removed it.
  In `WED_Map` the four `mTiltButton`s and their layout macros go. In `WED_MapPane` delete `GetTopBar`, `mToolbar`, `mTable`, `mTextTable`, `mInfoAdapter`, the packing and the scroller. **Leave the old classes in the tree;** Task 10 deletes them.
  `WED_DocumentWindow::EndEdits` (and through it `EndAllEdits`) and `HasTypedValue` (part 9) ask the frame too. Undo and Redo end the options' edit with its value, not without as in the panels: it isn't document data.
- [ ] **Step 5: Port the tests.** The tests that used `EditOption(doc)` of part 9 for an old cell editor: `panelFocusEndsOldEdit`, `otherFocusChangesLeaveEditOpen`, `clickInLibraryEndsEdit`, `floatingPanelEndsEditOfItsDocument`, `mousePanelEndsEachEdit`, `clickInOldAreaKeepsItsEdit`, `unitChangeEndsOpenEdits`. `EditOption` now focuses the option's field. Each keeps its point, "a typed value isn't lost", or goes if Qt itself does it now and the new test covers it. Say in the commit message which went and why. `stripLeavesKeysToMap`, `libraryPicksTool`, `libraryTellsMapAndPreview` use `GetCurrentTool`.
- [ ] **Step 6: Run** all tests on both systems, phases 1-3. Expected: 0 new failures. `gl_stats` with the tilt buttons over the map: frames while dragging not slower than before by more than 10 %.
- [ ] **Step 7: Parity.** `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. The map has another size than in `W/ref2`; use the script's `map_rect` handling as parts 7 to 9 did. Documents: no difference.
- [ ] **Step 8: Commit** `The map's tools and options are Qt widgets`.

---

### Task 7: Tool options in the prefs

**Files:**
- Modify: `src/WEDMap/WED_MapPane.cpp` (`FromPrefs`, `ToPrefs`), `docs/bug-punch-list.md`
- Test: `test/qt/WEDQtTest.cpp`

Three old faults, all in the loop over the tools' properties. Decimals are cut, as numbers are read with `atoi`. Lengths (height of facades and autogen, spacing of strings) are stored in the unit of the moment, so 10 m read back with feet chosen are 10 ft. And hidden options are all called ".": with Ground Trucks, five of them share the key `map_Taxi Routes_.`, the last one wins, and all five get its value.
Fixed here and not put into the punch list, because each is a line or two and old files stay readable. The keys don't change. The value of a length gets its unit behind it, "32.808399 ft". An old WED reads that with `atoi` as it reads "32.808399" today. A value without a unit is from an old WED and is read as today, in the present unit: nobody can know better.

- [ ] **Step 1: Write the failing test `optionPrefs`,** through `ToPrefs` and `FromPrefs` and through save, close and open.
  - A heading of 45.5 is 45.5 again, with a decimal comma in the locale too.
  - Facade height 10 m, saved, feet chosen, opened: 32.81 ft, and 10 m after going back. The same the other way round.
  - "32.808399" without a unit is 32.808399 in the present unit, "10" too.
  - Taxi Routes with Ground Trucks: no key ends in "_."; Name, Slop and Oneway come back. A file with `map_Taxi Routes_.` = 4: Runway, Departure, Arrival, ILS and Size keep their defaults after going back to Aircraft. The key `map_Taxiway_.Markings` is written and read as before.
  - The other keys and values are those that the WED before this task writes; put them into the test as a table.
- [ ] **Step 2: Run it.** Expected: FAIL in all but the last two points.
- [ ] **Step 3: Implement.** `prop_Double`: `atof`; `snprintf` "%lf" as now, into a buffer of 64, and with `inf.units` "ft" or "m" a space and the unit behind it. Reading: `strtod`, then the word behind it, if there is one and it isn't `inf.units`: times `MTR_TO_FT` or `FT_TO_MTR`. Both directions skip a name that is exactly "."; names like ".Markings" stay. What is hidden at saving isn't saved: Runway and its like, or Baggage Cars, then start with their default. That goes into "What users notice".
- [ ] **Step 4: Run** all on both systems, and `compare_parity.py`: only information about prefs may differ. Remove "Map tool prefs truncate doubles" from the punch list.
- [ ] **Step 5: Commit** `Tool options keep decimals, units and hidden values apart in the prefs`.

---

### Task 8: Typed values, and closing in the middle

**Files:**
- Modify: `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDWindows/WED_SettingsDialog.qt.cpp`, `src/GUI/GUI_QtFocus.qt.cpp`, `src/GUI/GUI_Window.{h,cpp}` (`PanelButton`: its default does nothing now; part 9 overrides it in `WED_DocumentWindow`), `src/UI/XWinPanels.qt.cpp`, `src/WEDLibrary/WED_LibraryPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:** Consumes (part 9): `WED_DocumentWindow::EndEdits(bool save)`, `static EndAllEdits()`, `msg_DocWillClose`; `WED_MapFrame::EndEdit`, `HasTypedValue`. They cover the options bar since Task 6.

- [ ] **Step 1: Write the failing tests.**
  - `typedOptionIsUsed`: Ramp Start, type "BAW" into Airlines, no Return, click into the map: the new ramp start has what `SetNthProperty` makes of "BAW". The same with a click through MCP's `mouse_click`, with Ctrl+S (the prefs of the document have it), and with a letter's tool chosen by a click.
  - `closeWithOpenOption`: closing by the close box, by MCP `close_document` and by Quit, each with a typed value, with an open popup of Departure, and right after Allowed Vehicles was changed, when new options are still to be made: no crash, no "save changes?" for a clean document, the typed value is in the prefs.
  - `undoLeavesOptions`: a typed option and Ctrl+Z with the focus on the map: the document's last step is undone, the option keeps its value.
- [ ] **Step 2: Run them.** Expected: some FAIL. If all pass already, keep them and go on.
- [ ] **Step 3: Implement.** Fix what the tests show. The calls of `GUI_TextTable::EndAllEdits` and `EndOpenEdits` go everywhere: `git grep -n "EndAllEdits\|EndOpenEdits"` shows only `WED_DocumentWindow`'s.
- [ ] **Step 4: What was only there for the old editors.** `setFocusPolicy(Qt::ClickFocus)` and `setFocusProxy` of the docks in `AddPanel`, and the library's click on its margin. Remove each, run all tests; if a test of parts 8 or 9 fails, put it back and write at the line what needs it now.
- [ ] **Step 5: Run** on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Typed tool options are never lost`.

---

### Task 9: Escape leads back to the map

**Files:**
- Modify: `src/UI/XWinPanels.qt.cpp` (`AddPanel`, `FocusContent`), `src/UI/XWin.h` (its comment on `AddPanel`), `src/WEDProperties/WED_PropertyDelegate.qt.cpp` (`WED_PopupEditor`)
- Test: `test/qt/test_xwin.cpp`, `test/qt/WEDQtTest.cpp`

**Interfaces:** Consumes: `XWin::FocusContent`, part 9's `WED_PopupEditor`. Produces: every panel made by `AddPanel` has it, also in other windows with panels.

- [ ] **Step 1: Write the failing tests.**
  - `escapeInPanel` (XWinQtTest), docked and floating: a panel with a tree, a `QLineEdit` with a clear button and one without. Escape in the tree: the content has the focus, and the main window is active. Search field with text: the text is gone, the focus still there; again: the content. The field without a clear button: the content at once, its text stays. Escape in the content doesn't call the shortcut; `KeyPressed` gets it.
  - `escapeGoesToTheMap_data` (WEDQtTest), rows: library tree, its search, preview, hierarchy, its search, property table; and with something open: a name in the hierarchy, a number in the table, a list, a set, a sign. With something open the first Escape drops the edit, no undo step, and the focus stays in the panel; the second goes to the map. Then T: the tool is Taxiway. Two points of a taxiway set before: they are still there after the Escape that came from the panel, and the next one drops them.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement.** In `AddPanel`: `QShortcut(Qt::Key_Escape, dock)` with `Qt::WidgetWithChildrenShortcut`, inside an `XWinQtKeep`. If the focus is in a `QLineEdit` with `isClearButtonEnabled()` and text: `clear()`, which a panel's search hears through `textChanged`. Else `FocusContent()`, which first calls `activateWindow()` if the window isn't the active one.
  `WED_PopupEditor`'s event filter accepts `QEvent::ShortcutOverride` for Escape and returns true. Without that the shortcut takes the key and the popup stays open without the focus. Part 9's `eventFilter` in the delegate must pass `ShortcutOverride` on to Qt's. Qt's own lists and editors do this themselves.
- [ ] **Step 4: Run** on both systems. Expected: 0 new failures. **This is the first time on real Wayland and X11.** If Wayland refuses to activate the main window from a floating panel, keep the focus set for when the user goes there, skip the row with that reason, and put it into the report.
- [ ] **Step 5: Commit** `Escape in a panel goes back to the map`.

---

### Task 10: The old controls go

**Files:**
- Delete: `src/GUI/` `GUI_Table`, `GUI_TextTable`, `GUI_TextField`, `GUI_ScrollerPane`, `GUI_ScrollBar`, `GUI_SimpleScroller`, `GUI_ToolBar`, `GUI_Packer`, `GUI_Button`, `GUI_PopupButton`, `GUI_Control` (`.cpp`, `.h`); `src/OGLE/`; `src/WEDMap/WED_ToolInfoAdapter.{cpp,h}`; `src/WEDWindows/WED_Sign_Editor.{cpp,h}`, `WED_Line_Selector.{cpp,h}`, `WED_Road_Selector.{cpp,h}`; the 13 pictures of "What goes"
- Modify: `cmake/WED.cmake` (sources, pictures, include directory `src/OGLE`), `src/WEDResources/WED.rc`, `src/WEDMap/WED_MapZoomerNew.{h,cpp}`, `src/WEDMap/WED_MapPreviewPane.h`, and whoever includes a deleted header; `test/qt/WEDQtTest.cpp`

**Interfaces:** Produces: `WED_MapZoomerNew` without base classes from GUI.

- [ ] **Step 1: The zoomer first.** Remove its base `GUI_ScrollerPaneContent`, `GetScrollBounds`, `ScrollH`, `ScrollV`, `ScrollReveal` and the broadcasts of `GUI_SCROLL_CONTENT_SIZE_CHANGED`. Its heirs are `WED_Map`, `WED_TCE`, `WED_MapPreviewPane`, `WED_LibraryPreview`. If one of them is a `GUI_Broadcaster` only through it and needs that, derive it directly. Build, run all tests, commit `The map's zoomer knows no scrollbars`.
- [ ] **Step 2: One class at a time.** For each: `git grep -nw <class>` in `src`, `test`, `cmake`. Users must be only files of this list, comments, and code in `#if` for other systems, which goes too. If something else uses it, stop deleting that one and say so. `RenderSign` and `plot_token` go with `WED_Sign_Editor`: only `GUI_TextTable` draws with them. What `WED_PreviewLayer` and `WED_GroupCommands` need is in part 9's `WED_SignModel`. `gradient.png` and `gradient_light.png` have to stay.
- [ ] **Step 3: Pictures.** For each: no use in `src` (`git grep -n <name>`), then the lines in `WED.cmake` and `WED.rc`, then the file. Don't remove entries of the enum in `WED_Colors.h`: they are the rows of `colors.png`.
- [ ] **Step 4: Tests.** Delete those that test only a deleted class: `TestCells`, `SquareCells`, `RowCells`, `endOpenEditsWhileTablesGo`, `refusedArrowKeepsTheSelection`, `doubleClickInTable`. Keep those of `GUI_Pane` and `GUI_Window` (`dragsReachPanes`, `ownDragReachesPanes`, `helpTipBoundsAreFlipped`, `scaleChangeRealigns`, `zoomPanesIgnoreHorizontalWheel`) on a pane of the test: part 11 decides about them.
- [ ] **Step 5: Build all targets,** `XWinQtTest` and `WEDQtTest` too, without new warnings; run all tests on both systems. Expected: 0 new failures. Then once more from an empty build folder of your own if the existing one hides a missing file: `cmake --build build_Release --config Release --clean-first`.
- [ ] **Step 6: Count.** `git diff --shortstat` of this task goes into the report.
- [ ] **Step 7: Commit** `The old tables, text fields, scrollbars and buttons go`.

---

### Task 11: Leftovers of the panels

**Files:**
- Modify: `src/UI/XWinPanels.qt.cpp`, `src/UI/XWinGL.qt.cpp` (it has the code of both canvas classes), `src/UI/XWinQtCanvas.qt.h`
- Test: `test/qt/test_xwin.cpp`, `test/qt/test_xwingl.cpp`

- [ ] **Step 1: Write the failing tests.**
  - `panelAtTheBottomStays`: a panel moved to the bottom, layout saved, a new window with that layout: it is at the bottom, with its height. (In the slice report: "a panel docked at the bottom doesn't keep its side across sessions".)
  - `threePanelsShareTheHeight`: three panels at one side, the third with a height of 200: it has 200 ± 10, and the first two keep their ratio.
  - `noDrawingInLayoutCode`: an `XWinQtCanvas` in a panel whose `Draw` runs an event loop, and a resize by hiding the other panel: `Draw` isn't on the stack inside `resizeEvent`.
- [ ] **Step 2: Run them.** A test that passes at once shows that the point is done: keep it, and remove the point from the slice report.
- [ ] **Step 3: Implement.** `AddPanel`: pass all panels of the side to `resizeDocks`. The guard in `XWinQtGL::resizeEvent` moves to `XWinQtCanvas`, so every canvas has it, and the comment in its header is corrected. If the bottom panel needs more than an hour, write what was found into the punch list and leave it.
- [ ] **Step 4: Run** on both systems. Expected: 0 new failures. **Commit** `Panels: bottom side, shared height, no drawing in layout code`.

---

### Task 12: The whole, by eye and in the documents

**Files:** `docs/knowledge/*.md`, `docs/bug-punch-list.md`, `docs/superpowers/qt-widgets/{decisions,slice-report}.md`, `docs/superpowers/plans/2026-12-24-qt-widgets.md`

- [ ] **Step 1: All tests** on both systems, phases 1-3, both parity runs: default layout, and all panels closed (a copy of `W/run-plan7/wed-closed.sh`). Every tool gives the same document. Expected: no difference in documents, 0 new failures.
- [ ] **Step 2: AddressSanitizer:** WEDQtTest once, in a build folder of your own below `W`, configured by hand from the cache of `build_Release` with `-fsanitize=address`. Two known lines have to be changed in a copy for it: `RTLD_DEEPBIND`, and `&*buf.begin()` with an empty vector (punch list). No new reports. If the build can't be set up in an hour, say so in the report.
- [ ] **Step 3: By eye,** with `W/real-xp` and an airport imported from the Gateway (reading is allowed; never submit): every tool chosen, one object made with changed options; light and dark (`W/merge-dbus/dark.sh`), scale 1 and 2, windows of 1750, 1366 and 1024. Pictures into the scratch folder, a comparison before and after for the report.
- [ ] **Step 4: Knowledge.** `wed-map-and-tce.md`: ownership, the index of tools and picture cells ("must stay in step": now also `ToolIcon`), the recipe for a tool (steps 2 and 4), scroller and tilt. `wed-ui-panes.md`: window assembly, cell editors. `gui-framework.md`: remove "Table editing lifetime" and "Tables as a framework", add the two new calls of `XWin`; the split is part 11. `wed-entities.md` line on `mTools`; `wed-mcp.md`: `set_tool`, tool options are Qt widgets. `index.md`: the row for OGLE goes. One entry in `log.md`.
- [ ] **Step 5: Punch list.** Remove, after checking each: "text typed in a table cell without Enter" (what part 9 left of it), "Text tables share their double-click state", "Table cell-edit trap holds raw pointers", "Two screens of different scale: old text fields". "GUI → WED layering violations": only what is left. "Pressing a strip button" under a screen reader: remove if the old edit was its only effect.
- [ ] **Step 6: Decisions,** from the next free number, each with question, options, choice, reason, reverse: places of tools and options; old picture as icons; letters stay out of Qt's shortcuts, and Escape goes to the map (24 stays, with this added); frames and ellipsis in `XQtStyle`; units in the prefs, and hidden options aren't saved; `GUI_SimpleScroller` and `GUI_PopupButton` deleted though unused before; no scrollbar; no menu of panels; options without undo and Undo keeps a typed one; the 3D window stays.
- [ ] **Step 7: Report.** Part 10 done in `slice-report.md` and in the main plan, with results, lines removed, "What users notice" and what turned out other than planned. For part 11: which functions of `GUI_Pane`, `GUI_Window` and `XWin` have no user now.
- [ ] **Step 8: Commit** `Docs: part 10, the map frame`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts. `WED.rc` has 13 lines less: WED must link and find its pictures.
2. The map without the old scroller: it shows at once after opening, after a resize and after minimizing. In 2019 the scrollbar was brought back on Windows, and for AMD graphics on the Mac, because the map stayed blank without it: try such a Mac if there is one.
3. Tool icons and options in the styles of Windows 11 and the Mac, light and dark, also with a change while WED runs, at 100, 150 and 200 %.
4. The tilt buttons over the map: no flicker, no black corner, also with an old graphics driver.
5. Mac: the focus after a choice from a native list, a check box and a tool button: letters must pick tools. Mac: Tab reaches lists only if the system's keyboard navigation is on; that is Qt's default.
6. A narrow window: ">>" opens the second row over the map, and a popup from there works.
7. A typed option and then: a click in the map, the menu bar, Cmd+S, Dock quit.
8. Two screens with different scale: icons and options stay sharp.
9. A screen reader reads the names of tools and options.
10. Escape in each panel, docked and floating, then a tool's letter. On the Mac also with a native list open.
11. Cut texts in lists: the "…" comes from our style on Linux only; see what the systems' styles do. Large text: icons and arrows grow.

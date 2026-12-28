# Qt Widgets Part 8: Hierarchy Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The hierarchy, the tree of all objects of a document, becomes a `QTreeView` in a dock panel, and the old OpenGL table goes. Until part 9 the panel is a tab behind the library, at the left.

**Architecture:** `WED_HierarchyModel` is a `QAbstractItemModel` that keeps a snapshot of the tree: object IDs only, no pointers. It is filled again when the document's structure changes. `WED_HierarchyPanel` connects it to the document: selection, open folders, names, lock and visibility, drops. The document stays the truth for all of it. The panel only shows it and starts commands.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts.

**Spec:** part 8 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11") and everything about part 8 in `docs/superpowers/qt-widgets/slice-report.md`. The report replaced the flat table of the main plan by a `QTreeView`.

## Global Constraints

The maintainer's words, binding:
- "one of the goals is to remove local UI logic, and move towards idiomatic qt code in the UI layers. This new tasks is an example of that, if there are more opportunities like it, take them!" (The example: a real `QTreeView` instead of a flat table with own arrow keys.)
- Qt's default behaviour over workarounds that mimic the old WED. Differences are logged, not avoided. Real bugs (crash, lost work, wrong output) are fixed.
- Panels hidden and shown as in the JetBrains IDEs, with the strip that exists.
- "as long as the preview location gets fixed": the preview stays under the library.
- Good looks matter. Fusion stays on Linux. Palette roles, no fixed colours, no assumed text size.
- "you can keep going, no need to stop for my review in between": no stops for approval. Choices go into `docs/superpowers/qt-widgets/decisions.md`, with how to reverse them.
- Gateway: "Importing an airport is fine, just make sure not to submit any new versions". Never submit, never use credentials.

Rules for the code:
- Branch `feat/qt_widgets`. No push, no rebase, nothing to `master`. One commit per task, or more.
- WED builds and runs after each task, on Linux, macOS and Windows. Only Linux can be tried here.
- Qt headers only in `*.qt.h` and `*.qt.cpp`; other headers may forward-declare Qt classes. No `Q_OBJECT` in `src/`: connect with lambdas.
- `earth.wed.xml` keeps its format. **One user action is one undo step.** No undo operation stays open between press and release.
- No `WED_Thing *` is kept across a command: IDs, and a fresh `Fetch`, which can return null.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`: an `XWinQtKeep` round Qt code that calls WED, and a check of `owner` after it.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Unrelated bugs go into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages.
- Read first: `docs/knowledge/wed-design-principles.md`, `wed-object-model.md`, `wed-ui-panes.md`, `gui-framework.md` ("Qt panels", "Qt timers, clipboard and drags"), `wed-mcp.md`.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest treeSelects` runs one test, `"name:row"` one row. `XWinQtTest` is the test of the window layer.
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only. No `pkill` or `killall`.
- `W` below is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores. `W/ref2` is the parity reference, `W/real-xp` an X-Plane folder with the real library.
- **Prototypes in `W/run-plan8/`,** on a stand-in for the document. Sources, not rules; where they differ, this plan is right:
  - `design.cpp`: the whole panel. Its `adding` flag is the first, wrong rule for the selection, and its `Slot()` goes in front of the next row instead of behind the previous one.
  - `press.cpp`: the right rule for the selection and the icon columns.
  - `tabs.cpp`: the tab behind the library.
- **Line numbers are from before parts 5 and 6.** Go by the names. If a named thing isn't there any more, those parts removed it: check with `git log -S`.

## Review Focus

1. **Something without a row is selected too** (a runway's end picked on the map, or a hit of an earlier search), and the user clicks a row that is already selected, or draws a selection with the mouse, then presses Delete: only what is marked in the tree goes. `clickDropsWhatHasNoRow` (Task 3).
2. **A name is typed, and Ctrl+S, the close box, a quit from the Dock or another command comes before Return:** the name is in the file, as one undo step. But a mouse that only moves over the map ends nothing, and Redo doesn't destroy the redo list. `typedNameIsKept`, `editorSurvivesTheMouse`, `redoUnderEditor` (Task 5).
3. **Undo, redo and Revert take objects away that are selected, open or being renamed:** no crash, no undo step from the tree itself, and mouse and keys still work. `treeFollowsDocument` (Task 3), `undoUnderEditor` (Task 5).
4. **The library's tab is clicked while the focus is in the tree, then Delete is pressed:** nothing in the document changes, as the tree can't be seen. `tabTakesFocus` (Task 1), `hiddenTreeGetsNoKeys` (Task 3).
5. **A drag that begins on a lock, and one from the tree of one document into that of another:** nothing moves. `treeLocks` (Task 6), `dropFromOtherDocument` (Task 7).
6. **50 000 objects:** a click, a select-all and a letter in the search field don't make the user wait. `bigHierarchy` (Task 4).

## Design

Short, with the reasons. The rules to build by are in the tasks.

**1. Place until part 9.** A panel `"hierarchy"`, title "Hierarchy", as a tab behind the library. The library is in front, the preview stays below both. The map keeps its width, and no default width changes. The properties stay in the OpenGL area until part 9 and get the full height of their column. Part 9 makes them a panel, and moves the hierarchy to the right with them. Not chosen: a panel at the right now. That makes two columns there, and takes 260 from the map until part 9. The price of the tab: library and hierarchy are seen together only if the user drags one away.

**2. The world isn't a row.** The old table showed "world" as its first line, which could be neither renamed, locked nor dragged. It is the invisible root now, as in other programs. That saves one indent. **Changed by the final review (decision 130):** a drop into the empty area, or at the lower edge of a row at the top level, is refused unless all of it is in the world already. The way out of an airport is the upper edge of such a row.

**3. Model: a snapshot of IDs, filled again as a whole.** Alternatives:
- straight on the `WED_Thing` tree: no. WED changes the tree first and sends `msg_ArchiveChanged` after the command, so Qt would see row counts that contradict what it knows. `AbortCommand` sends nothing at all. And `GetMyPosition` searches linearly.
- `QStandardItemModel`, as in the library: an item for each of 50 000 objects, with copies of names that then have to follow.
- a snapshot with exact `rowsInserted`/`rowsRemoved` or `layoutChanged`: keeps an open editor, but in the prototype the view stayed in its editing state for good when the edited row went away. With everything selected it took 130 ms instead of 15.
- **chosen:** snapshot, compare with the old one, `beginResetModel`/`endResetModel` only if it differs, then restore open folders, current row and scroll place, as `WED_LibraryPanel::Rebuild` does. `data()` asks the document at once, so names and icons are never old.

**4. Selection.** The document's selection is the truth, and each click, key or drawn selection is one step "Change Selection". What is selected but has no row stays only if the user adds with Ctrl or clicks an icon. What counts is how the gesture began, not what Qt answers at its end. (Task 3)

**5. Map to tree.** If the selection changes elsewhere and no selected row can be seen, the tree scrolls to one. It never opens a folder for that. New: the old table didn't scroll.

**6. Lock and visibility** are two narrow columns at the right edge, drawn with `QPainter` in the text colour, so they are sharp at each scale and work in dark mode. Qt has no icon of a lock, and WED links no SVG module. A closed lock and a struck eye if set, the same at half strength if a parent has it, a pale open lock and eye otherwise. A click never changes the selection. (Tasks 2 and 6)

**7. Names** use Qt's delegate and triggers: double-click and F2, on the Mac Return. Tab saves and goes on with the next row. The old second slow click goes. What WED doesn't let the user edit can't be edited here either. **Taxi signs can't be edited in the tree**: they need the sign editor, which the Selection tab has. The tree shows their text as it is stored. Pictures of signs in the tree are deferred to part 9, when the sign editor becomes a Qt widget.

**8. Keys.** Arrows, Home, End, `*`, `+`, `-` and letters (jump to a name) are Qt's, so letters aren't tool shortcuts here (decision 24). **Delete and Backspace delete the selected objects**, as the manual says. Menu shortcuts work as everywhere: Ctrl+A is WED's "Select All", which takes the top level only. Qt's own would select parents with their children, and such a selection can't be moved.

**The danger in that, which report and decision must name:** a user clicks a lock, so the tree has the focus. He presses "v" for the vertex tool. The selection jumps to an object whose name begins with v, perhaps outside the map's view. Delete then removes that object. One undo brings it back. Also, each jump is an undo step: "group 2" typed quickly makes 2 of the 100 that WED keeps. This follows from decision 24 and Qt's default, and stays.

**9. Open folders.** Everything is open unless its ID is in `mClosed`, as before. `PropertyPane0/Closed` in the file stays as it is. (Tasks 3 and 4)

**10. Search** is applied when the snapshot is made. It looks at the name and at what `IHasResource` or `IHasAttr` give, as before, but only for things that have a row. So points inside polygons and lines aren't found any more. A line or taxiway whose marking is the same everywhere is found by it; one with several markings isn't.

**11. Drag and drop** is `InternalMove`, and `WED_CanMoveSelectionTo` decides. One correction of Qt's answer: a drop on the lower edge of an open folder goes in front of its first child, where the line is drawn. The old pane did that too (`WED_PropertyTable::DoDropBetweenRows`). (Task 7)

**12. Expand All and Collapse All** are a context menu. The old Alt+arrows and Alt+triangle did that, half broken and unknown.

**13. A tab that is covered gives the focus away.** Qt leaves it there: after a click on the library's tab the tree kept the focus, and an open name editor too, both invisible. Delete would then remove objects nobody sees. So the window layer gives the focus to the panel that comes to the front. (Task 1)

### What was tried

All offscreen, with throwaway programs and a stand-in for the document: 50 000 objects in 15 or 2000 folders. The check of this plan ran three more on the same stand-in. Nothing was built or run in WED.

| | ms |
|---|---|
| walk and compare, nothing changed | 5 |
| refill, open all, select, lay out, paint | 15-20 |
| open all folders while the layout is pending | 1 |
| select every second row / read it back / paint it | 15 / 6 / 90 |
| the same without `QItemSelectionModel::reset()` first | 5 500-14 000 |
| read a selection with `selectedRows()`, 2000 folders | 2 200 |
| select all without uniform row heights | 340 |
| Ctrl+click with 25 000 separate ranges | 10 |
| search, refill and `expandAll` | 10 |
| letter that isn't found | 5 |
| start a drag with 25 000 selected | 33 |
| Qt's `droppingOnItself`, at each mouse move of a drag, 10 000 / 25 000 selected | 8 / 20-28 |

Real objects cost more: `Fetch`, `GetName`, `dynamic_cast`, `GetNthPropertyInfo`. `bigHierarchy` measures that.

- **Selection:** one signal per click, Shift+click and Ctrl+click; 8 while a selection is drawn. With Qt's answer at the release as the rule, a node picked on the map stayed selected after a selection was drawn without Ctrl. With the rule of Task 3 it goes; with Ctrl it stays. A selection drawn over the icon columns works.
- **Lock column:** a press there and 20 pixels of movement started a drag of *another*, selected row. With the rule of Task 3 it starts nothing, and a shaky click still counts as a click.
- **Tab:** the map stays as wide as with library and preview alone. `saveState` keeps the tab and which one is in front. Closed and opened again, it is a tab again. If the layout isn't activated between making the tab and `saveState`, the stored first layout has a preview 221 high instead of 297 (WED's `AddPanel` does activate it, in `PanelsChanged`). A row picked while the tree is covered or closed can be seen when it comes to the front, and after a refill the first row is the same.
- **Focus:** after a click on the library's tab or `raise()` it stayed in the covered tree, and an editor stayed open. With `tabifiedDockWidgetActivated` and `setFocus` it moves, and the name is saved. After `restoreState` it was on Qt's tab bar, then nowhere.
- **Keys:** Ctrl+A and Ctrl+Up reach the menu, not the view. Tab opens the next name. Return saves only from the event loop: directly after the key there is no undo step yet. A name with bytes that aren't UTF-8 changed by F2 and Return alone.
- **Rest:** setting the current row opens closed folders unless `autoScroll` is off; an empty group counts as open; drops on, above, below and beside rows; `QAbstractItemModelTester`; the icons in light and dark.

**Nobody has tried yet,** with the task that meets it first:
- the tab with WED's own `AddPanel`, stored layouts with it, and where the focus goes after Restore Frames (Task 1);
- the new block for the strip in phase 2, which is only written, as is all other code in this plan (Task 3);
- the tree in the real WED: focus, `GUI_QtFocus`, undo, two documents (Task 3);
- the times with real objects (Task 4);
- a rename that is saved because the focus goes to the map or to another tab; a quit from outside, with the new `msg_DocWillClose` (Task 5);
- a real drag. Qt's offscreen system has none, so only drag events were sent to the view, and not what `startDrag` does after the drop (Task 7);
- `WED_CanMoveSelectionTo` at each mouse move with thousands of objects (Task 7);
- keys sent to a Qt widget by the MCP server (Task 10);
- Windows, Mac, a screen reader.

### What goes, and what stays until part 9

Goes in Tasks 8 and 9: the hierarchy pane in `WED_DocumentWindow` with `mPropSplitter`; `GUI_FilterBar`, `GUI_Header`, `GUI_TextTableHeader`, `header.png`; the pane styles except `propPane_Selection`; tree, search, sorting and drop code in `WED_PropertyTable`; `WED_RegisterDND`, `WED_DoDragSelection`, `WED_IsDragSelection`.

Stays, as the property tabs use it: the rest of `WED_PropertyTable` and `WED_PropertyPane`, `GUI_Table`, `GUI_TextTable`, `GUI_Side`, `GUI_SimpleTableGeometry`, `GUI_ScrollerPane`, `lock.png`, `eye.png`, `disclose.png`, `EndOpenEdits`, `mAutoOpen`, `mMainSplitter2` with its width rules. The drop functions in `GUI_TextTableProvider` lose their only real user, but other tables implement them; they go with the tables.

### What users notice (for the report)

Place and look:
- The hierarchy is a panel: it can be hidden, moved and floated. The panel layout is forgotten once now, and once more in part 9.
- Until part 9 it is a tab behind the library, so the two aren't seen together unless one is dragged away. The properties have the full height at the right.
- "world" isn't listed. Lock and eye are at the right. The eye is struck through if hidden.

Mouse:
- The first click on a lock or eye toggles it, also in a row that isn't selected. Before, that click only selected the row. Ctrl+click there changed the selection; now it toggles for all selected objects.
- A pick on the map scrolls the tree to it.
- Objects can't be dropped on, or directly next to, a selected row. That is Qt's rule.
- A drop below the last row puts objects into the world, so scenery can leave its airport by a sloppy drop.
- Expand All and Collapse All are on the right mouse button.

Names:
- Double-click or F2 renames; a second slow click doesn't. **Return opens a name only on the Mac**, before on all systems.
- **Ctrl or Alt with Return or Tab gave a typed name to all selected objects. That is gone** in the tree; the Selection tab still does it.
- Signs are text, and are edited in the Selection tab.
- A typed name isn't lost when saving, closing or quitting. Redo while typing drops it, so that there is still something to redo.

Keys and search:
- Letters jump to names instead of choosing a map tool, and Delete deletes. Together that is a risk, see Design 8.
- The search no longer finds points inside polygons and lines, so not a line of which only some points have a marking.

---

### Task 1: A panel as a tab behind another one

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWin.qt.h`, `src/UI/XWinPanels.qt.cpp`
- Test: `test/qt/test_xwin.cpp`

**Interfaces (produced):**

```cpp
// behind: the id of a panel. This one becomes a tab with it, and that one stays in front. Side, width and height don't count then.
void	AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, int height = 0, const char * behind = nullptr);
```

- [ ] **Step 1: Write the failing tests,** next to `stripWithTabs`, with `PanelWin`.
  - `panelBehindAnother`: "lib", then `AddPanel("preview", "Preview", xwin_panel_left, 200, new QWidget, 150)`, then `AddPanel("tree", "Tree", xwin_panel_left, 200, new QWidget, 0, "lib")`. `tabifiedDockWidgets(lib)` is the tree. "lib" is in front (`visibleRegion()`), the preview below it and 150 high (give or take 10), the content as wide as without the tree. The same after `ShowAllPanels()`, also after the tree was brought to the front, closed, or floated before it. `GetPanelLayout` with the tree in front, given to a new window with the same panels, has the tree in front.
  - `tabTakesFocus`: a `QLineEdit` in the tree has the focus. A click on the tab "Library" (the visible `QTabBar`, `tabRect`): the focus is in "lib". The same with the strip button of "lib". And with `ShowAllPanels()`, which brings "lib" to the front: the focus is in the content or in "lib". With the focus in the content, none of these moves it.
- [ ] **Step 2: Run them.** `test/qt/headless.sh wayland build_Release/XWinQtTest panelBehindAnother tabTakesFocus`. Expected: they don't compile.
- [ ] **Step 3: `AddPanel`.** With `behind`: `addDockWidget`, `show`, `tabifyDockWidget(front, dock)`, `front->raise()`, all before `PanelsChanged()`, which activates the layout. `saveState` must come after that, as now, else `first_layout` has the wrong heights. No `resizeDocks`. An id that isn't there: `DebugAssert`, and go on as without `behind`.
- [ ] **Step 4: The focus.** Qt leaves it in the panel that is now covered.
  - Connect `QMainWindow::tabifiedDockWidgetActivated` in `XWinQtImpl`: if one of `tabifiedDockWidgets(activated)` is an ancestor of `focusWidget()`, then `activated->setFocus()`, which goes to its focus proxy. In an `XWinQtKeep`, as an editor that loses the focus saves, and calls WED.
  - After `RestoreFirstLayout`, in both callers: if `focusWidget()` is null, a `QTabBar`, or in a docked panel whose `visibleRegion()` is empty, then `content->setFocus()`.
- [ ] **Step 5: Run** all of `XWinQtTest` and `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Window layer: a panel can start as a tab behind another`.

---

### Task 2: The model

**Files:**
- Create: `src/WEDProperties/WED_HierarchyModel.qt.h`, `src/WEDProperties/WED_HierarchyModel.qt.cpp`
- Modify: `cmake/WED.cmake` (next to `WED_PropertyPane.cpp`)
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
// All things that WED_IsFolder lets one see, as a snapshot of IDs. WED changes the tree first and tells later, so between two calls
// of Fill an ID can be of something that is gone: then its row is empty.
class WED_HierarchyModel : public QAbstractItemModel {
public:
	enum { NameColumn, LockColumn, HideColumn, ColumnCount };

	WED_HierarchyModel(WED_Archive * archive, IResolver * resolver, QWidget * view);	// view: for its colors and scale. Is empty until Fill.

	bool			Fill(const string& search);			// false if it is as before. Else the model was reset.
	bool			IsSearching(void) const;
	void			Detach(void);						// from WED. Empty from then on.

	int				GetID(const QModelIndex& at) const;	// the world's for an invalid one, 0 without a document
	QModelIndex		Find(int id, int column = NameColumn) const;	// invalid if it has no row, and for the world
	bool			HasRow(int id) const;				// not for the world
	bool			IsFolder(int id) const;
	vector<int>		GetFolders(void) const;				// without the world
	QItemSelection	GetRows(const set<int>& ids) const;	// as few ranges as possible, over all columns. Skips what has no row.

	std::function<void(int id, const string& name)>		on_rename;
	std::function<bool(int row, int parent)>			can_drop;		// parent: an ID. row: as in canDropMimeData
	std::function<bool(int row, int parent)>			on_drop;
	// and the overrides of QAbstractItemModel: index, parent, rowCount, columnCount, data, setData, flags, mimeTypes, mimeData,
	// canDropMimeData, dropMimeData, supportedDropActions
};
```

- [ ] **Step 1: Write the failing tests.** `Fill(doc)` with "Taxi", "Hangar" and "Tower" is there (`FILL`).

```cpp
	void treeModel()
	{
		Doc doc = NewDoc();
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
		model.Fill("");
		QCOMPARE(model.rowCount(), 0);								// the world isn't a row
		FILL(doc);
		QVERIFY(model.Fill(""));
		QVERIFY(!model.Fill(""));
		WED_Thing * taxi = doc.Find("Taxi"), * hangar = doc.Find("Hangar"), * apt = taxi->GetParent();
		QCOMPARE(model.rowCount(), 1);
		const QModelIndex a = model.index(0, 0);
		QCOMPARE(model.GetID(a), apt->GetID());
		QCOMPARE(model.GetID(QModelIndex()), WED_GetWorld(doc.d)->GetID());
		QCOMPARE(model.rowCount(a), 3);
		QCOMPARE(model.Find(hangar->GetID()).data().toString(), QString("Hangar"));
		QCOMPARE(model.Find(hangar->GetID()).parent(), a);
		QCOMPARE(model.rowCount(model.Find(taxi->GetID())), 0);		// it has a ring with points, but isn't a folder
		QVERIFY(!model.HasRow(taxi->GetNthChild(0)->GetID()));
		QCOMPARE(model.GetFolders(), vector<int>{ apt->GetID() });

		// Name and resource, upper or lower case; and the folders above
		QVERIFY(model.Fill("hang"));
		QVERIFY(model.HasRow(apt->GetID()) && model.HasRow(hangar->GetID()) && !model.HasRow(taxi->GetID()));
		apt->StartCommand("Resource");								// else it is empty, and "^$" finds everything that has none
		dynamic_cast<IHasResource *>(hangar)->SetResource("lib/test.fac");
		apt->CommitCommand();
		model.Fill("^LIB/test.fac$");
		QCOMPARE(model.rowCount(model.Find(apt->GetID())), 1);
		PropertyVal_t line;											// the same marking at all its points: IHasAttr
		line.prop_kind = prop_EnumSet;
		line.set_val = { line_SolidYellow };
		apt->StartCommand("Marking");
		taxi->SetNthProperty(taxi->FindProperty("Line Attributes"), line);
		apt->CommitCommand();
		model.Fill("^solid yellow$");
		QVERIFY(model.HasRow(taxi->GetID()) && !model.HasRow(hangar->GetID()));
		model.Fill("nothing has this name");
		QCOMPARE(model.rowCount(), 0);
		QVERIFY(model.Fill(""));

		const int id = hangar->GetID();
		doc.Select("Hangar");
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!model.Find(id).data().isValid());					// not filled again yet
		QVERIFY(model.Fill("") && !model.HasRow(id));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(model.Fill("") && model.HasRow(id));
		model.Detach();
		QCOMPARE(model.rowCount(), 0);
		QVERIFY(!model.Fill(""));
	}

	void treeModelFlagsAndIcons()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		WED_Thing * hangar = doc.Find("Hangar"), * apt = hangar->GetParent();
		const QModelIndex h = model.Find(hangar->GetID()), a = model.Find(apt->GetID());
		QVERIFY(h.flags() & Qt::ItemIsEditable && h.flags() & Qt::ItemIsDragEnabled && !(h.flags() & Qt::ItemIsDropEnabled));
		QVERIFY(a.flags() & Qt::ItemIsDropEnabled);
		QVERIFY(!(h.siblingAtColumn(1).flags() & Qt::ItemIsEditable));
		auto icon = [&](const QModelIndex& row, int column) { return row.siblingAtColumn(column).data(Qt::DecorationRole).value<QPixmap>().toImage(); };
		auto lock = [&](int on) { WED_SetProperty(apt, "Locked", on); };
		const QImage open = icon(h, 1);
		QVERIFY(!open.isNull() && open != icon(h, 2));
		lock(1);
		const QImage inherited = icon(h, 1), locked = icon(a, 1);
		QVERIFY(open != inherited && inherited != locked && open != locked);
		QCOMPARE(h.siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Locked by a group above it"));
		view.setPalette(QPalette(Qt::black));						// text turns white
		QVERIFY(icon(a, 1) != locked);
	}
```

  And `treeModelNames`, in a document with the objects of `test/mcp/fixture_runway_taxiroute.json`, put in with `WED_MCP_InjectObjects` as `Fill` does:
  - The route "A" is editable. Set its property "Runway" to 09/27 (the value from `GetNthPropertyDict`): it isn't any more. A `WED_AirportSign` isn't.
  - A thing named `"Caf\xe9"`: `setData` with what `data(Qt::EditRole)` gives doesn't call `on_rename`. With another text it does.

  `WED_SetProperty(WED_Thing *, const char * name, int value)` is a new test helper: one command that sets a boolean property by `FindProperty` and `SetNthProperty`.
- [ ] **Step 2: Run them.** Expected: they don't compile, as the class is missing.
- [ ] **Step 3: Implement it.**
  - One `std::unordered_map<int, Row>` with `Row { int parent; int row; vector<int> kids; bool folder; }`, the world among them. `internalId` is the ID. `parent()` and `flags()` look the ID up with `find`: Qt's tester asks for the parent of an invalid index, and a stale ID must give an empty answer, not an exception.
  - `Fill`: walk from `WED_GetWorld(resolver)` through `CountChildren`/`GetNthChild`, only below what `WED_IsFolder` allows. Null for the world gives an empty model. A row that isn't kept isn't counted for its siblings' numbers.
  - A row matches the search as in `collect_recusive` in `WED_PropertyTable.cpp`: `ci_string` find in the name, else in `"^" + resource + "$"`, where the resource is from `IHasResource`, or if it isn't one, from `IHasAttr` (taxiways and airport lines). A row stays if it matches or if a row below it does.
  - `Fill` compares without looking at names. So a renamed hit stays in the results until the next search, as before.
  - `data()`: `Fetch` by ID each time. Display and edit role of the name column: the property "Name" as text. Tool tip: the name there; in the other columns "Locked", "Locked by a group above it", "Click to lock", and "Hidden", "Hidden by a group above it", "Click to hide". A thing without the property ("Locked" or "Hidden" gives -1 from `FindProperty`) has no icon and no tip. The parents to ask are those of the thing (`GetParent`), so a locked world counts.
  - `flags()`: enabled, selectable, drag-enabled; editable in the name column if the class isn't `WED_AirportSign` (compare `GetClass()` with `sClass`) and `GetNthPropertyInfo` of "Name" says `can_edit`: the name of a taxi route on a runway follows the runway. Ask that for the name column only, as Qt asks for each selected row, at each mouse move of a drag. If `bigHierarchy` (Task 4) shows it, keep the answer in `Row` and renew it at each `wed_Change_Properties`; drop-enabled for folders and for an invalid index.
  - `setData` does nothing and returns true if the text is what `data(EditRole)` gives. Else a name that isn't valid UTF-8 would change by F2 and Return alone. Otherwise it calls `on_rename`. `mimeTypes` is only `application/x-wed-hierarchy`, `mimeData` has it with no data. `canDropMimeData` needs that format and `can_drop`. `removeRows` stays Qt's, which does nothing: after a move the view asks the model to remove the dragged rows (`QAbstractItemViewPrivate::clearOrRemove`). Say so in a comment.
  - The icons, kept in a map by column, state, colour and scale:

```cpp
// x and y in 16ths of the size, which is PM_SmallIconSize. set: closed lock, struck eye. strength: 1 set, 0.5 by a parent, 0.25 not
static QPixmap	StateIcon(bool eye, bool set, double strength, int size, double scale, const QColor& color)
{
	QPixmap icon(QSize(size, size) * scale);
	icon.setDevicePixelRatio(scale);
	icon.fill(Qt::transparent);
	QPainter p(&icon);
	p.setRenderHint(QPainter::Antialiasing);
	p.scale(size / 16.0, size / 16.0);
	p.setOpacity(strength);
	const QPen pen(color, 1.4, Qt::SolidLine, Qt::RoundCap);
	p.setPen(pen);
	QPainterPath path;
	if (eye)
	{
		path.moveTo(1.5, 8);
		path.quadTo(8, 0.5, 14.5, 8);
		path.quadTo(8, 15.5, 1.5, 8);
		p.drawPath(path);
		p.setBrush(color);
		p.drawEllipse(QPointF(8, 8), 1.6, 1.6);
		if (!set) return icon;
		const QLineF stroke(3, 13.5, 13, 2.5);
		p.setCompositionMode(QPainter::CompositionMode_Clear);		// a gap round the stroke
		p.setPen(QPen(color, 4));
		p.drawLine(stroke);
		p.setCompositionMode(QPainter::CompositionMode_SourceOver);
		p.setPen(pen);
		p.drawLine(stroke);
		return icon;
	}
	const double aside = set ? 0 : 3;								// the shackle of an open lock
	path.moveTo(5 + aside, 7);
	path.lineTo(5 + aside, 5);
	path.arcTo(5 + aside, 2, 6, 6, 180, -180);
	if (set) path.lineTo(11, 7);
	p.drawPath(path);
	p.setBrush(color);
	p.drawRoundedRect(QRectF(3.5, 7.5, 9, 6.5), 1, 1);
	return icon;
}
```

- [ ] **Step 4: Run** the three tests on `wayland`. Expected: PASS. If the tester complains, the model is wrong, not the tester.
- [ ] **Step 5: Commit** `Hierarchy: a Qt model of the document's tree`.

---

### Task 3: The panel and its selection

The old pane stays below the properties until Task 8, so both can be compared. A Gateway import closes its groups only there until then.

**Files:**
- Create: `src/WEDProperties/WED_HierarchyPanel.h`, `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Modify: `cmake/WED.cmake`, `src/UI/XWin.qt.h` (`XWinQtImpl::layout_version`, one more than it is), `src/WEDWindows/WED_DocumentWindow.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`, `test/mcp/test_phase2.py`

**Interfaces:**
- Consumes: `WED_HierarchyModel` (Task 2), `XWin::AddPanel` with `behind` (Task 1), `GUI_QtFocus`.
- Produces:

```cpp
// The tree of all things of a document, in a panel "hierarchy" of its window, as a tab behind "library". Qt widgets, but no Qt in this header.
// - The document is the truth for everything here except which folders are open.
// - The constructor fills the tree once. After that only messages of the archive do.
// - Delete it before `window` and `parent`. The archive must still be there. The widgets can stay longer.
class WED_HierarchyPanel : public GUI_Listener {
public:
					WED_HierarchyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver);
	virtual			~WED_HierarchyPanel();

	virtual	void	ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam);
private:
	struct Widgets;
	void			Update(const string& search);			// fills the model, and keeps open folders, current row and place
	void			KeepClosed(void);						// mClosed from the view. Not while searching.
	void			OpenFolders(void);						// the view from mClosed; all while searching
	void			MarkSelected(void);						// the document's selection in the tree
	void			Reveal(void);							// scrolls to a selected row if none can be seen
	void			Select(void);							// the other way round. The window can be gone after it, and we too.
	set<int>		mClosed;								// IDs of folders. All others are open.
	...
};
```

  In the `.qt.cpp` a `HierarchyView : public QTreeView` with `std::function<void(void)> on_select` and `bool KeepsOthers(void) const`.

- [ ] **Step 1: A helper for the tests,** next to `struct Library`:

```cpp
struct Hierarchy {
	Doc				doc;
	QDockWidget *	dock;		// "hierarchy"
	QLineEdit *		search;
	QTreeView *		list;
	explicit Hierarchy(const Doc& doc);								// brings it to the front, and waits until it can be seen: else clicks hit the library
	QModelIndex		Row(const string& name, int column = 0) const;	// by the ID of doc.Find(name)
	QStringList		Rows(void) const;								// that aren't in a closed folder
	void			Click(const string& name, int column = 0, Qt::KeyboardModifiers m = Qt::NoModifier) const;	// through the window, after scrollTo
	set<string>		Selected(void) const;							// names in the document's selection
	set<string>		Marked(void) const;								// names of the rows that are selected in the tree
};
```

  `Library`'s constructor brings the library to the front in the same way, for tests that use both.

  And `QStringList NewSteps(const Doc& doc, std::function<void(void)> what)`: the names that `WED_UndoMgr::GetUndoNames` has more after `what` and a `QTest::qWait(50)` than before. It also sees a step that changes nothing. For 100 steps and more the list is full, so call it in new documents.
- [ ] **Step 2: Adapt what exists.** `Library::Place` moves the hierarchy too: `"right"` and `"bottom"` make it a tab behind the library there again (`tabifyDockWidget`, then `raise`), `"closed"` and `"floating"` close it. The library's list gets lower by the height of the tabs: if `previewPanel` fails at 700 x 400 for that, make that window higher.
  In `test_library_panel` of phase 2 the strip has a third button, whose first click only brings a tab to the front, so `both()` hides no longer everything. Replace that block:

```python
    # From the top, the strip has a button for the library, the preview, and the hierarchy, which is a tab behind the library
    before, buttons, looks = width(), [], []
    for y in range(top + 5, bottom - 20, 24):
        call("execute_command", name="wed_RestorePanes")
        shown = panels()
        click(9, y)
        look = panels(), width()
        if look[0] != shown and look not in looks:                      # else it is the button before, or none
            buttons.append(y); looks.append(look)
    check("the strip has three buttons", len(buttons) == 3)
    call("execute_command", name="wed_RestorePanes")
    for y in buttons: click(9, y)                                       # with the library gone, the hierarchy is in front
    check("clicks on the strip hide all panels", width() > before + 100)
    for y in buttons: click(9, y)
    check("and show them again", width() == before)
```

- [ ] **Step 3: Write the failing tests.**
  - `hierarchyPanelPlace`: in a new document the library is in front, the hierarchy a tab with it, the preview below, about 300 high, and the map as wide as with the hierarchy closed. After its strip button the hierarchy is in front. Restore Frames brings the library back to the front.
  - `treeSelects`: for a click, Ctrl+click, Shift+click, the Down key and Shift+Down: `Selected() == Marked()`, and `NewSteps` is exactly "Change Selection". A click on the selected row: none. After Undo the tree marks what was selected before, and Redo brings it back.
  - `treeSelectsWithTheMouse`: a press in the empty area below the rows, moves over all three, release: no step before the release, one after it. The same with the pointer over the two icon columns.
  - `treeFollowsMap`: `doc.Select("Tower")`: `Marked()` is Tower, no further undo step. With 200 more objects in the airport and the list scrolled to its top, selecting the last one scrolls to it; with the airport closed it stays closed. Selecting something that can be seen doesn't scroll. The same with the library in front while selecting: when the hierarchy comes to the front, the row can be seen.
  - `clickDropsWhatHasNoRow`:

```cpp
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		auto both = [&] { node->StartOperation("Select"); sel->Clear(); sel->Insert(node); sel->Insert(doc.Find("Hangar")); node->CommitOperation(); };
		both();
		tree.Click("Tower", 0, Qt::ControlModifier);
		QCOMPARE(sel->GetSelectionCount(), 3);						// Ctrl adds
		both();
		tree.Click("Hangar");										// is marked already, so Qt sends no signal
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(doc.Find("Hangar")));
		both();
		tree.Click("Tower", 1);										// an icon: changes no selection
		QCOMPARE(sel->GetSelectionCount(), 2);
```

    Then with the node alone: drawing a selection over the rows without Ctrl drops it, with Ctrl held from the press on it stays. A right click on a marked row drops nothing.
  - `treeFollowsDocument`: close a group, scroll, select; then delete, undo, redo, move (`wed_MoveFirst`), group, ungroup and `Revert`, each through `doc.w->HandleCommand`. After each: `Rows()` equals what a walk through the document gives, the group is closed as long as it exists, `Selected() == Marked()`, the first row in view is the same if it still exists, and `NewSteps` is what the command itself makes.
  - `hiddenTreeGetsNoKeys`: a click on "Hangar", then on the library's tab, then Delete and "x": the document is as before, with no new step.
- [ ] **Step 4: Run them.** Expected: they don't compile.
- [ ] **Step 5: Implement it.** `Widgets`, `mMarking`, the signal context, margins of 4 and the destructor as in `WED_LibraryPanel.qt.cpp`. What differs:
  - View: header hidden, `setUniformRowHeights(true)`, `ExtendedSelection`, for now `NoEditTriggers` (Task 5 changes that; until then nobody has set `on_rename`); name column stretched, the two others `Fixed`, `PM_SmallIconSize` + 6 wide, `setMinimumSectionSize(1)`, no stretched last section. A `QLineEdit` "Search" with a clear button above it, which does nothing until Task 4. Focus proxy of the box: the view.
  - **How a gesture began** decides two things. `mousePressEvent` notes, before Qt's: `mOnIcon`, there is a row under the mouse and its column is lock or eye (in the empty area `indexAt` is invalid, and that isn't an icon); `mKeepOthers`, `mOnIcon` or Ctrl is held. `keyPressEvent` notes `mKeepOthers`: Ctrl is held. Qt's own answer at the release can't be used for this: after a drawn selection it is `NoUpdate`.
  - `selectionCommand`: `NoUpdate` for a mouse event if `mOnIcon`, else Qt's answer. `mouseMoveEvent`: nothing if `mOnIcon`, so a press on an icon neither draws a selection nor starts a drag of the selected rows.
  - `mouseReleaseEvent`: Qt's, then, for the left button, `on_select`. Always, because of `clickDropsWhatHasNoRow`.
  - `Select()`, from `selectionChanged` and `on_select`: nothing if `mMarking` or `state() == DragSelectingState`, as Qt changes the selection at each move then. The new set is what the ranges of `selection()` say (never `selectedRows()`, which takes seconds with many folders), and with `KeepsOthers()` also what is selected and has no row. Nothing if it equals the document's. Else `StartOperation("Change Selection")` on the `ISelection`'s `IOperation`, erase and insert the differences, `CommitOperation`. Then the moderator mode: copy that block from `WED_PropertyTable::SelectionEnd` (the old one goes in Task 9), with `parent->DispatchHandleCommand`. **Skip it if nothing is selected:** a click into the empty area does that, and `GetNthSelection(0)` asserts then. After it the window can be gone.
  - `MarkSelected()`: nothing if the tree already marks it. Else `QItemSelectionModel::reset()` first, then `select(GetRows(...), Select)`: without `reset()` Qt took seconds with many separate rows. `reset()` sends no signal, so update the viewport. Then the current row with `NoUpdate` and `autoScroll` off, as in the library. All under `mMarking`.
  - `Update()`: `KeepClosed`, note first row in view, current row and scroll value, `Fill`, and if that was true `OpenFolders`, current row, then `scrollTo` the first row with `PositionAtTop`, or the old scroll value if it is gone. All under `mMarking`.
  - `KeepClosed` reads the view (`isExpanded` of each of `GetFolders()`), and is called when the set is needed, not from signals. IDs that have no row stay as they are. `OpenFolders`: `setExpanded` for all folders with a row, open unless in `mClosed`; so new ones are open.
  - `ReceiveMessage`, for `msg_ArchiveChanged` of the archive: `Update` with the current search if `inParam & (wed_Change_CreateDestroy | wed_Change_Topology)`; `MarkSelected`; `Reveal` only if the selection differs from the one at the last message and didn't come from `Select`; `viewport()->update()`.
  - `Reveal`: go through the rows in view with `indexBelow` and stop if one is selected. Else take the first selected one whose folders are all open. Don't ask `visualRect` for each selected thing, that is linear each time.
- [ ] **Step 6: `WED_DocumentWindow`.** `mHierarchy` right after `mLibraryPanel`, before `SetPanelLayout`; deleted in the destructor before the preview window.
- [ ] **Step 7: Run** all of `WEDQtTest` and phase 2 on both systems. Expected: 0 new failures.
- [ ] **Step 8: Commit** `Hierarchy: a panel with a Qt tree, its selection is the document's`.

---

### Task 4: Stored folders, search, large documents

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`, `src/WEDWindows/WED_DocumentWindow.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced),** public in `WED_HierarchyPanel`:

```cpp
	void			FromPrefs(IDocPrefs * prefs);			// opens all folders that aren't in there
	void			ToPrefs(IDocPrefs * prefs);
```

- [ ] **Step 1: Write the failing tests.**
  - `closedFoldersAreStored`: a file with `PropertyPane0/Closed` for one of two groups opens with that one closed. Open it, close the other, save: the file has only the other's ID. New things are open. A search doesn't change it. `Revert` brings the stored state back.
  - `treeSearch`: type "hang": `Rows()` is the airport and Hangar, all open. Clear it: all rows, closed folders closed again. Return and Escape in the field do nothing to the document.
  - `bigHierarchy`, rows "15 groups" and "2000 groups": one command that makes 50 000 `WED_ObjPlacement`. **The panel's own work:** a second `WED_HierarchyPanel` in a plain `XWin` of the test (with a panel "library"), on the same document, with the document's window as `parent`. Time its `ReceiveMessage` and a `grab()` of its viewport, for: everything new; nothing changed but `wed_Change_Topology` sent; all 50 000 selected; every second one selected. Also its search for a letter, clearing it, and a drag's start (`selectedIndexes()` with `flags`). Fail above 150 ms for each; if a real object makes that too tight, find out what takes the time before raising it. **In the whole window,** only print: a click, `gui_SelectAll`, a letter in the search, Undo of all. Those times contain six property tables, and until Task 8 the old pane.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement it.**
  - `ToPrefs`: `KeepClosed`, then `WriteIntSetPref("PropertyPane0/Closed", ...)` with those IDs that the archive still has. `FromPrefs` replaces `mClosed` and calls `OpenFolders`. They replace those of the old pane at the three places in `WED_DocumentWindow`: constructor, `msg_DocWillSave`, `msg_DocLoaded`. After Revert `msg_ArchiveChanged` comes first, so the tree is filled before `FromPrefs`.
  - Search: `textChanged` calls `Update(text)`. While searching all is open, and `KeepClosed` does nothing.
- [ ] **Step 4: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures. Note the times for the report.
- [ ] **Step 5: Commit** `Hierarchy: closed folders are stored, and a search`.

---

### Task 5: Names, and typed text that isn't lost

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`, `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDCore/WED_Messages.h`, `src/WEDCore/WED_Document.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
	// WED_HierarchyPanel. save: a name that is being typed becomes a command of its own. Else it is dropped.
	void			EndEdit(bool save);
	bool			HasTypedName(void) const;				// a name is being edited, and its text isn't the thing's name

	// WED_Messages.h
	msg_DocWillClose,			// before the document is asked whether it has changes to save. It can stay open after this.
```

- [ ] **Step 1: Write the failing tests.** Qt saves a name after Return from the event loop, so wait before you compare.
  - `treeRenames`: double-click "Hangar", type `Shed`, Return: `Find("Shed")`, `NewSteps` is the click's own and "Change Name". The same with F2. Escape: nothing. Return without a change: no step, also for the name "Caf\xe9". Tab after typing: the name is saved and the next row's editor is open. A click on the map after typing: saved, and one step before the map's own. A click on the library's tab: saved.
  - `editorSurvivesTheMouse`: an editor with typed text, then the mouse moves over the map, without a click: the editor is open, there is no step. The same over the properties.
  - `typedNameIsKept_data`: `"Ctrl+S"`, `"Ctrl+S, saved before"` (`doc.d->Save()` first, so the document isn't dirty), `"close box"`, `"quit"` (`WED_Document::TryCloseAll()`, as from the Mac's Dock or a logout, saved before), `"Duplicate"` (by its shortcut), `"strip"` (the panel's button), `"library strip"` (that of the library), `"library"` (a click there). Each after typing `X` over "Taxi" without Return: the name is in the document, and for the first four (`sSaveAnswers = { close_Save }`) in the file.
  - `redoUnderEditor`: rename Hangar to Shed, `gui_Undo`, open an editor, type, `gui_Redo` through `DispatchHandleCommand`: the name is Shed, the typed text is gone, no editor.
  - `undoUnderEditor`: with an editor open, `GetUndoMgr()->Undo()` directly so that its object goes: no crash, no editor, and a click and a double-click on another row work.
  - `namesNotToEdit`: a `WED_AirportSign`: its row shows the text of the property. A taxi route on a runway (as in `treeModelNames`). A double-click and F2 open no editor on either.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Names.** Remove `NoEditTriggers`: Qt's default triggers for a tree are double-click, F2 and Return on the Mac. `on_rename`: nothing if the thing is gone, else `StartCommand("Change Name")`, `SetNthProperty(FindProperty("Name"), ...)`, `CommitCommand`, all in an `XWinQtKeep`.
  `EndEdit`: if the viewport has a `QLineEdit`, `commitData` if it should save, then `closeEditor(..., NoHint)`. The editor is deleted later, so after that rename it (`setObjectName`) or keep a pointer: a second `EndEdit` must do nothing.
- [ ] **Step 4: Who calls it.**
  - First in `WED_DocumentWindow::HandleCommand`:

```cpp
	switch(command) {
	case wed_autoClosePane:								// come with each move of the mouse
	case wed_autoOpenPropPane:	break;
	case gui_Undo:										// the field has nothing of its own to undo or redo, else these don't come here.
	case gui_Redo:				mHierarchy->EndEdit(false);	break;	// Saving would empty the redo list
	default:					mHierarchy->EndEdit(true);
	}
```

  - `CanHandleCommand`, `gui_Save`: `mDocument->IsDirty() || mHierarchy->HasTypedName()`. Else Ctrl+S does nothing in a document without changes, and the name stays unsaved.
  - `WED_Document::TryClose` first sends `msg_DocWillClose`, and the window answers with `EndEdit(true)`. That covers the close box, and `TryCloseAll`, which a quit from the Dock or a logout calls without any window.
  - `WED_DocumentWindow::PanelButton`, a new override: the base class's (`GUI_Window`), then `EndEdit(true)`.
- [ ] **Step 5: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 6: Commit** `Hierarchy: rename in the Qt tree, and typed names aren't lost`.

---

### Task 6: Lock, hide, delete, context menu

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`

- [ ] **Step 1: Write the failing tests.**
  - `treeLocks`: a click on "Hangar"'s lock with "Tower" selected: Hangar is locked, `Selected()` is still Tower, one step named "Change Locked". A second click unlocks; two quick clicks toggle twice. With Hangar and Tower selected, a Ctrl+click on Hangar's eye hides both in one step, and an Alt+click shows both. A double-click on a folder's lock doesn't close the folder.
    With Tower selected, a press on Hangar's lock, 40 pixels of movement and the release: nothing is dragged or toggled, no step. With 2 pixels it is a click.
    With Hangar and the ring of Taxi (its first child, as picked on the map) selected, Ctrl+click on Hangar's lock: Hangar is locked, the ring isn't.
  - `treeDeletes`: Delete with two selected: both gone, one step. The same with Backspace. Delete in the search field and in a name's editor only deletes text. With nothing selected, nothing happens.
  - `treeCommands`: with the focus in the tree, `gui_Duplicate`, `wed_Group`, `wed_MoveFirst` and `gui_SelectAll` act on the document, by shortcut and by `DispatchHandleCommand`. The key "m" doesn't change the map tool. Ctrl+A in an open name selects its text.
  - `treeExpandCollapse`: the actions of the context menu; after "Collapse All" `ToPrefs` has all folders, after "Expand All" none.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Lock and visibility** from `QTreeView::clicked` in the other columns, left button. Modifiers: those of the release event, noted in `mouseReleaseEvent`. The new value is the opposite of the clicked thing's own one. With Ctrl or Alt it goes to all selected things that have the property, as `WED_PropertyTable::AcceptEdit` does with `apply_all`; a clicked thing that isn't selected isn't changed then. If nothing is selected, it is only the clicked one. **A child of a `WED_GISPolygon` always gets 0,** as there: rings must never be locked or hidden, and they can be selected on the map without having a row. `mouseDoubleClickEvent` outside the name column: `mousePressEvent`, else Qt opens or closes the folder and sends no second `clicked`.
- [ ] **Step 4: Delete and Backspace** in `HierarchyView::keyPressEvent`: `DispatchHandleCommand(gui_Clear)` on the window if `DispatchCanHandleCommand` allows it. All others are Qt's.
- [ ] **Step 5: Context menu** in `contextMenuEvent`: a `QMenu` with "Expand All" and "Collapse All", `exec` inside an `XWinQtKeep` and an `XWinQtLoop`, as `PackBox` in the library. "Collapse All" sets `mClosed` to all folders, "Expand All" empties it, then `OpenFolders`. Disabled while searching. The keyboard's menu key opens it at the current row.
- [ ] **Step 6: Run** all of `WEDQtTest` on both systems. Expected: 0 new failures.
- [ ] **Step 7: Commit** `Hierarchy: lock, hide and delete in the Qt tree`.

---

### Task 7: Drag and drop

**Files:**
- Modify: `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`
- Test: `test/qt/WEDQtTest.cpp`

- [ ] **Step 1: Write the failing tests.** A new helper `DropAt(Hierarchy&, QPoint)` sends `QDragEnterEvent`, `QDragMoveEvent` and `QDropEvent` with the model's `mimeData` to the viewport, with `setDragDropMode(DragDrop)` for that time, since Qt refuses events without a source in `InternalMove`. It runs everywhere. It doesn't reach Qt's `droppingOnItself`, which needs a source: only the real drags below test that.
  - `treeDrops_data`, all in an airport with Taxi, Hangar, Tower and a group "Shed" with "One" and "Two" (objects), behind them. Columns: selected, target row, height in it (0 top, 1 bottom), new parent, new position, or refused:

| row | selected | target | at | expected |
|---|---|---|---|---|
| above | Tower | Taxi | 0.2 | airport, 0 |
| below | Taxi | Hangar | 0.8 | airport, 1 |
| into a folder | Taxi | Shed | 0.5 | Shed, 2 |
| under an open folder's line | Taxi | Shed | 0.97 | Shed, 0 |
| under a closed folder | Taxi | Shed (closed) | 0.97 | airport, 3 |
| several, in the tree's order | Tower + Taxi | One | 0.8 | Shed, 1 and 2, Taxi first |
| folder into itself | Shed | One | 0.2 | refused |
| a group and its child | Shed + One | Taxi | 0.2 | refused |
| airport into its group | airport | Shed | 0.5 | refused |
| airport member out | Taxi | empty area | | refused (its class needs an airport) |
| scenery out | One | empty area | | refused (decision 130) |
| search hides Hangar | Tower, search "t" | Taxi | 0.8 | airport, 1: directly behind Taxi |

    Accepted: one step "Reorder", the moved things stay selected, and folders stay open. Refused: `Content()` as before, no step. Check the rows from "a group and its child" on against `WED_CanMoveSelectionTo` first and correct the table if it decides otherwise: it is right.
  - `dropInHierarchy` (exists): on the new tree, with a real drag through the window as now, on `xcb` only. Also check that nothing was removed: `CountChildren()` stays. And a drop on a selected row does nothing.
  - `dropFromOtherDocument`, `xcb` only: a real drag from the tree of one document to that of another, each with a selection: both `Content()` as before.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: Implement it.** `setDragDropMode(InternalMove)`, `setDropIndicatorShown(true)`. Where a drop goes:

```cpp
// The view gives a row of the tree. With a search that isn't the position in the document. And below the line of an open folder is in
// front of its first child: that is where the view draws the line. The view itself would answer "behind the folder".
pair<WED_Thing *, int>	WED_HierarchyPanel::DropTarget(int row, int parent)
```

  - `row > 0`, the view's `dropIndicatorPosition()` is `BelowItem`, and row `row - 1` is a folder that is expanded and has rows: that folder, position of its first child.
  - `row < 0`, or a parent without rows: behind all its children, `CountChildren()`.
  - `row > 0`: directly behind the thing in row `row - 1`: its `GetMyPosition()` plus 1. With a search, things that aren't shown can follow it.
  - `row == 0`: the position of the thing in that row.

  `can_drop` is `WED_CanMoveSelectionTo`, `on_drop` the same and then `WED_DoMoveSelectionTo`, which makes one command. What moves is the document's selection.
- [ ] **Step 4: `HierarchyView::startDrag`:** `XWinQtKeep`, then Qt's inside an `XWinQtLoop`, then `XQtKeyTracker::Get().Clear()`, as `XWin::StartDrag` does. After the drop `clearOrRemove` runs on the refilled model.
- [ ] **Step 5: Time `can_drop`** with 10 000 selected taxiways of 20 points each. `Iterate_CollectRequiredParents` walks all children and makes a `set<string>` for each, so objects without children would show nothing. If it takes more than 20 ms, keep the answer per target and `WED_Archive::CacheKey()` for the time of the drag. Qt's own `droppingOnItself` comes on top at each move, and can't be kept: write its time into the report.
- [ ] **Step 6: Run** both systems. Then a real drag on Wayland, with the `Input` class of `test/qt/drag_real_input.py`: a drop, Escape during a drag, and a drag to the lower edge of a long tree, which must scroll. The next click after each must work.
- [ ] **Step 7: Commit** `Hierarchy: drag and drop in the Qt tree`.

---

### Task 8: The old hierarchy leaves the window

**Files:**
- Modify: `src/WEDWindows/WED_DocumentWindow.{h,cpp}`, `src/WEDProperties/WED_HierarchyPanel.{h,qt.cpp}`, `src/WEDImportExport/WED_GatewayImport.*`, `src/GUI/GUI_QtFocus.qt.cpp`
- Test: `test/qt/WEDQtTest.cpp`, `test/mcp/test_phase2.py`

**Interfaces (produced):** `void WED_HierarchyPanel::Close(const set<int>& folders);	// besides those that are closed. They may be so new that no message told of them yet.`

- [ ] **Step 1: Port the tests.**
  - `EditName(doc, name)` opens the name in the Selection tab: select the thing, `FindCell(doc, false, ...)`, click, Ctrl+A. So `panelFocusEndsOldEdit`, `otherFocusChangesLeaveEditOpen`, `floatingPanelEndsEditOfItsDocument`, `clickInLibraryEndsEdit` and `mousePanelEndsEachEdit` go on testing WED's own editor, which is there until part 9. `clickInLibraryEndsEdit` gets a row "hierarchy".
  - `FindCell` loses its parameter `hierarchy`. `gestureLeavesNothingBehind`, `refusedArrowsInWED` and the last part of `floatingPanelEndsEditOfItsDocument` use `Hierarchy`. In `refusedArrowsInWED` Ctrl+Down is the shortcut of "Select Children", which is disabled for a facade. Qt then gives the key to the tree, which moves only its current row: the selection must stay, as the test says.
  - `twoQuickClicksOpenCell` goes (`treeRenames`), `hierarchySplitterStays` goes with the splitter. `storedPlaceStays` counts two tables at the right (`QVERIFY(right >= 2)`): count what is there now. The widths in it, in `oldWindowPrefsStay`, `splittersFitAfterResize` and `splittersComeBack` stay as they are, as the panel takes nothing from the map. A file with `window/prop_split` 450 still has 450 after saving.
  - New `panelMapPanel`: a click in the tree, a drag on the map, a click in the tree: `GUI_QtFocus` has WED's focus after the first and third, the window after the second, and the drag is one undo step.
  - New `closeNewFolders`: in one command a group is made, and `Close({ its ID })` called before `CommitCommand`: it is closed in the tree after it, and in the saved file.
  - Phase 2: the loop "A name in the hierarchy" with its fixed offsets goes. Task 10 puts something better there; the panel's rename is covered by `treeRenames` until then.
- [ ] **Step 2: Run them.** Expected: `closeNewFolders` doesn't compile.
- [ ] **Step 3: `WED_DocumentWindow`.** `mPropPane`, `mPropSplitter`, `mPlacedProp` go; the tabs become the second pane of `mMainSplitter2`, sticky (0,1,1,1). `mStoredSplit[2]` stays and is written like the fourth value: `OldSplit(mStoredSplit[2], <room below it when opened>, zw[1])`, and in `mOldSplitRoom` too. Restore Frames sets no `mStoredSplit[2]` any more. The comment at `MIN_RIGHT_WIDTH` speaks of the hierarchy: change it. No default width changes.
- [ ] **Step 4: Gateway import.** Whatever part 6 left with a `WED_PropertyPane *` gets the `WED_HierarchyPanel *`, and `SetClosed(cat_list)` becomes `Close(cat_list)`. This runs inside the import's command, before any message; `mClosed` holds the IDs until the model is filled. If the import gave no airport, `g` is null there: guard it. Test by hand in Task 11.
- [ ] **Step 5: `GUI_QtFocus::FocusMoved`:** after `EndOpenEdits`, call `TakeFocus` only if `alive` and Qt's focus is still in the panel (`mPanel->isAncestorOf(QApplication::focusWidget())` or the panel itself), or is null because the program lost it. An alert in `EndOpenEdits` can have moved it to the map. If a cell can be found whose text brings an alert, test it (`grep DoUserAlert` in `GUI_TextTable.cpp` and the editors); if not, say so.
- [ ] **Step 6: Run** both test programs and phases 1 to 3 on both systems. Expected: 0 new failures. Compare the times of `bigHierarchy` in the whole window with those of Task 4.
- [ ] **Step 7: Commit** `The old hierarchy pane is out of the window`.

---

### Task 9: The old code goes

**Files:**
- Modify: `src/WEDProperties/WED_PropertyPane.{h,cpp}`, `src/WEDProperties/WED_PropertyTable.{h,cpp}`, `src/WEDMap/WED_ToolUtils.{h,cpp}`, `src/GUI/GUI_Table.{h,cpp}`, `src/GUI/GUI_TextTable.{h,cpp}`, `cmake/WED.cmake`, `src/WEDResources/WED.rc`
- Delete: `src/GUI/GUI_FilterBar.{h,cpp}`, `src/WEDResources/tables/header.png`

- [ ] **Step 1: Delete.** Before each, `grep -rn` over `src`, `cmake` and `test`; if there is another user, leave it and say so in the commit.
  - `GUI_FilterBar`, `GUI_Header`, `GUI_TextTableHeader` with its provider, `GUI_HeaderContent` if nothing uses it (`FindCell` in the tests does), `header.png` with its lines in `WED.rc` and `WED.cmake`.
  - `WED_PropertyPane`: the parameter `pane_style` with its enum, `mFilter`, `mHeader`, `mTextTableHeader`, `SetClosed`, `FromPrefs`, `ToPrefs`. `MouseMove` with `wed_autoOpenPropPane` stays.
  - `WED_PropertyTable`: `mOpen` with `GetOpen`, `SetOpen`, `ToggleOpen`, `SetClosed`, `GetClosed`; `SetFilter`, `mSearchFilter`, `Resort`, `mSortedCache`, `collect_recusive`; `mFilter`; the block for moderators in `SelectionEnd`; the bodies of `SelectDisclose`, `ToggleDisclose`, `DoDrag`, `GetLegalDropOperations` and the drop functions, which become the "nothing" that `WED_ToolInfoAdapter` has, as the base class wants them. **Leave `mVertical ? ... : ...` and the rest alone:** part 9 deletes the file.
  - `WED_RegisterDND`, `WED_DoDragSelection`, `WED_IsDragSelection`. The rule that private types of other windows are hidden in a drag (`GUI_DragData_Adapter`) stays.
- [ ] **Step 2: Run** both test programs and phases 1 to 3 on both systems, and build all targets. Expected: 0 new failures.
- [ ] **Step 3: Commit** `The old hierarchy's code is gone`.

---

### Task 10: MCP: keys for Qt widgets; phase 2; parity

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp` (`key`, its description, that of `mouse`), `docs/knowledge/wed-mcp.md`
- Test: `test/mcp/test_phase2.py`, `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
// XWin.h. As if typed into the panel that has the focus. key: GUI_KEY_* or a character; vk: GUI_VK_*; flags: gui_*Flag.
enum { xwin_key_no_panel, xwin_key_refused, xwin_key_unused, xwin_key_used };
int		KeyPanel(uint32_t key, int vk, int flags);
```

- [ ] **Step 1: Write the failing tests.** `keyPanel` in `WEDQtTest`: focus in the tree: Down moves the selection and gives `xwin_key_used`; F2, two letters, Return rename. Focus in the library's search field: letters arrive. Focus on the map: `xwin_key_no_panel`. Focus on the library's box: `xwin_key_refused`.
  In `test_library_panel`, after the block for the strip (Task 3), whose third button is the hierarchy's:
  - Fixed places go: find the strip with clicks at `x` = 3, 7, 11 ..., and use that instead of 9; the panel starts where the picture differs after a button was clicked, which replaces 40.
  - After `wed_RestorePanes`, a click on the hierarchy's button brings it to the front: the canvas keeps its width. Click down the middle of the left panel in steps of 9 until `dump_document`'s selection is the facade. Then `key` "f2", "q", and a click on the canvas: the name in the document has the "q". The same, ended by a click on the library's button.
  - After a click on the canvas, `key` "m" chooses the Marquee tool; after a click in the tree it doesn't.
  - Delete in the tree removes the facade, and `gui_Undo` brings it back. After a click on the library's button, `key` "delete" removes nothing.
- [ ] **Step 2: Run them.** Expected: FAIL.
- [ ] **Step 3: `KeyPanel`.** The target is the window's `focusWidget()`. No panel if it is null or the content; refused for a `QComboBox`, and while a popup or modal widget is open. Send `KeyPress` and, if the widget is still there, `KeyRelease` to it, with the text for characters. A short table from `GUI_VK_*` to `Qt::Key` for the names that the tool knows, plus "f2", which is new in `kKeys`. Used is `isAccepted()`. All in an `XWinQtKeep`.
- [ ] **Step 4: The tool `key`** asks `KeyPanel` first, and goes the old way for `xwin_key_no_panel`. Refused gives `not_possible`. Descriptions: "goes to the focused field or panel, else to the map". This changes what "m" does after a click in a panel: it is as with a real keyboard now.
  `MousePanel` stays: it refuses drags and the right button outside an OpenGL widget, so neither a drag in the tree nor its menu can hang the server. Say so in the tool's error text and in `wed-mcp.md`. For moves, use the commands `wed_MoveFirst` and so on. While you are there, let it refuse a `QToolButton` with a menu too, which slice-report.md asks for.
- [ ] **Step 5: Run** phases 1 to 3 on both systems. Expected: `0 failure(s)`.
- [ ] **Step 6: Parity:** `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Once with the default layout and once with all panels closed: start a copy of `W/run-plan7/wed-closed.sh` for `build_Release/WED`, with a new `closed.prefs`, as the version of the layout has changed. Expected: `0 difference(s)` in both. `map_rect` and `window_size` are for information only; the map is as wide as before this part.
- [ ] **Step 7: Commit** `MCP: key types into Qt panels`.

---

### Task 11: A real airport, checks by hand, documents

**Files:**
- Modify: `docs/knowledge/` `wed-ui-panes.md`, `gui-framework.md`, `wed-mcp.md`, `wed-entities.md`, `wed-core-services.md`, `wed-design-principles.md`, `index.md`, `log.md`; `docs/bug-punch-list.md`; `docs/superpowers/qt-widgets/decisions.md`, `slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 8 only)

- [ ] **Step 1: A real large airport.** Import KLAX or another large one from the Gateway (reading only, no credentials, nothing is submitted) into a scratch package, on the virtual display with `W/real-xp`. Its groups must be closed after the import, and stay so after saving and opening. Compare with `W/baseline-WED`: opening the document, a click, Select All in a group, a search, a drag of 100 objects. Write down object count and times.
- [ ] **Step 2: By hand,** with real mouse events and pictures that you look at. Dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11.
  - The tabs: both names can be read, a click changes them, the strip buttons too. Drag the hierarchy out of the tabs, to the right side, floating, and back; Restore Frames after each. Close and open the document with it floating, hidden, and in front. On X11 also after a drag of the panel.
  - The same changes to the same document in the old and new WED: rename, lock, hide, three drags, delete. The two saved files differ only in the stored window values.
  - A 1366 x 768 window with the default layout: how many rows does the tree show above the preview? Put a picture into the report.
  - Moderator mode (Preferences): a click in the tree zooms and switches the map's filter. A click on the map doesn't, nor does one into the empty area of the tree.
  - Text twice as large (system font): rows, icons, tabs and search field fit.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 3: AddressSanitizer,** if a build is at hand (slice-report.md says how): the tests of Tasks 1 to 7. If not, say so.
- [ ] **Step 4: Knowledge articles.** Search them for `GUI_FilterBar`, `GUI_Header`, `propPane_`, `mPropPane`, `WED_DoDragSelection`, `mSortedCache`, `hierarch`. Add to wed-ui-panes.md a section on the panel: the snapshot and why; truth and direction of the selection; that the press decides what is kept; `reset()` first and never `selectedRows()`; who calls `EndEdit`, and why not for each command; what `mClosed` means; who deletes what. In gui-framework.md: panels that start as a tab (made before `PanelsChanged`), the focus of a covered tab, Qt views that drag (`XWinQtLoop`, key tracker, `removeRows`), the taxi sign exception, the paragraph on `WED_Selection`. In wed-core-services.md `msg_DocWillClose`. In `index.md` the Source Map row for `WEDProperties` and the entries on property edits. `log.md`: one line per article.
- [ ] **Step 5: Punch list.** Go through the entries on tables. Those that part 9 ends stay (typed text without Enter in the property table, the shared double-click state, raw pointers in the cell trap, the strip button under a screen reader), with "hierarchy" taken out where it is no longer true.
- [ ] **Step 6: Decisions,** from the next free number, in the form Question, Options, Choice, Reason, Reverse: a tab behind the library until part 9 (Design 1); no row for the world (2); snapshot and reset (3); selection without rows (4); the tree scrolls to a pick on the map (5); lock and eye at the right, drawn, and one click toggles (6); Qt's edit triggers, signs only in the Selection tab, no name for all selected (7); Delete acts and letters jump, **with the danger as Design 8 describes it** (8); search only in rows (10); under an open folder's line (11); context menu (12); a covered tab gives the focus away (13); Redo drops a typed name (Task 5); `key` follows the focus (Task 10). In 24 and 28 one line that says which new entry changes them.
- [ ] **Step 7: Report.** Mark part 8 as done in `slice-report.md`, with results, times, all of "What users notice", and the danger from Design 8 in its own paragraph. Its points for part 8 are done, and in "custom pieces" the part with `hierarchySplitterStays` and one of two splitters. New for part 9: the hierarchy moves to the right, together with the properties as a panel, and `layout_version` goes up again; pictures and editor for signs in the tree. New for part 11: the manual's chapter on the hierarchy pane, search with points, and its pictures. Put the list below in.
- [ ] **Step 8: Commit** `Docs: part 8, the hierarchy panel`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts, as for the first slice. `treeDrops` works with fractions of a row, so other row heights should not matter.
2. Drag and drop with a real mouse: between rows, into a folder, scrolling at the edge, Escape, from one document's tree to another's. On a Mac also that nothing disappears after the drop.
3. Mac: Return starts a rename (Qt's default there), and Command+Delete and Delete. Option and Command with a click on a lock.
4. Mac: with a name being edited, click a strip button, the library's tab and a menu; and quit from the Dock, with a document that has no other changes. The name must not be lost.
5. Icons in a selected row, light and dark. Windows 11's style colours the row in its own way.
6. The right mouse button in the tree, on the Mac also Ctrl+click. That must not select and then also toggle.
7. A screen reader: names are read. Lock and eye have only a tool tip.
8. The tabs of library and hierarchy in each system's look, and the panel on a second screen with another scale: the icons stay sharp.
9. Logout on Windows with a typed name.

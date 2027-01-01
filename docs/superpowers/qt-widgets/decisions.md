# Decision log of the Qt widgets

One entry per open choice, in this form:

    ## <number>. <title> (<date>, Task <n>)
    - **Question:**
    - **Options:**
    - **Choice:**
    - **Reason:**
    - **Reverse:**

## 1. `headless.sh` tests X11 on KWin's Xwayland (2026-12-24, Task 1)

- **Question:** which X server do the local X11 runs use?
- **Options:** Xvfb with openbox, as `build_qt.yml` does; Xwayland inside the virtual KWin.
- **Choice:** Xwayland. CI keeps Xvfb.
- **Reason:** one script and one set of programs for both modes. The two setups can give different results, so name the setup
  when a test passes in only one of them.
- **Reverse:** the `x11` branches in `test/qt/headless.sh`.

## 2. No reference pictures of the dialogs that use the network (2026-12-24, Task 1)

**Replaced (2026-12-24, Task 2).** The maintainer allowed the network, so the pictures were taken, without an upload or import. See `baseline.md`.

- **Question:** how are the Gateway import, Gateway export and metadata update dialogs recorded?
- **Options:** open them against the real servers; leave them out.
- **Choice:** left out, and listed in `baseline.md`.
- **Reason:** an automatic run should not contact the public Gateway.
- **Reverse:** take the pictures by hand from a build of the baseline commit.

## 3. WED reads the names of the panels in a stored layout itself (2026-12-24, Task 2)

**Replaced (2026-12-25, Task 5d).** Qt's version number does it. See 26.

- **Question:** how does `SetPanelLayout` see that a layout is for other panels? `QMainWindow::restoreState` takes any layout: it
  leaves a missing panel where it is, keeps room for an unknown one, and returns true for both.
- **Options:** read the names from Qt's data; store a list of names beside Qt's layout; restore first and undo it if it is wrong.
- **Choice:** read the names (`LayoutFits` in `XWinPanels.qt.cpp`).
- **Reason:** the layout stays the plain `saveState(1)` of the plan, and a wrong one never touches the window. The format is private to
  Qt, but Qt is linked statically and has to read old layouts, and tests notice a change. The worst case is a forgotten layout.
- **Reverse:** put the names in front of the text in `GetPanelLayout`, and compare those.

## 4. Ctrl+Z in a text field never reaches the document, but Undo from the menu can (2026-12-24, Task 3)

- **Question:** what do Undo and Redo do when the focused text field has nothing to undo or redo? The plan's rule passes the commands
  on to the document. It also says that Ctrl+Z while the user types in the search field never changes the scenery.
- **Options:** key and menu both go to the document; both do nothing; the key stays in the field and the menu command goes on.
- **Choice:** the last one. `QLineEdit` keeps these keys by itself; `GUI_QtFocus` passes on the command.
- **Reason:** holding Ctrl+Z in the search field can't undo work in the scenery, and it is Qt's default. Picking Undo in the menu is
  deliberate, and the item then shows the name of the document's change. On the Mac the menu bar sees the key first, but Qt's source
  (`menuHasKeyEquivalent` in `qcocoansmenu.mm`) then asks the focused widget, and `QLineEdit` takes Undo even with nothing to undo. So it should be the same there;
  not tried yet.
- **Reverse:** to keep the menu command in the field too, return 1 for `gui_Undo` and `gui_Redo` in `GUI_QtFocus::CanHandleCommand`.

## 5. `GUI_QtFocus` passes the unused keys of all widgets in a panel (2026-12-24, Task 3)

**Replaced (2026-12-25, Task 5d).** Panels keep their keys. See 24.

- **Question:** who calls `XQt_PassKeyToWindow`?
- **Options:** each widget, in its `keyPressEvent`; a filter on the panel, where Qt brings every key that a child ignored.
- **Choice:** the filter. A widget can still call the function itself for a key that it would otherwise use, such as a letter in a list.
- **Reason:** standard widgets such as combo boxes need no subclass. The panel itself should be a plain container: if it takes the
  focus, it has to pass its keys itself.
- **Reverse:** remove the `KeyPress` part of `GUI_QtFocus::eventFilter`.

## 6. The triangle and the indent of a table come from the Qt style (2026-12-24, Task 4)

**Replaced (2026-12-25, Task 5c).** The tree is a `QTreeView`, which draws its own triangles. See 22.

- **Question:** how does `GUI_TableView` draw the triangle that opens a row, and how wide is one step of the indent?
- **Options:** `disclose.png`, 15 pixels wide, with 12 pixels per step, as in the old lists; the triangle and the step of the style's tree views.
- **Choice:** the style's. The triangle and one step have the same width, 20 pixels in most styles.
- **Reason:** native look, and it follows light and dark mode. A row without a triangle keeps no room for one, as before: a table can't
  know if any other row has one. So the text of a file starts below the text of its folder.
- **Reverse:** `IndentStep` and the `PE_IndicatorBranch` part of `CellDelegate::paint` in `GUI_TableView.qt.cpp`.

## 7. Scrolling in a table is what the style does (2026-12-24, Task 4)

**Replaced (2026-12-25, Task 5c).** See 22. The behaviour is the same: what the style does.

- **Question:** does `GUI_TableView` scroll by rows or by pixels?
- **Options:** pixels everywhere, as the old lists; the default of the style.
- **Choice:** the default: rows on Linux and Windows, pixels on the Mac.
- **Reason:** native behaviour.
- **Reverse:** `setVerticalScrollMode(ScrollPerPixel)` in the constructor of `GUI_TableView`.

## 8. What the mouse and the keys do in a table (2026-12-24, Task 4)

**Replaced (2026-12-25, Task 5c).** The tree does what Qt does. See 22.

- **Question:** which buttons select, where do arrow keys end, and how often does a click tell the provider about a range?
- **Options:** as the old table: any button selects, a key that the list can't use goes on to the map, `SelectRange` comes with every move of the
  mouse; or as Qt's tables.
- **Choice:** only the left button selects. Arrow and paging keys end in the table, also at its first or last row. `SelectRange` is sent once per
  click.
- **Reason:** as in other programs. An arrow key at the end of the list must not move objects on the map.
- **Reverse:** `Press` and `keyPressEvent` in `GUI_TableView.qt.cpp`.

## 9. A click on the box with the libraries doesn't give it the focus (2026-12-24, Task 5)

**Replaced (2026-12-25, Task 5c).** The box has Qt's default. See 23.

- **Question:** where do the keys go after the user has chosen a library with the mouse?
- **Options:** Qt's default: the box keeps the focus, and a letter chooses the next library that starts with it; the box takes the focus only with Tab.
- **Choice:** only with Tab. After a click on it, the panel's list or search field keeps the focus, or the map gets the keys.
- **Reason:** the single letters choose map tools. "v" after "All Libraries" should be the Vertex tool, as before, and not another library.
- **Reverse:** `setFocusPolicy` in `WED_LibraryPanel.qt.cpp`.

## 10. What gives way in a small window (2026-12-24, Task 5)

- **Question:** the panel, the preview (200 pixels), the map and the property panes don't fit into a window of 700 pixels, which old files can have.
- **Options:** let the map or the property panes shrink to nothing; a minimum for the area with the map; a smaller panel for small windows.
- **Choice:** that area is at least 500 x 200 pixels. Qt then makes the panel narrower. In it, the property panes get the width the
  user wants (see 11) as long as the map has 100 pixels. Then they shrink, but not below 200. If the screen has less than three quarters of the
  stored window's width, wide panes (more than 2/5 of the room there) get the same part of the room as they had of the stored window,
  or those 2/5 if that is more.
- **Reason:** the panel and the property panes stay usable, also with a layout from a larger window. At 700 pixels the map is only a strip
  beside its tool buttons, until the user closes the panel; the preview's fixed column costs that room. Other cost: a document window can't be narrower than about 650 pixels with
  the panel docked at a side and its strip (see 15). A panel that got narrower this way is stored as narrow, so the next document has it narrow too.
- **Reverse:** `MIN_CONTENT`, `PlaceSplitters` and `WidthOnScreen` in `WED_DocumentWindow.cpp`.
- **Changed by 35:** the preview's column is gone, and the minimum is 300 x 200.

## 11. The property panes keep their width when the panel moves, closes or floats (2026-12-24, Task 5)

- **Question:** which pane gets the room of a closed panel, and what is stored for the splitter?
- **Options:** all panes in proportion; the map.
- **Choice:** the map. `window/main_split2` stays a position in the whole window: its width without that of the property panes.
  WED remembers the width the user wants. Only loading, dragging the splitter and Restore Panes change it. What is shown is always worked out
  from it and the room there is, so it comes back when the window grows or the panel closes, and it is what a file gets, also when less is
  shown. For a resized window, the file gets a splitter at least 100 pixels from the left; the next opening limits the panes again.
  A drag while there is less room: narrower panes are wanted as narrow as they are shown then. Wider ones are wanted wider than before, in the
  same proportion. The splitter between hierarchy and properties keeps its part of the height.
- **Reason:** the panel is mostly closed to see more of the map, and older versions of WED show the same property panes with the stored value.
- **Reverse:** `PlaceSplitters`, `KeepMovedSplitters` and `msg_DocWillSave` in `WED_DocumentWindow.cpp`.

## 12. The chosen library stays by name (2026-12-24, Task 5)

- **Question:** the filter knows a package by its number, which changes when packages come or go. What happens to the choice then?
- **Options:** keep the number, as before, which can silently become another package; keep the name.
- **Choice:** the name. If it is gone, "Laminar Library".
- **Reason:** the box shows what the list has.
- **Reverse:** `ListPacks` in `WED_LibraryPanel.qt.cpp`.

## 13. The column with the icons is as wide as its icons need (2026-12-24, Task 5)

**Replaced (2026-12-25, Task 5c).** Qt sizes the column (`ResizeToContents`). It asks for at most 1000 rows. See 22.

- **Question:** the library list has icons for few of its rows. How wide is their column?
- **Options:** fixed, for three icons, which cut off most names in deep folders; as wide as the visible rows need, which changes while scrolling;
  as wide as the widest of all rows.
- **Choice:** the last one. The adapter counts the icons when it builds its list, and the panel sets the width after each reset of the model.
- **Reason:** names get all the room if there are no icons. Qt's `ResizeToContents` would ask for every row at each click and each new size of
  the panel: about 20 ms with 30,000 rows.
- **Reverse:** the `modelReset` connection in `WED_LibraryPanel.qt.cpp`.

## 14. What a file keeps for the two splitters that are gone (2026-12-24, Task 5)

**The splitters are all gone now, see 172.** What the file keeps for older versions is as here.

- **Question:** older versions still read `window/main_split` and `window/prev_split`. What if they no longer fit the values beside them?
- **Options:** always write them back; limit them only if they don't fit; compute new ones.
- **Choice:** limit them. `main_split` leaves 100 pixels before `main_split2`, `prev_split` 100 below the height, or what the file had if that was
  less. So a file that nobody changed keeps its values. If they contradicted each other already (no room at all), they are limited too.
  WED itself no longer looks at them when it places its panes.
- **Reason:** an older version would open such a file with a map or a list of no size.
- **Reverse:** `OldSplit` in `WED_DocumentWindow.cpp`.

## 15. The strip that shows and hides panels consists of Qt toolbars (2026-12-25, Task 5b)

- **Question:** what are the strips at the left and right edge made of?
- **Options:** a tab bar with vertical tabs, which always has exactly one tab in front, while any number of panels can be open; an own widget
  in the margins of the window, which Qt also takes from the menu bar; two fixed toolbars with turned buttons.
- **Choice:** the toolbars. Only the text and frame of a button are turned, the style draws them.
- **Reason:** Qt puts toolbars outside the panels, from the menu bar to the bottom. They are part of `saveState`, but older layouts
  without them are still valid, and WED sets up the strips again after each layout. The strip takes 32 pixels of the map's width on Linux.
- **Reverse:** `XWinPanelStrip.qt.cpp`.

## 16. A panel at the top or bottom keeps its button at the side (2026-12-25, Task 5b)

- **Question:** the user can also dock a panel above or below the map. Where is its button then?
- **Options:** a third strip at the bottom; allow only the sides; the side where the panel was docked last.
- **Choice:** the last one, as for closed and floating panels.
- **Reason:** no more room lost, and no place is taken away from the user.
- **Reverse:** `PlaceButton` in `XWinPanelStrip.qt.cpp`, or `setAllowedAreas` in `XWin::AddPanel`.

## 17. A floating panel may keep the focus when the strip shows it (2026-12-25, Task 5b)

- **Question:** the system gives the focus to a window that appears, so also to a floating panel. Does it keep it?
- **Options:** yes, as the system does it; the document's window takes it back.
- **Choice:** as the system does it (ruling of the maintainer, 2026-12-25; first it was taken back, within half a second after the click).
- **Reason:** the UI layers should be plain Qt, without own logic for windows and focus. The keys then go to the panel until the user clicks
  in the map. For a docked panel a click on the strip leaves them in the map. Qt's `WA_ShowWithoutActivating` made no difference with KWin.
- **Reverse:** `nextCheckState` in `XWinPanelStrip.qt.cpp`.

## 18. A right-click on the strip does nothing (2026-12-25, Task 5b)

- **Question:** Qt shows a menu with all panels for a right-click on a toolbar. Also on the strip?
- **Options:** yes, without the strips themselves; no menu.
- **Choice:** no menu. The title of a panel and the menu bar still have it, without the strips.
- **Reason:** the menu offers the same as the buttons, but would not end an open edit in WED's own panes first. The menu on the menu bar has
  that gap too: it doesn't call `PanelButton`.
- **Reverse:** `setContextMenuPolicy` in `XWinQtImpl::AddPanelButton`.

## 19. A click on the strip is ignored while WED is busy (2026-12-25, Task 5b)

- **Question:** what does the strip do during a mouse drag in the map, or while a dialog of WED waits for an answer?
- **Options:** act at once; act later; ignore the click.
- **Choice:** ignore it. The button keeps showing what the panel does.
- **Reason:** a panel that changes the size of the panes in the middle of their own work is a risk, and a late reaction would surprise.
- **Reverse:** the first check in `nextCheckState` in `XWinPanelStrip.qt.cpp`.

## 20. The button of a panel behind another tab is checked (2026-12-25, Task 5b)

- **Question:** two panels can share a place, as tabs. What does the button of the one behind show and do?
- **Options:** unchecked, and a click brings it to the front; checked, and a click closes it.
- **Choice:** checked, as Qt's own action for a panel (`QDockWidget::toggleViewAction`) does it.
- **Reason:** plain Qt, no own state. It doesn't matter while a window has only one panel.
- **Reverse:** `nextCheckState` in `XWinPanelStrip.qt.cpp`.
- **Changed by 36:** the button is still checked, but a click brings the panel to the front first.

## 21. A document's window appears only once it has its size (2026-12-25, Task 5c)

- **Question:** the window was shown first, maximized, and then got the size and the panels of its file. On X11 a slow window manager answered with
  its older size of 1024 in between, and Qt made a panel of 900 pixels 486 wide, for good. How does the panel keep its width?
- **Options:** restore the layout again after each new size; let Qt do it, which it only does for a maximized window; show the window last.
- **Choice:** show it last, and maximized only without a stored size.
- **Reason:** there is nothing in between any more. The window also no longer appears with another size first, and on Wayland it no longer hides again.
  Tested with a window manager that only works in short slices: the fault came in 4 of 18 runs before and in none of 28 after.
- **Consequence:** KWin on X11 maximizes a window that fills the whole screen when it appears. A file from a larger screen opens like that now. Its stored
  size stays.
- **Reverse:** `Show()` and `HasStoredSize` in the constructor of `WED_DocumentWindow`.
- **Changed by 159:** also maximized if the file says so.

## 22. The library is a `QTreeView` on a `QStandardItemModel` (2026-12-25, Task 5c)

- **Question:** which model and which filter does the tree get, and what is left of the list's own rules for mouse and keys?
- **Options:** all items in a `QStandardItemModel` with a recursive `QSortFilterProxyModel` for the search; an own `QAbstractItemModel`; a
  `QStandardItemModel` that is filled again for each search, and lists a folder when it is opened.
- **Choice:** the last one. Mouse, keys, triangles, indents, tips and scrolling are Qt's, without a delegate or an own key handler.
- **Reason:** least code. The item classes know parents and children, and the library manager already gives a folder's content. All items for the
  proxy (9072 in the Laminar library) would cost about as much as the search "." below each time a document opens. Measured
  with the real library, main thread, medians, old list -> tree: open a document 139 -> 134 ms, open a folder 3 to 6 -> 2 to 4 ms, type the letters
  of "hangar" 17 to 21 -> 16 to 21 ms. Slower are a search that finds everything ("."), 20 -> 26 ms, and deleting it, 1.6 -> 6 ms.
- **What users notice:** letters search the list instead of choosing a map tool while the list has the focus. A double click opens a folder.
  Left goes to the parent, Right to the first child. Each press of `*` opens one more level below
  the selected folder, as Qt doesn't list folders for it. Alt with an arrow does what the arrow does, as before. An item that is
  selected in the preview is shown: its folders open. After a search the selected item stays in view. A search or another library that hides
  the selected item leaves the map and the preview as they are, and it is marked again when it is back.
- **Triangles:** a folder that hasn't been opened yet has one even if it is empty, such as "Local", until it is opened once.
- **Delete and Backspace** went from the list to the scenery at first. Since Task 5d they do nothing there. See 24.
- **"Local":** the plan says that it is missing for "Newly Released Items". It never was: it is only missing if a search finds nothing in it.
- **Reverse:** the commit.

## 23. Focus and size of the library panel are Qt's defaults (2026-12-25, Task 5c)

- **Question:** what is left of the panel's own rules, such as no focus for the box with the libraries (9) and a fixed width when it moves?
- **Options:** keep them; Qt's defaults.
- **Choice:** the defaults. The box keeps the focus after a click on it, so a letter then chooses another library. `PanelBox`, which gave the
  width after a move to another side, is gone.
- **Reason:** the letters no longer go to the map from the list either. Still own: a click on the title or the margin gives the focus to the
  list, as it has to end an open edit in WED's own panes. (`PackBox::showPopup`, for an event loop of the popup on the Mac, is gone since 2026-12-28:
  Qt 6.12.1 runs none there.)
- **Reverse:** `setFocusPolicy` and a `sizeHint` in `WED_LibraryPanel.qt.cpp`.

## 24. Panels keep their keys (2026-12-25, Task 5d)

- **Question:** what happens to a key that no widget in a panel uses?
- **Options:** it goes to the OpenGL area, as before (5); nothing, as in any Qt program.
- **Choice:** nothing. `XQt_PassKeyToWindow` and the event filter of `GUI_QtFocus` are gone.
- **Reason:** letters search the library, so Backspace or Delete there is meant for the search, and it deleted the selected scenery. And it is less code.
- **Shortcuts** of the menus still work, also in a floating panel: Qt finds them by window, and the Mac's menu bar by itself. So Ctrl+Z in the list still
  undoes in the scenery. No menu item has a shortcut without Ctrl or Alt ("Clear" has none at all), and `EveryShortcut` in
  `WEDQtTest.cpp` fails if one gets it, as it would work from a panel too.
- **What users notice:** with the focus in the library, Delete and Backspace no longer delete scenery or the last point of an unfinished shape, and
  Esc and Return no longer cancel or finish one. After a click on the map they do. Shift, Ctrl and Alt still count for the mouse over the map: tools ask for them, wherever the focus is.
- **Reverse:** the commit.
- **Changed by 91 and 109:** the hierarchy is such a panel too. Letters jump to a name there instead of choosing a tool, and Delete does delete, what the tree marks.

## 25. "Restore Panes" restores Qt's first `saveState()` (2026-12-25, Task 5d)

- **Question:** how do the panels get back to where they were first?
- **Options:** place each one by hand, with its side and width; keep the first `saveState()` of the window and restore that.
- **Choice:** the second one, taken again after each `AddPanel`.
- **Reason:** less code, and it goes the same way as a stored layout. Qt keeps the width of a panel in pixels and gives the rest to the content, so it
  is the same in a window that has another size by then.
- **Reverse:** the commit.
- **Changed by 38:** it is restored twice, and the command is called "Restore Frames".

## 26. Qt decides if a stored layout is valid (2026-12-25, Task 5d)

- **Question:** `LayoutFits` read Qt's private format for the names of the panels (3). What is left of it?
- **Options:** keep it; leave everything to `restoreState`; leave it to Qt and check afterwards that each panel and strip has a place.
- **Choice:** the last one. `kLayoutVersion` stays 1, so stored layouts stay valid. Raise it when WED gets other panels.
- **Reason:** Qt compares the version, and reads all data once for a test before it changes anything. A panel that isn't in the layout stays where it is, but
  gets the width that Qt likes, so raise the version whenever a panel is added. An unknown name takes no room. Only one thing is missing: data that is cut off exactly between two of Qt's parts is valid for Qt, and then the panels or the
  strips have no place at all. In that case WED restores the first layout (25). `LayoutFits` missed that for the strips.
- **Consequence:** a layout of other panels with the same version is no longer refused. No released or older build can have stored one.
- **Not solved, as before:** a damaged number of toolbars makes Qt count for a long time.
- **Reverse:** the commit.
- **Changed by 35:** the version is 2 since the preview is a panel, and its name is `XWinQtImpl::layout_version`.

## 27. The MCP server's picture of the whole window is `QWidget::grab()` (2026-12-25, Task 6)

- **Question:** how does the OpenGL area get into the picture?
- **Options:** `grab()` of the main window; the panels from Qt and the OpenGL area from WED's own capture, put together by us; a picture of the screen.
- **Choice:** `grab()`, scaled to window points.
- **Reason:** Qt draws the OpenGL area anew for it, through the same `GLDraw`. On X11 and Wayland that part is the same as WED's own capture, pixel for pixel (`test_phase2.py`
  compares them); on scaled screens only the rounding differs. A picture of the screen isn't possible on Wayland.
- **Reverse:** `XWin::GrabWindow` in `XWinPanels.qt.cpp`.

## 28. Outside the OpenGL area the MCP server can only left-click (2026-12-25, Task 6)

- **Question:** the plan has `SynthWidgetMouse` with press, drag, release and move, sent to `childAt()`. What of that do the panels get?
- **Options:** all of it; only whole clicks. Send them to the widget; to the window's `QWindow`.
- **Choice:** whole clicks, to the `QWindow`: `XWin::ClickPanel`. A click that would open a popup is refused before it is sent.
- **Reason:** Qt gives the focus only for events that it gets this way, and then does the rest itself: `childAt()`, the button that is down, enter and leave.
  A drag can start a drag and drop (a panel's title on Wayland, selected text in the search field), a right click opens a menu, and the box opens its list
  inside the press on the Mac. In each of these an event loop would run inside the server's call.
- **Consequence:** splitters, scroll bars and floating panels can't be dragged, and `key` still goes to WED's own panes only.
- **Reverse:** `ClickPanel` in `XWinPanels.qt.cpp`, and the part for `space` in `mouse` in `WED_MCPToolsMap.cpp`.
- **Changed by 37:** in the picture of the library preview drags and right clicks work too, and `ClickPanel` is `XWin::MousePanel`.
- **Changed by 123:** `key` goes to the panels too.

## 29. The window of the parity test is 1750 wide for everybody (2026-12-25, Task 6)

- **Question:** with the library panel open, the map of the 1400 wide window is so narrow that the zoom differs too much from builds without it. How does the test get a wider one?
- **Options:** an option of `test_parity.py`, with the old size as default; the stored size in `test/mcp/parity_package`.
- **Choice:** the stored size, and with it `main_split2`, so that the property panes stay 350 wide.
- **Reason:** the committed baselines stay usable: a new run has 0 differences to those of Linux and Windows, with the panel open and closed. To the Mac's it has the 4 that the Linux baseline has too.
- **Reverse:** `window/width` and `window/main_split2` in `parity_package/earth.wed.xml`.

## 30. The text over an empty preview hides the picture from Qt too (2026-12-25, part 7, Task 3)

- **Question:** the plan counts the preview's paint events for each selection, also when nothing is selected any more. Then none comes, as the label
  "Select an item in the library" covers the whole picture, and Qt doesn't paint what an opaque widget covers. What should the test look at?
- **Options:** a label that isn't opaque, so that the picture is drawn under it; the label itself.
- **Choice:** without a selection, `previewIsDrawnForEachSelection` checks that the label is visible and as large as the picture.
- **Reason:** that is what the user sees. The next selection hides the label, and the picture is drawn anew then.
- **Reverse:** the last lines of `pick` in the test.

The plan of part 7 wanted its decisions from number 30 on. That number was taken by then, so they begin here.

## 31. No host for old panes (2026-12-25, part 7)

**Part 9 needed no host either:** the texture editor is a page of the properties panel, see 325.

- **Question:** the preview was a `GUI_Pane`, which only lives in a `GUI_Window`. How does it get into a panel?
- **Options:** a widget that does for one root pane what `GUI_Window` does (frames, bounds, mouse, modifiers, tips, no commands during a drag); a drawing class without a window
  system, and a small Qt widget round it.
- **Choice:** the second one: `WED_LibraryPreview` and `WED_LibraryPreviewWidget`. The code that draws stays as it was.
- **Reason:** after parts 8 to 10 the only old pane that is left is the "Texture" tab (`src/WEDTCE`). It has tools, keys and an undo operation that is open during a drag, and
  the preview has none of these. If that tab needs a host, part 9 should design it for that.
- **Reverse:** the commits of part 7.

## 32. Commands may run during a drag in the preview (2026-12-25, part 7)

- **Question:** the OpenGL area holds menu commands back while a mouse button is down. Does the preview?
- **Options:** the same there (`BeginDefer`, `XWin::IsBusy`); let them run.
- **Choice:** let them run.
- **Reason:** between press and release the preview keeps only angles and sizes: no undo operation, and no pointers into the document. Even a command that closes the document is safe
  (`previewCloseInDrag`).
- **Reverse:** the mouse functions of `Canvas` in `WED_LibraryPreviewWidget.qt.cpp`.

## 33. Smooth edges come from Qt (2026-12-25, part 7)

- **Question:** the preview had a multisampled framebuffer of its own. Keep it?
- **Options:** keep it; `QSurfaceFormat::setSamples(4)` for its widget.
- **Choice:** the second one.
- **Reason:** much less code, and no mistake with the scissor box or the id of the window's framebuffer. The exception for Retina screens goes too, so edges are smooth there now;
  whether that is fast enough on an old Mac is not checked. A system that can't do it gets a plain picture, by Qt's source.
- **Reverse:** the constructor of `Canvas` in `WED_LibraryPreviewWidget.qt.cpp` to switch it off.

## 34. The text and the button of the preview are Qt's, the picture stays dark (2026-12-25, part 7)

- **Question:** WED drew the information and the button for the variant into the picture. And now?
- **Options:** labels on top of the picture; a label below it. A picture in the colours of the system, or dark.
- **Choice:** a `QLabel` below the picture that wraps, a `QPushButton` at the picture's top right, and a second label over the picture while nothing is selected. The picture keeps its dark
  background.
- **Reason:** this way all of a small picture can be seen, and each part of a `.pol` can be clicked. White lines and light objects need the dark background, like the map.
- **Reverse:** the constructor of `WED_LibraryPreviewWidget`.

## 35. `AddPanel` takes a height, and stored layouts start new once (2026-12-25, part 7)

- **Question:** a panel below another one got 20 pixels, as an OpenGL widget has no size hint. What gives it its height, and what about stored layouts, which don't know it?
- **Options:** a size hint; a height for `AddPanel`. Repair old layouts; raise the version.
- **Choice:** a height, 300 for the preview, and version 2. The content's minimum goes down to 300 x 200, as the column of 200 is gone.
- **Reason:** with a size hint Qt gave only 220 of the 300. The height counts for the size that the window has then, and Qt shares it out in proportion later. Repairing would need Qt's
  private format (see 26).
- **Consequence:** every user's panel layout is forgotten once.
- **Reverse:** the height given to `AddPanel` in `WED_LibraryPanel.qt.cpp`, `layout_version` in `XWin.qt.h`.

## 36. The button of a panel behind another tab brings it to the front (2026-12-25, part 7)

- **Question:** with a second panel, tabs are possible. A click on the button of the hidden one closed it, so nothing seemed to happen (20).
- **Options:** leave it; bring the panel to the front, and hide it with the next click.
- **Choice:** the second one, for docked panels.
- **Reason:** that is what the user wants to see. A floating panel always goes: whether it can be seen isn't known on Windows and the Mac.
- **Reverse:** the line with `visibleRegion` in `XWinPanelStrip.qt.cpp`.

## 37. The MCP server can drag and right-click in the preview (2026-12-25, part 7)

- **Question:** outside the OpenGL area only left clicks were allowed (28), and the preview is used by dragging. What is safe?
- **Options:** nothing more; drags everywhere; both only in an OpenGL widget of a panel.
- **Choice:** the last one.
- **Reason:** no drag and drop and no menu, so no event loop, can start there.
- **Reverse:** the conditions in `XWin::MousePanel`.

## 38. "Restore Frames" restores Qt's layout twice (2026-12-25, part 7, Task 5)

- **Question:** the preview got a wrong height (420 instead of 290 pixels) if it had been closed and the window had another size since. Why, and what helps?
- **Options:** set the height by hand afterwards; show all panels before restoring; restore twice.
- **Choice:** restore twice. Qt gives a closed panel its place anew in the first pass, and in the second one none is closed any more.
- **Reason:** one line, and no knowledge of sizes. An older note says that this can leave wrong widths. So it was tried with random changes to two panels before each restore, 70 per run: in two runs on
  Wayland and one on X11 all widths were right, and one height in each run on Wayland was wrong, just after a resize. With a single restore 9 of 70 were wrong.
- **Reverse:** `RestoreFirstLayout` in `XWinPanels.qt.cpp`. Since the final review a damaged layout uses it too. 3000 damaged ones per system gave no wrong size, with one restore or two.

## 39. Each OpenGL widget draws two more frames after it is shown, on all systems (2026-12-25, part 7, Task 5)

- **Question:** on X11 the preview was black after a drag out of the window or into tabs, until something drew again.
- **Options:** two frames only on X11, or only after Qt's internal event for a new window; the same everywhere.
- **Choice:** everywhere, after each show. Wayland already had one more frame for another reason.
- **Reason:** what loses the picture is Qt's own code for all systems, and nobody has tried Windows or a Mac yet. Two frames cost nothing that can be seen.
- **Reverse:** the last lines of `XWinQtCanvas::event`.

## 40. "VAR" and the mark for regions have the color of the text (2026-12-25, part 7, final review)

- **Question:** these two pictures are light grey and could hardly be seen in light mode. What color do they get, also in a selected row?
- **Options:** "VAR" as real text; the pictures in the color of the text, with a second one for selected rows or without.
- **Choice:** the color of the unselected text (`QPalette::Text`), without a second picture.
- **Reason:** real text needs more of the narrow panel in every row, and wouldn't help the mark for regions. In a selected row Qt tints the picture a little, and it reads well on
  Linux in light and dark. `HighlightedText` would match the names there, but by Qt's source not in the style of Windows 11, which writes them in `Text`.
- **Reverse:** `LibraryModel::data` in `WED_LibraryPanel.qt.cpp`.

## 41. About and Preferences don't open without a window to belong to (2026-12-25, part 5, Task 1)

- **Question:** what if no window of WED is visible? The dialog would have no parent, and nothing would delete it before `XQt_Shutdown()`.
- **Options:** open it without a parent and delete it at the end; don't open it.
- **Choice:** don't open it.
- **Reason:** no way to get there is known, as the start window or a document is always visible. One line keeps the rule that all dialogs go with their window.
- **Reverse:** `if (!parent) return;` in `WED_ShowDialog`.

## 42. Menu commands are refused under a dialog on the Mac only (2026-12-25, part 5, Task 1)

- **Question:** the plan refuses them on all systems while a `QDialog` is active, as a click on a menu bar would activate its window first. On Wayland it doesn't: the menu asks for its
  items before that, so with About open the first menu was all grey. What now?
- **Options:** refuse only on the Mac; activate the window before the menu opens; allow commands while a menu is open.
- **Choice:** only on the Mac.
- **Reason:** elsewhere the menu bar is in the document's window, so a click there means the document. And Qt gives a shortcut only to the active window, so none gets through from the dialog
  (`noCommandsUnderDialog`).
- **Reverse:** `#if APL` in `GUI_Application::MenuQuery`.

## 43. Closing Preferences doesn't draw the maps anew (2026-12-25, part 5, Task 2)

- **Question:** the plan draws all maps again when the dialog closes, so that they use the new address of the custom tiles. But a map copies the address only when
  "Custom" is chosen in the menu, or when its document is opened (`WED_SlippyMap::SetMode`). Drawing it again changes nothing. What now?
- **Options:** draw it all the same; give open maps the new address when the dialog closes; nothing.
- **Choice:** nothing, so a map takes the new address when "Custom" is chosen again, as before.
- **Reason:** each setting should take effect as it did, and the first option has no effect.
- **Reverse:** in `WED_SettingsDialog.qt.cpp`, connect `QDialog::finished` to something that calls `SetMode` for the maps in custom mode.

## 44. Preferences can be made larger (2026-12-25, part 5, Task 2)

- **Question:** About has a fixed size. Preferences too, as the old window had?
- **Options:** fixed; Qt's default, which can be resized.
- **Choice:** Qt's default.
- **Reason:** the field for the tile URL grows with it, so a long address can be read.
- **Reverse:** `setSizeConstraint(QLayout::SetFixedSize)` on the layout in `WED_SettingsDialog.qt.cpp`, as in About.

## 45. `UpdateNow` brings all layouts of its window up to date (2026-12-25, part 5, Task 3; corrected in Task 4)

- **Question:** in a window made of Qt widgets (`XWin::SetWidget`), a text that was just set must be drawn whole by `UpdateNow`. The plan calls `activate()` once on the layout of the widget for
  that. But if the label is further down, on a page of a `QStackedWidget` say, only the innermost layout knows that it is out of date, and the outer one does nothing: the text was cut
  off (116 of 251 pixels).
- **Options:** deliver Qt's own `LayoutRequest` events, once or several times; call `activate()` for all layouts in the window until none has anything to do.
- **Choice:** the second one. Task 3 delivered the events once, for the reason that Qt keeps the order from the inside to the outside. It does, but a layout tells the one around it only when
  it is done itself, and that new event waits for the next call. A label in a box in the middle of a page was still cut off (8 of 50 pixels).
- **Reason:** `activate()` tells whether there was something to do, so it's known when all is done. And the events were those of all windows.
- **Reverse:** the loop with `activate` in `XWin::UpdateNow`.

## 46. `Resize` of such a window reports what the widget really got (2026-12-25, part 5, Task 3)

- **Question:** Qt widgets have a smallest size. After `Resize` to less than that, `GetClientSize` and `Resized` told the size that was asked for, and Qt never corrected it. What should they say?
- **Options:** leave it; the real size, as with panels.
- **Choice:** the real size. The other windows stay as they are.
- **Reason:** the size may be stored.
- **Reverse:** `has_widget` in `XWin::Resize`.

## 47. A package can't get a name that begins with a dot (2026-12-25, part 5, Task 4)

- **Question:** the plan refuses `/`, `\` and names that exist. `.old` is possible, but WED skips such folders, so the package would be gone from the list right after the rename.
- **Options:** allow it; refuse it with an alert.
- **Choice:** refuse it.
- **Reason:** nothing is lost on the disk, but the user would think so, and couldn't rename it back in WED.
- **Reverse:** the check in `WED_StartWindow::RenamePackage`.

## 48. The list of packages keeps the names as bytes, too (2026-12-25, part 5, Task 4)

- **Question:** on Linux the name of a folder needn't be UTF-8, for example from an old zip with umlauts. Qt's text of it is then another name. Opening that would have made an empty
  document for a folder that doesn't exist. What does the list use?
- **Options:** the text; the place in the package manager's list; the bytes, beside the text.
- **Choice:** the bytes, in a role of their own.
- **Reason:** such packages open as before, and can be renamed to a proper name. The place in the list changes with each scan.
- **Reverse:** `role_Package` in `WED_StartWindow.qt.cpp`.

## 49. A command of the start window first applies the name that is being typed (2026-12-25, part 5, Task 4)

- **Question:** Ctrl+O while a name is typed renamed the folder in the middle of opening it, and the document couldn't be saved. What comes first?
- **Options:** drop the typed name; open first and refuse the name; apply the name, then do the command.
- **Choice:** the last one, for all commands of the window and for Quit. If the name is refused, an alert says why and the command isn't done.
- **Reason:** no typed name is lost without a word, and the command works on what the user sees.
- **Reverse:** `WED_StartWindow::EndEdit`.

## 50. The start window stays an `XWin` (2026-12-25, part 5)

- **Question:** the start window gets only Qt widgets. What kind of window is it?
- **Options:** a `QMainWindow` of its own; an `XWin` whose content is a widget (`XWin::SetWidget`).
- **Choice:** the second one.
- **Reason:** closing, quitting while something is busy, activation, the parent of a dialog and the menu bar work already. The MCP server and the tests keep their calls.
- **Reverse:** `WED_StartWindow` and `XWin::SetWidget`.

## 51. About and Preferences don't block WED, and belong to a window (2026-12-25, part 5)

- **Question:** modal or not, and who owns them?
- **Options:** `exec()`; `show()` without a parent; `show()` with the window in front as the parent.
- **Choice:** the last one. Opened from another window, the dialog is made anew there.
- **Reason:** no event loop inside a command, the map stays usable, and the dialog is gone before Qt ends. Nothing is lost, as all settings apply at once.
- **Consequence:** the dialog closes with the window from which it was opened.
- **Reverse:** `WED_ShowDialog` in `WED_DialogUtils.qt.cpp`.

## 52. A setting draws all of WED's own areas again (2026-12-25, part 5)

- **Question:** units, coordinates and font size showed in the map and tables only with the next move of the mouse. And when does the tile URL count?
- **Options:** as before; draw again after each change. Take the URL with each letter, or when the field is left.
- **Choice:** draw every OpenGL widget again. The URL is taken with each letter, as before; see 43 for when a map uses it.
- **Reason:** it costs one frame. Qt doesn't report a field that is left with Esc, so the last letters would be lost.
- **Not included:** the text below the library preview, which is set for each selection, and sizes that a window takes from the font when it is made.
- **Reverse:** `RedrawAll` in `WED_SettingsDialog.qt.cpp`.

## 53. The font size is called "Font size of map and previews" (2026-12-25, part 5)

- **Question:** Qt's widgets take the text size of the system. What does WED's own setting mean now?
- **Options:** use it for the widgets too; leave it to WED's own drawing and say so.
- **Choice:** the second one.
- **Reason:** the system's size is what users set for all programs. The setting covers less with each part. The label was "Font size of map and tables" until the last tables became Qt's.
- **Reverse:** the label in `WED_SettingsDialog.qt.cpp`; `QApplication::setFont` for the other way.

## 54. The list of packages behaves as Qt's lists do (2026-12-25, part 5)

- **Question:** how does one open and rename a package, what is the order, and which names are possible?
- **Options:** the old rules (a second click edits the name, own keys); Qt's.
- **Choice:** Qt's. `activated` opens: double-click or Return, one click where the desktop is set to that, Cmd+O on a Mac. F2 or a slow second click renames, on a Mac also Return.
  The order stays that of the package manager, and headers don't sort. An open package can't be renamed. Refused with an alert: `/`, `\`, and names that exist, without regard to case; more
  in 47, 49 and 56.
- **Reason:** the maintainer wants Qt's defaults instead of own rules. Names are refused because Linux and the Mac replace an empty folder without a word when another one is renamed to it.
- **Reverse:** `setEditTriggers`, `PackageModel` and `RenamePackage` in `WED_StartWindow.qt.cpp`.

## 55. The X-Plane folder can only change when all packages are closed (2026-12-25, part 5; decided by the maintainer)

- **Question:** open documents went on saving to the old X-Plane, while library, textures and export used the new one.
- **Options:** close the documents first; make them follow; refuse.
- **Choice:** refuse. The menu item and the buttons are grey, and a tip or the text above the button says why.
- **Reason:** no mixed state, and little code.
- **Reverse:** `CanHandleCommand`, `HandleCommand` and `ShowPage` in `WED_StartWindow.qt.cpp`.

## 56. A package can't get a name that ends with a space or a dot (2026-12-25, part 5, Task 5)

- **Question:** Windows drops both from the name of a folder. "Foo" renamed to "Foo " seemed to work there, and Open looked in a folder that doesn't exist.
- **Options:** cut them off; refuse them on Windows; refuse them everywhere.
- **Choice:** refuse them everywhere, with an alert.
- **Reason:** packages are shared between systems, and a zip with such a folder can't be unpacked properly on Windows. Packages that already have such a name still open.
- **Reverse:** the check in `WED_StartWindow::RenamePackage`.

## 57. Taken back: the text of About is a small class of its own (2026-12-25, part 5, Task 5)

- **Taken back on 2026-12-31:** it is a plain `QLabel`. If the desktop changes between light and dark while About is open, its links keep their color until it is opened again. By Qt's source Cmd+C does nothing there on a Mac; the menu of the right button copies.
- **Question:** after a change between light and dark, the links in About kept the color of before. And by Qt's source Cmd+C does nothing there on a Mac, as a `QLabel` doesn't tell the menu bar that
  it can copy.
- **Options:** leave both; a `QTextBrowser`; a `QLabel` that sets its text again and accepts the key.
- **Choice:** the last one.
- **Reason:** a `QTextBrowser` has a frame, scroll bars and no size that fits its text.
- **Reverse:** `AboutText` in `WED_AboutDialog.qt.cpp`.

## 58. Cancel at "Open backup": no alert, and the document stays as it was (2026-12-25, part 5, fixes)

- **Question:** Cancel ended WED, with the unsaved work of all documents. What should it do, while opening and in Revert?
- **Options:** an alert as for other errors, or none; in Revert keep the old content, or leave an empty document.
- **Choice:** no alert, as the user has just answered a question about it. Revert keeps the content, the undo steps and the settings, and the document counts as changed, so closing asks.
  When the file can't be read at all, an alert says why, and that the document stays as it was. The same when the file is gone, which crashed WED too.
- **Reason:** what is in memory may be the only good copy.
- **"Open backup":** the document then counts as changed too, while opening and in Revert, as the damaged file is still on the disk. So Save is enabled and closing asks (part 6, Task 0a; it counted as saved before).
- **Cost:** the backup is read twice, once to see if it is good and once after the question.
- **Reverse:** `WED_Document::ReadXML` and `wed_cancelled_exception`.

## 59. Group takes a selected object along with its selected group (2026-12-25, part 6, Task 0a)

- **Question:** Edit > Group with a group and an object in it both selected hung WED or took the object out of its group, depending on which of the two was made first. What should it do?
- **Options:** switch the command off for such a selection, as dragging in the hierarchy does; move only the objects that aren't in another selected one, as Duplicate does.
- **Choice:** the second.
- **Reason:** dragging refuses because it would take the selection apart. That doesn't happen here: the new group gets the selected group with everything in it.
- **Also:** if the first selected object is further down than the new group, the new one takes the place of the branch that has it. It used that object's position in its own group before, which could be past the end.
- **An airport with its own runway** can be grouped too, as only the airport moves.
- **Reverse:** `WED_DoGroup` in `WED_GroupCommands.cpp`; to refuse, `WED_IsSelectionNested` in `WED_CanGroup`.

## 60. A save that fails puts the files back, with the older backup too (2026-12-25, part 6, Task 0a)

Changed 2026-12-29: decisions 206 and 207. Files that WED couldn't read, and files repaired by hand, are still handled as here.

- **Question:** after a failed save, which files should be on the disk?
- **Options:** move only the new backup back to `earth.wed.xml`; also keep the older backup until the save has worked; write to a temp file and swap.
- **Choice:** the second. The older backup is `earth.wed.bak.bak.xml` meanwhile, as in the code that was switched off here.
- **Reason:** after "Open backup" the older backup is the only good file, and the first option destroys it. A temp file would be better if the computer dies, but saving into a read-only folder with a writable `earth.wed.xml`, which works today, would end.
- **Cost:** while saving there are three files, so a nearly full disk refuses a save that worked before. Nothing is lost then.
- **After "Open backup"** the backup stays in its place, so `earth.wed.bak.xml` is the last good file at any time. The file that WED couldn't read is kept as `earth.wed.damaged.xml`, or `.damaged2` and so on, and WED never deletes it: it can be the newest work, saved by a newer WED or without permission to read. If it can't be moved, nothing is saved. Only a file that a failed save of WED has cut off is deleted.
- **A file repaired by hand** while WED is open is seen by its size and time. Without a backup beside it, it becomes the backup as usual. With one it's kept as a damaged file (changed 2026-12-26, see 65).
- **Closing:** "Save" that fails leaves the document open and stops a quit. "Discard" is the way out.
- **Reverse:** `WED_Document::Save` and `TryClose`.

## 61. A missing earth.wed.xml with a backup beside it isn't a new package (2026-12-25, part 6, Task 0a)

- **Question:** such a package opened empty, and the second save of that lost the backup. It is also what remains if WED dies between two renames.
- **Choice:** while opening WED asks "Open backup", "Start empty" or "Cancel". If the backup is damaged too, "Start empty" or "Cancel". In Revert "Start empty" makes no sense, so there it's "Open backup" or "Cancel", and an alert with a damaged backup.
- **Start empty** is the way of a new package: exported files are offered for import after it. The first save leaves the backup, the later ones replace it, and the question says so.
- **If `earth.wed.xml` is there but can't be read,** the backup is offered; without a good one the package doesn't open.
- **Reverse:** `WED_Document::Revert`.

## 62. A style of our own round Fusion, for check boxes in dark mode (2026-12-25, part 6, Task 0b)

- **Question:** in dark mode nobody saw the frame of check boxes and radio buttons that are off. How to repair it, and where?
- **Options:** leave Qt's drawing; lighter colours for the windows; a style sheet; a `QProxyStyle` for the whole application on Linux.
- **Choice:** the last one. It lets Fusion draw a frame as if it had the focus, in a grey instead of the highlight colour. The contrast to the base was 1.1 to 2.1 and is 3.3 to 5.2, measured in pictures of Preferences with the dark colours of KDE and GNOME.
- **Reason:** only the colour of the window decides the frame, and a style sheet would take over the whole box.
- **Menus** get the visible frame too, as they draw their check marks in the same way.
- **High contrast** on GNOME keeps Fusion's frame in the colour of the text. The plan didn't have this case; the grey would have been worse.
- **Disabled** ones get the colour of their text, which is pale already: 1.8 to 3.3, where Fusion has 1.2 to 1.8. The same grey as for the others would have been paler than Fusion's.
- **`-style` and `QT_STYLE_OVERRIDE`** have no effect on Linux any more, as WED sets its style after Qt has read them.
- **Reverse:** `XQtStyle` in `XQtApp.qt.cpp` and the line with `setStyle` in `XQt_Init`.

## 63. The guard against uploads from tests, where the plan left something open (2026-12-25, part 6, Task 1)

- **An address without a slash at its end** gets one. `http://localhost` would pass the check and then become `http://localhostscenery`, another computer.
- **`sConfirms`** in the tests is another name for `sQuestions`, which came after the plan was written. `sAnswers` go first, then `sConfirmAnswer`.
- **Tests that need the Gateway** have `#if HAS_GATEWAY` inside, not round them: moc doesn't read `XDefs.h`, so it left such tests out without a word.
- **`launch()` of the MCP scripts** puts its `--cache` and `--gateway_api_url` last. WED takes the first of two, so a script can give its own.
- **`--cache` uses `wed_file_cache` in the folder,** not the folder itself as planned: the cache deletes all files that it doesn't know. `--cache` without a folder is refused, as it would be the user's cache.
- **An upload to this computer takes no proxy.** curl uses `http_proxy` for 127.0.0.1 and localhost too, and the upload has the password in it. All other requests keep the user's proxy.
- **It follows no redirect either.** With more than 1 MB curl asks first, and a redirect in the answer takes the whole upload elsewhere; tried between two fakes. The user sees "The server returned error 307".
  With less, curl has sent the text already and can't send it again, so it gives up (error 65).
- **An upload to the real Gateway still follows redirects.** Whether it ever answers one with a redirect can't be known without an upload. The comment in `curl_http.cpp` says that the server uses them when addresses change.
- **Reverse:** `WED_UploadRefusal`, `WED_GatewayUrlFor` and `WED_FileCache::init`.

## 64. The download widget and the metadata update, where the plan left something open (2026-12-26, part 6, Task 2)

- **`WED_MetadataCSVRequest` is in `WED_MetadataUpdate.h`,** not in `WED_Download.qt.h` as planned: `WED_DoInvisibleUpdateMetadata` needs it too, in a file without Qt.
- **`failed` also comes when the first answer is a countdown** from an earlier failure, for example of the dialog that was open before. Without it a Back button would stay away for up to a minute.
- **The button says "Close" from the first failure on,** also while the next try is counted down.
- **An answer that isn't the list,** such as the login page of a hotel's network, gets its own text. "Check the Airport ID" would be wrong. The file is deleted, so the next try gets a new one (changed 2026-12-26; the cache kept it for a day).
- **Texts of the cache:** "The last try failed. Please wait 57 s for the next one." instead of "Cache cooling after failed network attempt, please wait: 57 seconds...", which users hardly saw until now.
- **A server's text is cut after 200 characters,** and long words may break anywhere after 40. Some send a whole page.
- **The dialog has a fixed size with room for five lines.** So it doesn't jump, and on Wayland no line is lost (see the punch list), except with a long answer in very wide letters. Cost: it looks a bit empty with one line.
- **Text that is being typed in a table is saved first.** The new rows threw it away, and an Airport ID that was just typed is the one the user means.
- **The command for another airport while the dialog is open** replaces it. Only the MCP server can do that.
- **A second update of the same airport** says "Nothing was missing" and is no undo step (changed 2026-12-26). It was one before, though nothing changed, and Redo was gone.
- **Reverse:** `WED_Download.qt.cpp` and `WED_MetadataDialog.qt.cpp`; the cache's texts are in `WED_FileCache.cpp`.

## 65. A file that WED doesn't know never pushes the backup out (2026-12-26, part 6, Task 0a)

- **Question:** `earth.wed.xml` isn't the file that WED last read or wrote. Is it repaired, or still bad? WED took it for good, and the last good backup was gone after the next save: after the disk had gone away and then a save had failed in the ordinary way, and if another program changed a damaged file.
- **Options:** also store the size and time of a cut file that is found later; or one rule for all such files.
- **Choice:** the second: with a backup beside it the file is kept as a damaged one and the backup stays; without one it becomes the backup.
- **Reason:** WED can't know which it is, and this way both stay. It's also less code: nothing has to be stored for the next save.
- **Cost:** who repairs the damaged file in place, with the backup still there and the document open in WED, finds it as `earth.wed.damaged.xml` after saving. As the manual says it (delete the file, rename the backup) nothing changes.
- **Also:** a package whose folder can't be found doesn't open. It opened as a new, empty one, and saving that twice replaced everything when the disk was back.
- **Reverse:** the start of `WED_Document::Save`; `Revert`.

## 66. The list with a search and the apt.dat import, where the plan left something open (2026-12-26, part 6, Task 3)

- **A double-click imports, `activated` doesn't,** though the plan names it. On a desktop that opens files with one click, as KDE can be set, it comes with the first click: the
  import would start before a second airport is selected. Tried with that setting. Return still imports, through the default button.
- **The search compares with `QString`,** not with `filter_match` as planned. That knows upper and lower case only of English letters, so "ørland" didn't find "Ørland". It's also less
  code. The library panel still has `filter_match`.
- **The selection is saved and set again round each search.** The result is the same as Qt's own. But with all 39000 airports selected, Qt alone took 9 to 18 seconds for each
  letter; now it's about 0.1 to 1.5 seconds.
- **After a search the list scrolls to the selected row,** so who clears the search still sees what he has chosen.
- **Numbers are shown without separators,** as they are IDs.
- **`changed` also comes from `SetRows`,** so that a button is right from the start.
- **Text that is typed in a table is saved before the import asks for a file.** The new selection threw it away.
- **Reverse:** `WED_SearchTable.qt.cpp`; the connection at the end of the constructor in `WED_AptImportDialog.qt.cpp`; the first line of `WED_DoImportApt`.

## 67. The results of a validation, where the plan left something open (2026-12-26, part 6, Task 4)

- **A row whose objects are all gone** clears the document's selection, disables both zoom buttons and says so in the line above the list: "The objects of this row no longer exist.
  Validate again." With another selection left in the document, Delete would hit objects that have nothing to do with the row. If only some are gone, the rest is selected. (At first such a
  row did nothing at all, without a word; changed after the review.)
- **Both zoom buttons are grey** until a row is selected. The old window showed them only then. Both select the row's objects again first. Zoom Out starts anew with each row.
- **Return zooms,** also from the search field, as "Zoom to Issue" is the default button. It closes the list only with the focus on Close. When a zoom button that has the focus is disabled, the
  list gets it; Qt would go on to Close.
- **Deselecting all rows** leaves the document's selection alone. The old window cleared it.
- **A search that hides some of the selected rows** changes the document's selection to the objects of the others. The brief wanted it to stay, but then Delete would also hit the objects of a
  row that isn't highlighted any more. If the search hides all of them, the selection stays, as after deselecting.
  Two costs of that: each typed letter that changes the selection is an undo step of its own. And it ends a name that is still being typed in the properties, as a click on a row does, so the
  question about an illegal name of a runway can come up; a blank that is typed then presses its "Rename".
- **An object ID that a Revert gives to another object** would select that one. IDs are only used again if somebody replaces `earth.wed.xml` with a file from elsewhere while it is open
  and then reverts, so the list doesn't look for it.
- **A new validation fills the open list again,** which keeps its size, place, sorting, search and scroll position; no row is selected. It closes if there are no problems, and there is a new one
  for another document. The line above the list ends with "Checked again at" and the time with seconds, as an equal result would look as if nothing had happened. Once it was closed,
  the next one is at the default place again, as for all these dialogs.
- **The list has the focus at the start,** so the arrow keys work at once. A letter typed there goes to the search field: Qt would select the next row that begins with it, and with it
  objects. That is so in every `WED_SearchTable`, also for the import of an apt.dat. Ctrl+F goes to the search field too.
- **Reverse:** `WED_ValidateList.qt.cpp`; `keyboardSearch` and the `QShortcut` in `WED_SearchTable.qt.cpp`.

## 68. Importing from the Gateway without a window, and two older points (2026-12-26, part 6, Task 5)

- **Only the pack's `<ID>.dat` and `<ID>.txt` are unpacked.** The old window wrote every file of the zip into the package except `<ID>_Scenery_Pack.zip`, so one named `earth.wed.xml`
  would have replaced the user's work. WED never used the others, and the real packs I looked at have none. A name that could lead out of the folder ends the import, as planned.
- **An object, polygon or road without a definition is left out,** with a line in the log, and the rest comes in: that is what the import does with other things it doesn't know.
  It crashed before. That is so for a DSF too.
- **More is an error than before:** a wrong checksum, a file that says it unpacks to more than 200 MB, a pack without a `.dat` (WED would have taken the one that was left there by an earlier
  import), and a `.txt` that can't be read (the airport came in without its objects, and nobody was told).
- **The codes of an airport** leave one out only if it's the same as another. The old list also left out a local code that is a part of another, such as "ABC" with "KABC".
- **Empty instead of "N/A"** for a missing name or comment, as empty cells sort last.
- **For moderators an airport with a version to approve has no scenery ID** until the dialog has looked for it, so it can't import the wrong one.
- **Lists with a search:** only a double-click with the left button and no key held goes on. With Ctrl it selects, and it imported the airport that wasn't clicked.
- **A renamed or new package stays at its place in the start window** until something in the folder changes. The proposal was to sort at the rename. But a double-click on another package can end
  a rename, and the rows would then move between its two clicks. Cost: such a package can stand out of order until the next start or change.
- **Reverse:** `UnpackPack`, `MAX_UNPACKED` and `AddCode` in `WED_GatewayImport.cpp`; `chosen` in `WED_SearchTable.qt.cpp`; the comparison in `WED_PackageMgr::Rescan`.

## 69. The Gateway import, where the plan left something open (2026-12-26, part 6, Task 6)

- **A double-click goes on, `activated` doesn't,** as in decision 66.
- **"Back" works whenever the airports were read,** also while something is on its way, and not only after a failure. The old window had it during the download of the versions too, and a slow
  answer would otherwise leave only Cancel, which ends the whole dialog. It leads to the page where the user chose: from the packs of chosen versions to the versions.
- **Return never presses Cancel or Back by accident.** While something is loading no button has the focus. After a failure that isn't tried again Back has it, or Cancel if there is nothing to go
  back to. After "Select with File..." the list has it.
- **Reading the list and importing start 50 ms after their text was set.** Tried: on Wayland `repaint()` doesn't bring the text to the screen. Back is disabled in that time.
- **A damaged answer is deleted from the cache,** so another try loads it again; also a pack whose zip is bad, and the list of metadata. Before, a damaged pack stayed there for four weeks.
- **A pack with another number than asked for is refused,** and loaded again at the next try. One with the right number and another airport ID is imported (the coordinator's decision): airports get new IDs, and older packs may have the old
  one. The airport then has the ID of its pack.
- **All four buttons are always there, and keep their places;** those that make no sense are disabled. When buttons came and went, a second click on "Next" pressed Cancel with the layouts of the Mac and GNOME, and a second one on "Back"
  opened the file picker. Cost: "Select with File..." is there in grey on pages where it does nothing.
- **Moderators can press "Skip"** while the accepted versions are loaded, rather than a limit per airport: 184 airports with 3 seconds each are still nine minutes.
  Return doesn't press it, unless it has the focus: that Return may have been meant for the page before. To get the versions after all, open the dialog again; the cache keeps those that came.
- **What is missing is said in a line above the buttons,** the metadata and the accepted versions, and not in an alert: it matters until the import, and the user can go on.
- **"Try Again"** after a damaged list of airports, where there is nothing to go back to.
- **The import writes nothing into the user's package,** but into a temporary folder that it deletes (the coordinator's decision). WED left `<ID>.zip`, `<ID>.dat` and `<ID>.txt` in the package and replaced files of the user with these names. The first
  repair set them aside, but missed names in another case, and couldn't always tell the user's from those of an earlier import. Nothing in WED reads these files later. Cost: who looked into them must download the pack from the
  Gateway's website. Files that earlier versions left stay where they are. An airport with the ID `library` can be imported again.
- **More than 300 airports:** the first 300 of the Gateway's list are imported, and an alert says so before anything is loaded. As before, only that it named 500.
- **Airports without scenery, among others that have some, are left out without a word,** as before.
- **Versions with the state "Accepted" but without any date are listed.** They were hidden. Moderators need them, and the old search for them found them.
- **"Select with File..." says if the file can't be read.** It did nothing. It also says so if no airport has an ID from the file, and then keeps the selection. Upper and lower case don't matter. An ID in the file isn't cut after ten characters any more. The search is cleared first; before, only found airports could be selected.
- **The title names the airport** on the page with its versions.
- **Without the list of metadata the import doesn't start,** as before. But now WED goes on trying. If something else came in its place, the airports come in without it.
- **Reverse:** `ShowPage`, `Fail`, `Offer`, `Later` and `ReadAnswer` in `WED_GatewayImportDialog.qt.cpp`; the last condition in `WED_ReadGatewayVersions`; `TempFolder` in `WED_GatewayImport.cpp`.

## 70. Two old bugs in the upload to the Gateway (2026-12-26, part 6, Task 7)

- **Which folder is the document's package** is decided by comparing the text of the path, not the folder on the disk. WED's own export passes exactly that path, so nothing changes there. A link to
  the package, another spelling or another case counts as a different folder: the DSFs exported before stay, and `export/last` too. `std::filesystem::equivalent` would also find those, but it says
  yes to a path without the slash at the end, and then the DSFs land next to the package. Nobody exports by such paths today.
- **The 180 s for the answer** start when the last piece of the body is handed to curl, not when the server has it. WED can't see the latter. They are for PUT only, as nothing sends a POST.
- **An upload gives up after 30 s if it can't connect.** The plan took that for granted, but curl doesn't ask WED while it connects, and the 60 s in the source never worked. Downloads had
  the same bug; since Task 8 theirs is really 60 s.
- **Reverse:** the argument of `DSF_export_info` in `DSF_Export`; `all_sent` and the second `CURLOPT_CONNECTTIMEOUT` in `curl_http.cpp`.

## 71. The upload to the Gateway without its window (2026-12-26, part 6, Task 8)

- **When it is certain that nothing arrived.** The plan lists curl's errors for that: no host, no connection, no TLS. WED asks curl's side instead: if curl never wanted a byte of the body, no server has
  one. That covers the same errors, and also 30 seconds without a connection, which has the same number (28) as an upload without an answer. For that one the text is "the Gateway could not be
  reached". Answers 400 to 499 are certain too, as planned. All others get the warning.
- **"Update metadata" is only a step in the undo list if something was missing.** Before, each attempt to upload made one. As planned, it stays when the user stops or the upload fails; it can be undone.
- **More failures stop the upload:** the airport's DSF text or the packed file can't be written or read. Before, an airport without its objects or an empty pack was sent. `FILE_compress_dir` now also reports
  an error that comes when the zip is closed, as on a full disk.
- **A scenery ID of 0, or one that isn't a number, counts as none.** 0 was stored, and a text ended WED.
- **The old window** uses the new functions until Task 9 replaces it. If the list of metadata can't be loaded, it now says why; it crashed.
- **`BULK_SPLAT_IO` is gone** with `Iterate_JSON_One_Airport`. It was 0 and needed the old window. To get many airports as JSON: `WED_MakeGatewayUpload` for each one.
- **Reverse:** the last condition in `WED_UploadErrorText`; the comparison with `old_metadata` and the calls of `fail` in `WED_MakeGatewayUpload`.

## 72. Tests clean up after themselves (2026-12-26, part 6, Task 6c)

- **`WEDQtTest` deletes everything from Custom Scenery that wasn't there at the start, after each test.** If something can't be deleted, as can happen on Windows while a program still reads it, that is a
  warning and not a failed test: the next test works all the same. Only `packagesAreGoneAfterTheTest` fails then, as that is what it tests.
- **One scan after the cleanup, and only if it deleted something.** The two scans in `NewDoc` stay: they take about 1 ms each now, and the first one finds what a test has put there by itself.
- **The brief said that each run leaves its scratch folder.** `WEDQtTest` deletes it when it ends by itself; those in `/tmp` were from runs that were stopped or crashed, and from older builds.
- **`headless.sh` deletes the temporary files of the program it ran,** also of one that was killed. Without `headless.sh` the scratch folders of `test/mcp` stay, as someone may still use the WED that `launch()` started.
- **`KEEP=1` keeps both,** with the packages of failed tests apart.
- **The wait until a window counts as opened** reads the time of its first frame, which is private in `GUI_Window`, instead of waiting a fixed 1.5 s.
- **Reverse:** `DeleteNewScenery` and `WaitUntilOpened` in `WEDQtTest.cpp`; `TMPDIR` in `headless.sh`.

## 73. An export that fails says so (2026-12-26, part 6, Task 8b)

- **"Export Scenery Pack" stops where it used to go on.** If an orthophoto can't be converted, WED said "aborting DSF Export" and then went on without it. Now it stops there, as was asked for on 2026-09-25.
  The files from the export before stay, `apt.dat` too.
- **A terrain without a visible orthophoto, or with an elevation file that can't be read, stops the export too.** Until now it was left out without a word, or exported empty or with holes if the map or a forest
  had read the file before. That includes files that break off in the middle and kinds of numbers that WED doesn't know (complex or undefined ones).
- **The map tries an elevation file with broken contents again when its size or time has changed,** so a repaired one works at once. Without that condition the map would read it for each frame while its terrain is
  selected, which took up to 0.4 s with a large file that breaks off. A file that can't be opened, for example for want of a permission, is tried each time. Each export reads all files again, as a good copy can have the
  old size and time.
- **A terrain whose orthophoto has its texture outside of the package is still only a warning,** as before. It comes after the export now, not in the middle of it.
- **One alert for each failed export.** It says why, names the object, selects it, and ends with "The scenery pack is not complete". It comes after the changes for the Gateway are rolled back.
- **Points too far outside their DSF tile stay an error.** The text no longer talks about X-Plane 9: WED moves the points to the edge of what is allowed, so the shape is wrong for each version.
- **A full disk is noticed** for DSFs and `apt.dat`, also by "Export apt.dat". A DSF that is only half written is deleted.
- **DSFs that the export didn't get to stay,** and the next one that works deletes them if they are out of date.
- **An upload to the Gateway stops for the same reasons,** so there is no pack without `apt.dat` any more.
- **Tools over MCP** get `export_failed` for this, and `validation_failed` only if the validation found errors.
- **Reverse:** `return -1` after `WED_ExportOrtho` and `WED_ExportTerrObj` in `WED_DSFExport.cpp`; `allTilesDone`.
- **A hidden airport can't be uploaded.** WED says so before it changes or asks anything. It arrived empty, as the validation and the exports leave hidden things out. "Export apt.dat" and "Export Scenery Pack"
  still leave out hidden airports without a word: that is what hiding is for. Asked for one hidden airport or group, "validate" over MCP reports an error.
- **After a redirect, 400 to 499 no longer means that nothing arrived.** The first server may have got everything before it sent WED on. Decision 71 still holds without a redirect.

## 74. The window for uploads to the Gateway (2026-12-26, part 6, Task 9)

- **While WED uploads, the window can't be closed,** not with Esc and not with the close box, and all buttons are disabled. Before, closing it broke off the upload, perhaps after the airport had arrived. Closing the document
  or quitting WED still does that; it can take up to 30 s if the upload is just connecting.
- **The buttons are always there and only disabled.** The plan said "no buttons" while it uploads. But buttons that come and go move the others, and a second click could then press the wrong one.
- **Return uploads only after the user has typed something in the form** since it was last shown. User name, password and comment are still there from the last upload, so else one Return too many, meant for the question
  or the error before, would send the airport again. A click on "Upload" always works. "Upload" still looks like the default button then, as Qt gives it that back at each change of the focus; so a line in the form says it.
- **A Return that is held down does nothing** while this window is open, except in the comment. Else it would also press "Export" in the question about warnings. On the Mac that question is the system's own window,
  so that part can only be checked there.
- **The result is a text that scrolls and can be copied,** not a label as planned: a server can send any text, and a label would cut it or make the window larger.
- **After an upload that may have arrived, the form says so too,** and not only the page with the error: also when it is closed and opened again, or if the document was closed during the upload. It stops when an upload
  of this airport succeeds, or when WED ends.
- **If something else came in place of the list of metadata,** such as the login page of a network, WED says so and uploads nothing. To try again, open the window again.
- **The name of the airport is the one that is being typed,** as WED ends an open edit before it opens the window.
- **The successful upload is told with the scenery ID.** If the airport is gone from the document by then, that is the only place where the user sees it.
- **`WordWrap` is gone too,** as only the old window used it.
- **Reverse:** `reject`, `keyPressEvent`, `eventFilter`, `ShowWork` and `ShowResult` in `WED_GatewayExportDialog.qt.cpp`.

## 75. Warnings don't hold back an export, and the list says so (2026-12-26, part 6, Task 10)

- **Question:** the old list had a button "Waive warnings & proceed", but the export had already run when the user saw it. And after errors the button should have said "Cancel Export", but it said "Dismiss" (both were in the bug list; on
  2026-09-25 the wish was that the export waits, or other words).
- **Options:** the list waits and the export goes on when the user agrees; a question before each export with warnings; no such button, and the list says what happened.
- **Choice:** the third. The line above the list begins with "Nothing was exported: fix the errors first." or "These are only warnings. They don't stop the export.", and there is only "Close".
- **Reason:** the first cuts `WED_DoExportPack` and `WED_DoExportApt` in two, with the global export target between the halves, and MCP can't answer it. The second costs everyone a click each time, as nearly every
  scenery has warnings. With the line, "Cancel Export" isn't needed either: after errors there is nothing left to cancel.
- **The upload to the Gateway keeps its own question** about warnings, before anything is sent.
- **Reverse:** a `ConfirmMessage` between `WED_ValidateApt` and the export in both functions; the text is `mCounts` in `WED_ValidateList.qt.cpp`.

## 76. The list of problems is modeless (2026-12-26, part 6, Task 10)

- **Question:** may the user work in the document while the list is open?
- **Options:** application-modal, like the other four dialogs; modeless.
- **Choice:** modeless. There is one list at a time, and it ends with its document.
- **Reason:** to fix a problem the user has to get at the map, and then wants the next row. Before, he had to validate again after each one.
- **Cost:** while it is the active window, keys such as Ctrl+Z and Delete go to it and not to the document. On a Mac the document's commands are grey until the document is clicked (42).
- What happens to rows after the document has changed is in decision 67.
- **Reverse:** `setModal(true)`, as in `WED_AptImportDialog.qt.cpp`.

## 77. A search deselects what it hides (2026-12-26, part 6, Task 10)

- **Question:** two airports are selected, then a search hides one of them. Is it still imported?
- **Options:** keep it selected, unseen, as the old lists did; deselect it, as Qt does; check boxes, which survive a search.
- **Choice:** Qt's way, and a line below the list with the number of selected rows.
- **Reason:** what is imported or deleted is always what the user sees. Two airports far apart can be found together: "lowi ksea" shows both, as any word may match.
- **Reverse:** make the first column of `WED_SearchTable` checkable and let `Selected()` read the checks.

## 78. A failed download is tried again by itself (2026-12-26, part 6, Task 10)

- **Question:** after a failure the cache refuses the same address for 60 seconds. What does a dialog do in that time?
- **Options:** close with an alert; a button to try again, which would do nothing for a minute; count down and try again.
- **Choice:** the third. Cancel works all the time, and "Back" where there is something to go back to.
- **Reason:** the old windows hung, or went on without the file. A button that must be grey for a minute isn't better than a countdown.
- **Not tried again:** a file that can't be saved. The cache would call the broken one good the next time.
- **Checked** with a real minute: the server came back after 7 seconds, and the list of airports was there after 60.
- **Reverse:** `WED_Download.qt.cpp`.

## 79. Four dialogs are application-modal, shown with `show()` (2026-12-26, part 6, Task 10)

- **Question:** how do the imports, the metadata update and the upload keep the user from changing the document?
- **Options:** `exec()`, with an event loop of its own; window-modal; application-modal with `show()`.
- **Choice:** the third.
- **Reason:** no nested loop, so the command returns, also for MCP. Window-modal makes a sheet on a Mac, and lets the user work in other documents, which share the export target and the cache.
- **Cost:** MCP can still change the document meanwhile. So the dialogs keep IDs and say so if the airport is gone.
- **Reverse:** `setModal` in each dialog's constructor.

## 80. The Gateway import changes the document in one go (2026-12-26, part 6, Task 10)

- **Question:** several packs are imported, and one is broken. What is left in the document?
- **Options:** pack by pack as before, with the question about the zones of X-Plane 11 for each one while its command is open; read all first, ask once, then one command.
- **Choice:** the second. A failure undoes everything and is shown. Before, the window just vanished.
- **Reason:** the document is as it was or complete, there is one step to undo, and no question comes while a command is open.
- **Cost:** the answer to the question counts for all packs. Whoever wants to keep the zones of one airport only imports it alone.
- **Checked:** the same packs give the same document as with the old WED (Task 6), and so do 24 airports from an `apt.dat` (Task 10).
- **Reverse:** `WED_ImportGatewayPacks` in `WED_GatewayImport.cpp`.

## 81. The metadata update asks nothing (2026-12-26, part 6, Task 10)

- **Question:** keep the page that explained the command and asked whether to go on?
- **Choice:** no. It starts at once, and the result stands in the dialog.
- **Reason:** the user has just chosen the command, it only fills in what is missing, and it can be undone.
- **Also:** an airport that isn't in the list is said to be missing. Before, that was a success if only the label "2D" or "3D" was added.
- **Reverse:** a page before the `WED_Download` in `WED_MetadataDialog.qt.cpp`.

## 82. "Date Uploaded" is the date of the upload (2026-12-26, part 6, Task 10)

- **Question:** the column with that title showed when a version was accepted. The real date was never there: the code read `dateUpload`, but the Gateway sends `dateUploaded`.
- **Choice:** show what the title says, with four digits for the year: `2021-11-25 05:19`.
- **What changes for users:** other dates than before, and the newest version is on top, not the one that was accepted last.
- **Reverse:** `uploaded` in `WED_ReadGatewayVersions`; `accepted` is there too.

## 83. The comment to an upload may have several lines (2026-12-26, part 6, Task 10)

- **Question:** one line as before, or a field with several?
- **Choice:** several, with any characters. They go into the JSON and `README.txt` as UTF-8.
- **Reason:** that is what a comment for moderators needs, and the old code already had a remark about line breaks.
- **Not known:** what the Gateway's website makes of a line break. That can't be found out without an upload.
- **Reverse:** a `QLineEdit` in `WED_GatewayExportDialog.qt.cpp`.

## 84. The program that sends decides who may upload (2026-12-26, part 6, Task 10)

- **Question:** the maintainer's rule is that no test ever submits anything. Where is that enforced?
- **Options:** in the tests; in WED, by an option that forbids uploads; in WED, by the options that every test uses anyway.
- **Choice:** the third: with `--mcp`, `--mcp_port`, `--prefs` or `--xsystem` WED uploads only to this computer. It is checked before the airport is packed, and again in the function that sends.
- **Reason:** nobody can forget it. A user's WED has none of these options.
- **Cost:** whoever starts WED with his own `--prefs` or `--xsystem` can't submit from it. The message says why.
- **Also:** an empty `--gateway_api_url`, for example from an unset variable, leads nowhere, and not to the real Gateway. Details are in decision 63.
- **Reverse:** `WED_UploadRefusal`.

## 85. A panel that gets covered gives the focus away (2026-12-26, part 8, Task 1)

The plan of part 8 wanted its decisions from number 75 on. Those numbers were taken by then, so they begin here.

- **Question:** a panel behind another tab is only out of sight for Qt. It keeps the focus after a click on another tab, and the Tab key walks into it. Leave it at that?
- **Options:** Qt's behaviour; hide the widget of a covered panel and let Qt choose where the focus goes; the same, but the focus goes to the panel in front; leave it visible and override `focusNextPrevChild`.
- **Choice:** the third one. If a layout is restored, or the tab in front is closed or floated, the map gets the focus if it would be lost.
- **Reason:** with the hierarchy as a tab, Delete would remove objects that nobody sees. A hidden widget is out of Qt's way of the Tab key without code of our own.
  Hiding alone, from `visibilityChanged`, was tried: it crashed if an editor saved and that closed the window, and after closing a tab or restoring a layout the focus stayed on a tab bar that was gone.
- **Reverse:** `SettlePanels` in `XWinPanels.qt.cpp`.

## 86. On Wayland each window gets a new surface when it is shown (2026-12-27, part 8, Task 1b)

- **Question:** with KWin 5.24 (Ubuntu 22.04) a maximized window took the size of its first OpenGL picture, which was still the old one. Where to put that right?
- **Options:** only in `XWin::Resize`, where a stored size got lost; in `ShowWindow`, for all windows; leave it, as newer KWins don't do it.
- **Choice:** in `ShowWindow`, on any Wayland, without a look at the compositor's version.
- **Reason:** a new document window was hit too, at 1024 x 768 in the corner of the screen. Ubuntu 22.04 is the oldest system that we build for.
- **Cost:** Qt closes the windows that belong to the old surface, so floating panels are taken off for that moment.
- **Reverse:** `RenewSurface` in `XWin.qt.cpp`; `maximisedFillsScreen` and `maximisedWindowTakesSize` show whether it is still needed.

## 87. The warning after an uncertain upload keeps the sentence about Return (2026-12-27, part 8, Task 1b)

- **Question:** "Click "Upload" to send the airport. The Return key does that only after you have typed something here." was to go when the form warns against another upload. All of it?
- **Choice:** only the first sentence. The form still says when Return does something.
- **Reason:** the button looks like the default one, and Return does nothing at first. Without the sentence that looks like a fault.
- **Reverse:** `UpdateForm` in `WED_GatewayExportDialog.qt.cpp`.

## 88. How the lock and the eye in the hierarchy are drawn (2026-12-27, part 8, Task 2)

- **Question:** the plan drew the paler icons with a translucent brush. The outline of the lock then showed through its body, and the gap round the stroke of a
  struck eye was only half empty. The pupil left specks beside the stroke.
- **Choice:** the icon is drawn in full strength and made paler as a whole, and a struck eye has no pupil. Shapes, sizes and strengths are the plan's: 1 if set, 0.5 by a group above, 0.25 if not.
- **Reason:** looked at in light and dark, at 100 and 200 %. All icons are flat and clear.
- **In a selected row** (2026-12-27, Task 3) all icons have the color that the name has there, and the pale ones are stronger: 1, 0.7 and 0.45. In the color of the other rows they were hard to see
  on blue, and not at all on a dark blue. The styles of Windows are the exception: by their source they draw a selected row of a tree on a pale ground, with the names as dark as the others, so the
  icons keep that color too. White ones would vanish.
- **Cost:** one question for the name of the style, `inherits("QWindowsVistaStyle")`. Not looked at on Windows and macOS yet.
- **Reverse:** `StateIcon` and `GetIcon` in `WED_HierarchyModel.qt.cpp`.

## 89. The hierarchy is a tab behind the library, and stored panel layouts start over (2026-12-27, part 8, Task 3)

**The place is changed by 174.**

- **Question:** where does the new panel go, and what happens to layouts that users have stored?
- **Choice:** a tab behind the library, so the map loses no room. `layout_version` goes to 3: a layout from before is forgotten.
- **Reason:** Qt puts a panel that a stored layout doesn't name in a row of its own. With a real layout from before, the tree was 62 high.
- **Cost:** who had moved the library or its preview has to do it once more.
- **Reverse:** the last argument of `AddPanel` in `WED_HierarchyPanel.qt.cpp`; `layout_version` in `XWin.qt.h`.

## 90. A click in the tree drops what is selected but has no row (2026-12-27, part 8, Task 3)

- **Question:** the map can select points, which the tree doesn't list. What does a click in the tree do to them?
- **Options:** leave them selected; drop them; drop them unless Ctrl is held.
- **Choice:** the third one, also for a click on a row that is marked already and for a selection drawn with the mouse. A click on the lock or the eye changes no selection.
  With the mouse it counts whether Ctrl was down at the press; keys that come later don't change that.
- **Reason:** Delete would else remove something that the tree doesn't show as selected.
- **Reverse:** `KeepsOthers` and `on_select` in `WED_HierarchyPanel.qt.cpp`.

## 91. Letters jump to a name in the tree, and that is an undo step (2026-12-27, part 8, Task 3)

- **Question:** Qt's tree goes to a name when letters are typed (decision 24). Here that changes the document's selection. Turn it off?
- **Choice:** leave it as Qt has it.
- **Danger:** someone clicks a lock, so the tree has the focus, and presses "v" for the vertex tool. The selection jumps to something whose name begins with v, perhaps outside the map's view. Delete then removes that.
  One undo brings it back. Each jump is also one of the 100 steps that WED keeps; two letters typed quickly can be two.
- **Reverse:** override `keyboardSearch` in `HierarchyView` with an empty function.

## 92. The tree scrolls to what the map selects, but opens no folder (2026-12-27, part 8, Task 3)

- **Choice:** it scrolls only if no selected row is in view. If the arrow keys were elsewhere, they go on from the first selected row. A closed folder stays closed.
- **Reason:** folders are closed on purpose, often large ones, and each click in the map would open them again.
- **Reverse:** `Reveal` and `MarkSelected` in `WED_HierarchyPanel.qt.cpp`.

## 93. A search in the hierarchy opens everything, and ends at what is selected (2026-12-27, part 8, Tasks 4 and 5)

- **Question:** what happens to open folders and to the place in the tree when a search begins and ends?
- **Choice:** all results are open. When the search ends, the folders are as before, and what was closed among the results is forgotten. Then the folders above what is selected open, and stay open, and the tree scrolls there if no selected row is in view.
  If nothing is selected, the tree goes back to the place and the current row from before the search.
- **Reason:** the library does nearly the same, and one mostly searches to find a thing and then see where it is. A pick on the map still opens no folder (decision 92).
- **Also:** upper and lower case are the same in all languages, not only from A to Z. That costs 7 to 9 ms per letter with 50 000 objects.
- **Changed in Task 5:** before, no folder opened for what is selected.
- **Reverse:** the block with `mBefore` in `Update`, the `textChanged` handler and `OpenFolders` in `WED_HierarchyPanel.qt.cpp`.

## 94. When the test calls a large hierarchy too slow (2026-12-27, part 8, Task 4; compares instead of counting milliseconds since Task 6, fix round 1)

- **Question:** the plan wants no action on 50 000 objects to take more than 150 ms. But a laptop that gets hot takes three times as long for everything, and the test then failed by chance. What does it compare with?
- **Choice:** with the machine itself. Before and after each action it measures a fixed piece of work of the same kind, only with Qt: fill a plain list with 20 000 rows and draw it (about 9 ms here). The number of times that an action takes this is nearly the same on a fast and on a slow clock.
- **When it fails:** an action takes more than 1.6 times what is usual for it, eight times in a row (three until 2026-12-28: the processor of the computer here sometimes runs at a quarter of its speed for up to 0.5 s, see `bigHierarchy`). "Usual" stands beside each action in the test. The longest one is 12 times the measure, about 110 ms here. Where the variable `CI` is set, twice that, as other compilers make other code.
- **Tried:** with each action twice as slow, all fail with 2000 groups except "all folders close" (4 ms, too short to judge). With 15 groups only 10 of 19 fail, so a slower action can go unnoticed there. With 12 busy programs on 12 cores everything took 2.5 times as long, and the test passed. It also passed with 24, but with limits that were changed after that.
- **What a failure means:** look for something that is now done for each object or for each folder, such as a layout. A new version of Qt can change it too, as it changes the measure.
- **No longer checked:** the 150 ms themselves. The test prints the milliseconds.
- **Reverse:** `measure` and `timed` in `bigHierarchy` in `WEDQtTest.cpp`.

## 95. Reverting also brings back which folders were closed (2026-12-27, part 8, Task 4)

- **Question:** "Revert to Saved" with folders that were closed since the last save: do they stay closed?
- **Choice:** no, the folders are as in the file. The old pane only closed those of the file and opened none.
- **Reason:** the plan wants it, and it is what opening the file again would show.
- **Reverse:** `mClosed.clear()` in `WED_HierarchyPanel::FromPrefs`.

## 96. If the button's release never comes, the document gets what the tree marks (2026-12-27, part 8, Task 3, fix round 1)

- **Question:** a selection made with the mouse goes to the document at the release, as one step. A dialog or a drag can take the release away. The tree then marks one object while another is selected, and Delete removes the other one.
- **Options:** go back to what the document has; tell the document what is marked.
- **Choice:** the second one, at the latest before the next command from the keyboard, or when the tree loses the focus or is hidden. A shortcut does that even while the button is down.
- **Reason:** what is marked is what the user sees.
- **Cost:** a shortcut in the middle of a drawn selection makes one step more. A command that comes neither from the keyboard nor after a loss of the focus, as from the MCP server, still finds the old selection until the release.
- **Also:** the plan of the fix was to ask only Qt whether the button is down. That is wrong after some popups and drags (seen on Wayland and Windows, see `XWin::TrackDragClick`), so the tree notes it from its own mouse events and asks Qt only when a key comes.
- **Reverse:** `Settle` in `WED_HierarchyPanel.qt.cpp`.

## 97. When a typed name in the tree is saved, and when it is dropped (2026-12-27, part 8, Task 5)

- **Question:** a name is being typed in the hierarchy, without Return yet, and the user does something else.
- **Choice:** Qt's rule: it is saved as soon as the editor loses the focus, also by a switch to another window or program. We add only what moves no focus: menu commands, and closing or quitting. Undo and Redo drop the text. Escape does too.
- **Reason:** typed text isn't lost, and nothing of Qt is rebuilt. Redo would have nothing left to redo if the name was saved first. As long as the field has something of its own to undo, Undo goes to the field.
- **Cost:** who types a wrong name and looks something up in another program finds it saved. One undo brings the old one back. For a runway, that switch can also open a question ("Really use new name?") while WED is in the background.
- **Reverse:** `EndEdit` in `WED_HierarchyPanel.qt.cpp` and its callers in `WED_DocumentWindow.cpp`.

## 98. A double-click in the tree renames, also a folder (2026-12-27, part 8, Task 5)

- **Question:** in many programs a double-click opens a folder. Qt's tree edits the name if it can be edited, and opens the folder only if not.
- **Choice:** as Qt has it. The old pane also edited with the mouse. The triangle and the keys Left and Right open and close.
- **With several folders selected,** Left and Right open and close only the current one. That is Qt's default; the old table took all selected ones.
- **Also:** F2 after a click on the lock or the eye edits the name of that row. A second slow click no longer does, and Return only on the Mac. Taxi signs, and taxi routes on a runway, can't be renamed here.
- **Reverse:** `setEditTriggers` in `WED_HierarchyPanel.qt.cpp`.

## 99. A press that comes only after a question is a whole click (2026-12-27, part 8, Task 5; changed in fix round 1)

- **Question:** a click elsewhere ends the edit of a runway's name, and WED asks "Really use new name?". Qt delivers the click only after the answer, and never the release. The map would draw a selection or move things without a button, and the tree would mark what isn't selected. What becomes of that click?
- **Options:** drop it; count it as pressed and released at once.
- **Choice:** the second one, for all windows (`XWinQtImpl::Press`) and for the tree.
- **How it is found:** `XQt_IsReleaseLost`: a modal window has blocked this one since the press arrived at it (`QEvent::WindowBlocked`). That counts alerts, file pickers and our own dialogs, also native ones, and needs nothing where they are opened.
- **Before:** it asked `QGuiApplication::mouseButtons()`. That is right on Linux only: the Mac and Windows don't tell a blocked window that the button went up.
- **Not tried** on Windows and the Mac, but a test sends no release at all, as they do.
- **Open on the Mac, not tried:** the click goes to another window than the one with the editor (a second document, or a panel that floats). The question then comes while the Mac makes that window active, before the press reaches Qt. `XQt_IsReleaseLost` knows only what happens after the press, so it says no, and that window may think that the button is down until the next click.
- **Reverse:** `XQt_IsReleaseLost` in `XWin.qt.cpp` and its two callers.

## 100. Tests side by side draw in software, and that is checked (2026-12-27, part 8, Task 5b)

- **Question:** several test programs at once have hung the graphics driver of this computer. What keeps them off the card?
- **Options:** `LIBGL_ALWAYS_SOFTWARE=1`; hide the card's devices.
- **Choice:** both. With the variable alone KWin still used the card. `SOFTWARE=1` of `headless.sh` starts everything in `bwrap` without `/dev/dri`, asks KWin what it draws with, and starts no program unless it is llvmpipe. `run_wed_tests.py` always sets it, checks the same for the test program, and stops all if it is anything else.
- **Cost:** needs `bwrap` and `gdbus`. The software draws a full run with about 2100 seconds of CPU time. A single run without `SOFTWARE=1` uses the card as before.
- **Reverse:** `software` in `test/qt/headless.sh`.

## 101. The program divides its tests, by function, and more parts than run at once (2026-12-27, part 8, Task 5b)

- **Question:** who decides which test runs in which part?
- **Options:** lists; the runner; the program itself.
- **Choice:** the program (`WEDQTTEST_PART=2/24`): every 24th function with all of its rows. It asks Qt for its functions, so a new test needs nothing. `run_wed_tests.py` makes 24 parts for each system and runs as many at a time as the computer has threads, less two, all with `nice`.
- **Reason:** single functions take from 0.1 to 80 seconds. With as many parts as places, one long part is left alone at the end.
- **Checked by the runner:** each function has a result in exactly one part, and together they are all functions that the program has. The rows are as many as Qt counts itself, and none has run twice.
- **Starting first what took longest in the last run gained nothing,** so that is out again (Task 5c).
- **Cost:** the order of the tests differs from the whole run, so which test is the last one of a WED does too. That has already shown a crash of WED at quitting.
- **Reverse:** `TakePart` in `WEDQtTest.cpp`, and the runner.

## 102. Tests that measure time run alone, after the others (2026-12-27, part 8, Task 5b)

- **Question:** `bigHierarchy` allows 150 ms for an action, and beside five other WEDs it took up to 270.
- **Options:** a higher limit; measure CPU time; run it alone.
- **Choice:** alone, as the part `alone`, at the end. Only the same part of the other system runs beside it.
- **Changed by 94:** the limit is no longer in milliseconds but in times of what a plain Qt list takes at the same moment. It still runs alone.
- **Cost:** about 16 seconds. Whoever writes another test that measures time has to add it to `measure_time` in `TakePart`.

## 103. Each test starts with document windows of 800 x 500 (2026-12-27, part 8, Task 5b)

- **Question:** a new document takes the size of the last one saved. In the tests that was a size from another test, often the whole screen. Drawing that without a card was most of the work.
- **Choice:** `init` sets 800 x 500 for each test. Three need 1000 x 640 for their map or library, one 1200 x 760, and `packagesAreGoneAfterTheTest` still opens a document as if none had ever been saved.
- **Reason:** also, no test depends on the size left by another one now. 1000 x 640 for all took 321 seconds for a full run, 800 x 500 took 241.
- **Cost:** what goes wrong only in a large window is seen only by the tests that ask for one, as those of the splitters and of the stored places do.
- **Reverse:** `SetDefaultWindow` in `WEDQtTest.cpp`.

## 104. Two bugs of WED that the parts have shown are avoided in the tests, not fixed (2026-12-27, part 8, Task 5b)

- **Question:** quitting during a download crashes, and a document that opens right after another has closed can stay without the keyboard. Both come from WED, and this task changes only tests.
- **Choice:** both are in the bug punch list, with what shows them. The tests end all downloads before WED quits, and wait for the start window before they open a new document.
- **Cost:** no test fails because of them until they are fixed. The entries say what to take out then.
- **Fixed since,** and no longer avoided: decisions 106 and 107.

## 105. The CI keeps one program after the other (2026-12-27, part 8, Task 5b)

- **Question:** can `build_qt.yml` run parts too?
- **Choice:** not now. Its runners have 4 cores, and it has displays of its own (Xvfb with openbox, a virtual KWin 5.24), not `headless.sh`, whose `SOFTWARE=1` was never tried with that KWin. It can't be tried from here either, without a push.
- **What it gets anyway:** smaller windows and fewer fixed waits.
- **To do it later:** start the same step with `WEDQTTEST_PART=1/3` and so on, each on a display of its own.

## 106. WED ends its downloads before it closes its log (2026-12-27, part 8, Task 5c)

- **Question:** quitting during a download crashed: the downloads ended only in the destructor of `gFileCache`, after `main`, and wrote to the closed log until then.
- **Options:** leave the log open until the program has ended; end the downloads in `WED_Main`.
- **Choice:** `gFileCache.shutdown()` in `WED_Main`, after the prefs are saved and before the log closes.
- **Reason:** the log isn't all that the downloads use. TLS libraries clean up in `atexit` functions, which run before the destructor of a static object that is older.
- **The upload stays where it is.** It ends when its document closes. After Quit that is before the event loop ends; if the X server goes away, it is only when the application object is deleted. So the log closes after that (corrected in Task 7: it closed before, and curl could still write to it). That the airport may have arrived is something to tell the user, not a question of this order; it stays on the list for before the release.
- **Cost:** none new. As before, WED can take a while to end if a download is just connecting, but its windows are gone and its prefs saved by then.
- **Reverse:** the call in `WED_AppMain.cpp`.

## 107. A window hears of each activation, straight from Qt (2026-12-27, part 8, Task 5c)

- **Question:** a document that opened right after another had closed could stay without the keyboard, on Wayland about once in 50 times under load. WED remembered whether it had told a window that it is active (`sent_active`), and took that from `isActiveWindow()`, which on Wayland and Windows can be true before Qt has made the window active.
- **Options:** ask `QApplication::activeWindow()` instead, and keep the record; pass on Qt's own events, without a record.
- **Choice:** the second. `QEvent::WindowActivate` calls `Activate()`, and so does the start of the callbacks if the window is active by then. `sent_active` and `SendActive` are gone.
- **`Activate` has no parameter any more.** Nobody used `Activate(0)`, and on Wayland and Windows Qt's `WindowDeactivate` also comes for a document that stays active for Qt while its floating panel has the focus. (On X11 and the Mac it isn't active then. The panel is active with its document everywhere.)
- **Cost:** `Activate()` can come twice in a row. For documents that changes nothing. The start window may read its list of packages once more when WED starts.
- **Platforms:** on the Mac and on X11 it couldn't happen, as Qt doesn't ask the system there (`QPlatformWindow::isActive`). On Windows it could (`GetForegroundWindow`), but that is read in Qt's source, not seen.
- **Reverse:** `XWinQtImpl::event` and `Begin` in `XWin.qt.cpp`.

## 108. `newAndOpenButtons` failed on Windows because of the test (2026-12-27, part 8, Task 5c)

- **Question:** in one CI run F2 in the start window opened no editor. Is it decision 107 from the other side?
- **Answer:** no. The list gets F2 from Qt, whatever window has WED's own focus. The document of the test before had opened and closed so fast that Qt hadn't read yet what Windows had said about it. All checks still saw the start window active. `QTest::keyClick` runs the event loop after the key: the start window lost the focus and got it back, and that closes an editor.
- **Shown** on Linux by putting the same two events in Qt's queue before the test: the same message on Wayland and X11. That it was this on Windows too is likely, not proven.
- **Choice:** `Start::Front` lets Qt read them before it looks. With that, the test passes with the two events in the queue.
- **It also asks for the focus only if the window doesn't have it.** On X11 `activateWindow()` on the active window made KWin send a `FocusOut`, and Qt had no focus window from then on. It was so before too, unseen, as nothing looked. Whether that can happen to users, on a real X11 desktop, is not known.
- **For users** nothing changes: an editor closes when its window loses the focus, as in any Qt program.

## 109. Delete in the tree removes only what is marked there, also in a closed folder (2026-12-27, part 8, Task 6)

- **Question:** after a click on a lock, or a click with Ctrl, something can be selected that has no row: a point picked on the map, or an object that the search has hidden (decision 90). Does Delete in the tree remove it too?
- **Options:** yes, as it is selected; no, and refuse to delete anything; no, and drop it from the selection first.
- **Choice:** the third one. If no row is marked, Delete does nothing. On the map Delete works as before, on all that is selected.
- **Reason:** nobody should lose something that has no row in the tree and so can't be seen as selected there.
- **Cost:** in that case there are two steps, "Change Selection" and "Clear". One undo brings back all that was deleted; the second one the point's selection. It is rare, and one step would need a second version of `WED_DoClear`.
- **A marked row in a closed folder is deleted too,** though nobody sees it in the tree at that moment. The old hierarchy did so. Qt keeps such a row selected, the map shows it as selected, and Clear, Duplicate and Group act on it as well. The folder stays closed, also after an undo.
- **Also:** only Delete and Backspace alone count. With Shift, Ctrl or Alt, or as the repeat of a key that is held down, they do nothing: a name's editor passes on what it can't use, such as Alt+Delete, and a held key may have begun in a text.
- **Afterwards** the row that takes the place of the deleted one is current but not selected: the arrow keys go on from there, and a second Delete removes nothing.
- **Reverse:** `DeleteMarked` in `WED_HierarchyPanel.qt.cpp`; for the current row, `nearest` in `Update`.

## 110. A lock or an eye is one click, whatever is selected (2026-12-27, part 8, Task 6)

- **Choice:** the first click toggles, also in a row that isn't selected, and a second quick click toggles back. With Ctrl or Alt all selected objects get what the clicked one gets, and the clicked one itself doesn't change unless it is selected. If nothing is selected, only the clicked one changes.
- **Rings** of polygons are never locked or hidden, also if they were picked on the map.
- **No undo step** if everything has that value already.
- **If a click on an icon ends the edit of a name that shows a question,** the icon still toggles after the answer (decision 99).
- **Reverse:** `Toggle` in `WED_HierarchyPanel.qt.cpp`.

## 111. A press on a row drags, and a selection is drawn from the empty area (2026-12-27, part 8, Task 7)

- **Question:** pressing on a row and moving could draw a selection, as until now in the new tree, or drag the row.
- **Choice:** Qt's default for a view with drags: from any row it drags, and what is marked goes with it. From the empty area below the rows it draws a selection. Shift and Ctrl with clicks select as before.
- **Only the left button.** Qt drags with any, so a right click that slips a little would move objects instead of opening the menu.
- **Cost:** in a tree that fills the panel there is no empty area below the rows.
- **Reverse:** `setDragDropMode` in `WED_HierarchyPanel.qt.cpp`; without it there is no drag at all.

## 112. A drag moves what the tree marks, and nothing else (2026-12-27, part 8, Task 7)

- **Question:** as for Delete (109): something can be selected that has no row. `WED_DoMoveSelectionTo` would move that too, or refuse everything because of it.
- **Choice:** it leaves the selection when the drag starts. If the drag is cancelled, the selection stays like that, as after a click.
- **Cost:** a step "Change Selection" before the "Reorder", if the selection changes. One undo brings all objects back to their places.
- **A drop where the things are already** makes no step.
- **During a search** drops work: a thing goes directly behind the row above the line, so hidden ones may come after it. The old pane allowed that only without a filter on classes, which WED never has.
- **Reverse:** `HierarchyView::startDrag`; for the second point `there` in `WED_HierarchyPanel::Drop`.

## 113. Taken back: what a drag in the tree looks like (2026-12-27, part 8, Task 7)

- **Taken back on 2026-12-31:** Qt draws the marked rows under the mouse, and leaves its line at the last place that was allowed. That needs no code of ours. The rows can cover the line: a loss of comfort, and the maintainer wants Qt's defaults where they will do. What still holds: under the line of an open folder means "as its first child", since that is where the line is drawn.
- **Question:** Qt shows the marked rows in full width under the mouse. On screenshots they covered the line that shows where the drop goes, and the names round it.
- **Options:** leave it; no picture; a small one beside the mouse.
- **Choice:** the third one: the name, or "3 objects", in the colors of the selection, below and to the right of the mouse. The line is Qt's.
- **The line is hidden where a drop is refused.** Qt would leave it at the last place that was allowed.
- **Under the line of an open folder** means "as its first child", since that is where the line is drawn. Qt's own answer is "behind the folder".
- **Cost:** `startDrag` is our own code, about 25 lines with the picture.
- **Reverse:** call `QTreeView::startDrag` instead of the lines with `QDrag`, and remove `DragPicture`.

## 114. A closed folder opens when a drag waits over it (2026-12-27, part 8, Task 6, fix round 1)

- **Choice:** after 0.7 seconds without a move. It stays open, also if the drag is cancelled, and counts as opened by the user.
- **Not with Qt's own `setAutoExpandDelay`:** tried with a real mouse on Wayland, the folder stays closed. Qt asks `QCursor` for the place when the time is up, and on Wayland that isn't told about the moves of a drag. So `HierarchyView` has a timer of its own that remembers the place, about 10 lines.
- **Reverse:** `mOpenTimer` in `WED_HierarchyPanel.qt.cpp`. Once Qt does it right on Wayland, `setAutoExpandDelay(700)` is enough.

## 115. After a drop into a closed folder that folder opens (2026-12-27, part 8, Task 6, fix round 1)

- **Question:** what is dropped on a closed folder is no longer in the tree then. With a slip of the mouse onto a folder an object seems to vanish.
- **Choice:** the folder opens and stays open, and the tree scrolls until one of the moved rows is in view. A drop under the line of a closed folder goes behind it and opens nothing.
- **During a search** all folders are open already. When it ends, the folders above what is selected open anyway.
- **Undo** puts the objects back and leaves the folder open: which folders are open is no part of an undo step.
- **Reverse:** `expand` and `Reveal` in `WED_HierarchyPanel::Drop`.

## 116. A Gateway import gives back its groups, and the window closes them (2026-12-27, part 8, Task 8)

- **Question:** the import closes the groups it makes, so that a large airport doesn't fill the tree. It did that in the old pane, which is gone.
- **Options:** give the import the new panel, and call `Close` inside its command; let it return the groups.
- **Choice:** it returns their IDs. The dialog calls a function of the window, which closes them and zooms the map. So the import knows neither the map nor a panel.
- **`Close` also works before the command ends,** when the tree has no rows for the groups yet.
- **They are closed in the file too.** Since the new panel stores the closed folders, those of an import were not.
- **Undo** doesn't open anything: the groups are gone then, and only what exists is stored.
- **Reverse:** `WED_ImportGatewayPacks` and `case wed_ImportGateway` in `WED_DocumentWindow.cpp`.

## 117. The place of the splitter above the properties is only kept for older versions (2026-12-27, part 8, Task 8)

**Changed by 174:** the properties get this share of the height again, in a document from an older version.

- **Question:** `window/prop_split` places nothing any more. An older WED that opens the file still uses it.
- **Choice:** it is written as it was read, as `main_split` and `prev_split` are. In a window that is now too low for it, 100 pixels are left above it, so that an older version shows both panes.
- **Restore Frames** no longer sets it: that is about what this window shows.
- **Before,** it was scaled when the window was larger or smaller than the screen allows. Now it isn't, as nobody sees it here.
- **Reverse:** `OldSplit(mStoredSplit[2], ...)` in `WED_DocumentWindow.cpp`.

## 118. The properties have the whole height at the right (2026-12-27, part 8, Task 8)

**Replaced by 174:** the hierarchy is above them.

- **Choice:** the tabs of the properties take the room of the old hierarchy. The width stays, and so does its default, a third of the window.
- **Looked at** in light and dark, in small and large windows, with the pictures from before beside them.
- **Cost:** with few properties much of the column is empty. The properties are to become a panel themselves.

## 119. After an alert that a click in a panel has brought, the focus stays where Qt has it (2026-12-27, part 8, Task 8)

- **Question:** a click in a panel ends an edit in WED's own panes. That can ask something (the name of a runway in use), and the focus can be on the map after it. WED's focus went to the panel all the same.
- **Choice:** the panel takes WED's focus only if Qt's is still in it, or if the program has none at all, as then it comes back to the panel.
- **Reverse:** the last lines of `GUI_QtFocus::FocusMoved`.

## 120. Files of objects that can't be read are remembered (2026-12-27, part 8, Task 8)

- **Question:** a missing or damaged object file was looked for at each redraw. With 50 000 objects of one missing file a redraw took 10 s.
- **Choice:** `WED_ResourceMgr` remembers them with size and time, as it did for rasters. It reads one again if it has changed, or if it is there and could not even be opened.
- **A file that is added or finished later** shows at the next redraw (fix round 1). Size and time are those from before the read, so a file that is finished meanwhile counts as changed.
- **On Linux** it can also be added in other upper and lower case, as the readers correct that. To see it WED must read folders, so each missing file has its turn once a second, and with very many of them later: at most
  3 ms in 30 go into it. With 1000 different missing files a redraw takes the same time as without (13 and 12 ms on average), and all are found within about 4 seconds.
- **Rasters:** a missing one was looked for at each redraw, now in turns too. Its name is corrected as well, which it wasn't.
- **Cost:** each use still asks the disk for size and time: about 280 ms for 50 000 objects in view.
- **Reverse:** `bad_files_t` in `WED_ResourceMgr`.

## 121. What of the old hierarchy's code goes, and what waits for part 9 (2026-12-27, part 8, Task 9)

**What waited is gone,** also the header provider, see 270.

- **Question:** the property tabs use the same table classes as the old hierarchy did.
- **Options:** only what the plan names; everything no property tab can reach; or that, but without taking branches apart in a file that part 9 deletes.
- **Choice:** the last. Beyond the plan's list went: `PositionHeaderPane`, `DoDragAndDrop` of panes and windows with its callback types, `ci_string` with `STLUtils.cpp`, `WED_PropertyTableHeader`,
  and the test `ownDragReachesPanes`.
- **Stays:** `GUI_TextTableHeaderProvider` and `GUI_HeaderContent`, although the plan wants them gone: the names at the left of the property tabs come through them. The provider's functions for drops
  and for opening rows, as `GUI_TextTable` calls them; they answer "nothing". `XWin::StartDrag`, which now only the tests of the window layer call.
- **Cost:** two small changes in the property tabs. A press on a value that moves away started a drag that only the old hierarchy took; now it does nothing. (At first it moved the splitter between map and
  properties, as nobody took the press; fix round 1.) In moderator mode an arrow key there no longer zooms the map, nor switches it between ATC and selection mode; a selection in the hierarchy panel does both.
- **Reverse:** revert the commit `The old hierarchy's code is gone`.

## 122. A quick drag can be lost while the desktop stalls on Wayland (2026-12-27, part 8, Task 9)

- **Question:** the test with a real mouse failed on busy machines. Can that happen to a user?
- **Found** in the protocol's log: WED starts the drag in time. The compositor was busy for 0.2 to 0.9 s and then handled start, moves and release in one go, so it cancelled the drop before it had read
  WED's answer that it would take it.
- **Choice:** only the test changed; it waits for the compositor before it lets go, up to 30 s. So it can't tell any more whether the whole drag is slow. It does limit WED's own part: from the
  move that starts the drag until it begins, WED may work for 0.2 s (it takes less than 1 ms). A limit from the press on failed on a busy machine: redraws in between count too.
- **Cost:** a user whose desktop hangs for that moment sees a quick drag do nothing. The row is selected, the document is unchanged.

## 123. The MCP server's keys go to the panel that has the focus (2026-12-28, part 8, Task 10)

- **Question:** `key` only reached WED's own panes. What does it do after a click in a Qt panel?
- **Choice:** what a real key does: the widget with the focus gets it. So "m" after a click in a panel no longer picks a map tool, until a click on the canvas.
- **Shortcuts of the menus** work there as well, as Qt looks for them first when a program sends a key. On the canvas they don't, as before. Not chosen: to hold them back, as Ctrl+A would then select
  what no user can select in the tree. A shortcut can close the document, so the reply looks it up again.
- **Only in the active window** (fix round 1): Qt runs the shortcut of the window that is active, so Ctrl+W for a document behind another one closed the other. Keys with Ctrl are refused then; other keys go to the document that was named.
- **On the Mac** they should work as well, by Qt's source. Not tried.
- **Refused:** a letter with Alt. It opens a menu of the menu bar on Linux and Windows, and then the server answers "busy" until somebody closes it. With Ctrl as well it is AltGr for Qt, which types the letter. And boxes with a list, as for clicks.
- **`handled`** is Qt's answer. It is false for Return in a text field, although that saves the name; the article says so.
- **Reverse:** the part for `KeyPanel` in `key` in `WED_MCPToolsMap.cpp`.

## 124. The world has no row (2026-12-28, part 8; its cost changed by 130)

- **Question:** the old table showed "world" as its first line. It could be neither renamed, locked nor dragged.
- **Options:** show it; make it the invisible root of the tree, as other programs do.
- **Choice:** the invisible root. That saves a row and an indent.
- **Cost:** nothing in the tree stands for the world, so one can't drop on it. To get something out of an airport one drops it at the upper edge of a row at the top level (130).
- **Reverse:** `Collect` in `WED_HierarchyModel.qt.cpp` leaves the world out (`parent` is 0 there).

## 125. The tree is a snapshot of IDs that is filled again as a whole (2026-12-28, part 8)

- **Question:** how does Qt's model follow a document that changes first and tells it afterwards?
- **Options:** the model asks the document's tree itself; a `QStandardItemModel`, as in the library; a snapshot with exact signals for rows that come and go; a snapshot and a reset.
- **Choice:** the last. After a change the IDs are read again and compared, and the model is reset only if they differ. Names and icons are asked from the document each time.
- **Reason:** WED tells of a change only after the command, and of an aborted one not at all, so with the first way Qt would see numbers that contradict each other. The second needs an item for each of 50 000 objects and copies of their names.
  With exact signals the view stayed in its editing state for good when the edited row went away, and with everything selected it took 130 ms instead of 15.
- **Cost:** open folders, the current row and the place have to be put back after a reset (`Update`), and an open editor closes. Names that are being typed are saved before.
- **Reverse:** `WED_HierarchyModel::Fill`.

## 126. Taxi signs, and one name for many objects, only in the Selection tab (2026-12-28, part 8)

**The signs are back in the tree, see 290.** One name for many objects stays in the table.

- **Question:** what did the old table's name cell do that Qt's text field doesn't?
- **Options:** build it again; leave it to the Selection tab, which still does it.
- **Choice:** the tab. The tree shows a sign's text as it is stored, without its picture, and it can't be edited there. Ctrl or Alt with Return or Tab no longer gives the name to all selected objects.
- **Reason:** a sign needs its own editor, which is still an old one. It comes back with the properties in part 9, as a Qt widget.
- **Reverse:** a delegate in `HierarchyView`. For signs that was done, see 290.

## 127. The search in the hierarchy finds only what has a row (2026-12-28, part 8)

- **Question:** the old search also looked at the points inside polygons and lines.
- **Choice:** only things with a row are looked at: their name, their resource, and what a line or taxiway has everywhere.
- **Cost:** a line is no longer found by a marking that only some of its points have.
- **Reason:** a point has no row, so a hit there can't be shown.
- **Reverse:** `Matches` in `WED_HierarchyModel.qt.cpp`: for lines, ask their points too.

## 128. Expand All and Collapse All are a context menu (2026-12-28, part 8)

- **Question:** the old table did that with Alt and the arrows or the triangle, half broken and written nowhere.
- **Choice:** the right mouse button in the tree shows both. They count for the whole tree. `*` opens all below the current row, as Qt has it.
- **Reverse:** the two actions in the constructor of `WED_HierarchyPanel`.

## 129. On X11 a floating panel is left alone when its document opens (2026-12-28, part 8, Task 11)

- **Question:** with a floating panel the screen showed nothing after a document was opened, 17 of 18 times, while its button said "shown".
- **Found:** `XWinQtImpl::ShowWindow` hides such a panel and shows it again, as on Wayland it would else be behind the window. On X11 that comes before KWin has dealt with the first showing, and KWin then doesn't show it at all.
- **Choice:** not on X11. There a panel belongs to its window from the start. 18 of 18 times it is there now, in front and at its old place.
- **Not tried:** other window managers than KWin. The test sees only that WED no longer does it, as Qt and X11 take the panel for shown either way.
- **Reverse:** `x11` in `XWinQtImpl::ShowWindow`.

## 130. A drop takes nothing out of its airport by a slip (2026-12-28, part 8, final review)

- **Question:** a drop below the last row, or in the lower 3 pixels of a closed airport, put scenery into the world. Nobody sees that, and a later upload of the airport to the Gateway misses it.
- **Options:** leave it, as one undo brings it back; ask; refuse it.
- **Choice:** refused, with no line and the "forbidden" mouse picture, below the last row and at the lower edge of a row that is in no airport, if anything that is dragged is in an airport. That counts for an airport in a group too. What is in no airport moves freely, and so does an airport itself.
- **Into another airport,** between its rows or into its folders, all can be dropped: nobody does that by a slip.
- **The way out on purpose** is the upper edge of a row that is in no airport, such as the airport's own, or a folder there. No command does only that. Group does it if something outside is selected as well.
- **Cost:** the place below an airport is reached in two drags: out at its upper edge, then down.
- **Reverse:** the line with `IsInAirport` in `DropTarget` in `WED_HierarchyPanel.qt.cpp`.

## 131. In a search only what is found can be selected (2026-12-28, part 8, final review)

- **Question:** a folder is listed for a child that the search has found. A click with Shift from that child to the folder selected both, and Delete then removed all else in the folder too, which the search hides.
- **Options:** ask before; delete only what is listed; make such a folder not selectable.
- **Choice:** the last one, Qt's own `ItemIsSelectable`. It counts for all that the tree itself does with what is marked: the key Delete, drags, locks with Ctrl. A click on such a folder selects nothing.
- **Menu commands** act on what the document has selected, as always. So `Edit > Clear` during a search also removes such a folder if it was selected before, with all in it.
- **What stays possible:** open and close it, drop into it, rename it, click on its own lock or eye. These act on the folder that one points at.
- **It is selected in the document already:** it stays so, but the tree doesn't mark it, as with all that it can't show (90, 109). When the search ends it is marked again.
- **A folder that is found itself** is like any other: Delete removes it with all that is in it, also what the search hides.
- **Look:** the color of the names at 60 %. Not Qt's color for disabled text: in KDE's dark theme that can hardly be read (contrast 2.6 to 1).
- **Reverse:** `hit` in `WED_HierarchyModel.qt.cpp`.

## 132. Taken back: a held key makes one undo step, at its release (2026-12-28, part 8, final review)

- **Taken back on 2026-12-31:** each row that the key passes is told to the document at once, and `JoinWalk` (280) makes one step of them. It came after this decision.
- **Question:** each row that an arrow key passes was a step "Change Selection", so a few seconds of a held key pushed all real edits out of the 100 steps that WED keeps. The old pane did the same.
- **Choice:** as with the mouse (96): the tree marks, and the document hears of it once, when the key goes up, or at the next other key, a click, or when the tree loses the focus.
- **Cost:** the map shows the new selection only at the release, also for a single press; that is some 0.1 s later.
- **Left:** many single presses are still a step each (punch list).
- **Reverse:** `mKeyHeld` in `HierarchyView`.

## 133. F2 opens the folders that the current row is in (2026-12-28, part 8, final review)

- **Question:** the current row can be in a closed folder, after a pick on the map for one (92). F2 (Return on the Mac) then opened an editor without height: nobody saw it, and what was typed renamed the object.
- **Options:** do nothing; open the folders.
- **Choice:** open them and scroll there, as Qt does it for any row that becomes current.
- **Cost:** the folders stay open. 92 stays as it is: a pick alone opens nothing.
- **Reverse:** `edit` in `WED_EditView`, which the table of properties shares.

## 134. What a write to several objects skips (2026-12-28, part 9, Task 3)

- **Question:** the old "apply to all" looks only at the name and the kind of a property. It also writes what can't be edited or is hidden, and what has the value already.
- **Options:** the same; skip these.
- **Choice:** `WED_WriteProperty` skips them. The other objects get their value. It also refuses a set with more than one line where the property takes one, and a line or light of an unknown kind.
- **Reason:** what can't be edited in its own cell shouldn't change through another one. A taxiway whose sides have different lines has several in its value, and there is no telling which one the others should get.
- **The old table:** never writes several to each side. For such a property `AcceptEdit` takes only the one line that is highlighted in `WED_Line_Selector`; with several, that is the last one of the set.
- **One line on only some of the sides** is one line: it is written to the others, on all of their sides, as the old table does it when that line is chosen. But an object whose value is the same already, partly marked with that line too, stays as it is, and so does the source: an unchanged value changes nothing. Choosing the line from the list fills all sides of those as well.
- **Cost:** a caller that passes on the value of a taxiway with different lines gets false, and nothing tells the user yet. Choosing one line for all works.
- **Reverse:** `CleanSet` and the conditions in `WED_WriteProperty`.

## 135. "None" for a line or string from the library does nothing (2026-12-28, part 9, Task 3)

- **Question:** `= Airport Line` and `= Airport Light` offer "None". Their setters then read the first element of an empty set.
- **Options:** do nothing; empty the resource; no "None" in the list.
- **Choice:** nothing is changed, and there is no undo step. For lights too, which had the same fault.
- **Reason:** without a resource there is nothing left to draw or export, and that isn't what a choice of a line should do.
- **Reverse:** the first line in `SetNthProperty` of `WED_LinePlacement` and `WED_StringPlacement`.

## 136. A duplicate keeps the values that its original hides (2026-12-28, part 9, Task 3)

- **Question:** four classes gave no more than the name "." for a hidden property (elevation of an object on the ground, number of baggage cars, spelling and tiles of autogen).
  `CopyFrom` then used what the property before had left in memory, which happened to copy the value. With initial values in `PropertyInfo_t` it would be lost.
- **Options:** let it be lost; describe the property in full, then hide it.
- **Choice:** the second, so the value is copied as before, but no longer by chance. The old table now leaves hidden cells empty and doesn't write them.
- **Left as it was:** the decal of a `.pol` orthophoto, and what a route for trucks hides, say that they can't be edited, so `CopyFrom` skips them.
- **Reverse:** `GetNthPropertyInfo` in the four classes.

## 137. The right metadata key is tested with different keys, not with another order (2026-12-28, part 9, Task 3)

- **Question:** the brief wants two airports with the same keys in a different order. `AddMetaDataKey` sorts them, so WED itself never has that.
- **Options:** write such a file by hand; give the second airport one key more in front, so the same key has another number.
- **Choice:** the second. It fails if the number of one airport is used for the other.
- **Reverse:** `deletesTheRightKey`.

## 138. On the Mac `renameAsks` answers Qt's own box, not AppKit's (2026-12-28, part 8, Task 12)

- **Question:** which way can a test answer a question that comes while `QTest` handles a key? In AppKit's box no timer of Qt runs then, so the test hung.
- **Options:** `Qt::AA_DontUseNativeDialogs` for this test; send the key from a loop of `QEventLoop::exec`, where timers do run; skip these rows on the Mac.
- **Choice:** the first, only on the Mac and only for the rows with a real box.
- **Reason:** the rows are about what WED does while a box is open, and all 17 can run. What a user gets, AppKit's box out of a real event loop, has its own tests in `XWinQtTest`.
- **Not tested:** AppKit's box during the end of an edit in the tree. Also not a Cmd+S that is pressed while the question is still to come: a key in Qt's queue is never a shortcut on the Mac, so there the two rows "Return, then Ctrl+S" save right after the question.
- **Reverse:** the line with the attribute in `renameAsks`.

## 139. A write that begins while another one asks is refused (2026-12-28, part 9, Task 4)

- **Question:** the question about a runway's name comes with a command open, and its event loop runs. What if something calls `WED_WriteProperty` in there?
- **Options:** let it, which is a command inside a command: WED gives up both and stops with an error; make it a part of the open one; refuse it.
- **Choice:** refused, and it returns false. So "is writing" is a yes or no, not a count.
- **Reason:** the box blocks all windows, and no edit ends meanwhile, so nothing of the user's gets there. This is only the safe floor.
- **Reverse:** `sWriting` in the first line of `WED_WriteProperty`.

## 140. "Keep old" keeps the text, not WED's spelling of it (2026-12-28, part 9, Task 4)

- **Question:** "Keep old" stored the name from WED's list of runways. So "4/22" became "04/22", and "18" became "18/XXX", with an undo step.
- **Choice:** the text from before comes back, and there is no step. This is in `WED_Runway`, so it counts for the old table too, which still makes a step for it.
- **Reverse:** `old_name` in `WED_Runway::PropEditCallback`.

## 141. An empty "Smart Runway Rename" is committed, as before (2026-12-28, part 9, Task 4)

- **Question:** the runway starts that second command also if nothing refers to it. Then it stays empty, also in an airport with taxi routes: their hot zones are written back as they were, and equal values set nothing. An empty commit makes no step, but the document counts as changed even after an undo.
- **Options:** give it up; commit it; let the runway start it only if there is something to do.
- **Choice:** commit, as the old table does. From outside one can't see whether it is empty.
- **Cost:** after such a rename and an undo WED asks whether to save. Nothing is lost. The third option is in the punch list.
- **Reverse:** the last lines of `WED_WriteProperty`.

## 142. On the Mac a hidden window tells the system its place at once (2026-12-28, part 8, Task 12)

- **Question:** in CI on the Mac the 3D preview, never shown, was stored with 1024 x 768 of its constructor instead of the size WED had given it. A user with a stored place for it would lose that. Where is it fixed?
- **Reason for the fault, from Qt's source:** `QMenuBar` makes the system's window of a hidden one there (`createWinId` in `handleReparent`). `QWidget::setGeometry` on a hidden window doesn't tell that one, but what the system reports of it goes into the widget (`QWidgetWindow::handleResizeEvent`).
- **Options:** `XWin::MoveTo` also sets the geometry of the `QWindow`; no menu bar for the preview; store nothing for a window that was never shown.
- **Choice:** the first, only on the Mac. `GUI_Window::SetBounds` ends with `MoveTo`. On Wayland and X11 the other branch moves by the frame, and nothing makes the system's window so early.
- **Tested:** `hiddenWindowKeepsItsPlace` and `missingPositionIsStoredAsShown` pass on CI's Mac. The first report about a window is enough to bring the old size back, even if nothing has changed, as Qt compares it with the size that was asked for (`QGuiApplicationPrivate::processGeometryChangeEvent`). Which call of AppKit's sends it is not known.
- **Reverse:** the last statement of the Mac's branch in `XWin::MoveTo`.

## 143. The columns come from `WED_GetSelectionInOrder`, which walks the whole document (2026-12-28, part 9, Task 5)

- **Question:** the old table goes only into parents of selected things. Does the new model need that too?
- **Options:** a walk of its own; make `WED_GetSelectionInOrder` skip what holds nothing selected; use that as it is.
- **Choice:** the last one.
- **Reason:** with one object selected among 50 000 it takes 1.5 to 3 ms, and a redraw of the map with them 8 to 15 ms. That happens once after a change, never for each cell.
- **Reverse:** `WED_PropertyModel::Collect`.

## 144. A comma in a number is refused by the model (2026-12-28, part 9, Task 5)

- **Question:** for the C locale of Qt the comma separates thousands. What does the model do with "45,5" and "1,234"?
- **Options:** read it as a decimal point; let Qt read it, which makes 1234 of the second one; refuse it.
- **Choice:** refused, nothing is written. The editor makes a point of a comma while one types or pastes (Task 6), so none gets here.
- **Reason:** a value that is 1000 times too large is worse than one that isn't taken. "nan" and "inf", which Qt reads as numbers, are refused too.
- **Reverse:** `ReadValue` in `WED_PropertyModel.qt.cpp`.

## 145. The tool tips of the properties are made as HTML (2026-12-28, part 9, Task 5)

- **Question:** the tool tip is to be the full text. Qt takes a text that looks like HTML for HTML, and never breaks a long plain line.
- **Choice:** `WED_TextTip`, which the lists in the dialogs have used so far. It shows the text as it is, broken into lines. What `data` returns for `ToolTipRole` is thus not the bare text.
- **Reverse:** `WED_PropertyModel::data` and `headerData`.

## 146. A renderer that drops the first drawing is the test's matter, not WED's (2026-12-28, part 8, Task 12)

- **Question:** on CI's Mac the first picture of a new window has only the colour of the clear, once also the second. OpenGL reports no error, its state is right, and the next picture is too. Does WED draw again, or wait?
- **Options:** WED draws its first frame twice; the test accepts it only with that renderer; the test waits on all systems.
- **Choice:** the second. `captureIsLogicalSize` takes up to 3 more pictures, only at the first scale, if `GL_RENDERER` is "Apple Software Renderer", and prints how many. Everywhere else the first one must be right.
- **Reason:** no user has that renderer, and a window draws two more frames after its first one anyway (`XWinQtCanvas::event`). That the renderer is still compiling something is a guess.
- **Cost:** the MCP server's first screenshot of a new window can be empty there. Its article says so. Still to try on a real Mac: a screenshot right after the start.
- **Reverse:** `drops` in `captureIsLogicalSize`.

## 147. The current cell of the property table is a selected one (2026-12-28, part 9, Task 6)

- **Question:** the plan says `NoSelection`, and that the current cell can be seen. How?
- **Reason against it, from Qt's source:** without a selection `QAbstractItemView::keyPressEvent` moves the current cell only if the style allows that (`SH_ItemView_MovementWithoutUpdatingSelection`), and the Mac's says no. The arrow keys would be dead there. And Fusion draws only a faint frame round the current cell.
- **Options:** `SingleSelection`; `NoSelection` with keys and a colour of our own.
- **Choice:** the first. The selected cell is always the current one, and each style draws it as it draws selected things. Two overrides keep it so, else nothing shows where one is: `selectionCommand`, as Qt would deselect the cell at Ctrl+Space, and `currentChanged`, as Qt makes the first cell current without selecting it when Tab goes into the table.
- **Also:** a click on a check box makes its cell the current one. Qt doesn't do that, and then Space would change the box of another cell.
- **Not tested on a Mac.**
- **Reverse:** `setSelectionMode` in `WED_PropertyView`.

## 148. A click on a half checked Locked or Hidden sets the thing's own value (2026-12-28, part 9, Task 6)

- **Question:** half checked means that only a group above is locked or hidden. The plan says that such a box doesn't change. Rings of polygons can't be changed at all, but other things can have a value of their own.
- **Options:** refuse the click; set the thing's own value.
- **Choice:** the second: half checked, checked, half checked.
- **Reason:** the lock and the eye in the tree do the same, and so did the old table.
- **Reverse:** `can_edit` in `WED_ReadProperty`, for what is inherited.

## 149. The test for a still window allows no late frame, not on the Mac either (2026-12-28, part 8, Task 12)

- **Question:** `stillWindowDrawsNothing` waits for 700 ms without a frame and then wants one second without any. On CI's Mac a repaint can come late. Is one allowed there?
- **Options:** none; one on the Mac, if the second after it is empty.
- **Choice:** none, until a run on the Mac shows one.
- **Reason:** 700 ms is longer than a scroll bar waits before it fades (450 ms), so what is known is over by then. A limit of one frame alone would let pass what draws once a second.
- **Reverse:** in `stillWindowDrawsNothing`, with the second second. Not a higher limit.

## 150. An open field of the property table has its frame (2026-12-28, part 9, Task 6)

- **Question:** the plan says no frame. But the background of the field is that of every other row, so once something is typed only the caret shows that it is open.
- **Options:** none; the frame of `QLineEdit`; a line of our own in the colour of the selection. All three were looked at in light and dark.
- **Choice:** the frame. Fusion draws it in the colour of the selection while the field has the focus.
- **Reason:** the field stays visible while one types. It is what a plain `QLineEdit` has, so it needs no code and each style has its own. It is not Qt's default for editors in a table: `SH_ItemView_DrawDelegateFrame` is 0 in the common style and the Mac's, and only 1 in that of Windows Vista. The boxes for choices have their frame too. The row is high enough, and with Fusion the text stands where the values above and below begin.
- **Not seen on a Mac or on Windows.**
- **Reverse:** `setFrame(false)` in `WED_PropertyDelegate::MakeEditor`.

## 151. A value whose edit ends while something else is being written is saved right after that (2026-12-28, part 9, Task 7)

- **Question:** the name of a runway can ask, and until that is answered nothing else can be written (139). If an editor of another view loses the focus to that question, its value is refused. What becomes of the text?
- **Options:** the editor stays open, without the focus; it is dropped; it is saved after the write.
- **Choice:** the last one. It becomes a step of its own, after that of the runway, and before any view is filled again.
- **Reason:** losing the focus saves, everywhere else. An open editor without the focus would be closed without a word by the next reset.
- **Reverse:** `commitData` in `WED_EditView`, and `first` of `WED_AfterWriting`.

## 152. The pictures of taxiway lines have a grey plate in every theme (2026-12-28, part 9, Task 8)

- **Question:** the lines are white, yellow and black on a clear background. White ones can't be seen on a light table, and the black edges not on a dark one. The plan wants no fixed colours.
- **Options:** the plain picture; a plate in a colour of the palette; a plate in the grey of pavement.
- **Choice:** the last one, one grey (112) for light and dark. It is a picture of paint on pavement, so its colours belong to the thing and not to the theme.
- **Also:** in a marked row the picture keeps its colours. Qt mixes in the colour of the selection, and yellow lines turned green.
- **Reverse:** `kPavement` and `KeepColors` in `WED_PropertyDelegate.qt.cpp`.

## 153. What opens and closes the list of a choice (2026-12-28, part 9, Task 8)

- **Question:** when does the list open, and when does the edit end?
- **Choice:** a click, F2, Space or a letter opens the list, as the old table did at a click. Tab only goes to the box, else a walk through the table would be one of lists. A choice from the list saves at once. A list that is closed without one ends the edit.
- **But:** arrow keys and letters on the closed box only change what it shows, and that is saved like a typed text: by Return, Tab and a click elsewhere, not by Escape. Such a box stays open when its list is closed, so the change isn't lost.
- **The letter that opens a list is dropped,** as it would change the choice before one sees the list. The next ones search in it.
- **Alt+Down and F4 close an open list without a choice.** In Qt they pick what is marked, and with the Alt that went to all selected objects.
- **No animation on Windows:** its styles roll the list out in 150 ms, and keys pressed in that time would change the choice unseen. So this list is there at once. Since 157 all of them are.
- **Not Qt's default:** the wheel over an open box scrolls the table. Qt would change the value without a click.
- **Not tested on a Mac.** On Windows it was, see 157 and 161.
- **Reverse:** `ChoiceBox`, and `edit` and `Clicked` of `WED_PropertyView`.

## 154. Tab doesn't ask for a file (2026-12-28, part 9, Task 8)

- **Question:** a file has a dialog and no editor in the cell. Which ways to begin an edit open it?
- **Choice:** a click, F2, Space and a letter. Tab only comes by, and the cell is the current one then. A held key asks once.
- **Reason:** a dialog that comes up at Tab stops everybody who only goes through the table.
- **Reverse:** `edit` of `WED_PropertyView`.

## 155. A taxiway with a line on only some of its sides has none chosen (2026-12-28, part 9, Task 8)

- **Question:** the cell shows the lines of all sides. What does the box show if they differ, or if some sides have none?
- **Options:** the first line; none.
- **Choice:** none. The box shows the names of what is there, in the pale colour of a placeholder, and each entry can be picked. It is then set on all sides, as in the old table.
- **Reason:** with the first line shown as the choice, picking it would be no change, and nobody could put it on all sides.
- **Reverse:** `SetEditor`, for `prop_EnumSet`.

## 156. With Ctrl+Tab only what was changed goes to all (2026-12-28, part 9, Task 7)

- **Question:** the plan lets Ctrl or Alt with Return and with Tab write to all columns, also from an untouched field. But Tab goes on to the next field. A held Ctrl+Tab, or one pressed too often, then gives every further property of all selected objects the value of one.
- **Options:** as planned; Tab never writes to all; with Tab only what was changed.
- **Choice:** the last one, for Shift+Tab too. An untouched value is copied to all by Ctrl or Alt with Return (Enter), or by choosing it again in an open list. A repeat of a held key does nothing with Ctrl or Alt, and none of Return does.
- **Corrected (fix round of Task 9): not with Alt+Tab,** in no editor. It belongs to the desktop, but on X11 an open popup gets all keys, so a change of program wrote the value to all. It now ends the edit as that change does: saved for the one object, and no other cell opens. An open list closes without a choice. Ctrl+Tab stays, and so does Alt+Return.
- **On the Mac no Tab is "for all":** Option+Tab is left out as Alt+Tab is, and Cmd+Tab never comes to a program. Return with Cmd or Option is.
- **Also:** Ctrl and Alt together don't count. Windows sends AltGr as both, and it is easily still down after an "@".
- **Not covered, on the Mac:** Option alone types characters there, such as "@" on some keyboards. If it is still down at Return, the value goes to all. Alt+Return is the key of the old WED, so it stays; one undo takes it back.
- **To try on a Mac:** type "@" with Option in a text with two objects selected, and press Return at once.
- **Reverse:** `eventFilter` and `IsForAll` in `WED_PropertyDelegate.qt.cpp`.

## 157. No list of a combo box rolls out on Windows (2026-12-28, fixes for Windows)

- **Question:** the styles of Windows roll a list out in 150 ms. Until then it is no popup, so a click goes to the map behind it, and Qt gives the release to the list. The box of the property table was without it already (153), the library's wasn't.
- **Options:** the same `showPopup` in each box; the effect off in `XQt_Init`.
- **Choice:** off for all, once.
- **Cost:** the user's setting of Windows for this one animation has no effect in our programs. Menus still follow theirs.
- **Reverse:** `setEffectEnabled` in `XQt_Init`.

## 158. Only docked panels hear of a change between light and dark (2026-12-28, fixes for Windows)

- **Question:** the float and close buttons of a docked panel kept the colour of the old theme, as Qt tells only windows of the change. Who gets a `StyleChange` then?
- **Options:** all widgets that are no windows; the docked panels.
- **Choice:** the docked panels, from their window. A `StyleChange` makes lists and open editors lay out again, and nothing else was seen to keep an old colour.
- **Cost:** the ">>" of a strip that is too short for its buttons can keep the old colour. By Qt's source a `StyleChange` wouldn't help there; not tried.
- **Reverse:** `ThemeChange` in `XWinQtImpl::event`.

## 159. A maximized document window opens maximized again (2026-12-28, fixes for Windows)

- **Question:** only place and size were stored, and a stored size means a normal window (decision 21). So each new document, which opens maximized, came back as a normal one.
- **Options:** the document preference `window/maximized` beside the size of the maximized window; the same with the size of the normal window; both sizes.
- **Choice:** the first. Always written, as 0 or 1. If a file has a size of its own, the flag is read from that file only, else a file of an older version would get the flag of the last document.
- **Reason:** the splitters and the panels are stored for the size of the window as it was. With the normal size, a wide property pane would be cut off or need numbers of its own.
- **Cost:** "restore down" after opening gives a window about as large as the screen, as such a file has opened until now. The normal size is forgotten, as before.
  And a window that KWin on X11 has maximized by itself (21) is stored as maximized, so it also opens so on a larger screen.
- **`doc/xml_compatibility` stays at 205:** it is one more `<pref>`, no class, property or enum. Older versions keep a preference that they don't know, and lose nothing.
- **Changed by 164:** a full screen counts too, and a smaller screen doesn't change the stored size.
- **Reverse:** `window/maximized` in `WED_DocumentWindow.cpp`.

## 160. Several choices: when their popup closes, and who gets them (2026-12-28, part 9, Task 9)

- **Question:** the old menu closed at each tick, and each was a step. Now one ticks in a popup that stays open. What does each way to close it do?
- **Choice:** every one but Escape saves for this one object: Return, Tab, a click outside or on the cell, another program, and Alt+Down or F4. That is one undo step. Alt+Down and F4 save here though they drop the choice in a list (153): what is ticked was done on purpose, a marked row wasn't.
- **For all selected objects** only Ctrl or Alt with Return, and Ctrl with Tab if a tick was changed, as in 156. Alt+Tab, if it comes to WED at all, is a change of program: saved for this one. A Ctrl or Alt that is down at a click or when the keyboard goes counts for nothing, nor does one at a tick.
- **"For all" writes the whole set.** With A = Objects and B = Facades, a tick on Forests in A and Ctrl+Return, both have Objects and Forests, and **B has lost Facades**. The old WED did the same at each tick with Ctrl, and so does every other property. One undo brings it back. Not chosen: to give the others only what was changed. Then the same key would make them equal without a tick, and not with one.
- **What the list doesn't have stays,** for the object whose popup it is. No property has such values now.
- **A click on the box ticks it,** or Space. At first a click anywhere in the row did; taken back on 2026-12-31, as Qt's list does without code of ours. Two quick clicks tick once, also by Qt.
- **Tab opens the popup too,** unlike the list of a choice (153): closed, it would be an editor that shows and takes nothing.
- **The line round the popup** has the colour of a placeholder text. The one of the style couldn't be seen in dark mode.
- **To try on Windows and a Mac:** a click on the cell while its popup is open, a double click on the cell, and Alt+Tab with something ticked.
- **Reverse:** `WED_PopupEditor`, `TickList` and `MakeTicks` in `WED_PropertyDelegate.qt.cpp`.

## 161. Taken back: the second press of a double click doesn't close a list (2026-12-28, fixes for Windows)

- **Taken back on 2026-12-31:** WED's combo boxes behave as those of Qt, and need no code for it (`WED_SecondClick`, 110 lines). The second click closes the list or the popup again. It picks nothing, also where the list covers the cell: Qt's box ignores a release that comes soon after the press that has opened it.
- **Except in the editor of a sign,** which can't shrink. Where the screen has too little room above and below, it covers the cell, and the second click presses what is there, a letter or a color. One sees it, and Escape drops it. Rare, and accepted. The popup for several choices shrinks and doesn't cover the cell.
- **Question:** with the styles of Windows a list opens below its cell. The second press of a double click is then beside the list, and Qt closes it, so list and box were gone again at once. Elsewhere the list can cover the cell, and stays.
- **Options:** open the list only after the double click time; ask the style to put the list over the cell; drop that press.
- **Choice:** the last one: a press on the box within the double click time after the click that opened the list does nothing, nor does its release. A later one closes the list, as in every combo box.
- **Changed after the review:** what counts is when the user has pressed, not when WED gets to it, which was too late on a slow machine. The popup for several choices has the same rule, and after F2 or Space there is none.
  A mouse that gives no times goes by when WED gets to it, as before: that of a remote control on KWin 5.24 has time 0.
- **Tried with real clicks** on KWin 6.8.4 (Wayland and X11) and 5.24.7 (Wayland), with Fusion and the style "Windows". A slow second click, after the double click time, picks what is under the mouse if the list covers the cell. That is another choice
  where the list had to move to fit on the screen, as with every box of Qt.
- **Reason:** the first makes every single click slow, the second changes how lists look on Windows.
- **Cost:** who wants to close the list with a second click has to wait for that time, half a second by default.
- **Changed again (part 9, Task 11):** not for the library's box. A plain `QComboBox` closes at a quick second click by design, and nothing is lost there. And the second press has to be near the first one, as for a double click of Qt.
- **Reverse:** `WED_SecondClick`.

## 162. An open field fills its cell in the property table (2026-12-28, fixes for Windows)

- **Question:** Qt puts a field where the text of the cell is. The style of Windows 11 moves that 6 pixels to the right in a table, to have room for its mark of the current row. So the field began there, with the mark on its left, but the boxes for choices fill the cell.
- **Options:** leave it, and let the test ask the style; fill the cell.
- **Choice:** fill the cell, for all editors.
- **Reason:** fields and boxes of a column begin at the same place, and it is so with all other styles that were tried. The text is 3 pixels left of the values above and below; before it was 3 pixels right of them. The mark is hidden while the field is open, but the field has its own line.
- **Tried without on 2026-12-31, and put back the same day.** Qt's default doesn't do: it gives an editor the place of the text, beside the picture. If the picture of a sign is as wide as its cell (13 letters are enough), that place has no width. The popup is anchored to it, and on Wayland KWin
  ends a program for an empty anchor, with all that isn't saved. By Qt's source there is a second reason on Windows: a click on the picture would be outside of the editor, so it would close the popup and open it again.
- **`WED_PopupEditor::Open` never passes on an empty anchor,** whatever the size of its cell. The tree needs that too: a sign so deep in groups that its indentation fills the panel has no width there either. Test: `wideSign`.
- **Reverse:** `updateEditorGeometry` in `WED_PropertyDelegate.qt.cpp`.

## 163. Tests that measure time switch accessibility off (2026-12-28, fixes for Windows)

- **Question:** on a computer with Windows "select (all are selected)" of `bigHierarchy` took 5.0 to 5.5 times the measure instead of 2.9. Half of it was `QTreeView::selectionChanged`, which with accessibility on makes a list of all selected indexes and takes the first. Windows turns that on when any program asks for our windows, with no screen reader running. What to do?
- **Options:** a higher limit; the same work in the measure; keep Qt from it in the tree of WED; switch accessibility off while the test measures.
- **Choice:** the last one, in `Timing`, for all tests that use it. It is put back at the end. The limits stay.
- **Reason:** a higher limit hides what gets slower elsewhere. To keep Qt from it would change what a screen reader hears, on all systems, for 27 ms with 50000 selected objects.
- **Cost:** the test doesn't see what accessibility costs. The user has these 27 ms, in about 60.
- **Reverse:** `NotAccessible` in `Timing` in `WEDQtTest.cpp`.

## 164. What a maximized window stores (2026-12-28, after the review of the fixes for Windows)

- **Question:** a file with a maximized window of a large screen got the size and the narrowed panes of a small one at the first save there. And the green button of a Mac gives a full screen, which isn't "maximized" for Qt.
- **Choice:** a maximized window keeps the stored size and place if it isn't wider than that and is still on the same screen. A full screen is stored as maximized, and opens so.
- **Reason:** it is as wide as it can be there, so the size says nothing about what the user wants on the large screen. Splitters that he moves count as before. A real full screen at opening would hide menus and other programs unasked.
- **Cost:** who makes a window smaller and then maximizes it finds the size of the file again, not that of the smaller one. That one was never stored for a maximized window.
- **Reverse:** `GUI_Window::GetBoundsToStore`, `XWin::IsMaximized`.

## 165. How the picture of a taxi sign is drawn (2026-12-28, part 9, Task 10)

- **Question:** the plan draws each glyph scaled. What about the seams between them, the back side, and a sign that is wider than its column?
- **Choice:** the sign is put together in the size of `taxi_sign.png` and scaled once, to whole logical pixels. The back follows the front after a gap, in the ratio that the old table had. It is as high as the text, as before, and keeps its colours in every theme and in a marked row. An empty sign shows its code.
- **Reason:** glyphs that are scaled one by one have edges at fractions of a pixel, and the background shines through. At scales like 150 % Qt can still move the picture by half a pixel.
- **Too wide:** it is cut off at the edge of the column, without "...". Making it smaller would make it unreadable. The tool tip has the code, and the column can be made wider.
- **Reverse:** `WED_SignPicture` in `WED_SignWidget.qt.cpp`; the height is in `WED_PropertyModel::data`.

## 166. The editor for taxi signs (2026-12-28, part 9, Task 11)

- **Question:** the plan has front and back to type in, the keys of the old editor, and a palette. Which color do typed letters get, how is the palette arranged, and what does a key do that opens the editor?
- **The color** is on four radio buttons that show it, with their key (Alt+Y, R, L, B) as a tool tip. At first they were flat tool buttons, but the one under the mouse looked like the chosen one. The old editor only had a colored caret, and those keys were nowhere to be read. Alt+R changes the color and types nothing; the old one also typed an R.
- **The palette** has 18 columns, sorted by color: yellow and red three rows each, location two, and one with the separator, the black digits and what has no color. So all rows are full. The old one had rows from 4 to 28 glyphs.
- **The caret starts at the end of the front,** not before the first glyph, so that one can go on writing, in the color that is there. A letter that opens the editor is typed there. In a text field such a letter replaces everything, as Qt marks it all; a sign is too much work for that.
  So is a letter that an input method hands over, and in a text field too, where Qt would drop one that wasn't composed first.
- **Home, End, Ctrl+A and Shift with a click** work as in a text field, as it looks like one. The old editor had none of them.
- **Only with the mouse,** as before: hazard, safety, critical, no-entry, and the I, II and III. No key has them.
- **What ends it** is as with several choices (160): all but Escape save, also a click elsewhere and F4. Alt+Down doesn't end it, it is an arrow.
- **Nothing is written if the sign says the same** as at first, even if WED would spell its code differently. "For all" with Return then copies the code as it is in the file.
- **No copy and paste of codes:** the old editor had none.
- **A long sign** scrolls with the caret, as a text field does. The old one had no scrolling.
- **Not from Qt:** the two fields. A text field of Qt can't show pictures with borders that depend on their neighbours. Frame, room and the caret's width and rhythm come from the style and the system.
- **To try on a Mac and on Windows:** Option and Alt with letters and arrows, "|" and "/" on a keyboard that has them on Option or AltGr, the number pad.
- **Reverse:** `WED_SignWidget`; the end and the first letter in `WED_PropertyDelegate.qt.cpp`.

## 167. The texture editor in Qt (2026-12-28, part 9, Task 12)

- **Question:** what ends a drag, during which an undo operation is open? What is behind the texture, and what does one see without a texture?
- **A drag ends** when the editor is hidden, loses the focus (also to a popup), gets blocked by a dialog, sees a move without the button, or by the other tool. What was dragged so far stays, as one step. The rest of it does nothing until the next press.
- **A second button ends it too,** and does nothing else. In the map and the tree it is ignored while the left one is down. Here the operation would stay open during that, and the plan's test wants it closed.
- **Behind the texture** is the dark grey of WED's panes, as before, also in a light theme: handles, lines and texts are light green and white. The map's own ground is black, so a dark texture would have no edge. The texture itself has the colors of its file.
- **Without a texture** the editor has the window's color and a hint: "Select a draped orthophoto", or "Can't load the texture of ..." with the resource. The old one was an empty grey.
- **Several orthophotos:** if the texture of the last one is missing, that of another one shows. The old one showed nothing then.
- **The view fits the texture** when the panel's size changes, until the user zooms or moves it.
- **The buttons of the tools** are flat, and only the active one has a frame: in dark mode the color of a pressed button hardly shows. The option of the tool is below them. At first it was only if the panel was too narrow; taken back on 2026-12-31, as that took code of ours (`ArrangeBar`).
- **As before:** a texture is drawn as a square, and handles outside 0 to 1 lie on its edge. A click on a corner no longer changes anything (169).
- **Reverse:** `WED_TextureEditor::Canvas`: `event` and `mousePressEvent` for the drag, `Draw` for the ground and the hint; `mFit` in `WED_TCE`.

## 168. Lists and fields of the property table on a Mac (2026-12-28, part 9)

- **Question:** the first run of the table on a Mac had 28 failures. What there is WED's own, and what is the Mac's way?
- **F4, Alt+Down and Alt+Tab on an open list** close it at the key press and not at the `ShortcutOverride`, on every system. Before, the Mac's style let the entry blink for 82 ms, as if it had been picked, and where the window keeps the keyboard the press would have opened the list again. That can only be so on the Mac and perhaps with some Wayland compositors, by Qt's source, and nobody has seen it. Still no choice (153).
- **Alt+Tab ends the edit also** if a key had changed the closed box before its list was opened: that value is saved, for one object. So it was before.
- **The library's list stays as Qt has it.** F4 and Alt+Down close it. It would open again only where the window gets the press and the list doesn't blink; seen on no system.
- **Up and Down in a text field** move the caret to the start or the end of the text on the Mac, and the edit goes on. On Windows and Linux they save and go to the next cell. That is Qt's default and what each text field on a Mac does. Nothing is lost: Return, Tab, a click, PageUp and PageDown save as elsewhere.
- **Reverse:** `ChoiceBox::IsNoChoice` in `WED_PropertyDelegate.qt.cpp`.

## 169. A press that moves nothing in the texture editor (2026-12-28, part 9, Task 12)

- **Question:** a click on a corner with the vertex tool, without a move, set the texture bounds to 0. If they didn't begin at 0, two of the four corners lost their place in the texture as well. What should a click do?
- **Nothing:** no step, no change, and the document isn't marked as changed. A drag still sets the bounds to 0, since it ends the automatic draping, but it moves only what is dragged.
- **Lost by that:** with "Snap To Grid", a mere click snapped a corner to the grid. Now it takes a drag, of a pixel at least.
- **A press that is ended before it moved anything,** by a command, another tool or a lost release, is taken back instead of committed, also on the map. There a normal click on a handle, and one on the empty map, still mark the document as changed ([punch list](../../bug-punch-list.md)).
- **Reverse:** the first line of the three `Controls...By` in `WED_TCEVertexTool.cpp`, and `mMoved` there and in `WED_HandleToolBase`. The change of `WED_DrapedOrthophoto::SetSubTexture` must stay.

## 170. "Click selects Subtexture" with a texture that has no parts (2026-12-29, part 9, Task 14)

- **Question:** with a `.pol` without `#subtex`, any click with the marquee tool set the texture bounds to 0 and -1, which mirrors the texture. The option is on by default. What should a click do?
- **Choice:** a click does nothing: no step, and the document isn't marked as changed. A drag of the inside moves the box, as if the option were off, and so does its handle in the middle. One that began beside the box does nothing, also where it crosses it. The other handles and the sides work as always. First the drag did nothing either, but then there was no sign why; there are no parts that it could mean.
- **Not chosen:** to take the whole texture, as a click beside all parts does with a `.pol` that has some. There one picks from a list; here it would throw away bounds that somebody has set, with one click.
- **Reverse:** `WED_TCEMarqueeTool::ControlsMoveBy`, the `return` for no `mSubBoxes`: `new_b = Bbox2(0,0,1,1)` for the whole texture, or `return` in all cases for no drag.

## 171. The properties panel (2026-12-29, part 9, Task 14)

- **Question:** what does the panel do where the plan leaves it open?
- **The rows in view stay** when another object is selected, also if the current cell is above or below them. One compares the same rows of one object after the other. Typing or F2 scrolls to the cell. If the new object doesn't have the property, no cell is the current one.
- **"Copy to All Selected Objects" is grey** for a value that can't be edited, for a taxiway with several lines, and for a line that WED has no name for. With one object the entry isn't there, and a menu without entries doesn't open.
- **The panel is at least as wide as the tools and options of the texture editor,** about 190 pixels at a normal text size, in every mode. Else "Click selects Subtexture" is cut off.
- **The mouse wheel over the tabs changes the mode,** except on the Mac, as Qt does it with all tabs. A trackpad scrolls the tabs instead.
- **With nothing selected** the table is empty, without a hint, as in the old tabs.
- **A number that isn't complete** ("-", or nothing) is dropped without a word when something ends the edit, and the old value is back. That is Qt's way, and there is no value to save.
- **Reverse:** `setAutoScroll` in `WED_PropertyPanel::Refill`; `CanCopy`; the layout of `WED_TextureEditor` for the least width. For another control than tabs: `MakeModes` and `SetShownMode` in `WED_PropertyPanel.qt.cpp`, nothing else knows it.

## 172. The properties panel takes the place of the old tabs (2026-12-29, part 9, Task 15)

**The sizes and Restore Frames are changed by 174.**

- **Question:** what becomes of the stored place of the last splitter, and of what the window did for it?
- **The width in the file** (`window/main_split2`) is where the panel starts for a user who has no stored layout. After that the layout of the panels counts, for all documents, as for the library and the hierarchy.
- **Layouts that are stored now are forgotten once** (`layout_version` 4), since the panel isn't in them.
- **All four splitters are still written for older versions,** so that their panes keep the size that they had. For three of them that is the number as it was read; `main_split2` is a place from the left, so it moves with the right edge of the window. A wider panel isn't written into them.
- **Restore Frames** brings the panels back to where they started, with the width from the file.
- **The side doesn't open by itself any more** when the mouse comes over very narrow properties. The panel has a least width, and can be closed and opened at the strip.
- **The library preview starts with two fifths of the height,** as it did in effect before: the window now has its size before the panels are made, and 300 pixels were too much of a low one. It is the height at opening that counts, so Restore Frames in a window that was made higher since gives the preview less than before: 198 pixels, not 300, if it opened 500 high.
- **Open:** a document without a stored size opens maximized, but its panels start from the 1024 x 768 before that. At 1920 the properties are 341 wide. Task 17 has it.
- **An open edit is saved before every command, also of the map,** except Undo and Redo, which drop it. The old table kept some edits open during a command.
- **Reverse:** `EndEdits`, `OldSplit` and the constructor in `WED_DocumentWindow.cpp`.

## 173. Typed values that aren't lost (2026-12-29, part 9, Task 16)

- **Question:** what saves a typed value where no command comes and nothing takes the focus?
- **The unit of length:** `WED_DocumentWindow::EndAllEdits` saves in all documents before it changes, so "30" is 30 of the unit that was shown when it was typed.
- **New rows in the hierarchy,** which only something like the MCP server makes while a name is being typed: the name is saved first and the tree filled just after that, as in the properties. The steps are the other change and then "Change Name".
- **A properties panel that is hidden** ends its open edit. Before, the ticks of a set whose popup was open waited in the hidden cell until the next command.
- **The MCP server** saves what is typed before it closes a document or exports its package. `validate` and `export_apt` don't, as they are marked read-only: they take the document as it is, and the typed text stays. `close_document` with `if_dirty: "fail"` counts a typed value as a change.
- **Ctrl+S and Ctrl+Z do nothing while a list, a set or a sign is open,** on Linux and Windows. That is Qt's: it gives shortcuts only to the popup. On the Mac the menu bar may get them (not tried); then the command ends the edit as usual. Nothing is lost: closing the popup saves, and the document asks before it closes. A shortcut that first closes the popup would be code against Qt.
- **The list of problems, Update Metadata, the two imports and the upload** end no edits themselves any more. The command or the loss of the focus has done it.
- **Reverse:** `EndAllEdits`, `WED_HierarchyPanel::SaveAndCatchUp`, `hideEvent` in `WED_PropertyPanel.qt.cpp`, and `EndEdits` in `src/WEDMCP`.

## 174. The hierarchy goes to the right, and one rule for the sizes of all panels (2026-12-29, part 9, Task 17)

**The rule for small windows, and placing the panels a second time, are gone since 360.**

- **Question:** how large are the panels in a new document, one from an old WED, and a small or large window?
- **Place:** the hierarchy is above the properties, as in the old window. This replaces 89. Layouts that are stored now are forgotten once (`layout_version` 5).
- **The width at the right comes from what is in there, not from the window:** all seven tabs can be read, and the table shows the names and two objects. That is about 480 pixels at a normal text size, also on a screen of 5120.
  The columns of the table start with 18 characters instead of 20, so that this fits at 1366 too.
- **The width in a file from an old WED has no say.** That was a third of its window, without anybody having chosen it: 853 at 2560, 1700 at 5120. It is still read and written for older versions. Its share of the height counts as it is.
- **A layout that the user has made wins,** as it is, if the window still has the size for it. Else Qt divides the room (360).
- **The layout is stored only if the user has changed the panels.** Else a document that was only looked at in a small window would make the panels narrow for all others. Other widths that they got with the size of the window don't count (360). If the user also changes something there, it is stored as it is; Restore Frames helps.
- **Restore Frames** gives the sizes for the window as it is now. This replaces what 172 says about it and about the preview, which has two fifths of the height again.
- **Panels that need more height than there is get less** and are cut off. Before, the window grew, and the file kept that as its height.
- **What an old version sees:** the four splitters as they were. A file without them gets the old defaults, and for the right side the width that the panel wants.
- **Reverse:** `WED_PropertyPanel::WantedWidth`, `XWinQtImpl::SizePanels`, `mPlacedPanels` in `WED_DocumentWindow`; for windows that grow, `setMinimumHeight` in `XWin::SetMinContentSize` and `constrain` in `XWin::AddPanel`; the place is the side in `WED_HierarchyPanel.qt.cpp`.

## 200. Which files RASTER_DATA may open (2026-12-28, old bugs in files)

- **Question:** `RASTER_DATA` in the text of a DSF names a file, and a text from the Gateway could name any on the disk. The punch list wanted no file for WED, and for DSFTool only names without a folder.
- **Choice:** none for WED. DSFTool opens every path, as before, but checks the size.
- **Reason:** WED throws the data away. DSFTool itself writes paths with folders, so `--text2dsf` could no longer read what `--dsf2text` wrote. There the user picks the text himself.
- **Cost:** a pack or a text whose raster file is missing now comes in, where the import failed before. DSFTool refuses more than 2^31 - 1 bytes; before, such a size wrapped round.
- **Reverse:** `in_cbs` at `RASTER_DATA` in `DSF2Text.cpp`.

## 201. Unknown forest fill modes and facade walls in a DSF (2026-12-28, old bugs in files)

- **Question:** a DSF can have a fill mode above 2 or a wall above 39. WED has no name for them, and crashed at the next save. Leave the item out, or give it another value?
- **Choice:** it stays, with the first choice: a forest becomes an area, and the wall at that point the first wall. The user is told how many forests and how many facades there were, apart from what was left out.
- **Reason:** the shape and all the rest are fine, and a well-formed DSF can have such a wall too. Leaving out a facade for one of its walls loses more.
- **Cost:** the number is lost, and the next export writes 0. To keep it would need a change of `earth.wed.xml`.
- **Reverse:** `ENUM_Import` in `BeginPolygon` and `EndPolygonWinding` of `WED_DSFImport.cpp`.

## 202. Rings with only one point in a DSF (2026-12-28, old bugs in files)

- **Question:** 60 of 7152 real DSFs have a polygon or a line with only one point, or with all points of a curve at one place. Older versions made an empty ring of the second kind, and Validate crashed on it. Keep it with one node?
- **Choice:** leave the ring out, and the whole item if it has no other. The user is told how many. Also for a forest of points, where one tree would make sense.
- **Reason:** validation refuses such a ring in every kind of item, and `WED_Repair` deletes it when the document is opened again, with an alert about corrupt contents.
- **Cost:** a forest with a single tree is lost at the import, not only at the next opening.
- **Reverse:** the two calls of `LogLostRing` in `WED_DSFImport.cpp`. The second is for autogen, whose rings can come in pieces of one point.

## 203. Saving a choice that WED has no name for (2026-12-28, old bugs in files)

- **Question:** a file of a newer WED can have a value that this one doesn't know. In memory it's -1, and Save crashed on it.
- **Choice** (by the Linux session, which coordinates): leave the value out, and name the object and the property, once until something changes. Refusing would keep the user from saving all other work.
- **Compatibility:** reading a file without the attribute gives the constructor's default, in every version. No new content, so `doc/xml_compatibility` stays. Known values are written as before.
- **Also:** the old table of properties crashed when it drew such a value. It shows nothing now.
- **Sets** (2026-12-29): a member that this WED doesn't know is dropped while reading, also from a bitfield. WED notes it, and the first save after that names the object and the property.
- **Cost:** the value of the newer WED is lost. The message says so before the scenery is closed.
- **Reverse:** `ToXML` of `WED_PropIntEnum` and `WED_PropIntEnumSet`; for sets `mNotRead` in `WED_Document`.

## 204. Saving a number that is not finite (2026-12-29, old bugs in files)

- **Question:** NaN and infinity can get into a document from an import. WED saved them as 40960. What should be in the file?
- **Choice:** as in 203: the value is left out, and the user hears which object and property that was. The message now says "no valid value" for both.
- **Compatibility:** reading gives the constructor's default, in every version. No new content, so `doc/xml_compatibility` stays. Numbers below 81920 are written byte for byte as before, larger ones were wrong.
- **Not done:** a file that already has a wrong number stays as it is. What the number was is lost.
- **Reverse:** `ToXML` of `WED_PropDoubleText`.

## 205. Numbers in a DSF that can't be right (2026-12-29, old bugs in files)

- **Question:** a DSF or its text can have NaN, 1e300 or a height of 5000000 m, and a text can have a command without its numbers. What becomes of the object, road, polygon or exclusion zone?
- **Choice:** the whole item is left out and counted once: "Some items could not be imported: 2 objects, 1 road." The log has the name of each, and the lines of a text that can't be read. (Until 2026-12-31 also line numbers and places.)
- **Limits:** the earth for places, and twice that for handles; 32768 for levels, 32 bits for nodes, 0 to 255 for subtypes of roads. A DSF can hold no more than that, and exporting a larger subtype ended in an assert.
  Heights have no limit there: 100 km either way. Headings come in up to a million degrees either way, as they did no harm before: from 0 to 360 as they are, others as the same direction in that range. Texture coordinates may be outside of 0 to 1: 65535 either way.
- **Reason:** a polygon without one of its corners, or a road without a curve, looks right at a glance and isn't.
- **Exclusion zones:** text behind the numbers is ignored, as before. Only after a "/" there must be another point.
- **Cost:** a forest with 200 points goes for one bad point. Before, a line that couldn't be read cost only that point, without a word. A facade's bad wall is still no reason to leave it out (201).
- **Reverse:** `IsPlace` and the functions behind it, and `UnusedLine`, in `WED_DSFImport.cpp`.

## 206. Saving writes a new file and puts it in place (2026-12-29, old bugs in files)

- **Question:** how should `earth.wed.xml` be replaced, so that a crash, a full disk or another program never costs a version? This replaces decision 60.
- **Choice:** the new file is written completely as `earth.wed.~wn`; the old one gets a second name, `earth.wed.~wo`; the new one replaces it in one step; then the second name replaces the backup.
- **Reason:** both files are complete at each moment, so nothing has to be put back after an error. Moving the old files away first leaves gaps, and in one of them two versions could be lost.
- **Disks without links** (FAT) get a copy instead, which needs room for a fourth file for a moment. If there is none, WED saves without a new backup and says so. **Disks that can't replace in one step:** the backup first, then two renames.
- **The file held by another program:** WED tries for a second, then refuses and names it. Before, WED wrote over it if the other program allowed that, without a backup.
- **Not renewed backup:** saved all the same, and the user hears it once until it works again. Refusing would keep them from saving.
- **Cost:** each save waits until the disk has the file. 61 MB took 0.61 s, before 0.57 s, on an SSD. A backup that is held all the time costs a second per save.
- **Reverse:** `PutInPlace` in `WED_Document.cpp`.

## 207. A folder where WED can't make files (2026-12-29, old bugs in files)

Decision 210 adds the file that WED may not replace.

- **Question:** the folder is read-only and `earth.wed.xml` isn't. WED wrote over the file, without a word and without a backup. Refuse, ask, or go on?
- **Choice** (by the Linux session, which coordinates): ask. "Cancel" is the default button, and the text says that a crash while writing costs the file. Without a user (MCP server) it's "Cancel".
- **Also:** everything is written to a temporary file first, so an error in WED or a full disk for that one is seen before the file is touched. After Cancel there is no second message.
- **Cost:** the question comes at each save there.
- **Reverse:** `WriteOverMainFile` in `WED_Document.cpp`.

## 208. The new file has the permissions of the old one (2026-12-29, old bugs in files)

- **Question:** the new file had the folder's usual permissions before. Keep those of `earth.wed.xml`?
- **Choice** (the first part by the Linux session): yes. Mac and Linux: mode, group, and owner if WED may; if the group can't be kept, it gets no more than everybody. Windows: an access list of the file's own, and the read-only attribute.
- **Read-only:** WED has always saved over such a file, as only the folder's permissions count for that. Now the file stays read-only. The backup isn't, on Windows, or an older WED couldn't replace it.
- **Access lists** (added for the Linux session's review): copied on the Mac too, with the extended attributes. If the group can't be kept, it gets no more than everybody.
  Not on Linux (changed 2026-12-31, as hardly anybody has them and it took 30 lines): there the group gets no more than everybody if the old file has a list, or a named user's rights would go to the whole group.
  If the folder has a list for new files, that one only counts if the old file has a list too. Else it's taken away, or more people could read the file than before.
- **Not after "Open backup":** the damaged file can be one without permission to read.
- **Reverse:** `FILE_copy_permissions` and `FILE_set_read_only` in `WED_Document.cpp`.

## 209. What a save that died leaves behind (2026-12-29, old bugs in files)

- **Question:** `earth.wed.~wn` can be complete and newer than `earth.wed.xml`. Offer it at the next opening?
- **Choice:** no. WED can't know whether it's complete, and nobody was told that it was saved. If it's incomplete, it stays for a day and goes after a save that worked. A complete one stays for good (changed the same day, see decision 215). Decision 215 adds that WED names it if `earth.wed.xml` can't be used.
- **Why a day:** another WED can be writing it now, on a network folder too, where clocks differ.
- **Only the new file:** the old one on its way to the backup is never cleaned up, see decision 211.
- **Reverse:** `delete_left_new_files` and `is_cut` in `WED_Document.cpp`.

## 210. WED may write to earth.wed.xml, but not replace it (2026-12-29, old bugs in files)

- **Question:** the folder takes new files, but `earth.wed.xml` may not be deleted or moved: permissions on Windows, a folder with the sticky bit on Linux. WED wrote over it before, without a word and
  without a backup. The first version of decision 206 refused each save, and left two files each time.
- **Choice:** the question of decision 207, with a text of its own. WED finds out before it makes any file. A file that another program holds is still refused: writing over it can harm both.
- **If there is no `earth.wed.xml` and the new file can't be renamed,** it's copied to the name. Nothing is there that could be lost. The new file can be left behind.
- **Cost:** the question comes at each save there. The MCP server can't save there, as it answers "Cancel".
- **Reverse:** `no_right` in `WED_Document::Save`, `FILE_may_replace` in `FileUtils.cpp`.

## 211. Names of the files that are only there while WED saves (2026-12-29, old bugs in files)

- **Question:** `earth.wed.saving.xml` was longer than `earth.wed.xml`, so WED couldn't save in folders with long names on Windows. And the old file had the same name on its way to the backup. It keeps the time of the save
  before, so another WED could take it for left over and delete it.
- **Choice:** `earth.wed.~wn` and `earth.wed.~wo`, both as long as `earth.wed.xml`. Only `.~wn` is cleaned up after a day.
- **Not `.new` and `.old`,** as it was for some hours: people give copies such names, and the cleaning deleted a user's own `earth.wed.new`. What unreleased builds have left under those names stays.
- **Cost:** if WED dies in the milliseconds between the steps, `earth.wed.~wo` stays until the user deletes it. In folders of 242 to 245 characters there is no backup, as before, but the user hears it now.
- **Not chosen:** paths with `\\?\` have no such limit, but the rest of WED couldn't open the backup then.
- **Reverse:** `kNewFile` and `kOldFile` in `WED_Document.cpp`.

## 212. A step of saving that reports an error but is done (2026-12-29, old bugs in files)

- **Question:** the answer of a network folder can get lost. WED then deleted the second name of the old file, which was the only one left.
- **Choice:** after an error WED looks whether the same file has the new name now. If so, the step has worked. If it can't tell, it deletes nothing, says that nothing was saved, and the document stays changed.
- **Cost:** in the second case the new version may be in place all the same, and a file `earth.wed.~wo` or `earth.wed.damaged.xml` is left.
- **Reverse:** `was_moved` in `FileUtils.cpp`, `FILE_look` in `PutInPlace`.

## 213. Writing over earth.wed.xml makes it invalid until it's complete (2026-12-29, old bugs in files)

- **Question:** decisions 207 and 210 let WED write over the file. A crash in between left new bytes with old ones behind them. That is often valid XML, and opened as good without a word, with half of the old names.
- **Choice:** first a 0 byte in the place of the first `<`, then the rest, then that `<`, each on the disk before the next. So the file is either complete, or WED can't read it and offers the backup.
- **If writing fails,** the complete new version goes into `earth.wed.unsaved.xml`, beside the file or else in the system's folder for temporary files, and the alert says where. WED never deletes or replaces that one.
- **If the backup is the same file** (two names for one, on a disk with links), WED doesn't offer to write over it: that would cost both.
- **Cost:** three waits for the disk instead of one.
- **Reverse:** `FILE_write_over` in `FileUtils.cpp`, `WriteOverMainFile` in `WED_Document.cpp`.

## 214. Another program has changed earth.wed.xml while it's open (2026-12-29, old bugs in files)

- **Question:** another WED, a sync program or an editor puts another version there. The next save made it the backup, and the second one lost it. A damaged one cost the last good backup too.
- **Choice:** WED compares the content with that of its last reading or saving (size and time until decision 216). If it differs, that version becomes `earth.wed.other.xml` (`.other2` and so on), the backup stays, and the alert after the save says so.
  Without a backup it becomes the backup too, as it can be the old one, put there by hand.
- **Not chosen:** refusing the save, or asking. Nothing is lost this way, so the user can decide later.
- **Also if WED started empty,** as there was no file, and one appears before the first save: two WEDs that begin the same package.
- **Told each time it happens,** not only the first time: each file is another version. After the save the file is WED's own again, so the next save is quiet.
- **Where WED can only write over the file** it can't keep that version. The question says so.
- **Reverse:** `main_other` in `WED_Document.cpp`.

## 215. A complete file of a save that was stopped is named (2026-12-29, old bugs in files)

- **Question:** `earth.wed.xml` is missing or damaged, and beside it is a complete `earth.wed.~wn`, `.~wo` or `.unsaved.xml`. It can be newer than the backup, and without a backup WED started empty without a word.
- **Choice:** the question at the opening names the newest one, if it's not older than the backup and has other content. Without a backup there is a question now, with "Cancel" as the default.
- **WED doesn't open it itself:** nobody was told that it was saved (decision 209). The user puts it in the place of `earth.wed.xml`.
- **A complete file is never deleted,** as the question names it. Before, the first save after "Open backup" deleted one that was older than a day. A mark in the document wouldn't do: the next opening has no question,
  and its save would delete the file. Not chosen: giving it another name, as another WED can be using it.
- **Cost:** a complete `earth.wed.~wn` also stays if `earth.wed.xml` is good, until the user deletes it. That takes a crash in the milliseconds before it is put in place, or a disk that refused.
- **Reverse:** `LeftFile` in `WED_Document.cpp`.

## 216. Only the content tells whether another program has changed earth.wed.xml (2026-12-29, old bugs in files)

- **Question:** decision 214 went by size and time. A sync program, a network folder with a clock of its own or FAT in summer time changes only the time: a false alert and a needless copy at each save. And the same size
  within the same second wasn't seen.
- **Choice** (proposed by the Linux session): a checksum of what WED has read or written last, compared with the file before each save. If the size differs already, WED doesn't read the file.
- **A file that can't be read** counts as another one: it's kept as `earth.wed.other.xml`, and the backup stays. Before, it became the backup without a word.
- **On Windows** WED waits up to a second for a file that another program holds, as a virus scanner does for a moment.
- **Cost:** each save reads the file once more, and the new one too. The checksum is only for telling versions apart, not against somebody who makes a fitting file on purpose.
- **Reverse:** `FILE_checksum` in `FileUtils.cpp`, `LookAtMainFile` in `WED_Document.cpp`.

## 217. WEDQtTest on Windows runs in parts on hidden desktops (2026-12-29, tests)

- **Question:** the tests took over 40 minutes in CI on Windows, one after the other. Side by side they would take the focus and the mouse from each other, as Windows shows one desktop.
- **Choice:** a desktop of its own for each part (`CreateDesktop`). The tests that use the clipboard, which all desktops share, are in one part.
- **Not chosen:** a window station for each part, as its windows are never told to draw. Only the tests without windows side by side: nearly all have one.
- **Cost:** the tests don't run on the desktop that a user sees. `WEDQtTest.exe` started by hand still does.
- **Reverse:** `WINDOWS` in `test/qt/run_wed_tests_here.py`, and the step in `build_qt.yml`.

## 218. Alt+F4 while a list is open does nothing on Windows (2026-12-29, tests)

- **Question:** Qt on Windows drops `SC_CLOSE` (Alt+F4, the title bar) while a list of a combo box is open. WED catches it during a gesture and during menus, but a list makes nothing busy.
- **Choice** (by the Linux session): Qt's default. Nothing closes and nothing is lost. After the list is closed, the same works, with one question.
- **Reverse:** `XWinQtImpl::nativeEvent` in `XWin.qt.cpp`, and the second round of `closeDuringPopup`.

## 219. Facades with two points, if their .fac can't be read (2026-12-29, old bugs in files)

- **Question:** two points are enough for a fence, not for a closed facade, and only the `.fac` says which it is. Without it WED took each for closed and deleted it when the document was opened.
- **Choice:** opening keeps it. Validate still finds an error, so it isn't exported, and says that the `.fac` can't be read.
- **Not changed:** `GetTopoMode` still says "area" without the `.fac`, as the export goes by it. The delete key still takes the whole facade if two points are left: the user sees that and can undo it.
- **Wider since:** decision 222.

## 220. Break Apart leaves an .agp whole if one of its objects is missing (2026-12-29, old bugs in files)

- **Question:** "Break Apart Agps" replaced the `.agp` by the objects that could be loaded; the others were lost without a word. The user can get them back only with undo, if they notice.
- **Choice:** such an `.agp` stays, and the alert names it and the missing objects, ten at most. An `.agp` that can't be read is named too, no longer as one with "non-public objects".
- **"Upgrade Jetways"** does the same: decision 221.
- **Other way:** break it up with an object for each missing file. But then the package names objects that the author's X-Plane doesn't have, and Validate would complain about each.
- **Reverse:** the branch with `missing` in `WED_DoBreakApartAgps`.

## 221. Upgrade Jetways leaves an .agp whole if one of its objects is missing (2026-12-29, old bugs in files)

- **Question:** "Upgrade Jetways" and the export for the Gateway replace five jetway `.agp` files of X-Plane by their objects, and the jetways by facades. An object that couldn't be loaded was lost without a word.
- **Choice** (by the Linux session): what WED can't read, it leaves as it is, for both. So the export for the Gateway now keeps the `.agp` of such a jetway, and it doesn't become a facade. The user isn't told.
- **What Validate says for the Gateway:** a warning since decision 225, which doesn't stop the export (test `upgradeJetwaysOfAgp`). It only stops one whose own file is missing.
- **Rare:** X-Plane's own files are complete (read with WED on 2026-12-29: nothing is missing in any of the five), so this needs a damaged installation, or a library that replaces them.
- **Reverse:** the condition with `missing` in `WED_DoConvertToJW`.

## 222. Opening keeps each facade with two points (2026-12-29, old bugs in files)

- **Question:** decision 219 was only for a `.fac` that can't be read. One that is cut off after its header, or a closed facade that a library has now in place of the fence, counts as closed, so the fence was still deleted.
- **Choice:** opening doesn't ask the `.fac` at all: two points are enough for each facade.
- **Cost:** a closed facade that really has only two points also stays, where opening deleted it. Nothing tells the two apart. Validate finds an error, so it isn't exported, and the map draws it.
- **Not changed:** the delete key goes by the `.fac`, as before.
- **Reverse:** `!strict` at the facade ring in `WED_NoLongerViable`.

## 223. A file beside the DSFs that can't be written stops the export (2026-12-29, old bugs in files)

- **Question:** the export said that it worked if it couldn't write the picture or `.pol` of an orthophoto, the `.obj` of a terrain, `doc.kml` or `doc.osm`.
- **Choice:** it gives up as with a DSF, and names the file: "Could not write the file ...", "The scenery pack is not complete." Also for `doc.kml` and `doc.osm`, which X-Plane doesn't need: the user has
  shapes in the package to get these files. They are written last, so all others are there by then. `README.txt` and `COPYING` of an upload stop it too.
- **Broken-off files:** WED deletes the picture and the `.pol`, as the next export would take them for good ones. A terrain's `.obj` and the others stay, as each export writes them again.
- **DSFTool and DDSTool:** they said that it worked on a full disk. Now they print an error and end with 1, as they did before if the file couldn't be opened. A script that ignored that sees a new error.
- **Other way:** a warning, and the export goes on. But an upload doesn't show warnings, and a pack without its pictures is of no use.
- **Reverse:** `cannot_write` in `WED_OrthoExport.cpp` and `WED_SceneryPackExport.cpp`.

## 224. A forest on elevations that can't be read stops the export (2026-12-29, old bugs in files)

- **Question:** a forest of single trees on a terrain gets its heights from the terrain's elevation file. If WED couldn't read that, it exported the trees without heights and said nothing. With the
  terrain in the same export this stopped it anyway. But an airport is uploaded alone, while its trees may stand on a terrain outside of it.
- **Choice:** the export gives up, selects the forest, and names forest, terrain and file: "Repair the file, or hide the terrain." With a hidden terrain the trees stand on X-Plane's ground, as before.
- **Other way:** a warning. But an upload doesn't show warnings, so nobody would know.
- **Reverse:** the branch with `GetDem` in `WED_DSFExport.cpp`.

## 225. Validate warns about a .fac or .agp that is there but damaged (2026-12-29, old bugs in files)

- **Question:** Validate looked only whether the file of a facade or an `.agp` is there. The user saw nothing, or a part of it, on the map and wasn't told why.
- **Choice** (asked for by the Linux session): `warn_resource_damaged`, for each target, if WED can't read the file, or if an `.agp` uses objects that are missing. It names the first of them and how many more.
- **Why not an error:** WED isn't the measure of what X-Plane can read, and an error would stop exports that worked so far.
- **Reverse:** `ValidateResourceFile` in `WED_Validate.cpp`.

## 226. The picture of an orthophoto never replaces one of the user (2026-12-29, old bugs in files)

- **Question:** an export writes `<polygon name>.png` or `.dds` beside the source image. With "Photo" and `photo.png` that is one file on Windows and the Mac, so the part for the polygon replaced the
  user's picture. If the names were the same to the letter, the export stopped: "Change polygon name."
- **Choice** (by the Linux session): WED asks the disk whether both are the same file, and then writes `Photo_crop.png` and `Photo_crop.pol`. Also for the same name to the letter, so that message is gone.
- **Also:** the image of any other orthophoto in the document is safe in the same way: "other" made of `photo.png` replaced an older `other.png` that a second polygon uses.
- **The .pol gets the name too:** the export never replaces a `.pol`, so an old `Photo.pol` would go on showing the whole picture.
- **Not covered:** pictures in the package that no orthophoto of the document uses. WED can't tell them from what it exported before.
- **Reverse:** the loop in `ortho_export_path` in `WED_OrthoExport.cpp`.
- **Continued:** decision 233.

## 227. A tree without an elevation stops the export (2026-12-29, old bugs in files)

- **Question:** a tree outside of its terrain's elevation file, or in a gap of it, got -32768 m. The DSF writer threw on that in the middle of an export, and the text of an upload said it.
- **Choice** (by the Linux session): as in decision 224. The export names forest, terrain and file, how many trees and where the first is: "Move these trees, split the forest, or hide the terrain." No made-up height, and no tree is left out silently.
- **Before anything is written:** all forests are looked at first, so decision 224 stops there too.
- **Other signs for a gap:** -9999, NaN and any height that a DSF can't hold for a tree (below -1000 m or above 7191 m) count as none. The writer threw on these too.
- **Reverse:** `DSF_GetTreeHeights` in `WED_DSFExport.cpp`.

## 228. The text of an upload has four numbers for a tree with a height (2026-12-29, old bugs in files)

- **Question:** `BEGIN_POLYGON` said 14, and each point had 14 numbers, ten of them from the memory behind the array. 14 is only a sign for DSFLib's writer. WED and DSFTool dropped all these points when they read the text.
- **Choice:** the text says 4 and has 4 numbers, as DSFTool writes them for a binary DSF with such trees. WED, also an older one, reads them back.
- **DSFTool:** it took height and elevation for the handle of a curve and moved the trees, by 50 m in the test. Now it knows single trees of a `.for`. An older DSFTool dropped the trees of an upload's text and will move them now;
  the DSF in the pack itself is made by WED and isn't affected. The same goes for `--text2dsf` from a pipe.
- **Reverse:** `DSF2Text_BeginPolygon` and `is_forest` in `DSF2Text.cpp`.

## 229. A damaged DSF is refused as a whole (2026-12-29, old bugs in files)

- **Question:** DSFLib trusted all sizes and indices in a binary DSF, so a changed byte could crash WED and DSFTool, or put wrong things into the document. What about the good part of such a file?
- **Choice:** all is checked before anything of the file is used, and the first error refuses it. WED undid the import after an error anyway, but Import Scenery kept the half.
- **New error code** `dsf_ErrBadAtom`, at the end of the list, for sizes. Existing codes for the rest.
- **How strict:** what would be read out of bounds, and atoms that don't fill the file. An empty range behind its pool, or a pool that nothing uses, is fine. 17374 real DSFs, with 930 million callbacks, read the same to the last bit, and none is refused.
- **Not the MD5:** it was never checked, though the documentation said so. Checking it now would refuse files that people have.
- **Odd ends:** a file that was readable and lost nothing stays readable. If all atoms are whole and only the end is odd, it is read, with one line in WED's log: no MD5 or a part of one, and zeros or line ends before and behind it.
  A wrong MD5 is read without a word, as nobody calculates it then: that would take a third more time for small files. DSFTool has no log and never says anything about such ends.
  Two MD5s are fine if the second one is right for all before it: a tool has changed the file and signed it again. In other places a right MD5 at the end proves nothing, as a file with a broken atom can be signed too.
  Refused: an atom that is cut off, the start of a known atom at the end, and other bytes that no MD5 explains. If the rasters are missing, but their names are there, the file was cut off before its last atom; that is refused too, unless the MD5 is right.
  A file cut off exactly before its rasters, but without their names, looks like a whole one.
  A file whose last atom has the rasters is still read if 1 to 15 bytes are missing in the data of the last raster, at its end or inside: the atom takes the first bytes of the MD5 for its own, and what is left of that looks like an MD5 that was cut off. That raster is wrong from the gap on. With such a gap in the header of the last raster, or in an earlier raster, the atoms inside don't fit any more and the file is refused (DSFTool ends with 1). Commands at the end are nearly always refused, as the bytes of the MD5 make no sense there.
- **Planes of a patch:** a patch that begins with a pool of 7 planes can't use points of a pool with 5. The older reader took planes 6 and 7 from the next point. The other way round works as before.
- **Reverse:** `CheckCommands`, `ReadPools`, `ReadRasters` and `FindEndOfAtoms` in `DSFLib.cpp`.

## 230. DSFTool ends with 1 if a DSF can't be read (2026-12-29, old bugs in files)

- **Question:** `--dsf2text` said "Converted" and ended with 0, whatever the reader found.
- **Choice:** it names file and error on stderr and ends with 1. With several files it goes on with the others, and still ends with 1.
- **Who notices:** scripts that ran on over such files stop now.
- **Also:** `HEIGHTS` is no longer random for overlays with draped objects: if only those have pools, it's the finest step, 1/32 m, which reaches from 0 to 2048 m (changed 2026-12-31; it was 0.5 m, so objects that somebody adds to the text got coarse heights). And node numbers of roads are rounded, not cut off, and right above 2^31.
- **Reverse:** `DSF2Text` in `DSF2Text.cpp`.

## 231. Numbers from a DSF are rounded (2026-12-29, old bugs in files)

- **Question:** on Apple silicon a road level of 1 comes out of a binary DSF as 0.99999999999999822, and WED cut it off to 0. Levels 1 to 32 were one too low, and curves of roads became corners.
- **Choice:** round to the nearest, on all systems: road levels, node IDs, facade walls, and node IDs in the text of DSFTool. No compiler flag: it would hide the cut and cost speed.
- **What else changes:** numbers in a text that make no sense there. A level of 1.5 is 2 now, not 1, and a wall of 39.9 is 40, which doesn't exist, so the node gets the first wall.
- **Imported before the fix:** a scenery that was imported on such a Mac has the wrong levels in its document. Only a new import brings the right ones.
- **Reverse:** `lround` and `llround` in `WED_DSFImport.cpp`, `%.0lf` in `DSF2Text.cpp`.

## 232. DSFTool and DDSTool end with 1 in all modes if they can't write (2026-12-29, old bugs in files)

- **Question:** decision 223 left out `DSFTool --dsf2text`, `DDSTool --quilt` and `DDSTool --info`. They said that it worked, and somebody who edits such a text and writes it back loses the rest of the DSF.
- **Choice:** an error, and they end with 1. The broken text, `.raw` or picture is deleted. A text is also deleted if only one of its `.raw` files is missing. What couldn't be opened stays as it is.
- **Not deleted:** a device such as `/dev/full`, a link (the file that it leads to is), and the list of `--info --one_file`, which has the lines of other pictures.
- **Who notices:** scripts that ran on over such files stop now.
- **Reverse:** the ends of `DSF2Text` and `DSF2Text_AddRaterData` in `DSF2Text.cpp`, and `--info` in `DDSTool.cpp` (`--quilt` is gone, decision 244).

## 233. An exported picture never gets the name of another picture, whatever its extension (2026-12-29, old bugs in files)

- **Question:** X-Plane drops the extension of a texture's name and takes `.ktx2`, `.dds`, `.png`, `.bmp` in this order, and `.png` before `.dds` if textures aren't compressed (X-Plane 11). So after an
  export with "Export orthophotos as .dds" and one without, the old `.dds` showed. And `photo.dds`, made of a part of the user's `photo.png`, could show the whole `photo.png`.
- **Choice:** if a picture of the same name with another of these extensions is there, the export goes to `<name>_crop`, and `.pol` and `.obj` name that. No picture is ever deleted.
- **Except for the polygon's own image beside a .dds:** `photo.dds` made of `photo.png` or `photo.bmp` keeps its name, as X-Plane takes the `.dds` first. WED names a polygon after its image, so this is the normal case,
  and all such packages would have got a second set of files.
- **WED itself never mixes them up:** it draws and exports an image by the name in the document, with its extension. Only the texture that a `.pol` or `.obj` names is looked for as `.dds`, `.png`, `.bmp`, and there the `.dds` is right.
- **Still wrong, as it always was:** X-Plane 11 without compressed textures takes `.png` before `.dds`, so it shows the whole `photo.png` where `photo.dds` is only a part of it. Renaming the polygon helps.
- **Who notices:** after a change of the setting the new pictures are called `_crop`; changing it again adds no more names. So is a picture beside one of the same name that isn't the polygon's image.
- **An old .pol is never written again,** even if it names the extension of the other setting. X-Plane and WED drop that extension anyway, and the text can be the user's work. A new `_crop.pol` starts without the edits of the old one; the manual says so.
- **Whose picture it is:** the disk is asked, not the text of the path: `sub/../other.png`, links and other cases of letters are the same file. Reference images are safe too.
  Where a drive has no numbers for its files, as some network drives, the names are compared.
- **Not safe, as before:** pictures that only a `.pol` or `.obj` made by hand uses. WED can't tell them from its last export. The manual says so.
- **Two polygons "photo" and "photo_crop":** the first goes to `photo_crop_crop`, as the second would show its picture.
  All names are given out at once, sorted, and not in the order of the hierarchy: else two polygons could swap their names, and each would show the other's picture from the last export.
- **Reverse:** `name_orthos` in `WED_OrthoExport.cpp`.

## 234. A DSF has limits for its points, its numbers and what comes out of a 7z (2026-12-29, old bugs in files)

- **Question:** ranges in the commands can name the same points again and again, a run in a pool stands for 127 numbers, and a 7z can say that anything comes out of it. A file of some kB could keep WED busy for hours, or take all memory.
- **Choice:** 2^28 points in all commands, 2^28 numbers in all pools, and 1 GB out of a 7z. They are counted before the first callback and before the memory is taken. One new error, `dsf_ErrTooLarge`.
- **Why these:** the largest of 7210 real files has 3.6 million points in its commands. So the limits are far from real files.
- **What still gets through:** a file of 15 kB with 131 million objects is under the limit. The reader alone gets through it in less than a minute, but WED would make an object of each, which takes far longer and more memory than most computers have
  (estimated from 2 million objects, not tried). A limit that refuses such files would have to be close to the real ones, or WED would need its own limit for an import.
- **Reverse:** `max_points`, `max_numbers` and `max_unpacked` in `DSFLib.cpp`.

## 235. A scenery with a damaged DSF is imported without it, and WED says which one (2026-12-29, old bugs in files)

- **Question:** Import Scenery and "try recovering scenery" ignored the error of a DSF. Its things were missing, and the next export wrote a new DSF in its place, perhaps over the only copy.
- **Choice:** all good files are imported. One message at the end names each refused file once, with its error. If they are in the folder of this package, it says that an export can replace them and that they should be copied first.
- **Why the export doesn't ask:** it would have to remember the files over saving and opening, in the document or by reading all DSFs again. The message comes when the user learns of the damage.
- **What the export does there:** it replaces `+xx+yyy.dsf` if the document has something in that tile, and leaves it alone otherwise. It only deletes files that this document has exported itself.
- **Reverse:** `refused` and `replaced` in `DSF_LeftOut`, `check` in `WED_SceneryImport.cpp`.

## 240. With the MCP server on, only the dialogs of tools are answered automatically (2026-12-29, user's review)

- **Question:** WED with `--mcp` answered all dialogs, also those of a person at the same WED. Closing a changed package did nothing, and a "discard" that an agent had queued would have lost the changes.
- **Choice:** a dialog is the tool's while its job is current. All others are shown and take no queued answer. A job goes on for two ticks of the timer (20 ms) after the tool's reply, as some
  tools cause a dialog only from the event loop.
- **No switch for runs without a person:** no tool needs one. What can still wait for a person: `--package` with a package that asks something, and failed asserts between two tools. Tools say "busy" then.
- **Save or discard is the exception:** it is answered only while code of the tool is on the stack. While a job waits in the event loop, a person who closes a changed package gets the dialog, and a queued "discard" stays queued.
- **A gesture of the agent's mouse** isn't interrupted: a person's close waits until its release, as with the real mouse.
- **Stays:** other questions that a person causes just while a job is current are answered automatically. A screenshot can wait 5 s, and an agent that calls tool after tool has a job current much of the time. Two cases to know:
  if the person saves just then and it fails, the alert is only in the agent's result, though the package stays marked as changed; and a "confirm" that an agent has queued can answer the person's Revert.
- **Reverse:** call `WED_MCPHeadless_Install` in `WED_MCP_Start` and `WED_MCPHeadless_Remove` in `WED_MCP_Stop`, not for each job in `WED_MCPServer.cpp`.

## 241. Lists in the properties can be seen, and opened with the keyboard (2026-12-29, user's review)

- **Question:** nothing showed which cells open a list, and Return, F4 and Alt+Down did nothing on Windows and Linux.
- **The arrow** is the style's own, at the right of each cell that opens a list, always. The value is cut before it. The old WED had an arrow at the same cells. Taxi signs have none, as before: they open an editor, not a list.
- **The keys** are those of a combo box: Return, Enter, Space, F4 and Alt+Down, on all systems. F2 and letters as before (153).
- **Only for lists:** on a text or a number Return still begins an edit only on the Mac. That is Qt's default for all its tables, and not WED's choice.
- **Return with Ctrl or Alt** opens no list on Windows and Linux. It means "for all selected objects", at the end of an edit.
- **A held key** does nothing more once the list is open. With Qt's own combo box a held F4 opens and closes it in turns.
- **Reverse:** `WED_PropertyDelegate::paint` and what `initStyleOption` cuts, for the arrow; `WED_PropertyView::keyPressEvent` for the keys. Both in `WED_PropertyDelegate.qt.cpp`.

## 242. Tab goes through all panels and the map (2026-12-29, user's review)

- **Question:** Tab went from cell to cell in the properties, and from the last to the first, so one couldn't get back to the hierarchy. The map kept every Tab too, though it has no use for it.
- **Choice:** without an open field, Tab and Shift+Tab leave the table. The arrows go from cell to cell. In an open field Tab still saves and goes to the next cell, as in the old WED.
- **The ring:** map, search, list of libraries and tree of the library, search and tree of the hierarchy, mode tabs, table (or texture editor), then the titles of panels that are behind each other, map. Panels that are closed or behind another one are left out.
- **It is Qt's own Tab.** It went past the search fields, as the panels had a focus proxy, so that a click on a title goes to the list. Now the panel hands the focus on when it gets it (`XWinQtDock::focusInEvent`).
- **The map takes part:** its tools have keys, and else one would get there only with the mouse. It doesn't show that it has the keyboard; it didn't before either.
- **A floating panel** has a ring of its own, and Tab in the main window leaves it out, as with any two windows. Qt does that by itself.
- **On a Mac** the system's setting for keyboard navigation counts. By default Tab goes to texts and lists only.
- **Reverse:** `setTabKeyNavigation` in `WED_PropertyView`; `LeaveContent` in `XWinQtImpl::SendKey`.

## 243. Panels can be put beside each other (2026-12-29, user's review)

- **Question:** two panels at one side could only be below each other, or tabs. Is more than Qt's `AllowNestedDocks` needed?
- **Choice:** no, that option is all. Stored layouts, Restore Frames and the strip work with it as they are. The widths after a drop didn't: see decision 251.
- **What changes for a user:** over a panel there are more places to drop another one: at each edge it goes beside, above or below it, and in the middle it becomes a tab.
- **Reverse:** `setDockOptions` in `XWin.qt.cpp`.

## 244. `DDSTool --quilt` is removed (2026-12-29, CI run 34)

- **Question:** it crashed on the Linux of CI. It took a pixel for an `unsigned long`, 8 bytes on Linux and macOS, and wrote behind the picture. The maintainers had decided on 2026-09-25 to remove it rather than fix it.
- **First repaired:** 6008d6979 changed the type of a pixel, so that it worked with usual sizes. With other sizes it still left its memory on all systems, and the number of trials never had an effect.
- **Then removed,** on the user's word: the mode, `QuiltUtils` and the section in the README. An old command line gets a message that `--quilt` was removed, and exit code 1.
- **Who notices:** somebody who still uses it. With usual sizes a released DDSTool for Windows still does it, or a build of 48eac31b2, the commit before the removal. Not the released ones for Linux and macOS: they write behind the picture.
- **Reverse:** revert the commit that removed it; the repaired state is before it.

## 245. Files for rasters have names that every system allows (2026-12-29, CI run 34)

- **Question:** `DSFTool --dsf2text` put the name of a raster from the DSF into the name of its `.raw` file. On Windows a name with a control character, a `?` or a `:` can't be a file, and on macOS one that isn't valid UTF-8, so the DSF couldn't be converted. A name with `/../` could lead to another folder there. Two rasters of one name wrote the same file, and the first was lost.
- **Choice:** only ASCII letters, digits, space and `_-.()` stay, the rest is `_`. A second file of the same name gets `.2`. The same on all systems. Usual names, such as `elevation`, are as before.
- **Not changed:** `RASTER_DEF` in the text has the real name, and the way back takes the file from the `RASTER_DATA` line, so nothing is lost.
- **Reverse:** `RasterFile` in `DSF2Text.cpp`.

## 246. Terrain objects always have the precision that fits their size (2026-12-29, CI run 34)

- **Question:** two exports of the same terrain gave two different `.obj` files on Windows and on macOS. How many decimals the points have (cm, or mm for objects of less than 30 m) depended on memory that was never set, and so did the line `NORMAL_METALNESS`, which a terrain should never have.
- **Choice:** the size is calculated from the points, as when an object is read. So most terrains have cm now, always. On many systems they had mm by chance, which makes no difference for a terrain.
- **Reverse:** `get_minmax` and `use_metalness` in `WED_ExportTerrObj`.

## 250. Lists of combo boxes are lists, not menus as high as the screen (2026-12-29, user's review)

- **Question:** the list of Line Attributes was cut off at the top of the screen, on KDE with Wayland and a panel. Fusion shows such a list as a menu with all rows, as high as the screen; on Wayland Qt doesn't know about the panel, and KWin moves the list up by the panel's height.
  Seen again in a virtual KWin with a panel of 60: a list of 1200 began 60 above the screen.
- **Choice:** `XQtStyle`, WED's style on Linux, answers 0 to `SH_ComboBox_Popup`. So every list is below or above its box, with a scroll bar and `maxVisibleItems` rows. The boxes with long lists, in the properties and of the library's packs, ask for 20 rows instead of Qt's 10.
- **Why 20:** about 480 high with pictures of lines, so there is room below or above any cell on a screen of 1200 with a panel. On a lower one the list can cover the cell, but stays on the screen.
- **Windows and the Mac:** they have their own styles, not Fusion. Those of Windows answer 0 already, so there only the 10 rows become 20. The Mac's answers 1 and shows a menu over the box, as each Mac program does, and Qt knows how much room the Dock leaves. That stays.
- **Not chosen:** a style sheet with `combobox-popup: 0`, as a style sheet changes how the box is drawn; a smaller maximum height for the menu, as its place would still be a guess on Wayland.
- **A double click** closes the list again, as its second press comes beside it (161). On the Mac, and where there is no room, the list still covers the cell.
- **Who notices:** on Linux lists no longer lie over their box, have a scroll bar instead of arrows, and mark the current choice by its color only, without a check mark.
- **Reverse:** `XQtStyle::styleHint`, and `setMaxVisibleItems` in `MakeChoices` and `WED_LibraryPanel`.

## 251. Properties beside another panel get the width they want, and the map pays (2026-12-29, user's review; smaller since 2026-12-31)

- **Question:** Qt gives a panel that is dropped beside another one half of that one's width. The properties then had 179 on a Mac, in a window 2056 wide, with their tabs and values cut.
- **Choice:** if the properties have less than they want after a panel was docked beside another one, they get that, the other one gets the width of both, which was its own before the drop or a little more, and the map pays (`SettleMove` in `XWinPanels.qt.cpp`,
  `keeps_width` of `AddPanel`). It looks at the widths only after the drop and notes nothing before it.
- **All else is Qt's (maintainer's decision, 2026-12-31):** at first the map also got the room back when a panel left. That took most of the code, and users can set the widths by hand. So a neighbour gets the room of a panel that floats, moves or closes.
- **Not covered:** a wide panel whose half is enough for the properties is halved. If WED widened it too, each float and dock of the properties would take more from the map, as Qt gives them their old place back.
  Properties that the user has made narrower beside another panel, and that float and come back, get what they want, and the other one the width of both.
- **If there isn't room for all,** Qt divides it.
- **Qt's private header** `qmainwindowlayout_p.h` is gone from `src`: `topLevelChanged(false)` comes right before Qt ends the drag, so a queued call from there comes after it.
- **Reverse:** `SettleMove`, but for its `raise()` (330).

## 270. What else went with the old property panes (2026-12-29)

- **Not in the plan's list, but only used by what it deletes:** the pictures `splitter_h.png` and `splitter_v.png`, `tce_tools_blank.png` (the empty form of `tce_tools.png`, in no build), the interface `GUI_TableSide`, and `GUI_Packer::PackPaneToRight`.
- `GUI_ScrollerPane` goes with the map's frame.
- **Tests** that compared with the old table have its results as fixed values now. They were compared with it once more before it was deleted.
- **Reverse:** the commit "The old property panes and splitters are gone", and the one after it.

## 261. Taken back: a window stops waiting to be maximized when the user does something (2026-12-29, sizes on Linux; gone 2026-12-31)

WED doesn't wait any more: the panels are placed once, before the window is shown. See 360.

## 262. WED corrects Qt when it loses the focus on Wayland (2026-12-29, focus on Linux)

- **Question:** if the keyboard leaves a window and comes back while Qt is busy, Qt 6.12.1 drops the return, though the compositor has given the keyboard to WED. Then either no window is active, or the one that had the keyboard in between,
  if that is only hidden and not deleted: the list of a combo box, or a menu that is kept. `renameAsks` failed of the first under load. The second was found by reading; shortcuts of the document don't work then.
  It is Qt's mistake (QTBUG-152908, which has the same comparison as its cause and a test program for 6.12.1), and the test alone could avoid it by answering its message box only once that has the keyboard.
- **Choice:** both. The test waits for the box, and WED asks Qt's plugin which window has the keyboard each time the focus changes for Qt. If it is another visible one, or Qt says none, that one gets the focus.
- **What stays:** the other way round, the keyboard goes to another program before Qt has handled that the document got it. Then Qt believes that the document still has the focus, and popups don't close. That does no harm.
- **Why WED too:** it doesn't take a message box. In a run of all tests under load Qt also dropped it around menus of the right mouse button that were closed at once, and for the start window while tests opened and closed documents. Then nothing that a user does in the
  window brings the focus back, only a change to another one.
- **Not chosen:** a patch of Qt, as Conan's recipe would then have to be ours.
- **Who notices:** nobody. On X11, Windows and the Mac nothing changes.
- **Reverse:** `RepairFocus` in `XQtApp.qt.cpp`, once Qt's `QWaylandDisplay::handleWaylandSync` no longer compares with `focusWindow()`.

## 280. A walk through a list is one undo step, and what ends it (2026-12-29, part 9, task 20)

- **Question:** each arrow key in the hierarchy, and each row in a list of problems, was a step of its own, and 100 of them pushed all real edits out of undo.
- **Choice:** in the hierarchy keys that follow each other are one step. A click, a pick on the map, an edit, a command, an undo or a redo ends the walk. One undo gives the selection from before it.
- **Only a step ends it.** Panning, zooming, or closing and opening the list of problems in between makes none, so the walk goes on after it.
- **All keys that select count,** also Shift+Down and Ctrl+Space. So a selection that is built up with keys only goes with one undo; one built up with Ctrl+clicks goes click by click.
- **A walk that ends where it began** stays a step, though undo then shows nothing.
- **Reverse:** the calls of `JoinWalk`.

## 281. In the list of problems too only keys walk (2026-12-29, part 9, task 20)

- **Question:** in the hierarchy each click stays a step. In the list of problems too?
- **Choice of the maintainer:** yes. The arrow keys there and letters in its search are joined. Clicks, Ctrl+clicks, double-clicks and the zoom buttons are a step each, so one wrong click doesn't cost the rows that were clicked before.
- **Before:** the first version of task 20 joined clicks too.
- **Reverse:** `by_key` in `WED_ValidateDialog::SelectObjects`.

## 282. A walk is not joined across a save or a mark, but it is if what was saved is gone (2026-12-29, part 9, task 20)

- **Question:** the plan leaves two steps apart if the count of changes since the last save is 1. After Save, Undo and a first press that count is also 1 at some time, though nothing leads back to what was saved. The walk was two steps then.
- **Choice:** the count is only looked at while undo can still lead to what was saved (`mSavedGone`).
- **Saved in the middle of a walk, one more press, undo:** the plan's test says that the document counts as changed then. By the plan's own rule, and in fact, it is exactly what was saved then, so it counts as unchanged. The next undo makes it changed. The test looks at each of these.
- **Reverse:** the condition in `WED_UndoMgr::JoinWalk`.

## 283. An undo ends a walk also for the steps below it (2026-12-29, part 9, task 20)

- **Question:** walk, edit, undo of the edit, next press: the newest step is that of the walk again, still marked. The plan says that a walk ends at an undo, but only the steps that undo makes have no mark.
- **Choice:** `Undo` takes the mark away from the step that is the newest after it.
- **Reverse:** that line in `WED_UndoMgr::Undo`.

## 300. ThreadSanitizer ignores Qt's own threads through a file that is linked in, not through suppressions (2026-12-30, sanitizers)

- **Question:** Qt isn't built with ThreadSanitizer, so each event that one of its threads posts looks like a race: 370 reports from `XWinQtTest`, none of them WED's. The brief asks for a
  file of suppressions, as narrow as possible.
- **Choice:** `test/qt/tsan_qt.c`, only in builds with ThreadSanitizer: accesses are ignored in threads that start with `QThreadPrivate::start`, which WED never uses. `tsan.supp` has the four that
  remain: Qt's `SIGCHLD` handler, the locks of D-Bus, Mesa's threads, and `FailingDisk`, a helper of the tests.
- **Why not suppressions alone:** they match any function in the stacks of the two accesses, not where the thread was started (tried: `race:QThread::start` matches nothing). What they could name are
  functions like `QCoreApplicationPrivate::sendPostedEvents`, and that is below nearly everything WED does in its main thread. They would hide WED's faults.
- **Hand-overs that go through Qt:** WED has none. No thread of its own calls `postEvent` or a queued signal; downloads and the MCP server are polled by timers.
- **An instrumented Qt** would make the file needless: a second Qt in Conan with `-sanitize thread` and clang, about as long to build as the first one. Not done.
- **Reverse:** delete the file, and the linker flags in gui-framework.md.

## 290. Taxi signs in the hierarchy: what opens and ends their editor (2026-12-29, part 9, Task 19)

- **Question:** the row of a sign shows its picture, and has the sign editor of the table of properties (126). When does it open, and what does Tab do?
- **It opens as each name in the tree does:** double click, or F2 (Return on the Mac). In the table one click is enough; here that selects.
- **Tab goes on with the next row, and opens its editor,** a text field or the popup of a sign, whichever comes. Tab in the popup saves first. The tree did so with names already, and the table does it from an open field (242). Before, the walk stopped at a sign.
- **Not chosen:** to stop at a sign or to go past it. Somebody who names one row after the other would have to begin again, or miss one.
- **Ctrl or Alt** with Return or Tab saves this sign only. "For all selected objects" stays in the table (126).
- **Reverse:** `NameDelegate` and `HierarchyView::edit` in `WED_HierarchyPanel.qt.cpp`.

## 320. A file without "world", "selection" or "choices" counts as damaged (2026-12-30, part 9, task 21)

- **Question:** renaming the world with `set_properties` crashed WED. Can a user or a file get there too? A user can't: neither the table nor the hierarchy lets the world's name be edited. A file can, if somebody edited it by hand. Without the world or the selection WED crashed while it opened it. Without "choices" it could open, but crashed at Delete or a change of the airport.
- **Choice:** `set_properties` refuses it, for the root and all of its children. `ReadXML` treats such a file as any other damaged one, so WED offers the backup and leaves the file alone.
  A file without "choices" that opened before is refused too: by the code WED never writes one, and with the backup nothing is lost. Without a backup it has to be mended by hand.
- **Not chosen:** to look for the world by its class. Then the file would open, but older WEDs would still crash on what we save.
- **Reverse:** the three lines after `ReadFile` in `WED_Document::ReadXML`.

## 321. A gesture of an agent waits up to 10 seconds for a person's dialog (2026-12-30, part 9, task 21)

- **Question:** the press comes a tick after the tool has begun. What if a person has opened a dialog or menu in between?
- **Choice:** wait as long as something is busy, and after 10 seconds give up with `busy`, as for a tool that can't start. Without that limit the gesture would run at some later time, when the agent has long been told that it timed out.
- **Reverse:** `limit` in `mouse` in `WED_MCPToolsMap.cpp`.

## 322. Taken back: the picture of a sign or line covers the frame of the current cell (2026-12-31, part 9, minors)

- **Taken back on 2026-12-31:** in the style of Windows 10 the dotted frame of the current cell goes through the left edge of the picture. A test had found it, no user, and it does no harm.
- **Question:** in the style of Windows 10 the dotted frame of the current cell has its left side in the picture, as Qt takes picture and text together for it. All other styles put it beside the picture.
- **Choice:** the delegates draw the picture once more over it. The rest of the frame stays.
- **Not chosen:** no frame for these cells. After Ctrl and an arrow it is all that shows where the keyboard is. A margin in the picture would move all signs, in every style.
- **Reverse:** `WED_PictureOverFrame` and its two callers.

## 325. The properties stay a table, with the map's modes as tabs above it (2026-12-31, part 9)

- **Question:** what takes the place of the seven tabs, of which six were the same table?
- **A table, not a form:** one compares runway ends, nodes and signs side by side, a column for each. A form for the whole selection is the later property inspector; `WED_PropertyEdit` and `MakeEditor` know no table, so it can use them.
- **One table.** The tabs only say what the map shows and locks. The old WED filled six tables at each change.
- **The mode belongs to the map,** with a command for each in View > Map Mode. Whatever changes it, also moderator mode, the tab follows. Before, the map changed and the tab was wrong.
- **Short names on the tabs,** the full ones as tool tips. The maintainer chose tabs for now. A box would always fit, but takes two clicks and hides which modes there are.
- **The texture editor is a page of the panel,** shown in the mode "Texture": it is of no use in another one. It has no host for old panes, which answers 31. A command or a change of the mode ends a drag there, and what was dragged so far is one step (167).
- **Reverse:** another control for the mode: `MakeModes` and `SetShownMode` in `WED_PropertyPanel.qt.cpp`, nothing else knows that it is a `QTabBar`.

## 326. Which editor a property has (2026-12-31, part 9)

- **Numbers have a text field,** not a `QDoubleSpinBox`: that rounds what is typed to the digits that it shows, and its wheel and arrows change a value by accident.
- **Roads are one list,** sorted by name, not one for the kind and one for its sidewalks. Typing the beginning of a name jumps there. Lines are one list with pictures; before, the plain and the black-edged ones were two columns.
- **Locked and Hidden are check boxes** as every yes/no here. The lock and the eye are in the hierarchy.
- **Several choices are ticked in one popup** and are one step. The old menu closed at each tick (160).
- **Reverse:** `WED_PropertyDelegate::MakeEditor`.

## 327. When a field opens, and when it is saved (2026-12-31, part 9)

- **One click opens it,** as in the old table; F2 and typing do too, which is Qt's default. So a letter meant for a map tool can land in the current cell: `AnyKeyPressed` in the edit triggers of `WED_PropertyView` is the one to take away.
- **Any loss of the focus saves,** also going to another window or program. That is Qt's default; the old field stayed open. For a runway its question can then come while WED is in the background.
- **A value that is what it was makes no undo step,** and a field that was only opened changes nothing. The old WED made a step, and could round.
- **Tab goes to the next object, then to the next row,** as Qt does it, and stops at check boxes. The old one went down first and skipped them.
- **Reverse:** the edit triggers and `Clicked` of `WED_PropertyView`; the comparison in `WED_WriteProperty`.

## 328. "Copy to All Selected Objects" is on the right mouse button (2026-12-31, part 9)

- **Question:** Ctrl or Alt at the end of an edit gives the value to all selected objects, as before, but nothing on the screen says so.
- **Choice:** the keys stay, and the menu of a cell offers the same. What can't be edited is skipped; the old WED wrote it.
- **Reverse:** `WED_PropertyPanel`'s menu; the keys are in the delegate (156).

## 329. The properties are as wide as their floating window needs (2026-12-31, part 9, Task 22)

- **Question:** pulled off from the side, the panel had arrows at its tabs and "Texture" was cut off: a floating panel has a frame, and Qt gives it the width that it had at the side.
- **Choice:** the frame is part of `WantedWidth`, so the right side is 2 pixels wider with Fusion.
- **Not chosen:** to resize the panel when it floats. That is code against Qt, for each way it can happen.
- **Reverse:** `WED_PropertyPanel::WantedWidth`.

## 330. A panel that the user docks into tabs is the front one (2026-12-31, hands-on check on the Mac)

- **Question:** the properties are a tab with the hierarchy. A double click on their title makes them float, and a second one docks them again, but behind the hierarchy, as if they were gone. Only a drop brought them to the front: there Qt does it itself.
- **Choice:** whoever docks a panel wants to see it, so it comes to the front each time, also after a double click or its button.
- **Not for layouts:** a stored layout and Restore Frames bring back the tab that was in front. They forget the move first (`SettlePanels(true)`).
- **Reverse:** the `raise()` in `SettleMove`.

## 331. Taken back: a panel that comes into a column and is too high for it shares the height of the one next to it (2026-12-31)

- **Was:** beside another panel the properties are as high as the window. Dropped below one from there they don't fit, and Qt gives them their least height. `ShareHeight` gave them a share of the height of the one next to them.
- **Taken back the same day,** by the maintainer's decision for Qt's defaults (251): nobody had asked for it, and the user can set the height by hand.

## 340. The least height of a window counts the bar at the top, but not the tools beside the content (2026-12-31, part 10, task 1)

- **Question:** the map needs 200 points of height. The bar takes some of the window's, and a column of tool buttons is higher than 200. How low can the window be made?
- **Choice:** menu bar, top bar and 200 for the map. The tools get the height that the map has. If they asked for theirs, the window could not be made low any more, or Qt would let the middle end below its lower edge. In a window that low the last tools are cut off.
- **A stored layout with the bar elsewhere than at the top** counts as damaged, as the user can't move it there: all is then as in a new window.
- **Reverse:** `XWinQtImpl::SetLeastHeight`, and the line for `top_bar` in `XWin::SetPanelLayout`.

## 341. Taken back: in a small window the panels are measured against the map with its tools (2026-12-31, part 10, task 1; gone the same day)

Nothing is measured any more, see 360. The tools beside the map keep their width, as before.

## 345. The side of the button of a panel at the bottom is stored behind Qt's layout (2026-12-31, part 10, task 11)

- **Question:** a panel above or below the map keeps its button in the strip at the side where it was docked last (16). Qt's layout knows nothing of that, so in the next window the button was at the side where the panel is at first. Where is the side stored?
- **Options:** not at all; a pref of its own; two bars per side, which Qt would store; behind Qt's layout in the same text.
- **Choice:** the last one: `|id` for each panel at the top or bottom that has its button at the right. Without one the text is as before, so stored layouts stay valid and `layout_version` doesn't change.
- **A layout from before this change** with the hierarchy or the properties at the bottom shows their button at the left once, as no name means left. Only builds of this branch have written such ones.
- **An older build of this branch** can't read a text with such a name, and starts with the first layout. No released WED has panels.
- **Reverse:** the loops in `XWin::GetPanelLayout` and `XWin::SetPanelLayout`.

## 370. The list of a tool option writes whenever its choice changes, not only at `activated` (2026-12-31, part 10, task 3)

- **Question:** the plan writes at `QComboBox::activated`. That comes only from the mouse and keys, not if code sets the choice, as `textureEditor` does, which has to pass unchanged.
- **Choice:** `currentIndexChanged`. For the user it is the same moment: Qt sends it just before `activated`. While the option itself fills the box, it writes nothing.
- **Reverse:** the `connect` for `mList` in `WED_ToolOption`'s constructor.

## 371. A tool's list closes if its entries change while it is open (2026-12-31, part 10, task 3)

- **Question:** the runways of a taxi route can change while their list is open: another airport, or an agent's edit. What then?
- **Choice:** the list closes without a choice, and has the new entries when it is opened again. The keyboard stays with the box.
- **Not chosen:** to change the rows under the mouse, as a click would then pick another runway than the one that was read; or to wait until the user has chosen, as that one may be gone.
- **Reverse:** `CloseList()` in `WED_ToolOption::Show`.

## 355. An export deletes only what looks like its own DSF (2026-12-31, part 9)

- **Question:** `export/last` is in `earth.wed.xml` and names the files that the next export deletes. A package from somebody else could name any file of the user.
- **Choice:** only names of the form that WED writes, `+40-080/+42-071.dsf`, count. The others are forgotten without a word.
- **Backslashes:** WED 2.5.2 on Windows wrote `+40-080\+42-071.dsf`. They become `/` first, so such an old DSF is still deleted, and one that is written again stays.
- **Links:** if `Earth nav data` or the folder in it is a symlink, nothing in it is deleted, as it can lead out of the package. On Windows this sees symlinks, not junctions.
- **Cost:** who has linked these folders on purpose keeps old DSFs there.
- **Reverse:** `DSF_export_info_t` in `WED_OrthoExport.cpp`.

## 356. A CMYK JPEG isn't loaded (2026-12-31, part 9)

- **Question:** JPEGs with four colours wrote past a buffer. Refuse or convert them?
- **Choice:** refuse, as any other picture that WED can't read. Adding one as an orthophoto says so. libjpeg doesn't convert them to RGB, and programs disagree whether the values are inverted.
- **Reverse:** `read_jpeg` in `BitmapUtils.cpp`.

## 372. The option of a sign is another one when its code can't be read (2026-12-31, part 10, task 4)

- **Question:** a code that the parser refuses is a text field, a readable one a button with a popup. The kind of the property is the same, so what happens when the value changes from one to the other, by typing or because a document brings another one?
- **Choice:** `WED_ToolOption::Matches` says no, as for another kind, and whoever has the options makes a new one from the event loop. Until then the old one shows and writes the code as it is.
- **Not chosen:** to change the control inside the option. It would be deleted while Qt still uses it, as it is the user's Return in it that makes the code readable.
- **Reverse:** `Matches` returns `IsSame()`; then a button for a code that can't be read opens nothing.

## 373. The popup of a tool option stays open if the tool changes (2026-12-31, part 10, task 4)

- **Question:** a list closes if its entries change (371). Does the popup of a set?
- **Choice:** no. In it the user may have ticked something already, which counts as typed: `Sync` leaves it alone. At the end the ticks go over the value that the tool has then, and what isn't in the popup stays.
- **Not chosen:** to close it. That would lose the ticks, or write them at a moment that the user didn't choose.
- **Whoever changes the tool on purpose** calls `EndEdit(true)` first, as for a field.
- **Reverse:** compare the choices in `Sync`, and call `EndEdit`.

## 374. What is ticked in a popup counts if its option is hidden (2026-12-31, part 10, task 4)

- **Question:** the option, or a row of a tool bar with it, can be hidden while the popup is open, for example when another tool is chosen. The popup closes then. What about the ticks?
- **Choice:** they are written, from the event loop, as Qt saves a text field that is hidden. If the option is deleted right away, or disabled, nothing is written.
- **Reverse:** `EndTyping(false)` in `WED_ToolOption::hideEvent`.

## 346. WED ends the drag of a floating panel if Qt misses its end on the Mac (2026-12-31, hands-on check on the Mac)

- **Question:** a floating panel dragged to the bottom of a column stayed floating, left a gap there, and the close of the document crashed. A plain program with Qt 6.12.1 does the same. The crash has to go; does the drag that doesn't end need something of our own?
- **Cause:** the title belongs to the system, and the window falls behind the pointer once its lower edge has reached that of the screen (seen with synthetic input; it seems to be the system's resistance at edges). The pointer is then below the title when the button goes up, and Qt passes on only what happens on the title (`-[QNSWindow sendEvent:]`).
- **Choice:** yes. The place is an ordinary one to drop a panel, and a slow drag misses the title more surely than a quick one. The panel gets the release that Qt would have sent, as soon as an event comes with no button down. Where the panel lands is Qt's.
- **Not chosen:** titles drawn by Qt for floating panels, which would look foreign on the Mac.
- **The crash** is prevented for itself, for a close, Restore Frames or a stored layout by a command while the button is down (`XWinQtImpl::EndPanelDrags`).
- **Reverse:** `XWinQtDock::nativeEvent` with `mTitleHeld`, once Qt sends the release.

## 375. The current tool looks like any pressed button (2026-12-31, part 10, task 5)

**Replaced by 401:** its picture is marked too.

- **Question:** the plan has the current tool's icon in `HighlightedText` on `Highlight`. Qt's own pressed button has a frame and a slightly darker or lighter ground. Is that enough?
- **Choice:** Qt's. In light and dark it can be told from the others, as the buttons of the panels at the edge of the window can. It is less striking than the blue of the old tool bar.
- **Reverse:** in `WED_MapFrame`'s constructor, a style of its own for the buttons that fills a checked one, and `HighlightedText` in `ToolIcon` for `QIcon::On`.

## 376. The tools' icons have the size of the icons in a tool bar, whatever the size of the text (2026-12-31, part 10, task 5)

- **Question:** the plan lets them grow with the font, from 24 to 36 points, and the arrows of the tilt buttons too.
- **Choice:** `PM_ToolBarIconSize`, 24 points here, and Qt's arrows. With text twice as large they are small beside it, but as easy to read as before, and more tools fit into a low window.
- **Reverse:** `setIconSize` in `WED_MapFrame`'s constructor, and an event filter for `FontChange`.

## 377. The row behind ">>" stays open while the keyboard is in the options bar (2026-12-31, part 10, task 5)

- **Question:** Qt closes the row when the mouse leaves the bar. With a half-typed name in it the next letters would go to the map and choose tools, and Backspace would delete the selected objects.
- **Choice:** it stays open until the keyboard goes elsewhere, for example with Return, Escape or a click on the map. That also holds with the keyboard in an option of the first row: there is one simple rule for the bar.
- **When the keyboard goes,** the row closes if the mouse isn't over the bar. Where that is, `QCursor::pos()` says too, as Qt on the Mac can miss that it has left.
- **Left to Qt:** a click on ">>" closes the row, also while something is typed in it. The value is written then.
- **Without Qt's animation,** whatever closes it: options that come while the row rolls up would stay hidden.
- **Reverse:** `OptionsBar` in `WED_MapFrame.qt.cpp`, a `QToolBar` instead.

## 378. Escape in a panel is a key that nobody took, not a shortcut (2026-12-31, part 10, task 9)

- **Question:** the plan has a `QShortcut` for each dock. Qt asks for shortcuts before the focused widget sees the key, so each editor, list and popup, also a later one, would have to claim Escape with `ShortcutOverride` first, else its text would be saved or left open.
- **Choice:** `keyPressEvent` of the dock. Qt itself passes on to it what no widget in the panel has used. Nothing had to change in the editors of the table and the hierarchy.
- **A search** is a `QLineEdit` with a clear button. It is cleared first; other fields keep their text.
- **The titles of panels that are behind each other** belong to the window, not to a panel: Escape does nothing there, as before. Tab goes on from them to the map.
- **Reverse:** `XWinQtDock::keyPressEvent`.

## 379. A held Escape does one thing only (2026-12-31, part 10, task 9)

- **Question:** Escape in a panel gives the keyboard to the map while the key is still down. Its repeats would then reach the map's tool, and drop a shape that is half drawn.
- **Choice:** the panel and the map ignore repeats of Escape. No tool has a use for them, as the first press already drops all.
- **Return and Enter too,** on the map: from an option of a tool their repeats finished the shape, and Undo doesn't bring back a half-drawn one.
- **Reverse:** the condition with `Key_Escape` in `XWinQtImpl::KeyEvent`, and `isAutoRepeat` in `XWinQtDock::keyPressEvent`.

## 380. What isn't a number in the prefs of a tool counts as before (2026-12-31, part 10, task 7)

- **Question:** numbers of the tools' options are now read with their decimals and unit. What about text that no WED should have written: "45,5", "20 km", "nan", "inf"?
- **Choice:** as older versions read it, except for the decimals: what follows the number is ignored unless it is exactly the other unit of a length, and "nan" and "inf" are 0. So no tool gets a number that isn't finite.
- **Not chosen:** the tool's default for such a value. It is saner than 0, but another result than before for the same file.
- **Reverse:** in `WED_MapPane::FromPrefs`, no `SetNthProperty` for such a value.

## 360. How wide the panels are when a document opens is left to Qt (2026-12-31, part 9, maintainer's answer)

- **Question:** how narrow may the map be on a small screen? The maintainer: "whatever is easiest in the code, I don't have a strong preference". We had about 100 lines that measured the panels after the window was shown, and once more when the system maximized it.
- **Choice:** the stored layout, or the first one, goes to Qt's `restoreState` once, after `Maximize()` and before `Show()`. This replaces the rule for small windows in 174, and 261 and 341.
  - Qt keeps a layout that is too wide for a hidden window that is to be maximized, and applies it when the window has its size.
  - A new document's window is 1280 wide before it is maximized, not 1024. At 1024 the panels were 14 points too narrow each and stayed so: Qt thinks that they fit, as it doesn't count the strips at the edges yet.
- **What stays, and what was seen without it:**
  - `XWinQtImpl::RestoreLayout`: a second `restoreState` while Qt has its copy crashed (Restore Frames right after the opening).
  - The layout is stored only if the user has changed it (`XWin::HasUserLayout`): after a document in a window of 800 the next one, maximized, had 174 for the library and 350 for the properties, instead of 300 and 476.
  - The event in `XWinQtImpl::ShowWindow` (Windows): in the simulation the maximized window was 598 x 773.
- **Seen:** a new document looks as before: the map has 514 with its tools at 1366, 1068 at 1920, and all tabs can be read. A layout of the user with 400 and 700 beside the map comes back at 1920. At 1366 it leaves the map its least width, 200 with the tools; before it was 476.
  Dragging the edge or Restore Frames helps.
- **On a very slow system** the window can get its size later than the 150 ms that Qt keeps the layout. Wide panels of the user are then narrower, for a new document about as much as they need more than 1280. That isn't stored, so the next document can have them again. Seen only in a test with 10 busy processes.
- **What the user has changed** is found by comparing: if the layout just before the window gets another size is the one that it was shown with, the one just after it takes its place. So it doesn't matter when the system maximizes the window. On Linux that is after `Show()`, and at first each new document stored what its screen had made of the panels: a library of 600 was 345 after a look at 1366. Not chosen: a time after the opening in which all counts as the system's, as `GUI_Window` has it for the size of the window. It could lose a quick change of the user, or store one of a slow system.
- **Reverse:** the commit. `SetPanelLayout` would have to come after `Show()` again.


## 390. Screenshots of the map show the buttons on it, and not the tools beside it (2026-12-31, part 10, task 6)

- **Question:** the regions "window" and "map" of `capture_screenshot` were WED's own drawing, with the tools and their options in it. Now these are Qt widgets round the map. What should an agent see?
- **Choice:** both regions are the OpenGL area, as before, with the tilt buttons that lie on it. "full" shows all the rest. So the coordinates of a click are still those of the picture, in both spaces.
- **Not chosen:** a region with the tools and the bar. The bar is as wide as the window, so that would be "full" again.
- **Goes with it:** a click of an agent on a tilt button reaches the button, not the map below it. `origin_in_window` in the answer was always 0, 0 now, and is gone.
- **Reverse:** `capture_screenshot` in `WED_MCPToolsMap.cpp`.

## 391. What is typed in an option of a tool is also kept at Undo and Redo (2026-12-31, part 10, task 6)

- **Question:** Undo drops what is half typed in the hierarchy and the properties. And in the options of a tool?
- **Choice:** it is saved, as before any other command. It is no data of the document, so Undo couldn't bring it back or take it away. While the keyboard is in the field, Ctrl+Z is for the text in it anyway.
- **Reverse:** `WED_DocumentWindow::EndEdits`.

## 392. Pictures of lines are smaller in the options than in the properties (2026-12-31, part 10, task 6)

- **Question:** a list with pictures of lines ("Markings", "Lights") was 4 points higher than the other options, so the map got smaller with Taxiway, Hole, Boundary and Taxilines.
- **Choice:** there the pictures are as high as the text. The bar keeps its height, and the map its size.
- **Not chosen:** a bar that is always as high as such a list. It takes room from the map with every tool.
- **Reverse:** `setIconSize` in `WED_ToolOption::SetSizes`, and a higher `Strut` in `WED_MapFrame.qt.cpp`.

## 393. An option that is typed when a document closes is stored only with the document (2026-12-31, part 10, task 8)

- **Question:** the plan wants a typed option in the prefs after closing, and no question for a document without changes. Both at once don't go: options are written only when the document is saved.
- **Choice:** what is typed counts as if it was entered with Return. If the document is saved while closing, the option is in it. If it has no changes, WED doesn't ask, and the option is gone, as every option that was changed since the last save, before and after the port.
- **Not chosen:** saving a document without changes just for that, or asking. In a document with changes Ctrl+S stores all options. In one without changes it can be used only while something is being typed, so an option that was already entered with Return can't be stored alone, as before the port.
- **Reverse:** `WED_Document::TryClose` would have to write the options into WED's own preferences, for all of them and not only the typed one.

## 394. A click on a panel's title still gives the keyboard to its list (2026-12-31, part 10, task 10)

- **Question:** the docks take the focus with a click on their title or an empty place in the panel, and hand it on to the list. Qt doesn't do that by itself. Can it go?
- **Choice:** it stays. Without it such a click no longer enters what is half typed in an option of a tool: the text stays in its field, and the tool keeps the old value until the focus moves. Tried; `clickInLibraryEndsEdit` failed in
  the rows "margin", "title" and "preview's title" on both systems. In `WEDQtTest` nothing else did.
- **For the other side:** the typed text stays in its field with the keyboard, and `typedOptionIsUsed` passes without it, so a click into the map, a command or another tool enters it. If that is enough, it can go.
- **Reverse:** take `dock->setFocusPolicy(Qt::ClickFocus)` out of `XWin::AddPanel`, `focusInEvent` out of `XWinQtDock` and the last lines out of `XWin::MousePanel`; commit f7a01e28d has all of it, with the tests but for those three rows.

## 440. Problems in an apt.dat are told once for each import (2026-12-31, leftovers)

- **Question:** the alert came inside the open command, once for each file. After the command there is one place for it. What if several packs of the Gateway have problems?
- **Choice:** one alert after the commit, or after the abort if nothing was imported. The text is the same as before and names no airport; `WED_Log.txt` has the details of all.
- **Not chosen:** the reason that an `apt.dat` can't be read in the text of the Gateway's dialog. It names a temporary file, and the dialog says already that the pack has no airport.
- **Reverse:** the return values of `WED_AptImport` and `WED_ImportOneAptFile`.

## 441. A click that leaves the selection as it was is no change (2026-12-31, leftovers)

- **Question:** one click on the empty map of an unchanged document made WED ask to save when it was closed. The WED from before the port does the same (tried with MCP: `dirty` is true after the click, with an empty undo list).
- **Choice:** the tool aborts its command if the selection is the same as at the press. A click on the only selected object, or a box round just what is selected, made a step "Change Selection" that did nothing; now it makes none.
- **Unchanged:** a click that does change the selection is a step, and the document asks to save. So is what an empty command means to `WED_Archive`. A click on a handle without a move is still on the punch list.
- **Reverse:** `WED_HandleToolBase::CloseSelection`.

## 442. Letters in the menus that were there twice (2026-12-31, leftovers)

- **Question:** Alt+F, P only marked one of "Preferences..." and "Import Orthophoto...". A test over all menus found four more pairs. Which item of a pair keeps its letter?
- **Choice:** the one that has no other free letter, or the more usual one. New: File, Import Or**t**hophoto; Edit, **A**lign and Ort**h**ogonalize; View, Sl**i**ppy Map and **3**D Preview Window. Kept: Preferences P, Move Last L, Crop Unselected O (all its letters are taken),
  Show Line Markings L, Toggle World Map W.
- **The Mac** shows no such letters, so nothing changes there.
- **Reverse:** the `&` in `WED_Menus.cpp`; `menuLettersAreUnique` says which are free.

## 443. Quitting says that a stopped upload may have arrived (2026-12-31, leftovers)

- **Question:** the dialog of an upload blocks WED's windows, but a logout, the Mac's Dock and an agent can still quit WED. The upload then ended without a word, though the Gateway may have the airport.
- **Choice:** an alert with the airport's name and the sentence of a failed upload, after the documents have closed. It is told once. If the user cancels the quit at another document, it comes all the same, as the upload is gone.
- **If the answer is there already** and the dialog's timer hasn't seen it: the dialog stores the new ID when it hears `msg_DocWillClose`, before the document asks whether to save. An answer that comes later, while the document saves, is too late to be
  stored; the alert then has the ID, or says why the upload failed. A user who discards the changes also discards an ID that was stored.
- If the form of a later upload has shown the warning, the alert at the next quit doesn't repeat it.
- **Not covered:** a logout that allows no questions, and a lost display. WED can show nothing then.
- **Not chosen:** to ask before, or to wait for the answer. Then the ID could still be stored, but it is another dialog in the way of a logout. Ruled on 2026-12-31: quitting only tells.
- **Reverse:** `WED_TellCutUploads`.

## 450. The map fits its stored area to the window until the user moves the view (2026-12-31, view of the whole world)

- **Question:** a document window gets its real size only after it has read the stored view: when the panels are laid out, and later still if it is maximized. The scale was then the one for another size. When does the map take the stored area for good?
- **Choice:** at each new size it shows that area again, until anything else changes the view (zoom, pan, a command). The texture editor does the same. No event says reliably that the last size has come.
- **What it costs:** who makes the window higher or lower before the first zoom or pan gets a larger or smaller scale, not more or less of the map. The width of the panels doesn't matter, as the height decides.
- **Reverse:** `WED_Map::ShowStoredArea` and `SetBounds`.

## 430. The tools are two columns beside the map, their options a bar across the window (2026-12-31, part 10; written down in task 12)

- **Question:** where do the tool buttons and the options go, now that they are widgets?
- **Options:** the tools in the tool bar area at the left of the window; one row of tools at the top; the options inside the frame of the map; tools beside the map and options across the whole window.
- **Choice:** the last one, nearly where they were in the old window. Tried with stand-ins: at the left of the window the tools are 350 points away from the map as soon as the library is open, one row of them costs 38 points of height and needs a window of 784, and the ten options of Runway want 1455 points, more than the map has.
- **What it costs:** the panels at both sides begin about 34 points lower.
- **Reverse:** `XWin::AddTopBar` and `XWin::AddContentTools`, and their calls in `WED_MapFrame`.

## 431. The tools keep their old pictures, as a mask (2026-12-31, part 10; written down in task 12)

- **Question:** `map_tools.png` is light grey on dark grey. What do the buttons show in a light theme?
- **Choice:** how light a pixel is becomes its opacity, filled with the color of the button's text (`ToolIcon`). So one picture is right in light and dark. A cell has 38 pixels and is shown at 24 points, so it is also sharp enough on a screen with scale 2.
- **Not chosen:** 29 new icons as vectors. That is a designer's work, and only changes `ToolIcon`.
- **Reverse:** new pictures in `ToolIcon`.

## 432. The letters of the tools are no shortcuts of Qt (2026-12-31, part 10; written down in task 12)

- **Question:** with `QAction`s and shortcuts the letters would pick a tool from every panel. Should they?
- **Choice:** no. They stay in `WED_MapPane::Map_KeyPress` and work when the map has the keyboard; the tool gets the key first. Tried: as shortcuts of the window they take each letter from the search by typing in the library and the hierarchy. They would also pass by the rule that commands wait while a mouse button is down.
- **Goes with it:** Escape in a panel gives the keyboard back to the map (378), and the tool tips show the letters. So 24 stays as it is.
- **Reverse:** a `QAction` with a shortcut for each button in `WED_MapFrame`.

## 433. Frames in the dark and "..." in lists are repaired for all of WED (2026-12-31, part 10; written down in task 12)

- **Question:** in the dark Fusion draws the frame of a field in nearly the color of its ground, and a list cuts its text without a sign. The options bar shows both all the time. Repair it there, or everywhere?
- **Choice:** everywhere, in `XQtStyle`, the `QProxyStyle` that WED has on Linux for check boxes in the dark. The frames of fields, numbers and text areas, and only on a dark ground without the focus; high contrast stays Fusion's. Windows and the Mac have styles of their own.
- **Reverse:** the branches for `PE_FrameLineEdit`, `PE_Frame`, `CC_SpinBox` and `CE_ComboBoxLabel` in `src/UI/XQtApp.qt.cpp`.

## 434. The options of the tools are stored with their unit, and hidden ones not at all (2026-12-31, part 10; written down in task 12)

- **Question:** the prefs had whole numbers without a unit, so 45.5 came back as 45, and 30 feet as 30 metres if the unit was changed in between. All hidden options had the same key, so the last one won.
- **Choice:** numbers with their decimals, a length with "ft" or "m" behind it. An option that is hidden while WED saves isn't written and starts with its default. Older versions of WED still read these numbers, up to the decimal point.
- **What it costs:** the runway and size of Taxi Routes, while it is set to ground trucks, and the baggage cars of Truck Parking, while another truck is chosen, are back at their defaults in the next session.
- **See also** 380, for what isn't a number.
- **Reverse:** `WED_MapPane::ToPrefs` and `FromPrefs`.

## 435. `GUI_SimpleScroller` and `GUI_PopupButton` went, though nobody used them before the port either (2026-12-31, part 10; written down in task 12)

- **Question:** the rule of the project is to list what looks dead, not to delete it. These two had no user before.
- **Choice:** deleted with the other controls. They are user interface logic of our own, which this port is there to remove, and they don't compile without `GUI_Control`, which went.
- **Reverse:** commit c2fa2b4bd has them.

## 436. The map has no scrollbar (2026-12-31, part 10; written down in task 12)

- **Question:** the horizontal scrollbar was taken away in December 2019 and came back within a week, one system after the other, as the map stayed blank without it. Nobody wrote down why. Keep one, as a `QScrollBar`?
- **Choice:** no. The map is moved with the right mouse button, on the Mac also with Ctrl or two fingers. A size of 0, by which a zoom would divide, is ignored now (`SetPixelBounds`), and `mapWithoutScroller` looks at the first frame on the screen.
- **What it costs:** who moved the map with the bar has to learn another way.
- **Reverse:** a `QScrollBar` in the grid of `XWin::AddContentTools`, and in `WED_MapZoomerNew` what 0c8a52b2c took out.

## 437. No menu lists the panels (2026-12-31, part 10; written down in task 12)

- **Question:** the plan of the whole port wants a menu with the panels.
- **Choice:** none. The strips at the edges list them, with their state, and `View > Restore Frames` brings all back.
- **Reverse:** `QMainWindow::createPopupMenu` makes such a menu.

## 438. The 3D preview window stays as it is (2026-12-31, part 10; written down in task 12)

- **Question:** it is the last other window with `GUI_Pane`s. Should it become a widget too?
- **Choice:** not now. It has no controls, so a user would see no difference. It shares `GUI_Window` with the map, whose rules for the mouse and for commands during a drag the tools need. It is for the plan of a new 3D view.
- **Reverse:** nothing to take back.

## 401. The current tool's picture is drawn in the colors of a selection (2026-12-31, hands-on check on the Mac)

- **Question:** the Mac's style draws a checked button like any other while its window isn't active. With the library in a window of its own, a click there left no sign of which tool is the current one. This replaces 375.
- **Choice:** the icon engine fills the picture's square with `Highlight` and draws in `HighlightedText`, on all systems. The frame round it is still the style's button, 5 points wide on the Mac: a gray rim in the active window, the color of all buttons in an inactive one.
- **The active colors, always.** The Mac's inactive `Highlight` has a contrast of only 1.1 (dark) and 1.2 to 1.3 (light) to the button beside it. The active one has 1.3 and 1.4 to 1.5, and is blue among gray. The window's title shows already whether it is active.
- **Not chosen:** a style sheet or a button that draws itself, to fill the whole button.
- **Reverse:** the commit. In `ToolIcon::pixmap` only `ButtonText` is left then.

## 420. The map shows the cursor of the window (2026-12-31, part 11, task 1)

- **Question:** at each move of the mouse, WED gave the map and the 3D preview the arrow as a cursor of their own. That came from the code for the cursors of splitters, which are Qt's now.
- **Choice:** it goes with that code. A widget without a cursor shows that of its window, as Qt does by itself: the arrow, and at the edge of a panel for a moment perhaps still that of the splitter.
- **Reverse:** `content->setCursor(Qt::ArrowCursor)` in `XWinQtImpl::SetContent`.

## 421. No timer repeats a drag in the map while the mouse is still (2026-12-31, part 11, task 1)

- **Question:** `GUI_Window::Timer` scrolled lists during a drag and drop. It could also repeat `MouseDrag` for a held button, but nothing had started it for that for a long time: that line was a comment. Keep that half?
- **Choice:** no. Nobody starts a timer of a `GUI_Window` any more.
- **Reverse:** commit "Panes and XWin's callbacks take no drags any more" has the function. A map that scrolls by itself at its edge would need it.

## 422. Nobody can refuse to lose WED's own focus (2026-12-31, part 11, task 1)

- **Question:** `AcceptLoseFocus` and `AcceptFocusChain` go, as nothing overrides them. `LoseFocus` and `FocusChain` had a parameter only to pass them by. Keep it?
- **Choice:** it goes too, or it would look as if it did something. A branch that still calls `FocusChain(1)` doesn't compile after a merge: write `FocusChain()`.
- **Reverse:** `GUI_Commander.h` and its callers.

## 470. A road without sidewalks says so in the list (2026-12-31, fixes after the last review)

- **Question:** X-Plane's road files name such a type "local/wet" or "hwy_4/city/wet". The old selector showed "<no sidewalk>" for the last part, the new list showed the raw name. Which?
- **Choice:** the explanation, in the list, in the table and in the option of the road tool: "local <no sidewalk>", "hwy_4/city <no sidewalk>". Only the text: the document keeps the number of the type.
- **Reverse:** `RoadLabel` in `WED_PropertyEdit.cpp`.

## 460. The MCP server serves no request with an `Origin` (2026-12-31, part 11, repairs from review C)

- **Question:** a web page from a server on this computer could use the MCP server. Ask for `Content-Type: application/json`, which a page can't send without asking first, or refuse each request with an `Origin`?
- **Choice:** refuse each `Origin`. It is less code than before, and it also stops a page with DNS rebinding, which may send any `Content-Type`. Browsers send `Origin` with every POST, and GET and DELETE do nothing here.
  Claude Code 2.1.358 and `wed_mcp.py` send none (looked at with a server that prints the headers). A check of `Host` would add nothing.
- **Cost:** a client that runs in a browser gets 403.
- **Reverse:** `origin_ok` in `WED_MCPServer.cpp`.

## 461. The MCP server catches only what jsoncpp throws (2026-12-31, part 11, repairs from review C)

- **Question:** a value of a wrong type in an argument ended WED. Catch that, or every `std::exception`?
- **Choice:** only `Json::Exception`. A failed assert throws a `std::exception` too. After one nobody knows what state the document is in, and WED ends then in a menu command too.
- **Reverse:** the `catch` in `WED_MCPServer::RunTool`.

## 462. Tools that can write a file are never announced as read-only (2026-12-31, part 11, repairs from review C)

- **Question:** `dump_document` and `capture_screenshot` write a file only with a `path`. MCP has one hint for a tool, none for a call.
- **Choice:** not read-only, and destructive, as `export_apt`: a client that lets read-only tools run without asking would else let them replace any file. So a client can ask for each screenshot, too.
  `validate` stays read-only. It writes only its report, always at the same place in the package.
- **Reverse:** the two flags in `WED_MCP_RegisterDocTools` and `WED_MCP_RegisterMapTools`. Without the question for each picture: a tool of its own for writing the file.

## 463. WEDQtTest.cpp is split by area, its two classes stay whole (2026-12-31, part 11, task 6, step 1)

- **Question:** a class of tests for each file, or the two classes that there are, with the code of their tests in several files?
- **Choice:** the two classes. Tests of one area are not together in the order of a run, and that order matters (`test-costs.md`, part A). `WEDQtTest.h` declares all tests in that order, and `WEDQtTest_*.cpp` have their code. So the
  names, the order, the parts of `TakePart` and the runners stay as they were, and `init` and `cleanup` are there once.
- **The price:** a new test needs a line in `WEDQtTest.h`, and a change there builds all files with tests anew. A change in a test builds only its own file.
- The code in the new files is indented by one tab, as it was in the class: the lines are the same, so `git diff --color-moved` shows what has moved, and `git blame --minimal -C -C` finds who wrote them. Without `--minimal` git gives up, as the old file is too long.
- Helpers of one area are in its file, all others in `WEDQtTest.h`. What was `static` is `inline` there, so that all files share one `sAlerts`.
- **Reverse:** the commit.

## 475. What the user has done to the panels is still found by comparing before and after (2027-01-01, part 11, a test that failed now and then)

- **Seen:** on Wayland the layout was sometimes stored after `XWin::Resize` of a maximized window, though the user had changed nothing. That call hides the window, changes its size and shows it again.
- **Cause:** if something in the window has asked for another size just before (`updateGeometry`), Qt's layout waits for a `LayoutRequest`. What that was in the failed runs we don't know, only that the layout was waiting in each. `QWidget::show` doesn't wait: it lays out the panels at once, for the new size, and sends the `Resize` after that. We looked at the layout
  only at the `Resize`, saw another one than before, and took it for the user's. On a busy system the `LayoutRequest` is late more often: 43 of 240 with eight at once and eight busy processes beside them.
- **Choice:** `XWinQtImpl::ShowWindow` looks before `show()` and takes over what it finds after it, if the user had changed nothing until then. It did that already when a window is shown for the first time. What is compared: 495.
- **Not chosen: follow what the user does, instead of comparing.** Qt has no signal for a dragged separator. `visibilityChanged` also comes when the window is hidden, and `dockLocationChanged` from code as well. So it needs the mouse events of the window, a list
  of all other ways, and a flag for our own calls. That is more code, and a way that is forgotten loses a layout of the user, where comparing at worst stores one too many.
- **What users notice:** nothing. WED calls `XWin::Resize` for a document window only in its constructor, before it is shown. The window of the 3D preview has no panels.
- **Reverse:** `untouched` in `XWinQtImpl::ShowWindow`.

## 476. Qt forgets its copy of a layout at the first press of the mouse (2027-01-01, part 11, a crash in a test)

- **Seen:** `onlyTheUsersLayoutIsStored(wide, moves the preview)` crashed now and then on the Mac, and once on Wayland, on busy systems.
- **Qt's fault (6.12.1):** if a stored layout is too wide for a window that is to be maximized, Qt keeps a copy of it, `QMainWindowLayout::restoredState`, until 150 ms after the last layout. Each layout in that time puts the panels back to it. What it points to can be gone by then:
  - `addDockWidget` for a panel that is docked already deletes its `QLayoutItem`. `takeAt` takes that out of `savedState`, "to prevent crash", but not out of `restoredState`. That is what the test did. Only a program can, and WED doesn't.
  - A drag keeps the item, but deletes separator widgets. Qt has those only if separators are one pixel wide, as in the Mac's style.
- **Can a user get there?** On the Mac in principle, with a whole drag within about 150 ms of the last layout. On all systems the drag can be undone by the next layout.
  - On the Mac: the copy was there in all 46 runs of the test that crashed, and gone in all 114 that passed. Layouts came up to 209 ms after the window filled the screen, so the 300 ms of the test were no safe wait. 84 drags with a real mouse didn't crash, 11 of 11 with events handed straight to Qt did.
  - On Linux, with the copy kept for ever and freed memory never used again, 24 things that a user or our code does, each with and without tabs and animations: on X11 with separators of one pixel a drag to another place and back crashed 4 of 4, with normal ones nothing did but `addDockWidget`.
    Closing and showing, the strip, full screen, Restore Frames and closing the document, which all work without a press, didn't crash.
- **Choice:** before each press, the application's filter has Qt forget the copy in the window that is pressed, or that the pressed floating panel belongs to, in the way `RestoreLayout` does. Then it lays out the window at once: what Qt takes over from the copy has the sizes for a larger window, and a drag would begin with wrong places.
- **Why not earlier,** as soon as the window has its final size: nothing says which size is the last one, which is why Qt has a timer. Too early, and the panels lose the widths that the copy is for (360).
- **Price:** if the user presses the mouse in a window before the system has maximized it, the panels keep the widths that fit the small one.
- **Reverse:** `ForgetLayoutCopy` in `XWin.qt.cpp`, and `layout_copy`.

## 495. Whether the user has changed the panels is told from what can be seen of them (2027-01-01, layout of the panels)

- **Question:** the layout is stored only if the user has changed it (174, 360). That was found by comparing (475) Qt's `saveState`, which also has the least size of each panel in it. The first look at the Texture tab makes that of the properties 14 points higher.
  Nothing moves, but WED stored the layout. From a small window the next documents then got its narrow panels: at 800 the library has 139 and the properties 317, instead of 300 and 478.
- **Choice:** compare for each panel its side, its place and size, whether it is closed or floats, and the order of the tabs. What is stored is still Qt's `saveState`.
- **Not chosen:** a fixed least size for each panel. Qt takes it from the widget in the panel, and one that is set there can't be squeezed any more in a low window.
- **Left:** if the properties are at their least height, a look at the Texture tab really moves the separator by up to 14 points, and that is still stored. By reading, it needs a window less than about 300 high,
  or a layout of the user's with the properties that low.
- **Who notices:** nobody, except that narrow panels no longer come from nowhere.
- **Reverse:** `XWinQtImpl::PanelPlaces`.

## 500. `GUI_Pane` and `GUI_Window` stay as the host of the map (2027-01-01, part 11, tasks 1 and 7)

- **Question:** the map, the texture editor and the 3D preview are the last that use them. Should the map become an `XWinQtCanvas` of its own?
- **Options:** replace the host; or take out only what the old controls needed.
- **Choice:** the second. Popups, focus traps, drag and drop, tips and cursors of panes are gone. For the 3D preview see 438.
- **Reason:** the map's tools and the MCP server rely on the host: it keeps the mouse for a pane during a drag, and holds commands back until the button is up. A change would touch all tools, and a user would see nothing of it.
- **Cost:** newcomers have to learn a layer of our own. It belongs to the plan for a new 3D view, if one comes.
- **Reverse:** nothing to take back. What went is in the commits of part 11, task 1 (420 to 422).

## 501. Files that had no user before the port either are listed, not deleted (2027-01-01, part 11, tasks 2 and 7)

- **Question:** the search for dead files also found sources, headers and pictures that the port didn't orphan. Delete them too?
- **Choice:** no. Only what the maintainer had decided on and what the port left without a user is deleted. The rest is in the punch list, "Files without a user, to be decided".
- **Reason:** the project's rule: code that looks dead is flagged, as some of it is for one platform or another tool.
- **Cost:** they stay in the repository, and some of them in every WED, until somebody decides.
- **Reverse:** delete what the entry names.

## 502. The article on the GUI is three articles (2027-01-01, part 11, tasks 4 and 7)

- **Question:** `gui-framework.md` had more than 700 lines about two layers and the tests. The plan had two articles.
- **Choice:** three: `gui-framework.md` for `src/GUI`, `qt-window-layer.md` for the window layer on Qt, and `qt-tests.md` for the test programs and the sanitizers. `scripts/check_links.py` checks the links between them.
- **Reason:** who writes a test doesn't need the window layer, and the other way round.
- **Cost:** links from outside to sections that moved are broken. Older entries of `log.md` still name `gui-framework.md` for what has moved.
- **Reverse:** put the files together again; `check_links.py` shows which links to change.

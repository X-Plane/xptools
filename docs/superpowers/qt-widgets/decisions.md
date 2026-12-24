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

- **Question:** how are the Gateway import, Gateway export and metadata update dialogs recorded?
- **Options:** open them against the real servers; leave them out.
- **Choice:** left out, and listed in `baseline.md`.
- **Reason:** an automatic run should not contact the public Gateway.
- **Reverse:** take the pictures by hand from a build of the baseline commit.

## 3. WED reads the names of the panels in a stored layout itself (2026-12-24, Task 2)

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
  deliberate, and the item then shows the name of the document's change. On the Mac the menu bar might take the key first; not tried yet.
- **Reverse:** to keep the menu command in the field too, return 1 for `gui_Undo` and `gui_Redo` in `GUI_QtFocus::CanHandleCommand`.

## 5. `GUI_QtFocus` passes the unused keys of all widgets in a panel (2026-12-24, Task 3)

- **Question:** who calls `XQt_PassKeyToWindow`?
- **Options:** each widget, in its `keyPressEvent`; a filter on the panel, where Qt brings every key that a child ignored.
- **Choice:** the filter. A widget can still call the function itself for a key that it would otherwise use, such as a letter in a list.
- **Reason:** standard widgets such as combo boxes need no subclass. The panel itself should be a plain container: if it takes the
  focus, it has to pass its keys itself.
- **Reverse:** remove the `KeyPress` part of `GUI_QtFocus::eventFilter`.

## 6. The triangle and the indent of a table come from the Qt style (2026-12-24, Task 4)

- **Question:** how does `GUI_TableView` draw the triangle that opens a row, and how wide is one step of the indent?
- **Options:** `disclose.png`, 15 pixels wide, with 12 pixels per step, as in the old lists; the triangle and the step of the style's tree views.
- **Choice:** the style's. The triangle and one step have the same width, 20 pixels in most styles.
- **Reason:** native look, and it follows light and dark mode. A row without a triangle keeps no room for one, as before: a table can't
  know if any other row has one. So the text of a file starts below the text of its folder.
- **Reverse:** `IndentStep` and the `PE_IndicatorBranch` part of `CellDelegate::paint` in `GUI_TableView.qt.cpp`.

## 7. Scrolling in a table is what the style does (2026-12-24, Task 4)

- **Question:** does `GUI_TableView` scroll by rows or by pixels?
- **Options:** pixels everywhere, as the old lists; the default of the style.
- **Choice:** the default: rows on Linux and Windows, pixels on the Mac.
- **Reason:** native behaviour.
- **Reverse:** `setVerticalScrollMode(ScrollPerPixel)` in the constructor of `GUI_TableView`.

## 8. What the mouse and the keys do in a table (2026-12-24, Task 4)

- **Question:** which buttons select, where do arrow keys end, and how often does a click tell the provider about a range?
- **Options:** as the old table: any button selects, a key that the list can't use goes on to the map, `SelectRange` comes with every move of the
  mouse; or as Qt's tables.
- **Choice:** only the left button selects. Arrow and paging keys end in the table, also at its first or last row. `SelectRange` is sent once per
  click.
- **Reason:** as in other programs. An arrow key at the end of the list must not move objects on the map.
- **Reverse:** `Press` and `keyPressEvent` in `GUI_TableView.qt.cpp`.

## 9. A click on the box with the libraries doesn't give it the focus (2026-12-24, Task 5)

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
  beside its tool buttons, until the user closes the panel; the preview's fixed column costs that room. Other cost: a document window can't be narrower than about 620 pixels with
  the panel docked at a side. A panel that got narrower this way is stored as narrow, so the next document has it narrow too.
- **Reverse:** `MIN_CONTENT` in `WED_LibraryPanel.qt.cpp`, `PlaceSplitters` and `WidthOnScreen` in `WED_DocumentWindow.cpp`.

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

- **Question:** the library list has icons for few of its rows. How wide is their column?
- **Options:** fixed, for three icons, which cut off most names in deep folders; as wide as the visible rows need, which changes while scrolling;
  as wide as the widest of all rows.
- **Choice:** the last one. The adapter counts the icons when it builds its list, and the panel sets the width after each reset of the model.
- **Reason:** names get all the room if there are no icons. Qt's `ResizeToContents` would ask for every row at each click and each new size of
  the panel: about 20 ms with 30,000 rows.
- **Reverse:** the `modelReset` connection in `WED_LibraryPanel.qt.cpp`.

## 14. What a file keeps for the two splitters that are gone (2026-12-24, Task 5)

- **Question:** older versions still read `window/main_split` and `window/prev_split`. What if they no longer fit the values beside them?
- **Options:** always write them back; limit them only if they don't fit; compute new ones.
- **Choice:** limit them. `main_split` leaves 100 pixels before `main_split2`, `prev_split` 100 below the height, or what the file had if that was
  less. So a file that nobody changed keeps its values. If they contradicted each other already (no room at all), they are limited too.
  WED itself no longer looks at them when it places its panes.
- **Reason:** an older version would open such a file with a map or a list of no size.
- **Reverse:** `OldSplit` in `WED_DocumentWindow.cpp`.

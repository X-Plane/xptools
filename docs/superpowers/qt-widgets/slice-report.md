# The first slice: the library as a Qt panel

What was built, how well it works, and what the next plans need to know. Written on 2026-12-25 for the state after commit 70811d9b0 of
`feat/qt_widgets`. How the code works in detail is in the knowledge articles:
[gui-framework.md, Qt panels](../../knowledge/gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth),
[wed-ui-panes.md](../../knowledge/wed-ui-panes.md) (window assembly, library browser, menus) and [wed-mcp.md](../../knowledge/wed-mcp.md).
Numbers in brackets such as (24) are entries in [decisions.md](decisions.md).

**In short:** a document window is a `QMainWindow`. The library is a `QDockWidget` with a search field, a box and a `QTreeView`. All else is still one
OpenGL area in the middle, with WED's old panes. It works on Linux, on Wayland and X11. **Nothing was compiled or run on Windows or macOS.**

| Before | After, light |
|---|---|
| ![before](slice-before.png) | ![after](slice-after.png) |

Dark: ![dark](slice-dark.png)

The pictures also show the largest flaw: the preview is stuck in an empty column of 200 pixels between the library and the map tools. It was below the library
before. Part 7 fixes that and is next.

## Results

Linux, KWin 6.8.4, Qt 6.12.1, Release, all on virtual displays. "wl" is Wayland, "x11" is Xwayland. Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `XWinQtTest` | 521 / 0 / 16 | 531 / 0 / 6 |
| `WEDQtTest` | 174 / 0 / 4 | 177 / 0 / 1 |
| MCP phases 1, 2, 3, checks | 15, 26, 10 / 0 failed | the same |
| Parity with the old program, panel open and closed | 0 differences in both | 0 differences in both |
| Both programs with AddressSanitizer | 519 / 0 / 16 and 163 / 0 / 8, no report | not run |

The two test programs were run again in both modes after the fixes of the final review, the MCP phases and parity with the panel open only on Wayland. The rest is from before them.
After the last fix, for clicks on empty tiles in the preview, only the library and preview tests ran again: 44 passed in both modes. Its test has 8 rows that the table doesn't count.

The skipped tests need a real mouse or a system that lets programs place windows; four more are tests of the crash report, which don't work with AddressSanitizer.
For AddressSanitizer two known lines had to be changed in a copy: `RTLD_DEEPBIND`, and `&*buf.begin()` with an empty vector (punch list).
Parity compares 50 steps of map tools, property edits, undo, save and export with the old program: documents, files and export are the same.

**By hand, on Wayland, with real mouse and key events of the compositor.** Pictures were looked at, and the state of the document was compared:

| | 100 %, dark | 150 %, light | 200 %, dark |
|---|---|---|---|
| Drag the panel out, dock it right, close it, show it with the strip, float it with its button, hide and show it | fine | fine | fine |
| Close and open the document with the panel floating (twice) and hidden; Restore Frames | fine | fine | fine |
| Focus between map, search field, list, hierarchy; tool letters only from the map | fine | fine | fine |
| A click in the search field saves an open name edit; Ctrl+Z in the field undoes the text, in the list the scenery | fine | fine | fine |
| Delete, Backspace, Esc in list and field, and Return in the list, leave the scenery alone | fine | fine | fine |
| Korean input (IBus) in the search field, docked and floating, and ended by a click on the map or on the float button | fine | - | - |
| The system changes between dark and light while WED runs (sent as KDE's settings signal) | - | - | fine |

These are runs of the fixed program. One fault was found before:

- **Fixed (70811d9b0):** on Wayland a floating panel was behind the window after a document was opened, 4 of 4 times. The strip said "shown", so it took two clicks to get it.

**Menu shortcuts:** 45 were pressed with the focus on the map, a hierarchy name, the search field (empty and with text), the list and the box, docked and
floating: 450 presses in each mode, same result on Wayland and X11. That was a temporary test with Qt's test events, not real input. Not pressed: New, Open, Close, Quit,
the Gateway and Update Metadata. Nine were switched off for the test scenery, so they show nothing: Redo, Ungroup, Split, Align, Merge, Select Children, Select Polygon, Create ATC
Frequency, Edit Airport. The other 36 do from the list and the box what they do from the map, except that Cut, Copy and Paste need a text. In the search field Ctrl+Z, X, C, V and A belong to the text.
**Two more surprise there:** on Linux Qt's text field also takes Ctrl+U (deletes the text; in WED: Show Map Area in Preview Window) and Ctrl+E (cursor to the
end; in WED: Split). They stay with the text, see the decisions below.

### Speed

CPU time of the main thread in ms, medians, the same real input to the old program (`poc/qt`, 23aa302cd) and the new one, X-Plane's real library. Runs vary by
2 to 5 ms, some single ones by 30. The new list shows about 45 rows, the old one 28.

| | Old | New |
|---|---|---|
| Open a document, until quiet | 141 | 139 |
| Type "hangar", first letter | 18 | 30 |
| Its other letters, each | 16-19 | 15-19 |
| Delete it again, each letter but the last | 16-20 | 16-19 |
| Delete the last letter | 3 | 13 |
| Search "." (finds everything) | 17 | 30 |
| Delete "." | 6 | 12 |
| Scroll, per wheel notch, fast / slow | 1.1 / 2.9 | 3.0 / 4.0 |

So some steps cost about 12 ms more, and all stay at 30 ms or less. Measured without painting, the model alone is as fast as the old list in most steps. A search that
finds everything is slower, 20 -> 26 ms, and deleting it 1.6 -> 6 ms (22).

## Decisions that the maintainer may want to reverse

Most important first. Each has its way back in `decisions.md`.

1. **Panels keep their keys (24).** With the focus in the library, Delete, Backspace, Esc, Return and tool letters do nothing in the scenery. Click the map first.
2. **The preview has a fixed column beside the map for now (10).** Part 7 moves it. The splitter between library and preview is gone.
3. **The library is a plain `QTreeView` (22), without own keys or mouse.** `*` opens one level per press. An unopened folder has a triangle even if it is empty.
4. **The panel's layout is global, not per document (26, `qt/document_panels` in the prefs).** The last closed window wins. A damaged layout gives the first one.
5. **The map gets or gives the room when the panel closes, moves or floats (11),** not all panes in proportion. The content has a minimum of 500 x 200 (10), so a
   document window with a docked panel can't be narrower than about 650.
6. **The strip:** no menu on it (18), ignored while WED is busy (19), at a side also for a panel at the top or bottom (16). **A panel behind another tab counts as
   shown, so a click hides it instead of raising it (20).** Decide that again with the second panel.
7. **A floating panel may get the focus when it appears (17),** as the system wants.
8. **Files still have `window/main_split` and `window/prev_split` for older versions (14).** Costs code in `OldSplit`.
9. **A document window appears only when it has its size (21).** Needed for a correct size on X11.
10. **Ctrl+U and Ctrl+E in a text field on Linux belong to the text,** Qt's default, also in later text fields. For WED's commands click on the map first.
11. **Undo from the menu can change the scenery while the cursor is in the search field (4):** if the field has nothing to undo, the command goes to the
    document, and the menu item names the change. The key Ctrl+Z never does that.
12. Test tools: the MCP server only left-clicks in Qt panels (28); the parity window is 1750 wide (29).

## What users notice

- Library, search and box look like the system's colours, light or dark. The OpenGL area stays dark.
- The panel moves, floats, closes, and has a button at the window's edge. View > Restore Frames brings all back. Its layout is remembered.
- The panel has the full height and 300 pixels of width at first. Names are cut with "...", with a second column for icons that takes its room in
  every row. At the right side Qt makes the panel narrower, and more names are cut.
- Letters search the list. A double click opens a folder. Left goes to the parent, Right to the first child.
- The search field has a clear button and Qt's own undo. The chosen library is kept by name (12).
- Scrolling goes by rows on Linux and Windows, by pixels on the Mac (Qt's default).
- The user manual (`src/WEDDocs/index.markdown`) still describes the old library pane. That is part 11.

## Not checked

- **Windows and macOS: all of it.** `poc/qt` (5a4ca6d3e, merged in) passed its CI on both, this branch has no CI run, as nothing is pushed.
- The real desktop. The virtual display runs the same KWin; GNOME, other window managers and several screens were not tried.
- Input methods other than IBus with Korean, and any on X11.
- Real X11 without Xwayland.

### Steps for a person on Windows and on a Mac

First build all and run `XWinQtTest`, `WEDQtTest`, `test/mcp/test_phase1.py` to `3`, and `test_parity.py` against its own older run. The parity test needs a screen with room for a window of 1750 points. `panelTakesRoomFromContent` depends on the width of the style's separator, and `test_library_panel` in
phase 2 on offsets of the Linux style. Then, with a scratch prefs file and X-Plane folder:

1. Open a new package. The property panes should have about a third of the window, and the library 300 pixels.
2. Look at the turned button in the strip, at left and right, pressed and not; at the triangles; at the selection below the indent (Windows 11 rounds it).
3. Drag the panel by its title: out, back, to the right, to the bottom. On the Mac the first drag may only float it. While it moves, press Ctrl/Cmd+Z: commands do work then.
4. Float it, close the document, open it again. The panel must be in front of the window. Repeat with it closed.
5. Click a name in the hierarchy, type, and click in the search field, on the panel's title, on the strip button. Each time the name must be saved.
6. In the search field: type, Ctrl/Cmd+Z, X, C, V, A, also from the Edit menu. On the Mac the menu bar gets these first, and by Qt's source asks the field; they must still act on the text.
   On Windows also Ctrl+Y and Alt+Backspace.
7. With the focus in the list: Ctrl/Cmd+Z undoes in the scenery; Delete, Backspace and Esc do nothing there.
8. Open the box with the libraries and press Cmd+W on the Mac. Nothing may happen to the document while the box is open.
9. Change the system between light and dark while WED runs.
10. Two screens with different scale: move the window, and the floating panel, from one to the other.
11. An input method in the search field, docked and floating. On the Mac also a long press for accents.

## The main plan no longer matches the code

[The plan](../plans/2026-12-24-qt-widgets.md) was written before the maintainer asked for idiomatic Qt. When a later plan uses it:

| The plan says | Now |
|---|---|
| Task 4: `GUI_TableModel` and `GUI_TableView`, one flat table for all parts | Deleted. The library has a `QTreeView` on a `QStandardItemModel`, in `WED_LibraryPanel.qt.cpp`. Parts 6, 8 and 9 make their own, without a common base |
| `XQtPanelKeys`, unused keys go to the map | Deleted (24) |
| `WED_LibraryListAdapter`, `WED_LibraryPane`, `WED_LibraryFilterBar` stay as data source | Deleted |
| `SynthWidgetMouse` | `XWin::ClickPanel`, and `XWin::FocusContent` before a click in the canvas |
| Part 8 "starts as a flat table with indents" | Start from a `QTreeView`. Its selection is the document's, with undo |
| Part 10 "a menu lists the panels" | The strip already does. Proposal: no menu |
| Light and dark follow the system, but not how | On Linux Qt needs D-Bus for that, so it is built with it now (`with_dbus` in `conanfile.py`) |
| Stop for a review after the slice; order 5, 6, 7 ... | No stop. Order **7, 5, 6, 8, 9, 10, 11** |

## Wishes of the maintainer

They count for all parts:
- Remove own UI logic, use Qt the way Qt programs do. Qt's defaults win over old habits. Copy no old key, mouse, selection, drawing or layout code.
- Hidden panels like in the JetBrains IDEs: a strip of buttons at the edge.
- The preview belongs under the library, and no room is wasted.
- It must look good. Use palette roles, no fixed colours and no assumed text size. On Linux the Fusion style stays.

Limits: undo and document data, file formats and prefs, commands and map tools keep working the same.

## What changes for parts 7 to 11

### Part 7: the preview in a dock of its own under the library

**What is there.** `WED_LibraryPreviewPane` is a `GUI_Pane` and `GUI_Commander`. `WED_DocumentWindow`'s constructor makes it and packs it at the left of the OpenGL area, `PREVIEW_WIDTH`
wide. `WED_LibraryPanel::SetMap` connects both ways: a selection calls `SetResource` or `ClearResource`; a click on a picture of a folder broadcasts
`WED_PRIVATE_MSG_BASE` with the path. The pane draws objects, facades, polygons and others itself. A left drag turns the object, a right drag changes the size of a facade, the shown road of a road network, and the height and shown tiles of an autogen or `.agp`, the wheel
zooms, a click in a `.pol` picks a part of the texture (`SetPolUV`), and it has a `GUI_Button` as a child.

**What a second OpenGL area needs.** An `XWin` has exactly one: `XWinQtGL` draws `window()`'s `GLDraw`, and `XWinQtImpl::ContentEvent` sends mouse and keys to `owner`. A pane gets all from its
parents, and the last one is always a `GUI_Window`. So the host must be a root pane that does, for one widget, what `GUI_Window` does:
- `GLDraw`: `GUI_GraphState` init and reset, pixel scale of its own screen (a floating panel can be on another one), viewport, projection, clear, scissor on;
- `Refresh` to `update()`, `ParentResized` to the children when the size changes, `IsVisibleNow`, `IsActiveNow`;
- mouse down, drag, up, move and wheel in GUI coordinates (y from the bottom), `GetMouseLocNow`, `IsDragClick`, `IsKeyPressedNow`, help tips;
- **no commands during a drag:** `GUI_Window::ClickDown` calls `BeginDefer()` of the root commander before `MouseDown`, and `ClickUp` calls `EndDefer()` after `MouseUp`, in this order.
  In between `GUI_Commander` keeps commands and keys, and runs them at the end. Without it Ctrl+Z or Delete runs in the middle of a drag, in part 10 even inside an open
  undo operation, and the preview is used almost only by dragging;
- no MCP jobs, close or quit during a drag: `XWinQtImpl::Press` and `Release` make `XWin::IsBusy()` true in between. It does not hold back menu commands.
  (`sDragClick` in `ContentEvent` swallows shortcuts only while `IsDragClick` waits);
- a parent `GUI_Commander`. Today that is the document window. With a `GUI_QtFocus` round the host, commands still get there; the pane itself handles no keys;
- the alpha fix, `in_resize` and `redraw` rules of `XWinQtGL`, `XWinQtBusy::drawing`, and `XWinQtKeep` round all that calls WED.

Sharing that code with `XWinQtGL` and `GUI_Window` is better than a copy. Part 10 may need the same host for the map.

**OpenGL.** All contexts share textures and buffers (`AA_ShareOpenGLContexts`). Framebuffer objects are never shared, but the pane makes and deletes its own in each frame and asks
for the one that is bound, so that works. Its constructor wants a current context and casts its commander to `XWinGL` for it. That cast must still work, or be replaced.
`begin3d`/`end3d` copy with `glBlitFramebuffer`, which the scissor test cuts, and so far the pane was always in the bottom left corner. In a widget of its own it is again.

**The dock.** Tried with a temporary test, `AddPanel` with an empty `QOpenGLWidget` at the left, while the library was there. No `GUI_Pane` has drawn in a second widget yet.
- It lands below the library, and the strip gets a second button below the first. Floating and docking again kept a valid context.
- **It got 20 of 900 pixels of height.** `AddPanel` has only a width, and such a widget has no size hint. `resizeDocks(..., Qt::Vertical)` works. **It must happen before `first_layout`
  is stored, or Restore Frames gives 20 pixels again.** So `AddPanel` needs a height, or the widget a `sizeHint`.
- A stored layout without the new panel is accepted, and the preview again had 20 pixels. **Raise `kLayoutVersion`.** All users' stored layouts then start new.
- In a window 500 high they had 384 and 110. As tabs, the strip button of the hidden tab closes it (20).

**What depends on the column.** Remove `PREVIEW_WIDTH` and its terms in `PlaceSplitters` and `KeepMovedSplitters`; `MIN_CONTENT` (500 x 200) can shrink by 200. Tests with pixels:
the splitter tests in `WEDQtTest.cpp` (`oldWindowPrefsStay`, `splittersComeBack`, `splittersFitAfterResize`), `previewClickMarksRow` (200 wide), and offsets in `test_phase2.py`. The map
becomes 200 wider, which can change the zoom in parity: its 1750 were chosen for today's widths.

**To decide in the plan:** whether a click in the preview takes the focus. If it does, tool letters stop until the map is clicked (24). If not, it must still end an open edit
(`GUI_TextTable::EndOpenEdits`). Whether the preview follows the library when that floats or closes. What an empty preview shows.

**MCP server.** `capture_screenshot` with `full` should show it while it is docked (`QWidget::grab` draws OpenGL widgets; a floating panel is another window). `mouse` knows only the one canvas, and outside it a drag is refused with `not_possible`. As the
preview is used by dragging, tests need more. `previewClickMarksRow` and two other tests in `WEDQtTest.cpp` find the pane with `FindPane` under the
document window and look at it or click it in the canvas; they stop working when it moves.

**Accept:** the preview works docked, floating, on a screen with another scale, and after closing and showing; the library follows a click in it; no column is left.

### The other parts

- **5, simple dialogs:** nothing from the slice is in the way. Use `QDialog` and layouts. A modal Qt dialog runs an event loop: see `XWinQtLoop`, and the MCP server's `gPlatformModalHooks`.
- **6, table dialogs:** `QTreeView` or `QTableView` with a `QStandardItemModel`. Header clicks and multi-selection are Qt's.
- **8, hierarchy:** the first tree whose selection has undo. `mMarking` and `MarkSelected` in the library show how the selection goes both ways without a loop. A rename must be one undo step;
  a delegate commits when its editor loses the focus. Drags come from Qt then, so `ClickPanel` must refuse or support them. `key` of the MCP server must learn to type into Qt widgets.
- **9, properties:** as 8. With both, the two `GUI_Splitter`s and all the width rules in `WED_DocumentWindow` can go.
- **10, map frame:** tools as `QAction`s could give the letters back in every panel, except where one types.
- **11, cleanup:** also the user manual, and a split of `gui-framework.md`, which has more than 700 lines.

## What Qt replaced, and what is still custom

Replaced: the library's table, adapter, pane and filter bar (about 1170 lines, now 410), its keys, mouse, triangles, tips and scrolling; the splitters left of the map; the strip's bar
and the action behind a button; reading and checking the stored layout; Restore Frames.

| Still custom | Why | Can go |
|---|---|---|
| `GUI_QtFocus::FocusMoved`: Qt's focus and WED's chain of commanders | menus and old panes ask that chain | after parts 8 to 10 |
| the same: ends an open edit in the old tables | they don't know Qt's focus | after 8 and 9 |
| `GUI_QtFocus`: Cut, Copy, Paste, Clear, Select All, Undo, Redo for a text field | the Edit menu sends WED's commands | when the Edit menu has `QAction`s for widgets |
| `AddPanel` gives a panel's title a focus, and the library its margin: the list | a click there must end an open edit | after 8 and 9 |
| `PanelsChanged`, `BarHeight`, `GetClientSize`, `XQt_WindowAround` | the old panes need the size at once, files need the old numbers | with 10 |
| the check for a layout that is cut off in `SetPanelLayout` | Qt accepts it and forgets panels | if Qt fixes it |
| `XWinQtImpl::ShowWindow` shows floating panels after the window | Qt shows them too early for Wayland | if Qt fixes it |
| `XWinQtDock::event` | on Wayland a drag runs an event loop inside, and WED allows no commands there | if WED no longer needs that rule |
| `XWinQtStripButton` | Qt has no turned text on a button. It also ends an edit and moves the focus | the ending with 8 and 9 |
| the two `GUI_Splitter`s, `PlaceSplitters`, `KeepMovedSplitters`, `WidthOnScreen` | hierarchy and properties are old panes | with 8 and 9 |
| `OldSplit` | older versions read those two prefs | when the maintainer decides so |
| `mAutoOpen`: the property pane widens under the mouse | nothing in Qt | with 9, or drop it |
| `LibraryModel` lists a folder when it is opened; one picture for up to four icons | speed; a cell of Qt has one icon | stays |
| `Rebuild` keeps open folders, selection and position | the model is filled again | stays |
| `PackBox::showPopup` | the Mac's popup runs an event loop | with the rule above |

## Pieces to use again

| Piece | Rules and traps |
|---|---|
| `XWin::AddPanel(id, title, side, width, widget)` | Order: `AddPanel` for all, the window's size, `SetPanelLayout`, show it. Never the layout before the size. `id` is stored: never change it. Raise `kLayoutVersion` with each new panel. No height, only left or right. The window owns the widget. Before it, give the content a minimum size (`SetMinContentSize`, as the document window does) |
| Strip | Comes with `AddPanel`. Order is that of the calls. See 20 for tabs |
| `GUI_QtFocus` | One per panel, parent is the document window, delete it before that. Connect signals with it as context, so they end with WED's side. Only `QLineEdit` gets text commands; extend it for other editors |
| Click that takes no focus | It ends no edit. `AddPanel` sends a click on the title to the panel's widget; give that a focus proxy if it is a container, as the library does |
| Shortcuts | Qt panels don't hold back menu shortcuts while a mouse button is down, and `XWin::IsBusy()` is false there. Keep no undo operation open between press and release. A menu item with a plain letter would act from panels: `EveryShortcut` fails then |
| Tree and model | Look at `LibraryModel`: only roles and `data()`, no delegate. `setUniformRowHeights`, a stretched first column. Guard with `QScopedValueRollback` when the program selects |
| Calls into WED from a signal | They can close the window. Hold an `XWinQtKeep(XQt_WindowAround(widget))`, and touch nothing of WED afterwards without a check |
| No `Q_OBJECT` | WED has no AUTOMOC. Lambdas only. Qt headers only in `*.qt.h` and `*.qt.cpp` |
| Tests | `TestPanel`, `Library` and `Doc` in `WEDQtTest.cpp`, `PanelWin` in `test_xwin.cpp`. Run them only through `test/qt/headless.sh`, one at a time |
| MCP `full` | Region and space for the whole window. `ClickPanel` refuses `QComboBox` and the menu bar by type: add each new widget that opens a popup or drags. `key` can't type in Qt panels |

**Where things are:** `src/UI/XWinPanels.qt.cpp` (panels, layout, sizes, MCP helpers), `src/UI/XWinPanelStrip.qt.cpp`, `src/UI/XWinGL.qt.cpp` (the OpenGL widget),
`src/UI/XWin.qt.cpp` (`ShowWindow`, `ContentEvent`), `src/GUI/GUI_QtFocus.qt.*`, `src/GUI/GUI_Window.cpp` (root of the old panes), `src/WEDLibrary/WED_LibraryPanel.*`,
`src/WEDWindows/WED_DocumentWindow.cpp` (constructor: order of all this).

**To check a part:** `cmake --build build_Release --config Release`, and once more with `--target WEDQtTest`, which is not in the default build. Then
`test/qt/headless.sh <wayland|x11> <program> [test]` with both test programs, `python3 test/mcp/test_phase1.py <WED>` to `3` the same way, and `test_parity.py` with `compare_parity.py`
against a run of the old program, with the panel open and closed. A new panel also needs a look by hand at another scale, light and dark, docked, floating,
**and after closing and opening the document**: the fault above was in no test.

## Known problems

For the maintainer to decide:
- Long names are cut in the list. Less indent, or icons without a column of their own, would help.

Left open after the final review, by the part that takes them:

- **Part 7:**
  - test: closing the window from inside a selection. `Select` checks for it now, but what calls `Select` doesn't;
  - `damagedLayout` doesn't look at a hidden window (width 200); `test_library_panel` in phase 2 has pixel offsets of one style;
  - a panel behind another tab counts as shown (20).
- **Part 8:** `TakeFocus` in `GUI_QtFocus.qt.cpp` doesn't look at Qt's focus again if an alert came up while it ended the edit. Test: panel click, drag in the canvas, panel click.
- **Part 9:**
  - users can notice: a window opened below 3/4 of its stored width keeps small panes when it grows, and on a small screen the saved widths depend on whether the
    panel is shown (`WidthOnScreen` and `WantedWidth` in `WED_DocumentWindow.cpp`); the width of the properties snaps back;
  - `hierarchySplitterStays` has six fixed waits; the name `mMainSplitter2`, as there is no first one any more.
- **Part 10:** a panel docked at the bottom doesn't keep its side across sessions.
- **With the first such button:** `ClickPanel` should refuse a `QToolButton` with a menu.
- **When the branch is merged:** remove `feat/qt_widgets` from `.github/workflows/build_qt.yml`.

In the [punch list](../../bug-punch-list.md): Qt loops
very long on a damaged toolbar count in the stored layout; an accessibility press on a strip button ends no edit; `forceRefreshIsAsync` fails now and
then; Wayland can bring back an older window size.

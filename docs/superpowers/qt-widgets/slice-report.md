# The first slice: the library as a Qt panel

What was built, how well it works, and what the next plans need to know. Written on 2026-12-25 for the state after commit 70811d9b0 of
`feat/qt_widgets`. How the code works in detail is in the knowledge articles:
[qt-window-layer.md, Qt panels](../../knowledge/qt-window-layer.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth),
[wed-ui-panes.md](../../knowledge/wed-ui-panes.md) (window assembly, library browser, menus) and [wed-mcp.md](../../knowledge/wed-mcp.md).
Numbers in brackets such as (24) are entries in [decisions.md](decisions.md).

**In short:** a document window is a `QMainWindow`. The library is a `QDockWidget` with a search field, a box and a `QTreeView`. All else is still one
OpenGL area in the middle, with WED's old panes. It works on Linux, on Wayland and X11. At that time nothing was compiled or run on Windows or macOS; since then CI does,
see [Not checked](#not-checked).

| Before | After, light |
|---|---|
| ![before](slice-before.png) | ![after](slice-after.png) |

Dark: ![dark](slice-dark.png)

The pictures are from the first slice. They show the preview in an empty column of 200 pixels between the library and the map tools. Since part 7 it is
under the library, in a panel of its own.

**Parts 7, 5, 6, 8, 9 and 10 are done too;** their results are below: [part 7](#part-7-the-library-preview-done), [part 5](#part-5-start-window-about-and-preferences-done),
[part 6](#part-6-dialogs-with-tables-and-forms-done), [part 8](#part-8-the-hierarchy-done), [part 9](#part-9-the-properties-done), [part 10](#part-10-the-map-frame-done). What is before these sections describes the first slice, except where it names part 7.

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
For AddressSanitizer two known lines had to be changed in a copy: `RTLD_DEEPBIND`, and `&*buf.begin()` with an empty vector (fixed since, 2026-12-26).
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
2. **The preview is a panel under the library (31, 34, 35),** with its text below the picture. Stored panel layouts were forgotten once for it.
3. **The library is a plain `QTreeView` (22), without own keys or mouse.** `*` opens one level per press. An unopened folder has a triangle even if it is empty.
4. **The panel's layout is global, not per document (26, `qt/document_panels` in the prefs).** The last closed window wins. A damaged layout gives the first one.
5. **The map gets or gives the room when the panel closes, moves or floats (11),** not all panes in proportion. The content has a minimum of 300 x 200 (35), so a
   document window with a docked panel can't be narrower than about 450.
6. **The strip:** no menu on it (18), ignored while WED is busy (19), at a side also for a panel at the top or bottom (16). A click on the button of a panel
   behind another tab brings it to the front, and the next one hides it (36).
7. **A floating panel may get the focus when it appears (17),** as the system wants.
8. **Files still have `window/main_split` and `window/prev_split` for older versions (14).** Costs code in `OldSplit`.
9. **A document window appears only when it has its size (21).** Needed for a correct size on X11.
10. **Ctrl+U and Ctrl+E in a text field on Linux belong to the text,** Qt's default, also in later text fields. For WED's commands click on the map first.
11. **Undo from the menu can change the scenery while the cursor is in the search field (4):** if the field has nothing to undo, the command goes to the
    document, and the menu item names the change. The key Ctrl+Z never does that.
12. Test tools: the MCP server only left-clicks in Qt panels (28), except in the picture of the preview (37); the parity window is 1750 wide (29).

## What users notice

- **Needs a newer system.** On the Mac macOS 14.4 or later, before it was 10.15.
- **Linux needs a few system libraries,** which Ubuntu's desktop lacks: on 22.04 `sudo apt install libxcb-cursor0`, on 26.04 `sudo apt install libglu1-mesa libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-xkb1`.
  Kubuntu and Fedora 45 have them all. Without a desktop: "Running the programs" in `Building.md`.
- Library, search and box look like the system's colours, light or dark. The OpenGL area stays dark.
- The panel moves, floats, closes, and has a button at the window's edge. View > Restore Frames brings all back. Its layout is remembered.
- The panel has the full height and 300 pixels of width at first. Names are cut with "...", with a second column for icons that takes its room in
  every row. At the right side Qt makes the panel narrower, and more names are cut.
- Letters search the list. A double click opens a folder. Left goes to the parent, Right to the first child.
- The search field has a clear button and Qt's own undo. The chosen library is kept by name (12).
- Scrolling goes by rows on Linux and Windows, by pixels on the Mac (Qt's default).
- The user manual (`src/WEDDocs/index.markdown`) still describes the old library pane. That is part 11. The start window and Preferences are up to date, but not their pictures.

## Not checked

- **Windows and macOS: not tried by hand in this work.** CI builds WED on both and runs both test programs there. On the Mac `WEDQtTest` ran for the first time in run 17:
  692 passed, 14 failures, 51 skipped. Its screen is small (1024 x 684), and no test there can drag in the tree.
- **The MCP phases and the comparison with the old program run in no CI,** only by hand on Linux.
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
| `SynthWidgetMouse` | `XWin::MousePanel`, and `XWin::FocusContent` before a click in the canvas |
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

### Part 7: the library preview (done)

The preview is a dock panel of its own under the library. There is no host for old panes: `WED_LibraryPreview` only draws, and `WED_LibraryPreviewWidget` is a small Qt widget with the picture, a
button and two labels (31 to 37). The strip, tabs, floating, closing and Restore Frames work for it as for the library. How it works is in
[wed-ui-panes.md](../../knowledge/wed-ui-panes.md#library-browser-wedlibrary) and [qt-window-layer.md](../../knowledge/qt-window-layer.md#qt-opengl-windows-xwinglqtcpp).

**Results,** on the same virtual displays as above, after the last change to the code. Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `XWinQtTest` | 528 / 0 / 16 | 537 / 0 / 7 |
| `WEDQtTest` | 199 / 0 / 4 | 202 / 0 / 1 |
| MCP phases 1, 2, 3, checks | 15, 30, 10 / 0 failed | the same |
| Parity with the old program, panels open and closed | 0 differences in both | 0 differences in both, but run before the fixes after the final review |
| 40 tests of panels, library and preview in `WEDQtTest` with AddressSanitizer | 74 / 0 / 0, no report | 74 / 0 / 0, no report |

**What users notice:**
- The preview is under the library and has a title, a button at the window's edge, and can float. The map is 200 pixels wider.
- The panel layout is forgotten once.
- Information is below the picture and wraps, instead of over it. The variant button is at the top right.
- The wheel zooms smoothly with a touchpad. A click with a tiny move still picks a tile.
- After a change between feet and metres, the text changes with the next selection or drag.

**By hand,** with real mouse and key events of the compositor: Wayland at 100 % dark, 150 % light and 200 % dark, X11 at 100 % dark. Pictures were looked at. Tried: object, facade, forest, line,
polygon with parts, road network, `.agp`, a folder with 62 pictures and one without; turning, sizes, zoom, variants; dragging the panel out, to the right side and into tabs, both buttons of the
strip, Restore Frames; opening and closing the document with the preview floating and hidden; saving a name edit with a click on the text or the picture; the tool letters; the smallest preview; a
window of 700 x 400; minimising. Four faults were found and fixed:
- **X11: the picture was black after a drag** out of the window or into tabs, until something drew again (39). The tests can only count the frames, as they read the widget and not the screen.
- Restore Frames gave the preview a wrong height if it had been closed and the window had another size since (38).
- Wayland: the first click on the strip after a drag of a panel did nothing. The test for it is `dragLeavesMouseFree`.
- The top rows "Library" and "Local" showed an empty picture without a word.

`test/qt/title_bar.py` was not run after the last change to `XWinQtCanvas`, as it needs weston; CI has it.

**Only different, or as before:**
- In a folder with many pictures they are tiny, and their names are cut at both sides, as before.
- Docked at the right side, Qt makes the preview narrow (about 130 pixels).
- On Wayland a floating panel that is shown again appears in the middle of the screen, as programs can't place windows there.
- A new document has 340 of 923 pixels for the preview, after Restore Frames about 290.
- The keyboard focus could stay in a panel behind another tab, as Qt leaves it there. Since part 8 the panel in front gets it, and what is covered is hidden (85).

**After the final review:** the preview follows a change of the library while its item stays selected (more or fewer variants, new pictures in a folder, an item that is gone), and "VAR" and the
mark for regions in the list have the color of the text, so they can be read in light mode too.

**To check on Windows and on a Mac:**

1. All test programs and MCP scripts, as in the list for the first slice. Heights of titles and strips differ, so `previewPanel` and `test_library_panel` may need other tolerances.
2. The preview shows a picture, and its edges are smooth. On a Retina Mac this is new: the old code switched smoothing off there.
3. Move the floating preview to a screen with another scale. The picture must stay sharp and fill the panel; the map must not change.
4. Float, dock, hide and show it with an object in it: never black or empty.
5. Right drag on a facade with a mouse, and on a Mac with a two-finger press and with Ctrl and a drag.
6. The variant button and the text in light and dark, also with the change while WED runs.
7. On a Mac: while a name is being edited, click the variant button. Buttons take no focus there, so the edit may stay open; the name must not be lost.
8. Windows with an old graphics driver, or a virtual machine: a picture without smooth edges is fine, none is not.
9. Float the preview with nothing selected. Its strip button must hide it, and show it again. By Qt's source this would fail without the exception for floating panels, and Linux can't show it.
10. On a Mac, zoom with the trackpad, in the map and in the preview. Both use `XQt_WheelDelta`, so the preview should be as fast as the map. A wheel that is turned slowly must zoom one step per notch.
11. "VAR" in the library list, light and dark, in a selected row and in others. The styles of Windows and the Mac color a selected row in their own way.

### Part 5: start window, About and Preferences (done)

| Light | Dark |
|---|---|
| ![start window, light](start-light.png) | ![start window, dark](start-dark.png) |

The start window is an `XWin` with Qt widgets in it, the two others are modeless `QDialog`s (42 to 57). How it works is in
[wed-ui-panes.md](../../knowledge/wed-ui-panes.md#start-window-the-list-has-no-memory-of-its-own) and
[qt-window-layer.md](../../knowledge/qt-window-layer.md#windows-made-of-qt-widgets-xwinsetwidget).

**Results,** on the same virtual displays, on the final code. Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `XWinQtTest` | 532 / 0 / 16 | 541 / 0 / 7 |
| `WEDQtTest` | 237 / 0 / 4 | 240 / 0 / 1 |
| MCP phases 1, 2, 3, checks | 20, 30, 10 / 0 failed | the same |
| Parity with the old program | 0 differences | not run |
| The tests of this part in `WEDQtTest` with AddressSanitizer | 47 / 0 / 0, no report | the same |
| The tests of widget windows in `XWinQtTest` with AddressSanitizer | 6 / 0 / 0, no report | the same |

**What users notice:**
- **The start window** looks like the system's programs, light or dark, and is sharp on scaled screens. The name is the first column, and a new column says which packages are open or disabled.
- Arrow keys and typed letters move in the list. Double-click or Return opens (Mac: Cmd+O). F2 or a second, slow click renames (Mac: also Return).
- Without an X-Plane folder there is one button, "Choose X-Plane Folder...".
- More names are refused, each with a message: with `/` or `\`, a dot in front, a dot or space at the end, and names that a package, an open document or anything else in Custom Scenery has.
- A name that was typed but not confirmed is applied before a command, before WED ends, and by a double-click on another package, which then opens.
- **Preferences:** units, coordinates and font size show at once in all windows. The font size counts for map and tables, and until part 6 for the dialogs that WED draws itself. Tabs take it in a new window, and the text below the library
  preview keeps its unit until another item is selected, for some files until WED is started again. The box for moderator mode shows whether it is on. A new tile URL is used after View > Slippy Map > Custom is chosen again.
- **About:** links can be clicked and text copied. A click no longer closes it; Esc and Close do.
- Both dialogs belong to the window from which they were opened, and close with it. WED's shortcuts don't work while one is active.

**Old faults that are gone:**
- A change between feet and meters while a length was being typed silently changed that length. The edit now ends first, with the old unit.
- The X-Plane folder could be changed with packages open. They went on saving to the old one, but used the library of the new one. Now all packages must be closed first (55).
- WED crashed at the end if a damaged package had failed to open before.
- Cancel at "Open backup" ended WED, and the unsaved work of all open packages was lost. Revert on a damaged or missing file ended it too, also without Cancel. Now the document stays as it was, and closing asks (58).
- On Linux and the Mac, a package renamed to the name of an empty folder replaced it.

**By hand,** with real mouse and key events of the compositor: Wayland at 100 % dark and light, 150 % light and 200 % dark, X11 at 100 % dark. Pictures were looked at. Tried: the first start with a wrong and a right folder; keys,
renaming and opening in the list; two documents; all settings with a runway selected; a custom tile URL with a local server; links and copying in About; a change between light and dark with the windows open; the smallest and the
largest size; the X-Plane folder removed while WED runs; closing the start window with a changed document. Two faults were found and fixed: links in About kept their color after a change
between light and dark (57), and a name could end with a dot or space (56, known before).

**Only different, or as before:**
- After a rename the package keeps its place in the list until the next scan of the folder sorts it.
- At a font size of 18 the tabs of the properties overlap until the package is opened again.
- A package that gets its `earth.wed.xml` only now asks to be saved, also without a change.

**The pictures in the user manual** show the old windows: figure 1 (`New_20/Uninitialized.png`), 2 (`New_20/LibraryChooser.png`), 7 (`New_20/PreferencesWindow.jpg`) and 8 (`intro/new-package.jpg`).

**To check on Windows and on a Mac:**

1. All test programs and MCP scripts. `WED.rc` has lost some lines: WED must link on Windows, and the logo must appear in the start window and in About.
2. Mac: Return on a package renames, Cmd+O opens, also with the start window as the only one. A rename that only changes upper and lower case works, on Windows too.
3. Mac: About and Preferences in the app menu, from the start window, from a document and with the other dialog open. Quit from the app menu and from the Dock with a dialog active.
4. Mac: with the cursor in the tile URL, Cmd+X, C, V, A and Z change the text. `Edit > Cut` from the menu with the mouse is grey and leaves the document alone.
5. Mac: select text in About and press Cmd+C. By Qt's source this needs the special label (57).
6. Mac: the menu bar with the start window active has all menus.
7. Windows: Alt and arrow keys in the start window's menu; Alt+F4 in both dialogs closes only the dialog.
8. Windows: a double-click always opens the package under the mouse. The old window was reported to open another one now and then; that was never seen here.
9. Light and dark, also with the change while WED runs; 150 % and 200 %; moving the start window to a screen with another scale. The logo may be softer above 100 %, as its picture is only 206 pixels high.
10. The start-up messages appear, and the window doesn't jump.
11. Windows: a rename that fails. Open a command prompt and `cd` into the package's folder, then rename the package in WED: one alert, the old name stays. (With Explorer or X-Plane it depends on what they have open.)
12. A dialog stays in front of its window, and WED comes back to a window of its own after it closes.
13. Windows: rename "Foo" to "Foo " (with a space) and to "Foo.": one alert each, the old name stays.
14. Mac: pick a command from the menu bar while a name is being edited, for example New Scenery Package: the name is applied first. The menu bar may take the focus from the editor in its own way there.
15. New Scenery Package with the mouse, then F2 (Mac: Return), without a click in the list: the name can be typed. On a Mac buttons take no focus, so it was never wrong there.
16. Damage the `earth.wed.xml` of an open, changed package (delete the second half in a text editor) with a good `earth.wed.bak.xml` beside it. File > Revert, then Cancel: the document is as before.

### Part 6: dialogs with tables and forms (done)

| | Light | Dark |
|---|---|---|
| Results of a validation | ![validation, light](validate-light.png) | ![validation, dark](validate-dark.png) |
| Import from the Gateway | ![Gateway import, light](gateway-import-light.png) | ![Gateway import, dark](gateway-import-dark.png) |

(The airports in the lower pictures are made up by the test server.)

Five windows are `QDialog`s now: the results of a validation, the import of an `apt.dat`, the import from the Gateway, the upload to it, and the update of the metadata (63 to 84). They share a list with a
search (`WED_SearchTable`), a download that shows how it goes (`WED_Download`) and a base class that ends with its document (`WED_DocDialog`). The work behind the windows can be called without them.
How it works is in [qt-window-layer.md](../../knowledge/qt-window-layer.md#dialogs-about-one-document-wed_docdialog-wed_download), [wed-validation.md](../../knowledge/wed-validation.md),
[wed-import-export.md](../../knowledge/wed-import-export.md) and [wed-network-and-filecache.md](../../knowledge/wed-network-and-filecache.md).

**Nothing was uploaded to the real Gateway,** and tests can't do it (84). So the upload was only tried against servers on this computer.

**Results,** on the same virtual displays, on the final code. Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `XWinQtTest` | 543 / 0 / 16 | 552 / 0 / 7 |
| `WEDQtTest` | 569 / 0 / 4 | 572 / 0 / 1 |
| MCP phases 1, 2, 3, checks | 20, 30, 12 / 0 failed | the same |
| Parity with the old program | 0 differences | not run |
| The tests of this part and their neighbours in `WEDQtTest` with AddressSanitizer | 248 / 0 / 1, no report | the same |
| The tests of the fixes after the final review with AddressSanitizer | 73 / 0 / 1, no report | not run |

After the fixes of the final review `WEDQtTest` was run again on both, and the MCP phases and parity on Wayland. `XWinQtTest`, the MCP phases on X11 and the 248 tests are from before them. AddressSanitizer then found a pointer in one of the new
tests that was used after its document had closed. That was changed after the full runs, and only the upload tests ran again on both.

An earlier run on Wayland had one failure, `validateAgainWhileMinimized`: a frame that was still under way made the minimized list count as shown for a moment. The test waits now, and passed 100 repeats.

In an earlier run on X11 `validateClickKeepsTypedText` failed: the validation list had the focus again within 50 ms after the document got it, so a key went to the wrong window. That happened once more in 60 repeats. That was
the test's fault, not WED's: it asks for the document's window straight after the list has got the focus. Qt sets that focus itself and also asks KWin for it, and KWin carries out this first request late, after the one for the
document. The tests now ask for the document's window again in that case. So they wouldn't notice if the list itself took the focus from the document. A test for that is missing.

**What users notice:**
- **All five** look like the system's programs, light or dark, with its text size. In the lists arrow keys, Page Up, Ctrl+A and typing work, a click on a header sorts, and a double-click or Return goes on. Esc closes.
- **A search deselects what it hides,** and the number of selected rows is shown. It finds accented letters in upper and lower case.
- **Validation:** the list stays open while the user works on the map, and a new validation fills it again. It has columns for kind, airport and problem, errors first. A double-click zooms. If the objects of a row are gone, it says so. The button
  "Waive warnings & proceed" is gone; it did nothing. While the list is the active window, keys such as Ctrl+Z and Delete don't reach the document: click the map first, or use the menu (on a Mac the menu is grey then).
- **Gateway import:** a failure is shown and changes nothing; the window just vanished before. There is one question about the zones of X-Plane 11 for all packs. Cancel works during downloads too. The date is that of the upload, and the newest version is on top.
  It writes nothing into the package any more. Moderators can skip the search for accepted versions, and WED doesn't freeze during it.
- **Upload:** the window can't be closed while WED sends. The comment can have several lines. A slow upload isn't cut off after 30 seconds. If it isn't certain that nothing arrived, WED says so. DSFs that were exported before stay. A hidden airport is refused; it
  arrived empty. What WED adds to the metadata can be undone.
- **No network:** a text, a countdown and another try after a minute, instead of a window that hangs or a crash.
- **Update Metadata** starts at once, without a question, and says so if the airport is unknown or if nothing was missing.
- **An export that fails says why** and stops, also "Export Scenery Pack": an orthophoto, a picture or an elevation file that can't be read, a full disk.
- WED refuses to upload if it was started with `--prefs`, `--xsystem` or `--mcp`.

**Old faults that are gone,** most of them found by the tests of this part: a Gateway upload deleted DSFs of the package; a file named `earth.wed.xml` in a pack from the Gateway would have replaced the user's work; damaged packs, answers and `.txt` files ended WED; a
damaged download stayed in the cache for weeks; the clean-up of the cache followed links out of its folder; the map read a broken elevation file again for each picture.

**Old switches that went with the windows:** `TEST_AT_START`, `BULK_SPLAT_IO` with `Iterate_JSON_One_Airport` (many airports as JSON: call `WED_MakeGatewayUpload` for each), and the branch without `ALLOW_MULTI_IMPORT`. All three were off. Also
gone: `GUI_FormWindow`, `GUI_Label`, `WED_AptTable`, `WED_VerTable`, `WED_ICAOTable`, `push_buttons.png` and `exclaim.png`.

**By hand,** with real mouse and key events of the compositor: Wayland at 100 % and 200 % dark and 150 % light, X11 at 100 % dark, and a screen of 1366 x 768. Pictures were looked at. The answers of the Gateway came from a copy on this computer: the real list of
41358 airports and a few real packs. It found one fault: Tab went from the list or the form to Cancel, and only then to the other buttons. Now Cancel is the last one. The first repair worked only with the buttons as on
KDE; the review found that, and now it is tested with the four orders that Qt knows.
Tried, at 100 % dark on Wayland if nothing else is said:
- the two Gateway dialogs at their smallest and at the full screen, and Tab through their fields. Each dialog once in each of the settings above, with the icons for error and warning. The smallest and largest sizes of the lists for `apt.dat` and the
  validation were looked at in pictures that the tests made;
- the list of airports: it shows after 1.3 seconds, with "Reading the list of airports..." until then. One letter in the search takes up to 0.1 s, a click on a header up to 0.2 s;
- X-Plane's whole `apt.dat` (39003 airports, 386 MB): 11 seconds until the list is there, in which WED doesn't react, as before. One airport of it was imported;
- an airport with 105 errors: through the list with the arrow keys, "Zoom to Issue", one object deleted, validated again, undone;
- no network, with an empty cache: text and countdown in the import and the metadata update; Esc during the countdown; the server came back, and the list was there after the minute;
- an upload whose answer takes 10 seconds: Esc and the close box do nothing, then the result comes. Quitting WED during another one ends it without a crash;
- the import of an `apt.dat` with a real file picker before it. The other checks go through MCP, which answers the picker itself.

**Compared with the old WED:** 24 airports from one `apt.dat`, and real packs from the Gateway, give the same documents.

**Only different, or as before:**
- With a single row in a list, Tab and Down make it the current one but don't select it. Space does. That is Qt's default.
- "The last try failed" comes at once if another dialog has failed in the minute before.
- WED doesn't react while it reads a large `apt.dat`, as before.

**The pictures in the user manual** show none of these windows. The text is up to date.

**To check on Windows and on a Mac:**

1. All test programs and MCP scripts. `WED.rc` has two lines less: WED must link. The proxy variables must reach curl on Windows, or `nothingLeavesThisComputer` fails.
2. `--cache` keeps the user's own cache untouched on both.
3. Mac: the dialogs are windows, not sheets. The document's commands in the menu bar are grey while one of them or the validation list is active, Undo too; a click on the document brings them back. Cmd+C and Cmd+V work in the fields, Cmd+. and Esc cancel.
4. Mac: Return on a row of a list presses the default button. Return that is held down in the upload doesn't also press "Export" in the question about warnings: that is the system's own window there (74).
5. Mac: Cmd+Q during an upload to a local server: WED ends.
6. Windows: Alt+F4 in each dialog closes only the dialog, and does nothing during an upload. With the validation list active, the menu of the document works.
7. Windows: the upload's folder in the package has another name each time (new code, never run). It and the zip are gone after the upload, also after one that failed.
8. Paths with letters outside ASCII: an import into a package with such a name.
9. The validation list stays in front of its document's window and doesn't cover a file picker or alert.
10. A comment in Japanese or with an emoji to a local server: the JSON has it as UTF-8.
11. Light and dark, also with a change while WED runs; 150 % and 200 %.
12. The clean-up of the cache with a link in it to a folder elsewhere, on Windows also a junction: nothing outside is deleted.

### Part 8: the hierarchy (done)

| Light | Dark |
|---|---|
| ![hierarchy, light](hierarchy-light.png) | ![hierarchy, dark](hierarchy-dark.png) |

(Los Angeles from the Gateway, 72251 objects, in a window of 1366 x 768 without its title. One runway is selected, the next one hidden.)

The tree of all objects is a `QTreeView` in a dock panel, a tab behind the library until part 9 (85 to 133). The old table, its header and filter bar are gone, and one of the two splitters. Its model is a snapshot of object IDs; the document stays the truth for
selection, names, lock and visibility. How it works is in [wed-ui-panes.md](../../knowledge/wed-ui-panes.md#hierarchy-panel-wed_hierarchypanel).

**Results,** on the same virtual displays, on the final code. Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `XWinQtTest` | 580 / 0 / 16 | 589 / 0 / 7 |
| `WEDQtTest` | 754 / 0 / 11 | 763 / 0 / 2 |
| MCP phases 1, 2, 3, checks | 20, 40, 12 / 0 failed | the same |
| Parity with the old program, panels open and closed | 0 differences in both | 0 differences in both |
| 69 tests of this part and their neighbours in `WEDQtTest` with AddressSanitizer | 162 / 0 / 9, no report | 170 / 0 / 1, no report |

The parity test and AddressSanitizer ran before the fixes of the final review, the other three after them.

**What CI runs of it,** at each push; run 15 (962f85181, before those fixes) was green on all three:

| System | Built | Tests |
|---|---|---|
| Windows | everything | both programs (run 9: `WEDQtTest` 641 passed, `XWinQtTest` 575) |
| Mac | WED, the tools and `XWinQtTest` | only `XWinQtTest`. `WEDQtTest` since run 17 |
| Linux, X11 and Wayland | everything | both programs |

No CI runs the MCP phases or the parity test.

The skipped ones in `WEDQtTest` on Wayland are mostly tests with a mouse of their own, which run on X11. AddressSanitizer ran before the fix for floating panels on X11, which came last.

**The danger to know about:** letters jump to a name in the tree (91), and Delete deletes (109). A user clicks a lock, so the tree has the keys. He presses "v" for the vertex tool. The selection jumps to an object whose name begins with v, perhaps far outside of what the map
shows. If he now presses Delete, that object goes, not the one he thinks of. The jump after a click on a lock was tried by hand and is so. One undo brings it back. Each jump is an undo step too, so a few letters use up some of the 100 that WED keeps. Both follow from Qt's defaults and from decision 24;
91 and 109 say how to change it.

**What users notice,** place and look:
- The hierarchy is a panel: it can be hidden, moved and floated. Stored panel layouts are forgotten once now, and once more in part 9.
- Until part 9 it is a tab behind the library, so the two aren't seen together unless one is dragged away. The properties have the full height at the right.
- "world" isn't listed (124). Lock and eye are at the right, the eye is struck through if hidden, and both are paler if only the group around it is locked or hidden.

Mouse:
- One click on a lock or eye toggles it, also in a row that isn't selected; before, the first click only selected the row. With Ctrl or Alt it toggles for all selected objects (110).
- A pick on the map scrolls the tree to it, but opens no folder (92). What is selected and has no row, such as a node of a taxiway, is dropped by a plain click in the tree (90).
- **Below the last row nothing can be dropped that is in an airport** (130), nor at the lower edge of a row that is in no airport. So a sloppy drop takes no scenery out of its airport, which an upload to the Gateway would then miss.
  To get something out on purpose, drop it at the upper edge of the airport's row. No command does it alone; Group does if something outside of the airport is selected too.
- Objects can't be dropped on, or directly next to, a selected row. That is Qt's rule. A closed folder opens under a waiting drag and after a drop into it (114, 115).
- Dragging over rows moves them. To select by drawing, begin in the empty area (111).
- Expand All and Collapse All are on the right mouse button (128).

Names:
- Double-click or F2 renames; a second slow click doesn't. Return opens a name only on the Mac, before on all systems. Tab saves and goes on with the next row.
- Ctrl or Alt with Return or Tab gave a typed name to all selected objects. That is gone in the tree; the Selection tab still does it (126).
- Taxi signs are text, and are edited in the Selection tab (126).
- A typed name isn't lost when saving, closing or quitting. Undo and Redo while typing drop it (97).
- The price of that: whoever types half a name and switches to another program finds the half name saved; one undo brings the old one back. For a runway the switch can open a question ("Really use new name?") while WED is in the background.
- F2 opens the closed folders around the current row, so one sees what one types (133).

Keys and search:
- A click in the tree gives it the keys, so letters no longer choose a map tool until the map is clicked.
- Delete also removes marked rows in a closed folder, as before. If something without a row is selected too, it stays, and there are two undo steps, "Change Selection" and "Clear": an exception to "one action, one step" (109).
- After Delete the next row is the current one but isn't selected, so a second Delete does nothing.
- **In a search only what is found can be selected** (131). The folders around it are listed in a paler color, open and close, but the key Delete, a drag or a lock for all marked objects leaves them and all else in them alone.
  The menus act on the document's selection: `Edit > Clear` also removes such a folder if it was selected before the search.
- A held arrow key is one undo step. The map follows at each row (132, 280).
- The search finds only what has a row (127), so not a line of which only some points have a marking. It opens all folders, and ends at what is selected (93).
- Reverting a document also brings back which folders were closed (95).

**For release notes:** in the tree a slip of the mouse onto a folder next to it moves the object into that folder. The folder opens, so that one sees it.

**For moderators:** a click or an arrow key in the tree zooms the map and switches it between ATC and selection mode, as before. An arrow key in the property tabs no longer does (121).

**A real large airport:** Los Angeles from the Gateway (scenery 108686, a file of 25 MB; one group has 7790 objects), against the program from before the Qt panels. CPU time of the main thread in ms, on Wayland. A range is that of several runs:

| | Old | New |
|---|---|---|
| Open the document | 1700-1840 | 1840-2070 |
| Click on a group / on an object | 210-227 / 221-227 | 183-279 / 158-197 |
| Close and open the group with 7790 | 443-585 | 14-155 |
| Type "hangar" in the search / clear it | 1154 / 1560 | 201 / 283 |
| Select 100 rows / the 7790 | 147-215 / 289-318 | 160-179 / 253-258 |
| Drag 100 objects into another group / undo it | 791 / 183 | 474 / 189 |
| Cursor in the search field, for each second | 364 | 5-8 |

So opening takes about 0.2 s longer, a click is about as fast, and search and folders are faster. Most of a click is the map's redraw (part 10). After the import only the airport is open, its 22 groups are closed, and they stay so after saving and opening.

**The same changes in the old and the new WED** (rename, lock, hide, three drags, delete) gave the same objects. The files differ only in the map's view, in `window/main_split2`, and in the stored defaults for roughness, which the old WED reads wrongly with a German or
similar system (0.25 becomes 0).

**A window of 1366 x 768** shows 18 rows above the preview, the old WED 16, one of them "world".

**By hand,** with real mouse and key events of the compositor: Wayland at 100 % dark, 150 % light and 200 % dark, X11 at 100 % dark. Pictures were looked at. Tried: tabs and strip; selecting, lock, eye, F2 with the name saved by a click on the map; search; the panel dragged out, floating,
at the right side and back; Restore Frames; closing and opening the document with the panel floating, hidden and in front; moderator mode; the system's text twice as large; Expand All with 72251 objects. One fault was found and fixed:
- **X11: a floating panel was gone from the screen** after a document was opened, although its button said "shown". That was so for library and preview too, since the first slice (129).

**Old faults that are gone:** WED could crash on an `.agp` with a missing last object, and crashed when it was closed during a download; with many missing objects each redraw took seconds; a missing object, or a part of an `.agp`, now shows when its file comes (120).

**Only different, or as before:**
- Lock and eye keep their size with larger text, as the buttons in a panel's title do.
- A tower viewpoint has no lock and eye, as before.
- A panel that floats on Wayland appears where the compositor wants.
- A quick drag can be lost if the desktop stalls on Wayland (122).

A drag shows Qt's own picture, the marked rows, which can cover the line that shows where the drop goes (113). Dragging the 7790 objects of a group of KLAX begins as fast as one: 72 ms of processor time, 78 with our own picture before.

**To check on Windows and on a Mac:**

1. All test programs and MCP scripts, as for the first slice. `treeDrops` works with fractions of a row, so other row heights should not matter.
2. **Before a release, one real drag in the tree on each:** between rows, into a folder, scrolling at the edge, Escape, from one document's tree to another's. On a Mac also that nothing disappears after the drop.
3. Mac: Return starts a rename (Qt's default there), and Command+Delete and Delete. Option and Command with a click on a lock.
4. Mac: with a name being edited, click a strip button, the library's tab and a menu; and quit from the Dock, with a document that has no other changes. The name must not be lost.
5. Icons in a selected row, light and dark. Windows 11's style colours the row in its own way.
6. The right mouse button in the tree, on the Mac also Ctrl+click. That must not select and then also toggle.
7. A screen reader: names are read. Lock and eye have only a tool tip.
8. The tabs of library and hierarchy in each system's look, and the panel on a second screen with another scale: the icons stay sharp.
9. Logout on Windows with a typed name.
10. Rename a runway that a route or a sign refers to, click on the map, answer the question, and move the mouse: nothing may be dragged. On Windows answer once with Return.
11. Mac: the same with a second document open, or with the tree floating, and the click into the map of the *other* window. If the map drags, `XQt_IsReleaseLost` must also ask `[NSEvent pressedMouseButtons]` at the press.

### Part 9: the properties (done)

| Light | Dark |
|---|---|
| ![properties, light](properties-light.png) | ![properties, dark](properties-dark.png) |

(A made-up airport in a window of 1366 x 768 without its title, after some edits: the selected runway is hidden.)

One `QTableView` in a dock panel at the right, below the hierarchy, has taken the place of the seven tabs, of which six were the same table: a row for each property, a column for each selected object. The tabs above it are what they always were, modes of
the map; the seventh shows the texture editor in the same panel. The last splitters, the old table classes of the properties and the width rules of `WED_DocumentWindow` are gone. Decisions 134 to 174, 240 to 251, 270, 280 to 283, 290, 320 to 331. How it works:
[wed-ui-panes.md](../../knowledge/wed-ui-panes.md#reading-and-writing-a-property-without-a-ui-wed_propertyedit), [wed-map-and-tce.md](../../knowledge/wed-map-and-tce.md#the-texture-editor-in-qt-wed_textureeditorqt).

**The tabs are cheap to change.** The maintainer chose them for now. If a box or something else should take their place: `MakeModes` and `SetShownMode` in `WED_PropertyPanel.qt.cpp`, nothing else knows the control (325).

**Results.** Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `WEDQtTest`, all, at e5be14ec3, so before the last small changes and fixes | 2398 / 0 / 47 | 2427 / 0 / 18 |
| the two new tests and the panels' and editors' tests next to them, after these fixes | 170 / 0 / 23 | 193 / 0 / 0 |
| `XWinQtTest`, at the same commit | 636 / 0 / 22 | 645 / 0 / 13 |
| `WEDQtTest` with AddressSanitizer and UndefinedBehaviorSanitizer | 2371 / 0 / 52, no report | 2400 / 0 / 23, no report |

ThreadSanitizer finds no race in WED either ([how to run them](../../knowledge/qt-tests.md#sanitizers)). The sanitizers ran before the last small changes.

**A real large airport:** Los Angeles from the Gateway, 72251 objects, in a window of 1920 x 1172, against the program from before the Qt panels. CPU time of the main thread in ms, on Wayland:

| | Old | New |
|---|---|---|
| Click on one object | 189-219 | 155-195 |
| Select 1000 / 7790 / all 22386 | 141-146 / 216-222 / 640-754 | 105-136 / 155-165 / 432-503 |
| One heading for 1000 / 7790 objects, with the typing | 885-934 / 989-1097 | 103-109 / 140-159 |
| Undo of that | 170-194 / 199-221 | 96-122 / 124-125 |
| Drag 1000 objects, 20 moves | 534-582 | 606-695 |
| The end of that drag | 95-156 | 67-106 |

The first click in the new WED took 578 ms. The moves of a drag cost about 15 % more; the map was 989 wide there and 807 in the old WED, which may be the reason.

**The same ten edits in the old and the new WED** (texts, numbers, check boxes, two of them for all selected objects) gave files that differ only in the map's view and the window's values.

**On a small screen the map is smaller than before.** Its width in pixels:

| Window | Old | New |
|---|---|---|
| 1366 x 768, a new document | 697 | 433 |
| the same, a document that the old WED saved in a window of 1750 | 343 | 433 |
| 1366 / 1400 / 1750 / 1920, after Restore Frames | 548 / 564 / 727 / 807 | 433 / 467 / 817 / 989 |

The right side is as wide as its tabs and two objects need, about 480. In the old WED it was 350 in a new document, with the last two tabs cut off, and a third of the window after Restore Frames. The pictures above are the second row of the table; this is the first:

![1366 x 768, a new document](properties-1366-new.png)

A user with a laptop will notice it. He can drag the edge, and the width stays. If it should be better from the start: room for one object instead of two in `WED_PropertyView::sizeHint` gains nothing as long as all seven tabs are shown in full, so it takes a box instead of the tabs, or tabs that scroll.

**What users notice,** the panel:
- The properties can be hidden, moved and floated. Stored panel layouts are forgotten once more. The hierarchy is at the right again, above them, and no tab behind the library.
- The width of the right side belongs to the user, not to the document. If it is wider than the map when a window opens, it gets 2/5 of the room, or what it needs for its tabs if that is more, up to half. So on a small screen it stays wider than the map. Once narrowed on a small screen, it stays so on a larger one.
- Restore Frames brings back the widths that the window had when it opened, no longer a third of its width now.
- The tabs have shorter names, with the full ones as tool tips, and are in the View menu too. Commands that change the mode change the tab.
- Names of properties and of objects stay in view while scrolling. Column widths go back to normal with each new selection.
- **Rows are 26 pixels high, before 17,** so fewer fit: of a runway 15 instead of 26 in a window of 1750 x 1040.
- In the texture editor the scrollbars are gone. The wheel zooms and the right button moves, as before.

Editing:
- A field that is only opened changes nothing. A value that is set to what it was makes no undo step.
- Numbers take a comma as the decimal point, and no letters.
- Several choices are ticked in one go, and are one step. Before, each tick was a step and opened the menu again.
- Locked and Hidden are check boxes. The lock and the eye are in the hierarchy.
- Roads are one list. Lines are one list with pictures; plain and black-edged ones were two columns.
- Removing a metadata key is on the right mouse button, not a cross in the cell. With several objects selected it now removes the right one.
- "Copy to All Selected Objects" is there too. Like Ctrl and Alt it skips values that can't be edited, as the name of a taxi route on a runway. Before, they were written.
- A click outside an open list of roads or lines still changes nothing; one outside a list of several choices or a sign saves.
- Going to another program or window saves and closes an open field. Before, it stayed open. For a runway that can open its question while WED is in the background, as in the tree.
- "Keep old" in the question about a runway's name leaves no undo step.
- Taxi signs have their picture and their editor in the hierarchy again (290).

Keys:
- Tab goes to the next object first, and stops at check boxes.
- Return with no field open does nothing on Linux and Windows (F2 opens); before, it opened the first cell. Letters open the current cell instead of choosing a tool (24).
- Walking through the hierarchy or a list of problems with the keys is one undo step, not one for each row (280).

**By hand,** with real mouse and key events of the compositor: Wayland at 100 % dark, 150 % light and 200 % dark, X11 at 100 % dark. Pictures were looked at. Tried: each kind of property, with its list or editor at the lower right corner of the screen and in a floating panel; Ctrl+S and Ctrl+Z
while a list or a sign editor is open, which do nothing; signs, lines and lights beside those of the old WED; the texture editor docked, floating and docked again; a runway that a route and a sign refer to, renamed in the table and in the tree, with "Rename", "Keep old" and a legal name;
moderator mode, where a click in the tree changes map and tab together; the system's text twice as large. Three small faults were found and fixed: "Texture" was cut off in a floating panel (329), a list with two choices had an empty half, and `dump_document` ended WED if a choice had no name.

**Only different, or as before:**
- Texts that are twice as large leave little room in a window of 1366 x 768: arrows at the tabs, and half of a value can be seen until one scrolls or widens the panel.
- The name above the column of a taxi sign is its code. The picture is in the row below.
- Raw names as `control_latitude_lo` are as they were.
- A line on only some sides of a taxiway is shown pale, and nothing is marked in its list (155).
- In a dark theme the empty box in the marked row of a list with several choices is a dark square. That is how Qt draws it.

**For the maintainer to look at:** the height of the rows, one number in `WED_PropertyView::SetSizes`; and the room for the map on small screens, see above.

**To check on Windows and on a Mac:**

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

### Part 10: the map frame (done)

| Before | After, light |
|---|---|
| ![before](map-frame-before.png) | ![after, light](map-frame-light.png) |

Dark: ![after, dark](map-frame-dark.png)

(A made-up airport in a window of 1366 x 740 without its title. The selected tool is Runway. In the narrower map the same area is drawn smaller, below the size from which the runway shows its lights.)

The map is alone in its OpenGL area. Its tools are a grid of `QToolButton`s at its left, the options of the current tool a `QToolBar` across the window, and four buttons on the map tilt it. WED's own tables, text fields, scrollbars,
buttons, the text engine OGLE and the cell editors are deleted. Decisions 340, 345, 346, 370 to 380, 390 to 394, 430 to 438. How it works: [wed-map-and-tce.md](../../knowledge/wed-map-and-tce.md#widgets-round-the-map-wed_mapframe),
[qt-window-layer.md](../../knowledge/qt-window-layer.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).

**Results.** Passed / failed / skipped:

| Check | wl | x11 |
|---|---|---|
| `WEDQtTest`, all | 2533 / 0 / 28 | 2542 / 0 / 19 |
| `XWinQtTest` | 683 / 0 / 22 | 692 / 0 / 13 |
| MCP phases 1, 2, 3 | 21, 63, 12 | not run |
| Parity with the old program, with the default panels and with all closed | 0 differences in both | not run |
| `WEDQtTest` with AddressSanitizer and UndefinedBehaviorSanitizer | 2528 / 0 / 33 | 2537 / 0 / 24 |

The sanitizers had one report, on both systems, in a check of damaged DDS files that has nothing to do with this part. It is repaired (5bc40540b), and that test is clean since.

**Lines** in `src/`, without tests: the commits of this part add 1497 and remove 10128. Everything since its first commit, with the last fixes of part 9 and the unused files that went at the same time (5423 lines), adds 1826 and removes 16270.

**By eye,** beside the WED from before the port, with X-Plane's real library and a real airport, on virtual displays: the start window; a new package zoomed out to the world, moved, and close up; an empty document; an airport
opened, selected, with nothing selected, closed and opened again; two documents; a window of 300 x 200, 1024, 1366, 1750 and 1920; each of the 29 tools with its options; six tools in the middle of a shape; a taxiway, runway, facade and ramp start made with changed options; the library with nothing, an object, a facade and a folder selected;
each mode of the map; the 3D preview window; lists, sets, the sign editor, tool tips and the second row of the options; the tilt buttons on white, gray and a photo; the wheel over the map, which zooms round the pointer, and back to exactly the same view. Light and dark, at scale 1 and 2, on Wayland, and part of it on X11. No fault of the map frame was found. The pictures were made again after the last repairs (401): but for the current tool and the tilt buttons nothing had changed. One fault was found before this check: the grey beside the world had gone with the old toolbar (0f47b50b4).

**The width of the map,** in pixels:

| Window | Old | New |
|---|---|---|
| 1920, a new document | 1285 | 998 |
| 1750, an airport | 1103 | 828 |
| 1024, an airport | 378 | 200 |

**What users notice:**
- Tools and options look like the rest of the system, in light and dark. Options are always open: one click on a check box or a list, no cell to open first.
- There is no scrollbar under the map. It is moved with the right mouse button, on the Mac also with Ctrl or two fingers.
- Escape in a panel goes back to the map, so that letters pick tools again. In a search field with text it first clears the text.
- Several choices are a list of check boxes, instead of a menu that closes after each.
- In a narrow window the last options are behind ">>".
- Heading, spacing and other numbers of a tool keep their decimals across sessions, and lengths stay right if feet or metres were chosen in between.
- The layout of the panels is reset once.

**Worse than before the port,** the most noticeable first:
1. The map is narrower: 998 pixels instead of 1285 in a window of 1920, and about half of the old width in one of 1024, until a panel is closed or made smaller.
2. The blue mark of the current tool is smaller than before: as large as its picture, not as the button.
3. A letter picks a tool only while the map has the keyboard; after a click in a panel it needs Escape or a click on the map first.
4. In a window of 1024 the last options of Runway (Appch, TDZL, REIL) and of Taxi Routes (Name, Slop) are behind ">>".
5. The map has no scrollbar.
6. The pictures of the tools are smaller.
7. Departure, Arrival, ILS, Equipment Type and the exclusions are small buttons with "None" on them and no arrow, so it isn't plain that they open a list.
8. The button for the text of a sign is tiny.
9. On a white map in light mode only a thin frame sets the tilt buttons apart, where they were gray; their arrows are easy to read. In a narrow map they cover the end of the airport's name; there the scale also runs into the credit of OpenStreetMap.
10. The panels begin 34 pixels lower, and the rows of the properties are higher, so fewer fit.
11. In a very low window a tool that was picked by its letter can be out of view.
12. The user's layout of the panels is reset once.
13. Agents can't open the lists of the options with the MCP server's mouse; they set options with `set_tool`.

**Other than planned:**
- The current tool was to look like any pressed button (375). On the Mac that couldn't be seen while its window wasn't active, so it has the colors of a selection now (401). Icons and arrows don't grow with the text (376).
- Escape is a key that nobody took, not a shortcut for each panel (378), so no editor had to be changed.
- An option that is typed while a document without changes closes isn't stored (393).
- Screenshots of the map don't show the tools (390).
- `Qt::ClickFocus` of the panels stays: without it a click on a panel's title enters no typed option (394).
- `WED_LibraryPreview` never was an heir of the zoomer, so only three classes changed when it lost its scrollbars.

**For part 11:** what has no user any more, or only tests.
- `GUI_Pane` and `GUI_Window`: `PopupMenu`, `PopupMenuDynamic`, `TrapFocus`, `TrapNotify`, `IsDragClick`, `GetHelpTip`, `GetCursor` with `gui_Cursor_*`, `DragScroll` and all drag and drop of panes with its timer, `FindByPoint`, `FindByID`, `SetID`, `GetSticky`, `DrawWireFrame`, `IsEnabled`, `SetClearSpecs`. `IsEnabledNow` is used in `GUI_Pane` alone.
- `XWin`: `TrackPopupCommands`, `TrackPopupModel`, `StartDrag`, `TrackDragClick`, `SetCursorShape`, once those of `GUI_Window` are gone.
- `GUI_Commander`: `AcceptLoseFocus` and `AcceptFocusChain`, which nobody overrides with anything.
- Others: `GUI_GetTextFromClipboard`, `GUI_SetTextToClipboard`, `GUI_DrawCentered` with `GUI_PositionRect`, `GUI_GetFontSize`, `GUI_Rescale_S`, `GUI_Rescale_T`, `UTF8_align`, `UTF8_prev`, `WED_MapZoomerNew::PixelToLLv`, and the include folder `src/GUI/mmenu` in `cmake/WED.cmake`, which doesn't exist.
- The right half of `map_tools.png`, which only the old toolbar used, with `map_tools_blank.png` and `map_tools2_blank.png`.
- `GUI_Pane` and `GUI_Window` themselves stay, for the map, the texture editor and the 3D preview (438).

**To check on Windows and on a Mac:** the list at the end of [the plan](../plans/2026-12-25-qt-part10-map-frame.md). The Mac's part of it was partly done by hand on 2026-12-31. Still open: a Mac with AMD graphics, where the map stayed blank without a scrollbar in 2019, an old graphics driver on Windows, two screens with different scale, and a screen reader.

### The other parts

- **11, cleanup:** also the user manual (its chapter "The Editing Tabs" with its pictures, and that Ctrl or Alt gives a value to all selected objects, which it never said; its chapter on the hierarchy pane with figure 5, "click twice" to rename, what is "beneath" the hierarchy, the search with points, and all pictures of the window), and a split of `gui-framework.md`, which has more than 700 lines.

Tasks of their own, outside the parts:
- **A click is slow in large documents,** because the map walks all objects three times for each redraw; that is 95 % of its time ([punch list](../../bug-punch-list.md)).
- **The property inspector:** a form for the whole selection instead of a column for each object. `WED_PropertyEdit` and `MakeEditor` know no table, so it can use both.
- **The pictures of a folder in the preview,** after part 10: the grid, the test which one was clicked, and the names that are cut could all be a `QListView` in icon mode, with thumbnails.
- **`GetAGP` on damaged files** can crash WED when a document is opened. It is in the [punch list](../../bug-punch-list.md).

## What Qt replaced, and what is still custom

Replaced: the library's table, adapter, pane and filter bar (about 1170 lines, now 410), its keys, mouse, triangles, tips and scrolling; the splitters left of the map; the strip's bar
and the action behind a button; reading and checking the stored layout; Restore Frames.

| Still custom | Why | Can go |
|---|---|---|
| `GUI_QtFocus::FocusMoved`: Qt's focus and WED's chain of commanders | menus ask that chain for who takes a command | when the menus have `QAction`s for widgets |
| `GUI_QtFocus`: Cut, Copy, Paste, Clear, Select All, Undo, Redo for a text field | the Edit menu sends WED's commands | when the Edit menu has `QAction`s for widgets |
| `AddPanel` gives a panel's title and margin a focus, and `XQt_SetPanelFocus` names the list for it | the arrows work in the list after a click on the title, in a floating panel that becomes active, and when a panel comes to the front | if one accepts that such a click leaves the keyboard where it was |
| `PanelsChanged`, `BarHeight`, `GetClientSize` | the map needs its size before its first zoom, files need the old numbers | when the map is a canvas of its own |
| `XQt_WindowAround` | the panels keep their window alive with it while the document hears of a change | no |
| the check for a layout that is cut off in `SetPanelLayout` | Qt accepts it and forgets panels | if Qt fixes it |
| `XWinQtImpl::ShowWindow` shows floating panels after the window | Qt shows them too early for Wayland. Not on X11, where that took them off the screen (129) | if Qt fixes it |
| `XWinQtDock::event` | on Wayland a drag runs an event loop inside, and WED allows no commands there. It also lets go of the mouse, which Qt grabs again after the drag | the first if WED no longer needs that rule, the second if Qt fixes it |
| `XWinQtCanvas`: two more frames after each show; `RestoreFirstLayout` restores twice | a panel that changed its window was black on X11; a closed one got a wrong height | if Qt fixes it |
| `XWinQtStripButton` | Qt has no turned text on a button. It also ends an edit and moves the focus | no |
| `HierarchyView`: when a selection is one step (`Settle`, `mHeld`) | Qt selects at the press and at each move, the document wants one step, and a release can be lost | no |
| the same: lock and eye are drawn, and one click on them toggles | Qt has no such icons, and a check box can't show "locked by its group" | no |
| the same: `mOpenTimer`, `dragMoveEvent` | Qt's timer doesn't work on Wayland (114) | if Qt fixes it |
| `closeEditor` in `WED_EditView`, and `mMissed` in the hierarchy | saving a name can show a question, in the middle of Qt's own code | if renaming a runway asks before, not in between |
| `OldSplit` | older versions read those two prefs | when the maintainer decides so |
| `WED_EditView`: applies to all, holds back Qt while a question is open, repeats a lost release | Qt saves at Return from the event loop, and WED's writes can ask | no |
| `WED_PopupEditor`, `WED_SignWidget` | an editor of Qt has the size of its cell; no widget of Qt edits signs | no |
| `OptionsBar`: the row behind ">>" stays open while the keyboard is in the bar (377), and closes without an animation | Qt closes it when the mouse leaves, and what is typed on would go to the map; on the Mac it can miss that the mouse has left; and options that come during the animation stay hidden | if Qt fixes all three |
| `ToolIcon` | the only pictures of the tools are light on dark (431) | with new icons |
| `ChoiceBox`: when a list opens | a box in a table opens only at a second click in Qt | when one accepts that |
| `LibraryModel` lists a folder when it is opened; one picture for up to four icons | speed; a cell of Qt has one icon | stays |
| `Rebuild` keeps open folders, selection and position | the model is filled again | stays |

## Pieces to use again

| Piece | Rules and traps |
|---|---|
| `XWin::AddPanel(id, title, side, width, widget, height, behind)` | Order: `AddPanel` for all, the window's size, `SetPanelLayout`, show it. Never the layout before the size. `id` is stored: never change it. Raise `XWinQtImpl::layout_version` with each new panel. The height is for a panel below another one. `behind` makes it a tab of the panel with that id, which stays in front. Only left or right. The window owns the widget. Before it, give the content a minimum size (`SetMinContentSize`, as the document window does) |
| Strip | Comes with `AddPanel`. Order is that of the calls. See 36 for tabs |
| `XWin::AddTopBar`, `XWin::AddContentTools` | A bar across the window, a widget beside the content and one over its corner. Before `AddPanel`, and the bar is filled before it is added. The rules are in qt-window-layer.md |
| `WED_ToolOption` | A label and a control for one property of a tool. Holds a plain pointer to the tool; new ones only from the event loop. The rules are in wed-map-and-tce.md |
| `XWinQtCanvas` | Base of each new OpenGL widget, with `GUI_GraphState::BeginFrame` first in its `Draw`. `XQt_WheelDelta` for its wheel. The rules are in qt-window-layer.md |
| `GUI_QtFocus` | One per panel, parent is the document window, delete it before that. Connect signals with it as context, so they end with WED's side. Only `QLineEdit` gets text commands; extend it for other editors |
| Click that takes no focus | It ends no edit. `AddPanel` sends a click on the title to the panel's widget; if it is a container, name what takes it with `XQt_SetPanelFocus`, as the library does |
| Shortcuts | Qt panels don't hold back menu shortcuts while a mouse button is down, and `XWin::IsBusy()` is false there. Keep no undo operation open between press and release. A menu item with a plain letter would act from panels: `EveryShortcut` fails then |
| Tree and model | Look at `LibraryModel`: only roles and `data()`, no delegate. `setUniformRowHeights`, a stretched first column. Guard with `QScopedValueRollback` when the program selects |
| Calls into WED from a signal | They can close the window. Hold an `XWinQtKeep(XQt_WindowAround(widget))`, and touch nothing of WED afterwards without a check |
| `WED_EditView<View>` | Base of each view of Qt whose editors write into the document: the tree and the table of properties. In `WED_PropertyDelegate.qt.h` |
| `WED_PopupEditor(parent, content)` | A place in a table or a bar with a popup below it, for what needs more room. `on_end(save)` can't tell what closed it. A `QLineEdit` in `content` lets Return and Escape through already, but Tab goes round between two fields in it and ends nothing, and a held key that has opened it types into a field. The rules are in wed-ui-panes.md |
| `WED_SignWidget` | The editor for a taxi sign, on its own: `SetCode`, `GetCode`, `IsChanged`. It needs about 490 x 390 at the usual text size, so in a bar put it into a `WED_PopupEditor`. It has no signal for a change: read it when the popup ends |
| `WED_TextureEditor` | The texture and its tools, on its own. The document window must call `EndDrag` at `msg_DocWillClose`, next to the end of the hierarchy's edit, and before each write that is no dispatched command; `Detach` before the document's managers go. The focus proxy is the canvas. For part 10: the options are made in `MakeOption`, from the tool's only property |
| No `Q_OBJECT` | WED has no AUTOMOC. Lambdas only. Qt headers only in `*.qt.h` and `*.qt.cpp` |
| Tests | `TestPanel`, `Library` and `Doc` in `WEDQtTest.cpp`, `PanelWin` in `test_xwin.cpp`. Run them only through `test/qt/headless.sh`, one at a time |
| MCP `full` | Region and space for the whole window. `OpensPopup` refuses `QComboBox`, `QToolButton` with a menu and the menu bar by type, for clicks and keys: add each new kind of widget that opens a popup or drags. Drags and the right button work only in an OpenGL widget. `key` types into the panel with the focus (`XWin::KeyPanel`) |

**Where things are:** `src/UI/XWinPanels.qt.cpp` (panels, layout, sizes, MCP helpers), `src/UI/XWinPanelStrip.qt.cpp`, `src/UI/XWinGL.qt.cpp` (the OpenGL widget),
`src/UI/XWin.qt.cpp` (`ShowWindow`, `ContentEvent`), `src/GUI/GUI_QtFocus.qt.*`, `src/GUI/GUI_Window.cpp` (root of the old panes), `src/WEDLibrary/WED_LibraryPanel.*`,
`src/WEDWindows/WED_DocumentWindow.cpp` (constructor: order of all this).

**To check a part:** `cmake --build build_Release --config Release`, and once more with `--target WEDQtTest`, which is not in the default build. Then
`test/qt/headless.sh <wayland|x11> <program> [test]` with both test programs, `python3 test/mcp/test_phase1.py <WED>` to `3` the same way, and `test_parity.py` with `compare_parity.py`
against a run of the old program, with the panel open and closed. A new panel also needs a look by hand at another scale, light and dark, docked, floating,
**after closing and opening the document, and after a drag of the panel on X11**: the faults above were in no test.

## Known problems

For the maintainer to decide:
- Long names are cut in the list. Less indent, or icons without a column of their own, would help.

Left open after the final review, by the part that takes them:

- **Part 7:** all done: closing inside a selection (`closeInSelection`), a damaged layout with a hidden window (`damagedLayoutInNewWindow`), tabs (36). Only the offsets in the next point are left.
- **Part 8:** all done: phase 2 finds the strip and the panels by clicks, at either side (`find_strip`), and the focus after an alert is in decision 119.
- **Part 9:** the pane widths went with the splitters. As before: some sets can't be empty (Equipment Type of a ramp, Traffic Type and Operations of a runway use), and who unticks everything gets the old value back without a hint. The test `oldHierarchySplitterStays` still waits a fixed time in four places.
- **When the branch is merged:** remove `feat/qt_widgets` from `.github/workflows/build_qt.yml`.

In the [punch list](../../bug-punch-list.md): Qt loops
very long on a damaged toolbar count in the stored layout; an accessibility press on a strip button ends no edit; `forceRefreshIsAsync` fails now and
then; Wayland can bring back an older window size.

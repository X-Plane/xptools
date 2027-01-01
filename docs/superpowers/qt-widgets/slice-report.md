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

**Parts 7, 5, 6, 8, 9, 10 and 11 are done too;** their results are below: [part 7](#part-7-the-library-preview-done), [part 5](#part-5-start-window-about-and-preferences-done),
[part 6](#part-6-dialogs-with-tables-and-forms-done), [part 8](#part-8-the-hierarchy-done), [part 9](#part-9-the-properties-done), [part 10](#part-10-the-map-frame-done), [part 11](#part-11-cleanup-done). What is before these sections describes the first slice, except where it names part 7.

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
- The user manual (`src/WEDDocs/index.markdown`) describes the new window since part 11.

## Not checked

- **By hand on Windows:** nothing after the first half of part 9, so neither the finished properties nor the map's frame. Before that, panels, hierarchy, lists, closing and maximized windows were tried on a real Windows 11, with input injected by the system, on one screen at 100 %. On the Mac panels, lists, the hierarchy and the map's frame were tried with a real pointer.
- **The MCP phases and the comparison with the old program run in no CI.** The phases ran by hand on Linux and on a Mac; for Windows there is no record. The comparison ran only on Linux, last in part 10.
- A whole real desktop since part 1. The virtual display runs the same KWin. Several screens, and input methods other than IBus with Korean, were not tried.
- Real X11 without Xwayland.

What a person should try is in one list, [To check by hand](#to-check-by-hand).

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

**The pictures in the user manual** were made again in part 11.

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

**For part 11** there was a list of what has no user any more. It is gone, but for `GetSticky`, `GUI_DrawCentered` with `GUI_PositionRect`, and `UTF8_align`, which still have one. `GUI_Pane` and `GUI_Window` stay (438, 500).

### Part 11: cleanup (done)

- **Code:** what only the old controls needed is gone from `GUI_Pane`, `GUI_Window` and `XWin`, and so are the files that nothing used. What had no user before the port either is listed in the [punch list](../../bug-punch-list.md#files-without-a-user-to-be-decided-cleanup) (420 to 422, 500, 501).
- **Damaged `.agp` files** don't crash WED. All 646 `.agp`, `.ags` and `.agb` files of X-Plane load as in the old program, except that the log now names the right file when one is missing.
- **Documents:** the article on the GUI is three now (502), a script checks the links, and the user manual has text and pictures of the new window.
- **Tests:** `WEDQtTest.cpp` is split by area (463). What the tests cost is in [test-costs.md](test-costs.md); shorter waits save about 70 s on each of Wayland and X11, and 96 rows are gone (merged with 0fea1e5e4). Nothing that they covered was lost: 61.4 % of the lines and 49.0 % of the branches of `src/`, against 61.3 and 48.8 before.
- **Documents and exports:** no difference to the WED from before the port, with the panels in their places and with all closed (`test_parity.py`, 50 steps).
- **ObjView and XGrinder** open and draw on Linux and the Mac; on the Mac XGrinder also converted a picture. On Windows both were tried by hand before this plan, and have only been built since.
- **Review of the whole branch,** in three parts: "ready with fixes", nothing critical. The repairs were reviewed again. The important one in the code: a value of a wrong type in an argument ended WED's MCP server, and WED with it (461).
- **Found by the tests after that:** panels were stored as the user's without a change by him (475, 495), and a drag right after a document has opened could crash on the Mac, through a fault of Qt (476).

**Results** of the last run:

| System | `XWinQtTest` and `WEDQtTest` |
|---|---|
| Linux, Wayland and X11 | No failure: 1291 and 4948 passed in both together |
| Windows | No failure: 581 and 2468 passed (GitHub) |
| Mac | No failure: 596 and 2457 passed. Apple silicon, by hand and by the tests |
| Linux, with AddressSanitizer and UndefinedBehaviorSanitizer | No failure, and one report, in old code: "Upgrade Jetways" didn't say at which doors a jetway docks. Repaired, and the test has no report since |

**Weight,** against 23aa302cd: that one has Qt windows already, but WED's own panels and controls. The program from before all of Qt wasn't measured. Los Angeles from the Gateway, 72251 objects, Linux, Wayland, the map equally wide in both, medians of five:

| | Old | New |
|---|---|---|
| Size of the program | 74.0 MB | 77.7 MB |
| Start | 0.29 s | 0.08 s |
| Open the airport, until the picture is complete | 1.92 s | 2.23 s |
| Memory after that | 430 MB | 440 MB |
| Drag the map, 30 steps, in cycles | 9.5 G | 9.5 G |
| Select another object, in cycles | 69 M | 84 M |
| The same with the tool for taxi routes | 65 M | 115 M |

- The two lines of selecting are from before the properties went through the document once instead of twice (47c04661a). That saved 19 % with the plain tool and 13 % with taxi routes, measured on another day. What is left with taxi routes is in the [punch list](../../bug-punch-list.md#large-documents-each-redraw-of-the-map-walks-all-objects-three-times).
- No single cause was found for the 0.3 s at the opening. One frame less would save 0.13 s. That was tried and taken back (26c76db4d), as the map could stay blank with a driver that nobody has tried.

## Lines added and removed

From `git diff --shortstat` between two commits of the branch, in the order of the work. `src/` has no tests; those are in `test/`.

| Part | From, to | `src/` | `test/` |
|---|---|---|---|
| The window layer on Qt, before this plan | 0137e80cd, 23aa302cd | +16312 -40975 | +17189 -0 |
| 1 to 4, the library | 23aa302cd, 4d6c0a176 | +1447 -1343 | +3058 -74 |
| 7, the preview | 4d6c0a176, 29577caa7 | +759 -729 | +645 -94 |
| 5, simple dialogs | 29577caa7, 093ede5ed | +1187 -1619 | +1267 -34 |
| 6, dialogs with tables | 093ede5ed, fce6baf90 | +2965 -5402 | +6101 -416 |
| 8, the hierarchy | fce6baf90, e8a610234 | +1824 -1844 | +6078 -432 |
| 9, the properties | e8a610234, b0d9c4891 | +8277 -6006 | +25465 -8301 |
| 10, the map frame | b0d9c4891, acc66cd64 | +1775 -16200 | +4461 -1298 |
| 11, cleanup | acc66cd64, 49f44e062 | +677 -1315 | +34065 -33470 |
| **Parts 1 to 11** | 23aa302cd, 49f44e062 | **+16904 -32451** | **+40011 -2990** |
| **All, against `master`** | 0137e80cd, 49f44e062 | **+32049 -72259** | **+54210 -0** |

- The rows don't add up to the sums: a line that one part added and a later one removed counts in both, and in no sum.
- The parts overlapped, so each row is what came to the branch in that time, with repairs of other parts. Part 10 has the unused files of part 11 in it (5438 lines less) and the last fixes of part 9. Part 9 has the repairs of saving, DSF files and exports.
- The first row also has the fixes of 2.7.3 and the MCP server from pull request #68, and 7596 lines of licence texts.
- In part 11 most lines of the tests only moved to other files.

Tasks of their own, outside the parts, are in [Deferred, by name](../plans/2026-12-25-qt-part11-cleanup.md#deferred-by-name).

## To check by hand

The only list; it replaces those of the parts. Left out is what the test programs check on all three systems: that all compiles and links, typed values at save, close and quit, Escape and then the letter of a tool, edit commands in fields, how lists and popups end.
On the Mac these were tried with a real pointer on 2026-12-31 and 2027-01-01, and are left out there: panels dragged, floated, docked and put beside each other, long lists, a plain drag in the hierarchy, Stage Manager, the marks of the current tool. What was tried on Windows is still in the list, as much has changed since.

**How:** with a copy of a package, scratch `--prefs`, `--xsystem` and `--cache`, never with your own X-Plane folder, and never submit to the Gateway. Your own download cache must stay untouched. Where a log out or the release build is tried, close everything else first. The riskiest comes first in each list.

### Any system

1. Rename a runway that a taxi route and a sign refer to, in the table and in the hierarchy. Click the map, answer the question, move the mouse: nothing is dragged. Once with a click into the map of a second document, and once with a click on a check box, which changes once.
2. The map shows at once after opening, resizing and minimizing. A scrollbar was brought back in 2019 on Windows, and for AMD graphics on the Mac, because the map stayed blank without it. So try an old graphics driver, and such a Mac.
3. Two screens with different scale, and 100, 150 and 200 %: move the window, a floating panel, the floating preview, the start window. Open a list at the edge between the screens. All stays sharp, and the map doesn't change.
4. Change between light and dark while WED runs. All can be read: start window and About with the logo, dialogs, the strips at both sides with their turned buttons, a selected row with its icons, tabs, tool icons, options, tilt buttons.
5. Drag in the hierarchy with a real mouse: between rows, into a folder, scrolling at the edge, Escape, to another document. Nothing disappears. (Mac: also with Cmd and Option, and a click with them on a lock.)
6. Float the preview with nothing selected; its strip button hides it and shows it again. With an object: never black, smooth edges, right drag, wheel. The texture editor too, docked and floating. With an old driver a picture without smooth edges is fine, none is not.
7. An input method in the search field, docked and floating, and in a name. Accents and Japanese in names, in paths of an import and of a reference image, and in the comment of an upload to a server on this computer. All arrive right, also after saving.
8. A narrow window: ">>" opens the second row of options, and a list in it works. With large system text all can still be used, and icons and arrows grow. Cut texts in lists end in "…", or as the system does it.
9. Import from the Gateway on a freshly installed system: the list loads, so the certificates are found.
10. Dialogs stay in front of their window, and WED is in front again when they close. The list of problems covers no file window. The start-up messages appear, and the start window doesn't jump.
11. A facade with sloped walls in the preview and in X-Plane: they look the same.
12. A screen reader reads tools, options, properties and rows of the hierarchy. Lock, eye and pictures of signs have only tool tips.
13. Undo by keys: in a field it is for the text, with the focus in a list or tree for the scenery, and it works while a panel is dragged. Delete does nothing in the library.
14. A list of check boxes or a sign editor closes with a click into another window or another program, and saves once.
15. Cut off half of the `earth.wed.xml` of an open, changed package, with a good `earth.wed.bak.xml` beside it. File > Revert, then Cancel: the document is as before.
16. New Scenery Package with the mouse, then F2 (Mac: Return) without a click in the list: the name can be typed. A rename that only changes upper and lower case works.
17. `test_phase1.py` to `3` on Windows, and `test_parity.py` on Windows and the Mac against its own older run, on a screen with room for 1750 points.

### Windows

1. Lock the screen while you drag an object. Afterwards it isn't stuck to the mouse.
2. Log out with a name half typed in the hierarchy. WED asks to save.
3. Drag a panel by its title to each side, float it, close it, open it by the strip. Close and open the document: a floating panel is in front of its window. Restore Frames.
4. Windows 11, light: the tilt buttons can be seen over snow or a white map. The style rounds and colours a selected row in its own way: icons and "VAR" in the library are readable.
5. Open a command prompt in a package's folder and rename the package in WED: one message, the old name stays. The same for a new name that ends with a space or a dot.
6. Alt+F4 closes only the dialog that is in front, and does nothing during an upload or while a list is open. Alt and arrows work in the start window's menu, Ctrl+Y and Alt+Backspace in fields.
7. Maximize a new document, save, close, open: it is maximized, with the same view.
8. An upload to a server on this computer, also one that fails: neither its folder (`temp` and six letters) nor the zip stays in the package.
9. The arrows of the number pad in the sign editor, with Num Lock on and off.
10. The download cache with a junction in it to a folder elsewhere: nothing outside is deleted.
11. A double click in the start window opens the package under the mouse. The old window was reported to open another one now and then; that was never seen here.
12. With the list of problems in front, the menu of the document works.

### Mac

1. Click twice, slowly, on a list in the properties that is low on the screen. Qt may choose the entry under the pointer then. It can be seen, and one undo takes it back.
2. A signed and notarized build, on macOS 14.4 if possible: it starts, and the map shows. This was never tried.
3. Type a value and press Cmd+Q, or use Quit in the Dock: WED asks, and "Save" keeps the value. Log out with a changed document: WED asks, and Cancel stops the logout. Cmd+Q during an upload.
4. Float a panel, drag it slowly to the bottom of the screen, close the document. No crash, and the panel lands or floats (346).
5. The menu bar with the start window, a document, a dialog and the list of problems in front: all menus, and About, Preferences and Quit. Commands of the document are grey under a dialog. Dialogs are windows, not sheets, and Cmd+. and Esc cancel them. A command picked from the menu bar while a name is edited applies the name first.
6. Cmd+X, C, V, A and Z in fields of dialogs, searches, table and options, and with another program; Cmd+C also for text in About. Cmd+W with an open list does nothing to the document.
7. With an open field click a strip button, the variant button and a tool: buttons take no focus there, and the value stays. After a list or a check box of the options the letters pick tools.
8. Return renames in lists and trees, Cmd+O or Cmd+Down opens. Cmd+Delete and Delete in the hierarchy. Return held down in an upload doesn't also answer the question about warnings.
9. Cmd and Option with Return, a check box and a choice apply to all. Option with letters and arrows in the sign editor, a long press for accents. Ctrl+click in the hierarchy opens the menu, and toggles nothing.
10. Trackpad and a slow wheel: zoom in map and preview at the same speed, one step per notch. Two fingers, and Ctrl with a drag, move the map. On a Retina screen the preview and the texture editor have smooth edges.
11. New document with the Dock at the left: the window isn't under it. Full screen and back: a closed panel stays closed, the others keep their width.
12. A folder in which `earth.wed.xml` can't be replaced: WED asks at Save, and Return means Cancel.

### Linux

1. GNOME: log out with a changed document. In a simulation WED ended without a question and the edits were gone; the saved file was intact.
2. GNOME, and another window manager: File > Import opens the desktop's own file window, and Cancel comes back to WED.
3. Wayland: drag a panel out and back with a real mouse. It docks, and the next click works.
4. Ubuntu 22.04: draw half a taxiway, choose a marking in the options with the arrows and Return. The shape stays unfinished. And a new document fills the screen; on GNOME 42 it was 1024 x 768.
5. Real X11, without Xwayland. Start WED without a mouse, then connect one: clicks may count twice until WED is started again, a fault of Qt.
6. Copy text between WED and another program, both ways.

### At the merge

- **`build_qt.yml` must start for `master`** instead of `feat/qt_widgets`. Otherwise nothing builds or tests `master` by itself: `build_wed.yml` starts only for release branches and runs no tests, and the code for Windows and macOS depends on this CI.
- **Pull requests:** #68 is in this branch. #69 (small pictures in DDSTool) and #70 (a failed save closes the document) aren't, and the branch has repairs of its own for both (30695c7c1, b40d8e74f).
- **`docs/superpowers` can't simply be deleted.** The articles, the punch list and comments in `test/qt` refer to "decision N" or to its paths, in nearly 200 lines, and `log.md` most of all. Find them with `grep -rnE 'docs/superpowers|[Dd]ecisions? [0-9]+' docs/knowledge docs/bug-punch-list.md test src`. Two ways:
  1. Put the reasons that are still needed into the articles and the punch list, take the references out, and delete the folder. More work, and nothing is left that only this port explains.
  2. Keep the two `decisions.md`, here or next to the articles, and delete plans, specs and reports. The numbers stay valid; paths need a change if the files move. The two logs count on their own, so a number can be in both: say which one is meant.
- **Squash or not:** some commit messages name people, and a squash leaves those behind. But many decisions say "revert the commit", and after a squash there is none.
- **The release** needs an entry in `src/WEDCore/README.WorldEditor`; "What users notice" of each part has the points.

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

## Open points

Each point that an earlier part left open is done, or is here.

| Point | Where it is now |
|---|---|
| Closing inside a selection, a damaged layout with a hidden window, tabs (part 7) | done: `closeInSelection`, `damagedLayoutInNewWindow`, decision 36 |
| The strip in phase 2, the focus after an alert (part 8) | done: `find_strip`, decision 119 |
| Widths of the panes that snap back (part 9) | done, they went with the splitters |
| A press on a strip button by a screen reader ended no edit | done: it was about the old text fields, which are gone |
| A damaged `.agp` crashes WED when a document is opened | done in part 11, `damagedAgp` |
| `GUI_Pane` and `GUI_Window` have functions without a user; `gui-framework.md` is too long; the user manual | done in part 11 |
| Some sets can't be empty, and WED doesn't say so | [punch list](../../bug-punch-list.md#who-unticks-everything-in-some-sets-gets-the-old-value-back-without-a-hint) |
| A click is slow in large documents; a damaged layout can hang WED; `forceRefreshIsAsync` fails now and then; Wayland can bring back an older size | [punch list](../../bug-punch-list.md) |
| A large airport opens about 0.3 s later than before the panels | stays, see [part 11](#part-11-cleanup-done): no single cause was found |
| `oldHierarchySplitterStays` waits for fixed times | stays, shorter since 0fea1e5e4 |
| Long names in the library, pictures of a folder as a list, the property inspector, the height of the rows, room for the map on small screens | [Deferred, by name](../plans/2026-12-25-qt-part11-cleanup.md#deferred-by-name) |
| What was never tried | [To check by hand](#to-check-by-hand) |
| `feat/qt_widgets` in `build_qt.yml`, and what becomes of `docs/superpowers` | [At the merge](#at-the-merge) |

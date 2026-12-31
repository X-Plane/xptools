# WED Application UI: Windows, Menus, Property & Library Panes

> Source: `src/WEDWindows/`, `src/WEDProperties/`, `src/WEDLibrary/` (plus the glue in
> `WEDCore/WED_Application.cpp`, `WEDCore/WED_AppMain.cpp`, and the menu plumbing in
> `GUI/GUI_Application.cpp`, `GUI/GUI_Window.cpp`, `GUI/GUI_Commander.cpp`, `UI/XQtMenus.qt.cpp`)

## Things That Will Bite You

### Submenus are attached by hard-coded item index
`WED_MakeMenus` (`WED_Menus.cpp`) attaches every submenu with `CreateMenu(title, items, parent, N)`,
where `N` is the parent item's **position in the parent's `GUI_MenuItem_t[]` table, counting
separators**. Insert, remove, or `#if` out a row above an anchor and the submenu lands on the wrong
item. It has broken in practice: `ff5636e5e` ("fix menus entries out of sync") and `cd4f16b18`
("fix duplicate menu entry", the Advanced index going from 13 to 14). Two anchors are computed from
feature flags. File→Advanced is `14 + 2*HAS_GATEWAY + ROAD_EDITING`, and the View→3D Preview anchor (17 or 18)
switches on `WITHNWLINK`. These formulas assume the flags are exactly 0 or 1. `GUI_Application::CreateMenu` asserts
that the index exists, but not that it is the right row. For the View menu the test `mapModes` in `WEDQtTest` checks that.

### Several enum ranges in `WED_Menus.h` are order-coupled to other files
- `wed_Export900 … wed_Export1212` must stay parallel to `WED_Export_Target` (`WEDCore/WED_Globals.h`).
  `WED_DocumentWindow` converts with `wet_xplane_900 + (command - wed_Export900)`, and
  `WED_GetTargetMenuName` indexes `kExportTargetMenu[]` by target number. `wed_ExportGateway` is
  special-cased because `wet_gateway == 99`.
- `wed_AddMetaDataBegin+1 … wed_AddMetaDataEnd-1` must match `known_keys[]` in
  `WEDImportExport/WED_MetaDataKeys.cpp` row for row, including the `#if GATEWAY_IMPORT_FEATURES`
  hole for Credits. That submenu is built at runtime from `META_KeyDisplayText`. The
  Begin/End sentinels also size the static `kAddMetaDataMenu[]` (one spare slot for the NULL terminator).
- Command values change with build flags because some enumerators sit inside `#if HAS_GATEWAY` etc.
  **Never persist a `wed_*` command id.**

### Returning 0 from `CanHandleCommand` passes the question up the chain; it does not mean "disabled"
`GUI_Commander::DispatchCanHandleCommand` walks from the focused commander up to the root and
stops at the **first** handler that returns non-zero. So "disabled" really means that nobody in
the chain returned 1. `WED_Application::CanHandleCommand` depends on this. It catches
`gui_Undo`/`gui_Redo` when the document window has nothing to undo, resets the label to
"&Undo"/"&Redo", and returns 0.

### Menu labels set through `ioName` are sticky on every platform
`FillMenu` in `XQtMenus.qt.cpp` passes in an empty `ioName` and only changes the label when it comes back non-empty.
If your `CanHandleCommand` customizes a label, it has to set one on **every** return path. For
example, `WED_CanSetCurrentAirport` returns 0 without touching the name when the selection is not
exactly one airport. By code reading, the item then keeps its last "Edit Airport X" label rather
than going back to "No Airport Selected".

### `CanHandleCommand` runs for every item, every time a menu opens
`FillMenu` in `XQtMenus.qt.cpp` asks for **every** item of a menu when that menu opens (`aboutToShow`), and again for a
command that is about to run. `CanX` functions have to be cheap and null-safe. Past
bugs: `b01a002b5` (the menu got very slow on large files because a `Can` function recursed the
whole world; it was changed to look only at the selection) and `7ffe6656a` (clicking the menu bar
crashed on a new empty document because `WED_CanCopyToAirport` had no null check on the current
airport).

### `HandleCommand` must re-validate; not every path goes through `CanHandleCommand`
Buttons (`WED_StartWindow::HandleCommand` carries the comment "buttons do NOT check whether we are
command-enabled, so recheck!"), programmatic `DispatchHandleCommand` calls, and commands queued by
`BeginDefer` and replayed at mouse-up (`GUI_Commander::EndDefer`) all skip the enable check. By
the time a deferred command replays, the state may have changed. Follow the pattern in
`WED_DocumentWindow::HandleCommand` (`gui_Undo: if (um->HasUndo())`), or make `WED_DoX` safe on
empty input.

### Map-pane commands work because the document window forwards them
`WED_MapPane` is a `GUI_Commander` but does **not** override `HandleCommand`. Its handlers are
named `Map_HandleCommand` / `Map_CanHandleCommand`, and the only caller is the `default:` branch
of `WED_DocumentWindow`'s switch. That is why View-menu commands work while the property table
has focus. The texture editor has no commands.

### WED's own text fields take Cut/Copy/Paste/Clear/Select All, but not Undo
When a `GUI_TextField` has focus (editing one of the map's tool options), it handles
`gui_Cut/Copy/Paste/Clear/SelectAll` itself. `gui_Undo` falls through to the document window, so
Cmd/Ctrl-Z during a cell edit undoes the last **document** command. The Edit menu's "Clear" item
deliberately has no Delete-key shortcut (see the comment in `kEditMenu`). Delete/Backspace is
caught in `WED_DocumentWindow::HandleKeyPress` instead, after `Map_KeyPress` gets first try, and
re-dispatched as `gui_Clear` so that `PreCommandNotification` hooks still run. That is only for keys that WED's OpenGL area gets: with
the focus in a Qt panel, Delete stays there. A `QLineEdit` in a panel does take Undo and Redo while it has something to undo; see
[gui-framework.md](gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).

### A command that fires mid-drag would nest undo commands
`WED_UndoMgr::StartCommand` asserts (and can "panic"-abort) when a command starts while another
is open. The UI prevents this in two ways. `GUI_Window::ClickDown` calls `BeginDefer` on the
**root commander (the app)**, so commands and keys are queued until `ClickUp` has run the pane's
`MouseUp`. And `WED_HandleToolBase` registers as a `GUI_Commander_Notifiable`, so its
`PreCommandNotification` commits any in-flight drag or selection operation before a command
runs. The notifiables are called only for commands that are not deferred, so the second mechanism
is a backstop for paths that skip the first (a different commander root, a programmatic dispatch
with no button down). If you add a UI path that calls `StartOperation`, keep both in mind. Neither covers a mouse button held in a
Qt panel: nothing defers commands there.

### Property edits are wrapped in undo explicitly, not "automatically"
`WED_WriteProperty` calls `StartCommand("Change <prop_name>")` before the first object that it
writes and commits after the last one, so it produces one undo step for all targets, and none if nothing differs in the end. The file picker of
`WED_PropertyPanel` runs **before** that, so no modal dialog happens inside an open command. Keep it that way. The one exception is
the name of a runway, see [below](#reading-and-writing-a-property-without-a-ui-wed_propertyedit). Selection changes are undoable too.

### Apply-to-all copies the clicked object's whole value
Alt or Ctrl (Cmd on a Mac) at the end of an edit, and "Copy to All Selected Objects", make `WED_PropertyModel::setData` write with `AllRole`: to every selected
`WED_Thing` that has a property **with the same name and the same `prop_kind`**, where it may be edited. Nothing checks the
enum domain before the setter does. For a non-exclusive `prop_EnumSet` the whole set of the **clicked cell** is written to all targets. It is not a per-object toggle.
The map's tool options (`GUI_TextTable`) have the same keys, but only one object.

### The property UI binds to property names as strings
`WED_ReadProperty` treats `"Locked"` and `"Hidden"` apart, to say whether a parent is locked or hidden (`inherited`) and to refuse them for the rings of polygons.
These names come from `PROP_Name("Locked", …)` etc. in `WED_Entity.cpp` and
`WED_Thing.cpp`. If you rename one, that is lost without a word. `WED_HierarchyModel` asks for these two and `"Name"` by name as well. Property names that
start with `.` are hidden from the properties (`WED_PropertyNames`).

### The order of the map's modes is an implicit enum
`tab_*` in `WED_MapPane.h`, `kModes` in `WED_PropertyPanel.qt.cpp` and the `wed_Map*` commands (View→Map Mode) go together. **The map has the mode:** ask
`WED_MapPane::GetTabFilterMode`, never the tabs. A tab only sends the command, and after each `wed_Map*` command `WED_DocumentWindow::HandleCommand` calls
`WED_PropertyPanel::ShowMode`. A new place that calls `SetTabFilterMode` by itself has to do that too. What a mode does is all in the map's hide and lock filters.

### Destruction order: panes outlive the document's managers
`gui_Close` or the window's close box calls `WED_Document::TryClose` (save prompt), which calls
`AsyncDestroy()` and then immediately `delete this`. `~GUI_Destroyable` removes the object from the
dead list, so the async path is effectively cancelled. `~WED_Document` deletes
`mTexMgr`, `mResourceMgr`, `mLibraryMgr`, **then** broadcasts `msg_DocumentDestroyed`. On that
message `WED_DocumentWindow::ReceiveMessage` does `delete this`, and `WED_StartWindow` takes it out
of `sDocs`, so `IsOpen` is false and the package can be renamed again. So every pane is destroyed after the texture, resource, and library managers are gone,
but while `mArchive` is still alive (it is a member and is destroyed after the dtor body). Pane
destructors must not touch those managers. `~WED_LibraryPanel` only touches its widgets, and `~WED_PropertyPanel` detaches the model
and the texture editor (test: `closeWithTheTextureShown`). `GUI_Broadcaster`'s dtor detaches its listeners, so the panel's listener registration on the dead
`WED_LibraryMgr` is safe. Also, the window is gone by the time `HandleCommand(gui_Close)` returns 1. Never touch a
member after `TryClose()`. `WED_DocumentWindow::Closed()` returns `false` because the close
happens through the document.

### The menus must exist before the start window, and it must never be deleted
`WED_AppMain` calls `WED_MakeMenus` and then creates `WED_StartWindow`, which takes the menu bar once, in its constructor. It is no
`GUI_Window`, so `UpdateMenuBars` doesn't reach it. Without a start window the user can't open a package, and nothing would
quit WED. `WED_StartWindow::Closed()` therefore dispatches
`gui_Quit` instead of closing. `delete start` happens only after `app.Run()` returns.

### Start window: the list has no memory of its own
`Fill` makes the list anew from the package manager and `sDocs` after each message, so state kept in the model is lost.
- **A package is its name, as bytes** (`role_Package`), never its row or the text on the screen: rows move with each scan, and on Linux a folder name needn't be UTF-8.
- **A rename doesn't happen in Qt's commit.** `PackageModel::setData` only notes the name; `ApplyRename` runs from the event loop, as `RenameCustomPackage` can show an alert and
  fills the list. The model shows the new name only when the folder has it.
- When exactly one row differs and it isn't the selected one, `Fill` keeps the rows instead of clearing the model. Otherwise a double-click that ends a rename would lose its second click.
  `RenameCustomPackage` keeps the package in its place too, and so does `CreateNewCustomPackage`. Only the next scan that finds a change sorts the list; a wrong order alone is none
  for `Rescan`, as it comes each time the window becomes the active one, also with the first click of a double-click.
- `RenamePackage` refuses names that would go wrong without a word: with `/` or `\`, a dot in front (hidden from the list), a space or dot at the end (Windows drops them),
  and names that exist in the list, on the disk or as an open document. MCP's `new_package` has only some of these checks ([punch list](../bug-punch-list.md)).

It has two pages: one for the messages while WED starts and then "choose your X-Plane folder", and the packages. `ShowPage` chooses, and does nothing until `ShowMessage("")`: activation and the
package manager's messages arrive in the middle of the start.

### Start window: each command first ends an open edit of a name
A typed name is applied from the event loop, after the editor has closed. Opening a package can run an event loop itself (the question
about an import), so `EndEdit` applies the name before any command, and the command isn't done if the name is refused. A new way into the
window has to call it too: `HandleCommand`, `MenuPicked` and `CanQuit` (from `WED_Application::CanQuit`) do. Until the new document is in
`sDocs`, `sOpening` has its name; meanwhile nothing can be opened, renamed or quit. A test needs a real dialog for this: the modal hooks
answer without an event loop.

### The 3D preview window is its own commander root
`WED_MapPreviewWindow` is created with a `nullptr` commander parent, so it is not in the app's
focus chain. Its `HandleCommand` forwards only the three preview commands to the document window.
Everything else returns 0 on purpose, so that editing never happens from a window where the user
can't see the result. Its `CanHandleCommand` has the same list; keep the two alike. So while the preview window is
active, all other items are disabled.

### A selection can have an object and one inside it
In `WED_GroupCommands.cpp` each command has to deal with that. Moving both makes a loop of parents, and WED hangs.
- Skip what has a selected ancestor (`Iterate_HasSelectedParent`), as Group (also when it is enabled) and Duplicate do, or refuse (`WED_IsSelectionNested`), as dragging does.
- `WED_FindParent` can then return one of the selected objects itself, depending on their IDs. Group corrects that in `parent_for_group`.
- `GetMyPosition()` of a selected object is an index in its own parent. In another one it can be past the end, which `AddChild` only checks in DEV builds.
- Take what is deleted out of the selection, also if the same command has just put it there (Ungroup).

### Don't edit `WED_GroupCommands.cpp.better`
It is a stale copy (last touched in `c89843f9d`). No build file references it. All command
implementations live in `WED_GroupCommands.cpp`.

## Architecture

### Window assembly (`WED_DocumentWindow` constructor)
One window per open package. `WED_StartWindow::HandleCommand(wed_OpenPackage)` constructs a
`WED_Document` and a `WED_DocumentWindow`, with the **app** as commander parent (`GetCmdParent()`
of the start window, not the start window itself). The pair is tracked in the static `sDocs` so a
second open just `Show()`s the existing window. Around the map there are Qt dock panels: at the left the library and its preview (`WED_LibraryPanel`), one below the other;
at the right the hierarchy (`WED_HierarchyPanel`) and below it the properties (`WED_PropertyPanel`). The OpenGL area in the middle is a `GUI_Packer` with the map's
top bar and `WED_MapPane`, nothing else.

Cross-wiring happens in the constructor and depends on order. The map is made before the library panel, which
gets it in its constructor and gives it the selected item. The properties
are made last, below the hierarchy, and get the map's mode. Each panel is a
listener on the archive. The old splitters, window rect, map state, preview-window state,
hierarchy-closed set, and export target round-trip through doc prefs on `msg_DocWillSave` /
`msg_DocLoaded` (`window/*`, `PropertyPane0/Closed`, `doc/export_target`). `gExportTarget` is a
**global**, so the export target of whichever document loaded or saved last applies. The window also
writes `doc/xml_compatibility` and warns on open when the file came from a newer WED.
A window whose position the system doesn't tell (Wayland, `XWin::HasKnownPosition()`) keeps the stored one when it is
saved, and a document without a stored size opens maximized. So does one with `window/maximized` 1, which each save writes
as 0 or 1; a full screen, which the green button of a Mac gives, is stored as 1 too. `window/width` is then that of the maximized window, so "restore down" after opening gives a window about as large as the screen. If a file has its own
`window/width`, the flag is read from the file only: files of older versions have none, and would get that of the document that was saved last. Older versions ignore the flag but
write it back as it was, so a file made smaller there still opens maximized here. The constructor builds everything in a hidden window and calls `Show()` once
the window has its size. The panels get theirs right after that. `Maximize` comes after `SetBoundsSafe`, as `XWin::Resize` ends the maximized state. Don't show it earlier: on X11 a slow window manager then still sends an older size, and Qt makes a
wide panel narrower for good. KWin on X11 maximizes a window that fills the whole screen when it appears; the stored size stays as it is, but a save then stores it as maximized.

The layout of the dock panels is per user, not per document: `XWin::GetPanelLayout()` in the global pref `qt/document_panels`, read by the constructor and
written by the destructor if it has changed, so of those the document that closes last decides. Raise `XWinQtImpl::layout_version` in `XWin.qt.h` when WED gets other panels; stored layouts are then forgotten. View > Restore
Frames (`wed_RestorePanes`) puts them back where they were added, with sizes for the window as it is now.

**Sizes of the panels at first** (`XWin::AddPanel`, see [gui-framework.md](gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth)):
- The right side is as wide as `WED_PropertyPanel::WantedWidth`: all seven tabs can be read, and the table has room for the names and two objects (`WED_PropertyView::sizeHint`). That includes the frame of a floating panel, as Qt gives a panel that is pulled off the width that it had at the side (test: `floatingPropertiesShowAllTabs`). Never a part of the window: a third of 5120 is no use. So `main_split2` has no say.
  The properties get the share of the height that `prop_split` has in the file, else half. The preview gets two fifths of its side.
- `WED_DocumentWindow::PlacePanels` places them, from the user's layout if there is one. If that doesn't come back exactly as it was stored (`saveState` holds the sizes), the window is another one, and `LeaveRoomForContent` limits a right side that is wider than the map (test: `userLayoutComesBack`). Restore Frames does the same without the user's layout.
- **When: after `Show()`, and once more if the system maximizes the window only then.** Linux does that from the event loop; the Mac does it inside of `Show()` (read in Qt's source, simulated, not tried). Windows does too, but there Qt gives the widget the new size only from the event loop, though `QWindow` has it at once. `PlacePanels` then made the maximized window as small as the panels need, and it stayed so. `XWinQtImpl::ShowWindow` therefore gives the widget that size itself (tests: `maximizedBeforeQtKnows`, simulated; `wideLayoutMaximizedLate` on Windows). If `Show()` has changed the size, that was it, also if the window is narrower than the screen, beside a dock (test: `maximizedBesideADock`). Else `XWin::WaitsForMaximize` tells whether more is to come, by the width of the screen. On the Mac it never is: the size is always there after `Show()`, also if it is the same as before, and that of a full screen comes while Qt still says maximized. If it waits,
  `GLReshaped` places the panels at the first other size (`mFirstSize`), and never again: a later size, such as a full screen, comes when the user has arranged them (tests: `maximizedPanels`, `panelsStayInTheSession`).
  **The waiting also ends with the first press, key or command** (`XWin::HadInput`, `HandleCommand`), as no other size may ever come: beside a dock on Wayland, or on X11 with several screens, Qt doesn't know the room that is left, and a window stored with its maximized size gets no news (test: `waitingEndsWithTheUser`).
  `mFirstSize` is read after `PlacePanels`, which makes the window wider if the panels need more than it has; X11 reports that before the maximized size (test: `wideLayoutMaximizedLate`). Anything else that depends on the window's size has to wait for that too.
- **The destructor stores the layout only if it differs from what was placed** (`mPlacedPanels`): what a small window makes of the panels is nothing for the next document.

`GUI_Window::SetBoundsSafe` puts a window entirely on one screen and shrinks it if necessary, unless it covers two
(`XWin::LimitToScreen`). That must not reach the file: store
`GUI_Window::GetBoundsToStore`, not `GetWindowLoc` and `GetBounds`. It returns what `SetBoundsSafe` was given until the user moves or
resizes the window. A maximized window also keeps its stored size, unless it is wider than that, or on a screen where no part of the window was (test: `maximizedOnTheSecondScreen`, with `SCREENS=2` for `headless.sh`): a file from a larger screen would lose its size there. On Wayland a window that is made smaller within the first second was made so by the system.

**Splitters** (`window/main_split`, `main_split2`, `prop_split`, `prev_split`): this version has none, but older versions that open the file do. They are positions in the whole client area.
- They say how large the panes of older versions are. Only `prop_split` is also for a panel of this one, at first, see above; what the user does with that isn't written back. `main_split` counts from the left, and `prop_split` and `prev_split` from the bottom, so each is the size of a pane and is written as it was read.
  `main_split2` also counts from the left, but the pane is at the right of it: what stays is the width of that, so the number changes with the width of the window (test: `oldWindowPrefsStay`). All are limited so that an older
  version shows no pane of no size (`OldSplit`). Opening and saving at the same size changes none of them. Those outside the stored size count as not stored (`mStoredSplit` is -1). A save then
  writes the default ones of the older versions, and for `main_split2` the width that the panel wants, not the smaller one that a small window gives it (test: `uselessSplittersAreReplaced`).
- The content, which is the map with the bar of the tools above it, can get as small as `SetMinContentSize` says, 200 x 200. What has too little room is left to Qt.

**Open edits:** `WED_DocumentWindow::EndEdits` ends those of all panels: before each command (dropped at Undo and Redo, else saved), at `msg_DocWillClose`, and after a button of the
panels (`PanelButton`). A new panel with an editor goes in there. What saves, exports or closes and is no dispatched command has to call it first, as the MCP server does.
- `EndAllEdits` saves in all documents and in the options of the map's tools, before something changes how typed text is read (the unit of length).
- A click elsewhere, a dialog or another window takes the focus, and then Qt saves. So the dialogs that change the document or the selection need no call of their own.
- What takes no focus and is no command, such as a change by the MCP server, is up to the panels: before one fills its view with other rows, it saves (`WED_PropertyPanel::Refill`, `WED_HierarchyPanel::SaveAndCatchUp`).
- **While a popup of the table is open** (a list, several choices, a sign), Qt gives no shortcut to the window: it takes the popup for the active one (`qWidgetShortcutContextMatcher`), so Ctrl+S and Ctrl+Z do nothing until it is closed. On the Mac the menu bar may get them (not tried); then the command ends the edit as usual (test: `shortcutUnderPopup`, which prints what it found).
- Tests: `typedNameIsKept`, `typedValueIsKept`, `ticksAreKept`, `unitChangeEndsOpenEdits`.

The mouse sends no commands when it moves. In moderator mode `WED_HierarchyPanel` dispatches `wed_MapATC` or `wed_MapSelection`, with `wed_ZoomSelection`, after a selection. An arrow key in the
properties does not.

### Command travel: OS menu → handler
Command ids are the `GUI_MenuItem_t::cmd` values. `gui_*` ids (`GUI/GUI_Menus.h`) start at 1000,
and `wed_*` ids start at `GUI_APP_MENUS` (2000).

On all platforms a pick or shortcut arrives as `GUI_Window::MenuPicked` and goes to that window's `DispatchHandleCommand`. Enable state, check
mark and label come from `GUI_Window::MenuQuery` on the same window (the start window has its own, and both ask `GUI_Application::MenuQuery`), when a menu opens and again before a command runs. About, Preferences
and Quit go to the app instead. See [gui-framework.md](gui-framework.md#qt-menus-xmenumodelh-xqtmenusqth).

Dispatch starts at the focused leaf of that window's commander chain and walks up: text field →
`GUI_TextTable` → `WED_DocumentWindow` → `WED_Application`
→ `GUI_Application`. If the root's defer level is above 0, `DispatchHandleCommand` queues the
command and returns. Otherwise, before the walk, it calls every registered
`GUI_Commander_Notifiable::PreCommandNotification`. In practice, document commands live in the big switch in
`WED_DocumentWindow::HandleCommand` / `CanHandleCommand`, which calls `WED_DoX(mDocument)` /
`WED_CanX(mDocument)` in `WED_GroupCommands.cpp` (and `WED_ConvertCommands.cpp`, importers,
exporters). Those functions take `IResolver*` and do their own `StartCommand`/`CommitCommand` or
`StartOperation`/`CommitOperation`. Commands that need no document (Help URLs, About, Prefs, Quit)
live in `WED_Application` / `GUI_Application`. Start-window commands (New/Open Package, Change
X-System) live in `WED_StartWindow`. That window is a **sibling** of each document window under
the app, not an ancestor. So New/Open/Change X-System are grey whenever a
document window has focus: nothing in the document chain returns 1 for them.

### Per-platform menu differences
- **App menu.** On Mac, Qt moves About and Preferences to the app menu. Quit there is Qt's own, and the one in WED's menu is hidden. `kAppMenu[]` in `WED_Menus.cpp` is unused. The rows for
  them at the end of File and Help are placed after all submenu anchors, so indices stay the same across platforms.
- **Shortcuts.** `gui_ControlFlag` maps to Cmd on Mac and Ctrl elsewhere. On Windows they go by key and so depend on the keyboard layout.
- **Label syntax.** `&` marks a mnemonic. A leading `;` means disabled (`IsDisabledString`).
- **Per-window bars.** Windows and Linux show the bar in every window. Modal and popup windows show none, but their shortcuts work.
  The `Ben says` comment in `WED_Menus.cpp` is about an earlier Qt version. WED never rebuilds menus after `WED_MakeMenus`. Dynamic text
  is done only through `ioName`.

### Selection → panes
Selection is the persistent `WED_Select`. Its mutators call `StateChanged(wed_Change_Selection)`.
Panes see nothing until `WED_UndoMgr::CommitCommand` broadcasts `msg_ArchiveChanged(change_mask)`
on the archive. What each does with it:
- `WED_PropertyPanel` looks at the columns and rows from a timer (`refill`), never inside the message. While a command is open, `msg_ArchiveChangedEphemerally` only redraws the values;
- `WED_HierarchyPanel` looks for new rows on `CreateDestroy | Topology` only, and marks what is selected each time.

The same broadcast reaches `WED_DocumentWindow`, which updates the title's dirty mark, and the map
and TCE (see [wed-map-and-tce.md](wed-map-and-tce.md)).

### The properties in three layers
1. `WED_PropertyEdit`: what a value is, how it reads and how it is written, as plain functions without Qt. Anything may use it; the hierarchy does.
2. `WED_PropertyModel` (a table of IDs and names, which reads values when Qt asks) and `WED_PropertyDelegate` (the editors). `MakeEditor`, `SetEditor` and `GetEditor` need no table, so the hierarchy uses them for signs, and the options of the map's tools can.
3. `WED_PropertyPanel`: the tabs, the table, the texture editor, and when the table is filled. Only the document window uses it.

### Reading and writing a property, without a UI (`WED_PropertyEdit.*`)
What `WED_PropertyModel` is built on, and later the map's tool options. The hierarchy writes names with it.
- `WED_WriteProperty` writes only where `can_edit` is set: not the world, not Locked or Hidden of a polygon's ring, not the name of a route on a runway.
- What has the value already is left alone. Each value is **read back** after the write, as setters round or refuse. If nothing differs from before, the command is
  aborted: an empty commit makes no step but marks the document as changed for good (`mSavedGone`).
- Numbers are compared exactly. So a length that is typed as it is shown is a step, if the runway isn't exactly that long.
- Sets: 0 is none and is left out first. So the value of a taxiway with one line on only some of its sides, {0, line}, can be written to others, and gives all their sides that line. One that reads {0, line} itself has the value already and stays as it is, the source too; {line} alone fills all sides.
  An exclusive property then refuses a set of more than one (a taxiway with different lines), and all refuse a negative value (a line of an unknown kind).
- No command may be open: both functions make their own.
- `WED_PropertyCell` is for the length of one call: `info.units` can point into the object, and the index changes with the properties.
- **The name of a runway can ask, tell, and end the command that is open** (`WED_Runway::PropEditCallback`), and an alert runs an event loop. So `WED_WriteProperty` keeps IDs and closes
  whatever command is open at the end, through the archive. If an earlier command was committed, the name has changed, so the last one is committed too, even if it is empty.
- **`WED_IsWriting`** is true from before the first change until the last command is closed, for the whole program. No view may end an edit, close an editor or reset a model then.
  A view that hears of a change meanwhile notes it and gives `WED_AfterWriting` a function, which runs once, when no command is open and before `WED_WriteProperty` returns. Not every write ends with a message:
  one that is given up sends only the redraw of `AbortCommand`. If an exception ends the write, the functions are dropped. The function must check that its view is still there: the document of another window can close in that loop.
- A write from inside that loop is refused (false), as a command in a command would cost both (decision 139). So ask `WED_IsWriting()` first and never take false for saved. `WED_DeleteProperty` does nothing then. After `WED_AfterWriting` writes work again.
  With `first` a function goes before those that wait already. `WED_EditView` uses that for a value that was refused, as a view that is filled again closes its editor (decision 151).

### Properties as a Qt model (`WED_PropertyModel.qt.*`)
A column for each selected object, a row for each property that one of them has. `WED_PropertyPanel` shows it.
- **There is no value merging across objects.** Different objects just give columns with empty cells. Aggregating
  values inside one object (a chain's lines or lights shown as the union over its nodes) is
  `WED_PropIntEnumSetUnion` in `WEDCore/WED_PropertyHelper.cpp` (see [wed-entities.md](wed-entities.md)).
- **It keeps IDs and names only.** `Fill` takes them from the document and resets the model if they differ; `WouldChange` says so without doing it. Both look at every property of every selected object, so
  call them once after a change and not in the middle of one.
- **Values are read when Qt asks,** so after a change of a value a redraw is enough, and only cells in view cost anything. Between a change and the next `Fill` an ID can be of something that is gone: its column is empty then.
- The columns have the order of the tree (`WED_GetSelectionInOrder`), and also things without a row there have one, as the nodes of a taxiway. The rows are those of `WED_PropertyNames`. Names count as they are: "Heading" of a runway and "heading" of an object are two rows.
- A cell without the property has no flags and no data. Yes/no has a check state and no text; Locked and Hidden are `PartiallyChecked` if only a parent has them. What can't be edited has
  neither `ItemIsEditable` nor `ItemIsUserCheckable`, but can still be the source for all others. The delegate draws it paler (`WED_PaleText`, as in the tree), from the palette of the table itself: that of the
  box round it changes later when the desktop goes from light to dark, and nothing would draw the table again then (`paleTextHasColorOfTable`).
- **`setData`** takes a string for texts and numbers, an int for choices, a `QVariantList` of ints for sets, and a check state with `CheckStateRole` for yes/no. `AllRole` writes to all columns; without a value (an invalid `QVariant`)
  it takes the one that is stored, with all its digits. A number has to be in the C locale and without group separators: a comma is refused, never dropped, so the editor has to make a point of it.
- It ends in `WED_WriteProperty`, so all that is said there about questions counts here too. It sends no `dataChanged` and touches nothing of the model after the write, as a view may have filled that again by then. The redraw comes with the document's message.
- `bigSelection` in `WEDQtTest` measures it against a plain `QStandardItemModel`.

### Table of properties (`WED_PropertyDelegate.qt.*`)
`WED_PropertyView`, a `QTableView` of that model, and `WED_PropertyDelegate` with its editors. `WED_PropertyPanel` shows it. Everything can be edited; for a file `MakeEditor` returns null, and the view asks for one.
- **`WED_EditView<View>` is what this table and the tree of the hierarchy share:** a view of Qt whose editors write into the document. It refuses `closeEditor` while `WED_IsWriting()`, saves and closes after that write what ended in the middle of it (`commitData`), scrolls to a cell before a key opens its editor,
  ignores a second mouse button, and makes the release itself that a question has swallowed. Put into it what both need.
- `MakeEditor`, `SetEditor` and `GetEditor` know no table, only a `WED_PropertyCell`. `SetEditor` notes the text that it has put in, and `GetEditor` is false as long as that is still there. So a field that was only looked at saves nothing: the
  value has more digits than the text, and a name can have bytes that aren't UTF-8. The same note tells `setEditorData` that the field has its text already, as Qt calls that again at each `dataChanged`.
- Numbers are typed and read with `WED_NumberLocale` in every language: a point, no separators. The validator makes a point of a comma, and drops spaces round the number. A whole number has the same validator, and what is after its point is cut off when it is saved: with a `QIntValidator` "12.5" would become 125. An empty field stays open at Return, and goes back to the old value when it loses the focus; both are Qt's.
- **`WED_EndCellEdit` ends an edit at once, for the table, the tree and any other view of Qt.** It sends the two signals of the view's delegate, as Qt does. False means that no editor is open or that `WED_IsWriting()`: then the text is still in the editor. `WED_GetCellEditor` finds the editor by the
  current cell, as Qt ends an edit when another cell becomes the current one. Call it before anything that fills a view again: a reset of the model closes the editor without saving.
- **Apply to all:** Ctrl or Alt with Return, Enter, Tab, Shift+Tab, with a click or Space on a check box, and with a choice from a list. With Tab only what was changed goes to all; an untouched value is copied by Return and Enter alone, else a walk with Ctrl+Tab would overwrite one property after the other (decision 156).
  **Alt+Tab is never "for all"** (`IsSystemTab`): it belongs to the desktop, but on X11 an open popup gets all keys, that one too. On the Mac no Tab is, as Cmd+Tab never comes to WED; Return with Cmd or Option is.
  In a field, a box, a list and a popup Alt+Tab ends the edit as a change of program does, and no other cell opens. A list closes without a choice then.
  "Changed" compares the texts: who types again what is there and presses Ctrl+Tab writes nothing, to nobody.
  Repeats of a held key do nothing, except for Tab without Ctrl or Alt. Ctrl and Alt together don't count, as that is AltGr on Windows. What is no value any more is never written, and is not the same as "untouched" (`IsUntouched`). The delegate notes it on the editor when the key comes (`FOR_ALL`), as Qt saves only from the event loop at Return. If the key doesn't end the edit (an empty number), the note goes, else a later click elsewhere would write to all. An untouched field gives the
  stored value with all its digits. From a Return, or a choice from a list, until Qt saves, `IS_ENDING` is set and further Returns and Tabs are dropped: they would change who gets the value. If something else is being written at that time, the end waits for it (`WED_AfterWriting`), so it isn't lost and the editor doesn't stay deaf.
- **Tab leaves the table** if no editor is open (`setTabKeyNavigation(false)`), as it leaves the hierarchy; the arrows go from cell to cell. In an open editor Tab saves and goes to the next cell: that comes from Qt's delegate, not from the view.
- **Up, Down, PageUp and PageDown in a field** go to the table, and its `currentChanged` saves and closes. Qt doesn't ask for a valid text there (`tryFixup`), so an incomplete number is dropped. At Tab and Return the field stays open with it.
  Not Up and Down on the Mac: there Qt moves the caret to the start or the end of the text (`MacKeyboardScheme` in `QWidgetLineControl`), as every text field does, and the edit goes on (decision 168).
- For a check box Qt's `editorEvent` writes into `AllColumns`, which stands in for the model, so that it stays one step.
- `Detach` of both models takes the document away at once, but resets only when nothing is being written: Qt still uses the editor.
- **The selected cell is only how the current one is shown,** in every style: nothing asks for the selection. With `NoSelection` the arrow keys would do nothing in the Mac's style (`SH_ItemView_MovementWithoutUpdatingSelection`). `currentChanged` selects what Qt makes current without that, as when Tab goes into the table. See decision 147.
- Every editor fills its cell (`updateEditorGeometry`). Qt's would only take the place of the text, which the style of Windows 11 moves 6 pixels to the right in a table (decision 162).
- A click opens the editor through `clicked`, not through an edit trigger, so a press that moves away opens nothing. The view also makes the clicked cell the current one there: at a check box Qt doesn't. Both clicks of a double click change a check box, as in the tree; Qt's would only take the first.
- A letter on a cell that can't be edited jumps to the next value in the column that begins with it, which is Qt's keyboard search.
- **Each cell that opens a list shows the style's arrow** (`HasList`: a choice, a road, a line and several choices that can be edited), drawn over the finished cell with `PE_IndicatorArrowDown`, in the color of the cell's text.
  It is as wide as that of a button with a menu (`PM_MenuButtonIndicator`), and only a picture: clicks go to the cell. `initStyleOption` cuts the value, or the picture of lines, before the arrow, and `sizeHint` makes room for it.
  Each style takes the arrow's color from another role of the palette, so all three are set. Test: `arrowsOfLists`.
- **Keys that open a list on a closed cell:** Return, Enter, Space, F4 and Alt+Down, as in a `QComboBox`, on all systems (`WED_PropertyView::keyPressEvent`; Qt's views only have Space and F2, and Return on the Mac). F2 and letters do too.
  Cells without a list keep Qt's keys. Return with Ctrl or Alt opens nothing, except on the Mac: "for all" is said when an edit ends. A key that is still held doesn't close the list again. Test: `keysOpenLists`.
- **Choices are a `QComboBox` (`ChoiceBox`).** A click or one of these keys opens its list at once, Tab only goes to the box. Qt's `activated` also comes for arrow keys on the closed box, so only one that follows an open list ends the edit (`mListed`). Qt has no signal for a list that is closed without a choice;
  the box takes that from the `Hide` of the list's window, which comes before `activated`, so it is looked at from the event loop. The end of the edit is queued too: at Return Qt picks at the `ShortcutOverride`, and the key press still comes, to the box or else to the table, where it would open the list again.
- The event of `edit(AnyKeyPressed)` can be a `QInputMethodEvent`, not only a key. A choice, a sign and a file begin with the finished letter, a text field already with the one that is being composed.
  Qt passes the letter on to the editor only if it was composed in it. One that comes finished at once, as from a list of emojis or a keyboard on the screen, would only open the editor, so `WED_PropertyView::edit` sends that one on, to a field and to a sign.
- **"commitData called with an editor that does not belong to this view" is harmless.** At Return, Qt's delegate queues the end of the edit. If something else ends it first, Qt finds no editor any more, warns, and writes nothing. For a user that takes a WED that was busy, with Return and a click waiting:
  the click saves the value, once and for whom Return meant it (`FOR_ALL`). The next cell can be edited as always (tried). In `applyToAll` an edit is dropped at that moment on purpose.
- **Outside a table** `MakeEditor`'s box is a plain one that stays: the options of tools ([wed-map-and-tce.md](wed-map-and-tce.md#tool-options-as-widgets-wed_tooloptionqt)). There the wheel changes it, as Qt does; in a cell the wheel is for the table. `SetChoices` fills its list again.
- `SetEditor` never leaves the placeholder empty: with the index -1 Qt would choose the first row, and show a value that the object hasn't.
- `WED_EndCellEdit` hides the list's window itself. `hidePopup` lets the entry blink first on the Mac (`SH_Menu_FlashTriggeredItem`), and the list would outlive its box.
- **On Wayland the keyboard can go to each open list and come back, both some time later.** KWin 6.8 does that. KWin 5.24 often leaves it with the window: Qt gives the keys to the open popup all the same, so the list works (tried with real keys and clicks). If the list is closed while the window is without it, Qt doesn't give the box its focus back, so `QAbstractItemView::closeEditor` gives none to the view, and the next widget gets it. `WED_EditView::closeEditor` sets it first.
  What comes late looks like a change of window, and ends the edit that is open by then. So a test waits until the compositor has answered (`PopupStays`), not until the list has the keyboard, and afterwards until the window has it (`HasFocus`). Qt does the same as we (`manuallyFixFocus` in `qabstractitemdelegate.cpp`), but only when its delegate closes an editor that loses the focus.
- **Alt+Down and F4 close an open list without a choice.** Qt would pick what is marked in it, and `keyboardModifiers()` then has the Alt, so it went to all columns. The box filters the list's `ShortcutOverride` before Qt does, where it also drops repeats of Return, F4 and Alt+Down: they have opened the list, and would pick at once or close it.
  **At the `ShortcutOverride` it only accepts these keys, and closes at the key press,** as `WED_PopupEditor` does. On X11 and Windows an open popup gets all keys (`grabForPopup` in `qapplication.cpp`, `setKeyboardGrabEnabled` of the plugins). The Mac's plugin can't do that, and a Wayland compositor may leave the keyboard with the window too, so there the press can go to the window. If the list were gone by then, the box would get it and open
  the list again; a plain `QComboBox` does just that. By Qt's source, that is: on X11 and in KWin the press goes to the list (tried with real keys), and nobody has seen a list open again on any system. It hides the list's window itself, not with `hidePopup` (see above). Alt+Tab is then sent on to the box, so the delegate ends the edit also if a key had changed the closed box before. Tests: `listEdits`, the rows "to the window" and "blinks" (`Blinking`, the Mac's style hint).
- **A list has at most 20 rows, a scroll bar, and is below or above its cell** (decision 250), except on the Mac, where it is a menu over the cell. On Linux that comes from `XQtStyle`, see [gui-framework.md](gui-framework.md#qt-start-up-xqtappqth).
  Such a list is only as wide as its box, so the box gives its view a minimum width for the longest name; the library's box of packs does the same. Tests: `longListsFit`, `shortListsShowAll`.
- The list is there at once, as `XQt_Init` turns off `UI_AnimateCombo` for all boxes: see [gui-framework.md](gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).
- If the window loses the keyboard while a list is open, list and box close and nothing is saved.
- After a click the view passes a press on to the box in place of `showPopup`: only then does Qt know that the release or the second click of a double click isn't a choice.
- **A double click leaves list and popup open** (decision 161), through `WED_SecondClick`, which `ChoiceBox` and `WED_PopupEditor` have. The library's box closes, as every box of Qt. An open popup gets all of the mouse, and the second press comes to its window as a plain `MouseButtonPress`, on
  every system: beside the list, where Qt closes it, or on a list that covers the cell (on the Mac, or if there is room neither below nor above), where Qt picks what is there at a release that comes late. The helper drops that press and its release. It compares `QMouseEvent::timestamp()`, when the user pressed, with that of the click that opened
  the popup: when WED handles the press says nothing, as it can take half a second to draw the list. After F2 or Space the first press is a click of its own, and so is one that is farther away than Qt's distance for a double click. Some mice have only the time 0; then its own clock counts.
  A test must send such presses to the popup, with times (`PropertyTable::DoubleClick`); `QTest::mouseDClick` sends all to the window behind it. Test: `popupStaysAtDoubleClick`.
- A taxiway whose sides have several lines, or a line on only some ({0, line}), has none chosen (index -1), and the box shows them as its placeholder. So each line can be picked for all sides.
- **Pictures of lines:** the model has them as `DecorationRole` and then no `DisplayRole`; the text is still the tool tip, what `EditRole` gives, and the `AccessibleTextRole` for a screen reader. `WED_LinePicture` draws the 19 x 19 pictures of the old table on a grey plate (decision 152) and is null for "None" and for a line without a picture, which is then shown as text.
  `KeepColors` gives the icon a second picture for marked rows, as Qt would tint it.
  In the style of Windows 10 the frame of the current cell has its left side in the picture (`QWindowsVistaStyle::subElementRect`), a dotted line through it. So both delegates draw the picture again after the cell (`WED_PictureOverFrame`, decision 322). The tests have that style on all systems (`FrameInPicture`).
- **Pictures of taxi signs** (`WED_SignPicture`, decision 165) come the same way: front, a gap, back, as high as the text. It is null for a code that the parser refuses and for an empty sign, and the text is shown then. A sign that is wider than its column is cut off at the edge, as Qt neither shrinks a decoration nor
  puts "..." behind it; the tool tip has the code. A picture for a table has to be whole logical pixels wide: a view gives it only such room and would scale it once more.
- **`WED_PopupEditor` is an editor that needs more room than a cell:** a clear widget over the cell, so the stored value shows through, which owns a `Qt::Popup` frame with the content. It knows no table.
  - The frame is a child of the editor, so Qt's delegate takes the popup's focus for that of the editor and doesn't end the edit. But Qt hides only the editor when it is done with it, not its windows, so `hideEvent` closes the popup.
  - Return, Enter, Tab and Escape close the popup and are then sent to the editor in the cell. So the delegate's `eventFilter` handles them as for a field: who gets the value, held keys, the next cell. Without a delegate they end the edit through `on_end`, and so do a click outside, Alt+Down and F4 in both cases.
  - `on_end` comes from the event loop. **It can't tell what ended the edit, so it never means "for all":** `keyboardModifiers()` would have the Alt of Alt+Tab, or the Ctrl of a click.
  - The popup keeps a press on its own cell and closes at the release. If it closed at the press, the table would get the release, take it for a click, and open it again.
  - On Wayland a program doesn't know where its window is. `_q_waylandPopupAnchorRect` and its likes tell the compositor where the cell is, and it puts the popup below or above. These are properties of Qt's Wayland plugin that aren't documented: look at `createPositioner` in `qwaylandxdgshell.cpp` at each new Qt. Without them the popup covers the cell at the lower edge of the screen, nothing worse.
  - A repeat of a held Return, Space, F4, Alt+Down or Ctrl+Tab is dropped in the popup, before that closes. The delegate would drop it too, but then the next cell would have an editor without its popup.
  - What can't get as small as the room below or above the cell covers it, and stays on the screen.
  - What has begun the edit goes on to the content, if it is a letter: `WED_PropertyView::edit` passes it on for signs only. Alt+Down closes only a list (`QAbstractItemView`), as it is an arrow on a sign.
  - **A content with fields of its own:** only the frame and the content are filtered. So let the content itself have the focus and the keys, as `WED_SignWidget` does. A `QLineEdit` lets Return and Escape through by itself. Tab goes round inside the popup as soon as two widgets in it take the focus, so it never ends the edit.
    And a held key that has opened the popup comes to the inner field before the filter sees it, so that field has to drop repeats itself.
- **Several choices** are a `QListWidget` with check boxes in it. `TickList` may be lower than Qt's own minimum of about four rows, else two choices have an empty half below them (test: `fewChoicesLeaveNoRoom`). The view opens it always, also at Tab. What was ticked is compared with what `SetEditor` has put in (`FIRST`), so a tick and back is no change. `GetEditor` keeps values of the object that the list doesn't have.
  "For all" writes the whole set: the other objects lose what this one hasn't (decision 160). Some sets can't be empty, and `WED_PropIntEnumBitfield` refuses that without a word, as before: Equipment Type of a ramp, Traffic Type and Operations of a runway use, and Type of an airport boundary, which is compiled out (`HAS_BDY_TYPES`).
- **Taxi signs** are a `WED_SignWidget` (`src/WEDWindows/WED_SignWidget.qt.*`, decision 166) on a `sign_edit`. It knows neither table nor popup: `SetCode`, `GetCode`, `IsChanged`. A code that the parser refuses is edited as text.
  - **`GetCode` gives the code to the letter as it was set, as long as the sign says the same,** as `from_code` and `to_code` alone can write it differently. `IsChanged` compares with what `to_code` made of the first one, so a letter and Backspace is no change.
  - Only the widget itself takes the focus. Its parts don't: the two fields (`Side`, a frame of the style with the sign, selection and caret in it), four `QRadioButton`s with the color for what is typed, and the palette, a `QListWidget` in icon mode. Flat `QToolButton`s won't do for the colors: the one under the mouse looked as if it were the chosen one. The palette has 18 columns because its
    glyphs, in the order of `parser_glyph_t` and by color, then fill nine rows with no gap (`signPalette` fails if a new glyph changes that).
  - `PressKey` says what a key does, on the sign or, for `ShortcutOverride`, on a copy: so exactly the keys that it uses are kept from menus and shortcuts. Alt with R, L, Y or B is only the color, and Alt with an arrow key is an arrow. Ctrl and Alt together (AltGr), or Option on the Mac, type what the key has there. Ctrl types nothing, and there is no copy and paste, as in the old editor. Home, End, Ctrl+A and Shift with a click do what they do in a text field.
  - For a screen reader the widget's description is the code, new at each change, and the palette's items have names with their color (`AccessibleTextRole`).
- **Files:** `on_file(at, all)` comes from the event loop, so a dialog can run there, and not if the cell is gone by then. Never by Tab or by a repeated key.

### Properties panel (`WED_PropertyPanel`)
The choice of the map mode, and below it the table of properties, or in the mode "Texture" the texture editor. A dock panel `properties` at the right. It follows `WED_HierarchyPanel` in what it owns and how it goes.
- **It fills the table from the event loop, never in a message.** `msg_ArchiveChanged` starts a timer of 0 ms, and `Refill` first ends an open edit, which is a command: inside the message that would be one in another. The value goes to the object that it was typed for, since the model still has that one. The current cell then comes back by ID and name, or by the name alone if the object isn't selected any more, and the table doesn't scroll.
- While something is being written `Refill` does nothing, and `WED_AfterWriting` starts the timer again. There is no note of what was missed: `WouldChange` compares, so one time too often costs little, and after an exception the next message does it.
- A panel that can't be seen isn't filled. Its `showEvent` starts the timer. That counts behind another tab too, as `SettlePanels` hides the widget there. Its `hideEvent` does too, and then `Refill` only ends an open edit: a text field loses the focus, and Qt
  saves it, but the ticks of an open popup would wait unseen in the hidden cell.
- **Whoever does something else calls `EndEdit` first** (`WED_DocumentWindow::EndEdits`), which also ends a drag in the texture editor. **Undo and Redo with false:** they can change the selection, `Refill` would then save the typed value after them, and Redo would be gone.
- `msg_ArchiveChangedEphemerally` comes for each change in a command, so it only redraws. It also comes once when a command is given up or committed empty, and then the timer starts. Its parameter doesn't tell the two apart, as `StateChanged()` sends `wed_Change_Any` too; `WED_Archive::IsCommandOpen` does. `Refill` does nothing while a command is open: a selection in a drag can be for a moment only, and a typed value can't be saved in another command. After `msg_ArchiveChanged` the horizontal header is redrawn too: it has the names, and `viewport()->update()` doesn't reach it.
- **The mode belongs to the map.** A tab sends its command, and is shown before that, so that a `ShowMode` from the map in the command has the last word. If nobody takes the command, the old tab comes back. The wheel over the tabs takes no focus, so the panel ends an open edit itself. `MakeModes` and `SetShownMode` are the only functions that know that the control is a `QTabBar`.
- **Table and texture editor are pages of a `QStackedLayout`,** so the hidden one draws nothing and Tab doesn't go there. The canvas must be in the panel before `AddPanel`, but hidden is enough: Qt chooses the kind of window by all widgets in it (`q_evaluateRhiConfigRecursive`). If the first OpenGL widget came later, Qt would make the window of a floating panel anew. `StackAll`, which only covers the canvas, drew a frame at each change that nobody saw. `setCurrentWidget` takes the focus along, and so ends an open edit; the page that shows is also what the panel gives the focus to (`XQt_SetPanelFocus`).
- The texture editor's least width is that of its tools and options (`minimumSizeHint`, so it follows the font), and the panel can't be narrower in any mode.
- The Menu key is for the current cell. Qt sends its event to the table itself, with a place that is off by the headers, so `WED_PropertyView::contextMenuEvent` asks for the reason (`menuKeyInTheTable`).
- The menu on a cell notes ID and name of the object, as the table can be filled again while it is open. "Copy to All Selected Objects" can't be chosen for what can't be edited, nor for a taxiway with several lines or a line that WED has no name for (-1): `WED_WriteProperty` would refuse those without a word. "Remove" is there for metadata keys, for the airport that was clicked.
- A file: the IDs, for all of them too, are noted before the dialog opens.

### Hierarchy as a Qt model (`WED_HierarchyModel.qt.*`)
The model of the tree in `WED_HierarchyPanel`, which has replaced the old hierarchy pane.
- **A snapshot of IDs**, made by `Fill`, because WED changes its tree first and sends `msg_ArchiveChanged` after the command. `Fill` compares it with the
  last one and resets the model only if they differ, so the view loses open folders and selection only then. Names, icons and flags are asked from the
  document each time. In between, an ID can be of something that is gone; its row is then empty.
- The world is the invisible root: `GetID` of an invalid index is the world's, but `Find` and `HasRow` don't know it. A locked or hidden world still counts for what is in it.
- **Search:** in the name, and in the resource path as `^path$`, so `^Red Line$` finds exactly that. With Qt's rule for upper and lower case, and only for what has a row, so no points inside polygons and lines. A folder that is listed only for what is in it has no `ItemIsSelectable` (`hit`, `CanSelect`): Delete would else take what the search hides (decision 131).
  Qt's ranges can go over such rows all the same, so `hasSelection()` and `range.height()` count them; ask `GetIDs`. It is paler, by `ForegroundRole`. `Fill` doesn't look at names, so a hit that is
  renamed stays until the next `Fill`.
- A thing's name is its property "Name", which for a taxi route on a runway comes from the runway and can't be edited.
- **A taxi sign** has its picture as `DecorationRole` (`WED_SignPicture`), two pixels less high than the text: Qt adds two to a row with a picture, and with uniform heights the first row counts for all. `DisplayRole` is still the code, for `keyboardSearch` and a screen reader; `NameDelegate` leaves it out when it draws. An unreadable or empty code has no picture, and its text shows.
- `setData` does nothing if the text is unchanged. Otherwise a name that isn't UTF-8 would be damaged by opening and closing the editor.
- It has no `removeRows`, on purpose, in case someone goes back to Qt's `startDrag`: after a drop that asks the model to remove the dragged rows (`QAbstractItemViewPrivate::clearOrRemove`), which WED has moved already.
- The lock and the eye are drawn (`StateIcon`), in the color of the view's text. Strength is applied to the finished picture: with `QPainter::setOpacity`, overlaps
  show, and `CompositionMode_Clear` clears only partly. The `QIcon` has a second picture for selected rows, stronger and in the color of the name there: `HighlightedText`, but `Text` with the styles of
  Windows, which give all rows of a tree the same names (by Qt's source).
- After `Detach` none of its functions (`on_rename`, `can_drop`, `on_drop`) is called any more. They are not cleared, as one of them can be the reason for the `Detach` and still be running.

### Hierarchy panel (`WED_HierarchyPanel`)
A `QTreeView` over that model, in a dock panel above the properties. `FromPrefs` and `ToPrefs` read and write the closed folders, as `PropertyPane0/Closed` (the name is from the old pane). `Close` adds to them, for the groups of a Gateway import; it works inside the command that makes them, and after it.
- **The document's selection is the truth.** The tree's own is a copy, by `MarkSelected`; `mMarking` keeps that from coming back as a gesture. `Select` goes the other way: one step "Change Selection" per
  click, key or drawn selection, and none if nothing changes. That is at the release of the left button or the key: Qt selects at the press and again while the mouse draws or the key repeats, which would be many steps (`Waits`, `mHeld`, `mKeyHeld`). `CommitOperation` sends `msg_ArchiveChanged` before it returns, so `ReceiveMessage` runs inside `Select`; `mSelected` is set before, else the tree would scroll.
  Presses of keys that follow each other are one step: after a selection by a key `Select` calls [`WED_Archive::JoinWalk`](wed-object-model.md#undo-machinery). Not for the mouse, nor for the row that Tab goes to after a rename, and not when nothing was selected anew, as that would mark an older step.
- **Large selections:** `MarkSelected` calls `QItemSelectionModel::reset()` before it selects. Without it Qt needs 5 to 14 s for every second one of 50 000 rows, with it 15 ms. `reset` sends no signal, so it repaints itself. Read a selection
  by its ranges (`WED_HierarchyModel::GetIDs`), never with `selectedRows()`: that took 2 s in 2000 folders.
- **What is selected but can't be marked** (it has no row, like a node of a taxiway, or is a folder that a search lists only for a hit) is dropped by a plain click, else Delete would remove something that the tree doesn't show. With Ctrl, or by a click on an icon, it stays.
  Qt sends no signal for a click on a row that is marked already, so the view reports the end of each left click itself (`on_select`). A click on a folder's triangle isn't one: Qt never calls `selectionCommand` for it.
- **Until the release the tree marks something else than the document has selected**, and the release may never come (a dialog, a drag). So `HierarchyView::Settle` does all that the release would do, early: before a shortcut, before any key if
  the button is up, and when the tree loses the focus or is hidden. Call it before anything that works on the document's selection, as a drag. A key that repeats doesn't settle: it belongs to the press that began it. A test that only sends a press must send the release too, or the document doesn't know. `mHeld` is what the last mouse event said. `QGuiApplication::mouseButtons()` alone won't do,
  as it is wrong after some popups and drags. Another button pressed meanwhile is ignored, and other keys leave the gesture as it began.
  Not at the viewport's `Leave`, which might cover the menu bar of the Mac. Not tried: by Qt's source (`QWidgetWindow::handleEnterLeaveEvent`) a `Leave` of the window may come while the button is down, and a selection that is drawn past the edge would then be two steps.
- **Drag and drop** is Qt's `InternalMove`: it finds the row, draws the line, scrolls at the edges, and refuses what comes from another view, so also from another document. The dragged data is empty: what moves is the
  document's selection, by `WED_DoMoveSelectionTo` (one step "Reorder"). So `HierarchyView::startDrag` first makes the selection what the tree marks (`SelectOnlyMarked`, as Delete does): `Settle` alone won't do, as a shortcut with Ctrl during the press has settled already and kept what has no row.
  - **Out of its airport** nothing goes below the last row, nor at the lower edge of a row that is in no airport (an airport can be in a group), only at the upper edge of one or into a folder (`DropTarget`, decision 130). Else a slip takes scenery out of its airport, and an upload misses it.
  - `DropTarget` turns the row into a position in the document: with a search they differ. Qt says "behind the folder" for the lower edge of an open folder's row, but draws the line above its first child, so that is where it goes.
    `dropIndicatorPosition()` is right only while Qt asks the model (`can_drop`, `on_drop`).
  - A drop on the place where the things are already makes no step. A drop into a closed folder opens that, and `Reveal` scrolls to what was moved.
  - If the release after a press on a row never comes, Qt's view stays in `DraggingState`. A press on a folder's triangle doesn't end that, and the next move would drag from the old place. So `Begin` sets `NoState`.
  - Qt asks `can_drop` at each move of the mouse, and `WED_CanMoveSelectionTo` takes about 100 ms for 10000 taxiways of 20 points. So `CanDrop` keeps the answer per folder, for as long as `WED_Archive::CacheKey` stays the same.
  - Where a drop is refused, Qt leaves its line at the last place that was allowed; `dragMoveEvent` hides it. Qt's `startDrag` also forgets that place at its end, which only it can do, so ours hides the line.
  - Qt drags with any button (`QAbstractItemView::mouseMoveEvent`), so a right click that slips would be a drag and no menu. `mouseMoveEvent` passes on only moves with the left one.
  - A closed folder opens when a drag waits over it. That is our own timer (`mOpenTimer`), as Qt's `autoExpandDelay` asks `QCursor::pos()`, which stands still during a drag on Wayland (tried). It stops when the drag ends; else the next press would open that folder.
  - `Begin` puts back Qt's `DraggingState` and `DragSelectingState`: after a lost release the next click on a triangle would do nothing.
  - A press on a row and a move is a drag now, so rows can be selected by drawing only from the empty area.
  - `startDrag` is our own for the picture under the mouse only: the name, the picture of a taxi sign, or how many. Nothing in it may live on the stack with the view as its parent while `exec` runs, as the document can close then.
- **Names** are edited with Qt's own triggers and delegate: double-click, F2 (Return on the Mac), Tab goes on with the next row. `edit` first scrolls to the row, which opens its folders: Qt would open an editor without height in a closed folder, and one types a name unseen. A click on the lock or the eye makes that cell the current one, so `currentChanged` goes back to the name's; else F2 would edit nothing.
  - **Taxi signs** have the editors of the table: `NameDelegate` uses `MakeEditor`, `SetEditor` and `GetEditor` of `WED_PropertyDelegate` for them, and Qt's own for all other names. `HierarchyView::edit` opens the popup however the edit begins, also at Tab from the row before (decision 290). There is no "for all" here: with Ctrl or Alt the keys do the same as without.
    A sign's name is of the kind `prop_TaxiSign`, so `Rename` takes the kind from the property; `WED_WriteProperty` skips another one without a word. While the popup is open it has the focus, and `editor->hasFocus()` is false: ask `window()->focusWidget()` (`Update`).
    The double click opens the popup at its second press, so the tree never gets that release. Its `focusOutEvent` settles.
  - What is typed becomes a step "Change Name" as soon as the editor loses the focus, also when the user switches to another window. That is Qt's doing. **What moves no focus has to call `EndEdit`**: commands (first in `WED_DocumentWindow::HandleCommand`)
    and closing (`msg_DocWillClose`). The buttons of the panels do it too (`PanelButton`), else a question comes while Qt hides the tree. Undo and Redo drop the text, as saving it would empty the redo list.
  - Save is enabled in a document without changes if a name is typed (`HasTypedName`).
  - **`Rename` can show an alert, and its event loop runs inside `QAbstractItemView::commitData`,** which uses the editor afterwards. A `Fill` or `closeEditor` in there deletes the editor, and WED crashes (tried). So while `WED_IsWriting()`, `EndEdit` does nothing,
    messages are only noted in `mMissed`, and `closeEditor` is overridden to do nothing (in `WED_EditView`): Qt calls it too, as its delegate only queues what Return does. With a click or Ctrl+S right after Return, that call runs in the loop of the alert (tried, crash).
    Whoever began the write closes the editor after it. If the write is of something else, `WED_EditView` does. A new function that fills the tree or closes the editor must do the same. The search field doesn't: nobody can type there while the box is open.
  - The tree redraws on `msg_ArchiveChangedEphemerally`, but does no more: it comes for each change in a command, and at the end of one that is given up. Else a refused name that was drawn behind the question stays.
  - The write can also be one of another view. So `ReceiveMessage` itself asks `WED_AfterWriting` to do what is in `mMissed`, not `Rename`.
  - **New rows close the editor.** So if a name is typed when a message tells of them, `ReceiveMessage` only notes it in `mMissed`, and `SaveAndCatchUp` saves the name from the event loop and then fills the tree: saving is a command, which can't begin in a message.
    If another command has begun meanwhile, its end does it, also if it is given up. If the thing is gone, there is nothing to save, and the tree is filled at once.
  - `Fill` closes the editor without saving. Qt then gives the focus to any other widget, so `Update` gives it back to the tree, but only if the editor still had it.
- A click elsewhere can end an edit that shows an alert. Qt delivers the press only after that, and the release never comes. So `WED_EditView::mousePressEvent` asks `XQt_IsReleaseLost`, and ends the gesture at once; see [gui-framework.md](gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).
- **Lock and eye** (`Toggle`) come from `QTreeView::clicked`. Ctrl and Alt count as at the release, noted in `mouseReleaseEvent` (`ClickModifiers`): the click can end an edit that shows a question first, and `QGuiApplication::keyboardModifiers()` is then that of the question's last event. Qt sends no second one for a double click and would open or close the folder instead, so `mouseDoubleClickEvent` calls `mousePressEvent` on an icon.
- **Delete and Backspace** (`DeleteMarked`) go through `gui_Clear` on the window, which works on the document's selection. So before that the document is told once more without what isn't marked, even if Ctrl had kept that (`SelectOnlyMarked`). If nothing is marked, nothing happens. With a modifier or as a repeat the keys do nothing: a `QLineEdit` ignores what it doesn't know, as Alt+Delete, and the event then goes on from the editor to the tree.
- **The context menu** shows the view's own actions with `QMenu::popup`, so no event loop waits in it, and `XWin::IsBusy()` is false meanwhile. It is `XWinQtImpl::popup`, so that it closes with the window, and deletes itself. Qt places it for the menu key. Not while the left button is down: Qt sends the event although the press is ignored.
  A test must move the mouse to the place first and send the right button's release to the open menu. Else Qt has no widget for the menu event, or the release reaches the tree later and clears the selection.
- **What was current is gone:** `Update` takes what comes after it, else what is before it, else the same for its parent, as Qt does after `rowsRemoved`. It isn't selected.
- **`Fill` resets the model**, so `Update` puts back closed folders (`mClosed`, by ID, also of folders that are gone, as undo brings them back; only those that are there go into the file), the current row and the first row in view.
- **Search:** all folders are open meanwhile, and `mClosed`, which else follows the view's `expanded` and `collapsed`, stays as it is, so what is opened or closed among the results is forgotten. When it ends, the folders above what is selected open for good; without a selection the tree goes back to where it was (`mBefore`), if that row still exists. `Update(true)` goes on even if the rows are the same as before (everything was found), as the folders aren't.
- Before you open or close many folders, call `scheduleDelayedItemsLayout`. Without a pending layout Qt lays out the tree again for each one: 100 ms instead of 20 for 2000 folders.
- 50 000 objects take 20 to 110 ms per action; half of the longest is drawing many separate selected rows. `bigHierarchy` in `WEDQtTest` judges that by the time that a plain Qt list takes at the same moment, so a hot laptop doesn't matter (decision 94).
  With accessibility on (`QAccessible::isActive`), `QTreeView::selectionChanged` also makes a list of all selected indexes, only to take the first: about 27 ms more at each change of such a selection. On Windows any program that asks for our windows (`WM_GETOBJECT`) turns it on, not only a screen reader. The tests that measure time switch it off (decision 163).
- `Reveal` scrolls only if no selected row is in view, and never opens a folder. `QTreeView::scrollTo` and `setCurrentIndex` with auto scroll do open them, so ask `CanScrollTo` first. It works for a covered tree too.
- **Who deletes what:** the window deletes `WED_HierarchyPanel` in its destructor. The document's managers are gone then, but the archive still lives (see [Destruction order](#destruction-order-panes-outlive-the-documents-managers)). The Qt widgets (`box`, with view and model) belong to the dock panel and live a little longer, so `~WED_HierarchyPanel` calls `Detach` on the
  model. It then has no rows and asks nobody. If Qt has deleted the widgets first, `box` is null (`QPointer`).
- If the user has put it behind another tab, the tree is hidden: `raise()` its panel before you give it the focus.
- `Select` can end with the window gone (moderator mode runs commands), so look at `XWinQtImpl::owner` before you touch a member after that. The view lives longer than the panel; its `on_select` checks a `QPointer`.

### Cell editors (sign editor, line and road selectors)
`GUI_TextTable::CreateEdit` (in the **GUI** layer) directly constructs `WED_Sign_Editor`
(`gui_Cell_TaxiText`), `WED_Road_Selector` (`gui_Cell_RoadType`), and, under `#if WED`,
`WED_Line_Selector` (`gui_Cell_LineEnumSet`). All are `GUI_EditorInsert` subclasses. This is a
layering inversion: `GUI/` depends on `WEDWindows/`, so the GUI text table can't be linked without
them. Only the WED target builds `GUI_TextTable.cpp`. Each editor is parented to a full-window
`GUI_MouseCatcher`, so clicking outside ends the edit. When `SetData` returns false, the code falls
back to a plain `GUI_TextField`. That happens when `WED_Sign_Parser` rejects the sign code, or when
the current value is missing from the line dictionary. So a malformed sign string is edited as raw
text. Results come back through `GetData` → `AcceptEdit`. Enum and enum-set cells without a custom
editor use `PopupMenuDynamic`.

**Signs without a UI are in `WED_SignModel.h`:** `sign_data` (code to glyphs and back, widths, hit tests) and `sign_edit` (an edit: side, selection, colour, and where a separator may go). The map, `WED_DoMowGrass` and the old editor use them; new code should too, and not `WED_Sign_Editor.h`.
- `from_code` followed by `to_code` can write a sign differently: `{@R,no-entry}` becomes `{no-entry,@R}`, and separators at an end, in pairs or at a change of colour go without an error. So only write a code back if the user has changed something.
- `from_code` leaves the sign as it was if it returns false. `sign_edit::Insert` doesn't look if the colour is legal for the glyph (`parser_is_color_legal`), and it lets two separators stand side by side.

### Library browser (`WEDLibrary/`)
`WED_LibraryPanel` is a `QTreeView` with a search field and a box with the libraries, in a dock panel. Its model (`LibraryModel` in
`WED_LibraryPanel.qt.cpp`) is a `QStandardItemModel` over `WED_LibraryMgr` virtual paths:
- Each item has its path with the root in front, "Local/..." or "Library/...". The search looks at that whole path, so "lib" finds everything
  below "Library".
- Without a search, a folder is only listed when it is opened, also by `Find`: `WED_LibraryMgr::GetResourceChildren` walks everything below its folder
  at each call. With a search, everything that matches is listed at once. So a folder that wasn't listed since the model was last filled has a
  triangle even if it is empty, and `*` opens only one more level of such folders per press: `QTreeView::expandRecursively` never calls `fetchMore`.
- `data()` asks the library for tips and icons. So nothing may paint the tree once the library manager is gone: `~WED_LibraryPanel` empties the
  model, and no event loop runs between the two.
- The model is filled again for each search, library and `msg_LibraryChanged`. `Rebuild` keeps folders, selection and scroll position, and
  `mMarking` keeps the map and the preview out of it. `mSelected` stays when a search hides the item, so it is marked again later.
- After `msg_LibraryChanged` the preview gets the selected item once more (`ShowSelected`), with its new type and number of variants. `WED_LibraryPreview::SetResource`
  keeps the variant and the sizes if the path is the same. The map isn't told, as that would switch its tool. Files that were loaded stay as they were: see
  [wed-core-services.md](wed-core-services.md#wed_resourcemgr-never-gets-its-invalidation-messages).
- "VAR" and the mark for regions are grey pictures that `data()` fills with the color of the list's text, so they can be read in light and dark.
- Its keys are Qt's. What it doesn't use goes nowhere, so Delete there never reaches the scenery. Only the shortcuts of the menus do, so give no menu
  item a shortcut without Ctrl or Alt.
- `QAbstractItemModelTester` can't watch a model that lists more while it is looked at: open all folders before you attach it.
- `MarkSelected` sets the current row through the selection model. After the view's own `setCurrentIndex`, also with an invalid index, `QAbstractItemView::focusInEvent` no longer makes the first row the current one until the next reset,
  and with nothing selected nobody saw that the list had the focus. Test: `libraryTakesArrows`.

Library selection is **not** document state and is **not** undoable.
`Select` pushes the resource to `WED_LibraryPreviewWidget::SetResource` and to
`WED_MapPane::SetResource`, which arms the matching create tool **and switches the map toolbar to it**.
**The preview has two classes.** `WED_LibraryPreview` draws and keeps angles, sizes and zoom. It knows no Qt and no window, and owns nothing in OpenGL.
`WED_LibraryPreviewWidget` is the panel: the picture (an `XWinQtCanvas`), the variant button on it, the text below it, and "Select an item in the library" over it while nothing is selected. Both have `Qt::WA_LayoutUsesWidgetRect`: the Mac's style keeps room round a button, hidden or not, and the picture showed at the edges of the text.
- **Who deletes what:** the window owns both widgets, the library's and this one, and deletes them with its panels, which can be after the document's managers are gone. `~WED_LibraryPanel` calls `Detach`, which deletes the
  `WED_LibraryPreview` (it holds the resource and texture managers) and drops `on_pick`. After that the widget draws only a background. A click or a new
  selection can close the document, so each handler looks at `mPreview` again.
- The picture isn't hidden without an item, a label in it covers it. It could be hidden, as long as it is in the panel before `AddPanel`. It is drawn only when something changes in the preview, so not hiding it costs nothing.
- A drag changes nothing in the document. So commands may run in the middle of one, and `XWin::IsBusy()` is false.
- `GetItemAt` gives the picture of a folder that was clicked, on release, if the mouse moved less than Qt's distance for a drag. `on_pick` then marks its row.
- Least sizes: 50 for the picture's height, 100 x 100 for the panel. 50 is at most half of 100, or the text can lie on the picture.
- `mRes` can be empty or name a file that can't be loaded, so look at what the `Get...` functions of `WED_ResourceMgr` return. `GetRoad` also returns true for a
  file with only a valid header, so check `vroad_types` for being empty. The top rows "Library" and "Local" have the type `res_None` but a name; they say that there is no preview, as
  a folder without pictures does. Any other name with `res_None` is an item that a change of the library took away, and the text says so.
- The text is put together when the item or the view changes, so a switch between feet and metres shows only after the next selection or drag.
- Clicking a `.pol` calls `WED_ResourceMgr::SetPolUV`, which sets the sub-texture UV box the polygon tool will use. That is shared resource-manager state, not undoable.

`WED_Colors` (the `wed_Table_*`, `wed_TextField_*`, `wed_Tabs_Text` tokens the panes use) is in
`WEDMap/`, not here.

## Recipe: add a new menu command

Checked against the diffs of recent additions (`cfd8a193a` Import Scenery, `abce06a6b` 12.1.2 export
target). This recipe has not been build-tested.

1. **Id.** Add `wed_MyCmd` to the enum in `WEDWindows/WED_Menus.h`. Put it next to its menu's
   group, and **not** inside the Export-target or AddMetaData ranges, whose order is load-bearing.
   Shifting later values is harmless because ids are never persisted.
2. **Menu row.** Add `{ "&My Command...", key, flags, 0, wed_MyCmd }` to the right table in
   `WED_Menus.cpp`. `key` is 0 or a capital letter or `GUI_KEY_*`, and `flags` is a combination of
   `gui_ControlFlag|gui_ShiftFlag|gui_OptionAltFlag`. Grep the tables for the same key and flags to
   avoid a collision (both `'B'`+Ctrl and `'B'`+Ctrl+Shift are already taken).
3. **Fix anchors.** If the new row sits **above** any `CreateMenu(..., parent, N)` anchor in the
   same parent table, increase `N` (and any flag formula). For a new submenu, add a row with
   `cmd = 0` as its anchor, then a `CreateMenu` call. Put platform-conditional rows below all anchors.
4. **Handler.** Choose the owner:
   - document-level: add `case wed_MyCmd:` to **both** `WED_DocumentWindow::HandleCommand` and `CanHandleCommand`;
   - map/view state: add it to `WED_MapPane::Map_HandleCommand` / `Map_CanHandleCommand` (reached through the window's `default:`);
   - no document needed: add it to `WED_Application` (and to `WED_StartWindow` if it acts on the package list).
   Put the logic in `WED_CanMyCmd(IResolver*)` / `WED_DoMyCmd(IResolver*)` (usually in
   `WED_GroupCommands.cpp/.h`).
5. **Can function.** Return 1 to enable, and set `ioCheck` for a checkmark. Keep it O(selection),
   make it null-safe on an empty document, and set `ioName` on every path if you change the label.
6. **Do function.** Wrap every mutation in `StartCommand("My Command")` … `CommitCommand()` (or
   `AbortCommand`), or use `StartOperation` on the selection. Run modal dialogs and alerts
   **outside** the open command. Re-check preconditions. See [wed-object-model.md](wed-object-model.md).
7. **MCP name.** Add `C(wed_MyCmd)` to `WEDMCP/WED_MCPCommandNames.cpp` at the same position and under the same
   `#if` guards. DEV builds assert at startup if the table has a gap. See [wed-mcp.md](wed-mcp.md).
8. **New files.** List them explicitly in `cmake/WED.cmake`. Historic commits also touch the Xcode,
   MSVC, and Code::Blocks project files.
9. **Test.** Test on each OS if you can. Shortcuts depend on the system and the keyboard layout.

## Connections to Other Systems

- [wed-mcp.md](wed-mcp.md): the MCP server runs menu commands by name through the same focus chain (`FocusChain(1)` on the document window, then `gApplication->DispatchHandleCommand`).
- [gui-framework.md](gui-framework.md): dock panels, strip and `GUI_QtFocus`, `GUI_Commander` (focus chain, defer), `GUI_Application`/`GUI_Window` menu plumbing, `GUI_TextTable`, `GUI_Broadcaster` lifetime semantics.
- [wed-core-services.md](wed-core-services.md): `WED_Document` lifetime (`TryClose`, prefs messages), `msg_*` ids, `WED_PackageMgr`, `WED_LibraryMgr`, `WED_ResourceMgr`.
- [wed-object-model.md](wed-object-model.md): `WED_UndoMgr` and command nesting, `WED_Select` as persistent state, change-mask bits.
- [wed-entities.md](wed-entities.md): `IPropertyObject` / `PropertyInfo_t`, `WED_PropertyHelper` (including the `SetUnion` aggregates), and the entity property names the panes bind to (`Locked`/`Hidden`/`Name`, `.`-prefixed hidden props, airport metadata).
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md): `WED_LibraryPreview` decodes `.lin` base textures with `LoadBitmapFromAnyFile` and reads the raw `ImageInfo` bytes for line luminance, so it must assume BGR(A) with row 0 at the bottom. Its `.pol`/`.lin` previews go through `WED_TexMgr::LookupTexture`.
- [wed-map-and-tce.md](wed-map-and-tce.md): `WED_MapPane` (tab filter modes, `Map_*` commands, create tools armed from the library pane), `WED_TextureEditor`, `WED_HandleToolBase::PreCommandNotification`, `WED_Colors`.
- [wed-import-export.md](wed-import-export.md): the File-menu import and export commands, `WED_MetaDataKeys` ordering, `gExportTarget`.
- [wed-validation.md](wed-validation.md): `wed_Validate` → `WED_ValidateApt`.

## Open Questions (all answered 2026-09-25)

- ~~`TryClose` `AsyncDestroy()` + `delete this`~~ — answered 2026-09-25: leftover from `e166f33d7`
  (the async path never runs); cleanup on [the punch list](../bug-punch-list.md).
- ~~Preview window commands~~ — answered 2026-09-25: `WED_MapPreviewWindow` should route commands to
  its document window; on [the punch list](../bug-punch-list.md).
- ~~`wed_UpgradeArt` / `wed_EdgePavement`~~ — answered 2026-09-25: both are **planned features**, not
  dead code. Leave the menu items in place.
- ~~`pack_Default` / `pack_Library` mismatch~~ — answered 2026-09-25: a bug, since fixed: both come from the box in the panel.

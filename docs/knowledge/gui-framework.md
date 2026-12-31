# GUI Framework (GUI / UI / OGLE)

> Source: `src/GUI/`, `src/UI/` (XWin platform layer), `src/OGLE/` (text-edit engine)

WED's widget toolkit: a pane tree drawn with immediate-mode OpenGL on top of a thin
window layer (`XWin` / `XWinGL`), which is Qt 6 on all three systems (files `*.qt.cpp`, `*.qt.h`). Qt headers stay out of `XWin.h`,
`XWinGL.h` and every `GUI_*.h`. Up to December 2026 that layer was Cocoa, Win32 and FLTK. Only WED links the `GUI_*` classes. Everything else that shows up in `cmake/*.cmake`
takes a small slice (see [Who Uses What](#who-uses-what)).

## Things That Will Bite You

### Three trees, only one owns anything

- **Pane tree** (`GUI_Pane::mParent/mChildren`). This one owns. `~GUI_Pane` detaches from the
  parent and deletes every child. It first sets each child's `mParent = NULL`, so a child's
  destructor can't `Refresh()` or walk up any more. Content/geometry/provider "behavior"
  objects plugged into panes (`GUI_TableGeometry`, `GUI_TextTableProvider`,
  `GUI_ScrollerPaneContent`, …) are **never** deleted by the pane.
- **Commander tree** (`GUI_Commander::mCmdParent/mCmdChildren`). This is keyboard and command
  focus, and it is a **separate tree from the pane tree**. The predecessor doc called it
  "routing along the pane chain", which is wrong. It owns nothing. `~GUI_Commander` just
  NULLs its children's `mCmdParent`, so they become orphan roots.
- **Window list** (`static set<GUI_Window*> sWindows` in `GUI_Window.cpp`, plus a separate `sWindows` of `XWinQtImpl` in
  `XWin.qt.cpp`).

A `GUI_Window` is the root of its pane tree. Its commander parent is normally
`gApplication`, so the **app is the commander root for every window**. The exception is
`WED_MapPreviewWindow`, which passes `nullptr` and is its own root: commands and defers inside
it never reach the app.

### Mouse capture and the single-gesture rule

- `GUI_Window::ClickDown` stores whichever pane's `MouseDown` returned non-zero in
  `mMouseFocusPane[button]`. Drag, up, and timer-driven drags then go **only to that raw
  pointer**, wherever the mouse is. If that pane is deleted mid-gesture, the next drag or up
  dereferences freed memory. Nothing clears it except `ClickUp`.
- `ClickUp` with no focus pane silently eats the up-click. This is on purpose: not every `MouseDown` returns non-zero.
- Only one button gesture at a time is enforced **below** GUI, in `XWinQtImpl`, over all windows. A second button pressed
  during a gesture is dropped. GUI relies on this: `ClickDown` calls `GetRootForCommander()->BeginDefer()`, and
  `BeginDefer` has `DebugAssert(mDeferLevel < 1)`. The root is the app, shared by all
  windows. If you bypass the XWin rule, you trip the assert.
- **Every `ClickDown` gets exactly one `ClickUp`**, and only after `ClickDown` or `ClickDrag` has returned, also if the
  release never arrives (popup, drag, another program, a window that is hidden or blocked). `XWinQtImpl::Finish` is the only place
  that calls it. For any popup of Qt, also one that opens by itself, `XWinQtAppFilter` ends the gesture after its `Show`, as Qt gives the release to the popup. It does so from the event loop, as commands that waited for the end run then. The native backends each had a fragile "fake up" of their own; don't add one.
- `ClickUp` calls `SetTimerInterval(0.0)`, which kills the window's single `XWin` timer on
  every mouse-up. Don't use `XWin::SetTimerInterval` for your own purposes in a `GUI_Window`.
  Use a `GUI_Timer`.

### Commands and keys are deferred while any mouse button is down

Between `ClickDown` and `ClickUp`, the app-root commander has `mDeferLevel > 0`:
- `DispatchHandleCommand` queues the command and **returns 0** ("not handled"). The same goes
  for `DispatchKeyPress`, for every commander in the chain whose `ShouldDeferKeypress()` is
  true (the default). `WED_MapPreviewPane` and `WED_MapPreviewWindow` override it to false, so
  its keys (the arrows, `.` and `,`) work while you mouse-look.
- `EndDefer` replays the queue through `DispatchHandleCommand`/`DispatchKeyPress` on the root.
  The **focus at replay time** decides the target, not the focus when the key was pressed.
  `GUI_Window::ClickUp` calls the pane's `MouseUp` **before** `EndDefer`, so a replayed command
  runs after the tool has already committed its gesture.
- Why: a keyboard shortcut (e.g. delete, undo) fired in the middle of a map drag would run a
  second undoable operation inside the drag's operation. `GUI_Commander_Notifiable`
  (`RegisterNotifiable`) is only a backstop: `DispatchHandleCommand` checks the defer level
  *before* calling the notifiables, so `WED_HandleToolBase::PreCommandNotification` sees only
  commands that bypass the defer. See [wed-map-and-tce.md](wed-map-and-tce.md).
- **All this counts only for clicks in the OpenGL area.** A press in a Qt panel never becomes a `ClickDown`, so nothing defers there, and
  `XWin::IsBusy()` is false too: a menu shortcut or an MCP job can run between press and release. So a panel must not keep an operation open while a
  button is down.
- A key handled by a non-deferring commander that nobody consumes is still queued at the end
  of `DispatchKeyPress`. Non-deferring handlers can therefore see the same key twice.

### Handlers can re-enter the event loop, and timers fire inside them

Each of these calls runs a **nested event loop** before it returns:
- `IsDragClick` (`XWin::TrackDragClick`).
- `PopupMenu` / `PopupMenuDynamic` (`XWin::TrackPopupModel`).
- `XWin::StartDrag` (`QDrag::exec`). Only the tests call it now; the panels have Qt's own drags.
- Alerts and file pickers (`RunDialog` in `PlatformUtils.qt.cpp`). On the Mac those are AppKit's own loop.

`GUI_Timer`s fire in all of them, so **a timer callback can run inside your `MouseDown` while it waits in `IsDragClick`**.
"Async" destruction means "later on the main thread", not "after the current handler returns". The `GUI_Destroyable` reaper
does wait while `XWin::IsBusy()`; a timer of your own that deletes an `XWin` or a pane must do the same.

The comment at the top of `XWin.qt.h` has the rules for code that runs such a loop (`XWinQtKeep`, `XWinQtBusy`, `XWinQtLoop`,
`LoseGrab`). Read it before you add one.

### Closing a window

`XWin::Closed()` is called when the user closes a window, and Qt's own close is always refused. If `Closed()` returns true, the
window is **only hidden**: nothing deletes the C++ object. So a `GUI_Destroyable` window must call `AsyncDestroy()` itself, or it
stays in memory, still listening.

The convention in WED: override `Closed()`, destroy yourself (`AsyncDestroy()`), and **return false**.
`WED_DocumentWindow::Closed` calls `TryClose()` and returns false.

- A close that comes while `XWin::IsBusy()` (a gesture, a popup, a drag, a dialog) waits for the end of that, and so does a quit.
  While `Closed()` runs, for example with a save question open, further requests do nothing.
- Qt on Windows drops an `SC_CLOSE` during a gesture or popup. `XWinQtImpl::nativeEvent` catches it, so that it isn't lost. A menu that nobody waits in (`XWinQtImpl::popup`, the hierarchy's) makes nothing busy: then the window closes at once. While a list of a combo box is open Qt's default stays: that `SC_CLOSE` does nothing, and the next one after the list is closed works (decision 218).

### `GUI_Destroyable` batch hazard

`GUI_DestroyableTask::TimerFired` swaps the dead list into a local set and deletes each entry.
`~GUI_Destroyable` erases itself from the *global* list only, not from that local copy. If
deleting A also deletes B (e.g. B is a child pane of A), and **both** were `AsyncDestroy`ed
in the same batch, B is deleted twice. Only `AsyncDestroy` the owner. Objects that get
`AsyncDestroy`ed from inside another's destructor land in the next batch. That's the "doc kills
import dialog" case in the comment, and it's handled.

### Broadcaster/Listener

- `BroadcastMessage` iterates a **copy** of the listener set and re-checks membership. A
  listener may remove or delete itself or other listeners during a broadcast (`b11a2db92`).
  But deleting the **broadcaster** from inside a `ReceiveMessage` is still use-after-free.
  The membership check reads `this->mListeners`.
- Listener order is `set<GUI_Listener*>` order, which is heap-address order. It's effectively
  random. Never rely on one listener being notified before another.
- Message IDs are bare `intptr_t`. GUI's own messages are in `GUI_Messages.h`, and apps start at
  `GUI_APP_MESSAGES` (2000).

### Focus side effects

- `~GUI_Commander` calls `LoseFocus(1)`. That sets the parent's `mCmdFocus = NULL`
  **whether or not this commander was the one focused**, and keeps walking up while parents
  refuse focus. Destroying an unfocused child can therefore steal focus from its focused
  sibling.
- The `GUI_Window` constructor calls `FocusChain(1)`. Its own comment says "BEN SEZ: this is
  probably a bad idea". Any window you create, even hidden, becomes the app's key and command
  target until another window's `Activate` re-chains focus. Nothing tells a window that it isn't active
  any more, so focus stays with the last active one.
- `FocusChain` moves focus **without** calling `AcceptLoseFocus` on the old holder.
  `GUI_TextField` starts its caret-blink timer in `AcceptTakeFocus` and stops it in
  `AcceptLoseFocus`, so it can keep blinking after focus has left. `AcceptTakeFocus` is also a *query* that
  `LoseFocus` calls on each parent in turn. Side effects in it run more often than you'd think.

### Table editing lifetime (`GUI_Table` / `GUI_TextTable`)

- When a text edit begins, `GUI_TextTable::CreateEdit` creates a `GUI_TextField` as a child of
  the table and calls `mParent->TrapFocus()`. That adds the table to the **window root's
  `mTrap` set** (raw pointers). On every later mouse-down, the root first calls
  `TrapNotify` on trapped panes, **before** normal dispatch. `GUI_Table::TrapNotify` commits the
  edit (`KillEditing(true)` → `AcceptEdit` → an undoable model change) if the click is outside
  the table. So clicking elsewhere commits the edit before the clicked widget sees the click.
  Something that changes how the text in an open edit is read, as the length unit does, must call `WED_DocumentWindow::EndAllEdits` **before** the change, or
  "45" typed as meters is saved as 45 feet. `GUI_TextTable::EndAllEdits` is for these tables, and isn't called from there any more as WED has none.
  A click in a Qt panel doesn't come through here; there `GUI_TextTable::EndOpenEdits` does it, see [Qt panels](#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).
  Nothing removes a pane from `mTrap` except its own `TrapNotify` returning 0. Deleting a table
  while it is trapped leaves a dangling pointer for the next click.
- `GUI_TABLE_CONTENT_RESIZED` / `GUI_TABLE_SHAPE_RESIZED` received by `GUI_Table` call
  `KillEditing(false)`, which **discards** the in-progress edit. `ScrollH`/`ScrollV`, which
  `GUI_Table::SetBounds` also calls on every resize, call `KillEditing(true)`, which **commits**
  it. `TerminateEdit` NULLs `mTextField`/`mEditor` *before* calling `AcceptEdit`, because the
  edit's own model change can broadcast `CONTENT_RESIZED` and re-enter `KillEditing`. Keep that
  ordering if you touch it.
- `GUI_TABLE_CONTENT_RESIZED` must be sent only **after** the geometry already reports the new
  row count (`GUI_Messages.h`).
- `GUI_Table::SetBounds` → `ScrollV` → `mGeometry->GetCellTop(GetRowCount()-1)`. Call
  `SetGeometry` before the first `SetBounds`, and a geometry must return 0 from
  `GetCellTop(-1)` for empty tables.
- Row 0 is the **bottom** row, because Y is up. Providers whose first row is at the top
  flip the index.
- Double-click detection in `GUI_TextTable::CellMouseDown` uses **function-static** last-click
  state shared by every text table: the last cell. `IsDoubleClickNow()` decides (next item).

### Double-clicks come from Qt; `GetTimeNow` is a monotonic wall clock

`GUI_Pane::GetTimeNow` returns seconds from `std::chrono::steady_clock`, whose origin is arbitrary (often boot time), so
only differences mean anything. Store it in a `double`: a `float` can't resolve 0.1 s after two
weeks of uptime. It drives the 3D preview's camera motion.

**Don't time clicks with it.** Qt says which press makes a double-click, by the times of the events and the settings of the system.
`GUI_Pane::IsDoubleClickNow(io_press)` passes that on (`XWin::IsDoubleClick`). It is true only inside the `ClickDown` for that press, and only in
the window that got it.
- Qt also counts a first press that the caller never got, such as one that only closed a popup. `io_press` is the number of the last press
  that the caller got, so **call it at every press, before other conditions**. `XWinQtImpl::Press` sorts out those that no pane got.
- Text tables also want both clicks in the same cell: the distance that Qt allows can cross a border.
- Of three quick clicks only the second is a double-click. A press that moved further than Qt's distance can't begin one.
- The clicks of the MCP server don't pass through Qt, so `GUI_Window::SynthMouse` has a rule of its own, with `GUI_DoubleClickTime()`.
- `QTest::mouseClick` twice is never a double-click, as it moves Qt's clock on. Use `mouseDClick`, or give both a short delay.

### Layout traps

- **Sticky edges are fractions, not flags.** In `GUI_Pane::ParentResized`, each edge moves
  by `sticky·Δ(own side) + (1−sticky)·Δ(opposite side)`. 1 means "follow my side", 0 means
  "follow the opposite side", and 0.5 means "follow the center". WED uses 0.5 for centered
  buttons and half-height panes. The in-code comment "We no-op on NO bits" is **false**: sticky
  `(0,*,0,*)` swaps which parent edges the left and right follow, and the pane collapses on
  resize. Results are truncated to `int` on every resize, so fractional stickies can drift by a
  pixel over many resizes.
- `GUI_Packer` is one-shot. `PackPane` carves from `mPackArea` using the child's current size
  along the packing axis, and sets no stickies. Set sticky flags yourself. Any
  `GUI_Packer::SetBounds` resets `mPackArea` to the full bounds, so packing after a resize
  starts over.
- Hit-testing is inclusive on all four edges, so abutting siblings overlap by one pixel. Mouse,
  wheel, cursor, and tooltip dispatch walk children **last-to-first**: the last child added is
  on top, matching draw order. `FindByPoint`, used for drag-enter/over/drop, walks
  **first-to-last**. For overlapping siblings, drops go to the bottom one.

### OpenGL state is barely managed

- `GUI_GraphState` is **not** a state cache. Every call hits GL. `GUI_Window::GLDraw` sets
  the viewport and ortho projection (origin bottom-left, window pixels), clears, calls
  `mState.Reset()` **once per frame**, enables `GL_SCISSOR_TEST`, and draws the tree. A pane
  that changes blend, depth, matrices, viewport, or line width and doesn't restore them leaks
  that state into every pane drawn after it. `InternalDraw` re-sets `glScissor` for each pane
  but never re-enables the scissor test.
- `GUI_GraphState::Init` enables `GL_CULL_FACE` with `glFrontFace(GL_CW)`, and `Reset()`
  doesn't touch culling. In y-up GUI coordinates, **quads must wind clockwise or they vanish**.
  Several WED preview paths wrap their drawing in `glDisable/glEnable(GL_CULL_FACE)`.
- **`GLDraw` calls `mState.Init()` in every frame**, as Qt changes GL state in between. It binds texture 0 first:
  `Init` sets a texture filter, which would otherwise change whichever texture was bound last.
- **Don't assume that the window is framebuffer 0.** It is a framebuffer object, whose id may change. Save
  `GL_DRAW_FRAMEBUFFER_BINDING` before binding your own and go back to that; read from `GL_COLOR_ATTACHMENT0`, not
  `GL_BACK`, when it isn't 0.
  It can also be one pixel smaller than `GUI_ToDevice` says (450 at 1.13), so limit what you read.
- The scissor box also clips what is drawn or blitted into your own framebuffer, still in the window's coordinates.
- **For smooth edges give the widget samples, not a framebuffer of your own:** `setSamples` in the `QSurfaceFormat` of that `QOpenGLWidget`, before it
  is shown. Qt then draws into a multisampled framebuffer and copies it. A system that can't gets a plain one, by Qt's source. The library preview has 4.
- Fixed-function, compatibility-profile GL throughout (`glBegin`, `GL_LIGHTING`, `GL_FOG`,
  `glActiveTexture` for 4 units).
- One context per window. All share their textures and buffers with one context that `XQt_Init` makes and that belongs to no window
  (`XWinGL`'s `inShare` is ignored). The font atlas textures and the `GUI_GetTextureResource` cache (a global name→texture map,
  never freed) depend on this sharing. Framebuffer objects are not shared.
- Font drawing (`GUI_FontDrawScaled`) calls `GUI_MeasureRange` first. That forces every glyph
  into the atlas so `sync_tex` can upload once **before** `glBegin(GL_QUADS)`. You can't upload
  a texture between `glBegin` and `glEnd`. New text-drawing code must follow the same
  measure → sync → draw order. `draw_char` returns the *unscaled* advance, so scaled text
  (`GUI_FontDrawScaled` with a box taller or shorter than the line height) spaces glyphs
  incorrectly.

### The `&*str.end()` pattern is UB and crashes MSVC debug builds

Many GUI text APIs take `(const char* begin, const char* end)`. The old idiom
`&*s.begin(), &*s.end()` dereferences an end iterator. `1a90750cd` replaced it with
`s.data(), s.data()+s.size()`. A follow-up added a `std::string::const_iterator` overload of
`GUI_FitForward` (`8164f0c44`), which also stepped **bytes rather than UTF-8 code points**.
`9a74e4be3` removed that overload again. Use `data()`/`data()+size()` and keep all text
measurement UTF-8-aware (`UTF8_next`, `UTF8_decode` from `GUI_Unicode.h`).

### Platform input differences

- Mac: **Command is `gui_ControlFlag`**, and `GUI_Pane::GetModifiersNow` reports Control **or** Command as that. Control-click
  arrives as button 1 (right). In Qt's terms Command is `ControlModifier` and Control is `MetaModifier`.
- `GetModifiersNow` is the live state, not that of the event being handled (contrary to the `GUI_Pane.h` comment).
- Keys that `XQt_MapKey` doesn't know come through with virtual key 0. Key-ups are never sent: most of WED ignores the up flag, so they would act twice.
- On the Mac a drag that **another program** takes returns `gui_Drag_None`. Never make the drag *source* act on the result. In WED's
  own drags the drop target does the move itself (`WED_HierarchyPanel`).

### Layer violation

`GUI_TextTable.cpp` includes `WED_Sign_Editor.h`, `WED_Road_Selector.h`, `WED_Line_Selector.h`,
`WED_UIDefs.h`, and `WED_ToolUtils.h`. So `src/GUI` can't be built without WED. Popup cell editors (`gui_Cell_TaxiText`,
`gui_Cell_RoadType`, `gui_Cell_LineEnumSet`) are WED classes hosted in a full-window
`GUI_MouseCatcher` pane, and a click outside the editor broadcasts `GUI_MOUSE_OUTSIDE_BOUNDS`.

## Architecture

### Layers

```
WED_* windows/panes
  GUI_Window  : XWinGL, GUI_Pane, GUI_Commander   (src/GUI)
    XWinGL    : XWin                              (src/UI, *.qt.cpp)
      XWin    : owns an XWinQtImpl, a QMainWindow whose central widget is the content (XWinGL: a QOpenGLWidget)
  WED_StartWindow : XWin, GUI_Commander         (its content is a tree of Qt widgets, see SetWidget)
GUI_Application : GUI_Commander   — owns the run loop, menus, gApplication singleton
```

- `XWin` turns Qt events into virtual callbacks: `ClickDown/Up/Drag/Move`, `MouseWheel`,
  `KeyPressed`, `Timer`, `Closed`, `Activate`, `Resized`. Mouse coordinates arrive
  client-relative with y down.
- `GUI_Window` flips them to GL coordinates (`Client2OGL_Y`: origin bottom-left) and hands them
  to the pane tree (`InternalMouseDown` etc., which are `GUI_Pane` privates that only
  `GUI_Window` can call).
- Keys go the other way. They never touch the pane tree: `KeyPressed` → `DispatchKeyPress` on
  the window's commander chain, starting at the deepest focused commander.
- Commands work the same way: menu pick → `DispatchHandleCommand` → focused commander →
  parents → app (`gui_Quit` etc. in `GUI_Menus.h`; apps start at `GUI_APP_MENUS`).
- `GUI_Window` also answers the parent-delegated pane services: `Refresh` → `ForceRefresh`
  (always asynchronous), `PopupMenu*`, `IsDragClick`, `GetMouseLocNow`,
  `IsKeyPressedNow`.

### Refresh and drawing

`Refresh()` walks up to the window and calls `XWin::ForceRefresh`. You can never draw
synchronously, except with `UpdateNow`, which has rules of its own: see
[Qt OpenGL windows](#qt-opengl-windows-xwinglqtcpp) and [Qt dialogs](#qt-dialogs-utilsplatformutilsqtcpp).

### Modality is "modeless code flow"

The `xwin_style_modal` constructor returns immediately. The window is `Qt::ApplicationModal`: Qt blocks the input of the others, but
no loop runs, so the code after the constructor goes on at once. WED has no such window any more, only the test programs do.
WED's import and export dialogs are `QDialog`s and work the same way: application-modal, but shown with `show()`, and written as callbacks, not as linear
"wait for answer" code. See [Dialogs about one document](#dialogs-about-one-document-wed_docdialog-wed_download).

### Text

- `GUI_Fonts`: FreeType rasterizes `sans.ttf` (a GUI resource) at 72 dpi into one growable
  1024-wide alpha atlas per font id (`font_UI_Basic`, `font_UI_Small`), with a gamma tweak
  (`FONT_GAMMA`), and per pixel scale (see [HiDPI](#hidpi-and-scaling)).
- `GUI_SetFontSizes` rebuilds both fonts and deletes their textures, so a GL context must be
  current. WED calls it from the FontSize pref (clamped 10–18) in `WED_Document` /
  `WED_Application`.
- `GUI_TextField` is a pane plus a commander plus a `GUI_Timer` (caret). It wraps **OGLE**
  (`src/OGLE/ogle.cpp`), a C text-editing engine that works through callbacks. OGLE's header
  comment keeps a numbered list of known bugs (repagination on cut/paste, scroll-reveal
  off-by-one, …). `4ce9ddaa6` fixed part of it. Expect multi-line fields to misbehave.
- All strings are UTF-8, and the key path is UTF-32 (`GUI_Unicode`).

### Tables as a framework

- `GUI_Table` (the scrollable grid pane) gets its brains from two plug-ins:
  - `GUI_TableGeometry` for rows, columns, and extents, in a zero-origin y-up space.
  - `GUI_TableContent` for draw and mouse per cell, with cell bounds passed in window
    coordinates.
- `GUI_TextTable` is a `GUI_TableContent`, **not** a pane. It is also a commander and a
  broadcaster, and it asks a `GUI_TextTableProvider` for `GUI_CellContent` structs. Cell types
  in `GUI_CellContentType` include WED-specific ones (`gui_Cell_TaxiText`,
  `gui_Cell_RoadType`, `gui_Cell_LineEnumSet`).
- **Nothing in WED uses all this any more,** only tests do. The options of the map's tools are widgets ([wed-map-and-tce.md](wed-map-and-tce.md#widgets-round-the-map-wed_mapframe)), and the properties are a `QTableView`, see
  [wed-ui-panes.md](wed-ui-panes.md#table-of-properties-wed_propertydelegateqt). The broadcast messages (`GUI_TABLE_*`,
  `GUI_SCROLL_CONTENT_SIZE_CHANGED`) are how content, table and scroller stay in
  sync. The table is not a "two-column" widget, whatever the old doc said.

### Resources, prefs, timers

- **Resources** (`GUI_Resources`): Mac reads them from the bundle via `CFBundle`, Windows from
  `GUI_RES` resources in `WED.rc`, and Linux from `_binary_<name>_<ext>` symbols linked in by
  `objcopy` (`embed_resource` in `cmake/WED.cmake`) and looked up with `dlopen(0)`/`dlsym`.
  `GUI_GetTextureResource` caches GL textures by name forever. `GUI_GetImageResource`
  decodes a fresh `ImageInfo` on every call, and the caller owns it.
- **Prefs** (`GUI_Prefs`): a global section→key→value map. It's read from and written to
  `<app>.prefs` in `GUI_GetPrefsDir()`. On Linux the file is `.<app>.prefs` in the home
  directory.
- **Timers** (`GUI_Timer`): repeating timers, a `QTimer` each. See
  [Qt timers, clipboard and drags](#qt-timers-clipboard-and-drags-gui_timerqtcpp-gui_clipboardqtcpp-xwinqtcpp).
- **Memory** (`GUI_MemoryHog`): a `new_handler` hook. WED's undo manager releases memory
  through it.

### Qt start-up (`XQtApp.qt.h`)

- **Qt changes the current GL context behind your back.** After a `QOpenGLWidget` has shown a frame (`frameSwapped`),
  another context than the shared one is current, and after the last such widget is deleted, none is (seen on Linux and
  Windows). WED uses GL outside of drawing, so call `XQt_MakeSharedCurrent()` after the deletion; after a frame it is
  only a precaution, as the prototype also worked without. Never remember what is current; ask Qt.
- **`XQt_Quit` must not use `QCoreApplication::quit()`**: that sends `QEvent::Quit`, which is how the Dock asks the app to
  quit. Nor may it call `exit()` before the main loop runs: Qt forgets it at `exec()`, but until then ends every
  nested event loop at once.
- The Mac asks to quit with `QEvent::Quit`, Windows and X11 logout with `commitDataRequest`. Both go to `try_quit`. While
  that runs, for example with a "save changes?" dialog open, further requests are refused and do not ask again.
- `XQt_Shutdown` deletes the context before the `QApplication`. Windows must be gone by then, and `WED_AppMain` still
  uses GL after the main loop, so call it last.
- **On Windows `UIAutomationCore.dll` must be delay-loaded** (`xpt_use_qt` in `cmake/Qt.cmake`). DLLs shut down in reverse load
  order. Imported by the static Qt it loads before OLEAUT32, and at exit it still frees an array there, with a lock that is
  already deleted. Windows then ends the process at once, still with the right exit code, and the C library, which is a
  DLL too, never writes what is left in `stdout` and other open files. Our own destructors have run by then. It happens
  only after a program such as Explorer has used UI Automation on a window, for example in a drag.
- **On Linux the colours come over D-Bus**: KDE's from `kdeglobals`, GNOME's light or dark from the portal, also while WED runs. Cinnamon, Pantheon,
  Unity, MATE, XFCE and LXDE count as GNOME; elsewhere, such as on Sway, all stays light. This concerns only what Qt draws, so menus and dialogs. The style stays Fusion: `XQt_Init` sets it, whatever
  `-style` or `QT_STYLE_OVERRIDE` say. The static Qt also has the plain Windows style.
  - Qt chooses KDE's theme only with `XDG_CURRENT_DESKTOP=KDE` and `KDE_SESSION_VERSION`. Without a session bus WED starts with the same colours,
    prints a warning and doesn't follow changes.
  - Qt's theme is `xdgdesktopportal`, which `XQt_Init` sets with `QT_QPA_PLATFORMTHEME`, unless the user has set that, over `ssh -X`, or if the portal doesn't answer within 2 seconds
    (`PortalAnswers`; Qt itself would wait for 25). It wraps Qt's theme for the desktop, and adds
    the portal's file dialogs and its light, dark and contrast, already at start-up.
  - `QGnomeTheme` keeps its first palette when light and dark change (Qt 6.12). `TakeColorsOfStyle` takes Fusion's on each change. It looks at the palette and not at the
    name of the desktop, as there are several ways to Qt's KDE theme, whose colours must stay.
    **`QStyleHints::setColorScheme` can't be used to make Qt drop the old one:** the portal's theme doesn't pass that on to the theme inside it.
  - KDE's settings contain no colours if nobody ever chose a scheme. Qt then has fixed light ones, even if the name of the scheme is dark.
    `TakeColorsOfStyle` recognises them and takes Fusion's.
  - The style is `XQtStyle`, a `QProxyStyle` round Fusion, set for the whole application in `XQt_Init`. On a dark base it draws the frame of check boxes and
    radio buttons in a grey between base and text, or in the colour of the text if disabled, also in lists, tables and menus. Fusion's own is a shade of the window's colour, which nobody sees there,
    and no palette role changes only that. In light mode, with the focus and with high contrast all is Fusion's. The proxy has no `name()`; its `baseStyle()` has.
  - On a dark base `XQtStyle` also draws the frame of a `QLineEdit` without the focus itself: 3 parts base, 2 parts text (`PE_FrameLineEdit`). An editable combo box gets the same.
    With the focus, in light mode and with high contrast it is Fusion's. A `QSpinBox` (`CC_SpinBox`) has the same frame, drawn over Fusion's, as that is part of one cached picture.
    So has `QPlainTextEdit`, with square corners. (WED has no `QTextEdit`.) Its frame is a `PE_Frame`, as that of tables, trees, lists and scroll areas, which stay Fusion's: only the class of the widget tells them apart.
    Fusion has no highlight for a `PE_Frame` with the focus, so a text area keeps this frame while one types in it.
  - A combo box narrower than its text ends it in "…" (`CE_ComboBoxLabel`); Fusion only cuts it off. An editable one scrolls its text, as any field.
  - The ">>" of a `QToolBar` is a dark picture of Qt's in light and dark, so `XQtStyle` draws it in `ButtonText` (`CE_ToolButtonLabel`). The one of a menu bar without room is still dark. The styles of Windows 11 and the Mac have pictures of their own, not looked at in the dark. Test: `moreOptionsInTheDark`.
  - `XQtStyle` also answers 0 to `SH_ComboBox_Popup`, for all combo boxes (decision 250). With Fusion's 1 a list has all its rows and is as high as `availableGeometry`. On Wayland that is the whole screen, as no program is told about
    the desktop's panels, and KWin moves such a list up until it ends above the panel: the first rows are off the screen. With 0 `maxVisibleItems` counts (10, if the box says nothing else), as in the styles of Windows. The Mac's style answers 1, and there Qt knows about the Dock.
    A list with more rows than the screen has room for has arrows at its ends there, and no scroll bar. Qt scrolls to the current row before they appear and take their room, so they can cover the chosen row as the list opens, or after Page Down (6.12). That is Qt's, and we leave it.
    A `QProxyStyle` without a base, as in the tests, is round plain Fusion and has the old list.
  - D-Bus is a static library, so the programs need no more from the system. Two Qt features are switched off in `conanfile.py`; it says why.
- **The shared context may have no framebuffer.** On Linux (EGL, Wayland and X11) its offscreen surface has none, so drawing,
  clearing and reading pixels fail with GL error 1286 unless a framebuffer object is bound. Windows does not show this.
  Uploading textures and buffers is fine.
- `XQtGlew.qt.cpp` is separate because Qt's GL headers undo part of `glew.h` when both are in one file. It includes
  Conan's `<GL/glew.h>` (2.2), not the older `src/Utils/glew.h`: we link Conan's GLEW.

### Qt OpenGL windows (`XWinGL.qt.cpp`)

- `GLDraw` runs only from Qt's `paintGL`. `ForceRefresh` and `Update` just ask for a frame, and `SwapBuffer` does nothing.
- **Qt also paints inside a resize**, in its layout code and before the `XWin` knows its new size. That frame is only
  cleared, and a real one follows (`XWinQtCanvas::resizeEvent`, so for each OpenGL widget; test: `noDrawingInLayoutCode`). An `XWinGL` also only clears those before the window is ready.
- A window has no context of its own until it is shown. `SetGLContext` uses the shared one until then, so constructors can
  load textures.
- Qt drops the current context at the very end of `~QWidget`, after `destroyed` was sent. So `XWinQtLast`, the first base
  class of `XWinQtImpl`, makes the shared one current again.
- **An event loop inside `GLDraw` leaves another context current**, as other windows are drawn or deleted in it. `~XWinQtBusy`
  goes back to the window being drawn, so every such loop needs an `XWinQtBusy`. Don't call `XQt_MakeSharedCurrent` after it while
  `XWinQtBusy::drawing` is set; `RunDialog` shows how.
- `UpdateNow` draws nothing while Qt takes the window for hidden, also on Wayland while the compositor is slow. The frame
  comes later.
- **Derive each new OpenGL widget from `XWinQtCanvas`** (`XWinQtCanvas.qt.h`) and write its `Draw`; `XWinGL`'s content and the library preview do. It has what each such
  widget needs beside our other windows:
  - it tells `XWinQtBusy` which widget is drawing. An alert can come up in there, for a missing texture, and its loop leaves another context current;
  - it sets alpha to 1 after `Draw`, or a Wayland compositor shows what is behind the window;
  - after each frame it makes the shared context current;
  - it draws again after a change of scale, and twice after each show (see below);
  - `DrawNothing` fills it with the background of a window, for a `Draw` without anything to show.

  Start the frame with `GUI_GraphState::BeginFrame(w, h, scale)`, as nothing of the last one can be relied on. `Draw` never runs inside `resizeEvent`, but
  while Qt paints, so change no layout in it, not even the text of a label. An event loop in it, as of an alert, needs what is said above and in `XWin.qt.h`.
- **A dragged panel gets another system window, and its OpenGL widget was black after that (X11).** With shared contexts Qt drops the widget's texture
  (`WindowAboutToChangeInternal`), but asks for no new frame. It makes the texture in the next paint event, and as it collects the textures of a frame before it sends those events, it shows
  it only in the frame after that. So `XWinQtCanvas::event` asks for two more frames after each show. Tests can only count them (`previewIsDrawnInNewWindow`):
  `grabFramebuffer` was right all the time, and `QScreen::grabWindow` gives a black picture on Xwayland.
- Qt may change the `glPixelStorei` alignment between frames, so `paintGL` sets both back to 1 before each `Draw`.
- `SetPixelScaleForTest` gives the window a real framebuffer of that scale.
- For the wheel use `XQt_WheelDelta` (`XWin.qt.h`), not `angleDelta`: on the Mac a trackpad says more in `pixelDelta`. The map and the preview do.
- **On Wayland the first frame after a change of size still has the old size.** Qt resizes the EGL surface only after making it
  current, and Mesa has taken the buffer by then. Where Qt draws the title bar (GNOME, weston), a new window's first frame has no room for it. So
  `XWinQtCanvas` draws again after each show; `test/qt/title_bar.py` checks it. GNOME 42 (Ubuntu 22.04) also cuts the window to
  that first frame, so a document window that opens maximised is too small there. That is not solved.
- **Qt gives EGL a wrong window id on X11, and we correct it.** Qt 6.12.1 passes a pointer to its 32-bit id where `EGL_EXT_platform_x11` wants a
  64-bit `Window`. Mesa ignores the upper half; NVIDIA's driver refuses the window, Qt doesn't check, and all windows are black. So
  `cmake/Qt.cmake` wraps `eglGetProcAddress` (`--wrap`), and `XQtPlugins.qt.cpp` hands out a corrected `eglCreatePlatformWindowSurfaceEXT`. It
  can go once Qt fixes it. The tests don't notice black windows, as they read WED's picture and not the screen.
- **On X11 every click arrives twice if no mouse was connected when WED started** (Qt 6.12.1, Xwayland). Not solved: point 6 in
  `docs/superpowers/poc-qt/reports/task-18-gnome-nvidia.md`.
- **GNOME refuses to bring an older window to the front** without a fresh click (Wayland). New windows do get the keyboard.
- On the Mac Apple's OpenGL driver keeps about 11 Metal pipelines, 0.17 MB, for each document window that was opened and closed. WED grows by 0.4 MB with each; `leaks` finds nothing, and what the rest is isn't known.
- On the Mac an exception in `GLDraw` ends the program: it can't pass through Qt or AppKit.
- **On Wayland a held key may arrive as press and release at once** if the window accepts text input (`WA_InputMethodEnabled`, set by
  default): Plasma 6.8 then offers accents. `IsKeyPressedNow` is false right away, which broke "period" in the 3D preview. A window that uses held
  keys and has no text returns false from `XWin::HasTextInput`; it then has no input method.
- **Two clicks that arrive at the same moment don't open a table cell.** A test that sends them without a pause, or a
  compositor that stalls, looks like a lost double-click.

- **On Wayland `ShowWindow` makes a new surface each time** (`RenewSurface`). Qt makes the first one, with the size of that moment, as soon as an OpenGL widget comes into the window. Mesa's first picture
  keeps that size, though the system has asked for another one meanwhile. KWin 5.24 (Ubuntu 22.04) believes the picture: a new document window was "maximized" at 1024 x 768 in the corner of the screen,
  and after `XWin::Resize` a maximised window got its old size back. Newer KWins don't. When a surface goes, Qt sends a close event to each window that has it as its transient parent,
  so floating panels must be taken off for that moment.

- **Tests that can hang use `WatchForHangs`** (`test/qt/XWinQtTest.h`), as a nested loop that never ends would stop all tests. It prints the windows, the focus and the stack, and runs the functions after it in a
  new process, on the Mac and Linux in place of the old one. The other rows of the function that hung are not run, and it says so. Give the timer `HANG_TIME`: a `QTRY_` that fails needs 15 s or more, and a shorter watchdog calls that a hang.

- **Don't wait a fixed time for `Resized` after a panel was closed or shown.** Qt lays out in one round of posted events, and `ContentResized` sends the size in the next. `QTest::qWait(50)` ends after the
  first round if that took 50 ms, as on a busy machine. If the panel is back by then, the XWin hears nothing, as its size is the one it knows. Wait for `sent_size` instead (`panelGoesWithTheWindow`).

- **For Qt a floating panel is active too while its document is** (`QWidget::isActiveWindow` for a `Qt::Tool` window), so `QTest::qWaitForWindowActive` returns at once for it. The other way round only where Qt asks the system
  (`QPlatformWindow::isActive`): on Wayland and Windows the document counts as active while its panel has the focus, on X11 and the Mac it doesn't. To know who gets the keys, compare `QGuiApplication::focusWindow()` (`HasFocus` in `test/qt/WEDQtTest.cpp`). The system also answers late: a window that a test shows can
  become active only after the test has gone on, and if it is hidden again by then, no window may be active at all.
- **`XWin::Activate` comes for each `QEvent::WindowActivate`, and WED keeps no record of what is active.** Don't compare `isActiveWindow()` with an earlier answer: on Wayland and Windows Qt also asks the
  system there, which can already say yes while `QApplication::activeWindow()` is another window or none. WED did that once, and a document that opened right after another had closed stayed without the
  keyboard, as its real activation looked like old news. `Activate` can come twice in a row, for example when the focus moves between a document and its floating panel, where the document stays active for Qt (Wayland, Windows). Don't run an event loop in it: if the window that was active before is deleted in that loop, Qt itself crashes (`QApplicationPrivate::notifyActiveWindowChange`). Nor go by
  `WindowDeactivate`: then it comes after `WindowActivate`, though the document stays active. Test: `startActivatedAfterNextDocument`.
- **On Windows the news of an activation can wait in Qt's queue** while all checks still see the state before it. `QTest::keyClick` on a window runs the event loop after the key, so what the key has opened may
  close again before the test looks. Call `processEvents()` before the checks (`Start::Front`). Nor ask for the focus if
  the window has it: on X11 KWin 6.8 then took it away for good, seen in `headless.sh`; why is not known.
- **On Wayland Qt 6.12.1 can have the wrong focus window for good** (`QWaylandDisplay::handleWaylandSync`). It compares the window that has the keyboard with `focusWindow()`, but an earlier change can still wait in Qt's queue.
  If the keyboard leaves a window and comes back before that is handled, Qt drops the return. Then no window is active, if the one in between is gone, or that one is: a popup that is only hidden, such as the list of a combo box or a menu that is kept.
  It stays so until another window gets the keyboard. Asking for the focus doesn't help, as the compositor gave it long ago. It takes a window, or a menu, that closes before Qt knows that it had the keyboard, on a busy system.
  `RepairFocus` (`XQtApp.qt.cpp`) corrects both: when the focus window isn't one that has the keyboard for Qt's plugin (`QPlatformWindow::isActive`), it gives the focus to the one that has.
  The other way round it stays wrong, and does no harm: if the keyboard goes to another program before Qt has handled that a window got it, that window keeps the focus for Qt, and popups don't close.
  `RepairFocus` only looks at top-level windows. If WED ever gets a child window that is a `QWindow` of its own, that needs a look at Qt's `mActiveSubSurface` too.
- **So on Wayland a test can't take the focus away for long** with `handleFocusWindowChanged`, neither to no window nor to one that doesn't have the keyboard: the window that has it gets it back an event later (`focusComesBackOnWayland`).
- **A test that answers a real message box must wait until the box has the keyboard,** as a user does. Else the window behind it keeps the focus for Qt and loses it for a moment only once the box is gone. That ends an
  edit which has just been opened (`renameAsks`, "Tab, real box").

- **`WEDQtTest` in CI** runs through `test/qt/run_wed_tests_here.py`, so one stuck test costs two minutes and not the tests after it. On the Mac the tests run only there. A test that blocks the main thread also stops its own watchdog, so the script looks from outside: it prints where the program was (only on the Mac: `sample`, or macOS's
  crash report) and starts it again with the other rows of that test and the tests after it. On Linux Wayland runs beside X11 (`.github/scripts/background.sh`), with its own copy of the program and its own folders for temporary files, settings and cache. A later step waits for it and shows its output. `GetApplicationPath` is the folder of the bundle there, so a test that starts the program again uses `ThisProgram`. An alert is AppKit's own: a timer that closes it must call `WakeLoops` too.
  - **Nothing can close such an alert if it opens inside a call of `processEvents`:** Qt's timers and posted events then wait until that call ends (`QCocoaEventDispatcherPrivate::runLoopTimerCallback`), and `keyClick` and
    `qWait` are such calls. WED's own loops are those of `QEventLoop::exec`, where they do run. So such a test sets `Qt::AA_DontUseNativeDialogs` (`renameAsks`).
  - At the end it prints `SUM    :` lines: the 25 tests that took longest with all their rows, over all starts and parts, and `NewDoc`, `Front` and `CloseAll`. The program tells it the times of these three in `SPENT  :` lines, which it doesn't print; those of a row that crashes are lost. `run_test.sh` shows the sums.
  - Each row of `RunningWEDTests` has an autorelease pool of its own on the Mac (`mPool`). AppKit drains one for each event, but all tests run in the same event: without it two system windows per document stayed to the end, and each row took longer than the one before. WED itself gives them back.
  - **`isFullScreen()` is true as soon as it is asked for,** but the Mac takes most of a second to get there, and a request in between can get lost. The `QWindow` gets a spontaneous `WindowStateChange` at the end (`panelsStayInTheSession`).
    `showNormal()` on a full screen that was maximized before only leaves the full screen: AppKit says for 2 ms that the window isn't zoomed, so Qt doesn't unzoom it (Qt 6.12.1, macOS 27).
    A window whose normal size fills the screen's room stays zoomed for AppKit: after `showNormal()` the widget says it isn't maximized, but nothing changes on the screen and no event comes. On a small screen
    a new document is such a window (`kDefaultDocSize`), so `panelsStayInTheSession` sets a smaller size, on all systems. Saved like that, it opens as large as before.
  - Its screen has room for only 1024 x 686, or 684 after a full screen. `NEED_SCREEN` skips a test that wants more.
  - **What is connected to a Mac decides where its scroll bars are:** beside the view with a mouse, over it with only a trackpad (`NSScroller.preferredScrollerStyle`). Those over it show after the view has scrolled, and take the clicks
    on the last row and at the right edge until they have faded. Then Qt hides them (`QScrollbarStyleAnimation`), and each cell can be clicked (`barsFadeFromLastRow`). If the pointer moves onto such a bar while it shows, the bar stays until the
    pointer leaves it. AppKit's own does that too. A test clicks right after `scrollTo`, so it aims at the part that is free (`Uncovered`).
    `WEDQTTEST_BARS=over` or `beside` gives `RunningWEDTests`, not `WEDTests`, either kind, whatever is connected and without a change to the settings. Run both after a change to a list. Elsewhere it does nothing, and says so.
  - Its line between two dock areas is one pixel wide, so Qt takes the mouse for it two pixels further on both sides (`QDockAreaLayoutInfo::updateSeparatorWidgets`). A click on the last two columns of a panel moves the line, for a user too.
  - One look of a `QTRY_` takes 32 ms there, so ours go by the clock and not, as Qt's do, by the number of looks. One that fails takes three times its limit.
  - **A repaint can come late there, but it ends** (probably a scroll bar that fades: it waits 450 ms and then draws its strip a few times). So a test that says "this was drawn" first waits with `WaitUntilStill` and checks its result, as a count from before says nothing. For a list, `Paints::all_of` counts only
    what draws a given row (`QRegion::contains(QRect)` is also true for a part of it). `stillWindowDrawsNothing` says who asks for the frames if something does draw for ever (`FrameTrace`).
  - **In `processEvents()`, so also in `qWaitFor`, Qt's Mac can lose its timers:** one that is due there is put off until that call handles timers, and a dialog that opens before that, from a posted event, runs without any (6.12). A test whose timer answers the dialog hangs. Wait in a `QEventLoop`, as `MCP::Ask` does. WED itself opens its dialogs from real loops.
  - A condition with side effects must not stand in a `QTRY_`: it is evaluated once more after it was true. `(count = 0, qWait(50), !count)` was true there in the loop and false after it. This holds on all systems.
  - A key in Qt's queue is never a shortcut there: Qt looks for shortcuts before it queues the key. End doesn't move the caret in a `QLineEdit`. A combo box closes its popup only after it has flashed the row.
- **`WEDQtTest` on Windows, in parts:** `python test/qt/run_wed_tests_here.py vs_build/Release/WEDQtTest.exe`, by hand as in CI. `JOBS` parts run at the same time (default: one for each core), `PARTS` in all (four times as many), "alone" last. What a part prints comes when it is over.
  - Each part has a desktop of its own (`CreateDesktop`, `test/qt/windows_desktop.py`), with its own focus, active window and mouse messages. Nobody sees it, and it takes nothing from the user but the clipboard.
  - **All desktops share one clipboard.** So `TakePart` gives the tests that use it to the first part: name such a test in `kUseClipboard`. One that changes the clipboard without that fails, one that only pastes isn't noticed.
    A window station of its own would have another clipboard, but windows on it never get a paint, and only administrators can make more than one.
  - A job object ends all that a part has started, also if the script itself is killed. With `SILENCE=3,6` a stuck test is found after 6 s, to try the script.
  - `std::this_thread::sleep_for` of some microseconds takes one or more milliseconds on Windows. A test that needs short delays has to spin (`fileIsFinishedWhileItIsRead`).
- **`WEDQtTest` in parts on Linux:** `test/qt/run_wed_tests.py` runs all of it on X11 and Wayland in four to five minutes, side by side, each part on a display of its own that draws in software. For the tests:
  - The longest test functions are dealt out to the parts first (`longest` in `TakePart`). A new one of more than about 20 seconds belongs in that list.
  - Tests that count reads of a folder need inotify, and all programs of a user share `fs.inotify.max_user_instances` (often 128). A desktop can hold 80, and each display of `headless.sh` takes more. So these tests run in the part "alone", and if there is none left they say so.
  - WED crashes on purpose in some tests. Those programs leave no core dump (`CrashWED`).
  - Each document opens with 800 x 500 (`SetDefaultWindow` in `init`), whatever the last test has saved. Without a graphics card the time goes with the size of the windows. A test that needs more room sets it before `NewDoc`.
  - Wait for a condition, not for a time. Fixed waits are only for "nothing happens afterwards".
  - On Wayland each frame can cost a test 1/60 s: before Qt gives the system a picture of a window with OpenGL, it sleeps until KWin has taken the last one (`QWaylandWindow::waitForFrameSync`, called in `swapBuffers`). A new document draws
    three or four in a row, so most of the 46 ms of `Front` were this sleep, and none was KWin's answer to the request for the focus. Don't force a frame that the test doesn't need. A user loses at most a frame when a window becomes active.
  - A test that measures how long something takes can't run beside others: name it in `TakePart`. One that uses the clipboard goes into `kUseClipboard`.
  - `LIBGL_ALWAYS_SOFTWARE=1` doesn't keep KWin off the graphics card, only `SOFTWARE=1` of `headless.sh` does.
  - **KWin (seen with 6.8.4) draws in software only if it can open `/dev/udmabuf` for reading and writing.** Without it, and with the card hidden, it has no device at all: "Compositing is not active", and it logs nothing useful.
    udev gives the device to the group `kvm`, and logind to the user whose session is the *active* one on the seat. When a login screen or another user takes the screen, which also happened with an RDP connection, `SOFTWARE=1` stops working
    in the session behind it. Look with `getfacl /dev/udmabuf` and `loginctl show-seat seat0 -p ActiveSession`. Being in the group `kvm` makes it independent of the session.

### Sanitizers

On Linux both test programs, WED and the tools run with clang's sanitizers, in build folders of their own. Qt and the other libraries stay as Conan made them, without.

```
cmake -G Ninja -B build_asan -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/build_Release/build/Release/generators/conan_toolchain.cmake \
      -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_{C,CXX}_FLAGS_RELEASE="-O1 -g1 -DNDEBUG" \
      -DCMAKE_{C,CXX}_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
mkdir build_tsan && clang -O1 -g1 -fsanitize=thread -c test/qt/tsan_qt.c -o build_tsan/tsan_qt.o
cmake -G Ninja -B build_tsan ... the same with -fsanitize=thread, and
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread -Wl,--wrap=pthread_create,--wrap=longjmp $PWD/build_tsan/tsan_qt.o"

export ASAN_OPTIONS=detect_leaks=0:log_path=/some/folder/x UBSAN_OPTIONS=print_stacktrace=1:suppressions=$PWD/test/qt/ubsan.supp:log_path=/some/folder/x
test/qt/run_wed_tests.py --program build_asan/WEDQtTest --jobs 5 --timeout 1800
TSAN_OPTIONS=allocator_may_return_null=1:suppressions=$PWD/test/qt/tsan.supp:log_path=/some/folder/x SOFTWARE=1 test/qt/headless.sh x11 build_tsan/WEDQtTest nameOfTheTest
```

- **Clean means:** no file in that folder. A report doesn't make a test fail, except with ThreadSanitizer in a test that starts WED or itself: it exits with 66 then.
- Without `allocator_may_return_null` ThreadSanitizer ends the program in `elevationsWithoutMemory`, and the tests after it don't run.
- Set `TSAN_OPTIONS` without `UBSAN_OPTIONS`: ThreadSanitizer's runtime reads both.
- All of `WEDQtTest` takes half an hour with AddressSanitizer, and about 3 GB for each job. With ThreadSanitizer 40 minutes with 6 jobs; give it `--timeout 3000`. A few tests that measure time or wait for a fixed time can fail only because all is slower.
- **Qt and ThreadSanitizer.** It doesn't see the atomics and futexes of a library that isn't built with it, so each event from another thread looks like a race. All of Qt's own
  threads are started by `QThread::start`, and `test/qt/tsan_qt.c` has ThreadSanitizer ignore what they do. WED runs nothing in them.
  WED's threads, those of the downloads, of the MCP server and of `WriteBitmapToDDS_MT`, are checked in full.
  - It also stands in for `pthread_clockjoin_np`, which ThreadSanitizer doesn't know. Without that a program ends with exit code 66 at the second class of tests, and only the log says why ("CHECK failed").
  - And it leads `longjmp` past ThreadSanitizer, which ends the program there with a "CHECK failed" too (clang 23 with glibc of Fedora 45; a program of five lines shows it).
  - It finds these threads by the name `QThreadPrivate::start`. If the races inside Qt come back after an update of Qt, look there first.
  - New code of WED that runs in a `QThread` or `QThreadPool` would be ignored too. Then this needs another way: a Qt built with `-sanitize thread`.
- **Suppressions** (`test/qt/tsan.supp`, `ubsan.supp`) are only for the code of others and one helper of the tests (`FailingDisk`), each with its reason. A fault of WED is fixed.
- `dlopen` with `RTLD_DEEPBIND` ends a program that has AddressSanitizer.

### Qt panels (`XWinPanels.qt.cpp`, `XWinPanelStrip.qt.cpp`, `GUI_QtFocus.qt.h`)

A window that draws with OpenGL can have `QDockWidget`s round its content (`XWin::AddPanel`). Today only document windows have some: the
library, its preview ([wed-ui-panes.md](wed-ui-panes.md#library-browser-wedlibrary)), the hierarchy ([wed-ui-panes.md](wed-ui-panes.md#hierarchy-panel-wed_hierarchypanel)) and the properties.

**Widgets that are no panels** (the map's tools and options, `WED_MapFrame`): `XWin::AddContentTools` puts one beside the content and one over its top right corner, `XWin::AddTopBar` a `QToolBar` across the whole window. Call them before `AddPanel`.
- The central widget is then a box with a grid, and `XWinQtImpl::content` is in it. `content` is still the OpenGL widget, everywhere. **`content->geometry()` is its place in that box, not in the window**: take `mapTo` or `XWin::GetContentRect`.
- The widget beside the content always has the width of its size hint, also beside a wide panel: `AddContentTools` makes its horizontal policy `Fixed`, so don't give it another one later, nor a `setMinimumWidth` below the hint, which undoes it. If the hint changes, the widget must
  call `updateGeometry` (test: `toolsKeepTheirWidth`).
- The least height of the window is that of the content, the menu bar and the top bar (`SetLeastHeight`), also after the bar has become higher. The widget beside the content is as high as that and asks for no height itself, so it gets cut in a low window.
- Tests: `contentTools`, `cornerIsOnTop`, `topBar`, `panelsStillTakeRoom`, `leastHeightWithTools`, and `grabWithTools` for the picture.

**Two sizes.** Without panels they are the same, so a mistake shows only in windows that have some.

| | What it is | Who gives it |
|---|---|---|
| Client size | all below the menu bar, with docked panels, strips, tools and the top bar. Doesn't change when a panel is docked, closed or floated | `XWin::GetClientSize`, `Resize`, `SetBoundsSafe`, `GetBoundsToStore`, `window/width` and `window/height` in the file |
| Content or canvas | the OpenGL area, what is left. All panes, mouse coordinates and the MCP server's `canvas` are in it | `XWin::GetBounds`, `Resized`, `GLReshaped`, the bounds of the window as a `GUI_Pane` |

- After `Resize` and `AddPanel` the content has its new size at once (`PanelsChanged` makes Qt lay out now). When the user or the strip changes a
  panel, `Resized` comes later, from the event loop.
- Qt makes panels narrower in a small window, and doesn't widen them again. So give the window its size first, then the layout. The content needs
  a minimum size (`XWin::SetMinContentSize`), or a wide panel leaves nothing of it.

**Layout.** `GetPanelLayout` is Qt's `saveState` with `XWinQtImpl::layout_version`, which also has the strips. The `id` of a panel is its name in there.
- For Qt a panel at the bottom or top has no left or right, but its button is in one of the strips. So `|id` follows Qt's part for each such panel with its button at the right (decision 345, test: `panelAtTheBottomStays`). An id must have no `|`.
- **Raise `layout_version` (`XWin.qt.h`) when WED gets another panel or bar**, or an old layout is taken and the new panel gets the width that Qt likes.
- Qt takes data that is cut off between two of its parts and then forgets panels; `SetPanelLayout` notices and restores the first layout.
- **One rule for sizes, `XWinQtImpl::SizePanels`.** Each panel has the width and the share of the height that it was added with. The widest one counts for its side; who has no share gets what the
  others leave. Without a width it is the size hint of the panel. `AddPanel` and `ShowAsAtFirst` (used by `ShowAllPanels`, and for a layout that can't be read) apply it to the window as it is then, so
  Restore Frames fits a window that has another size by now. `first_layout`, Qt's state after the last `AddPanel`, says where the panels are. It has the wanted widths, also if the window was too small for them.
- **Call `SetPanelLayout` once, before the window is shown but after `Maximize`** (decision 360). In a hidden window that is to be maximized Qt keeps a copy of a layout that is too wide for it (`QMainWindowLayout::restoredState`, seen in 6.12.1),
  and applies that when the system has given the window its size. It drops the copy 150 ms after the last size that was still too small. In a visible window it doesn't do that: panels that a small size has made narrower stay so.
  - The next `restoreState` would delete what the copy points to, and Qt would crash when it lays out the window. So `XWinQtImpl::RestoreLayout` has Qt forget the copy first. Always use that, never `restoreState` (test: `layoutOfLargerWindow`).
- **If there isn't room for all,** the content gets its least width and Qt takes the rest from both sides alike (`qGeomCalc`). We have no rule for small windows.
- With `behind`, the id of another panel, the new one becomes a tab with that one, which stays in front. It goes where the other one is, and side, width and share
  don't count. Restore Frames brings back the tab too, and which one is in front. WED has none that starts so today.
- **Panels can also be put beside each other** (`AllowNestedDocks`). Qt looks at that option only where a panel is dropped; layouts with such panels it can store and restore without it.
  Restore Frames puts them below each other again (test: `panelsBesideEachOther`).
- **Widths and heights after a move are Qt's**, but for one case (`SettleMove`, decision 251): Qt halves the panel where another one is dropped. If a panel with `keeps_width`, so the properties, then has less than it wants, it gets that, the other one its old width,
  and the map pays. When a panel leaves, its neighbour gets the room.
  - **During a drag Qt's layout has the panel twice**, as itself and as the gap that it shows. If the window is deleted then, or gets another layout, Qt deletes the item twice and crashes (6.12.1, a plain
    `QMainWindow` too). So `XWinQtImpl::EndPanelDrags` comes before both; `RestoreLayout` does it, so use that and never `restoreState` itself. It sends the floating panels a `QCloseEvent`, at which `QDockWidget` ends its drag. Test: `closedInADrag`.
  - **On the Mac the title of a floating panel is the system's, and Qt misses the release if the pointer isn't on it any more.** A window that is dragged down falls behind the pointer from where its lower edge reaches that of the screen (seen; it seems to be the system's resistance at edges), so a panel dragged to the bottom of a column is above
    the pointer. The panel then kept floating, with a gap in the column, until the next click on its title. `XWinQtDock::nativeEvent` ends the drag (test: `dragEndsBesideTheTitle`, decision 346).
  - `topLevelChanged(false)` comes while Qt still has the state of the drag, and then it ignores `resizeDocks`. So `SettleMove` is a queued call from there.
  - `restoreState` also sends `topLevelChanged`; `SettlePanels(true)` forgets it, so stored layouts come back as they were.
  - `setFloating(false)`, which a double click on the title and its button call, docks a panel behind the tab that is in front. Only a drop raises it. So `SettleMove` does (decision 330, test: `dockedIntoTabs`).
  - Test: `droppedBesideAnother` in `WEDQtTest`, with a real drag only on X11. Elsewhere `Mover::Move` calls `unplug`, `hover` and `plug` of Qt's layout, as a drag does.
- **The window doesn't grow for its panels.** Qt would make it as high as their least heights together: three below each other made a window of 400 rows 482 high, and that was stored as the user's.
  `SetMinContentSize` sets a least height for the window, which Qt then takes instead. A docked panel has `SetNoConstraint` in its layout, else it keeps its least height and lies on the next one; a floating one has its least size.
  If docked panels in a column want more than there is, the last can end a pixel or two below the window: `qGeomCalc` loses those that it takes from the lines between them. For two equal panels that is one if they lack an odd number of pixels, on every system. In `panelsKeepTheHeight` at a height of 400 that is so only with the Mac's line, as its one pixel is odd.
- A panel's least size comes from its widget. If the widget has a layout with a wrapping label, the least height changes with the text, and Qt moves the panels. The preview
  therefore has `SetNoConstraint` and a fixed least size.

**The strips** at the left and right edge are two `QToolBar`s with a turned button per panel, whose action is Qt's own `toggleViewAction`.
- On the Mac `paintEvent` draws the name itself, in the palette's `ButtonText`. `QMacStyle` writes on a pressed button in a toolbar with the menu's `HighlightedText`, which is white in
  light mode too, on light grey (`stripCanBeRead`). The faint shadow that it puts behind the text of all buttons there, pressed or not, is gone with that. All else, and all of it on other systems, is drawn by the style.
- A click ends an open edit first (`XWin::PanelButton`) and is ignored while `XWin::IsBusy()`. Qt's menu of panels, on a right click on
  a panel's title or the menu bar, uses the same action without either.
- The button takes no focus. If the focus is in the panel that goes, the content gets it; Qt would choose any other widget.
- **Behind another tab** a panel counts as shown for Qt, and its button is pressed. A click brings it to the front, and only the next one hides it. `visibleRegion()` tells
  whether anything of it can be seen. That is asked for docked panels only: for a floating one it can be empty while the panel is in plain sight, if the content is opaque
  and the title belongs to the system (Windows, Mac; from Qt's source).

**Focus and commands: one `GUI_QtFocus` per panel.** It is the focused `GUI_Commander` while Qt's focus is in the panel, so menu commands go
from there to the document window.
- It also looks where the focus is when it is made. On the Mac a window can be active in its constructor, so `SetWidget` has already given the focus to a field, and Qt doesn't say it again.
- When the focus comes in, it ends an open cell edit first (`GUI_TextTable::EndOpenEdits`: a text is saved, a popup editor cancelled) and then takes the
  chain's focus. The order matters: an edit that isn't in the application's focus chain can't end. For a floating panel it first puts its own document in that chain.
  Saving can show an alert (the name of a runway in use), and the focus can be elsewhere after it. So the panel takes the chain's focus only if Qt's is still in it, or nowhere because the program has lost it.
- **A panel behind another tab: its widget is hidden, and the panel in front gets the focus** (`XWinQtImpl::SettlePanels`). Qt only moves the panel out of sight, so the focus would stay in there,
  Tab would walk in, and Delete would act on what nobody can see.
  - Don't ask the widget of a panel whether its panel is open: `isVisible()` is false behind a tab too. A `setFocus` to it while it is covered does nothing useful; raise the panel first.
    The same before `setFloating`: a covered panel floats where Qt has put it, left of the screen.
  - It runs at once after a click on a tab, `raise()` and a restored layout, and after each `LayoutRequest` of the window (closed, floated, dropped into tabs). The queued call from
    `visibilityChanged` is only for the rest: alone it comes after Qt has drawn, and the next panel was empty for one picture. When a tab in front closes, Qt gives the focus to
    its tab bar, which then goes too; the content gets it then.
  - **Not straight from `visibilityChanged`:** Qt sends that in the middle of its layout. Hiding the widget there makes an open editor save, and if that closes the document, WED crashes (tried).
  - `setRetainSizeWhenHidden` keeps the size of the panel. `AddPanel` sets it, so a widget must not get another size policy later.
- **Tab goes through all panels and the map, in both directions:** the content, then the panels in the order of `AddPanel`. The preview and the strips take no part. Test: `tabRing` in `WEDQtTest`.
  - The content gets all keys itself, so Qt never sees its Tab. `XWinQtImpl::SendKey` hands it back to Qt if the XWin has no use for it (`KeyPressed` returns 0), else the map would be a trap.
  - **No focus proxy on a panel or on the container of its widgets.** Qt's Tab stops at a widget with a proxy and goes to the proxy: past the search field above a list, and into the hidden list of a covered panel. (Seen in Qt 6.12.1.
    One whose proxy takes only clicks, as in the preview and the texture editor, does no harm.) Say with `XQt_SetPanelFocus` what gets the focus instead.
  - A floating panel is a window of its own for Tab, with a ring of its own.
  - On a Mac the system's setting for keyboard navigation says whether Tab goes to more than texts and lists.
- **Escape in a panel gives the keyboard back to the content** (`XWinQtDock::keyPressEvent`, decision 378). It is no shortcut: Qt offers a key press to the focused widget, then to each parent up to the window, so the dock only gets the Escape that no widget in it
  has used, docked or floating. An open editor, list or popup closes with it and accepts it. As a `QShortcut` the dock would come first and need a `ShortcutOverride` from each of them. Tests: `escapeInPanel` in `XWinQtTest`, `escapeGoesToTheMap` in `WEDQtTest`.
  - **A new widget in a panel must ignore an Escape that it has no use for,** as Qt's do (`QLineEdit`, `QComboBox`, item views), else the way back ends there. And it must accept the one that it uses.
  - A `QLineEdit` with a clear button counts as a search: the first Escape clears its text.
  - **A held Escape does one thing only** (decision 379): the dock and the content (`XWinQtImpl::KeyEvent`) ignore its repeats. Else holding it would close an editor, go to the map and drop a half-drawn shape there.
  - From a floating panel the document's window is activated too, after its content has the focus. If the system refuses that, the content has the keyboard as soon as the user goes there. On X11 Qt asks with the time of the last real event, and the server ignores a request
    that is older than the last change of the focus. A synthetic key has no time, so a test calls `TellTimeOnX11` first (`test/qt/ActiveWindow.h`), and waits with `IsActiveForAll` until the window manager has followed.
- **A press can come after its release.** Qt moves the focus before it delivers a press. If the widget that loses it opens a modal box (a refused name, say), the press comes when that is closed, and the release never.
  Ask `XQt_IsReleaseLost` at the press; `XWinQtImpl::Press` and `WED_EditView`, the base of the hierarchy and of the table of properties, do, else the map would go on drawing without a button. It knows whether the QWindow got `QEvent::WindowBlocked` since the press arrived there. Qt sends that for
  every modal window, also for the native ones of the system (`WA_DontShowOnScreen` in `QWidgetPrivate::show_sys`).
  `QGuiApplication::mouseButtons()` doesn't do: on Linux Qt hears of the release and drops it, but the Mac and Windows send nothing to a blocked window.
  One case is open on the Mac, reasoned and not tried: a click in *another* window than the one with the editor. The window change ends the edit, so the box comes before the press reaches Qt, and `XQt_IsReleaseLost` says no.
- **A click that moves no Qt focus ends no edit.** Bare containers and a panel's title take none by themselves. A scroll bar gives it to its list, as Qt
  looks up through the parents for a widget that takes it. So `AddPanel` gives the dock widget `Qt::ClickFocus`, and that hands the focus on in its `focusInEvent`, to the panel's widget or
  what `XQt_SetPanelFocus` has named, as the list in `WED_LibraryPanel`. Qt sends no `FocusIn` in a window that isn't active, so code that gives a panel the focus should give it to that widget.
  A floating panel that is active for the first time does the same, else Qt would take the first widget for Tab.
- Cut, Copy, Paste, Clear and Select All go to a focused `QLineEdit`, always. Undo and Redo from the menu go to it as long as it has something to
  undo, then to the document. The key Ctrl+Z never gets that far, as `QLineEdit` keeps it (by Qt's source also on the Mac, not tried). Other text widgets need an extension here.
  On Linux `QLineEdit` also keeps Ctrl+U (deletes the text) and Ctrl+E (end of the line), which are menu shortcuts of WED.
- **A key that no widget in the panel uses is dropped,** except Escape (see above). It doesn't reach `GUI_Window::KeyPressed`, so no map tool gets it. Menu shortcuts do work in a
  panel, floating too. So a menu item with a plain key would act from a list or button there; `EveryShortcut` in `test/qt/WEDQtTest.cpp` fails if one is added.
- Delete it before its parent commander. While that lives on, `~GUI_Commander` takes the focus from whoever has it.
- Don't move Qt's focus into a panel from a handler of a table or text field: that would delete the field that is running.

**Lifetime.** The window owns the widget, and it can live longer than the object that made it. Qt still sends events then, so
cut it off from WED's objects in that object's destructor, not in `deleteLater()`. After `XQt_Shutdown` the widgets are gone; hold them in a `QPointer`.

**Event loops.** On Wayland Qt moves a panel with a drag, so a loop runs inside the mouse event (`XWinQtDock::event`); the content must refuse that drag, or
the panel can't dock again. After it Qt 6.12.1 grabs the mouse once more, and the next click would do no more than end that, so `event` lets it go
(`dragLeavesMouseFree`: a test can start such a drag, but it ends at once). Elsewhere it is no loop, and commands work during the move. `QComboBox::showPopup`
returns at once on all systems. Only a native menu runs a loop in it, and by Qt 6.12.1's source no style on the desktop asks for one (`SH_ComboBox_UseNativePopup` is 0 in `QMacStyle` too). So it needs no `XWinQtLoop`.
Not tried on a Mac. The styles of Windows would roll the list out in 150 ms. It is no popup until then, so keys go to the box and clicks to what is behind the list, and Qt shows it at the
end even if `hidePopup` was called meanwhile. So `XQt_Init` turns `UI_AnimateCombo` off, for all boxes (decision 157). Fusion and the Mac's style don't have it.

- **A change between light and dark:** Qt sends `ThemeChange` to windows only, and a `QDockWidget` takes new icons for its title only at `StyleChange`. The Windows 11 style draws these icons
  with a font, in the colour of the text at that time, so a docked panel kept black buttons on black. `XWinQtImpl::event` sends its docked panels a `StyleChange` (decision 158, `titleButtonsFollowTheme`). The strips
  follow by themselves, and the map's tool icons have the same colours in both.
- Use `XQt_WindowAround(widget)`, not `widget->window()`: that is the dock widget if the panel floats.
- A floating panel is a window of its own and gets active instead of the document's. On X11 it stays on the screen when its window is only
  hidden; `~XWin` hides it.
- `restoreState` shows a floating panel at once, also if the window is still hidden. On Wayland the panel then has no parent and stays behind the
  window for good, so `XWinQtImpl::ShowWindow` hides it and shows it again after the window.
  **Never hide and show a window again at once on X11:** if it had only just appeared, KWin lets go of it. It is off the screen for good, while Qt (`isVisible`, `isExposed`) and the X server
  both take it as shown, so no test of Qt sees it. So `ShowWindow` leaves the panel alone there; it belongs to its window anyway. With a real document it was missing 17 of 18 times.
- Qt headers only in `*.qt.h` and `*.qt.cpp`. WED has no AUTOMOC, so no `Q_OBJECT`: connect to lambdas, with a context object that goes with WED's side.

### Windows made of Qt widgets (`XWin::SetWidget`)

An `XWin` whose content is a tree of Qt widgets, without panes and OpenGL. `WED_StartWindow` is the only one. Closing, quitting, activation, timers and
menus work as in any `XWin`; the callbacks for mouse, keys, drags and drawing are never called. What `GUI_Window` does for its windows is missing, so the class has to do it:
- **Call `SetWidget` in the constructor.** The first field gets the focus: from Qt when the window becomes active, and from `SetWidget` if it already is, as on the Mac for a window that is visible from the start.
- **Be a `GUI_Commander` and call `FocusChain(1)`** in the constructor and in `Activate()`. Without it commands go to the window that was active before.
- Take the menu bar with `SetMenuBarModel(gApplication->GetMenus(), true)`. `UpdateMenuBars` reaches only `GUI_Window`s.
- Pass `MenuQuery` and `MenuPicked` on to those of `GUI_Application`, which know the commands of the app.
- Make a `GUI_QtFocus` for the widget, so that the Edit menu works in its text fields. Delete it in the destructor and use it as the context of all connections: Qt deletes the
  widgets a little later than the window's object, and an open editor still commits then.
- **Write `override` at each callback.** `XWin` has empty versions of nearly all of them, so a wrong signature compiles and is never called.

`UpdateNow` brings all layouts of such a window up to date first, so a text that was just set is drawn whole. `Resize` to less than the widgets need gives them what they need,
and `GetClientSize` and `Resized` tell that size.

### Modeless Qt dialogs (`WED_ShowDialog` in `WED_DialogUtils.qt.h`)

About and Preferences: a `QDialog` with `show()`, never `exec()`, so no event loop runs and the MCP server doesn't hang in `gui_Prefs`.
- **The parent is the window in which the user is**, and never null: a dialog must be gone before `XQt_Shutdown`, and only its parent sees to that. It closes with that window. The 3D
  preview window is only hidden when it is closed, so a dialog opened from there stays.
- It is deleted when it closes, so hold it in a `QPointer`, and take the settings from the globals each time it is made.
- **Don't wait for `editingFinished` to take a value:** Qt doesn't send it when Esc closes the dialog. Take each `textChanged`.
- A `QLabel` with links doesn't follow a change between light and dark, as Qt puts the color into the text when it reads it: the links in About keep it until it is opened again (decision 57). A `QLabel` whose text
  can be selected also doesn't claim Copy, so on the Mac the menu bar takes Cmd+C (by Qt's source).
- `XWin::IsDialogActive()` tells that such a dialog is active. **On the Mac only,** `GUI_Application::MenuQuery` then refuses all but About, Preferences and Quit, as `Edit > Cut` in the menu bar
  would cut the document's objects. Elsewhere the menu bar is in the document's window, and a click there means the document; on Wayland the dialog is still the active window at
  that moment, so the guard would grey the whole menu.

### Dialogs about one document (`WED_DocDialog`, `WED_Download`)

The metadata update, `WED_MetadataDialog.qt.cpp`, the apt.dat import, `WED_AptImportDialog.qt.cpp`, the Gateway import, `WED_GatewayImportDialog.qt.cpp`, the upload to the Gateway, `WED_GatewayExportDialog.qt.cpp`, and the results of a validation, `WED_ValidateList.qt.cpp`.
- **`WED_DocDialog` deletes itself at once when its document closes,** in `ReceiveMessage`. With `deleteLater` it would stay on the screen for a moment and its timers would
  go on. It is safe because a document can't close while an alert or question is open, so no function of the dialog is on the stack then.
- **Application-modal and shown with `show()`**, except for the results of a validation (`setModal(true)`; window-modal would be a sheet on the Mac). The MCP server can still change the document or run another
  command: keep object IDs and `Fetch` them again, and expect that the object is gone.
- **Open edits need no care here:** the command that opens it has saved them (`WED_DocumentWindow::HandleCommand`), and so has the loss of the focus when the user goes to it.
- **Call `setDefault` on a button only when it is in the dialog's layout.** Before that it finds no dialog, and Qt makes another button the default one when it shows the dialog.
- **Tab in a `QDialogButtonBox` goes round in the order on the screen,** which depends on the desktop, and the box sets that again after each `addButton` and each change of the style. The order of adding only
  decides where Tab comes in. If Cancel must be last, call `setTabOrder` after the box is in the dialog's layout, as both Gateway dialogs do. Before that it doesn't last. Test all four layouts, with a style
  that is there before the dialog is made (`AllButtonLayouts` in `WEDQtTest.cpp`).
- **Check where the focus is when a page changes or a button is hidden or disabled.** Qt moves it on to the next widget, possibly to Cancel, and Return presses that. Set it yourself, last. A page
  without anything to press can take it too; `setFocus` doesn't ask for the focus policy.
- **Don't hide or resize buttons of a dialog while the user works in it,** disable them. `QDialogButtonBox` moves the others together, and the second click of a double-click presses what is there then. Which one that is depends
  on the desktop: test with a style that forces `SH_DialogButtonLayout`.
- **A held Return presses every button that gets the focus,** also in the next dialog and in an alert: Qt clicks on key repeats too. Where a press can't be taken back, drop them.
  The upload to the Gateway does it with an event filter on `qApp`, and it ignores Return until the user has typed something in the form.
- **A button can't stop being the default one for a while.** `QDialogButtonBox` gives that to the first `AcceptRole` when the dialog shows, and `QDialog` gives it back each time another button loses the focus,
  whatever `setDefault(false)` said. So the upload form says in words when Return does nothing.
- **Text from a server goes into a read-only `QPlainTextEdit`,** not a `QLabel`: it scrolls, breaks words of any length and is never read as HTML, and the buttons stay where they are.
- **`WED_ShowDialog` deletes the dialog that is open** if it belongs to another document. If that one may be in the middle of something, look at it first, as `WED_DoExportToGateway` does.
- **Before slow work, set the text and go on from a `QTimer::singleShot`.** On Wayland `repaint()` alone doesn't reach the screen.
- **`WED_Download`** shows and gets one file from the cache. It has one `QTimer` as a member, so nothing calls back once the widget is gone. It stops when it is hidden, but
  not when the user minimizes the window. Its callbacks may delete it: call them last.
- **Give it room from the start,** at least five lines and a fixed width: on Wayland a dialog that grows just after it was shown can stay at the old size, and the text is cut.
- `WED_Download::sAsk` gives tests the cache's answers.
- **In tests wait with `QTest::qWaitForWindowFocused`, not `qWaitForWindowActive`,** before looking at the focus. For Qt a dialog is active as soon as its parent is, so the latter returns at once.
  **Wait first for what blocks the main thread, then for the focus.** `qWaitForWindowFocused` gives up after 5 s by the clock. If the dialog reads something long in that time (the Gateway's list of airports, on a busy machine),
  the wait fails as the block ends, with the news of the focus still unread. See `ImportFromGateway` in `WEDQtTest`.
  On Wayland Qt never says that a window is minimized; `!windowHandle()->isExposed()` tells it a moment later, and can change back once while a frame is still under way. KWin 5.24 doesn't tell it at all.
  openbox minimizes a dialog and its window together, and brings them back together. A new dialog then only comes from a command that is given while the window is minimized, which only a test can do.

### Lists that sort and search (`WED_SearchTable` in `WED_SearchTable.qt.h`)

A search field, a `QTreeView` and the number of selected rows, while searching also of those found. A `QSortFilterProxyModel` is between the view and the rows.
- **A row in the view isn't a row of the data.** `Selected()` and `Select()` translate. Don't take a row number from an index of the view.
- **A search drops the selection of the rows it hides,** as Qt does it. `changed` tells whether a search or the user did it. It also comes once from `SetRows`.
- The selection is taken away during a search and set again after it: Qt goes through all of it for each group of rows that comes or goes, which took 10 seconds for one letter
  with 39000 rows selected. For the same reason `Selected()` reads the ranges and not `selectedRows()`.
- `SetRows` resets the header: hidden columns and widths, not the sorting. To add rows call it again; `Rows()` is for changing cells.
- `SetRows` takes texts and numbers only. Set icons on the items of `Rows()` after it, then `resizeColumnToContents` once more.
- **Numbers sort as numbers but are shown as plain text.** Qt's view would write the ID 88034 as "88,034".
- **Letters typed in the list go to the search field** (`keyboardSearch`), and so does Ctrl+F. Qt would select the next row that begins with them.
  Dead keys and input methods don't compose there: for those, Ctrl+F first.
- **If the list gets the focus at the start,** call `List()->setCurrentIndex(QModelIndex())` after `SetRows`. Else Qt makes the first row the current one when the focus comes, unselected, and
  the first Down key goes to the second row.
- **To go on with a double-click, set `chosen`.** It comes only for the left button without a key held, on a selected row: Qt's `doubleClicked` comes for each button and with
  Ctrl, which selects. Not `activated` either: where the desktop opens files with one click, that comes with the first click, so nobody could select a second row. Return reaches
  the dialog's default button by itself.

### Qt timers, clipboard and drags (`GUI_Timer.qt.cpp`, `GUI_Clipboard.qt.cpp`, `XWin.qt.cpp`)

- A `GUI_Timer` may be deleted inside its own `TimerFired`. `Start(0)` repeats, and the first call comes after the interval.
- **The `GUI_Destroyable` reaper waits while `XWin::IsBusy()`**, so nothing is deleted under a gesture or a nested loop. It then
  tries every 0.05 s.
- Private clip types are `application/x-wed-` plus the name in lower case. The adapter has one item.
- **In a drag these types are hidden unless it began in this window** (`QDropEvent::source()`). The old hierarchy moved *its own*
  selection when it saw one of them, so a drag from a second WED or from another document moved the wrong objects. No pane of WED drags such data any more: the new
  hierarchy uses Qt's `InternalMove`, which refuses other views by itself. The clipboard doesn't hide them.
- **A drop may answer `gui_Drag_Copy` when only a move is allowed**, meaning "moved, nothing left to delete"
  (`GUI_Pane.h`). No pane does since the hierarchy is made of Qt widgets. `DataDrag` makes that `Qt::TargetMoveAction`. For enter and move only allowed answers count.
- **A refused `DragEnter` gets no moves and no drop from Qt**, and WED refuses per pane. So `DataDrag` always accepts the enter,
  and the move that Qt sends right after it carries the real answer.
- **`GUI_Window::Timer` scrolls during a drag, but must not call `UpdateNow`**: Qt paints during drags, and see
  the rule about native panels in `XWin.qt.h`.
- Qt keeps the mouse and key events of our own drag to itself. After `exec`, `StartDrag` ends the gesture itself (never by
  `mouseButtons()`, which is wrong on Wayland and Windows) and clears the key tracker.
- **Dropped files are taken only if the sender offers a copy.** If it offers only a move, Qt turns our `CopyAction` into a move, and the
  sender may delete files that we only opened.
- `TargetMoveAction` reaches only a sender in this program or on Windows. On X11 and Wayland another program hears a plain move, so a
  pane that takes foreign drags must not answer with a move that it did itself.
- On X11 under KWin's Xwayland, Escape doesn't cancel a drag: KWin keeps that key (others arrive), and the release then drops.
- QTest can start a real drag only on X11. `test/qt/drag_real_input.py` does it on Wayland, and says how to do it by hand elsewhere. With `--commands` it is the mouse of
  `treeDragsWithARealMouse` in WEDQtTest, which needs KWin 6 (`headless.sh wayland`) and is skipped elsewhere, as in CI.
- **A drop on Wayland only counts if the compositor has the target's answer (`accept`) when the button goes up**, else it cancels the drag. The answer needs a round trip, so on a busy system a very quick
  drag moves nothing. WED can't change that. A test must wait for the drag to arrive and then for a round trip (`WaitForCompositor` in WEDQtTest) before it sends the release. A pause isn't enough: KWin can take the
  start, all moves and the release in one go after having been busy for a second.
- A view of Qt that starts a drag itself (`QAbstractItemView::startDrag`) needs an `XWinQtKeep` and an `XWinQtLoop` round `exec`, and `XQtKeyTracker::Clear` after it: see `HierarchyView`.
- On Windows, Qt turns `\r\n` in text from other programs into `\n`.
- **On Wayland only the focused program sees the clipboard**, and it gets it with the focus. Qt uses `wl_data_device`: 6.12 knows only
  `zwlr_data_control`, not `ext_data_control`, and uses it only if `QT_WAYLAND_USE_DATA_CONTROL=1`.
- **KWin 6.8 refuses a copy whose serial is older than that of the last copy**, and tells only the program that copied (`cancelled`). Qt
  sends the serial of the last key, click or pointer enter, or 0 if there was none. A user who copies always has a new one. A test program
  has one only if its window opens under the pointer, which depends on the screen size. KWin 5.24 ignores the serial, but silently drops
  a copy from a program without the focus. After hiding a window, Qt says for some ms that it is still active.

### Qt keyboard (`XQtKeys.qt.h`)

- **Qt's key changes with Shift, a `GUI_VK_*` must not.** Shift+`.` is `Key_Greater` on a US keyboard and `Key_Colon` on a
  German one, but the 3D preview asks for `GUI_VK_PERIOD` with Shift as "fast". So `XQt_MapKey` goes by the Windows VK, on
  the Mac and Linux by the layout's key without Shift (`QKeyMapper::possibleKeys`, a private Qt header), and by the place of
  the key if that is no ASCII. Events made by a test have no native codes and go by Qt's key.
- `XQtKeyTracker` replaces `GetKeyState` and the like. It remembers physical keys (scan code), because press and release
  of one key can have different Qt keys. It filters the whole application: one press arrives several times, a press that
  triggers a shortcut arrives only as `ShortcutOverride`, and the release can go to another widget. **A release also
  arrives several times** (window, widget, parents); only the first counts. To test that, send events to a child widget.
- On Windows the tracker goes by VK, not by scan code: Qt reports only one release if two keys share a VK (Return and
  keypad Enter). Releasing one counts as up, as with `GetKeyState`.
- For a press sent with `sendEvent`, Qt adds a `ShortcutOverride` without native codes. The tracker drops it when the
  real event comes, else that key would stay down.
- **`XQt_LiveModifiers` already counts the modifier whose press or release is being handled**, so that tools can update right
  then. `QGuiApplication::keyboardModifiers()` still has the old state there (seen on Windows). `queryKeyboardModifiers()` is
  right on Windows, but on Wayland the system may tell later, so the tracker corrects it until the system reports a change,
  for one second at most.
- `GUI_VK_*` above 0x7F are negative, as the constants are `char`. Compare with the constants, never with the number.
- **A text field ignores a key without a character**, even Home and End, which it recognizes by `GUI_VK_*`. So these two
  come with 1 and 4, as on the Mac.
- On Windows Qt reports a dead key (such as `´`) only together with the next key, and with both Shift keys held only the
  first press and the last release.

### Qt menus (`XMenuModel.h`, `XQtMenus.qt.h`)

`GUI_Menu` is an `XMenuModel *`. `GUI_Application` owns the models and hands them to every window through
`XWin::SetMenuBarModel` when they change; windows copy them. Menu commands come back as `XWin::MenuQuery` and `MenuPicked`,
on the window that has the menu (both kinds of window pass them to `GUI_Application`), so enable state and pick go through the same commander chain. Dialogs and popup windows get only the shortcuts, except on the Mac.
- **A closed menu has no disabled items.** Qt ignores the shortcut of a disabled action, so items take their real state when the
  menu opens and are enabled again when it closes. Every pick and shortcut asks the owner again.
- **Two actions with one shortcut in a window block each other**; Qt only prints a warning. A Windows accelerator table
  runs the first one, and so do we: only the first gets the shortcut. It happens on French keyboards, where `[` and `5` are
  one key. Replaced menus lose their shortcuts at once, although they are deleted later.
- **On Windows a shortcut is a key, not a character**: `[` is AltGr+8 on a German keyboard, so
  "Move Up" is Ctrl+8 there. Given `Ctrl+[`, Qt would never fire it. `XQt_Shortcut` translates; the menu then shows Ctrl+8.
- Qt also accepts the keypad for shortcuts with digits and `/`.
- An action toggles its own check mark when triggered. Only the state read when the menu opens counts.
- **A refused shortcut is dropped, also an arrow key.** As a plain Down it would select the next row of a table, and the next
  Delete would hit the wrong object. Only a window with `WantsRefusedArrows()` gets it in `KeyPressed`: the 3D preview, which
  moves slowly with Control and an arrow.
- **Qt reports a mouse pick and a shortcut in the same way.** It matters for those refused arrows, which go to
  `KeyPressed` only if it was the key. `XQtAction` in `XQtMenus.qt.cpp` notes the shortcut event; the Mac's menu bar should send none, so
  there it asks whether the arrow key is down (not yet tried on a Mac).
- **All windows share the items of the Mac's app menu**, About and Preferences. Qt gives them to the menu bar it set up last, also
  that of a hidden window such as the 3D preview. So `GUI_Application::MenuPicked` handles these commands itself, whatever window they
  come from.
- **Quit in the Mac's app menu is Qt's own item, and none of our actions may take it over** (`QuitRole`). So it isn't hidden, whatever window goes or is
  active. AppKit runs it as the Dock's Quit: `QEvent::Quit`, `AskToQuit`. While `XWin::IsBusy()` it waits, unlike Exit on the
  other systems, which is refused then. The "Exit" of our own menu is invisible there. While a modal window is active it is disabled, as an action of ours would be too: WED's modal dialogs have no menu
  bar.
- **An action gets its role only after it is in its menu.** Qt puts an item that has a role from the start straight into the app menu,
  without noting its menu bar (`QCocoaMenu::insertNative`). While a modal window is active, Qt enables only the items of that
  window's own bar, so Preferences would be disabled.
- **Cmd+Q belongs to the app menu.** "Orthogonalize" has it too in WED's table. Qt gives it to
  both, and AppKit then ran Orthogonalize, so `XQt_SetMenus` reserves it. The menu's other keys (Cmd+`,`, Cmd+H, Option+Cmd+H)
  aren't in WED's table; a test fails if one is added.
- **Remove a window's menu bar before making the next one.** On the Mac `QMainWindow::setMenuBar` detaches the window from whatever
  bar it has when it drops the old one, also from a new one that already has the window as its parent.
- **Take the actions out of a menu before it is deleted** (`~XQtMenuBar`). Otherwise Qt leaks the native item of each on the Mac, 0.36 MB for
  each document that was opened and closed. The end of an action with a role also hides its item in the app menu, even if that belongs to
  another bar by now, so replaced menus give up their roles before the new ones come. After a close Qt shows About and Preferences again if the
  active window has a menu bar; if it is a dialog or a floating panel, or none is active, they are hidden until one with a bar becomes active.
- **"Emoji & Symbols" and "Start Dictation" are off on the Mac** (`NSDisabled...MenuItem`, registered in `XQt_Init` and never saved).
  AppKit adds them to the Edit menu again each time Qt sets the menu bar. Ctrl+Cmd+Space belongs to that item, so it does nothing.
- **No commands while a popup menu, a drag or a dialog runs its loop** (`XWinQtLoop`). On the Mac shortcuts still reach the menu bar
  then. Don't test `XWin::IsBusy()` for this: it is also true in a plain mouse gesture, and commands given there must arrive, as
  `GUI_Commander` keeps them until the button is up.
- An open menu of the menu bar does count as busy (not on the Mac), but only after its items have been refreshed.
- **Hiding a window leaves its popup menu open in Qt**, with the loop still running. `XWinQtImpl` closes it.
- The content keeps its size when a menu bar appears; the window grows. Qt shows a new menu bar only later unless told to,
  and until then the layout leaves it out, so `XQt_SetMenus` shows it at once.
- A click outside closes a popup or menu. On Windows it then also counts as a click. On Linux and the Mac it doesn't
  reach the window (`clickOutsidePopup`; on the Mac `ReplayMousePressOutsidePopup` is false in `qcocoaintegration.mm`).
- **On Wayland Qt opens no popup or menu before the program has had real input**, and events from QTest don't count. A user can't
  notice, but a headless KWin 6 has no mouse: the tests need `test/qt/fake_pointer.c` there. KWin 5.24, as in CI, has one.
- **A test opens a menu with a click through the `QWindow`,** not the menu bar's widget. A `QMenu` closes at a press near the place where Qt last knew the mouse when it opened, and a click sent to a widget doesn't
  change that place.
- The menu bar is always inside the window, except on the Mac (`AA_DontUseNativeMenuBar`, for all our programs). A global menu bar on a
  Linux desktop would tell us that a menu opens but not that it closes, and `XWin` would stay busy.

### Qt dialogs (`Utils/PlatformUtils.qt.cpp`)

- **While a native panel is open, a timer must not create an `XWinQtBusy` or call `UpdateNow`.** On the Mac, alerts and file
  pickers run in AppKit's own loop, and timers go on in there. The end of an `XWinQtBusy` inside another one interrupts Qt's
  loop, which becomes `[NSApp stop:]` and closes the panel as if the user had cancelled. Timers that only `Refresh()` are fine.
  - It happens only below `XQt_Run()`, so a test without the main loop doesn't show it. `timerLeavesNativeDialogOpen` does.
  - A timer that shows an alert is safe: `RunDialog` has an `XWinQtLoop` only for the outermost dialog. The timers of the Gateway
    dialogs can show alerts; no way to have another native panel open at that moment is known.
- **The Mac's menus still work while a native panel is open**, and their commands would arrive. So `RunDialog` holds an `XWinQtLoop`, which refuses them.
- Qt puts the title of a `QFileDialog` in the title of the Mac panel, which macOS shows for saving but not for opening. So the
  prompt also becomes the panel's `message`. Qt has no function for that; `SetOpenPanelMessage` finds the panel.
- A Mac folder panel gives Qt a path with a `/` at the end; Qt's own dialog doesn't. We remove it.
- `QFileDialog` keeps its last folder in the settings of "QtProject", which **all Qt programs of the user share**. Tests that
  open one must put them back.
- **Between `XQt_Quit()` and the end of `XQt_Run()` no dialog can be shown**: `RunDialog` only logs it and the question counts as
  cancelled, so ask before you quit.
- **On the Mac no dialog of ours can be shown in a frame that AppKit asks for** (`displayLayer:`, inside a transaction commit). AppKit
  returns `NSModalResponseAbort` at once and logs, under `com.apple.AppKit`, `General`: "Suppressing invocation of -[NSAlert runModal].
  -[NSAlert runModal] cannot run inside a transaction begin/commit pair, or inside a transaction commit. Consider switching to an
  asynchronous equivalent." Frames that Qt starts itself don't have this problem, so it only happens now and then. Seen on macOS 27.2:

  | Dialog in such a frame | Without special care |
  |---|---|
  | Native alert or question | never shown, counts as cancelled |
  | Native file panel | the same, after half a second |
  | Qt's own dialog | never shown, and WED hangs: Qt begins a new modal session each time |
  | Native alert whose text has something like `<b>` | hangs too: Qt takes it for rich text and shows its own dialog |

  - So while `XWinQtBusy::drawing` is set, `DoUserAlert` uses `CFUserNotificationDisplayAlert`, whose window belongs to another process.
    The main thread waits in it: no timers and no drawing until the user answers.
  - Questions and file pickers count as cancelled then, with a line in the log. So never ask anything from `GLDraw`.
  - `XWinQtTest --gl-test dialogInSystemFrame:alert` makes AppKit ask for the frame.
- **`QApplication::activeWindow()` is null just after a dialog closes.** Get a dialog's parent from `XWinQtImpl::DialogParent()`;
  on Wayland a dialog without one can vanish behind the window that it blocks.
- On the Mac, the default button of an alert has the key Return only while the alert has the focus; before that its `keyEquivalent` is
  empty. Qt also gives Escape to a cancel button with another title than "Cancel", which AppKit doesn't.
- **A button of a native alert has one key.** If Cancel is the default, it has Return, and Escape and Cmd+. do nothing. So `ConfirmMessage` with `cancelIsDefault` uses Qt's
  own dialog, whose default button takes both (`harmlessDefaultTakesEscape`).
- `QDialog::reject()` doesn't end a native Mac picker by itself: AppKit's loop also has to be woken up.
- **On Linux the desktop shows its own file picker, through its portal over D-Bus** (decision 260). Without a portal it is Qt's own dialog.
  - `QFileDialog::exec()` waits for the portal's answer for ever, even if the portal has died, and `reject()` doesn't end it, only the signal `reject` of Qt's
    `QPlatformDialogHelper`. So `ExecFileDialog` watches the owner of the portal's name: another portal can take it over, and then it is never unregistered.
  - Qt listens for the portal's answer only after the portal has taken the call. One that fails at once has answered by then, so Qt misses it and waits for ever. KDE's does so if its backend is gone, also while WED is idle. `ExecFileDialog`
    listens from before the call. It then asks the portal which requests are still open, as the answer can be that to another one (a link to a help page), and ends the dialog if ours isn't, twice, a second apart. If the portal can't say, it asks again: an error says nothing about our request.
  - Qt asks for the portal's version at start-up and takes the answer in the event loop, so a picker before that would be Qt's own.
  - If the portal can't show its picker, Qt's own comes instead. The answer is like that to a user who closes the picker (2 for GTK's), so what ends within half a second counts as that.
  - `test_portal.cpp` has a portal of its own, on a D-Bus of its own. All other tests run without a portal (`headless.sh`) or with `AA_DontUseNativeDialogs`.

### HiDPI and scaling

**Panes, layout, mouse and zoomers use logical pixels; only OpenGL sees device pixels.** `GUI_PixelScale.h` converts.
- In WED and ObjView, don't call `glScissor`, `glViewport`, `glLineWidth`, `glPointSize` or `glLineStipple` directly: use
  `GUI_Scissor`, `GUI_Viewport` and so on. The first two take **edges** (left, bottom, right, top), not width and height,
  and round edges, so that adjacent panes meet at 1.25 or 1.5. Off-screen buffers are sized with `GUI_ToDevice` edges.
- **A 2D projection must use `GUI_Ortho`, not `glOrtho`**, wherever `GUI_Scissor` clips what is drawn. Otherwise the
  background shows as one-pixel lines between panes at fractional scales, for two reasons:
  - The viewport is a whole number of device pixels, but window size times scale need not be. `glOrtho(0, w, ...)` would
    stretch the drawing away from the scissor boxes. `GUI_Ortho` spans the size that the viewport really has.
  - When an edge lies on a pixel centre (101 at 1.5 = 151.5), OpenGL gives that pixel to the right or upper pane. So at
    fractional scales `GUI_Ortho` moves everything by 0.005 device pixel, and `GUI_ToDevice` rounds the moved edge. **The two
    belong together**: with the shift in the projection alone, other scales get gaps, such as 1.3, which as a float is a
    little less.
  - Whole scales have no shift and the same matrix as `glOrtho`. A 3D view that fills its own `GUI_Viewport` needs none of
    this, as viewport and scissor box have the same edges.
- What you read back from GL is in device pixels. Use `GUI_GetViewport`, and divide a saved `GL_LINE_WIDTH` by
  `GUI_GetPixelScale()` before giving it to `GUI_LineWidth`.
- The scale is one global. `GUI_Window::GLDraw` sets it each frame from `XWinGL::GetPixelScale()`; ObjView, which has no
  `GUI_Window`, sets it in `SetGLContextAndScale`. Outside a draw it is whatever the last window drawn had.
- Fonts have one atlas per scale. Glyph bitmaps and bearings are in device pixels, but **advances come from the logical
  size**: hinting rounds them to whole pixels, so advances measured at 2x and halved would change the layout.
- GL limits line widths (16 on Apple's Metal-based GL), so the widest WED lines (9 and 10) come out thinner than twice as
  wide at 2x.
- The only user-facing knob is the font-size preference. Images and table row
  heights are fixed in logical pixels.
- `XWin::GetRetinaBounds` is only for the log.

### XGrinder and ObjView (`XWinTools.qt.cpp`)

- `XWin::CreateMenu` and its family work on `QMenu` directly; an `xmenu` is the `QWidget *` of a menu or menu bar. WED's menus
  don't use them, and WED doesn't compile this file, which also has `GetMenuBar` and `DrawMenuBar`.
- **An empty menu bar takes up space in the window** where it isn't at the top of the screen, so ObjView doesn't make one.
- Closing a window only hides it. `XQt_QuitAfterLastWindow()` makes the program end with the last one; WED must not call it.
  Qt's own check never sees our windows close, so `XWinQtImpl::RequestClose` does it.
- **Texture ids must come from `glGenTextures`.** All windows share their textures with Qt itself, whose framebuffers have ids too.
- On the Mac both are bundles. XGrinder looks for `tools/` next to
  `XGrinder.app`, but for a bare program next to the *folder* it is in, as `GetApplicationPath()` gives that folder.

## Platform Matrix (quick reference)

All three use the same code. What still differs:

| Concern | macOS | Windows | Linux |
|---|---|---|---|
| Menu bar | one for all windows, at the top of the screen; app menu with About, Preferences, Quit | in each window | in each window, also if the desktop has a global one |
| Shortcuts | `gui_ControlFlag` is Command | go by key, see `XQt_Shortcut` | go by character |
| Up and Down in a text field of Qt | caret to the start or the end | nothing, the key goes on to the parent | as Windows |
| `ShortcutOverride` before a key press | sent by Qt's plugin, except for modifier keys, and keys during a composition. So not for `QWindowSystemInterface::handleKeyEvent` in a test: use `qt_handleKeyEvent` | sent by QtGui | sent by QtGui |
| Popups when another program gets the keyboard | closed by Qt's plugin first, then no window has the focus; `KeyboardTo` in `WEDQtTest` | close because no window has the focus | as Windows |
| Quit request from the system | `QEvent::Quit` | `commitDataRequest` | `commitDataRequest` (X11) |
| Alerts, file pickers | AppKit panels, in AppKit's loop | the system's | alerts are Qt's own, with the desktop's order of the buttons; file pickers are the desktop's, through its portal |
| Click outside a popup | only closes it | also counts as a click | only closes it |
| Copy instead of move in a drag | Option | Control | Control |
| Window position | known. `QMenuBar` makes the system's window of a hidden one, so `MoveTo` tells that its geometry too, or an old one comes back | known | X11: known. Wayland: unknown (`HasKnownPosition()`), the stored one is kept |
| Size set by the program | (not checked) | (not checked) | X11: KWin maximises a new window that is as large or as wide as the screen, and then refuses each size that the program sets. The widget has the new size at once and gets the old one back up to 0.3 s later. Wayland: see the punch list |
| Clipboard | – | `\r\n` in foreign text becomes `\n` | Wayland: only with the focus |
| OpenGL | the system's, without GLEW | GLEW | GLEW; EGL on both Wayland and X11 |
| Exception in `GLDraw` | ends the program | passes through Qt | passes through Qt |
| How Qt gets there | prebuilt by conan-center, needs macOS 14.4 | prebuilt for Release; Debug is compiled | compiled from source with EGL, Wayland and D-Bus |

## Who Uses What

From `cmake/*.cmake`:
- **WED** is the only target that compiles the `GUI_*` widgets, `GUI_Application`,
  `GUI_Window`, and `OGLE`. On Linux it links `egl::egl`.
  `cmake/WED.cmake` lists `src/GUI/mmenu` as an include directory, but that directory doesn't
  exist. It's a stale entry.
- **ObjView** and **XGrinder** use the `src/UI` layer directly (`XWin`, `XWinGL` for ObjView,
  `XGUIApp` / `XGrinderApp`) with its simple index-based `HandleMenuCmd` menus
  (`XWinTools.qt.cpp`). They also compile `GUI_Unicode.cpp`, and ObjView compiles `GUI_PixelScale.cpp`.
- **DSFTool** and **DDSTool** compile only `GUI_Unicode.cpp` (UTF-8/16/32 conversions).

A change to `XWin` affects ObjView and XGrinder as well as WED. A change to `GUI_Unicode`
affects every tool.

## Connections to Other Systems

- [wed-mcp.md](wed-mcp.md): uses a `GUI_Timer` as its main-thread queue, `GUI_Commander::IsDeferring` for its safe point, and the modal hooks in `Utils/PlatformUtils.h`.

- **Design rules** ([wed-design-principles.md](wed-design-principles.md)): the stated rules for new code and reviews that this subsystem's conventions should follow — command ownership, pointer vs ID, class vs interface casts, error handling, layering, per-doc prefs, platform reference.
- [wed-ui-panes.md](wed-ui-panes.md): WED windows, the document-window layout
  (dock panels, packer/stickies), and the library, hierarchy and properties panels.
- [wed-map-and-tce.md](wed-map-and-tce.md): map panes. Mouse capture, command deferral, and
  `PreCommandNotification` matter most for `WED_HandleToolBase` drags.
- [wed-core-services.md](wed-core-services.md): `WED_Application` (`GUI_Application`
  subclass, prefs broadcast, font size) and `WED_Document` (`GUI_Destroyable`).
- [wed-object-model.md](wed-object-model.md): model-change broadcasts arrive as
  `GUI_Broadcaster` messages, table content-resize messages kill in-progress edits, and the
  undo manager is a `GUI_MemoryHog`.
- [wed-import-export.md](wed-import-export.md): the import and upload dialogs, which are
  modal `WED_DocDialog`s.
- [wed-network-and-filecache.md](wed-network-and-filecache.md): downloads never call back, so
  timers that poll drive them all.
- [wed-validation.md](wed-validation.md): the list of problems is a modeless
  `WED_DocDialog`; export proceeds before the user has seen it.
- [utils-platform-and-files.md](utils-platform-and-files.md): `PlatformUtils`
  and the forced-include `XDefs.h` platform macros (`APL`/`IBM`/`LIN`).
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md): `BitmapUtils`/`TexUtils`,
  which `GUI_Resources` and `GUI_Fonts` use for PNG decoding and texture upload.

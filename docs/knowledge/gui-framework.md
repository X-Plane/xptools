# GUI Framework (GUI / UI / OGLE)

> Source: `src/GUI/`, `src/UI/` (XWin platform layer), `src/OGLE/` (text-edit engine)

WED's widget toolkit: a pane tree drawn with immediate-mode OpenGL on top of a thin
per-platform window layer (`XWin` / `XWinGL`: Cocoa on macOS, Win32 on Windows, FLTK on
Linux). Only WED links the `GUI_*` classes. Everything else that shows up in `cmake/*.cmake`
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
- **Window list** (`static set<GUI_Window*> sWindows` in `GUI_Window.cpp`, plus a separate
  `HWND→XWin*` map in `XWin.win.cpp`).

A `GUI_Window` is the root of its pane tree. Its commander parent is normally
`gApplication`, so the **app is the commander root for every window**. The exception is
`WED_MapPreviewWindow`, which passes `nullptr` and is its own root: commands and defers inside
it never reach the app.

### Mouse capture and the single-gesture rule

- `GUI_Window::ClickDown` stores whichever pane's `MouseDown` returned non-zero in
  `mMouseFocusPane[button]`. Drag, up, and timer-driven drags then go **only to that raw
  pointer**, wherever the mouse is. If that pane is deleted mid-gesture, the next drag or up
  dereferences freed memory. Nothing clears it except `ClickUp`.
- `ClickUp` with no focus pane silently eats the up-click. This is on purpose: Win32 DnD and
  popup menus swallow real ups, so synthetic ones get posted later.
- Only one button gesture at a time is enforced **below** GUI, in each `XWin` backend
  (`mInDrag` on Mac, `mDragging` on Win/Lin). A second button pressed during a gesture is
  dropped. GUI relies on this: `ClickDown` calls `GetRootForCommander()->BeginDefer()`, and
  `BeginDefer` has `DebugAssert(mDeferLevel < 1)`. The root is the app, shared by all
  windows. If you bypass the XWin rule, you trip the assert.
- `ClickUp` calls `SetTimerInterval(0.0)`, which kills the window's single `XWin` timer on
  every mouse-up. Don't use `XWin::SetTimerInterval` for your own purposes in a `GUI_Window`.
  Use a `GUI_Timer`.

### Commands and keys are deferred while any mouse button is down

Between `ClickDown` and `ClickUp`, the app-root commander has `mDeferLevel > 0`:
- `DispatchHandleCommand` queues the command and **returns 0** ("not handled"). The same goes
  for `DispatchKeyPress`, for every commander in the chain whose `ShouldDeferKeypress()` is
  true (the default). `WED_MapPreviewPane` and `WED_MapPreviewWindow` override it to false, so
  WASD works while you mouse-look.
- `EndDefer` replays the queue through `DispatchHandleCommand`/`DispatchKeyPress` on the root.
  The **focus at replay time** decides the target, not the focus when the key was pressed.
  `GUI_Window::ClickUp` calls the pane's `MouseUp` **before** `EndDefer`, so a replayed command
  runs after the tool has already committed its gesture.
- Why: a keyboard shortcut (e.g. delete, undo) fired in the middle of a map drag would run a
  second undoable operation inside the drag's operation. `GUI_Commander_Notifiable`
  (`RegisterNotifiable`) is only a backstop: `DispatchHandleCommand` checks the defer level
  *before* calling the notifiables, so `WED_HandleToolBase::PreCommandNotification` sees only
  commands that bypass the defer. See [wed-map-and-tce.md](wed-map-and-tce.md).
- A key handled by a non-deferring commander that nobody consumes is still queued at the end
  of `DispatchKeyPress`. Non-deferring handlers can therefore see the same key twice.

### Handlers can re-enter the event loop, and timers fire inside them

Each of these calls runs a **nested platform event loop** before it returns:
- `IsDragClick`:
  - Mac: `run_event_tracking_until_move_or_up`.
  - Win: `DragDetect`.
  - Linux: a hand-rolled `Fl::wait()` loop under `mBlockEvents`.
- `PopupMenu` / `PopupMenuDynamic` (`TrackPopupCommands`).
- `DoDragAndDrop`:
  - Mac: a modal `nextEventMatchingMask` loop.
  - Win: `DoDragDrop`.
  - Linux: `Fl::dnd()`.
  - Qt: `QDrag::exec`, in `XWin::StartDrag`.
- Mac modal windows: `runModalForWindow`, started with `dispatch_async` after the constructor
  returns.

Mac `GUI_Timer`s are added in `kCFRunLoopCommonModes`, Win `GUI_Timer`s are thread
`SetTimer(NULL,…)`, and FLTK timeouts run in any `Fl::wait()`. So **timer callbacks, including
the `GUI_Destroyable` reaper, can run inside your `MouseDown` while it waits in
`IsDragClick`**. "Async" destruction means "later on the main thread", not "after the current
handler returns". [Needs Runtime] to confirm the reaper actually fires inside each of these
loops on each platform.

Two more timer traps, both hit while building the MCP server ([wed-mcp.md](wed-mcp.md)):
- **Don't delete a `GUI_Timer` inside its own `TimerFired`.** On Linux, `GUI_Timer::timeout_cb` reads `me->mTimer`
  afterwards to re-arm, so that is a use-after-free.
- **Quitting from a timer callback on Mac:** `[NSApp stop:]` takes effect only after the run loop processes an
  event. `stop_app()` now posts an app-defined event so `GUI_Application::Quit` works from a timer. Win and Linux
  check `mDone` after every message or wait anyway.

These loops eat mouse-ups, so every backend has a **fake-up protocol**:
- `TrackPopupCommands` or the DnD code sets `mWantFakeUp`, and the XWin layer then issues
  `ClickUp` itself.
- On Windows, `GUI_Window::IsDragClick` and `DoDragAndDrop` `PostMessage` a synthetic
  `WM_LBUTTONUP`/`WM_RBUTTONUP`.
- On Linux the nested loop can deliver `FL_RELEASE` **re-entrantly** inside `ClickDown`. The
  `FL_PUSH` handler in `XWin.lin.cpp` has to check that `mDragging` is still set before it
  fakes an up, or `EndDefer` underflows. This was fixed twice in April 2026 (`fd30ca555`,
  `87cd91818`). Treat that block as fragile.
- Mac `mInDragOp` is tri-state (0/1/2). This fixed WED-566, where a mouse-down was re-dispatched
  inside a mouse-down after a drag session ended.

### Closing a window differs per platform

`XWin::Closed()` is called when the user clicks the close box. What "return true" does
depends on the platform:

| Platform | `Closed()` returns true → |
|---|---|
| Windows | `DefWindowProc` → `WM_CLOSE` → `GUI_Window::SubclassFunc` does **`delete me` synchronously** inside the message handler |
| macOS | `-[XWinCocoa close]` is overridden, doesn't call `super`, and deletes `mOwner` *after* NULLing it (a no-op). The C++ object is **not** deleted, and the native close appears not to happen. [Needs Runtime] |
| Linux | `window_cb` → `hide()` only |

The portable convention in WED: override `Closed()`, destroy yourself (`AsyncDestroy()`, or
`Hide()` for the reusable `WED_Settings`), and **return false**. `WED_DocumentWindow::Closed`
calls `TryClose()` and returns false. `WED_AptImportDialog::Closed` does `AsyncDestroy()` and
returns true. That's still safe on Windows because `~GUI_Destroyable` removes itself from the
dead list. `WED_GatewayImportDialog` and `WED_ValidateDialog` follow the convention.

With Qt, returning true only hides the window. A `GUI_Destroyable` window must call `AsyncDestroy()` itself, or it stays in
memory, still listening. `GUI_FormWindow::Closed()` does that for the Gateway export and metadata dialogs.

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
  `GUI_APP_MESSAGES` (2000). WED also uses addresses as IDs, e.g. `(intptr_t)&gFontSize` in
  `WED_Application.cpp`.

### Focus side effects

- `~GUI_Commander` calls `LoseFocus(1)`. That sets the parent's `mCmdFocus = NULL`
  **whether or not this commander was the one focused**, and keeps walking up while parents
  refuse focus. Destroying an unfocused child can therefore steal focus from its focused
  sibling.
- The `GUI_Window` constructor calls `FocusChain(1)`. Its own comment says "BEN SEZ: this is
  probably a bad idea". Any window you create, even hidden, becomes the app's key and command
  target until another window's `Activate` re-chains focus. `Activate(0)` does nothing, so focus
  stays with the last active window.
- `FocusChain` moves focus **without** calling `AcceptLoseFocus` on the old holder.
  `GUI_TextField` starts its caret-blink timer in `AcceptTakeFocus` and stops it in
  `AcceptLoseFocus`, so it can keep blinking after focus has left. That's why
  `WED_Settings::Closed` calls `TakeFocus()` first. `AcceptTakeFocus` is also a *query* that
  `LoseFocus` calls on each parent in turn. Side effects in it run more often than you'd think.

### Table editing lifetime (`GUI_Table` / `GUI_TextTable`)

- When a text edit begins, `GUI_TextTable::CreateEdit` creates a `GUI_TextField` as a child of
  the table and calls `mParent->TrapFocus()`. That adds the table to the **window root's
  `mTrap` set** (raw pointers). On every later mouse-down, the root first calls
  `TrapNotify` on trapped panes, **before** normal dispatch. `GUI_Table::TrapNotify` commits the
  edit (`KillEditing(true)` → `AcceptEdit` → an undoable model change) if the click is outside
  the table. So clicking elsewhere commits the edit before the clicked widget sees the click.
  Nothing removes a pane from `mTrap` except its own `TrapNotify` returning 0. Deleting a table
  while it is trapped leaves a dangling pointer for the next click. (On [the punch list](../bug-punch-list.md).)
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
  `GetCellTop(-1)` for empty tables. `GUI_SimpleTableGeometry` happens to.
- Row 0 is the **bottom** row, because Y is up. Providers flip the index, e.g.
  `WED_PropertyTable::FetchNth` uses `size - row - 1`.
- Double-click detection in `GUI_TextTable::CellMouseDown` uses **function-static** last-click
  state shared by every text table, with a threshold on `GetTimeNow()` (next item). With Qt only the last cell is kept, and
  `IsDoubleClickNow()` decides (below).

### `GUI_Pane::GetTimeNow` is a monotonic wall clock; keep it in a `double`

It returns seconds from `std::chrono::steady_clock`, whose origin is arbitrary (often boot time), so
only differences mean anything. Store it in a `double`: a `float` can't resolve 0.1 s after two
weeks of uptime. It drives text-table double-clicks (0.1 s), `WED_CreateToolBase` double-clicks
(0.2 s; both 0.5 s in native Mac builds) and the 3D preview's camera motion. Until December 2026 it was `clock()` on Mac and Windows,
which on the Mac is CPU time, so slow double-clicks counted there while WED was idle.

**With Qt neither uses the clock:** Qt says which press makes a double-click, by the times of the events and the settings of the system.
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
- `GUI_Splitter` uses only its first two children. The gap between them is the handle, and its
  width comes from the **image resource size** (`splitter_h.png` for vertical splits,
  `splitter_v.png` for horizontal, divided by 2). `GUI_Splitter::MouseDown` returns 1 for
  **any** click that reaches it. A child that declines a click (returns 0) starts a splitter
  drag.
- `GUI_Splitter::GetSplitPoint` isn't symmetric. Horizontal returns child 0's right edge,
  vertical returns child 1's bottom (split + gap). `AlignContentsAt(split)` treats the value as
  child 0's edge. `WED_DocumentWindow` saves the vertical `prop_split`/`prev_split` with
  `GetSplitPoint` and restores with `AlignContentsAt`, so those splitters should creep by the
  gap width on each save/reopen. On [the punch list](../bug-punch-list.md), high priority (Ben, 2026-09-25).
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
- **With Qt, `GLDraw` calls `mState.Init()` in every frame**, as Qt changes GL state in between. It binds texture 0 first:
  `Init` sets a texture filter, which would otherwise change whichever texture was bound last.
- **Don't assume that the window is framebuffer 0.** With Qt it is a framebuffer object, whose id may change. Save
  `GL_DRAW_FRAMEBUFFER_BINDING` before binding your own and go back to that; read from `GL_COLOR_ATTACHMENT0`, not
  `GL_BACK`, when it isn't 0. `WED_LibraryPreviewPane::begin3d` does this.
  It can also be one pixel smaller than `GUI_ToDevice` says (450 at 1.13), so limit what you read.
- The scissor box also clips what is drawn or blitted into your own framebuffer, still in the window's coordinates.
  `begin3d` leaves it on, so a preview pane away from the window's bottom left corner loses part of its picture. The layout
  code seems to put it in that corner. [Needs Runtime: the pane's real bounds]
- Fixed-function, compatibility-profile GL throughout (`glBegin`, `GL_LIGHTING`, `GL_FOG`,
  `glActiveTexture` for 4 units).
- One context per window, with resources shared:
  - Mac: `NSOpenGLContext shareContext:`.
  - Win: `wglShareLists`.
  - The share source is `*sWindows.begin()`, the **lowest-addressed** existing window, not the
    oldest.
  - On **Linux**, `glWidget::draw` reuses the first window's context object itself (not a share
    group), and `GUI_GraphState::Init` re-runs whenever `mCtxValid` is false. This is safe in
    practice because the first window is the `WED_StartWindow`, which is never closed (Ben,
    2026-09-25) — don't add code that destroys it.
  The font atlas textures and the `GUI_GetTextureResource` cache (a global name→texture map,
  never freed) depend on this sharing.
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

- Mac `GUI_Window::KeyPressed` maps **Command → `gui_ControlFlag`**.
  `GUI_Pane::GetModifiersNow` reports Control **or** Command as `gui_ControlFlag`.
  Control-click on Mac arrives as button 1 (right). Mac `GetModifiersNow` reads
  `[NSEvent modifierFlags]`, which is live hardware state, not the event being handled
  (contrary to the `GUI_Pane.h` comment).
- Linux keyboard mapping in `KeyPressed` covers only letters, digits, arrows, and a handful of
  navigation keys. Other virtual keys come through as 0.
- Mac DnD `DoDragAndDrop` always returns `gui_Drag_None`, while Windows returns the real
  effect. Never make the drag *source* act on the result. WED's own selection drag carries a
  dummy pointer, and the drop target does the move itself (`WED_DoDragSelection` in
  `WED_ToolUtils.cpp`).
- Native Linux DnD and clipboard are partial stubs. `GUI_DragData_Adapter::NthItemHasClipType`
  always returns true and `GetNthItemData` returns false, so any external drag looks like a WED
  selection drag. The clipboard handles plain text only, via a `Fl::paste` +
  `Fl::wait()`-until-`FL_KEYUP` loop.

### Menus

- Windows copies the first window's `HMENU` into each new non-modal, non-popup window when that
  window is created. It builds the accelerator table once, in `Run()` (`BuildAccels`). The class
  comment in `GUI_Application.h` warns that **menus must be complete before `Run()`**. Items
  added later never reach existing windows.
- Menu enable state and dispatch take different paths:
  - Enable state is computed from the **app root's** focus chain: Mac `MenuUpdateCB`, Win
    `EnableMenusWin`, Linux `update_menu_recursive`.
  - Picks are dispatched from the **receiving window**: Mac first-responder
    `GotCommandHack` (see the "MASSIVE HACK ALERT" in `XWin.mac.mm`; it's what makes menus
    work inside modal loops), Win `WM_COMMAND`, Linux `menu_cb`.
  - Because of the `FocusChain(1)` quirk above, these two paths can disagree.
- The Windows `GUI_Window` constructor subtracts 20 px from the first window's height to
  approximate the menu bar, which doesn't exist yet at that point.

### Layer violation

`GUI_TextTable.cpp` includes `WED_Sign_Editor.h`, `WED_Road_Selector.h`, `WED_Line_Selector.h`,
`WED_UIDefs.h`, and `WED_ToolUtils.h`. `GUI_FormWindow.cpp` and `GUI_FilterBar.cpp` include
`WED_Colors.h`. So `src/GUI` can't be built without WED. Popup cell editors (`gui_Cell_TaxiText`,
`gui_Cell_RoadType`, `gui_Cell_LineEnumSet`) are WED classes hosted in a full-window
`GUI_MouseCatcher` pane, and a click outside the editor broadcasts `GUI_MOUSE_OUTSIDE_BOUNDS`.

## Architecture

### Layers

```
WED_* windows/panes
  GUI_Window  : XWinGL, GUI_Pane, GUI_Commander   (src/GUI)
    XWinGL    : XWin                              (src/UI, per-platform .mm / .win.cpp / .lin.cpp)
      XWin    : NSWindow wrapper | HWND | Fl_Window (LIN: XWin *is* an Fl_Window)
GUI_Application : GUI_Commander   — owns the run loop, menus, gApplication singleton
```

- `XWin` turns native events into virtual callbacks: `ClickDown/Up/Drag/Move`, `MouseWheel`,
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
  (always asynchronous), `PopupMenu*`, `IsDragClick`, `DoDragAndDrop`, `GetMouseLocNow`,
  `IsKeyPressedNow`.

### Refresh and drawing

`Refresh()` walks up to the window and calls `XWin::ForceRefresh`. You can never draw
synchronously. On Linux, `ForceRefresh` goes through a one-shot FLTK idle callback, because
FLTK ignores `redraw()` calls made during a draw and FLTK < 1.3.6 drops timeouts added during
`Fl::flush` (see the comment in `XWin.lin.cpp`). Mac drag autoscroll is the one place that
draws synchronously: `GUI_Window::Timer` → `UpdateNow`, because the Mac drag manager blocks
update events.

### Modality is "modeless code flow"

The `xwin_style_modal` constructor returns immediately. Windows disables every other `HWND`,
Linux calls `set_modal()`, and Mac `dispatch_async`s a `runModalForWindow`, which `~XWin` stops.
Its `stopModal` ends the innermost modal loop, also if that is an alert and not the window's own.
WED's import/export dialogs are written as callbacks, not as linear "wait for answer" code.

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
- `GUI_Header` and `GUI_Side` follow the table's scroll by listening to it.
- `GUI_TextTable` is a `GUI_TableContent`, **not** a pane. It is also a commander and a
  broadcaster, and it asks a `GUI_TextTableProvider` for `GUI_CellContent` structs. Cell types
  in `GUI_CellContentType` include WED-specific ones (`gui_Cell_TaxiText`,
  `gui_Cell_RoadType`, `gui_Cell_LineEnumSet`).
- WED's property and hierarchy views implement the provider in `WED_PropertyTable`; see
  [wed-ui-panes.md](wed-ui-panes.md). The broadcast messages (`GUI_TABLE_*`,
  `GUI_SCROLL_CONTENT_SIZE_CHANGED`) are how content, table, scroller, header, and side stay in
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
- **Timers** (`GUI_Timer`): repeating timers. The implementation is a CFRunLoopTimer on Mac,
  a thread `SetTimer` on Windows (looked up through the static `sTimerMap`), and
  `Fl::add_timeout`/`repeat_timeout` on Linux.
  - On Mac, `Start(s)` passes `s` as the CF *absolute* fire date, so the first fire happens
    immediately. (On [the punch list](../bug-punch-list.md).)
  - Also on Mac, `Start(0)` has a zero interval, which CF treats as one-shot. Windows and Linux
    treat a zero interval as repeating as fast as possible.
  - `GUI_DestroyableTask` works either way because it re-`Start`s on every `AsyncDestroy`.
  - [Needs Runtime] to confirm the first-fire timing.
- **Memory** (`GUI_MemoryHog`): a `new_handler` hook. WED's undo manager releases memory
  through it.

### Qt start-up (`XQtApp.qt.h`, only with `WED_TOOLKIT=qt`)

The Qt version covers the whole platform layer: this section and the next five, [HiDPI](#hidpi-and-scaling), and
[XGrinder and ObjView](#xgrinder-and-objview-with-qt-xwintoolsqtcpp-only-with-wed_toolkitqt). Native is still the default.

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
- **The shared context may have no framebuffer.** On Linux (EGL, Wayland and X11) its offscreen surface has none, so drawing,
  clearing and reading pixels fail with GL error 1286 unless a framebuffer object is bound. Windows does not show this.
  Uploading textures and buffers is fine.
- `XQtGlew.qt.cpp` is separate because Qt's GL headers undo part of `glew.h` when both are in one file. It includes
  Conan's `<GL/glew.h>` (2.2), not the older `src/Utils/glew.h`: we link Conan's GLEW.

### Qt OpenGL windows (`XWinGL.qt.cpp`, only with `WED_TOOLKIT=qt`)

- `GLDraw` runs only from Qt's `paintGL`. `ForceRefresh` and `Update` just ask for a frame, and `SwapBuffer` does nothing.
- **Qt also paints inside a resize**, in its layout code and before the `XWin` knows its new size. That frame is only
  cleared, and a real one follows. The same goes for frames before the window is ready.
- A window has no context of its own until it is shown. `SetGLContext` uses the shared one until then, so constructors can
  load textures.
- Qt drops the current context at the very end of `~QWidget`, after `destroyed` was sent. So `XWinQtLast`, the first base
  class of `XWinQtImpl`, makes the shared one current again.
- **An event loop inside `GLDraw` leaves another context current**, as other windows are drawn or deleted in it. `~XWinQtBusy`
  goes back to the window being drawn, so every such loop needs an `XWinQtBusy`. Don't call `XQt_MakeSharedCurrent` after it while
  `XWinQtBusy::drawing` is set; `RunDialog` shows how.
- `UpdateNow` draws nothing while Qt takes the window for hidden, also on Wayland while the compositor is slow. The frame
  comes later.
- Qt may change the `glPixelStorei` alignment between frames, so `paintGL` sets both back to 1 before each `GLDraw`.
- `SetPixelScaleForTest` gives the window a real framebuffer of that scale.
- **On Wayland the first frame after a change of size still has the old size.** Qt resizes the EGL surface only after making it
  current, and Mesa has taken the buffer by then. Where Qt draws the title bar (GNOME, weston), a new window's first frame has no room for it. So
  `XWinQtGL` draws a second one after each show; `test/qt/title_bar.py` checks it. GNOME 42 (Ubuntu 22.04) also cuts the window to
  that first frame, so a document window that opens maximised is too small there. That is not solved.
- On the Mac an exception in `GLDraw` ends the program, as natively: it can't pass through Qt or AppKit.
- **On Wayland a held key may arrive as press and release at once** if the window accepts text input (`WA_InputMethodEnabled`, set by
  default): Plasma 6.8 then offers accents. `IsKeyPressedNow` is false right away, which broke "period" in the 3D preview. A window that uses held
  keys and has no text returns false from `XWin::HasTextInput`; it then has no input method.
- **Two clicks that arrive at the same moment don't open a table cell**, natively neither. A test that sends them without a pause, or a
  compositor that stalls, looks like a lost double-click.

### Qt timers, clipboard and drags (`GUI_Timer.qt.cpp`, `GUI_Clipboard.qt.cpp`, `XWin.qt.cpp`, only with `WED_TOOLKIT=qt`)

- A `GUI_Timer` may be deleted inside its own `TimerFired`. `Start(0)` repeats, and the first call comes after the interval.
- **The `GUI_Destroyable` reaper waits while `XWin::IsBusy()`**, so nothing is deleted under a gesture or a nested loop. It then
  tries every 0.05 s.
- Private clip types are `application/x-wed-` plus the name in lower case. The adapter has one item, as on Windows. Unlike
  native Linux, it knows a WED selection from other drags.
- **In a drag these types are hidden unless it began in this window** (`QDropEvent::source()`). The hierarchy moves *its own* selection
  when it sees `WED_Selection`, so a drag from a second WED or from another document moved the wrong objects. The clipboard doesn't
  hide them.
- **A drop may answer `gui_Drag_Copy` when only a move is allowed**: the hierarchy does, meaning "moved, nothing left to delete"
  (`GUI_Pane.h`). `DataDrag` makes that `Qt::TargetMoveAction`. For enter and move only allowed answers count.
- **A refused `DragEnter` gets no moves and no drop from Qt**, and WED refuses per pane. So `DataDrag` always accepts the enter,
  and the move that Qt sends right after it carries the real answer.
- **`GUI_Window::Timer` scrolls during a drag, but doesn't call `UpdateNow`** as it does natively: Qt paints during drags, and see
  the rule about native panels in `XWin.qt.h`.
- Qt keeps the mouse and key events of our own drag to itself. After `exec`, `StartDrag` ends the gesture itself (never by
  `mouseButtons()`, which is wrong on Wayland and Windows) and clears the key tracker.
- **Dropped files are taken only if the sender offers a copy.** If it offers only a move, Qt turns our `CopyAction` into a move, and the
  sender may delete files that we only opened.
- `TargetMoveAction` reaches only a sender in this program or on Windows. On X11 and Wayland another program hears a plain move, so a
  pane that takes foreign drags must not answer with a move that it did itself.
- On X11 under KWin's Xwayland, Escape doesn't cancel a drag: KWin keeps that key (others arrive), and the release then drops.
- QTest can start a real drag only on X11. `test/qt/drag_real_input.py` does it on Wayland, and says how to do it by hand elsewhere.
- On Windows, Qt turns `\r\n` in text from other programs into `\n`.
- **On Wayland only the focused program sees the clipboard**, and it gets it with the focus. Qt uses `wl_data_device`: 6.12 knows only
  `zwlr_data_control`, not `ext_data_control`, and uses it only if `QT_WAYLAND_USE_DATA_CONTROL=1`.
- **KWin 6.8 refuses a copy whose serial is older than that of the last copy**, and tells only the program that copied (`cancelled`). Qt
  sends the serial of the last key, click or pointer enter, or 0 if there was none. A user who copies always has a new one. A test program
  has one only if its window opens under the pointer, which depends on the screen size. KWin 5.24 ignores the serial, but silently drops
  a copy from a program without the focus. After hiding a window, Qt says for some ms that it is still active.

### Qt keyboard (`XQtKeys.qt.h`, only with `WED_TOOLKIT=qt`)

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
  come with 1 and 4, as on the Mac. The fields of a `GUI_FormWindow` refuse those; on Qt the form passes the two keys by VK.
- On Windows Qt reports a dead key (such as `´`) only together with the next key, and with both Shift keys held only the
  first press and the last release.

### Qt menus (`XMenuModel.h`, `XQtMenus.qt.h`, only with `WED_TOOLKIT=qt`)

`GUI_Menu` is an `XMenuModel *` here. `GUI_Application` owns the models and hands them to every window through
`XWin::SetMenuBarModel` when they change; windows copy them. Menu commands come back as `GUI_Window::MenuQuery` and `MenuPicked`,
on the window that has the menu. Dialogs and popup windows get only the shortcuts, except on the Mac.
- **A closed menu has no disabled items.** Qt ignores the shortcut of a disabled action, so items take their real state when the
  menu opens and are enabled again when it closes. Every pick and shortcut asks the owner again.
- **Two actions with one shortcut in a window block each other**; Qt only prints a warning. A Windows accelerator table
  runs the first one, and so do we: only the first gets the shortcut. It happens on French keyboards, where `[` and `5` are
  one key. Replaced menus lose their shortcuts at once, although they are deleted later.
- **On Windows a shortcut is a key, not a character**, as with `VkKeyScan` natively: `[` is AltGr+8 on a German keyboard, so
  "Move Up" is Ctrl+8 there. Given `Ctrl+[`, Qt would never fire it. `XQt_Shortcut` translates; the menu then shows Ctrl+8.
- Qt also accepts the keypad for shortcuts with digits and `/`; native Windows doesn't.
- An action toggles its own check mark when triggered. Only the state read when the menu opens counts.
- **A refused shortcut is dropped, also an arrow key.** As a plain Down it would select the next row of a table, and the next
  Delete would hit the wrong object. Only a window with `WantsRefusedArrows()` gets it in `KeyPressed`: the 3D preview, which
  moves slowly with Control and an arrow.
- **Qt reports a mouse pick and a shortcut in the same way.** It matters for those refused arrows, which go to
  `KeyPressed` only if it was the key. `XQtAction` in `XQtMenus.qt.cpp` notes the shortcut event; the Mac's menu bar should send none, so
  there it asks whether the arrow key is down (not yet tried on a Mac).
- **All windows share the items of the Mac's app menu**, About, Preferences and Quit. Qt gives them to the menu bar it set up last, also
  that of a hidden window such as the 3D preview. So `GUI_Window` sends these three commands to `gApplication`, whatever window they
  come from. It refuses Quit while `XWin::IsBusy()`.
- **An action gets its role only after it is in its menu.** Qt puts an item that has a role from the start straight into the app menu,
  without noting its menu bar (`QCocoaMenu::insertNative`). While a modal window is active, Qt enables only the items of that
  window's own bar, so Quit would be disabled.
- **Cmd+Q belongs to the app menu.** "Orthogonalize" has it too in WED's table, and natively AppKit takes it away there. Qt gives it to
  both, and AppKit then ran Orthogonalize, so `XQt_SetMenus` reserves it. The menu's other keys (Cmd+`,`, Cmd+H, Option+Cmd+H)
  aren't in WED's table; a test fails if one is added.
- **Remove a window's menu bar before making the next one.** On the Mac `QMainWindow::setMenuBar` detaches the window from whatever
  bar it has when it drops the old one, also from a new one that already has the window as its parent.
- **"Emoji & Symbols" and "Start Dictation" are off on the Mac** (`NSDisabled...MenuItem`, registered in `XQt_Init` and never saved).
  AppKit adds them to the Edit menu again each time Qt sets the menu bar. Ctrl+Cmd+Space belongs to that item, so it does nothing.
- **No commands while a popup menu, a drag or a dialog runs its loop** (`XWinQtLoop`). On the Mac shortcuts still reach the menu bar
  then. Don't test `XWin::IsBusy()` for this: it is also true in a plain mouse gesture, and commands given there must arrive, as
  `GUI_Commander` keeps them until the button is up.
- An open menu of the menu bar does count as busy (not on the Mac), but only after its items have been refreshed.
- **Hiding a window leaves its popup menu open in Qt**, with the loop still running. `XWinQtImpl` closes it.
- The content keeps its size when a menu bar appears; the window grows. Qt shows a new menu bar only later unless told to,
  and until then the layout leaves it out, so `XQt_SetMenus` shows it at once.
- A click outside closes a popup or menu. On Windows it then also counts as a click, as natively. On Linux it doesn't reach the
  window (tried on Wayland and X11). On the Mac it shouldn't either, but that has not been checked.
- **On Wayland Qt opens no popup or menu before the program has had real input**, and events from QTest don't count. A user can't
  notice, but a headless KWin 6 has no mouse: the tests need `test/qt/fake_pointer.c` there. KWin 5.24, as in CI, has one.
- The menu bar is always inside the window, except on the Mac (`setNativeMenuBar`). A global menu bar on a Linux desktop
  would tell us that a menu opens but not that it closes, and `XWin` would stay busy.

### Qt dialogs (`Utils/PlatformUtils.qt.cpp`, only with `WED_TOOLKIT=qt`)

- **While a native panel is open, a timer must not create an `XWinQtBusy` or call `UpdateNow`.** On the Mac, alerts and file
  pickers run in AppKit's own loop, and timers go on in there. The end of an `XWinQtBusy` inside another one interrupts Qt's
  loop, which becomes `[NSApp stop:]` and closes the panel as if the user had cancelled. Timers that only `Refresh()` are fine.
  - It happens only below `XQt_Run()`, so a test without the main loop doesn't show it. `timerLeavesNativeDialogOpen` does.
  - A timer that shows an alert is safe: `RunDialog` has an `XWinQtLoop` only for the outermost dialog. The timers of the Gateway
    dialogs can show alerts; no way to have another native panel open at that moment is known.
  - `GUI_Window::Timer` calls `UpdateNow` during a drag (`mInDrag`) only in native builds, not with Qt.
- **The Mac's menus still work while a native panel is open.** Natively nothing handles their commands then, as `menu_picked:` finds no
  target. With Qt they would arrive, so `RunDialog` holds an `XWinQtLoop`, which refuses them.
- Qt puts the title of a `QFileDialog` in the title of the Mac panel, which macOS shows for saving but not for opening. So the
  prompt also becomes the panel's `message`. Qt has no function for that; `SetOpenPanelMessage` finds the panel.
- A Mac folder panel gives Qt a path with a `/` at the end; the native code and Qt's own dialog don't. We remove it.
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
  empty, natively too. Qt also gives Escape to a cancel button with another title than "Cancel", which AppKit doesn't.
- `QDialog::reject()` doesn't end a native Mac picker by itself: AppKit's loop also has to be woken up.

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

The native toolkits still always draw at 1x:
- Mac: `XWinGL.mac.mm` sets `setWantsBestResolutionOpenGLSurface:NO`. Retina renders at 1×
  and the OS upscales it, so GUI units are points and GL pixels at the same time.
  `get_retina_backing()` / `XWin::GetRetinaBounds` exist only for logging and for
  `WED_LibraryPreviewPane` to decide on MSAA.
- Windows: no DPI-awareness manifest or API call turned up in `src/UI`, `src/WEDResources`, or
  the cmake files, so Windows bitmap-stretches WED on high-DPI monitors. Adding per-monitor DPI
  awareness is on [the punch list](../bug-punch-list.md) (Ben, 2026-09-25).
- Linux: no FLTK screen scaling is used.
- The only user-facing knob is the font-size preference. Images, splitter widths, and table row
  heights are fixed in pixels.

## Platform Matrix (quick reference)

| Concern | macOS (Cocoa) | Windows (Win32) | Linux (FLTK 1.3) |
|---|---|---|---|
| Event loop | `run_app()` (NSApp) | `GetMessage` + `TranslateAccelerator` | `Fl::wait()` until `mDone` |
| Close box, `Closed()` = true | no delete (see above) | synchronous `delete` | `hide()` |
| Drag detect | nested tracking loop | `DragDetect` + posted fake up | nested `Fl::wait` with `mBlockEvents` |
| DnD result to source | always none | real effect | none; stubbed data |
| GL sharing | shared context | `wglShareLists` | same context reused |
| Tooltips | `CalcHelpTip` from ObjC | Win32 tooltip control, `TTN_GETDISPINFOW` | `Fl_Tooltip` in `GUI_Window::handle` |

### XGrinder and ObjView with Qt (`XWinTools.qt.cpp`, only with `WED_TOOLKIT=qt`)

- `XWin::CreateMenu` and its family work on `QMenu` directly; an `xmenu` is the `QWidget *` of a menu or menu bar. WED's menus
  don't use them, and WED doesn't compile this file, which also has `GetMenuBar` and `DrawMenuBar`.
- **An empty menu bar takes up space in the window** where it isn't at the top of the screen, so ObjView doesn't make one.
- Closing a window only hides it. `XQt_QuitAfterLastWindow()` makes the program end with the last one; WED must not call it.
  Qt's own check never sees our windows close, so `XWinQtImpl::RequestClose` does it.
- **Texture ids must come from `glGenTextures`.** All windows share their textures with Qt itself, whose framebuffers have ids too.
- On the Mac both are bundles in Qt builds, and bare programs in native ones. XGrinder looks for `tools/` next to
  `XGrinder.app`, but for a bare program next to the *folder* it is in, as `GetApplicationPath()` gives that folder.

## Who Uses What

From `cmake/*.cmake`:
- **WED** is the only target that compiles the `GUI_*` widgets, `GUI_Application`,
  `GUI_Window`, and `OGLE`. On Linux it links `egl::egl`, and in native builds `fltk::fltk`
  (with `WED_TOOLKIT=qt` there is no FLTK).
  `cmake/WED.cmake` lists `src/GUI/mmenu` as an include directory, but that directory doesn't
  exist. It's a stale entry.
- **ObjView** and **XGrinder** use the `src/UI` layer directly (`XWin`, `XWinGL` for ObjView,
  `XGUIApp` / `XGrinderApp`) with its simple index-based `HandleMenuCmd` menus
  (`menuItemPicked:` on Mac, `XWinTools.qt.cpp` with Qt). They also compile `GUI_Unicode.cpp`, and ObjView compiles `GUI_PixelScale.cpp`.
- **DSFTool** and **DDSTool** compile only `GUI_Unicode.cpp` (UTF-8/16/32 conversions).

A change to `XWin` affects ObjView and XGrinder as well as WED. A change to `GUI_Unicode`
affects every tool.

## Connections to Other Systems

- [wed-mcp.md](wed-mcp.md): uses a `GUI_Timer` as its main-thread queue, `GUI_Commander::IsDeferring` for its safe point, and the modal hooks in `Utils/PlatformUtils.h`.

- **Design rules** ([wed-design-principles.md](wed-design-principles.md)): the stated rules for new code and reviews that this subsystem's conventions should follow — command ownership, pointer vs ID, class vs interface casts, error handling, layering, per-doc prefs, platform reference.
- [wed-ui-panes.md](wed-ui-panes.md): WED windows, the document-window layout
  (splitters/packer/stickies), property and hierarchy tables (`WED_PropertyTable` as the
  `GUI_TextTableProvider`).
- [wed-map-and-tce.md](wed-map-and-tce.md): map panes. Mouse capture, command deferral, and
  `PreCommandNotification` matter most for `WED_HandleToolBase` drags.
- [wed-core-services.md](wed-core-services.md): `WED_Application` (`GUI_Application`
  subclass, prefs broadcast, font size) and `WED_Document` (`GUI_Destroyable`).
- [wed-object-model.md](wed-object-model.md): model-change broadcasts arrive as
  `GUI_Broadcaster` messages, table content-resize messages kill in-progress edits, and the
  undo manager is a `GUI_MemoryHog`.
- [wed-import-export.md](wed-import-export.md): modal import/export dialogs (`AsyncDestroy`,
  `Closed()` conventions).
- [wed-network-and-filecache.md](wed-network-and-filecache.md): downloads never call back, so
  `GUI_Timer` polls drive them all; the upload dialog relies on `GUI_FormWindow::Reset` removing its buttons.
- [wed-validation.md](wed-validation.md): `WED_ValidateDialog` (`GUI_Window` + `GUI_TextTable`) is
  modal but returns at once, so export proceeds before the user has seen the list.
- [utils-platform-and-files.md](utils-platform-and-files.md): `PlatformUtils`, `ObjCUtils`,
  and the forced-include `XDefs.h` platform macros (`APL`/`IBM`/`LIN`).
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md): `BitmapUtils`/`TexUtils`,
  which `GUI_Resources` and `GUI_Fonts` use for PNG decoding and texture upload.

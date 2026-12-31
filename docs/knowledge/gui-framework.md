# GUI Framework (`src/GUI`)

> Source: `src/GUI/`, without its Qt files

The map, the 3D preview and the texture editor, which WED draws itself with OpenGL, are panes (`GUI_Pane`). The library preview draws with OpenGL too, but has no pane. This article is about them, about commands and
keyboard focus (`GUI_Commander`), messages, fonts, resources and prefs. Two others belong to it:
- [qt-window-layer.md](qt-window-layer.md): the windows under the panes (`XWin`, `XWinGL`), which are Qt 6 on all three systems, and all that is Qt: panels, menus, keys, dialogs, HiDPI.
- [qt-tests.md](qt-tests.md): the test programs, and the sanitizers.

All controls are Qt widgets. Up to December 2026 WED drew its tables, text fields, scrollbars and buttons itself, on Cocoa, Win32 and FLTK: that explains many an older commit.

## Things That Will Bite You

### Three trees, only one owns anything

- **Pane tree** (`GUI_Pane::mParent/mChildren`). This one owns. `~GUI_Pane` detaches from the
  parent and deletes every child. It first sets each child's `mParent = NULL`, so a child's
  destructor can't `Refresh()` or walk up any more.
- **Commander tree** (`GUI_Commander::mCmdParent/mCmdChildren`). This is keyboard and command
  focus, and it is a **separate tree from the pane tree**. It owns nothing. `~GUI_Commander` just
  NULLs its children's `mCmdParent`, so they become orphan roots.
- **Window list** (`static set<GUI_Window*> sWindows` in `GUI_Window.cpp`, plus a separate `sWindows` of `XWinQtImpl` in
  `XWin.qt.cpp`).

A `GUI_Window` is the root of its pane tree. Its commander parent is normally
`gApplication`, so the **app is the commander root for every window**. The exception is
`WED_MapPreviewWindow`, which passes `nullptr` and is its own root: commands and defers inside
it never reach the app.

### Mouse capture and the single-gesture rule

- `GUI_Window::ClickDown` stores whichever pane's `MouseDown` returned non-zero in
  `mMouseFocusPane[button]`. Drag and up then go **only to that raw
  pointer**, wherever the mouse is. If that pane is deleted mid-gesture, the next drag or up
  dereferences freed memory. Nothing clears it except `ClickUp`.
- `ClickUp` with no focus pane silently eats the up-click. This is on purpose: not every `MouseDown` returns non-zero.
- Only one button gesture at a time is enforced **below** GUI, in `XWinQtImpl`, over all windows. A second button pressed
  during a gesture is dropped. GUI relies on this: `ClickDown` calls `GetRootForCommander()->BeginDefer()`, and
  `BeginDefer` has `DebugAssert(mDeferLevel < 1)`. The root is the app, shared by all
  windows. If you bypass the XWin rule, you trip the assert.
- **Every `ClickDown` gets exactly one `ClickUp`**, and only after `ClickDown` or `ClickDrag` has returned, also if the
  release never arrives (popup, drag, another program, a window that is hidden or blocked). `XWinQtImpl::Finish` is the only place
  that calls it. For any popup of Qt, also one that opens by itself, `XWinQtAppFilter` ends the gesture after its `Show`, as Qt gives the release to the popup. It does so from the event loop, as commands that waited for the end run then. Don't add a "fake up" of your own.
- A `GUI_Window` doesn't use the timer of its `XWin`. For something of your own take a `GUI_Timer`.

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
- **All this counts only for clicks in the content of a `GUI_Window`**, not for the OpenGL areas in panels (texture editor, library preview). A press in a Qt panel never becomes a `ClickDown`, so nothing defers there, and
  `XWin::IsBusy()` is false too: a menu shortcut or an MCP job can run between press and release. So a panel must not keep an operation open while a
  button is down.
- A key handled by a non-deferring commander that nobody consumes is still queued at the end
  of `DispatchKeyPress`. Non-deferring handlers can therefore see the same key twice.

### Handlers can re-enter the event loop, and timers fire inside them

Each of these calls runs a **nested event loop** before it returns:
- Qt's own drags in the panels (`QTreeView::startDrag`), and, on Wayland, the user moving a panel.
- Alerts and file pickers (`RunDialog` in `PlatformUtils.qt.cpp`). On the Mac those are AppKit's own loop.

`GUI_Timer`s fire in all of them, so **a timer callback can run inside your `MouseDown` while it shows an alert**.
"Async" destruction means "later on the main thread", not "after the current handler returns". The `GUI_Destroyable` reaper
does wait while `XWin::IsBusy()`; a timer of your own that deletes an `XWin` or a pane must do the same.

The comment above `XWinQtImpl` in [`XWin.qt.h`](../../src/UI/XWin.qt.h) has the rules for code that runs such a loop (`XWinQtKeep`, `XWinQtBusy`, `XWinQtLoop`,
`LoseGrab`). Read it before you add one.

### Closing a window

`XWin::Closed()` is called when the user closes a window, and Qt's own close is always refused. If `Closed()` returns true, the
window is **only hidden**: nothing deletes the C++ object. So a `GUI_Destroyable` window must call `AsyncDestroy()` itself, or it
stays in memory, still listening.

The convention in WED: override `Closed()`, destroy yourself (`AsyncDestroy()`), and **return false**.
`WED_DocumentWindow::Closed` calls `TryClose()` and returns false.

- A close that comes while `XWin::IsBusy()` (a gesture, a popup, a drag, a dialog) waits for the end of that, and so does a quit.
  While `Closed()` runs, for example with a save question open, further requests do nothing. What Windows adds: the last point of
  [Platform input differences](qt-window-layer.md#platform-input-differences).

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
- Message IDs are bare `intptr_t`. GUI has none of its own; WED's start at `GUI_APP_MESSAGES` (2000, `GUI_Messages.h`).

### Focus side effects

- `~GUI_Commander` calls `LoseFocus()`. That sets the parent's `mCmdFocus = NULL`
  **whether or not this commander was the one focused**, and keeps walking up while parents
  refuse focus. Destroying an unfocused child can therefore steal focus from its focused
  sibling.
- The `GUI_Window` constructor calls `FocusChain()`. Its own comment says "BEN SEZ: this is
  probably a bad idea". Any window you create, even hidden, becomes the app's key and command
  target until another window's `Activate` re-chains focus. Nothing tells a window that it isn't active
  any more, so focus stays with the last active one.
- Nobody is asked before losing the focus, neither by `TakeFocus` nor by `FocusChain`. `AcceptTakeFocus` is also a *query* that
  `LoseFocus` calls on each parent in turn. Side effects in it run more often than you'd think.

### Double-clicks come from Qt; `GetTimeNow` is a monotonic wall clock

`GUI_Pane::GetTimeNow` returns seconds from `std::chrono::steady_clock`, whose origin is arbitrary (often boot time), so
only differences mean anything. Store it in a `double`: a `float` can't resolve 0.1 s after two
weeks of uptime. It drives the 3D preview's camera motion.

**Don't time clicks with it.** Qt says which press makes a double-click, by the times of the events and the settings of the system.
`GUI_Pane::IsDoubleClickNow(io_press)` passes that on (`XWin::IsDoubleClick`). It is true only inside the `ClickDown` for that press, and only in
the window that got it.
- Qt also counts a first press that the caller never got, such as one that only closed a popup. `io_press` is the number of the last press
  that the caller got, so **call it at every press, before other conditions**. `XWinQtImpl::Press` sorts out those that no pane got.
- Of three quick clicks only the second is a double-click. A press that moved further than Qt's distance can't begin one.
- The clicks of the MCP server don't pass through Qt, so `GUI_Window::SynthMouse` has a rule of its own, with `GUI_DoubleClickTime()`.
- `QTest::mouseClick` twice is never a double-click, as it moves Qt's clock on. Use `mouseDClick`, or give both a short delay.

### Layout traps

- **Sticky edges are fractions, not flags** (`GUI_Pane::ParentResized`): 1 means "follow my side", 0 "follow the opposite side". Both panes of WED that set them
  have 1 for all four. The in-code comment "We no-op on NO bits" is **false**: with `(0,*,0,*)` the pane collapses on resize.
- No pane of WED has a sibling today. If one gets some: hit-testing includes all four edges, so neighbours overlap by one pixel, and the mouse goes through the
  children **last-to-first**, so the last one added is on top, as in drawing.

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
- `glScissor`, `glViewport`, `glOrtho` and `glLineWidth` have replacements that know the scale of the screen, see [HiDPI](qt-window-layer.md#hidpi-and-scaling).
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

For `GUI_MeasureRange` and `GUI_FontDrawScaled`, which take begin and end, use `s.data(), s.data()+s.size()` (`1a90750cd`). Text is UTF-8: step through it with
`UTF8_next` and `UTF8_decode` (`GUI_Unicode.h`).

## Architecture

### Layers

```
WED_* windows/panes
  GUI_Window  : XWinGL, GUI_Pane, GUI_Commander   (src/GUI)
    XWinGL    : XWin                              (src/UI, *.qt.cpp)
      XWin    : owns an XWinQtImpl, a QMainWindow whose central widget is the content (XWinGL: a QOpenGLWidget)
  WED_StartWindow : XWin, GUI_Commander         (its content is a tree of Qt widgets)
GUI_Application : GUI_Commander   — owns the run loop, menus, gApplication singleton
```

- What a window without panes has to do itself: [Windows made of Qt widgets](qt-window-layer.md#windows-made-of-qt-widgets-xwinsetwidget).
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
  (always asynchronous), `GetMouseLocNow`,
  `IsKeyPressedNow`.

### Refresh and drawing

`Refresh()` walks up to the window and calls `XWin::ForceRefresh`. You can never draw
synchronously, except with `UpdateNow`, which has rules of its own: see
[Qt OpenGL windows](qt-window-layer.md#qt-opengl-windows-xwinglqtcpp) and [Qt dialogs](qt-window-layer.md#qt-dialogs-utilsplatformutilsqtcpp).

### Text

- `GUI_Fonts`: FreeType rasterizes `sans.ttf` (a GUI resource) at 72 dpi into one growable
  1024-wide alpha atlas per font id (`font_UI_Basic`, `font_UI_Small`), with a gamma tweak
  (`FONT_GAMMA`), and per pixel scale (see [HiDPI](qt-window-layer.md#hidpi-and-scaling)).
- `GUI_SetFontSizes` rebuilds both fonts and deletes their textures, so a GL context must be
  current. WED calls it from the FontSize pref (clamped 10–18) in `WED_Document` and
  `WED_SettingsDialog`.
- All strings are UTF-8, and the key path is UTF-32 (`GUI_Unicode`).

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
  [Qt timers, clipboard and drags](qt-window-layer.md#qt-timers-clipboard-and-drags-gui_timerqtcpp-gui_clipboardqtcpp-xwinqtcpp).
- **Memory** (`GUI_MemoryHog`): a `new_handler` hook. WED's undo manager releases memory
  through it.

## Who Uses What

From `cmake/*.cmake`:
- **WED** is the only target that compiles the panes, `GUI_Application`
  and `GUI_Window`. On Linux it links `egl::egl`.
- **ObjView** and **XGrinder** use the `src/UI` layer directly (`XWin`, `XWinGL` for ObjView,
  `XGUIApp` / `XGrinderApp`) with its simple index-based `HandleMenuCmd` menus
  (`XWinTools.qt.cpp`). They also compile `GUI_Unicode.cpp`, and ObjView compiles `GUI_PixelScale.cpp`.
- **DSFTool** and **DDSTool** compile only `GUI_Unicode.cpp` (UTF-8/16/32 conversions).

A change to `XWin` affects ObjView and XGrinder as well as WED. A change to `GUI_Unicode`
affects every tool.

## Connections to Other Systems

- [wed-mcp.md](wed-mcp.md): uses a `GUI_Timer` as its main-thread queue, `GUI_Commander::IsDeferring` for its safe point, and the modal hooks in `Utils/PlatformUtils.h`.

- **Design rules** ([wed-design-principles.md](wed-design-principles.md)): the stated rules for new code and reviews that this subsystem's conventions should follow — command ownership, pointer vs ID, class vs interface casts, error handling, layering, per-doc prefs, platform reference.
- [qt-window-layer.md](qt-window-layer.md): the windows, and what of Qt reaches panes and commanders. [qt-tests.md](qt-tests.md): how both are tested.
- [wed-ui-panes.md](wed-ui-panes.md): WED's windows, how menu commands get to their handlers.
- [wed-map-and-tce.md](wed-map-and-tce.md): map panes. Mouse capture, command deferral, and
  `PreCommandNotification` matter most for `WED_HandleToolBase` drags.
- [wed-core-services.md](wed-core-services.md): `WED_Application` (`GUI_Application`
  subclass, prefs broadcast, font size) and `WED_Document` (`GUI_Destroyable`).
- [wed-object-model.md](wed-object-model.md): model-change broadcasts arrive as
  `GUI_Broadcaster` messages, and the
  undo manager is a `GUI_MemoryHog`.
- [utils-platform-and-files.md](utils-platform-and-files.md): `PlatformUtils`
  and the forced-include `XDefs.h` platform macros (`APL`/`IBM`/`LIN`).
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md): `BitmapUtils`/`TexUtils`,
  which `GUI_Resources` and `GUI_Fonts` use for PNG decoding and texture upload.

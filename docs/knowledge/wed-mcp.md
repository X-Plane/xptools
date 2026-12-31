# WED MCP Server

> Source: `src/WEDMCP/` · hooks in `Utils/PlatformUtils.*`, `GUI/GUI_Prefs.cpp`, `WEDCore/WED_AppMain.cpp`

An in-process [MCP](https://modelcontextprotocol.io) server so agents can drive WED for automated testing:
run menu commands, dump the document as JSON, inject fixtures, edit properties and the selection.
Modelled on X-Plane's MCP (`~/code/design`, `docs/knowledge/web-server.md` there). It starts only when
WED is launched with `--mcp` or `--mcp_port=N` (default port 8087, next to X-Plane's 8086). It is
compiled into every build, Release included.

## Things That Will Bite You

### Threading and the safe point

- **HTTP threads never touch WED.** cpp-httplib runs each request on a pool thread. `tools/call` becomes a
  `WED_MCPJob` that the HTTP thread waits on. `WED_MCPServer` is a `GUI_Timer` (10 ms) that runs jobs on the main
  thread **one at a time**, and only at a safe point:
  - no job is in flight;
  - we're not inside a handler, because timers fire inside nested event loops;
  - `gApplication->IsDeferring()` is false, i.e. no mouse button is down;
  - `XWin::IsBusy()` is false, i.e. no popup, drag or dialog runs its own event loop;
  - no open document has `WED_UndoMgr::IsCommandOpen()`.
- **A job that can't start within 10 s is cancelled** and the agent gets `busy`. Cancellation happens under the job
  lock, so a job never runs after the agent has been told it didn't. Once a job starts it runs to completion.
- **Async tools** (e.g. `close_document`, which waits for `AsyncDestroy`) finish later through `WED_MCP_RunLater`.
  That runs a continuation on each server tick. The job stays "current" and holds the queue until it replies.
- **A job goes on for two ticks after the tool's reply** (`SETTLE_TICKS`), and only then the agent gets the result. WED does
  some things only from the event loop, such as saving a typed value when the selection changes, or opening the file picker of a
  property, and they can ask something. That is the tool's question too. So each call takes about 20 ms longer than its tool.

### Transport and lifecycle

- **cpp-httplib's default socket option is `SO_REUSEPORT`.** With it, a second WED can bind the same port, and the
  kernel then load-balances requests between the two processes. That produced impossible test results
  ("shutting_down" from a WED that wasn't quitting). `WED_MCPServer::Start` replaces the socket options:
  `SO_REUSEADDR` on POSIX, `SO_EXCLUSIVEADDRUSE` on Windows.
- **If the bind fails, WED exits with code 2**, logs to stderr, and writes no prefs. It shows no alert, because no
  tool is running that could answer it, and a modal would hang a script.
- **Origin check.** Any request with an `Origin` header gets 403, as only browsers send one. So no web page can use the server, neither one from this computer nor one with
  DNS rebinding. Claude Code sends none (seen with 2.1.358), and `wed_mcp.py` neither (decision 460). The server sends no CORS headers. X-Plane's MCP sends `*` and doesn't check Origin; don't copy that.
- **Protocol.** Streamable HTTP with plain JSON responses: no SSE, no sessions.
  - `GET /mcp` → 405, `DELETE` → 200.
  - `initialize` echoes the client's version if it is one we accept.
  - All server state is main-thread only, except the tool table, which is immutable after construction.

### Modals are answered automatically, but only those of tools (`WED_MCPHeadless`)

- `gPlatformModalHooks` (`Utils/PlatformUtils.h`) redirects `DoUserAlert`, `ConfirmMessage`, `DoSaveDiscardDialog` and
  both file pickers. Each dialog is logged and reported in the tool result as an extra
  `alerts: [...]` text item.
- **The hooks are there only while a job is current:** from the start of its tool until the result is delivered, continuations included. A person can use the
  same WED by hand, and sees all other dialogs as in any WED. They take no answer that an agent has queued: a "discard" would lose the person's work.
  - While such a dialog is open, tools get `busy` after 10 s, and `ping` answers.
  - **The question to save or discard is answered only while code of the tool is on the stack,** its handler or a continuation. All tools that close something ask it there. A job is also current while WED is in its event loop,
    at least 20 ms after each reply, and a person can close a window just then: that shows the dialog, and the answer stays queued. So a new tool must not leave a close to the event loop.
  - Other questions that a person causes in that time are still answered automatically.
  - A person can also close the document that a tool still works on. A continuation has to look whether it is open (`is_open` in `WED_MCPToolsMap.cpp`).
    Not in a gesture of the tool `mouse`: from its press to its release a close waits, as with the real mouse (`XWin::HoldBusy`).
    The press comes one tick after the tool's handler. If a menu, a drag or a dialog of the person has begun by then, the gesture waits for its end, and after 10 s gives up with `busy`. A `lat`/`lon` becomes a pixel only after that, as the person can have moved the map.
  - If a tool opens a window that asks something later, after a click of the user, that is the user's.
  - A new tool that causes something more than two ticks later has to stay current until then: `WED_MCP_RunLater`.
- **Nobody answers what WED asks between jobs.** Two cases can block a run without a person: `--package` with a package that asks something (a backup, a
  newer version), so use `open_package`; and an assert that fails in a timer or while WED draws.
- **Defaults never destroy work:**
  - alert → OK
  - confirm → cancel
  - save/discard → cancel
  - file picker → cancel
- Agents queue specific answers with `set_dialog_answers`. `close_document` pushes its own save/discard answer to the
  **front** of that queue.
- **An answer goes to the next question of its kind,** whatever that asks. The role ("proceed", "option") fits any question, the
  label only its own; another label counts as cancel. So for the import of exported files queue "Yes", not "proceed": a package with
  `earth.wed.bak.xml` and no `earth.wed.xml` asks "Open backup" (proceed), "Start empty" (option) or cancel first. For its import
  queue "Start empty", then "Yes". Without an answer it doesn't open, and the message of `open_failed` has the question. The questions and answers are in the tool result.
- **WED's own non-OS dialog windows are not intercepted.** That covers the imports, the metadata update,
  the results of a validation and the Gateway dialogs, all of them Qt dialogs. Tools must avoid code paths that open them: nothing answers them. The
  alerts, questions and file pickers that they open are answered only if that is while a job is current; after a click of a person they are the person's. The results of a validation
  (`execute_command` with `wed_Validate` or an export) are modeless and block nothing.

### Undo discipline

- **Every document mutation over MCP happens inside exactly one undoable command, selection included.**
  - Tools that edit directly (`inject_fixture`, `set_properties`, `set_selection`) open `"MCP: ..."` themselves and
    abort on any error, so a failed call changes nothing.
  - `execute_command` lets the menu handler own its command.
  - **A value of a wrong type inside an argument makes jsoncpp throw** (`asInt` of a string; the schema check sees only the outer types). `WED_MCPServer::RunTool` catches that, for handlers and continuations: it drops
    the continuations, so a gesture releases its button, aborts a command that the tool has opened, and answers `invalid_argument` with jsoncpp's text. Other state that a tool changes before it reads an argument stays changed,
    so read the arguments first. Nothing else is caught: after a failed assert WED ends, as in a menu command (decision 461). Test: `test_errors.py`.
  - `FinishJob` checks after every tool that no command was left open. And right after the handler of a tool marked `read_only`
    WED checks that no `WED_Archive::CacheKey()` has changed. Not later: while a tool waits, a person can edit or close a document. Both are DEV asserts plus `E/MCP` log lines.
- **`WED_Runway::PropEditCallback` splits the command.** When a runway rename changes the runway enum, it calls
  `CommitCommand` and then `StartCommand("Smart Runway Rename")` in the middle of the caller's command.
  - What you see: `set_properties` renaming a runway can leave two undo steps.
  - If nothing references the runway, the second step is empty and is dropped.
  - Properties applied *after* the name, in jsoncpp's alphabetical key order (`hierarchy.name` comes before
    `runway.*`), land in the "Smart Runway Rename" step.
  - Tests should undo back to a recorded stack depth, not count steps.
- **`WED_Airport::AddMetaDataKey` doesn't call `StateChanged`** (see [the punch list](../bug-punch-list.md)).
  `inject_fixture` calls `StateChanged()` on the airport before adding metadata.

### The JSON schema reads raw property items, not IPropertyObject

- `WED_MCPDocJson` iterates `WED_PropertyHelper::mItems` directly, calls `GetProperty`/`SetProperty` on each item,
  and keys everything by `GetXmlName()` + `"."` + `GetXmlAttrName()`, the persisted names. It does **not** go through
  `GetNthProperty`. Entities override that to show a UI view: synthetic rows, dictionary filtering, and
  `WED_Runway`/`WED_Airport` remapping. Reading items directly is the same model as loading `earth.wed.xml`.
- **Skipped:** `WED_TypeField`, which has no XML storage but whose "XML name" still decodes as `"Class"`, and items
  whose `GetPropertyInfo` says `synthetic`.
- **Units:** `WED_PropDoubleTextMeters` converts to feet when `gIsFeet` is set. Dump and inject force
  `gIsFeet = 0` for their duration (the `meters_please` guard), so values are always meters.
- **Enums** are written as `ENUM_Desc` strings, as in the XML. Enum ints are assigned at runtime and are
  meaningless outside the session. One without a name (-1, as from a newer version) is `null`, and can't be injected.
- **Non-property state lives in `extra`:**
  - `WED_Airport` meta_data and `WED_AirportChain` closed are both dumped and injectable.
  - `WED_KeyObjects` choices are private and not dumped.
  - `WED_Root`, `WED_Select` and `WED_KeyObjects` can't be injected.
- **The root and its children ("world", "selection", "choices") keep their names:** `set_properties` refuses another one with `not_possible`, as WED finds them by it.
  For the same reason `set_selection` and the `parent_id` of `inject_fixture` take only what is in the world, or the world itself (`is_in_world`).
- **Save + reopen is not bit-exact for doubles.** `WED_PropDoubleText::WantsAttribute` has a hand-rolled fast parser
  that can be one ulp off (-70.99 → -70.99000000000001). Use `dump_document file_precision:true`, which rounds to the
  item's persisted `decimals`, to compare across a save.
- **`ids:false`** replaces IDs with `ref`s (`o1`, `o2`, ... in preorder), so two dumps of the same tree compare equal
  and the dump can be fed back to `inject_fixture`. Sources that point outside the dumped subtree stay numeric IDs.

### Commands and documents

- **Commands are addressed by enum name**, via `WED_MCPCommandNames.cpp`. Their numbers shift with `HAS_GATEWAY`,
  `ROAD_EDITING` and `GATEWAY_IMPORT_FEATURES`.
  - The table is hand-copied from `GUI_Menus.h` / `WED_Menus.h` with the same `#if` guards, leaving out the
    `wed_AddMetaDataBegin/End` markers.
  - DEV builds assert at startup that the `wed_*` values are contiguous and end at `wed_ESRIUses`. **Adding a menu
    command means adding it here too.**
- **`execute_command` calls `FocusChain()` on the target document window first**, then dispatches from
  `gApplication`. That is what makes a command go to the right document when WED isn't frontmost. When launched
  from a terminal, no window is "active", so `WED_MCP_FindDocument` falls back to the only open document and
  otherwise asks for `doc`.
- **Documents die asynchronously.** `TryClose` → `AsyncDestroy`, and the document leaves the
  `WED_StartWindow::sDocs` list only on `msg_DocumentDestroyed`, a later loop pass. `close_document` replies only
  once the document is gone.
- **A user can have typed something without Return.** `close_document` and `export_pack` save that first (`WED_DocumentWindow::EndEdits`), `close_document` before it looks at `if_dirty`. `validate` and `export_apt` are read-only, so they take the document as it is, and the typing goes on. `typing` in their answers, and in each summary of a document (`get_state` has it too), says that something typed isn't in the document yet. After the tools that change
  objects or the selection the panels save it themselves, as a step after that of the tool. A new tool that saves the document or writes its package has to call `EndEdits`, and then isn't read-only. `mouse` does it before a click or drag on the map: as a user's own click there, it also closes an open set or list and takes what is chosen so far.
  Qt saves at the click only in the active window, so in another one the new object had the old value of the option that the agent had just typed (test: `typedOptionIsUsed`).
- **Opening a package goes through `WED_StartWindow::OpenPackage`**, which keeps the list of open documents
  (`sDocs`, `IsOpen`). Don't construct `WED_Document` / `WED_DocumentWindow` directly.
  It first ends an open rename, and fails if that name is refused.

### Screenshots and synthetic input (`WED_MCPToolsMap`)

- **Two coordinate systems.**
  - Agents see window pixels with a **top-left** origin, as in screenshots.
  - Panes, events and `WED_Map`'s pixel space use GL coordinates with a **bottom-left** origin (`WED_Map::SetBounds` →
    `SetPixelBounds`, so `LLToPixel` returns window GL coordinates).
  - Convert with `img_y = win_h - gl_y`, where the window size comes from its *pane* bounds.
  - `GUI_Window` inherits `GetBounds` from both `XWin` and `GUI_Pane`, so cast to `GUI_Pane*`.
- **Each screenshot is made by `XWin::GrabWindow`.** `region: "window"` (or `"map"`, the same area) is cut out of it: the map with the buttons on it. The tools and their options are only in `"full"`.
  - Not for the start window, which has no OpenGL: `window: "start"` is always the whole window from `GrabWindow` (see `full`), and `region` other than `map` changes nothing.
    `mouse` and `key` can't reach it; use `open_package`, `new_package` and `execute_command`.
  - The answer is there at once, also for a minimized window, and shows the document as it is now (test: `agentSeesMinimizedWindow`; not tried on Windows and the Mac). A hidden window gets the error `window_hidden`.
  - On a Mac without a graphics card (`GL_RENDERER` "Apple Software Renderer", as in CI) the first picture or two of a new window can have nothing but the background. Take another one. Not seen anywhere else, and
    not yet tried on a real Mac.
  - Screenshots are always in window points. Where the framebuffer has more pixels, the capture is averaged down, so
    a one-pixel detail at 2x doesn't show.
- **`region: "full"` is the whole window**, with its menu bar, the strips and the docked panels: `XWin::GrabWindow`, which is
  Qt's `QWidget::grab()`.
  - For the OpenGL area, `grab()` calls `paintGL` and so `GLDraw` at once, inside the job, and copies its framebuffer. There is no waiting
    for a frame. Afterwards the shared context has to be made current again, as `frameSwapped` doesn't come.
  - Not in the picture: floating panels (windows of their own), open menus and popups, tooltips, title bars, and dialogs.
- **Three spaces:** *image* pixels, *window* pixels (the OpenGL area, "canvas") and *full* pixels. `canvas_rect` in the result is the place of the
  canvas in full pixels.
  - full pixel = image pixel × `scale` of the result. `scale` comes from `max_width` only: a window of 1400 at the default 1280 gives an image of 700
    and a scale of 2. Pass `max_width: 0` to click what you see.
  - A full pixel is a window point on every screen. With a display scale of 2 the picture has the same size as with 1 and is averaged down, so
    clicks need no other numbers.
- **A widget on the map gets the mouse in both spaces** if the first point is on it (`XWin::IsContentAt`): the four tilt buttons, not what lies between them. A drag can't begin there. A `lat`/`lon` point always goes to the map. Test: `agentClicksRoundTheMap`.
- **The mouse with `space: "full"`** inside `canvas_rect` is the same as with window pixels, for all actions. If any point is outside
  of it, the whole gesture goes through `XWin::MousePanel`, which sends a move to the first point, the press, a move to each further point and the release to the window's
  `QWindow`. Qt then finds the widget, moves the focus and so ends an open edit in a panel, as for a real click.
  - This needs the window to be active (`active` in `get_state`), as Qt only moves the focus then. In a window behind another one the click
    arrives, but an open edit stays open.
  - The reply comes one server tick later, as Qt lays out the window from the event loop.
  - Works for: rows and triangles of the library and the hierarchy, the hierarchy's locks and eyes, the search fields, the strip's buttons, a panel's own buttons, the map's tools, and options of a tool that are a check box or a field. What opens a list, several choices or a sign does nothing or is refused: use `set_tool`.
  - **In the picture of the library preview, drags and the right button work too:** left turns the object, right changes its size. The rule is
    the widget at the first point: a `QOpenGLWidget` other than the canvas, as no menu and no drag and drop can start there. All events are
    sent at once, one move per point: `steps` has no effect, and `events` in the reply is the number of points + 1.
    On Windows Qt opens context menus at the release, for the widget there: a right drag that ends on a panel's title or the search field opens
    its menu, and then no click in a panel works until it is closed. So end it in the picture.
  - `not_possible`, and nothing is clicked: a right click or a drag that starts anywhere else in a panel; a drag from the canvas into a panel;
    a move, or a point with `lat`/`lon`, together with a point outside the canvas; the menu bar; the box with the libraries; a `QToolButton` with a menu;
    any click outside the canvas while a popup or a dialog that blocks the window is open. A popup or a drag runs its own event loop on some
    systems, and the call would hang in it, or run WED's code inside. **A new kind of widget in a panel that opens a popup must be added to `OpensPopup` in `XWinPanels.qt.cpp`,**
    which holds for `mouse` and `key`. **A table or tree whose cells open one has to ask `XWin::IsSynthetic()`,** as no widget is there before the click.
  - **In the table of properties** a click or key opens the field of a text or number, and a click changes a check box. A choice, a set, a line, a road, a sign or a file opens nothing
    (`IsForPeople` in `WED_PropertyDelegate.qt.cpp`): the cell becomes the current one, and `handled` is false for a letter or `return` there. Use `set_properties` for these. A sign whose code can't be read is a text.
  - The tabs above the table can be clicked. One that is out of view has a command: `wed_MapSelection`, `wed_MapPavement`, `wed_MapATC`, `wed_MapLights`, `wed_Map3D`, `wed_MapExclusions`, `wed_MapTexture`.
  - **The texture editor takes drags** as the picture of the library preview does. Its boxes with a list are refused.
  - So neither a drag in the hierarchy nor its context menu is possible. To move objects there, use `wed_MoveFirst`, `wed_MovePrev`, `wed_MoveNext` and `wed_MoveLast`.
  - A floating panel can't be clicked. `wed_RestorePanes` docks it again.
  - Two clicks never make a double-click there: Qt decides that before the point where these events start.
- **`key` goes where a real key would go** (`XWin::KeyPanel`): to the Qt widget in a panel that has the window's focus, else to WED's own pane, the map. So after a click in a panel "m" doesn't pick the Marquee tool any more, until a click on the canvas.
  - The hierarchy has all of its keys: arrows, letters that jump to a name, `delete`, `f2` (`return` on the Mac) for a name. Not for that of a taxi sign, whose editor is a popup: use `set_properties` (`HierarchyView::edit`). One whose code can't be read is a text here too.
  - **Shortcuts of the menus work there too,** as Qt looks for them before it sends a key on: `ctrl` and "z" is Undo. Not on the canvas. `execute_command` works everywhere.
    By Qt's source they work on the Mac too (`correctActionContext` in `qshortcut_widgets.cpp`); not tried.
    Qt runs the shortcut of the **active** window, whichever document `doc` names. So a key with `ctrl` is refused if the document isn't the active window (a floating panel of it counts too),
    also while WED isn't in front at all. Look at `active` in `get_state`. That includes `ctrl` and "a" in a text field: `home`, then `end` with `shift` selects the text without it.
  - After a key with modifiers `QGuiApplication::keyboardModifiers()` keeps them until the next real key or click: Qt notes them with the shortcut, and no event that a program can send takes them back.
    Nothing in WED asks it. Use the modifiers of the event.
  - `not_possible`, and nothing is typed: a letter with `alt`, as it can open a menu, and then the server would be `busy` until somebody closes it, and with `ctrl` it is AltGr, which types; the box with the libraries; an open popup or modal dialog.
  - The reply comes one server tick later, as Qt saves a typed name from the event loop. If the key has closed the document, only `handled` is in it.
  - `tab` on the map goes on to the panels, as a real one does if no tool has a use for it.
  - `handled` is false if no widget has accepted the key. A text field never accepts `return`, although that saves the name.
- **Mouse gestures go through `GUI_Window::SynthMouse`**, which calls the real `ClickDown/Drag/Up/Move` with client
  coordinates, so `BeginDefer`/`EndDefer`, mouse capture and tool dispatch behave exactly as for real events.
  - Qt doesn't see these clicks, so a synthetic press first gives the canvas Qt's focus (`XWin::FocusContent`). Without that, the focus stays in a
    panel that was clicked before, the next click there moves nothing, and an edit in there stays open.
  - The tool sends **one event per server tick** and holds the job queue until the up.
  - **Each press needs its release, however the tool ends** (`synth_gesture` releases in its destructor). `ClickDown` calls `BeginDefer`, and until `ClickUp` all commands of all packages, Save too, only wait in a queue.
    Those that a person has given meanwhile run at the release. A Ctrl+W among them asks the person, not the agent's queued answers.
  - A drag is interpolated (`steps`), because tools react to motion.
  - While a synthetic gesture is under way, `GUI_Window::GetMouseLocNow` returns the synthetic position.
- **Modifiers:** every map tool reads them through `GUI_Pane::GetModifiersNow`, which `SetModifiersOverride`
  replaces. It is global, so during a gesture it also masks the real keyboard.
- **Key presses must carry `gui_DownFlag`.** The create tools (`WED_CreateToolBase::HandleToolKeyPress`: Return to
  finish, Escape, Delete) ignore anything that isn't a down. The `key` tool sends the down event only, like real keys:
  no platform passes a key-up to `KeyPressed`.
- **Create tools commit only on emit.** Points clicked with a create tool are tool state, not document state: no
  undo step appears until Return (or a double-click) emits the object. Leftover points from an earlier gesture carry
  over into the next one, so press Escape first to be safe. If a panel has the focus, the first one only leads to the map (or closes an editor there), so press it twice.
- **`GUI_Window::SynthMouse` detects double-clicks itself**, as Qt doesn't see these clicks. Two of them within 3 pixels
  and the system's double-click time (usually 0.4 to 0.5 s) count as a double-click in a create
  tool, and that emits the shape. Wait between clicks that must not. A third quick click isn't a
  double-click again.
- **Picking a tool:** `WED_MapPane::SetCurrentTool`, the same as clicking the button. Tool settings are the tool's `WED_PropertyHelper` items, keyed by
  display name. They aren't document state, so changing them opens no command.
  - `set_tool` first saves what is half typed in an option, so that `props` win. It replies one server tick later, when the bar has the new options, so that the next screenshot shows them.

### Validation and export (`WED_MCPToolsExport`)

- **All three tools call WED's own validation with `skipErrorDialog=true`** and pass the new `out_msgs` parameter of
  `WED_ValidateApt`. The list of problems isn't an OS modal, so the headless hooks can't catch it; the only way to
  keep it closed is not to open it. `pane` is NULL on this path.
  See [wed-validation.md](wed-validation.md).
- **Validation doesn't change the document** (only the results dialog selects things), so `validate` is marked
  read-only and DEV verifies that. It still writes `validation_report.txt` into the package, as WED always does.
- **Codes are reported by name** via `WED_MCPValidateNames.cpp`, generated from `validate_error_t`. The numbers shift
  whenever the enum changes. A `static_assert` checks the table's count against `warn_viewpoint_mislocated`, the last
  code; if a new code goes last, update the assert too.
- **`export_pack` is `WED_DoExportPack` itself**, now with pass-through `skipErrorDialog` / `out_msgs` parameters and a
  `bool` return. That keeps the Gateway `MarkUndo` → heuristics → `UndoToMark` flow and the problem-object selection
  identical to the menu command.
  - It returns false for two reasons: `validation_failed`, nothing was exported, and `export_failed`, the export gave up and the package isn't complete. The messages tell which:
    only the first has errors.
  - "Written" and "deleted" files are a before/after diff of the package folder by mtime and size.
- **`export_apt` is the three lines of `WED_DoExportApt`** (validate, then `WED_AptExport`), minus the file dialog.
- **A `target` argument applies for the one call only** (the `target_override` RAII guard), per design rule 9. Pass
  `target: "gateway"` to see Gateway rules without flipping the document's target. Validating against the gateway
  target reads CIFP data (`ReadCIFP`).

### Isolation flags (`WED_AppMain.cpp`)

- `--prefs=<file>` → `GUI_Prefs_SetFileOverride`: all prefs reads and writes go to that file.
- `--xsystem=<path>` → the X-Plane folder for this run only. It's never written back, even without `--prefs`.
- A scratch X-Plane folder only needs `Custom Scenery/` and `Resources/default scenery/`. With no packages at all,
  the document constructor's "importable apt.dat?" scan used to index past the package list. That off-by-one in
  `WED_Document::WED_Document` is now fixed.
- `--cache=<folder>` → downloads are kept in `<folder>/wed_file_cache`, not in the user's cache. Without a folder WED says so and ends, with exit code 2 under
  `--mcp`.
- **With `--mcp`, `--mcp_port`, `--prefs` or `--xsystem` WED uploads only to this computer** (`WED_UploadRefusal` in `WED_GatewayExport`), so to a
  Gateway of your own with `--gateway_api_url=http://127.0.0.1:<port>/`. Such an upload takes no proxy and follows no redirect. It still reads from the real one if that option is missing.
- **To try the Gateway without a network:** `launch()` in `test/mcp/wed_mcp.py` puts a runway file (CIFP) into the scratch cache and gives an address where nobody listens. The list of metadata (CSV) and the
  runway file have fixed addresses that no option changes, so they must be in the cache before WED starts: `<cache>/wed_file_cache/scenery_packs/airport_metadata.csv`, with a `.cache_object_info` file beside it.
  Set the proxy variables to a closed port, and `no_proxy=127.0.0.1`. The windows themselves are tested in `WEDQtTest` against `test/qt/FakeGateway.h`, which makes up its airports and records each upload.

## Architecture

| File | Role |
|---|---|
| `WED_MCPServer` | httplib listener, JSON-RPC envelope, argument-schema check (flat: known keys, required, top-level types, string enums), job queue, safe point, postconditions |
| `WED_MCPTools` | `WED_MCPCall` (reply once), tool table type, `WED_MCP_FindDocument`, argument helpers, `WED_MCP_RunLater` |
| `WED_MCPToolsApp` | state, packages, open/new/close, list/execute commands, alerts and dialog answers, logs |
| `WED_MCPToolsDoc` | dump_document, inject_fixture, set_properties, set_selection, search_library |
| `WED_MCPToolsMap` | capture_screenshot, get/set_viewport, list_tools, set_tool, mouse, key |
| `WED_MCPToolsExport` | validate, export_apt, export_pack |
| `WED_MCPValidateNames` | `validate_error_t` code ↔ name table |
| `WED_MCPDocJson` | document ↔ JSON (dump and inject share the schema) |
| `WED_MCPHeadless` | modal hooks and the alert log |
| `WED_MCPCommandNames` | command name ↔ enum table |

Tool results are `content:[{type:"text", text:<json>}]`, with `isError:true` and
`{error:<stable code>, message, ...}` on failure. Errors carry what's needed to fix the next call without another
lookup, e.g. `unknown_property` lists `valid` keys and `invalid_enum_value` lists the valid strings.

## Recipes

- **Add a tool:** write a handler `void f(WED_MCPCall&, const Json::Value& args)` and push a `WED_MCPTool` in the
  group's `WED_MCP_Register*Tools`.
  - The schema is JSON text and is parsed at startup; a bad schema asserts.
  - Mark `read_only` honestly, because DEV checks it. It means only that no document changes. A tool that can replace a file is `destructive` too, and clients then aren't told that it is read-only (`readOnlyHint`).
    The hints are for a tool, not for a call, so that holds for `capture_screenshot` without a `path` too.
  - Write the file at a `path` with `WED_MCP_WriteFile`: a full disk can show only when the file is closed.
  - If the tool edits a document, open one command, commit on success and abort on error.
  - Reply exactly once, or use `WED_MCP_RunLater` if the reply has to wait.
- **Run it:** `WED --mcp --prefs=/tmp/t.prefs --xsystem=/tmp/xp`, then point the client at
  `http://127.0.0.1:8087/mcp`. The repo's `.mcp.json` does this for Claude Code. See "Connecting from Claude Code"
  below.
  - `test/mcp/` has a Python client (`wed_mcp.py`, including `launch()` for a scratch X-Plane folder) and
    end-to-end tests: `test_phase1.py` (documents), `test_phase2.py` (map and input), `test_phase3.py`
    (validation and export) and `test_errors.py` (what the server refuses). Each takes the path to a WED executable. `launch()` starts WED on the port in
    `WED_MCP_URL` (default 8087) and refuses to go on if another WED answers there.
    Its scratch folder stays in the system's temporary folder. `test/qt/headless.sh` deletes it at the end of the run, unless `KEEP=1`.
- **Compare two builds:** `test/mcp/test_parity.py <WED> --out DIR` drives `test/mcp/parity_package` through every map
  tool, property edits, undo/redo, save, reopen, validation and export, and records the document after each step.
  `compare_parity.py REF NEW` then lists every difference.
  - Coordinates set by a mouse step may differ by 1.5 pixels; everything else must match exactly, including dialogs
    and the `doc/*` prefs. Window and layout prefs are only printed.
  - It also fails if either run had a problem, or if degrees per pixel differ by more than a factor 1.3, since that
    would loosen the tolerance. So keep the window near the fixture's 1750x900. At that width the height limits the zoom, with the
    library panel open or closed. On a screen with less than about 1560 points in width, close the panel first.
  - `compare_parity.py --self-test DIR` checks the comparison itself.
  - Text results of the last builds without Qt are in `test/mcp/baseline/<platform>`; Linux is for information only.
    They were recorded with a window 1400 wide. They still fit: the map then shows 1.05 times as many degrees per pixel.
  - A new map tool has to be added to `TOOLS` in `test_parity.py`; it reports tools it doesn't cover.

## Connecting from Claude Code

The agent launches WED; the procedure is in CLAUDE.md. What goes wrong:

- **Use `127.0.0.1`, not `localhost`, in the URL.** The server binds IPv4 loopback only. Node (and so Claude Code)
  often resolves `localhost` to `::1` first, and gets connection refused.
- **The server has to be up when the client connects.** Claude Code connects to HTTP MCP servers at session start.
  If WED isn't running yet, the `WED` server shows as failed and its tools are missing until the user runs `/mcp`
  to reconnect. The agent can't reconnect on its own, so either start WED before the session, or fall back to
  `test/mcp/wed_mcp.py`. That is the same JSON-RPC over plain HTTP, callable from Bash, with the same tool names and
  arguments.
- **Quitting or restarting WED drops the connection the same way.** The server keeps no session, so reconnecting
  just works.
- **The project `.mcp.json` asks each user to approve the server once** (Claude Code's trust prompt for project MCP
  servers).
- **Output size.**
  - Claude Code truncates or refuses MCP results over about 25k tokens by default (`MAX_MCP_OUTPUT_TOKENS`).
  - A full `dump_document` of a real airport is far bigger. Use `path` (then read the file with jq or grep),
    `root_id` or `max_depth`.
  - `list_commands` without a `filter` is also sizeable.
  - Screenshots default to 1280 px wide; `region: "map"` and a smaller `max_width` save more.
- **Time.** Tool calls block the HTTP request until WED finishes. A big `export_pack` or a Gateway `validate` that
  fetches CIFP data can take a while, so if the client times out, raise its tool timeout (`MCP_TOOL_TIMEOUT` in
  Claude Code). The server's own cap is 300 s for a started job and 10 s to reach a safe point (then `busy`).
- **One WED per port.** A second `--mcp` instance on the same port exits with code 2 rather than sharing it. To run
  several WEDs, give each its own `--mcp_port` and a matching `.mcp.json` entry.

## Connections to Other Systems

- Undo, commands, IDs and dirtiness → [wed-object-model.md](wed-object-model.md). Design rule 1 (outermost command
  owns undo) → [wed-design-principles.md](wed-design-principles.md).
- Property items, persisted names and enums → [wed-entities.md](wed-entities.md),
  [wed-core-services.md](wed-core-services.md).
- Menu dispatch and focus chain → [wed-ui-panes.md](wed-ui-panes.md), [gui-framework.md](gui-framework.md).
- What takes its clicks and keys in the panels → [qt-window-layer.md](qt-window-layer.md); the other tests of WED → [qt-tests.md](qt-tests.md).
- Map tools, handles and the drag state machine the mouse tool drives → [wed-map-and-tce.md](wed-map-and-tce.md).
- Library search → [wed-core-services.md](wed-core-services.md).

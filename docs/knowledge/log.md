# Knowledge Base Log

> Append-only chronological record of all compilation, update, and lint actions.
> Format: `date | action | subsystem: details`
> Quick lookup: `grep "2026-09-25" docs/knowledge/log.md`

2026-09-25 | setup | Knowledge base created (schema adapted from ~/code/design/docs/knowledge). WED_Architecture.md removed — it mixed verified facts with unverified claims (SQLite archive, WED_PROPERTY_* macros, factory table in WED_Entity.cpp); nothing was carried over without re-checking source.
2026-09-25 | ingest | DSF: src/DSF/README.txt moved to raw/dsf-library-readme.txt
2026-09-25 | compile | WEDCore (archive, undo, XML) + WEDEntities bases + Interfaces IResolver/IOperation → wed-object-model.md
2026-09-25 | compile | WEDCore services (app lifecycle, packages, library, resources, textures, prefs, enums) → wed-core-services.md
2026-09-25 | compile | WEDCore validation → wed-validation.md
2026-09-25 | compile | WEDEntities + Interfaces (IGIS, IPropertyObject, …) + property helpers → wed-entities.md
2026-09-25 | compile | WEDMap + WEDTCE → wed-map-and-tce.md
2026-09-25 | compile | WEDWindows + WEDProperties + WEDLibrary → wed-ui-panes.md
2026-09-25 | compile | WEDImportExport + XESCore AptIO → wed-import-export.md
2026-09-25 | compile | WEDFileCache + WEDNetwork + Network → wed-network-and-filecache.md
2026-09-25 | compile | GUI + UI + OGLE → gui-framework.md
2026-09-25 | compile | DSF + DSFTools (raw: raw/dsf-library-readme.txt, src/DSFTools/README.dsf2text) → dsf-library-and-dsftool.md
2026-09-25 | compile | Utils bitmap/texture + XPTools/DDSTool (raw: src/XPTools/README.DDSTool) → bitmap-texture-and-ddstool.md
2026-09-25 | compile | Utils geometry + libtess2 → utils-geometry.md
2026-09-25 | compile | Utils platform/files + Obj → utils-platform-and-files.md
2026-09-25 | lint | Cross-article reconciliation: bidirectional links, overlapping-topic contradictions
2026-09-25 | triage | Maintainer interview: Save/.bak logic confirmed real bug (punch list, high); Gateway-upload stale-DSF deletion → needs runtime verification (punch list)
2026-09-25 | triage | Maintainer interview round 2 (answered 'verify'; verified from source): Revert bare throw; and metadata-CSV null deref → punch list high; ImportSpecificVersion NULL g and pack-export dangling problem_children → punch list low
2026-09-25 | triage | Maintainer interview round 3: CIFP-skip on download failure = accepted policy; post-validation Gateway heuristics = by design; DSF export precedence bug + iso3166 table errors → punch list low
2026-09-25 | triage | Maintainer interview round 4: metadata AddMetaDataKey/EditMetaDataKey missing StateChanged → punch list high
2026-09-25 | triage | Maintainer: xml_compatibility policy = bump on every format change (code-review item); audit since 2.5 → punch list high
2026-09-25 | triage | Maintainer round 5: unknown-enum save crash → high; block XP-folder change with docs open, DSF polygon-pool best-fit, DSF import zero-length sides → punch list (low)
2026-09-25 | triage | Maintainer: keep WEDNetwork; cmake omission may be an oversight — check with author (punch list, needs verification)
2026-09-25 | triage | Maintainer: XP12 treats all DDS as sRGB, ignores DDSCAPS_COMPLEX gamma hint — not a bug
2026-09-25 | triage | Maintainer: no stale cache fallback (policy); upload stall timeout → low; README.dsf2text fixes → high; CA certs unknown → verify
2026-09-25 | triage | Maintainer: validation dup checks, lost 'Cancel Export' label, non-gating results dialog, has_dsf() omissions → punch list (low)
2026-09-25 | triage | Maintainer: jetway style codes 0 light_solid,1 light_glass,2 dark_solid,3 dark_glass; ImportJetway fallback table wrong → punch list high
2026-09-25 | triage | Maintainer: string-spacing import decode + ortho stale regen → punch list high; legacy row 15 for misc/all ramps is deliberate
2026-09-25 | triage | Maintainer: ResourceMgr purge = bug; EXPORT break = bug; Rescan self-compare, GetDem/miss caching, TexMgr flags key, GetFac realloc → punch list low
2026-09-25 | triage | Maintainer: splitter creep → high; Mac close box, clock(), mTrap, Mac timers, Windows DPI → low; Linux GL context reuse safe (start window permanent)
2026-09-25 | triage | Maintainer bulk round: main-thread waits, 4 DSFLib/DSFTool bugs, 7 image/DDS bugs → high; truncated-cache, slippy stall, cooling hang, Kpix → low
2026-09-25 | triage | Maintainer bulk round 2: 10 high (Polygon2cleaner, is_near, 7z non-ASCII, Linux mmap, GISEdge OOB, handle-tool open op, SlippyMap leak, prefs atoi, runway-marking break, import-prompt loop), 6 low
2026-09-25 | triage | Maintainer: Revert undoable = intended; Upgrade Art/EdgePavement = planned; AbortCommand redraw, preview commander → punch list low. Checked XP source: ATC flows first-match in file order; control textures bottom-row OK, index formula wrong → punch list
2026-09-25 | triage | Maintainer: move all earth math to WGS84 (punch list); antimeridian unsupported; TIFF premultiplied = bug; remove --quilt
2026-09-25 | triage | Maintainer: NPOT preview padding intended; unpaved_runways group, library filter mismatch → punch list; TryClose AsyncDestroy leftover → cleanup
2026-09-25 | triage | Maintainer: modal-in-command mechanism confirmed; DSF fixtures → automate; delete CarbonMemMap.h, MemIStreamBuf.h, WED_GroupCommands.cpp.better, WED_TerraserverLayer; keep ObjUtils.cpp in WED
2026-09-25 | triage | Maintainer: wire up WEDTCE dead handlers → punch list low
2026-09-25 | ingest | raw/ben-design-principles-2026-09-25.md (the maintainer's answers on 10 design questions) → wed-design-principles.md; back-links added; principle violations (export-target leak, GUI→WED includes, WED_GIS* casts) → punch list
2026-09-29 | compile | WEDMCP (new MCP server, Phases 0-1) → wed-mcp.md; back-links in wed-object-model, wed-ui-panes (menu-command recipe step), gui-framework (timer self-delete, NSApp stop from timer); wed-design-principles rule 1 gains "all mutations incl. selection are undoable" (the maintainer)
2026-09-29 | fix | WED_Document ctor apt.dat-scan off-by-one (started at CountCustomPackages, skipped 0) found via MCP tests with an empty X-System folder; stop_app() posts a wake event so Quit works from timers
2026-09-29 | update | wed-mcp.md: Phase 2 (screenshots, viewport, map tools, synthetic mouse/key) - coordinate systems, capture-before-swap, key down flag, create-tool emit, clock() double-click; back-link from wed-map-and-tce
2026-09-29 | update | wed-mcp.md: Phase 3 (validate, export_apt, export_pack); wed-validation.md recipe step for MCP code names; fixed WED_ValidateApt fclose(NULL) → removed from punch list
2026-09-29 | update | wed-mcp.md: "Connecting from Claude Code" (127.0.0.1 not localhost, connect-at-startup and /mcp, output-size and timeout limits); CLAUDE.md agent launch procedure
2026-12-23 | fix | GetTimeNow is a monotonic wall clock (double) on every platform; MCP key tool sends the down event only → gui-framework.md, wed-mcp.md; punch-list entry reduced to the shared click state
2026-12-23 | update | wed-mcp.md: comparing two builds with test_parity.py/compare_parity.py; launch() takes the port from WED_MCP_URL
2026-12-23 | update | wed-mcp.md: what makes compare_parity.py fail (dialogs, doc/* prefs, problems, map scale); launch() checks which WED answers
2026-12-23 | update | dsf-library-and-dsftool.md: the out-of-bounds read makes the dsf2text HEIGHTS line random (seen on Windows: 196x -1.0, 4x other values in 200 runs); punch-list entry extended; compare_parity.py ignores its values
2026-12-23 | update | Qt as an optional toolkit: TOOLKIT_QT, WED_TOOLKIT and build_qt in utils-platform-and-files.md; FLTK is native Linux only → gui-framework.md; Building.md, CLAUDE.md
2026-12-23 | update | gui-framework.md: logical vs device pixels, GUI_PixelScale, one font atlas per scale with advances from the logical size; wed-mcp.md: captures are averaged down to window points
2026-12-23 | update | gui-framework.md: Qt start-up (XQtApp): current GL context after frames, quitting, shutdown order; XWinQtTest → utils-platform-and-files.md, Building.md
2026-12-23 | update | gui-framework.md: the shared GL context has no framebuffer on Linux; XQtGlew.qt.cpp; quit requests while the app is being asked
2026-12-23 | update | gui-framework.md: Qt keyboard (XQtKeys): Shift and Qt keys, physical keys in the tracker, live modifiers, characters of Home and End
2026-12-23 | update | Punch list: random skid marks on runways, stray texture on untextured objects, forest previews that differ per run → wed-map-and-tce.md, bitmap-texture-and-ddstool.md
2026-12-23 | update | gui-framework.md: 2D projections go through GUI_Ortho, or the background shows between panes at fractional scales
2026-12-23 | update | gui-framework.md: Qt menus (XMenuModel, XQtMenus): items are disabled only while their menu is open, shortcuts by key on Windows, ambiguous shortcuts
2026-12-23 | update | gui-framework.md: Qt OpenGL windows (XWinGL.qt.cpp), window framebuffer that isn't 0, GL state set up again in every frame, scissor box in the 3D preview; wed-ui-panes.md: context in the preview constructor; WEDQtTest → Building.md, utils-platform-and-files.md
2026-12-23 | update | gui-framework.md: Qt keyboard: releases arrive several times, keys that share a VK on Windows, the layout's key without Shift, Home and End in form windows
2026-12-23 | update | gui-framework.md: Qt menus in XWin and GUI_Application, popup menus, no commands in nested loops, pick or shortcut, content size with a menu bar
2026-12-23 | update | gui-framework.md: Qt OpenGL windows: context after an event loop inside GLDraw, UpdateNow of a hidden window
2026-12-23 | update | gui-framework.md: Qt timers, clipboard and drags; double-click times with Qt → wed-mcp.md too
2026-12-23 | update | gui-framework.md: Qt dialogs: no XWinQtBusy or UpdateNow from a timer while a native panel is open, prompt of Mac open panels, shared Qt settings; PlatformUtils.qt.cpp → utils-platform-and-files.md, wed-mcp.md
2026-12-23 | update | Punch list: the default name apt.dat is never shown in the save dialog
2026-12-23 | update | gui-framework.md: keys of the buttons in Mac alerts
2026-12-24 | update | gui-framework.md: Qt drags: private types only from our own drags, drops that call a move a copy, Escape under Xwayland (corrected), real-input test
2026-12-23 | update | gui-framework.md: Qt dialogs: no dialogs between XQt_Quit and the end of the loop; the parent of a dialog that follows another
2026-12-24 | update | gui-framework.md: XGrinder and ObjView with Qt (menus by index, quitting with the last window, texture ids, bundles and tools/); GetApplicationPath without a bundle → utils-platform-and-files.md
2026-12-24 | update | gui-framework.md: Qt menus on the Mac: shared app menu items go to gApplication, roles after adding, Cmd+Q reserved, no commands while a dialog is open; wed-ui-panes.md: CanHandleCommand of the 3D preview (punch-list entry is native only now)
2026-12-24 | fix | Qt programs on Windows lost unwritten output at exit: UIAutomationCore is delay-loaded → gui-framework.md
2026-12-24 | fix | OBJVIEW=1 for ObjView: textures on non-ASCII paths on Windows → utils-platform-and-files.md; punch list: XGrinder and CreateProcessA
2026-12-24 | update | gui-framework.md: which Wayland protocol Qt uses for the clipboard
2026-12-24 | update | gui-framework.md: Qt menus: refused arrow keys only for the 3D preview, clicks outside a popup on Linux, no popups on Wayland without real input, no global menu bar
2026-12-24 | update | WED runs with Qt: start-up, exit code of a crash on Linux → wed-core-services.md; what Closed() must do → gui-framework.md; safe point → wed-mcp.md; stored window position → wed-ui-panes.md
2026-12-24 | update | gui-framework.md: dropped files need a sender that offers a copy; who hears TargetMoveAction
2026-12-24 | update | gui-framework.md: Qt on the Mac: replacing a menu bar, no "Emoji & Symbols" and dictation items
2026-12-24 | update | Asserts and exceptions in GLDraw on the Mac → utils-platform-and-files.md, gui-framework.md
2026-12-24 | update | Qt on Linux: a crash ends WED with its signal, native still with exit code 0 → wed-core-services.md
2026-12-24 | update | Qt: stored window place survives a smaller screen → wed-ui-panes.md; WED_Log.txt is line-buffered → wed-core-services.md
2026-12-24 | fix | Qt on Wayland: the first frame has the old size, so ObjView had no title bar under GNOME and weston → gui-framework.md
2026-12-24 | fix | Qt on Wayland uses `wl_data_device`, not `ext_data_control` (earlier entry was wrong); KWin refuses a copy without fresh input → gui-framework.md
2026-12-24 | fix | Gateway export and metadata update close with their document → wed-network-and-filecache.md, wed-core-services.md
2026-12-24 | fix | Qt: splitters of a window larger than the screen; places are stored only when the user changed them → wed-ui-panes.md
2026-12-24 | update | Qt topics in the index; gui-framework.md: the Qt version covers the whole platform layer, no dialog is shown while quitting, pixel alignment set in every frame; double-click limit of native Mac builds → wed-mcp.md too
2026-12-24 | fix | `WED_DrapedOrthophoto` is the one `PropEditCallback` override without `StateChanged` → wed-entities.md
2026-12-24 | fix | Qt: a hierarchy drag into another document of the same WED moved objects selected there → gui-framework.md
2026-12-24 | update | KWin 5.24 silently drops a copy without the focus; Qt reports a hidden window as active for some ms → gui-framework.md
2026-12-24 | update | Qt on Wayland: held keys under Plasma's accent popup; two clicks at the same moment → gui-framework.md
2026-12-24 | fix | Qt: the 3D preview has no input method, so held keys arrive under Plasma → gui-framework.md
2026-12-24 | update | Qt says which press makes a double-click (`IsDoubleClickNow`); native keeps its clock → gui-framework.md, wed-mcp.md
2026-12-24 | fix | Qt: a press that only closed a popup no longer begins a double-click → gui-framework.md
2026-12-24 | fix | Qt: a double-click counts only if the same table or tool got both presses → gui-framework.md
2026-12-24 | fix | Qt on the Mac: alerts in a frame that AppKit asks for got lost, and hung WED if Qt showed its own dialog; the system shows them now, questions in GLDraw count as cancelled → gui-framework.md, utils-platform-and-files.md
2026-12-24 | update | Cocoa, Win32 and FLTK window code removed, Qt is the only toolkit: gui-framework.md rewritten with a new platform matrix; native parts dropped from utils-platform-and-files.md, wed-ui-panes.md, wed-mcp.md, wed-core-services.md, wed-validation.md, index.md, punch list. Corrected: the 3D preview uses the arrows, `.` and `,`, not WASD
2026-12-24 | update | WriteBitmapToDDS_MT overflows its buffer for images with a side of 8 pixels or less → bitmap-texture-and-ddstool.md, punch list
2026-12-24 | update | GNOME 51 with NVIDIA: black windows on X11, activation of older windows → gui-framework.md; cache folder race at start-up → wed-network-and-filecache.md, punch list
2026-12-24 | fix | Qt on X11 with NVIDIA: black windows, because Qt gives EGL a 32-bit window id; corrected with `--wrap=eglGetProcAddress` → gui-framework.md
2026-12-24 | update | X11: double clicks when the first mouse appears after the start → gui-framework.md
2026-12-24 | fix | GUI_Splitter::GetSplitPoint returns what AlignContentsAt takes, so the splitter above the hierarchy no longer creeps → gui-framework.md, punch list
2026-12-25 | update | Qt on Linux has D-Bus: WED follows the desktop's light, dark and colours; no global menu bar for any program → gui-framework.md
2026-12-25 | update | Qt's colours on Linux: GNOME back to light, KDE without colours in its settings, which desktops count as GNOME → gui-framework.md
2026-12-25 | fix | A document's window is shown only once it has its size, so a wide panel stays wide with a slow X11 window manager → wed-ui-panes.md
2026-12-25 | update | The library is a QTreeView; its adapter, GUI_TableModel and GUI_TableView are gone. → wed-ui-panes.md, wed-core-services.md, punch list
2026-12-25 | update | Keys that a Qt panel doesn't use no longer go to the map → wed-ui-panes.md
2026-12-25 | update | Where the layout of the dock panels is stored, and its version → wed-ui-panes.md
2026-12-25 | update | MCP: screenshots of the whole window and clicks on Qt panels (`full`), what they can't do, what a pixel is → wed-mcp.md
2026-12-25 | update | test_parity.py uses a window 1750 wide, so that the library panel doesn't change the zoom → wed-mcp.md
2026-12-25 | fix | MCP: a click on the canvas takes Qt's focus back from a panel, so the next panel click ends an open edit; only in an active window → wed-mcp.md
2026-12-25 | update | Qt panels: client size and canvas size, layout, strips, focus and commands, lifetime, event loops → gui-framework.md
2026-12-25 | update | Window assembly with the library panel, splitter positions, text fields, `*` in the library tree → wed-ui-panes.md
2026-12-25 | fix | Wayland: a floating panel of a stored layout is shown after its window, else it stays behind it → gui-framework.md
2026-12-25 | fix | Library preview: no crash without a loaded polygon or forest; ClearResource resets the type → wed-ui-panes.md, punch list
2026-12-25 | update | Qt panels: `AddPanel` sets the focus of a click on the title, `SetMinContentSize` → gui-framework.md, wed-ui-panes.md
2026-12-25 | update | Library preview redraws itself after each selection → wed-ui-panes.md; damaged panel layout, accessibility press on a strip button → punch list
2026-12-25 | fix | Library preview: a click on an empty tile or the border of a folder's preview picks nothing, it crashed or picked another tile → punch list
2026-12-25 | fix | Library preview: no crash on an .agp without tiles or a road file without roads; the same .agp may still crash elsewhere → wed-ui-panes.md, punch list
2026-12-25 | update | MCP: drags and the right button in the library preview, `XWin::MousePanel` → wed-mcp.md
2026-12-25 | fix | MCP: a right click in the preview no longer opens the menu of the widget that was clicked before; right drags on Windows → wed-mcp.md
2026-12-25 | update | `XWinQtCanvas` for OpenGL widgets, smooth edges with `setSamples`, `AddPanel` with a height, strip with tabs, `layout_version` → gui-framework.md
2026-12-25 | fix | Panels: black on X11 after a drag, a wrong height after Restore Frames, a lost click after a drag on Wayland → gui-framework.md
2026-12-25 | update | Library preview: a panel of its own with two classes, no column in the window, `MIN_CONTENT` 300 x 200; the top rows of the library have a text → wed-ui-panes.md
2026-12-25 | update | `WED_LibraryPreviewPane` is `WED_LibraryPreview` now → wed-core-services.md, bitmap-texture-and-ddstool.md, wed-map-and-tce.md, index.md
2026-12-25 | update | From source: more places that crash on an `.agp` without tiles, damaged facades and objects → punch list
2026-12-25 | fix | Library preview follows a change of the library; "VAR" and the regions mark in the color of the text → wed-ui-panes.md, punch list
2026-12-25 | update | Qt panels: `RestoreFirstLayout`, `DrawNothing`, `XQt_WheelDelta`; the lost click after a drag has a test → gui-framework.md
2026-12-25 | update | Start window made of Qt widgets, menus before it; the X-Plane folder can't be changed with documents open → wed-core-services.md, wed-ui-panes.md, index.md, punch list
2026-12-25 | update | Start window: commands first end the edit of a name, `sOpening` → wed-ui-panes.md, punch list
2026-12-25 | update | Windows made of Qt widgets, modeless Qt dialogs, `EndAllEdits`; the old Preferences window is gone → gui-framework.md
2026-12-25 | update | Start window: list, renaming, refused names → wed-ui-panes.md
2026-12-25 | update | Preferences apply at once, who is drawn again, what `CanQuit` does first → wed-core-services.md
2026-12-25 | update | The picture of the start window, `open_package` during a rename → wed-mcp.md; start-up order → utils-platform-and-files.md; new places → index.md
2026-12-25 | update | From source: a document without a window after a failed opening, `new_package` renames with fewer checks → punch list
2026-12-25 | fix | A damaged file: Cancel at "Open backup" no longer ends WED, and a failed Revert leaves the document as it was → wed-object-model.md, wed-core-services.md, punch list
2026-12-25 | update | No package lock any more, the start window has two pages → wed-mcp.md, wed-ui-panes.md
2026-12-25 | update | A view of the whole world doubles its width: measured, with its cause; leak after a failed opening → punch list
2026-12-25 | fix | Group and Ungroup with an object and one inside it selected; a group for objects from several groups → wed-ui-panes.md, punch list
2026-12-25 | fix | Dirtiness: an edit after Save and Undo, or an empty command, no longer makes the document count as saved → wed-object-model.md
2026-12-25 | fix | A save that fails while writing leaves the document dirty; `SaveToXML` no longer touches the count → wed-object-model.md, wed-mcp.md, punch list
2026-12-25 | fix | An import while opening a package counts as a change → wed-object-model.md
2026-12-25 | fix | A file with the same object ID twice is refused as damaged, so the backup is offered → wed-object-model.md
2026-12-25 | fix | After "Open backup" the document is dirty; undo of a Revert and the settings → wed-object-model.md, punch list
2026-12-25 | fix | A failed save puts the files back, keeps the document open and changed, and sees write errors in the middle → wed-object-model.md, wed-core-services.md, utils-platform-and-files.md, punch list
2026-12-25 | fix | Group is enabled for an airport selected together with its own parts → wed-ui-panes.md
2026-12-25 | triage | Two export faults: Gateway target marks the document changed, a runway in no airport crashes → punch list
2026-12-25 | update | `XQtStyle`: check boxes and radio buttons can be seen in dark mode on Linux → gui-framework.md
2026-12-25 | fix | The backup stays the last good file while saving (`mKeepBackup`), and is offered if earth.wed.xml is missing or can't be read → wed-object-model.md, wed-core-services.md, punch list
2026-12-25 | update | A WED started for a test uploads only to this computer; `--cache` → wed-mcp.md, wed-network-and-filecache.md, wed-import-export.md
2026-12-25 | fix | `XQt_Init` sets Fusion, whatever `-style` says; the static Qt has the Windows style too → gui-framework.md
2026-12-25 | fix | A main file that WED can't read is kept as earth.wed.damaged.xml; `mMainFile` instead of `mKeepBackup`; "Start empty" if earth.wed.xml is missing → wed-object-model.md, wed-mcp.md, punch list
2026-12-25 | fix | Uploads to this computer take no proxy and follow no redirect; `--cache` has a folder of its own in the one named → wed-mcp.md, wed-network-and-filecache.md
2026-12-26 | fix | A cut file of unknown size, left when the disk goes away while saving, doesn't replace the backup → wed-object-model.md
2026-12-26 | change | Metadata update is a Qt dialog; `WED_DocDialog`, `WED_Download` → gui-framework.md, wed-network-and-filecache.md, wed-import-export.md, punch list
2026-12-26 | fix | A main file that isn't the one WED knows never replaces a backup; a Revert or opening while the disk is away doesn't make it good or new → wed-object-model.md, punch list
2026-12-26 | update | `WED_Download` logs why a download failed → wed-network-and-filecache.md; the size of the metadata dialog → punch list
2026-12-26 | change | apt.dat import is a Qt dialog; `WED_SearchTable`; when to call `setDefault` → gui-framework.md, wed-import-export.md, punch list
2026-12-26 | change | The results of a validation are a modeless Qt list with object IDs; `validation_purpose_t` instead of `abortMsg` → wed-validation.md, gui-framework.md, wed-mcp.md, wed-map-and-tce.md, punch list
2026-12-26 | fix | `WED_SearchTable`: `chosen` for a plain double-click on a selected row, and the number of rows found → gui-framework.md
2026-12-26 | fix | A new or renamed package in the wrong place of the list is no change for `Rescan` → wed-ui-panes.md
2026-12-26 | change | Reading and importing from the Gateway work without the window; what is checked in a pack → wed-import-export.md
2026-12-26 | fix | The list of problems: a click on the selected row, rows whose objects are gone, a new validation fills the open list, focus and typed letters → wed-validation.md, gui-framework.md, punch list
2026-12-26 | fix | `Rescan`: a package's first save, export or `library.txt` is a change → wed-core-services.md, punch list
2026-12-26 | fix | A Gateway pack named `library` is refused; types without a definition are skipped when importing a DSF or its text → wed-import-export.md, punch list
2026-12-26 | fix | The list of problems: the document's selection follows a search too, and the focus goes to the list when the zoom buttons are disabled → wed-validation.md, gui-framework.md
2026-12-26 | update | The Gateway import is a Qt dialog; its bug with an empty apt.dat and the waiting loop for moderators are gone → wed-import-export.md, wed-network-and-filecache.md, utils-platform-and-files.md, gui-framework.md, punch list
2026-12-26 | update | Tests of dialogs: how to wait for the focus, and for a minimized window → gui-framework.md
2026-12-26 | fix | A Gateway upload no longer deletes the exported DSFs of the package → wed-import-export.md, punch list
2026-12-26 | fix | Timeouts of an upload: sent bytes are progress, 180 s for the answer → wed-network-and-filecache.md, index.md, punch list
2026-12-26 | fix | An upload that can't connect ends after 30 s; downloads have no working limit there → wed-network-and-filecache.md, punch list
2026-12-26 | fix | Gateway import: buttons keep their places, bad metadata and packs leave the cache, a failed import leaves no files, packs with an older airport ID → wed-import-export.md, gui-framework.md
2026-12-26 | fix | A download that can't connect ends after 60 s; when a stalled upload ends → wed-network-and-filecache.md, punch list
2026-12-26 | change | The Gateway upload is made and read without the window; it says if an upload may have arrived → wed-import-export.md, wed-validation.md, wed-network-and-filecache.md, punch list
2026-12-26 | update | Scanning hundreds of packages is slow on Linux and macOS, measured → utils-platform-and-files.md, punch list; scratch folders of the MCP tests → wed-mcp.md
2026-12-26 | fix | An export that gives up says so to its callers, and deletes no DSFs then → wed-import-export.md (new: "An export that gives up"), wed-mcp.md, wed-validation.md, wed-object-model.md, dsf-library-and-dsftool.md, punch list
2026-12-26 | fix | A hidden airport that is named isn't "clean" and can't be uploaded; the Windows `mkdtemp` shim → wed-validation.md, wed-import-export.md, utils-platform-and-files.md, punch list
2026-12-26 | fix | An upload that was redirected and then refused may have arrived; `set_timeouts` has three limits → wed-import-export.md, wed-network-and-filecache.md
2026-12-26 | fix | WED returns 1 if the display goes away, not 0 → wed-core-services.md
2026-12-26 | fix | The Gateway import unpacks into a temporary folder, not into the package → wed-import-export.md
2026-12-26 | fix | `GetDem` keeps nothing of a file it can't read; warnings of an export that goes on, and why an airport overlay fails → wed-core-services.md, wed-import-export.md, punch list
2026-12-26 | fix | `FILE_delete_dir_recursive` removes links and not what they point to → utils-platform-and-files.md
2026-12-26 | fix | What happens when the display goes: exit code 1 is for X11 only, on Wayland Qt ends WED with 255 → wed-core-services.md; crash on empty vectors in the DSF code → punch list (entry gone)
2026-12-26 | change | The upload to the Gateway is a Qt dialog that can't be closed or started twice while it sends; `GUI_FormWindow`, `GUI_Label` and `WordWrap` are gone → wed-import-export.md, wed-network-and-filecache.md, gui-framework.md, wed-design-principles.md, wed-mcp.md, punch list
2026-12-26 | fix | The clean-up of the download cache stays in its folder; junctions → wed-network-and-filecache.md, utils-platform-and-files.md
2026-12-26 | fix | `GetDem` remembers which file it could not read, by size and time → wed-core-services.md, punch list (new: files with gaps)
2026-12-26 | verify | X11: who puts the old window size back in `splittersComeBack` (KWin, for a maximised window; the test's fault) → gui-framework.md, punch list (entry gone)
2026-12-26 | verify | Articles read against the code after part 6 of the Qt port: modal windows, dialogs that MCP doesn't answer, trying the Gateway without a network, number of files, `--cache`, Tab order of the buttons → gui-framework.md, wed-mcp.md, wed-network-and-filecache.md, index.md
2026-12-26 | fix | After the final review of part 6: the form for uploads remembers that the last one may have arrived; Tab order of button boxes in all four layouts; what `GetDem` remembers, and that each export reads again; the cache isn't tidied up after half a list; long rows in the metadata CSV → wed-import-export.md, gui-framework.md, wed-core-services.md, wed-network-and-filecache.md, punch list (entry gone)
2026-12-26 | update | Qt panels: `AddPanel` with `behind` for a tab, the focus leaves a panel that gets covered → gui-framework.md
2026-12-26 | fix | After the first CI runs (Ubuntu 22.04, Mac, Windows): a new surface for each window that is shown on Wayland, tests that depended on fonts, screen, window manager or line ends → gui-framework.md; DEM failures logged once → wed-core-services.md; the warning of the upload form → wed-import-export.md
2026-12-27 | fix | Qt panels: the widget of a covered panel is hidden, so Tab does not go there; the focus after a tab closes; heights below tabs → gui-framework.md
2026-12-27 | add | `WED_HierarchyModel`, a Qt model of the tree of objects → wed-ui-panes.md, index.md
2026-12-27 | fix | Qt panels: the next panel is no longer drawn empty when the tab in front closes → gui-framework.md
2026-12-27 | fix | `XWin::SetWidget` gives the focus to the first field of a window that is active already (seen on the Mac); tests after a hang → gui-framework.md
2026-12-27 | fix | `WED_HierarchyModel`: icons that can be seen in selected rows, no calls after `Detach` → wed-ui-panes.md
2026-12-27 | fix | Qt panels: a covered dock widget has no focus proxy, as Tab went through it into the hidden panel → gui-framework.md
2026-12-27 | update | `WED_HierarchyPanel`: the tree in a dock panel, selection both ways → wed-ui-panes.md, gui-framework.md, index.md
2026-12-27 | update | `WED_HierarchyPanel`: search, closed folders in the file, times with 50 000 objects → wed-ui-panes.md
2026-12-27 | fix | Hierarchy panel: one step per drawn selection whatever else is pressed, and none is lost without a release → wed-ui-panes.md
2026-12-27 | update | Hierarchy panel: the end of a search shows what is selected, `mClosed` follows the view's signals → wed-ui-panes.md
2026-12-27 | update | Hierarchy panel: names are edited in the tree, who ends an edit, alerts during a rename; `msg_DocWillClose` → wed-ui-panes.md, wed-core-services.md
2026-12-27 | fix | A click that ends an edit with an alert left the mouse button down for the map → gui-framework.md
2026-12-27 | update | Hierarchy panel: the buttons of the panels end an edit before anything hides → wed-ui-panes.md
2026-12-27 | update | `WEDQtTest` in parts side by side; when Qt calls a window active → gui-framework.md, index.md
2026-12-27 | update | Quitting during a download does crash: seen in the tests → wed-network-and-filecache.md
2026-12-27 | fix | Hierarchy panel: no crash if a click or Ctrl+S comes right after Return and a runway asks → wed-ui-panes.md
2026-12-27 | fix | A press whose release is lost is found by `QEvent::WindowBlocked`, not by the buttons (`XQt_IsReleaseLost`) → gui-framework.md, wed-ui-panes.md
2026-12-27 | fix | WED ends its downloads (`WED_FileCache::shutdown`) before it closes its log → wed-network-and-filecache.md, wed-core-services.md
2026-12-27 | fix | `XWin::Activate()` comes for each of Qt's `WindowActivate`, without a record of our own; events that wait in Qt's queue on Windows → gui-framework.md
2026-12-27 | fix | Hierarchy panel: `Settle` does all that the release would do, so a selected node without a row goes with a lost release too, and no step comes after an undo → wed-ui-panes.md, gui-framework.md
2026-12-27 | update | Hierarchy panel: lock, eye, Delete, context menu, and which row is current after a deletion → wed-ui-panes.md
2026-12-27 | fix | The log closes after the application is gone, as an upload can last until then if the display is lost; which of a document and its floating panel is active for Qt → wed-network-and-filecache.md, wed-core-services.md, gui-framework.md
2026-12-27 | update | Hierarchy panel: drag and drop, `DropTarget`, how long `can_drop` takes; real mouse input for WEDQtTest on Wayland → wed-ui-panes.md, gui-framework.md
2026-12-27 | fix | Hierarchy panel: Ctrl on a lock survives a question, the current row survives a deletion during a search, a closed folder opens under a waiting drag; `bigHierarchy` compares with a measure → wed-ui-panes.md
2026-12-27 | fix | Hierarchy panel: a drag after a shortcut moves only what is marked, no drag from an old place after a lost release, a drop into a closed folder opens it → wed-ui-panes.md
2026-12-27 | fix | `GetObj` and `GetAGP` remember which files they could not read, by size and time → wed-core-services.md, punch list
2026-12-27 | update | The old hierarchy pane is out of the document window: `prop_split` is only kept for older versions, a Gateway import gives back its groups, focus after an alert that a click in a panel brings → wed-ui-panes.md, wed-import-export.md, gui-framework.md, punch list (redraw of the map)
2026-12-27 | update | Drags on Wayland: the compositor must have the answer before the release; how the test with real mouse input waits for it → gui-framework.md
2026-12-27 | update | The code of the old hierarchy pane is gone, with the filter bar, the header above tables and `DoDragAndDrop`; the property tables stay as they were → wed-ui-panes.md, gui-framework.md, wed-entities.md, wed-design-principles.md, punch list
2026-12-27 | fix | Missing or broken objects and rasters are found when they are added or finished later, on Linux also in other upper and lower case (`bad_files_t`) → wed-core-services.md
2026-12-27 | fix | A press on a property value that moves away no longer drags the splitter; what else the splitter takes; places that still described the old hierarchy pane → wed-ui-panes.md, gui-framework.md, wed-entities.md
2026-12-28 | update | MCP: `key` types into the Qt panel that has the focus (`XWin::KeyPanel`), what it refuses; `mouse` refuses buttons with a menu → wed-mcp.md
2026-12-28 | fix | An `.agp` gets an object whose file comes later (`agp_t::missing`), names the right one in the log, and a file that opens only while it is being read isn't taken for broken → wed-core-services.md, punch list
2026-12-28 | fix | MCP: `key` refuses Ctrl in a panel of a document that isn't active, as the shortcut would act on the active one; shortcuts on the Mac → wed-mcp.md
2026-12-28 | fix | An object whose file comes later gets its real size for the map; MCP: `key` refuses Ctrl+Alt and a letter (AltGr) → wed-core-services.md, wed-mcp.md
2026-12-28 | fix | X11: a floating panel was gone from the screen after a document was opened; never hide and show a new window at once there → gui-framework.md
2026-12-28 | update | Hierarchy panel: who deletes what → wed-ui-panes.md
2026-12-28 | update | Drags of private data: the hierarchy no longer uses them → gui-framework.md
2026-12-28 | update | `WEDProperties` has the hierarchy panel → index.md
2026-12-28 | fix | Hierarchy panel: only hits of a search can be selected, no drop out of an airport by a slip, a held key is one step, F2 in a closed folder, menu without a loop → wed-ui-panes.md
2026-12-28 | fix | Size of an object on the map: follows edits and undo of its resource, and a missing file costs no look at each redraw (`CountFinds`) → wed-core-services.md
2026-12-28 | fix | Hierarchy panel: nothing leaves an airport that is in a group by a slip, a lock with Ctrl takes only what is marked → wed-ui-panes.md; SC_CLOSE under a menu without a loop → gui-framework.md
2026-12-28 | update | WEDQtTest in CI on the Mac: run_wed_tests_here.py goes on after a test that hangs or crashes → gui-framework.md
2026-12-28 | update | The modes of the map have commands of their own, in View→Map Mode; `tab_*` is in WED_MapPane.h → wed-ui-panes.md, wed-map-and-tce.md
2026-12-28 | update | `WED_PropertyEdit`: properties read and written without a UI; a hidden property describes itself in full, else a duplicate loses its value → wed-ui-panes.md, wed-entities.md, index.md, punch list
2026-12-28 | fix | `GUI_QtFocus` takes a focus that is already in its panel; what the tests on the Mac have to know (timers in a native alert, the small screen, queued shortcuts) → gui-framework.md
2026-12-28 | update | Duplicating an airport with a metadata key that WED does not know crashed: `synthetic` for all keys → wed-entities.md
2026-12-28 | fix | Property edits of a draped orthophoto can be undone → wed-entities.md, wed-ui-panes.md, punch list
2026-12-28 | fix | "Keep old" in the question about a runway's name keeps "4/22" and "18" as they were → wed-entities.md
2026-12-28 | update | `WED_IsWriting`, `WED_AfterWriting`: writes that ask; `AbortCommand` sends `msg_ArchiveChangedEphemerally` at its end → wed-ui-panes.md, wed-object-model.md, punch list
2026-12-28 | fix | On the Mac the hidden 3D preview keeps its stored place, and the hint in the library preview covers all of the picture → gui-framework.md, wed-ui-panes.md
2026-12-28 | update | What CI's Mac does with the line between dock areas, and how long a `QTRY_` takes → gui-framework.md
2026-12-28 | fix | `WED_WriteProperty` takes the value of a taxiway with one line on only some of its sides, {0, line} (0f187485d) → wed-ui-panes.md
2026-12-28 | update | The map and the hierarchy redraw on `msg_ArchiveChangedEphemerally`, so after a command that is given up; what false of `WED_WriteProperty` can mean, and exceptions in it → wed-ui-panes.md, wed-map-and-tce.md, wed-object-model.md, punch list
2026-12-28 | update | `WED_PropertyModel`: the properties of the selection as a Qt model → wed-ui-panes.md, index.md
2026-12-28 | update | CI's Mac: the first picture of a new window can be empty, and the hierarchy is repainted all the time → wed-mcp.md, gui-framework.md
2026-12-28 | update | `WED_PropertyView` and `WED_PropertyDelegate`: the table of properties with editors for text, numbers and yes/no, and `WED_EditView`, which it shares with the hierarchy → wed-ui-panes.md, gui-framework.md, index.md
2026-12-28 | correction | The hierarchy is not repainted all the time on CI's Mac, as the entry above on CI's Mac says: a late repaint ends, and the failure was a condition with side effects in a `QTRY_` → gui-framework.md
2026-12-28 | update | Table of properties: whole numbers are cut off at the point, Tab into the table, double click on a check box → wed-ui-panes.md
2026-12-28 | update | `WED_EndCellEdit` and apply to all in the table of properties → wed-ui-panes.md
2026-12-28 | update | What becomes of an edit that ends while something else is being written, and `Detach` in a write → wed-ui-panes.md
2026-12-28 | update | Table of properties: editors for choices, roads and lines, pictures of lines, and `on_file` → wed-ui-panes.md
2026-12-28 | correction | `QComboBox::showPopup` runs no loop on the Mac in Qt 6.12.1 → gui-framework.md
2026-12-28 | update | Table of properties: letters from an input method, and the keyboard on Wayland while a list is open → wed-ui-panes.md
2026-12-28 | correction | Apply to all: an untouched value only at Return, held keys, AltGr → wed-ui-panes.md
2026-12-28 | update | Lists in the table of properties: Alt+Down, F4, a held Return and the animation of Windows; the library panel has no loop round its popup → wed-ui-panes.md, gui-framework.md
2026-12-28 | update | Apply to all: a second key before Qt saves, and what counts as changed → wed-ui-panes.md
2026-12-28 | update | Table of properties: `WED_PopupEditor`, an editor in a popup, and several choices → wed-ui-panes.md
2026-12-28 | correction | Lists on Wayland: not every compositor gives them the keyboard, and what a test waits for → wed-ui-panes.md
2026-12-28 | update | WEDQtTest in CI on Linux runs through run_wed_tests_here.py too → gui-framework.md
2026-12-28 | correction | Table of properties: Alt+Tab is never "for all", held Ctrl+Tab and popups, sets that can't be empty, fields inside a popup → wed-ui-panes.md
2026-12-28 | update | A popup that opens during a mouse gesture ends it → gui-framework.md
2026-12-28 | update | No list of a combo box rolls out on Windows: `UI_AnimateCombo` is off in `XQt_Init` → gui-framework.md, wed-ui-panes.md
2026-12-28 | update | Docked panels get a `StyleChange` when the system goes from light to dark, for the buttons in their titles → gui-framework.md
2026-12-28 | update | `window/maximized`: a document window that was maximized when saved opens so again → wed-ui-panes.md
2026-12-28 | fix | Table of properties: a double click leaves the list of a choice open on Windows too (`ChoiceBox::IsSecondClick`) → wed-ui-panes.md
2026-12-28 | fix | Table of properties: an open field fills its cell in the style of Windows 11 too → wed-ui-panes.md
2026-12-28 | update | What accessibility costs with a large selection in the hierarchy, and why the tests that measure time switch it off → wed-ui-panes.md
2026-12-28 | fix | A double click leaves lists and popups open also if WED is slow, and in the library: `GUI_SecondClick` goes by when the user pressed → wed-ui-panes.md
2026-12-28 | update | A popup ends a gesture from the event loop, not inside its show → gui-framework.md
2026-12-28 | fix | A maximized window from a larger screen keeps its stored size, and a full screen is stored as maximized → wed-ui-panes.md
2026-12-28 | update | A new `<pref>` needs no higher `doc/xml_compatibility` → wed-object-model.md
2026-12-28 | fix | Import of a DSF or its text: commands in a wrong order are skipped, and `RASTER_DATA` opens a file only for DSFTool → wed-import-export.md, dsf-library-and-dsftool.md, punch list
2026-12-28 | fix | Import of a DSF or its text: unknown forest fill modes and facade walls no longer crash Save, and the user hears what was left out → wed-import-export.md, dsf-library-and-dsftool.md, punch list
2026-12-28 | fix | Import of a DSF or its text: rings with one point are left out, and the message counts each fault once, with forests and facades apart. Validate doesn't crash on a ring without points → wed-import-export.md, wed-validation.md, punch list
2026-12-28 | update | Taxi signs without a UI (`WED_SignModel.h`), and their pictures in the table of properties → wed-ui-panes.md, punch list
2026-12-28 | update | The second click of a double click: `WED_SecondClick` (was in GUI) also looks where it is; the library's list closes as every box of Qt → wed-ui-panes.md
2026-12-28 | update | Taxi signs have an editor in Qt (`WED_SignWidget`) in the table of properties → wed-ui-panes.md
2026-12-28 | update | The texture editor as a Qt widget round the old tools (`WED_TextureEditor`), and what ends a drag in it → wed-map-and-tce.md, index.md
2026-12-28 | fix | Texture editor: a click with the marquee tool crashed if the first selected object had no readable `.pol`; a tool that is killed while it commits commits once → wed-map-and-tce.md
2026-12-28 | fix | Lists in the table of properties: F4, Alt+Down and Alt+Tab close at the key press, not at the `ShortcutOverride` → wed-ui-panes.md
2026-12-28 | update | What a Mac does with Up and Down in a field, with the `ShortcutOverride`, and with popups when the keyboard goes → wed-ui-panes.md, gui-framework.md
2026-12-28 | fix | A press that moved nothing is aborted, not committed, if a command or `KillOperation` ends it, in all tools with handles → wed-map-and-tce.md
2026-12-28 | fix | `WED_TexMgr::LoadTexture` gives the texture name back if it fails → wed-core-services.md
2026-12-28 | fix | Vertex tool of the texture editor: a click or a drag destroyed the UVs of the other corners if the texture bounds didn't begin at 0, as `SetSubTexture` draped once for each side → wed-map-and-tce.md
2026-12-29 | update | Sign editor: radio buttons for the colors, Home, End, Ctrl+A and Shift with a click, a screen reader; a finished letter of an input method is typed; why Qt warns at `commitData` → wed-ui-panes.md
2026-12-29 | fix | Who gets the keys while a list is open: X11 and Windows give them to the list, the Mac doesn't; when the Mac sends a `ShortcutOverride` → wed-ui-panes.md, gui-framework.md
2026-12-29 | fix | Texture editor: a click with the marquee mirrored the texture if the `.pol` has no `#subtex`; a drag of the inside with the vertex tool was lost at the next change of a property. All handle tools: `AbortEdit` forgets the kind of the edit, and `HandleClickUp` clears `mDragType` before the commit → wed-map-and-tce.md
2026-12-29 | update | `WED_PropertyPanel`: the table of properties, the texture editor and the modes of the map in one panel; no window has it yet → wed-ui-panes.md, index.md
2026-12-28 | fix | A read error while `earth.wed.xml` is opened ends as "can't be read", where WED hung → wed-object-model.md
2026-12-28 | fix | A choice without a name (-1) is left out of `earth.wed.xml` and the user is told, where Save crashed → wed-object-model.md
2026-12-29 | fix | Numbers of 81920 and more were saved wrong in `earth.wed.xml`, some so that it couldn't be opened; NaN and infinity are left out and told → wed-object-model.md
2026-12-29 | fix | Import of a DSF or its text: items with numbers that can't be right, and lines of the text that can't be read, are left out and counted; no empty groups stay behind → wed-import-export.md, dsf-library-and-dsftool.md, punch list
2026-12-29 | fix | Import of a DSF: a road with a curve before its last side read past the end of its list of nodes → wed-import-export.md
2026-12-29 | fix | Import of a DSF or its text: a road with a subtype beyond 255 is left out and counted → wed-import-export.md
2026-12-29 | correction | A choice without a name (-1) no longer crashes Save; what is still open → wed-entities.md, wed-import-export.md, punch list
2026-12-29 | correction | Properties panel: the texture editor is hidden in the other modes, not only covered, and draws nothing there; how the panel knows that a command was given up (`WED_Archive::IsCommandOpen`). Marquee tool: without `#subtex` a drag of the inside moves the box → wed-ui-panes.md, wed-map-and-tce.md
2026-12-29 | correction | An empty commit sends `msg_ArchiveChangedEphemerally` too, so a refill of the properties that has waited for the end of a command comes; the marquee tool decides at the start of a drag whether it moves the box → wed-object-model.md, wed-ui-panes.md, wed-map-and-tce.md
2026-12-29 | update | The properties panel is in the document window; the old tabs, `WED_TCEPane` and the last splitter are out of it, and `wed_autoOpenPropPane` / `wed_autoClosePane` are gone. `EndEdits` ends the open edits of all panels; the map has the mode, and the tabs follow it. The library preview starts with two fifths of the height of the window → wed-ui-panes.md, wed-map-and-tce.md, index.md
2026-12-29 | fix | `window/main_split2` keeps the width at the right when the window has another size than at opening, for older versions too; the user manual describes the panels → wed-ui-panes.md, wed-entities.md, punch list
2026-12-29 | update | Typed values are saved before the unit of length changes (`WED_DocumentWindow::EndAllEdits`), before the tree gets new rows, when the properties are hidden, and before the MCP server closes a document or exports its package; dialogs end no edits themselves; no shortcuts below an open popup → wed-ui-panes.md, gui-framework.md, wed-core-services.md, wed-validation.md, wed-import-export.md, wed-mcp.md, punch list
2026-12-29 | fix | Save writes a complete new file and then replaces `earth.wed.xml` and the backup, asks before it writes over a file in a read-only folder, and keeps permissions; `Panic` too → wed-object-model.md, wed-core-services.md, utils-platform-and-files.md, punch list
2026-12-29 | fix | Save asks before it writes over a file that it may not replace, works with long paths, and deletes nothing after a step that may be done all the same; new names `earth.wed.new` and `.old` → wed-object-model.md, utils-platform-and-files.md, decisions 210-212, punch list
2026-12-29 | fix | Members of a set that this WED doesn't know are told at the first save after reading → wed-entities.md, punch list
2026-12-29 | fix | Import of a DSF or its text: the log names type, place and line of what is left out, never "nan"; headings beyond 360 and text behind an exclusion zone come in again → wed-import-export.md
2026-12-29 | fix | Save: writing over `earth.wed.xml` can't leave half a file that opens, and keeps a complete copy after an error; a version from another program is kept; new names `earth.wed.~wn` and `.~wo`; complete leftovers are named at the opening; access lists are copied (Linux, Mac, not run yet) → wed-object-model.md, utils-platform-and-files.md, decisions 208, 209, 211, 213-215, punch list, manual
2026-12-29 | fix | Save never deletes a complete `earth.wed.~wn`, only incomplete ones; a file that appears after WED started empty is kept as `earth.wed.other.xml` → wed-object-model.md, decisions 209, 214, 215, punch list, manual
2026-12-29 | fix | Save tells versions of `earth.wed.xml` apart by their content, not by size and time; one that can't be read is kept; a damaged file without a backup names a complete leftover without speaking of "Cancel"; `open_package` names the question that was answered with cancel → wed-object-model.md, wed-mcp.md, decisions 214, 216, punch list
2026-12-29 | update | `WEDQtTest` on Windows runs in parts, each on a hidden desktop, through `run_wed_tests_here.py`; tests that use the clipboard are named in `kUseClipboard` → gui-framework.md, decision 217
2026-12-29 | update | MCP: `typing` in the summary of a document, `validate` and `export_apt` says that something typed isn't in the document yet; a refused `export_pack` ends no edit → wed-mcp.md, decision 173
2026-12-29 | update | The hierarchy is at the right above the properties; panels have a wished width and a share of the height, applied to the window as it is now; a low window doesn't grow for them → wed-ui-panes.md, gui-framework.md, decision 174, manual
2026-12-29 | fix | The window of a new document gets its panels right after `Show()` and at the first other size; a layout restored into a hidden maximized window crashes Qt at the next one → wed-ui-panes.md, gui-framework.md, decision 174
2026-12-29 | fix | Opening a document no longer deletes a facade with two points because its `.fac` is missing; a test for each kind → wed-entities.md, wed-object-model.md, decision 219, punch list
2026-12-29 | fix | Damaged `.agp` files no longer crash or hang WED: `GetAGP` refuses one without a usable tile; folders of the library named as an object → wed-core-services.md, wed-ui-panes.md, punch list
2026-12-29 | fix | `WED_ResourceMgr::Purge(vpath)` leaves no `.agp` or facade with a pointer to the deleted object → wed-core-services.md
2026-12-29 | fix | "Break Apart Agps" keeps an `.agp` with a missing object, and names both → wed-core-services.md, decision 220, punch list
2026-12-29 | fix | "Upgrade Jetways" and the export for the Gateway keep a jetway `.agp` with a missing object → wed-core-services.md, wed-import-export.md, decision 221, punch list
2026-12-29 | fix | Opening a document keeps a facade with two points also if its `.fac` is cut off, or a closed one now → wed-entities.md, decision 222
2026-12-29 | fix | Review of the damaged `.agp` files: limits for a facade in one, facades keep their place in the memory, no read past the end of a file, a warning in Validate → wed-core-services.md, wed-validation.md, utils-platform-and-files.md, decisions 221 and 225, punch list
2026-12-29 | fix | Panels: the width in the file has no say, all documents get their sizes for the window that they really have and only at the opening, tabs can be read at 1366 with every layout, only a changed layout is stored → wed-ui-panes.md, gui-framework.md, decision 174
2026-12-29 | fix | Orthophotos exported as `.png` get their picture and `.pol`; before, both were missing without a word → bitmap-texture-and-ddstool.md, wed-import-export.md
2026-12-29 | fix | A picture of an orthophoto that can't be written stops the export, and what is left of it goes; DDSTool reports such an error → wed-import-export.md, bitmap-texture-and-ddstool.md, decision 223, punch list
2026-12-29 | fix | A `.pol` that can't be written stops the export, and no part of it stays → wed-import-export.md, punch list
2026-12-29 | fix | The `.obj` of a terrain that can't be written stops the export; `XObj8Write` returns false then → wed-import-export.md, punch list
2026-12-29 | fix | `doc.kml` or `doc.osm` that can't be written stops the export → wed-import-export.md, decision 223, punch list
2026-12-29 | fix | An upload stops if `README.txt` or `COPYING` of its pack can't be written → wed-import-export.md, punch list
2026-12-29 | fix | DSFTool says so and ends with 1 if the disk is full while it writes a DSF → dsf-library-and-dsftool.md, decision 223, punch list
2026-12-29 | fix | A forest on elevations that can't be read stops the export, also if its terrain isn't exported → wed-import-export.md, decision 224; new on the punch list: trees outside of the elevations
2026-12-29 | fix | The exported part of an orthophoto no longer replaces the user's picture if both names are one file → wed-import-export.md, decision 226
2026-12-29 | fix | A tree outside of its terrain's elevations, or in a gap, stops the export before anything is written → wed-import-export.md, decision 227, punch list
2026-12-29 | fix | Trees with heights have 4 numbers in the text of an upload, not 14, and DSFTool keeps them in place → dsf-library-and-dsftool.md, decision 228
2026-12-29 | fix | Road levels, node IDs and walls from a DSF are rounded: on Apple silicon levels 1 to 32 were one too low → wed-import-export.md, dsf-library-and-dsftool.md, decision 231
2026-12-29 | fix | `DSFTool --dsf2text`, `DDSTool --quilt` and `--info` end with 1 if they can't write, and delete what is broken → dsf-library-and-dsftool.md, bitmap-texture-and-ddstool.md, decision 232, punch list
2026-12-29 | fix | an orthophoto's picture never gets the name of another picture, as X-Plane ignores the extension; the disk says which files are the user's; an old `.pol` for the other setting is written again → wed-import-export.md, decision 233
2026-12-29 | fix | export: terrains for the heights of trees are collected once; own text if there is no memory for an orthophoto's picture; DSFTool knows `.FOR` as a forest → wed-import-export.md, dsf-library-and-dsftool.md
2026-12-29 | fix | A damaged binary DSF gives an error code and nothing of it is imported; also one in a .7z. The MD5 was never checked, the article said so → dsf-library-and-dsftool.md, utils-platform-and-files.md, decision 229, punch list
2026-12-29 | fix | DSFTool ends with 1 if a DSF can't be read; its `HEIGHTS` is no longer random → dsf-library-and-dsftool.md, decision 230, punch list
2026-12-29 | fix | A DSF without an MD5, or with more bytes behind a right one, is read again → dsf-library-and-dsftool.md, decision 229
2026-12-29 | fix | `photo.dds` made of `photo.png` keeps its name; in an old `.pol` only the extension is changed → wed-import-export.md, decision 233
2026-12-29 | fix | names of exported orthophotos: given out at once in a fixed order, also right on drives without file numbers, each folder read once; an old `.pol` is never written again → wed-import-export.md, decision 233
2026-12-29 | fix | DSFTool and DDSTool: of an output that can't be written the file goes, not the link to it, also if its name has other cases → decision 232
2026-12-29 | fix | DSFLib: limits for points, numbers and what comes out of a 7z (`dsf_ErrTooLarge`); a DSF with an odd end that has lost nothing is read again, one without its rasters is refused → dsf-library-and-dsftool.md, decisions 229 and 234
2026-12-29 | fix | Import Scenery and the recovery of an exported package tell which DSFs couldn't be read, and that an export can replace them → wed-import-export.md, decision 235, punch list
2026-12-29 | fix | A wide library gives way only if the tabs at the right can be read then; the panels are placed a second time only if `Show()` hasn't changed the size of a maximized window → gui-framework.md, wed-ui-panes.md, decision 174
2026-12-29 | fix | WEDQtTest on the Mac: an autorelease pool for each row, as closed windows stayed to the end → gui-framework.md
2026-12-29 | update | On the Mac a click outside a popup only closes it, now checked; how a full screen begins and ends there → gui-framework.md
2026-12-29 | fix | Texture editor on the Mac: the check box of a tool no longer takes room from the tools → wed-map-and-tce.md
2026-12-29 | update | `run_wed_tests_here.py` sums up the times of the tests and of `NewDoc`, `Front` and `CloseAll` → gui-framework.md
2026-12-29 | fix | Menus take their actions out before they go, as Qt leaks the Mac's native items otherwise, and replaced ones give up their roles first; Quit in the Mac's app menu is Qt's own → gui-framework.md, wed-ui-panes.md
2026-12-29 | fix | The 3D preview deletes its `WED_PreviewLayer`; what the Mac's driver keeps of a closed document window → gui-framework.md
2026-12-29 | fix | Questions with Cancel as the default (`cancelIsDefault`) are a dialog of Qt also on the Mac, as Escape did nothing in the native one → gui-framework.md
2026-12-29 | fix | The names on the strips of panels can be read in light mode on the Mac → gui-framework.md
2026-12-29 | fix | The delegate draws values that can't be edited in a paler color of the table itself, no longer the model in that of the box round it → wed-ui-panes.md
2026-12-29 | update | A Mac window whose normal size fills the screen stays zoomed without an event, and Qt loses a pixel of panels that are squeezed in one column → gui-framework.md
2026-12-29 | update | `WEDQtTest` holds with the Mac's scroll bars of a trackpad too, and `WEDQTTEST_BARS` chooses them → gui-framework.md
2026-12-29 | fix | A DSF with line ends or zeros on both sides of its MD5, or signed twice, is read again; the MD5 is only calculated if it decides something → dsf-library-and-dsftool.md, decision 229, punch list
2026-12-29 | fix | Import Scenery works if the folder "Earth nav data" itself is picked → WED_SceneryImport.cpp
2026-12-29 | fix | DSFLib: a right MD5 at the end of a file no longer hides a broken last atom; only a second MD5 right behind the first counts → decision 229
2026-12-29 | update | File pickers on Linux are the desktop's own, through its portal; one function for the colours of GNOME and of KDE without any; Qt's own picker if the portal is missing, slow or fails → gui-framework.md, decision 260
2026-12-29 | fix | With `--mcp` WED answers only the dialogs that tools cause. The user's are shown, and take no queued answer → wed-mcp.md, decision 240
2026-12-29 | update | Table of properties: cells that open a list show an arrow, and Return, F4 and Alt+Down open it on all systems → wed-ui-panes.md, decision 241
2026-12-29 | update | Tab goes through all panels and the map; the table of properties, the map and floating panels hold it up no more → gui-framework.md, wed-ui-panes.md, decision 242
2026-12-29 | update | Panels can be put beside each other → gui-framework.md, decision 243
2026-12-29 | fix | `DDSTool --quilt` read and wrote behind its pictures on Linux and macOS (`unsigned long` for a pixel); each case in test_cannot_write.py has a folder of its own → bitmap-texture-and-ddstool.md, decision 244, punch list
2026-12-29 | fix | `DSFTool --dsf2text`: names of `.raw` files that every system allows, and never the same one twice → dsf-library-and-dsftool.md, decision 245
2026-12-29 | fix | Terrain objects: the number of decimals, and `NORMAL_METALNESS`, came from memory that was never set → wed-import-export.md, decision 246
2026-12-29 | fix | Import Scenery takes "Earth nav data" in any case; decision 229 names DSFs with a last atom that lost 1 to 15 bytes
2026-12-29 | update | The old property panes, tabs, splitters and the texture pane are deleted; what the articles said about them is gone, or is now about `WED_PropertyEdit`, `WED_PropertyModel` and the panels. Counts of files in the index → gui-framework.md, wed-ui-panes.md, wed-entities.md, wed-object-model.md, wed-map-and-tce.md, wed-design-principles.md, punch list, decision 270
2026-12-29 | fix | MCP: a person who closes a window while a job waits in the event loop gets the real dialog, and a queued "discard" stays queued → wed-mcp.md, decision 240
2026-12-29 | fix | Tab is Qt's own again: panels have no focus proxy, they hand the focus on. What was said about Qt's Tab and floating panels was wrong → gui-framework.md, decision 242
2026-12-29 | fix | MCP: a package closed in the middle of the tool `mouse` left WED without commands; the close waits now, and each press gets its release → wed-mcp.md, decision 240
2026-12-29 | update | File pickers on Linux are the desktop's own, through its portal; one function for the colours of GNOME and of KDE without any; Qt's own picker if the portal is missing, slow or fails → gui-framework.md, decision 260
2026-12-29 | fix | A document window waits to be maximized only until the first press, key or command, and compares with its size after the panels are placed → wed-ui-panes.md, decision 261
2026-12-29 | fix | On Wayland Qt could believe for good that no window has the keyboard, after a window that was open only for a moment; `RepairFocus` corrects it. Tests answer a real box only once it has the keyboard → gui-framework.md, decision 262
2026-12-29 | fix | `RepairFocus` also corrects Qt on Wayland when a popup that is only hidden has kept the focus, not only when no window has it → gui-framework.md, decision 262
2026-12-29 | update | `WEDQtTest --crash` turns core dumps off only where it crashes on purpose; decision 261 says that panels placed too early are stored for later documents
2026-12-29 | update | `DDSTool --quilt` and `QuiltUtils` are removed → bitmap-texture-and-ddstool.md, utils-platform-and-files.md, decision 244, punch list
2026-12-29 | fix | WED no longer hangs if the desktop portal answers a file picker before Qt listens for it, as one does that fails at once → gui-framework.md, decision 260
2026-12-29 | fix | on Linux the lists of combo boxes no longer stick out at the top of the screen: at most 20 rows and a scroll bar, below or above the box → gui-framework.md, wed-ui-panes.md, decision 250
2026-12-29 | fix | A walk with the keys through the hierarchy, or through a list of problems, is one undo step (`WED_UndoMgr::JoinWalk`) → wed-object-model.md, wed-ui-panes.md, wed-validation.md, punch list, decisions 280 to 283
2026-12-29 | update | A panel that is dropped beside another one, or leaves it, takes its width from the map or gives it back; the properties get the width they want → gui-framework.md, decisions 243 and 251
2026-12-30 | fix | on the Mac the chosen row of a long list is in view as it opens and after Page Down (`WED_KeepChoiceInView`); timers that Qt loses in `processEvents()` there → gui-framework.md
2026-12-30 | update | How to build and run with sanitizers; `test/qt/tsan_qt.c`, `tsan.supp`, `ubsan.supp` → gui-framework.md, decision 300
2026-12-30 | fix | Downloads hand over with `std::atomic`, not `volatile` → wed-network-and-filecache.md
2026-12-30 | fix | A compressed DDS with a side of 8 pixels or less no longer overflows its buffer → bitmap-texture-and-ddstool.md, punch list
2026-12-29 | update | Taxi signs have their picture and their editor in the hierarchy → wed-ui-panes.md, decision 290
2026-12-30 | fix | A file whose world, selection or choices are missing or renamed counts as damaged, and `set_properties` refuses to rename them; an agent's gesture waits for a person's dialog → wed-object-model.md, wed-mcp.md, decisions 320 and 321
2026-12-30 | update | For an agent a cell or row that would open a list, a sign editor or a file dialog opens nothing (`XWin::IsSynthetic`); the properties and the texture editor in phase 2 → wed-mcp.md
2026-12-30 | update | Tests: a fixed wait can end before `Resized` comes after a panel was closed; a window that a test leaves behind fails only that test → gui-framework.md
2026-12-31 | fix | A panel that is docked into tabs by a double click or its button comes to the front, as after a drop → gui-framework.md, decision 330
2026-12-31 | fix | A panel dropped into a column where its height doesn't fit shares that of the one next to it, instead of Qt's least height → gui-framework.md, decision 331
2026-12-31 | update | A window can have widgets beside and over its content and a bar at the top (`AddContentTools`, `AddTopBar`); `content` then isn't the central widget → gui-framework.md, decision 340
2026-12-31 | update | `SOFTWARE=1` of `headless.sh` needs `/dev/udmabuf`, which only the active session of the seat or the group `kvm` can open → gui-framework.md
2026-12-31 | update | Tests: wait first for what blocks the main thread, then for the focus; `gatewayImportModeratorSkips` does so too now → gui-framework.md
2026-12-31 | fix | Windows: a document stored as maximized with a small size opened as small as its panels need; the frame of the current cell went through the picture of a sign or line in the style of Windows 10 → wed-ui-panes.md, decision 322
2026-12-31 | fix | MCP: a gesture that has waited for a person clicks where the map is then; `set_selection` and `inject_fixture` take only what is in the world; `return` on a choice isn't `handled`; a sign that can't be read is a text in the hierarchy too → wed-mcp.md, decision 320
2026-12-31 | fix | The list of packs is never wider than the screen; a dragged taxi sign shows its picture; the unused `curl_http_get_file` that wrote an empty file is gone → wed-ui-panes.md
2026-12-31 | fix | The properties are wide enough for all tabs when they float too, and a popup with two choices has no empty room below them → wed-ui-panes.md, decision 329
2026-12-31 | fix | `dump_document` ended WED if a choice had no name (-1), as from a newer version or a terrain object that was opened again; it is `null` now → wed-mcp.md
2026-12-31 | update | Part 9 is done: the three layers of the properties → wed-ui-panes.md; why commands aren't deferred during a drag in the texture editor, no "fit" after a zoom → wed-map-and-tce.md
2026-12-31 | update | `XQtStyle`: text fields have a frame that can be seen in dark mode, and combo boxes end a long text in an ellipsis → gui-framework.md
2026-12-31 | fix | The widget beside the content keeps its width beside a wide panel (`AddContentTools`, horizontal policy `Fixed`) → gui-framework.md
2026-12-31 | fix | A panel at the bottom keeps the side of its button in the next window; no OpenGL widget calls WED's drawing inside Qt's layout code any more (`XWinQtCanvas::resizeEvent`) → gui-framework.md, decision 345
2026-12-31 | fix | The library's list has a current row when it gets the focus from the Tab key with nothing selected, as Qt does it → wed-ui-panes.md
2026-12-31 | update | What a panel leaves goes to its neighbour, and heights after a drop are Qt's again; only properties beside another panel still get their width from the map → gui-framework.md, decisions 251 and 331
2026-12-31 | update | `WED_ToolOption`: one property of a tool as a check box, list or field, first used by the texture editor → wed-map-and-tce.md, wed-ui-panes.md, index.md, decisions 370 and 371
2026-12-31 | update | `XQtStyle`: spin boxes and text areas have the frame of the text fields in dark mode → gui-framework.md
2026-12-31 | fix | `WED_ToolOption`: a click outside of an open list doesn't call `on_leave`, so the field that was clicked keeps the keyboard → wed-map-and-tce.md
2026-12-31 | update | `WED_ToolOption`: Return in a list opened with the mouse can reach the map if the window keeps the keyboard → wed-map-and-tce.md, bug-punch-list.md
2026-12-31 | update | `XQtStyle`: a text area keeps its frame in dark mode while it has the focus → gui-framework.md
2026-12-31 | fix | DSFTool gives the finest step for `HEIGHTS` if an overlay has only draped objects → dsf-library-and-dsftool.md, decision 230
2026-12-31 | fix | A wrong `Content-Length` no longer ends WED: nothing is reserved for the announced size → wed-network-and-filecache.md
2026-12-31 | fix | An export deletes only DSFs with names as WED writes them, and never through a symlinked folder → wed-import-export.md, decision 355
2026-12-31 | fix | Damaged DDS, KTX2, BMP, PNG and TIFF, and CMYK JPEG, can no longer make WED read or write past a buffer → bitmap-texture-and-ddstool.md, decision 356
2026-12-31 | fix | Save: if neither the new nor the old file can be put in place, the new one stays too, and the alert names it → wed-object-model.md
2026-12-31 | update | Save doesn't copy Linux' access lists any more; the group gets no more than everybody then, and a list that the folder gives to new files only counts if the old file has one too → utils-platform-and-files.md, decision 208
2026-12-31 | update | The log of an import has no line numbers and places any more; the counts for the user stay → wed-import-export.md, decision 205
2026-12-31 | fix | An export also finds the old DSFs that WED 2.5.2 on Windows noted with backslashes → wed-import-export.md, decision 355
2026-12-31 | fix | A picture that can't be used as an orthophoto gets a message → bitmap-texture-and-ddstool.md, decision 356
2026-12-31 | update | Hierarchy and properties do without much that only improved on Qt: double clicks on lists, the picture of a drag, waiting for the release of a key, ticks beside the box, frames in pictures, long lists on the Mac, the bar of the texture editor, About, second buttons, places of editors → wed-ui-panes.md, gui-framework.md, wed-map-and-tce.md, decisions 57, 113, 132, 161, 162, 322
2026-12-31 | update | `WED_ToolOption`: sets of several choices and signs have a button that opens the editor of the table in a popup → wed-map-and-tce.md, decisions 372 and 373
2026-12-31 | fix | Preferences: a number that is being typed in a `WED_ToolOption` is written in its old unit before the unit changes, and label and value follow → wed-map-and-tce.md
2026-12-31 | fix | The widget beside the content keeps its width beside a wide panel (`AddContentTools`, horizontal policy `Fixed`) → gui-framework.md
2026-12-31 | fix | A panel at the bottom keeps the side of its button in the next window; no OpenGL widget calls WED's drawing inside Qt's layout code any more (`XWinQtCanvas::resizeEvent`) → gui-framework.md, decision 345
2026-12-31 | update | Hierarchy and properties do without much that only improved on Qt: double clicks on lists, the picture of a drag, waiting for the release of a key, ticks beside the box, frames in pictures, long lists on the Mac, the bar of the texture editor, About, second buttons → wed-ui-panes.md, gui-framework.md, wed-map-and-tce.md, decisions 57, 113, 132, 161, 322
2026-12-31 | fix | `WED_PopupEditor`: never an empty anchor for its popup, as Wayland ends WED for that; editors of the table fill their cell → wed-ui-panes.md, decision 162
2026-12-31 | fix | Closing a document or Restore Frames during the drag of a panel crashed in Qt; on the Mac a floating panel dragged to the bottom of a column stayed floating and left a gap → gui-framework.md, decision 346
2026-12-31 | fix | The library's list has a current row when it gets the focus from the Tab key with nothing selected, as Qt does it → wed-ui-panes.md
2026-12-31 | update | What a panel leaves goes to its neighbour, and heights after a drop are Qt's again; only properties beside another panel still get their width from the map → gui-framework.md, decisions 251 and 331
2026-12-31 | update | `WED_MapFrame`: tool grid, options bar and tilt buttons as Qt widgets, not in the window yet; `XQtStyle` draws the ">>" of a tool bar in the color of the text → wed-map-and-tce.md, gui-framework.md, decisions 375 and 376
2026-12-31 | fix | `WED_MapFrame`: the row behind ">>" stays open while the keyboard is in the bar, the Tab key follows the order of the options, and the tilt buttons have tool tips → wed-map-and-tce.md, decision 377
2026-12-31 | fix | Options of the map's tools keep decimals and units in the prefs, and hidden ones aren't stored → wed-map-and-tce.md, decision 380; its entry in the punch list is gone
2026-12-31 | update | Qt alone decides how wide the panels are in a small window; the layout is restored once, before the window is shown → gui-framework.md, wed-ui-panes.md, decision 360
2026-12-31 | fix | The layout of the panels is stored only if the user has changed it, not if the system has maximized the window → wed-ui-panes.md, decisions 174 and 360
2026-12-31 | update | Hierarchy and properties do without much that only improved on Qt: double clicks on lists, the picture of a drag, waiting for the release of a key, ticks beside the box, frames in pictures, long lists on the Mac, the bar of the texture editor, About, second buttons → wed-ui-panes.md, gui-framework.md, wed-map-and-tce.md, decisions 57, 113, 132, 161, 322
2026-12-31 | fix | `WED_PopupEditor`: never an empty anchor for its popup, as Wayland ends WED for that; editors of the table fill their cell → wed-ui-panes.md, decision 162
2026-12-31 | fix | Closing a document or Restore Frames during the drag of a panel crashed in Qt; on the Mac a floating panel dragged to the bottom of a column stayed floating and left a gap → gui-framework.md, decision 346
2026-12-31 | update | Escape that no widget in a panel uses gives the keyboard back to the map, and a held one does one thing only → gui-framework.md, wed-ui-panes.md, wed-map-and-tce.md, wed-mcp.md, decisions 378 and 379
2026-12-31 | update | Files without any user are gone: `CarbonMemMap.h`, `MemIStreamBuf.h`, `WED_GroupCommands.cpp.better`, `WED_TerraserverLayer`; what else has none is one entry in the punch list → utils-platform-and-files.md, wed-ui-panes.md, wed-map-and-tce.md, wed-network-and-filecache.md
2026-12-31 | update | The map's tools, options and tilt buttons are Qt widgets in the document window, and `WED_Map` is alone in its OpenGL area; screenshots of the MCP server are all made by Qt → wed-map-and-tce.md, wed-ui-panes.md, gui-framework.md, wed-mcp.md, decisions 390 to 392; four entries of the punch list are gone
2026-12-31 | fix | A typed option of a tool counts for an agent's click on the map also in a window that isn't active; the calls that ended edits in the old tables are gone → wed-mcp.md, gui-framework.md, wed-map-and-tce.md, decision 393
2026-12-31 | update | The map gets the mouse between the tilt buttons; what screenshots do with a minimized window; how the map gets its first tool → wed-map-and-tce.md, wed-mcp.md
2026-12-31 | fix | `WED_MapFrame`: on the Mac the options bar got higher with some tools if the text was enlarged, as `Strut` asked only a combo box and a text field; when Qt disables ">>" → wed-map-and-tce.md
2026-12-31 | update | `Strut` in `WED_MapFrame` asks plain widgets; Qt's widget round a faded scroll bar takes clicks until the next posted events → wed-map-and-tce.md, gui-framework.md
2026-12-31 | update | Why `Front` in `WEDQtTest` is slow on Wayland: Qt sleeps before each frame until KWin has taken the last one; it now draws one frame less → gui-framework.md, `docs/superpowers/qt-widgets/test-costs.md`
2026-12-31 | update | User manual (`src/WEDDocs/index.markdown`): text for the panels, the tools and their settings, the properties, the sign editor and all menus with their keys; its new pictures are still to be made → no article
2026-12-31 | update | Preferences: "Font size of map and previews", as tables have the system's font now; Align Airports and the name of a new airport → punch list; the manual says where new objects go
2026-12-31 | update | WED's own tables, text fields, scrollbars, buttons, the text engine OGLE and the cell editors for signs, lines and roads are gone; what the articles said about them too → gui-framework.md, wed-ui-panes.md, wed-design-principles.md, wed-map-and-tce.md
2026-12-31 | update | `GUI_Window::RequestCapture` and `GUI_AverageToLogical` are gone, only tests used them; those take `XWin::GrabWindow` now → wed-mcp.md
2026-12-31 | fix | Texts that still spoke of the old toolbar, tables and text fields; `mapWithoutScroller` looks at the first frame on the screen again → wed-map-and-tce.md, gui-framework.md, punch list
2026-12-31 | fix | The alerts about an apt.dat with problems, or one that can't be read, come after the import's command, not inside it → wed-import-export.md, decision 440, punch list
2026-12-31 | fix | A click on the map that leaves the selection as it was no longer marks the document as changed → wed-map-and-tce.md, decision 441, punch list
2026-12-31 | fix | No letter is in a menu twice any more, so Alt and a letter always start the command → wed-ui-panes.md, decision 442
2026-12-31 | fix | An upload that quitting cuts short: WED says that the airport may have arrived → wed-network-and-filecache.md, decision 443
2026-12-31 | update | Part 10 of the Qt port is done: where the pictures of the tools come from and the recipe for a tool; a doubled sentence about `mouse` is gone → wed-map-and-tce.md, wed-entities.md, wed-mcp.md, decisions 430 to 438, `docs/superpowers/qt-widgets/slice-report.md`
2026-12-31 | fix | `CreateBitmapFromDDS` checks the size of the picture before it counts the compressed bytes, which overflowed with the largest sizes; the file was refused before too. The article is right as it is → bitmap-texture-and-ddstool.md
2026-12-31 | fix | The row behind ">>" closes after a choice from a list also if Qt missed that the mouse left the bar (Mac) → wed-map-and-tce.md
2026-12-31 | fix | The options of a tool that is chosen while the row behind ">>" closes no longer stay hidden: that row closes without the animation → wed-map-and-tce.md
2026-12-31 | fix | The buttons that tilt the map can be seen on any map in the Mac's dark look → wed-map-and-tce.md
2026-12-31 | update | The current tool has the colors of a selection, also while its window isn't active (decision 401) → wed-map-and-tce.md
2026-12-31 | update | Two older faults of the map: "Show Map Area in Preview Window" with that window closed, and polygons over the text of the map tiles → punch list; pictures of part 10 → `docs/superpowers/qt-widgets/slice-report.md`
2026-12-31 | update | What only WED's own controls needed is gone from `GUI_Pane`, `GUI_Window`, `XWin`, `GUI_Clipboard` and the drawing functions: popups, the click trap, drags, tool tips, cursors, IDs, `Enable`; `map_tools.png` has only the half that is used → gui-framework.md, wed-map-and-tce.md, wed-mcp.md, wed-ui-panes.md
2026-12-31 | fix | Quitting during an upload: an answer that is there already is read, so its scenery ID is stored or told; the alert doesn't repeat what the form has shown → decision 443
2026-12-31 | fix | A tool may run no event loop when it gets a value: the note on `WED_ToolOption` said that it can → wed-map-and-tce.md
2026-12-31 | fix | The view of the map stays the same with save, close and open, at every zoom; one of the whole world doubled its width each time. Prefs of older versions that are wider than the world show the world → wed-map-and-tce.md, decision 450, punch list
2026-12-31 | fix | Repairs from the last review of the window layer and the panels: `DrawMenuBar`, `SwapBuffer` and `GetDesktop` are gone, variables set for Qt are taken back after the start, "wet" roads say "<no sidewalk>" (decision 470); what to look at when Qt is updated → `Building.md`
2026-12-31 | fix | MCP server: a value of a wrong type in an argument is an error and doesn't end WED any more; no request with an `Origin` is served; a full disk is seen when a file is closed; tools that can replace a file aren't announced as read-only. Two repaired bugs left the punch list → wed-mcp.md, decisions 460 to 462
2026-12-31 | update | gui-framework.md is split in three: panes, commands and drawing stay, the window layer on Qt is in qt-window-layer.md, tests and sanitizers in qt-tests.md. What the articles still said about WED's own controls is corrected → these three, index.md, wed-ui-panes.md, wed-map-and-tce.md, wed-entities.md, wed-core-services.md, wed-mcp.md, wed-design-principles.md, `src/README.txt`, punch list
2026-12-31 | update | `WEDQtTest.cpp` is split by area: the code of the tests in `WEDQtTest_*.cpp`, helpers and the two classes, whose order is the order of a run, in `WEDQtTest.h` → decision 463
2027-01-01 | fix | A window that is hidden, resized and shown again doesn't store its panels as the user's, also if Qt had a layout to do just then → wed-ui-panes.md, decision 475
2027-01-01 | fix | A panel that is dragged right after a window was opened isn't put back by Qt's copy of the stored layout, and doesn't crash on the Mac: a press has Qt forget the copy → qt-window-layer.md, `Building.md`, decision 476
2027-01-01 | fix | The layout of the panels was stored although the user had not changed it: after a look at the Texture tab, and rarely after `XWin::Resize` of a maximized window on Wayland → wed-ui-panes.md, decision 495
2027-01-01 | fix | An object without triangles, such as a lone light, has a box of no size instead of what was in the memory; that box also spoiled five of X-Plane's `.agp` files. New in the punch list: the height of an `.agp` without objects → utils-platform-and-files.md
2026-12-31 | update | A crash of `WEDQtTest` on the Mac prints its own stack, as macOS does not write a report for every one → qt-tests.md
2027-01-01 | update | The properties go through the document once after a command, not twice; `WED_PropertyModel::Fill` says whether it changed something → wed-ui-panes.md
2027-01-01 | fix | Only a press in the window itself, or in a floating panel of it, has Qt forget its copy of the layout, not one in any window → decision 476
2027-01-01 | update | The tests of `WEDQtTest` don't depend on their order any more, and eight of them wait for what happens instead of for a time, 70 s less on Wayland and 72 on X11 → qt-tests.md, `docs/superpowers/qt-widgets/test-costs.md`
2027-01-01 | update | `WEDQtTest`: 96 rows of `listEdits`, `keysOpenLists`, `setEdits` and `signEnds` are gone, after the code was broken on purpose to see that others notice → `docs/superpowers/qt-widgets/test-costs.md`, B2
2027-01-01 | update | An object with only lines or lights of its own (`VLINE`, `VLIGHT`) has no box either, so the map leaves it out though it could be drawn → utils-platform-and-files.md
2027-01-01 | fix | "Upgrade Jetways" says at which doors the new jetway docks. It was left to what was in the memory; found by UndefinedBehaviorSanitizer in `upgradeJetwaysOfAgp` → no article
2027-01-01 | update | The question of macOS after a crash that keeps WED from starting → qt-tests.md

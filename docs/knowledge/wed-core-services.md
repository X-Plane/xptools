# WED Core Services (app lifecycle, packages, library, resources, textures, prefs, enums)

> Source: `src/WEDCore/` (the non-object-model parts: `WED_AppMain`, `WED_Application`,
> `WED_Document` as a service host, `WED_PackageMgr`, `WED_LibraryMgr`, `WED_ResourceMgr`,
> `WED_TexMgr`, `WED_EnumSystem` / `WED_Enums.h`, `WED_Globals`, `WED_Messages.h`,
> `WED_Assert`, `WED_Errors`), plus `Interfaces/ILibrarian.h`, `ITexMgr.h`, `IDocPrefs.h`.
> Object model (`WED_Thing`, archive, undo, XML) is in [wed-object-model.md](wed-object-model.md);
> validation in [wed-validation.md](wed-validation.md).

## Things That Will Bite You

### Each document has its OWN TexMgr, LibraryMgr and ResourceMgr — only the PackageMgr is global
`WED_Document`'s constructor `new`s a `WED_TexMgr`, `WED_LibraryMgr` and `WED_ResourceMgr` for
that document. The one real singleton is `gPackageMgr` (a stack object in `main()` in
`WED_AppMain.cpp`, which sets the global in its constructor). What this means in practice:
- With N documents open, a package rescan runs N full library scans (each `WED_LibraryMgr`
  listens to `gPackageMgr` separately), and every asset/texture is loaded once per document.
- Get the managers through the document's `IResolver` magic names: `Resolver_Find("librarian" |
  "texmgr" | "resmgr" | "libmgr" | "docprefs")`, wrapped by `WED_GetLibrarian` / `WED_GetTexMgr` /
  `WED_GetResourceMgr` / `WED_GetLibraryMgr` in `WEDMap/WED_ToolUtils`. Don't hold them in statics.
- `WED_ResourceMgr` takes the `WED_LibraryMgr` pointer in its constructor. The destructor
  deletes TexMgr, then ResourceMgr, then LibraryMgr, and only after that broadcasts
  `msg_DocumentDestroyed`. A listener that handles `msg_DocumentDestroyed` (for example
  `WED_DocumentWindow`, which runs `delete this`) must not touch the managers from its destructor.

### `WED_ResourceMgr` never gets its invalidation messages
A bug, not a design choice (maintainer, 2026-09-25) — on [the punch list](../bug-punch-list.md). The fix must handle the dangling-pointer
problem described below.

`WED_ResourceMgr::ReceiveMessage` would `Purge()` on `msg_SystemFolderChanged` /
`msg_SystemFolderUpdated`, but nothing ever calls `AddListener` for it (not its constructor,
not `WED_Document`). That handler is dead code, and it has been since the class was added. So
after a package rescan, or even after changing the X-Plane folder, cached `.obj/.fac/.for/.pol/
.lin/.str/.agp` data stays until the document closes. The only targeted invalidation is
`Purge(vpath)`, which clears **objects only** (`mObj`). It drops each `.agp` that uses the object, and gives facades (`xobjs`, `tunnels`) the new one in place. An object that an `.agp` or facade names
by a path relative to itself is cached a second time, under its absolute path, and stays the old one. `WED_OrthoExport` calls it after rewriting
an `.obj`. A re-written `.pol` is not purged from `mPol`. Before you "fix" this by registering
the listener, read the next entry: a global `Purge()` frees objects that other caches and the
UI still point to.

### Resource-cache pointers are raw and long-lived, and some are unstable
`Get*()` return `const T*` into `unordered_map` values. Those are node-based, so a rehash leaves
the pointers valid. Callers (map layers, `agp_t::obj_t::obj`, `agp_t::fac_t::fac`,
`fac_info_t::xobjs`, `for_info_t::preview`) keep them across frames. Hazards:
- **Facade variants live in a `deque<fac_info_t>`**, not a vector: `GetFac(vpath, info, variant)` loads the variants before it that are missing, and an `.agp` and others keep the
  `fac_info_t*` of the first one, while `WED_LibraryPreview` asks for more. `XObj8*` variants are pointers, so for them it doesn't matter.
- Calling `Purge()` would leave all of the above dangling. That is one reason not to wire up the
  message handler naively.
- `WED_JWFacades` (jetway tunnel → facade map) is built once, lazily, on the first
  `GetJetwayVpath`. `Purge()` never resets it.

### Failed loads are not cached, so they retry every frame (mostly)
`GetFac`, `GetPol`, `GetLin`, `GetStr`, `GetFor` and `WED_TexMgr::LookupTexture` return
false/NULL without recording the miss. A missing asset or texture is re-opened from disk on
every redraw. That is slow on Linux and macOS: `FILE_case_correct` reads folders from `/` down for each file that isn't there, about 0.2 ms.
`GetObj`, `GetObjRelative` and `GetAGP` remember what they couldn't read (`mBadObj`, `mBadAGP`), so for each object there is only one look at the disk, whether the file has changed (`bad_files_t::IsKnown`). With 50000 objects
in view whose file is missing, a redraw took 10 s before and takes 0.3 s now. They are apart since the map tries each `.obj` as an `.agp` too, so a bad header is logged once by each.
The state of a file is taken *before* it is read: taken afterwards, a file that is finished in between would count as broken for good. A missing file can be added in other upper and lower case, which only
reading the folders shows. `LookForMissing` does that for each file once a second, in turns, and for at most 3 ms in 30: 1000 missing files take a few seconds for a round, and a redraw is as fast as without it. `GetDem` keeps
no grid of a file with contents that it can't read, only the file's size and time (`mBadDem`, the same class): while both are the same it returns false without reading. So a big broken file
doesn't slow down the map, and a repaired one works at once. A file that is there but can't be opened, that has no place on Earth, or that doesn't fit into the memory, is tried again each time (`retry`): that can go away without a new size or time, and it fails
fast. Whether it can be opened is asked before and after the read, as a virus scanner can let go of it in between. Each failure is logged once, until the file changes or the next export. `DSF_Export` starts with `ForgetBadFiles`, so each export reads all of them, and the objects, once more: a copy can keep the old time. An `.agp` without some of its objects is kept, with their names in
`agp_t::missing`. Each `GetAGP` asks for them, as cheaply as for a missing `.obj`, and reads the file again once one is there. **So the `agp_t *` from an earlier call can be gone after a later one for the same path:** don't keep it. (Nobody does.)
`WED_ObjPlacement` measures its object only once, for culling, and keeps for which resource that was, as an edit in the properties and undo don't call `SetResource`. While a file is missing (`visibleIsGuess`) it measures again whenever
`WED_ResourceMgr::CountFinds` has changed: a missing file has come, a file could be read that couldn't before, or the library was scanned again. Not at each redraw: the map asks that also for objects that it then finds too small to draw. A *broken* file that is repaired
counts only once something asks for it, so an object that is too small on the map until then keeps its guess of 10 m until one zooms in.
A missing facade in an `.agp` isn't looked for again. All on [the punch list](../bug-punch-list.md).

### What `GetAGP` returns has at least one tile
Its callers use `tiles.front()`. So a file without a tile, with a line for a tile (`ANCHOR_PT`, `CROP_POLY`, `OBJ_...`, `FAC...`) before the first one, or with `END_CUTS` but no cuts is refused, logged once, and shown as
missing. `mAGP` gets only what was read to its end. What is wrong with a single object or facade costs only that one: a number that doesn't exist, a facade with less than two points, a point farther than 10 km away, or 1000 m high or more
(`can_be_drawn`: drawing it would read past the end, never end or take seconds at each redraw; the highest in X-Plane's library has 4 m). A wall below 0 counts as 0. Old and new code gave the same for the 640 files of X-Plane 12's library (2026-12-29).
- An object that can't be loaded isn't in the tiles; only its name is in `missing`. So who replaces an `.agp` by its objects has to look there first, as `WED_DoBreakApartAgps` and `WED_DoConvertToJW` do.
  Validate doesn't: it only looks whether the `.agp` file itself is there.
- `MFS_int` and `MFS_double` don't move on at a word that isn't a number. So a loop with `MFS_has_word` alone never ends; use `has_number`.
- On Windows `max` is a macro (from `windows.h`), so `max(0, MFS_int(&s))` reads two numbers.
- `LOG_MSG` begins with an `if`, so an `else` behind it without braces belongs to that.
- `WED_LibraryMgr::GetResourcePath` returns nothing for a folder of the library, and `GetNumVariants` 0; a damaged file can name one as its object or facade. `GetObj` and `GetFac` return false for it before they check the variant.

### `WED_TexMgr` keys on the path string alone and ignores `flags`
(On [the punch list](../bug-punch-list.md).) The cache key is the `path` exactly as passed. It isn't normalized, and relative and absolute
spellings of the same file make separate entries. The `flags` (wrap, mipmap, linear, compress)
are **not** part of the key, so whoever loads a file first decides its sampling for everyone
(for example `WED_TCE` asks without `tex_Linear|tex_Mipmap`, `WED_PreviewLayer` asks with them).
A `TexRef` is a raw `TexInfo*`. `DropTexture` (used only by `WED_OrthoExport`) frees it, so any
cached `TexRef` dangles. The TexMgr listens to nothing. Relative paths resolve through
`gPackageMgr->ComputePath(package, …)` **at load time**. The destructor calls `glDeleteTextures`,
which needs a live shared GL context (see the start-window note under Architecture).

### Package indices are positional and get re-sorted
`WED_PackageMgr` addresses packages by an `int` into custom, then global, then default lists.
Each list is sorted by `SortPackageList`: packages with an airport (earth.wed.xml or apt.dat)
first, pure libraries last, then case-insensitive name order. That is **not**
`scenery_packs.ini` order. Any rescan that changes the list shifts the indices.
`WED_LibraryMgr::res_info_t::packages` rebuilds its data on rescan, but UI state that stores an
index can end up pointing at a different package. The box with the libraries in `WED_LibraryPanel` has such indices, so it is
filled again on `msg_LibraryChanged` and keeps the choice by name.

### `WED_StartWindow::Activate` calls `gPackageMgr->Rescan()` every time it gets focus
If the Custom Scenery listing changed on disk, this broadcasts
`msg_SystemFolderChanged`, and every open document does a full library rescan, which is slow on
big installs. If nothing changed, nothing is broadcast. So an edit to a pack's `library.txt`
that doesn't change the package list is **not** picked up. Only `Rescan(true)` (used by
`WED_OrthoExport` after it adds resources) forces a library rescan. What counts as a change of an entry: its name, disabled, and whether
it has an `earth.wed.xml`, an `apt.dat` or a `library.txt` now. So the first save or export of a package is one too.

### The X-Plane folder can't be changed with documents open
`wed_ChangeSystem` is refused while a document is open. The check is in `WED_StartWindow`, which knows the open documents (`sDocs`):
`CanHandleCommand`, which greys the menu item, `ShowPage`, which greys the buttons and says why, and once more at the start of `HandleCommand`, as
buttons don't ask `CanHandleCommand`. It is not in `WED_PackageMgr::SetXPlaneFolder`, so code that calls that directly has to check by itself.

`SetXPlaneFolder` requires `Custom Scenery/` and `Resources/default scenery/` (`Global Scenery`
is optional). It then calls `Rescan(true)`, which always broadcasts. With a document open:
- `WED_Document::mFilePath` was computed once in the constructor, so **Save would still write to the
  old install**.
- `ILibrarian::LookupPath`/`ReducePath`, `WED_LibraryMgr::CreateLocalResourcePath`, TexMgr
  relative loads, and scenery export would **resolve against the new install**.
- Each LibraryMgr would rescan the new install, including a local package of the same name that may
  not exist there. The ResourceMgr and TexMgr caches would keep the old install's assets (see above).

`Rescan` sends its message before it reads the version from `Log.txt`, so a listener still gets the old `GetXPversion()`. And it sends
nothing if the folder is gone: ask `HasSystemFolder()`. The start window does both after a change, and each time it becomes active.

### `library.txt` parsing: things you'd expect to work differently
All in `WED_LibraryMgr::Rescan`:
- An `EXPORT*` line whose rpath climbs out of the pack (`../`, per `is_no_true_subdir_path`)
  does a `break`. That **stops parsing the rest of that `library.txt`**, not just the one line.
  A bug — it should skip just that line (maintainer, 2026-09-25); on [the punch list](../bug-punch-list.md).
- `EXPORT_EXCLUDE` is treated like `EXPORT` (the item is added). `EXPORT_*_SEASON` lines count
  only if the season token contains `"sum"`. `EXPORT_BACKUP` never adds a variant, and a later
  non-backup export replaces the backup's paths.
- Disabled packs (`SCENERY_PACK_DISABLED` in `scenery_packs.ini`, matched on the last directory
  component only) are skipped. Only custom packs can be disabled.
- Status: once a default (LR) pack exports a vpath, **its** status wins and overrides a custom
  library's higher status ("LR libs will always override/downgrade", WED-1123). Otherwise the
  highest status seen wins. `is_customized` marks an LR vpath that a third party also exports.
- `PUBLIC <yyyymmdd>` marks an item "New" until that date. The "now" it compares against uses
  0-based `tm_mon`, so "new" lasts roughly one month longer than written.
- rpaths get `FILE_case_correct`ed in place, because derived texture paths are later opened
  with case-sensitive `fopen`. Trailing non-ASCII and whitespace are stripped
  (`WED_clean_rpath`, WED-1248).
- `real_paths[0]` (the default variant used for previews) comes from the **first pack scanned**.
  With the sort above, that means a custom library that exports the same vpath beats the LR
  default. Local-package files are scanned **last**, so a local file whose relative path matches
  an existing vpath becomes an extra variant, not variant 0.
- The local package is walked recursively. Every file with a known suffix (`obj agp fac for str
  lin pol ags agb`, plus `net` under `ROAD_EDITING`) becomes a public vpath equal to its path
  relative to the pack. `ResourceMgr::GetObjRelative` has a long comment about the resulting
  ambiguity between vpaths and asset-relative paths.

### Status semantics differ between browsing and validation
`res_status` is ordered on purpose: Private < Deprecated < SemiDeprecated < Public < New.
`GetResourceChildren` (library browser) shows only `>= status_Public`, so SemiDeprecated is
**hidden**. `IsResourceDeprecatedOrPrivate` (validation, gateway) flags only
`< status_SemiDeprecated`, so SemiDeprecated **passes**. A vpath that isn't in the table
at all counts as "deprecated or private". `::FLATTEN::.pol` is special-cased as default and public
(`CheckFlattenPolygon`). `GetResourcePath` returns empty on a case mismatch even though X-Plane
itself is case-insensitive here. `GetResourcePath`/`GetObj`/`GetFac` check the variant index
with `DebugAssert` only, which compiles out in release builds, so an out-of-range variant is UB there.

### The library scan mutates the global enum system
`WED_LibraryMgr::RescanLines` calls `ENUM_Create(LinearFeature, …)` for every public
`lib/airport/lines/NN_*.lin` and `lib/airport/lights/slow/NNN_*.str` whose number has no enum
yet. The description is synthesized from the file name. `RescanSurfaces` calls
`ENUM_Import(Surface_Type, …)`. Consequences:
- `ENUM_Init()` must run before the first `WED_LibraryMgr` is constructed (`main()` guarantees it).
- In the `WED_Document` constructor the LibraryMgr is created **before** `Revert()` loads the
  XML. That order matters, because enum properties are stored in XML **by description**
  (`WED_PropIntEnum::ToXML` writes `ENUM_Desc`, and reading uses `ENUM_LookupDesc`). A document
  that uses a library-derived line type loads correctly only if that library is present. If it
  isn't, the property reads back as -1, silently.
- Runtime-created enum ints depend on scan order, so they are valid only within one session.
  They are never removed, even if you switch X-Plane folders.

### Enum descriptions are a file format, and they must be unique within a domain
The full enum rules (the double expansion of `WED_Enums.h`, the (domain, description)
de-duplication that shifts every later constant by one, why 0 is never a valid member, which
forms get persisted) are in [wed-entities.md](wed-entities.md#enum-system-invariants) and its
"What is persisted" table. What matters here:
- Renaming an enum's description text breaks loading of existing `earth.wed.xml` files (see
  above). The export value (third `ENUM` argument) must not change either: apt.dat and DSF I/O
  use it (`ENUM_Export`/`ENUM_Import`), and `WED_PropIntEnumBitfield` writes it to XML. The
  "Ben says: EXPORT values do NOT have to match" comment in `ENUM_Create` is only about the
  de-duplication path. Re-creating an existing (domain, description) with a different export
  value returns the old entry instead of asserting.
- Binary undo (`ReadFrom`/`WriteTo`) stores the raw int.

### The order of steps in `Save` matters
`earth.wed.xml` and `earth.wed.bak.xml` must both be complete files at any time. Details are under "Save" in
[wed-object-model.md](wed-object-model.md#persistence-earthwedxml). `Panic()` (the undo system
blew up) writes `earth.wed.crash.xml`, and must not show anything.

### `TryClose` deletes the document synchronously
`TryClose` calls `AsyncDestroy()` and then immediately `delete this`, because async destruction
didn't run destructors in all cases (commit e166f33d7). The `GUI_Destroyable` destructor removes
the pending entry. `WED_DocumentWindow::Closed()` calls `TryClose`, and that deletes the window
from inside its own callback (via `msg_DocumentDestroyed`). Nothing may touch `this` after
`TryClose` returns true. `WED_Application::CanQuit` → `TryCloseAll` iterates over a **copy** of
the document set for this reason.

## Architecture

### Startup order (`WED_AppMain.cpp` `main`)
1. Platform init, `GUI_InitClipboard`, open `WED_Log.txt` next to the executable.
   Then `XQt_Init`, which logs the versions, and `XQt_CheckGL`; without usable OpenGL WED ends with exit code 1.
   The arguments come from `XQt_Arguments`, as `argv` isn't UTF-8 on Windows.
2. Construct `WED_Application app`, then `WED_PackageMgr pMgr(NULL)`, which sets `gPackageMgr`.
3. `GUI_Prefs_Read("WED")`, then `WED_Document::ReadGlobalPrefs()`.
4. `WED_MakeMenus`, then create `WED_StartWindow`, which takes the menu bar in its constructor. It is a window of Qt widgets without OpenGL;
   the shared context of `XQt_Init` keeps the textures. Until step 9 it shows only the messages.
5. `pMgr.SetXPlaneFolder(pref "packages/xsystem")`, `SetRecentName`.
6. `gFileCache.init()` (see [wed-network-and-filecache.md](wed-network-and-filecache.md)).
7. `WED_AssertInit()` (installs the handler that turns `Assert`/`DebugAssert` into an alert plus a
   `wed_assert_fail_exception`), then `ENUM_Init()`.
8. `*_Register()` for every persistent class (`REGISTER_LIST` / `REGISTER_LIST_ATC`).
9. `start->ShowMessage(string())`. An empty message shows the packages, or the page to choose the X-Plane folder, **and** handles
   `--package <name>` autostart by dispatching `wed_OpenPackage`. That is why this call comes
   after enum init and class registration: it can open a document.
10. `app.Run()`. On exit: write `packages/xsystem` and `Recent`, `WriteGlobalPrefs`,
    `GUI_Prefs_Write`, end the downloads (`gFileCache.shutdown()`), and return. The log closes after that, when `app` is gone too: an upload whose document is still open writes to it until then.

On Linux the signal handler (`src/linuxinit/initializer.cpp`) names the signal on stderr and lets it through, so a crash has the right
exit code. It doesn't flush `WED_Log.txt`, but the log is line-buffered on Linux and the Mac, so its end is there anyway.
If the X server goes away while WED runs, Qt usually ends the event loop with 1. WED then ends in order, writes its prefs, and returns that 1 (`GUI_Application::Run`). On Wayland Qt
ends the program at once with `_exit(-1)`: exit code 255, and no prefs are written.

Asserts that fire during the package scan in step 5 use the default handler, not WED's.
Global prefs are written **only** at a clean shutdown, so a crash loses them.

### App vs. document lifecycle
`WED_Application` is thin. `OpenFiles` is empty. It handles the help/URL commands, About
(`WED_ShowAbout`), Preferences (`WED_ShowSettings`), and `CanQuit`: first `WED_StartWindow::CanQuit`, which ends an open rename, then
`WED_Document::TryCloseAll`. Documents are opened by `WED_StartWindow::HandleCommand
(wed_OpenPackage)`, which runs `new WED_Document(name, bounds)` and then `new
WED_DocumentWindow`. A doc that's already open just gets its window shown. The constructor does
this, in order:
build the managers → `Revert()` (loads the XML, or creates root/selection/choices/world, then
`WED_Repair`, then broadcasts `msg_DocLoaded`) → if there is no XML but the pack has apt.dat,
offer `WED_SceneryImport` → purge undo/redo → (`WITHNWLINK`) start `WED_Server` **only for the
first open document**. The window doesn't exist yet during the constructor's `msg_DocLoaded`, so
`WED_DocumentWindow`'s constructor reads prefs itself. Later `Revert` calls reach it through the
message. Possible off-by-one in the import prompt's package search: the loop runs `this_pkg`
from `CountCustomPackages()` down to 1, so it never checks index 0 and does check one index past
the custom list. Confirmed bug (maintainer, 2026-09-25) — on [the punch list](../bug-punch-list.md), high priority.

### Preferences (`IDocPrefs`, implemented by `WED_Document`)
- There are two stores. Per-document `mDocPrefs` / `mDocPrefsItems` are saved in the
  `<prefs>` element of `earth.wed.xml`. The global `sGlobalPrefs` (static in `WED_Document.cpp`)
  is saved in the `[doc_prefs]` section of the `GUI_Prefs` file.
- The default `type` is `doc|global`. **Every write goes to both**, so the last value any
  document wrote becomes the default for new documents. Reads try doc first, then global.
  `ReadIntPref` has a special case: when a value comes from *global*, `doc/export_target`
  returns `wet_latest_xplane` and `map/obj_density` returns the caller's default, so new docs
  don't inherit "unusual" settings. `ReadDoublePref` and `ReadStringPref` have no such filter.
  Int-set prefs are doc-only. `doc/xml_compatibility` is never written globally, because WED
  2.0–2.2 would read it and give false warnings.
- Writing a pref does **not** mark the doc dirty. The window, the map, the 3D preview and the hierarchy write their state at
  `msg_DocWillSave` (`WED_DocumentWindow::ReceiveMessage`). `SetDirty()` sets
  `mPrefsChanged` explicitly (the export-target menu uses it).
- `msg_DocWillSave` and `msg_DocLoaded` carry `reinterpret_cast<uintptr_t>(static_cast<IDocPrefs*>(doc))`.
  A receiver must cast it back to **`IDocPrefs*`**, never to `WED_Document*`: the class has
  multiple and virtual bases, so the pointer values differ.
- App-wide settings are plain globals: `gIsFeet`, `gInfoDMS`, `gFontSize` (clamped 10–18),
  `gCustomSlippyMap` and `gOrthoExport` live in the `[preferences]` section. They are *defined*
  in `WED_Document.cpp` but declared in `WED_Globals.h`. `gModeratorMode` is **not persisted**
  and resets every launch.
- **Preferences writes straight into these globals, at each change,** and there is no OK. They reach the file only when WED ends. After a change of units, coordinates or font size
  `RedrawAll` in `WED_SettingsDialog.qt.cpp` draws every OpenGL widget and every view of a model again. Not included: the text below the
  library preview. A new tile URL counts for a map only when Custom is chosen again, as `WED_SlippyMap::SetMode` copies it.
- `gIsFeet` also decides how typed lengths are read, so all open edits end before it changes (`WED_DocumentWindow::EndAllEdits`).
- `gExportTarget` (defined in `WED_Globals.cpp`) is **one process-wide value**, but it is stored
  per document as the int pref `doc/export_target`, loaded by `WED_DocumentWindow` and written in
  that doc's `msg_DocWillSave`. With two docs open, whichever loaded last sets it, and saving
  either doc records that value. Its lifecycle, the code that silently switches it to
  `wet_gateway`, and how to add a target are in
  [wed-import-export.md](wed-import-export.md#the-export-target-is-a-global-it-is-sticky-and-some-code-switches-it-for-you).

### `ILibrarian` is path translation, not the library
`ILibrarian` (implemented by `WED_Document`) only converts between package-relative and absolute
paths. It is not the library. `LookupPath` = `gPackageMgr->ComputePath(package, rel)`: a path is
treated as absolute only if `rel[1]==':'` (a Windows drive), so a POSIX absolute path gets
glued under the package. `ReducePath` makes a `../`-relative path with `/` separators, and
returns the input unchanged if it is on a different Windows drive. On macOS, `ReducePath` runs
`popen("cd '<pkg>'; pwd -P")` to resolve symlinks the way NSOpenPanel does. That is a shell
spawn on every call. It breaks on a package path containing `'`, and if the `cd` fails, `pwd`
prints the cwd. Virtual library paths (vpaths) are a separate thing, handled by
`WED_LibraryMgr` (`GetResourcePath(vpath, variant)` returns the absolute file).

### `WED_PackageMgr`
It scans `Custom Scenery` (each pack also gets `hasXML` / `hasAPT` / `hasAnyItems`(library.txt)
flags and `scenery_packs.ini` disabled flags), plus `Global Scenery` and
`Resources/default scenery`. Only the default list counts as "default"
(`IsPackageDefault`). `hasPublicItems` is **not** set by the package scan. It is set as a side
effect of any document's `WED_LibraryMgr::AccumResource` (`AddPublicItems`), so the library
filter list has no per-pack entries until a document is open, and the flag is never cleared.
`CreateNewCustomPackage` / `RenameCustomPackage` broadcast `msg_SystemFolderUpdated`. `Rescan`
broadcasts `msg_SystemFolderChanged` only when the list changed or `alwaysBroadcast` is set.
If the system folder vanishes, `Rescan` just sets `system_exists=false` and broadcasts nothing.
It also reads the X-Plane version from the start of `<xsystem>/Log.txt`
(`GetXPversion`, reported to the gateway as `validatedAgainst`).

### Messages (`WED_Messages.h`) and who listens

| Message | Sent by | Received by |
|---|---|---|
| `msg_SystemFolderChanged` / `msg_SystemFolderUpdated` | `WED_PackageMgr` | every `WED_LibraryMgr` (full `Rescan`), `WED_StartWindow` (fills its list). **Not** the ResourceMgr, TexMgr or map layers |
| `msg_LibraryChanged` | `WED_LibraryMgr::Rescan` (end) | only `WED_LibraryPanel` |
| `msg_DocWillClose` (before `TryClose` asks whether there are changes; the document can stay open) | `WED_Document` | `WED_DocumentWindow` (saves a name that is being typed) |
| `msg_DocLoaded`, `msg_DocWillSave` | `WED_Document` | `WED_DocumentWindow` (state of window, map, 3D preview and hierarchy, export target) |
| `msg_DocSaveDone` | `WED_Document::Save` (end, also if it failed) | `WED_DocumentWindow` (title) |
| `msg_DocumentDestroyed` | `~WED_Document` | `WED_DocumentWindow` (deletes itself), `WED_StartWindow`, and every dialog that keeps the document or its objects: imports, validation, Gateway export, metadata update |

`msg_PackageDestroyed` is declared but never sent. Private message IDs start at
`WED_PRIVATE_MSG_BASE`. Messages are delivered synchronously (see [gui-framework.md](gui-framework.md)).

### `WED_ResourceMgr` loading notes
- `LoadObj` balances unmatched `ANIM_begin` with synthetic `ANIM_end` commands, so broken assets
  don't unbalance the GL matrix stack. It resolves textures with `process_texture_path`:
  strip the extension, apply `../`, then try `.dds`, then `.png`, and fall back to `.bmp`. If
  there is only `texture_draped`, it is copied to `texture`, and the reverse.
- Objects referenced from `.fac` / `.agp` / `.str` go through `GetObjRelative`. If the name is a
  known vpath it is loaded as a vpath. Otherwise it is resolved relative to the parent asset's
  real path and cached in `mObj` **under that absolute path**, so `mObj` keys mix vpaths and
  absolute paths.
- `GetObj` refuses anything whose third-from-last character isn't `o`/`O`, a cheap way to skip
  `.agp`. It indexes `vpath[size()-3]` with no length check.
- `WritePol` writes a `.pol` file but doesn't update `mPol` or ask for a rescan. The caller has
  to do that (ortho export calls `Rescan(true)` from `~DSF_export_info_t`).

## Other WEDCore files: where they're covered
- `WED_Thing`, `WED_Archive`, `WED_UndoMgr`/`UndoLayer`, `WED_Persistent`, `WED_XMLReader/Writer`,
  `WED_Buffer`/`FastBuffer`: [wed-object-model.md](wed-object-model.md).
- `WED_PropertyHelper` (property items, XML names, enum properties):
  [wed-entities.md](wed-entities.md).
- `WED_Validate*`: [wed-validation.md](wed-validation.md).
- `WED_Clipping`, `WED_GISUtils`, `WED_HierarchyUtils`: geometry helpers used by the entities and
  export ([wed-entities.md](wed-entities.md), [wed-import-export.md](wed-import-export.md),
  [utils-geometry.md](utils-geometry.md)).
- `WED_TCEDebugLayer`: [wed-map-and-tce.md](wed-map-and-tce.md). `WED_Orthophoto`, `WED_Sign_Parser`:
  [wed-entities.md](wed-entities.md) / [wed-import-export.md](wed-import-export.md).
- **Objects can't be copied and pasted.** Cut, Copy and Paste are for text fields only, and Qt does it (`GUI_QtFocus`,
  [qt-window-layer.md](qt-window-layer.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth)). `GUI_Clipboard` has no user in WED but its tests.
- `WED_Errors`: `wed_error_exception` (fixed 1 KB message) and `WED_ReportExceptionUI`.
  `WED_Globals.h` also holds DEV-only `debug_mesh_*` helpers that feed `gMeshPoints` / `Lines` /
  `Polygons`, drawn by the debug layer.

## Connections to Other Systems

- **Design rules** ([wed-design-principles.md](wed-design-principles.md)): the stated rules for new code and reviews that this subsystem's conventions should follow — command ownership, pointer vs ID, class vs interface casts, error handling, layering, per-doc prefs, platform reference.
- [wed-object-model.md](wed-object-model.md): `WED_Document` owns the `WED_Archive` and
  `WED_UndoMgr`. `Revert` loads through them inside an undo command. Enum properties persist by
  description.
- [wed-map-and-tce.md](wed-map-and-tce.md): the preview and structure layers are the biggest
  consumers of `WED_ResourceMgr` and `ITexMgr`, and they hold raw cache pointers across frames.
- [wed-ui-panes.md](wed-ui-panes.md): `WED_StartWindow` (opens docs, changes the X-Plane folder,
  rescans on activate), `WED_DocumentWindow` (pref round-trip, export-target menu),
  `WED_LibraryPanel` / `WED_LibraryPreview`.
- [wed-entities.md](wed-entities.md): entities query the ResourceMgr (`GetFac`, `GetObj`) for
  sizes and walls. Line and surface enums come from the library scan.
- [wed-validation.md](wed-validation.md): relies on `IsResourceDeprecatedOrPrivate`, `IsResourceDefault`,
  and package paths.
- [wed-import-export.md](wed-import-export.md): exports resolve paths through `ILibrarian` /
  `gPackageMgr`. Gateway code overrides `gExportTarget`. Ortho export writes assets and then
  forces `Rescan(true)`, `Purge(vpath)` and `DropTexture`.
- [wed-network-and-filecache.md](wed-network-and-filecache.md): `gFileCache.init()` in startup,
  and `WED_Server` created by the first document.
- [gui-framework.md](gui-framework.md): `GUI_Broadcaster`/`GUI_Listener` (listeners unregister
  in their destructors), `GUI_Destroyable`, `GUI_Prefs`.
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md): `WED_TexMgr` loads through
  `TexUtils` (`LoadTextureFromFile`, plus DDS/KTX2 direct upload under `LOAD_DDS_DIRECT` /
  `LOAD_KTX2_DIRECT` in `Obj/XDefs.h`).
- [utils-platform-and-files.md](utils-platform-and-files.md): `MF_*` directory iteration,
  `FILE_case_correct`, and the `x_fopen` wrapper.
- [dsf-library-and-dsftool.md](dsf-library-and-dsftool.md): the DSFLib writer reports
  out-of-range values only through `Assert`, so inside WED a bad DSF export reaches
  `WED_AssertHandler_f` (installed by `WED_AssertInit`), which shows an alert and **throws**
  `wed_assert_fail_exception`.

# Bug Punch List

Bugs confirmed (or suspected and worth verifying) during knowledge-base compilation and
triage. Not fixed yet. Each entry links to the knowledge article that describes the mechanism.
When a bug is fixed, delete its entry and update the article in the same commit.

## High priority

### A tree outside of the elevations of its terrain stops the export with an assert
Seen in a test, 2026-12-29. A forest of points gets the heights from the first terrain whose bounds touch its own (`ters` in `src/WEDImportExport/WED_DSFExport.cpp`). `xy_nearest` returns
`DEM_NO_DATA` (-32768) for a tree outside of the elevation file or in a gap of it, and nobody looks at that. The DSF writer can't take such a height: its `Assert` throws in the middle of the export.
The `.txt` of an upload gets -32768 as the height. To decide: which height such a tree has, or leave out all heights of this forest.
In the same place: the text for an upload has 14 numbers for each such tree, but the array has only 4. The other 10 are whatever is in memory behind it (0 in the test). 14 is only a sign for the DSF writer.
See [wed-import-export.md](knowledge/wed-import-export.md#an-export-that-gives-up).

### macOS: Shift+Cmd+Q logs out when "Make Regular Poly" is disabled
`src/WEDWindows/WED_Menus.cpp:122` gives this command Shift+Cmd+Q, which is also the system's shortcut for "Log Out...".
- **Observed**, 2026-12-24, in the system log, once in each of two builds: while a test program sent keys to WED from inside the process,
  WED asked `loginwindow` to log out ("Received a kAELogOutEvent", with WED's process id). The logout began and stopped
  at a program that didn't quit. "Make Regular Poly" was disabled in both, as listed right after.
- **Inferred:** the key was Shift+Cmd+Q. AppKit gives a key to the first enabled menu item that has it; with WED's item disabled that is the one
  in the Apple menu.
- **Not known:** which of the two wins when "Make Regular Poly" is enabled, and what a real keyboard does. Don't try it in a session that matters:
  a logout quits every program.

The shortcut hasn't been changed; that needs a decision. Orthogonalize (Cmd+Q, line 121) clashes with Quit in the same way.

### A view of the whole world doubles its width with each save and open
Save a package while the map shows about the whole world, as it does for a new, empty one, and open it again: the view is twice as wide, and so on.
Measured with MCP on Linux, 2026-12-25, in windows of 1800x700 and 900x1000, from 180 degrees to each side: 360, 718, 1435, 2867.
New packages take the last saved view, so it also grows from one to the next: the map is then a dot in the middle, and points 60 pixels apart are the same place for the shape tools, until the user zooms in.
No scenery is harmed, but every user can get it by saving a package before zooming in.
Cause: when the map shows more than half of the world (`mMapSize` above `THR_WAGNER`), `WED_MapZoomerNew::PixelToLL` divides the longitude by `wagner_proj_mult`, which is 0.5 at the poles.
`GetMapVisibleBounds` takes the widest of the corners and the middles of the sides, so it reports twice the real width. `WED_MapPane::ToPrefs` saves that, and `FromPrefs` shows it with `ZoomShowArea`.
Fix: store what `ZoomShowArea` needs to show the same view again (the middles of the left and right side), or limit it to the world's bounds. Files that have such a view already need the limit when they are read.
Priority: not data loss, but fix it with the map's frame in part 10 of the Qt port at the latest.

### Airport metadata edits bypass undo
`WED_Airport::AddMetaDataKey` / `EditMetaDataKey` (`src/WEDEntities/WED_Airport.cpp`) —
confirmed 2026-09-25. They mutate `meta_data_vec_map` without calling `StateChanged()` first,
so edits made inside commands aren't captured. The heuristics of a pack export with the Gateway as target
(country codes, for example) still do that: `UndoToMark` can't revert them. The upload to the Gateway, Update Metadata and
"Add Metadata" call `StateChanged()` themselves and can be undone. Fix: call `StateChanged()` before mutating (as
`WED_Airport::SetNthProperty` does).
See [wed-entities.md](knowledge/wed-entities.md#writing-value-directly-bypasses-undo).

### Audit `doc/xml_compatibility` — may be stale since 2.5
`WED_DocumentWindow` `msg_DocWillSave` handler writes a hard-coded `205`. Policy (2026-09-25): bump
on every format change. Check what 2.6 / 2.7 added since the 2.5 tag — new `DEFINE_PERSISTENT`
classes, new `XML_Name(...)` attributes/elements, new enum descriptions in `WED_EnumSystem` /
`WED_Enums.h` — and bump to the right minimum version if any would be dropped or break an older
WED. Also consider moving the version check ahead of / into the load-failure path so an unknown
class reports "file is from a newer WED" instead of "Create obj failed."
See [wed-object-model.md](knowledge/wed-object-model.md#format-compatibility-rules-non-obvious).

### A choice that WED has no name for (-1) is still unsafe outside of Save
From source, 2026-12-29. `Save` leaves such a value out and tells the user (decision 203). What is left:
- a `WED_PropIntEnumBitfield` with such a member writes -1 (`ENUM_ExportSet`), which reads back as all members, and the user is only told after it has been read back;
- `WED_AirportNode::GetResource`, `WED_TaxiRoute::GetNthProperty` (runway) and `WED_MCPDocJson.cpp` use the NULL of `ENUM_Desc(-1)`.
No import is known that puts -1 into a bitfield: the XML reader and apt.dat import filter it.
See [wed-object-model.md](knowledge/wed-object-model.md#format-compatibility-rules-non-obvious).

### `README.dsf2text` (shipped to users) is wrong in four places
`src/DSFTools/README.dsf2text`, confirmed against the code 2026-09-25:
- `HEIGHTS` default is step 1.0, min 0.0 (range 0..65535 m), not "1.0 -32758.0".
- `DIVISIONS 8` gives 8×8 = 64 grid cells, not "sixteen point pools".
- `OBJECT_MSL/AGL` field order is `<type> <lon> <lat> <elevation> <heading>`.
- The pipe example `./DSFTool -DSFTool foo.dsf -` should say `-dsf2text`.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#where-readmedsf2text-disagrees-with-the-code).

### Jetway import maps every style code to the wrong facade
`WED_FacadePlacement::ImportJetway` (`src/WEDEntities/WED_FacadePlacement.cpp`) — confirmed
2026-09-25. For apt.dat row 1500 without a vpath, the fallback `switch (apt_data.style_code)`
maps 0→`Jetway_1_glass`, 1→`Jetway_1_solid`, 2→`Jetway_2_glass`, 3→`Jetway_1_solid`. X-Plane's
codes (= the facades' `#cabin` tags, which export writes) are 0 = light_solid (`Jetway_1_solid`),
1 = light_glass (`Jetway_1_glass`), 2 = dark_solid (`Jetway_2_solid`), 3 = dark_glass
(`Jetway_2_glass`). Round trips swap glass/solid; code 3 also loses the second tunnel.
Fix: correct the table (or pick the library jetway facade whose `#cabin` matches).
See [wed-import-export.md](knowledge/wed-import-export.md).

### DSF import doesn't decode fractional string spacing
`WED_DSFImport` passes the DSF string-spacing parameter straight to `SetSpacing`, but export
(12.1.2 / Gateway targets) encodes fractional spacing as `10000 + round(128*s)`, so re-imported
strings get spacing ≥ 10000 m. Also `WED_PreviewLayer` uses `< wet_xplane_1200` for integer
spacing while export uses `> wet_xplane_1200` — they disagree at exactly the 12.00 target.
See [wed-import-export.md](knowledge/wed-import-export.md#dsf-export-tiling-clipping-and-the-safe-bounds).

### Ortho export leaves stale DDS / .pol after reshaping
`WED_OrthoExport` regenerates the DDS only when the source image is not older than the output
(file dates) and writes the `.pol` only if none exists. Changing the polygon's UV crop, decal, or
other `.pol` settings with the same source image leaves stale output. Fix: key regeneration on
the crop/params too (or always rewrite).
See [wed-import-export.md](knowledge/wed-import-export.md).

### Main-thread blocking waits on network
`WED_DoInvisibleUpdateMetadata` busy-spins on `gFileCache.request_file`; `ReadCIFP` (validation) uses
`sleep_for` in a loop on the main thread. UI freezes.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### DSFLib: 7z extraction failure returns `dsf_ErrOK` and leaks
`DSFReadFile`'s 7z path (since `be66053ad`) reports success on a failed extract and leaks the
extracted buffer.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#7z-compressed-dsfs-use_7z-set-in-objxdefsh).

### DSFLib: a damaged binary DSF crashes the reader
Priority: medium. WED crashes, or hangs, in Import DSF, Import Scenery and Import Roads, and unsaved work is lost. Not reachable from a Gateway pack, which only has a text.
`DSFReadFile` (`src/DSF/DSFLib.cpp`) trusts the sizes and indices in the file. Seen 2026-12-28 with a file of 372 bytes: `planarData.back().resize(aSize * pCount)` (`:618`, `:637`) with a size of
0x7fffffff, and `planeScales[n]` (`:621`, `:641`) for a pool without a `SCAL` atom, an access violation. 31 of 300 random changes of one byte crash `DSFTool --dsf2text`, though it also runs `PointPoolInfo_f` (below).
By reading only: `DECODE_SCALED_CURRENT` and `DECODE_SCALED32_CURRENT` never check the index against the size of the pool, commands before the first pool is selected use `planeDepths[0xFFFF]`, pools can have
fewer planes than the callbacks read, atoms can be longer than the file, and `GetNextString` can run past the end of its table.
Fix: check them all while reading, and return an error. `DSF_Importer` checks only the order of the commands and the types.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#the-reader-trusts-the-file).

### DSFTool: `PointPoolInfo_f` reads out of bounds
Reads `planeScales[p][3]` on 3-plane draped-object pools — hit on every `--dsf2text` of an overlay
with draped objects. Its local `is_overlay` flag also means the opposite of its name.
The `HEIGHTS` line it prints is therefore random. DSF -> text -> DSF of an overlay that mixes draped and MSL objects can
get 1 m height steps, which lowers MSL objects by up to 0.96 m (seen on synthetic files only). Suggested fix: skip pools
without a height plane in the loop at `DSFLib.cpp:702`. Then also stop ignoring that line in
`test/mcp/compare_parity.py` (`Comparison.dsf`).
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md).

### DSFLib: polygon command reader tests the constant, not the flag
`dsf_Cmd_Polygon` reader: `if (dsf_CmdPolys)` should be `if (flags & dsf_CmdPolys)`.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md).

### text2dsf parsing gaps
Never parses `END_SEGMENT_CURVED`; silently drops vertices whose coordinate count doesn't match the
declared depth. `BEGIN_POLYGON` without a number of coordinates, which the readme allows, keeps the count of the polygon before.
In DSFTool, commands in a wrong order (a point without a `BEGIN_WINDING`, `END_SEGMENT` alone) go to DSFLib's writer, which crashes on them. WED's import skips them.
WED's import tells about lines with missing or bad numbers, DSFTool doesn't. A definition without a name is ignored by both, so later objects or polygons get the wrong one. A parameter of `BEGIN_POLYGON` above 65535 loses its upper bits.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#dsftool-and-the-dsf2text-format-srcdsftools).

### Writing a compressed DDS overflows its buffer if a side is 8 pixels or less
Priority: medium. An existing .dds is lost when DDSTool crashes on an image with a side of 8 pixels or less: the output
file is emptied first (`:1823`).
`WriteBitmapToDDS_MT` (`src/Utils/BitmapUtils.cpp:1837`) allocates 1.5 times the size of the top level, but every smaller
mip level needs at least one whole 4x4 block. 8x8 as DXT1 needs 56 bytes and gets 48. The mip loop (`:1869`) writes past the
end. DDSTool then crashes always or sometimes (signal 11, in XGrinder "error code 11"), for example with 4x4, 8x8, 16x8,
4x1024 and 1024x4, with DXT1, 3 and 5; from 16 pixels per side it is fine. The source image
isn't touched. Reproduced on macOS 2026-12-24, also with builds from before the Qt port; since aad8d7aa4 (2022). WED's orthophoto export calls the same function with sides from 4 to 2048 (`WED_OrthoExport.cpp:373`), so
a very small or narrow orthophoto tile could end WED (from source, not tried). Fix: add up
`squish::GetStorageRequirements` over all levels, and write to a temporary file.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#dds-writing-writebitmaptodds_mt).

### DDSTool `--pre_mips` with `--png2dxt*` reads past the buffer
Since `fc875f39f` this path no longer calls `MakeMipmapStackFromImage`; `WriteBitmapToDDS_MT`
with a null filter walks off the end.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#dds-writing-writebitmaptodds_mt).

### PNG with tRNS overflows when loaded indexed
Paletted/gray PNG + tRNS chunk loaded with `leaveIndexed = true` (used for all UI resources)
overflows its buffer.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### BMP loader ignores `dataOffset`
V5-header BMPs (both `test/img_reading/stbarts_*.bmp`) misload: 32-bit rejected, 24-bit shifted
by 28 px.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### CMYK JPEG overflows the row buffer
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### DDS mip bounds check removed
`5acc062ec` removed the check; a truncated DDS reads past the buffer.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#the-direct-ddsktx2-gpu-path-has-its-own-rules).

### 16-bit float TIFFs fail to load
`TIFFReadRGBAImage` rejects float samples (fixture `test/img_reading/stbarts_rgba16float_lzw.tif`).
Needs a non-RGBA read path.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### `WED_OrthoExport` leaks the per-tile `DDSInfo` buffer
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### `Polygon2cleaner` removes the wrong vertex at the end of the ring
Probably wrong when `n == size-1`.
See [utils-geometry.md](knowledge/utils-geometry.md).

### `Bezier2::is_near` can recurse forever
No depth limit; a distance ≤ 0 never terminates.
See [utils-geometry.md](knowledge/utils-geometry.md).

### Windows 7z DSF import fails on non-ASCII paths
The 7z path uses `CreateFileA` and returns an error without trying the UTF-8 `fopen` fallback.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md#paths-and-unicode-the-classic-bug-source).

### Linux `MemFile_Open` mmap always fails
Passes `MAP_FILE` without `MAP_SHARED`/`MAP_PRIVATE` (Linux rejects it), so every file is read
whole instead of mapped.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md#memfileutils-mapping-lifetime-termination).

### `WED_GISEdge::RebuildCache` reads out of bounds
Spatial pass loops `GetNumPoints()` (children + 2) but calls `GetNthChild(mm)` — OOB on road edges
with shape points.
See [wed-entities.md](knowledge/wed-entities.md#gis-classes-and-the-child-structure-each-one-assumes).

### Handle tools can leave a Drag/Copy operation open
`WED_HandleToolBase::KillOperation` / `PreCommandNotification` don't close the op opened for
`drag_PreMove`/`drag_Move`; any path that bypasses the GUI command defer (tool switch, etc.)
leaves it open and the next `StartCommand` asserts.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#handles-icontrolhandles-and-wed_handletoolbase).

### A click on the map marks the document as changed
A click on the empty map commits "Change Selection" also if nothing was selected before (`drag_Sel` in `WED_HandleToolBase::HandleClickUp`). An empty commit
is no step for Undo, but `WED_Archive` counts it, so WED asks to save when the document is closed. A click on a handle without a move does the same,
except with the vertex and the marquee tool of the texture editor. A press that ends before the release aborts since 2026-12-28 (`AbortEdit`).
Fix, planned for part 10 of the Qt port: abort if the selection is the same as before. With handles: `WED_VertexTool` snaps a point at a click without a move, so decide first whether that stays.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#handles-icontrolhandles-and-wed_handletoolbase).

### `WED_SlippyMap` leaks tile textures
Never deletes GL textures for tiles.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md).

### Map tool prefs truncate doubles
`WED_MapPane::FromPrefs` reads `prop_Double` tool prefs with `atoi`.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md).

### Runway-marking validation stops at the first runway-group polygon
`WED_ValidateATCRunwayChecks.cpp`: `if(lg <= group_RunwaysEnd) break;` should be `continue`.
See [wed-validation.md](knowledge/wed-validation.md).

### `WED_Document` import-prompt loop is off by one
Iterates `CountCustomPackages()` down to 1: skips index 0 and reads one past the custom list.
See [wed-core-services.md](knowledge/wed-core-services.md).

### Export target leaks between open documents
`gExportTarget` is loaded from a document only on open (`WED_DocumentWindow` constructor,
`msg_DocLoaded`), never on window activation, and `msg_DocWillSave` writes the global back into
the saving document's `doc/export_target`. With two documents open, exporting A uses the target
of whichever document loaded last, and saving A overwrites A's target. Per design principle 9
the per-document pref is authoritative. Filed high (wrong-version output); downgrade if you disagree.
See [wed-design-principles.md](knowledge/wed-design-principles.md#9-per-document-prefs-are-authoritative-globals-only-seed-new-documents).

## Needs verification

### Is WEDNetwork's absence from `cmake/WED.cmake` an oversight?
Only `src/WEDNetwork/RAII_Classes.*` is listed in `cmake/WED.cmake`; the rest (`WED_Server`,
`WED_Connection`, `WED_NWLinkAdapter`, `WED_NWInfoLayer`) is also behind `WITHNWLINK 0` in
`Obj/XDefs.h`. Decision (2026-09-25): keep the code; check with the original author (added in
`9ec2a3a96`, 2012) whether dropping it from the build was intentional.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#nothing-in-srcwednetwork-except-raii_classes-is-compiled).

### macOS: a document opened after a full screen may not come up maximized
From the CI, 2026-12-29; no user has seen it. After a window has left the full screen, Qt's size of the screen's free area stays that of the full screen until the system sends a notification
about screens (`QCocoaScreen::update`). A new document that is maximized then gets less room than Qt expects, and isn't maximized for Qt. `maximizedComesBack` failed so when it ran behind
`fullScreenComesBackMaximized`; it only runs before it now, so nothing is fixed. To check: leave a full screen, then open a document that was saved maximized.
See [gui-framework.md](knowledge/gui-framework.md).

### Do shipped Mac/Linux builds find CA certificates?
Conan libcurl uses OpenSSL with `with_ca_bundle=auto` / `with_ca_path=auto`, so the CA path is
chosen on the build machine and compiled in. Unknown whether release builds work on user
machines unlike the CI runner. Test: Gateway import/upload from a release build on a different
Linux distro and a clean macOS install.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#tls--certificates).

## Low priority

### What an export leaves out without a word
From source, 2026-12-29, not tried.
- A forest of points on a terrain is exported without heights if its `.for` can't be read (`GetFor` in `WED_DSFExport.cpp`).
- A DSF from an earlier export that is out of date but can't be deleted stays, and is forgotten (`~DSF_export_info_t`). So does an old `apt.dat` if there is no airport any more (`WriteAptFile`).
- DDSTool doesn't look whether `--quilt` could write its picture.

### The alert about problems in an apt.dat comes while the command is open
`WED_AptImport` (`src/WEDImportExport/WED_AptIE.cpp`) shows "There were problems during the import" itself, and all its callers have an undo
command open then: the apt.dat import, the Gateway import, the scenery import and opening a package. From source; seen on 2026-12-26 with a real
file (KSEA and LOWI), where nothing bad came of it. Alerts inside a command are against the
[design rules](knowledge/wed-design-principles.md#5-errors-return-values-for-apis-asserts-only-for-programmer-errors), as timers and drawing go on meanwhile.
Fix direction: return whether there were problems, and let the callers tell it after the commit.

### A new terrain object loses its "Elevation Mode" when it is opened again
Seen 2026-12-29 in `WEDQtTest`: made and saved without touching that property, `earth.wed.xml` has `custom_msl="1"`. When it is opened, the value is gone (-1), and the next save leaves it out and says so.
The constructor of `WED_TerPlacement` starts with `obj_setMSL`, which belongs to the objects (`ObjElevationType`, written as "1"), not with `ter_setMSL` ("set_MSL"). An export after the opening
gives the DSF writer the mode -1 (`WED_DSFExport.cpp`, `AddObjectWithMode_f`).
Fix direction: start with `ter_setMSL`, and read an old "1" as "set_MSL". That needs a look at what such files mean to released WEDs, so it isn't done yet.

### Saving: what is left
`WED_Document::Save` puts a complete new file in the place of the old one since 2026-12-29. What is left:
- In a folder where WED can't make files, or if it may not replace `earth.wed.xml`, it writes over the file without a backup, after asking (decisions 207, 210 and 213). If WED or the computer dies
  meanwhile, the file can't be read, and the older backup is all there is.
- Two WEDs on one package: a version that the second one saves while the first one is just replacing the file (milliseconds) is in no file afterwards.
- `earth.wed.~wo` stays for good if WED dies while it replaces the file. Nobody can tell whether another WED still needs it (decision 211). So does a complete `earth.wed.~wn` (decision 215).
- By reading: if `earth.wed.xml` is a symlink to the backup, `FILE_is_same` doesn't see that they are one file, as it compares the link. In a folder without new files, writing over it after the question can cost both.
- Mac, by reading: `access(_DELETE_OK)` in `FILE_may_replace` looks at what a symlink points to, not at the link. The question can come needlessly; nothing is lost.
- Windows, by reading: a read-only `earth.wed.xml` whose attribute WED may not change can't be saved. Before 2026-12-29 the first two saves there worked, by moving it away.
- Windows, by reading: `FILE_sync` forgives the errors 1, 50 and 120. A network folder with another number for "can't do that" refuses each save; the alert and the log have the number.
- If `earth.wed.xml` is damaged and has no backup, and somebody changes it while the document is open, WED takes it for repaired. It becomes the backup, and the second save loses it. The same if the
  disk goes away during a Revert, just after WED has found the damaged file. Both found by a search over the real code.
- If `stat` alone fails on a file that is there, `Save` can still take a repaired file for a damaged one or the other way round. Only a network drive that stutters could do that.
- By reading: if the folder can be seen but its files can't (no permission for the folder, lapsed access to a network drive), the package opens as new and empty (`WED_Document::Revert`).
  If access comes back, the first save keeps the original as `earth.wed.other.xml` and says so.
- Windows, by reading: `FILE_get_file_meta_data` can't tell the size of a file above 2 GB. A damaged one of that size that the user has repaired is kept as `.damaged` once more.
- If another program holds the backup all the time, each save on Windows waits for it for a second.
- Tried on Windows only, on NTFS and a share of the same PC: no FAT stick, no real network folder. The code for Mac and Linux was only checked by a compiler with stand-ins for the system's headers.
  Lost answers of a network folder were only tried with a hook. Access lists (Linux, Mac), `F_FULLFSYNC` and `_DELETE_OK` (Mac) have never run. A folder with the sticky bit has no test, as that needs a second user.

See [wed-object-model.md → Persistence](knowledge/wed-object-model.md#persistence-earthwedxml).

### Wrong entries in the iso3166 country table
`add_iso3166_country_metadata` (`src/WEDImportExport/WED_MetaDataDefaults.cpp`) — confirmed 2026-09-25. `EK` → `"DAN "` (should
be DNK), `LK` → `"SWI "` (LK is Czechia); the fallback reads `apt.GetName()` instead of the
airport ID; with no match it still adds an empty `country` key and returns true.
See [wed-import-export.md](knowledge/wed-import-export.md).

### DSF polygon pools: switch first-fit to best-fit
DSFLib assigns each polygon to the first existing pool whose bounds contain it, so a small polygon
exported after a big one inherits coarse quantization (~1.7 m in a 1° pool). Decision
(2026-09-25): worth switching to best-fit. Priority not set; filed low.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#polygon-pools-are-first-fit-so-one-big-polygon-can-wreck-precision-for-later-ones).

### DSF import collapses genuine zero-length sides
`BezierPointSeqFromTriple` merges runs of co-located consecutive points into one node on DSF
import. apt.dat import got a guard for this (WED-787, `022c6412e`); DSF import should mirror it.
See [utils-geometry.md](knowledge/utils-geometry.md#dsf-triple-bezier-notation-collapses-co-located-vertices-on-import).

### DSF import still leaves some things out without telling
From source, 2026-12-28; all of it is older than the message after an import (`DSF_LeftOut`, `src/WEDImportExport/WED_DSFImport.cpp`), and none has a line of its own in the log:
- polygons of a kind WED doesn't know, such as `.bch`: `BeginPolygon` falls through all kinds;
- a ring without points in a polygon that has others (nothing visible is lost);
- roads with more than two curve points in a row: `EndSegment` only has a `DebugAssert`, so that side stays without a shape;
- Import Scenery: things of an airport that the DSF's filter names, but that `apt.dat` doesn't have;
- Import Scenery, and opening a package that has only exported files: `WED_SceneryImport` ignores the result of `DSF_Import_Partial`, so a DSF that can't be read is missing or half there. Look at this one first.

See [wed-import-export.md](knowledge/wed-import-export.md).

### Gateway-path validation runs point-sequence and DSF checks twice
When validation is rooted at an airport, `ValidatePointSequencesRecursive` and
`ValidateDSFRecursive` run on it twice, duplicating messages in `validation_report.txt`. Fix: skip
the top-level pass when `wrl` is itself a `WED_Airport`.
See [wed-validation.md](knowledge/wed-validation.md).

### `has_dsf()` omits some DSF classes on Gateway upload
`k_dsf_classes` (`WED_GatewayExport.cpp`) leaves out `WED_ExclusionPoly`, `WED_AutogenPlacement`,
`WED_TerPlacement`, `WED_RoadEdge`. An airport whose only DSF content is one of those uploads no
`ICAO.txt`, yet still sets `ROADS_TAG`.
See [wed-import-export.md](knowledge/wed-import-export.md).

### `WED_ResourceMgr` never purges on library / X-Plane folder change
Nothing registers it as a listener, so `ReceiveMessage` → `Purge()` never runs; cached
obj/fac/for/pol/lin/str/agp data stays until the document closes. Decision (2026-09-25): bug. Careful:
a global `Purge()` would dangle `fac_info_t*` / resource pointers held by other caches and the
preview — the fix needs an ownership story. Priority not set; filed low.
See [wed-core-services.md](knowledge/wed-core-services.md#wed_resourcemgr-never-gets-its-invalidation-messages).

### Out-of-pack `EXPORT` line aborts the rest of `library.txt`
`WED_LibraryMgr::Rescan`: an `EXPORT*` line whose rpath climbs out of the pack does `break`
(added with WED-726), dropping every later line of that file. Should skip only that line.
See [wed-core-services.md](knowledge/wed-core-services.md#librarytxt-parsing-things-youd-expect-to-work-differently).

### Scanning hundreds of packages is slow on Linux and macOS
`FILE_case_correct` (`src/Utils/FileUtils.cpp:118`) looks for a file that isn't there in every folder on its path, from `/` down. In Custom Scenery it reads the entries until it finds the package.
Each scan asks every package for its `library.txt`, `earth.wed.xml` and `apt.dat`, and `WED_LibraryMgr::Rescan` asks again for `library.txt`, so the time grows with the square of the number of packages.
Measured with 460 packages on Linux, release build, 2026-12-26, tmpfs and btrfs alike:

| Packages | `WED_PackageMgr::Rescan`, nothing changed | With the scan of the libraries |
|---|---|---|
| 460 empty folders | 0.19 s | 0.3 s |
| 460 with `earth.wed.xml` and `apt.dat`, without `library.txt` | 0.05 s | 0.16 s |
| 50 empty folders | 0.02 s | 0.03 s |

The first comes with each activation of the start window; a new or renamed package needs the second. macOS not measured. Windows doesn't do this.
Fix: compare names only in the package's own folder, as its path comes from a scan and is right already, or keep the names of a folder during one scan.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md#case-sensitivity).

### New Scenery Package can take the name of an open document
`WED_PackageMgr::CreateNewCustomPackage` looks at its list and the disk, not at the open documents. If the folder of the open "Untitled 1" was
renamed in a file manager, a new package gets that name, and the open document saves into it. Found by reading, 2026-12-25.

### A document stays open without a window if its window can't be made
`WED_StartWindow::HandleCommand` (`wed_OpenPackage`) makes the `WED_Document` first and then the `WED_DocumentWindow`. If the constructor of the window throws, nothing deletes the
document: it stays in `WED_Document`'s own list, so it is asked about at quit, and as the start window doesn't know it, the same package can be opened a second time.
Found by reading, 2026-12-25; no case where the window throws is known. Fix: delete the document in that case.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md#window-assembly-wed_documentwindow-constructor).

### A package that fails to open leaks its library, texture and resource managers
The constructor of `WED_Document` makes `mTexMgr`, `mLibraryMgr` and `mResourceMgr` (`src/WEDCore/WED_Document.cpp:87`) and then calls `Revert`. If that throws, for a damaged file or after Cancel at
"Open backup", there is no destructor call, so the three stay. The library manager also stays a listener of `gPackageMgr` and reads all libraries again at each change, for each failed opening once more.
Harmless but for memory and time. Found by reading, 2026-12-25. Fix: `std::unique_ptr` members; keep the order in which the destructor deletes them now.

### A broken sign code stops a debug build
A sign like `{@Y}{A{`, with a second `{` right after a name and then the end, runs into `assert(!mGlyphBuf.empty())` at the end of `WED_Sign_Parser::MainLoop` (`src/WEDCore/WED_Sign_Parser.cpp`).
Such a code can come from an apt.dat. Release builds have no asserts and just refuse the sign. Seen with random codes, 2026-12-28. Fix: go back to `I_INCUR` after the nested `{`, or drop the assert.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md#cell-editors-sign-editor-line-and-road-selectors).

### Undo of a Revert doesn't bring back the document's settings
`WED_Document::ReadXML` (`src/WEDCore/WED_Document.cpp`) replaces the objects inside a command, but also `mDocPrefs` and `mDocPrefsItems`, which aren't in the archive. Undo after Revert so restores the objects,
while the settings (export target, layout of the window, ...) stay those of the file. Found by reading, 2026-12-25.
See [wed-object-model.md](knowledge/wed-object-model.md#persistence-earthwedxml).

### MCP `new_package` doesn't refuse the names that the start window refuses
`new_package` in `src/WEDMCP/WED_MCPToolsApp.cpp` calls `WED_PackageMgr::RenameCustomPackage` directly. It checks for separators and for names in the list, but not for a
dot in front, a space or dot at the end, files that aren't in the list, or a package that is still open. An agent can so make a package that WED doesn't list. If the
rename fails, that is ignored, and the package opens under its first name. Found by reading, 2026-12-25.
Fix: share the checks of `WED_StartWindow::RenamePackage`, and report a failure.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md#start-window-the-list-has-no-memory-of-its-own).

### Some loaders never cache misses
`GetFac/Pol/Lin/Str/For` and
`WED_TexMgr::LookupTexture` don't record misses, so missing assets are re-read from disk every
frame. `GetDem` remembers size and time of a file it can't read since 2026-12-26,
`GetObj` and `GetAGP` since 2026-12-27; the others could do the same with a `bad_files_t`.
An `.agp` gets a missing object once its file is there (`agp_t::missing`), but not a missing facade: until `GetFac` remembers what it can't read, asking for it
would read the disk at each redraw, and log each time.
See [wed-core-services.md](knowledge/wed-core-services.md#failed-loads-are-not-cached-so-they-retry-every-frame-mostly).

### Elevation files with gaps can't be read
A GeoTIFF can leave out strips or tiles without any data ("sparse", as GDAL writes them with `SPARSE_OK=TRUE`). `WED_ExtractGeoTiff` in
`src/WEDImportExport/WED_OrthoExport.cpp` takes the first gap for the end of a broken file. Since 2026-12-26 such a file is refused each time, with "cannot be read";
before, WED went on with a grid that ended at the first gap, once something had read the file. From source, not tried with a real file.
Fix: a strip or tile with a size of 0 (`TIFFGetStrileByteCount`) has no data, so fill it with `DEM_NO_DATA`. Better also for the file's own "no data" value (tag 42113).
See [wed-core-services.md](knowledge/wed-core-services.md#failed-loads-are-not-cached-so-they-retry-every-frame-mostly).

### `WED_TexMgr` cache key ignores load flags
Key is the raw path string; `flags` (wrap, mipmap, linear, compress) aren't part of it, so the
first loader decides sampling for all users of that texture.
See [wed-core-services.md](knowledge/wed-core-services.md#wed_texmgr-keys-on-the-path-string-alone-and-ignores-flags).

### Importing an apt.dat drops the path of a custom jetway whose library is missing
From source (Linux review, 2026-12-29): `WED_FacadePlacement::ImportJetway` sets `rmgr->GetJetwayVpath(apt_data.vpath)`. Without the library that finds no facade for the tunnel, so the name in the file is lost, and the
user isn't told. Fix: say so in the import's log and alert, and keep the name if there is a place for it.
See [wed-import-export.md](knowledge/wed-import-export.md).

### Walking through the list of problems, or the hierarchy, with the arrow keys fills the undo list
In the results of a validation each arrow key selects the objects of the next row, and each is an undo step of its own ("Select Invalid"). `WED_UndoMgr` keeps 100 steps, so a walk through a
long list pushes the user's real edits out of undo. A search does the same: each letter that hides some of the selected rows is such a step. Found in review, 2026-12-26. 
In the hierarchy each press of an arrow key, and each letter that jumps to a name, is a "Change Selection"; only a held key is one step (decision 132 of the Qt port). The old pane was worse, there each repeat was one.
A fix for both: `WED_UndoMgr` joins a step that only changes the selection with the one before it, if that did only that too. Undo then goes back to the selection from before the walk. Best together with part 9 of the Qt port.
See [wed-validation.md](knowledge/wed-validation.md#the-results-list-stays-open-while-the-user-edits) and [wed-ui-panes.md](knowledge/wed-ui-panes.md#hierarchy-panel-wed_hierarchypanel).

### Text tables share their double-click state
The last click in `GUI_TextTable::CellMouseDown` is a function static shared by every text table.
See [gui-framework.md](knowledge/gui-framework.md).

### Table cell-edit trap holds raw pointers
Tables in the window root's `mTrap` set are removed only by their own `TrapNotify`; deleting a
table mid-edit leaves a dangling pointer for the next click.
See [gui-framework.md](knowledge/gui-framework.md#table-editing-lifetime-gui_table--gui_texttable).

### File cache serves truncated downloads as valid
`RAII_FileHandle::path()` returns `""`, so failed-write cleanup deletes nothing, and a disk-write
failure still reports `cache_status_available`.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### Slippy map stalls on one failed tile
On error `WED_SlippyMap` records the miss under `res.out_path` = `""`, so it retries the bad tile
through its 60 s cool-down while every other tile waits.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### Ortho import "Kpix" sizing uses the clamped texture size
Uses the size after `GL_MAX_TEXTURE_SIZE` clamping rather than the file's real size.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### Create-tool heading readout wrong at high latitude
`WED_CreateToolBase::RecalcHeadings` passes a lon/lat vector to `VectorMeters2NorthHeading`.
See [utils-geometry.md](knowledge/utils-geometry.md#point2-is-lon-lat-in-degrees-and-every-predicate-works-in-raw-degree-space).

### `SimplifyPolygonMaxMove` allow-in/out restriction broken
`calc_error` dots against the wrong vector (WED only calls it with both allowed).
See [utils-geometry.md](knowledge/utils-geometry.md).

### A window that closes right after it has opened can leave Qt without a focus window (Wayland, not explained)
Seen 2026-12-27 in `WEDQtTest` under heavy load, in 4 of 80 runs of `everyShortcutWithWrongSelection`. KWin gives the keyboard back to the
document's window (`wl_keyboard.enter` is in the log), but `QGuiApplication::focusWindow()` stays null, so WED gets no keys until the user
clicks in a window. This is in Qt, below WED, so it isn't the bug that decision 107 of the Qt port has fixed. It needs a window that is destroyed in the moment in which it becomes active, so users will hardly see it. The tests
wait until a window is active before they close it (`WaitForSystem`).

### Asking for the focus while the window has it can lose it on X11 (not explained)
Seen 2026-12-27 in `WEDQtTest`, KWin 6.8.4 with Xwayland: after `activateWindow()` on the start window, which was active, the X server sent
`FocusOut` and `FocusIn`, and `QGuiApplication::focusWindow()` was null from then on. WED does that too: `WED_ShowDialog` for a
dialog that is in front already, and `XWinQtImpl::ShowWindow`, which calls `activateWindow()` without a condition. Not tried on a real X11 desktop. The tests ask only if the window doesn't have the focus.

### A document that closes takes WED's focus from the one in front
`~GUI_Commander` calls `LoseFocus(1)` also if it isn't in the focus chain, which clears `mCmdFocus` of the application. The window in front then gets no
keys and no shortcuts until it becomes active again. Seen 2026-12-27 in `quitCancelled`, where no real question opens. Users are safe today: after the
question whether to save, or a click on the close box of the other window, the system activates the window that stays.

### `WED_Log.txt` lives next to the app
If the install folder isn't writable, logging silently stops.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md).

### Library "new until" date is off by a month
Uses 0-based `tm_mon` as if 1-based.
See [wed-core-services.md](knowledge/wed-core-services.md).

### Default file name for "Export apt.dat" is never shown
`WED_DoExportApt` puts `apt.dat` in the path buffer before it asks where to save
(`src/WEDImportExport/WED_AptIE.cpp:497`, the only `getFile_Save` caller), but `GetFilePathFromUser` ignores the
buffer. The user has to type the name.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md).

### `AbortCommand` doesn't broadcast `msg_ArchiveChanged`
It sends only `msg_ArchiveChangedEphemerally`, when all is as before again. The 3-D preview, the map, the texture editor and the hierarchy's tree redraw then. `WED_PropertyTable`
and the document window don't listen to that. They can show stale state only if something made them read the document while the command was open.
See [wed-object-model.md](knowledge/wed-object-model.md).

### After a runway is renamed, the document stays changed even if that is undone
`WED_Runway::PropEditCallback` starts "Smart Runway Rename" for every new valid name of a runway in an airport. If nothing refers to the runway, that command stays empty, also with
taxi routes in the airport, as equal values set nothing (`CallEditCallback`). There is no step for it, but an empty command counts as a change, so WED asks whether to save even after the
rename is undone. Fix: look first, and start the command only if something will change.

### A pack export for the Gateway target marks the document as changed
Observed 2026-12-25 over MCP: save a package with only an empty group in it, target "Airport Scenery Gateway", export the pack. Nothing changes, but the document
counts as changed. Cause: the empty command "Gateway upgrade heuristics" in `WED_SceneryPackExport.cpp`, and an empty command counts as a change.
Don't fix it by ignoring empty commands: metadata edits in there bypass undo (see above), and show only this way. Those come first.
See [wed-object-model.md](knowledge/wed-object-model.md#dirtiness).

### Exporting a runway that is in no airport crashes
Observed 2026-12-25 on Linux (1 of 1): inject `test/mcp/fixture_runway_taxiroute.json` into a new package over MCP and export the pack. WED dies with signal 11
in `AptExportRecursive` (`WED_AptIE.cpp`), which takes `apts.back()` of an empty list. An old WED does too. The same goes by reading for the other airport
objects there. No way to get such a document in the user interface is known.
See [wed-import-export.md](knowledge/wed-import-export.md).

### 3D preview window isn't in the command chain
`WED_MapPreviewWindow` has a `nullptr` commander parent, so while it is the active window nearly all menu commands are disabled.
Decision (2026-09-25): route commands to its document window. Priority not set; filed low.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md).

### Control-texture tile index formula is wrong in WED previews
`WED_ResourceMgr` (.pol `TEXTURE_TILE` page table): `red *= (tiles_x + 128) / 256` divides first,
giving 0 for `tiles_x < 128`, so every pixel selects tile (0,0). X-Plane (`terrain_frag.glsl`)
uses `tile = round(R/255 * tiles_x)` (same for G/`tiles_y`; `RUNWAY_TILE` halves G). Row order
(bottom = row 0) already matches. Also ignores image size ≠ page count. Checked against X-Plane
source 2026-09-25. Priority not set; filed low.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### Runway skid marks in the map come and go at random
`preview_runway::draw_it` (`src/WEDMap/WED_PreviewLayer.cpp:642`, struct declared at `:568`) tests and uses
`info.skids` and `info.skid_len`. With `ROWCODE_105` 0, `WED_Runway::Export` never sets them, and
`AptRunway_t` has no initializers, so they hold whatever is on the stack. The user sees dark skid marks on a
runway at some times and not at others (export target X-Plane 12.0 or newer, zoomed in).
Observed 2026-12-23: screenshots of the same fixture differed on the runways between runs and between builds, and no
longer did once both fields were given fixed values in both. The uninitialised read is confirmed from source.
Priority not set; filed low.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#preview-rendering).

### Objects without a texture show a stray one in previews
`draw_obj_at_xyz` (`src/WEDMap/WED_PreviewLayer.cpp:355`) turns texturing on even if the object has no
texture, and then binds none, so the last bound texture shows on the object. `draw_obj_at_ll` (`:332`), for
the map, has the same code. If that texture was padded to a power of two, uninitialised memory shows too:
`LoadTextureFromImage` (`src/Utils/TexUtils.cpp:179`) gets the bigger bitmap from `CreateNewBitmap` (plain
`malloc`, `src/Utils/BitmapUtils.cpp:333`) and fills only one extra row and column.
Observed 2026-12-23 in the library preview of `test/mcp/parity_package/art/parity.obj`: grey bars that look
like part of the GUI art, in some runs with coloured noise. With multisampling forced on, the picture changed
from run to run; with the padding zeroed, 20 runs gave the same one. That still leaves the stray texture.
Inferred from source, not seen: the same on the map. Priority not set; filed low.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#load-path-file--imageinfo--gl).

### Forest previews differ from run to run (test repeatability)
`WED_ResourceMgr::GetFor` (`src/WEDCore/WED_ResourceMgr.cpp:1457` and `:1471-1474`) picks the species, height,
position and rotation of the preview trees with `rand()` and no seed of its own. The variation itself looks
intended: it uses the ranges in the `.for` file, and the result is cached, so a forest keeps its look until WED
quits. Users will hardly notice. The drawback is for screenshot comparisons: observed 2026-12-23, the library
preview of a forest differed between two runs of the same build, and no longer did with a fixed seed. Other
previews do seed (`srand(42)` in `WED_PreviewLayer.cpp:439`, `srand(42*42)` in `WED_FacadePreview.cpp:1050`).
Not a drawing error; a fixed seed here would be enough. Priority not set; filed low.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#preview-rendering).

### Unify all earth math on WGS84
Three models coexist: GISUtils sphere (`EARTH_MEAN_RADIUS` in `Quad_*`, `LonLatDistMeters`,
`MetersToLLE`), `WED_MapZoomerNew` GRS80, `CreateTranslatorForBounds` ellipsoid (~0.5% N-S
difference near the equator). Decision (2026-09-25): move everything to WGS84, as one coordinated
change (use `test/wgs84/` to check against X-Plane). Priority not set; filed low.
See [utils-geometry.md](knowledge/utils-geometry.md#three-different-earth-models-are-in-use-at-once).

### TIFF alpha comes back premultiplied
`TIFFReadRGBAImage` premultiplies unassociated alpha; DDSTool and WED ortho export then produce
dark fringes and darker mips. Un-premultiply or use a non-RGBA read path.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#tiff-loads-come-back-premultiplied-always-4-channel-and-floats-are-rejected).

### Remove DDSTool `--quilt` and `QuiltUtils` (cleanup)
Broken on 64-bit macOS/Linux (`unsigned long` pixels) and its trials loop never improves; decision
2026-09-25: remove rather than fix.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### `unpaved_runways` layer group maps to the taxiway range
`layer_group_for_string` / `kGroupNames` (`WED_PreviewLayer`) maps the `.pol`/`.lin` `LAYER_GROUP`
name `unpaved_runways` onto the unpaved taxiway range instead of `group_UnpavedRunwaysBegin/End`.
Also used by validation (`WED_ValidateATCRunwayChecks.cpp`).
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#layers-caps-and-draw-order).

### Several WEDs started at once can abort
Two of three WEDs that were started together aborted (signal 6, Linux, 2acc3a9c3, 2026-12-24), on the first start for this user. Seen once: 18
later starts with an empty cache folder were fine. **Likely cause:** `WED_FileCache::init` makes the folder `wed_file_cache` with `FILE_make_dir_exist`
(`src/Utils/FileUtils.cpp`), which looks whether the folder exists and then makes it. If another WED makes it in between, `mkdir` fails with
`EEXIST`, and `init` asserts. Making `mkdir` fail like that with `strace` gives the same abort. By reading, all platforms.
Likely fix direction: don't count "exists already" as an error.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#two-weds-that-make-the-cache-folder-at-the-same-time).

### A damaged panel layout in the prefs can hang WED for a long time
From Qt's source, 2026-12-25: if the number of toolbars in `qt/document_panels` (the global prefs, Qt's `saveState()` in Base64) is
damaged, `QMainWindow::restoreState` counts up to it, which can take very long, when a document is opened. All platforms.
Way out: delete the line with `document_panels` in the prefs file. Not solved in WED, as it would have to read Qt's private format.
See [gui-framework.md](knowledge/gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).

### Break Apart drops the facades of an `.agp` without a word
From source, 2026-12-29: `replace_all_obj_in_agp` (`src/WEDWindows/WED_GroupCommands.cpp`) makes objects only, from the first tile. Facades (`FAC`, `FAC_WALLS`) and further tiles are gone after "Break Apart", and the alert
doesn't say so. Missing objects are handled since 2026-12-29 (decision 220).
`wed_break_apart_special_agps` there is only called in an `#if 0`. Whoever turns that on: it needs the condition of decision 221 too (`agp->missing.empty()`), else it loses objects.

### All but the last tile of an `.agp` are moved and turned twice
From source, 2026-12-25: `WED_ResourceMgr::GetAGP` calls `setup_tile` for a finished tile when the next `TILE` begins, and at the end for all tiles again. So the anchor is subtracted twice and `ROTATION`
applied twice for each but the last one. The map and "Break Apart" use the first tile. Most of X-Plane's `.agp` files have only one. A fix changes what users see, so compare with X-Plane first.

### Damaged facades and objects can crash the previews
From source, 2026-12-25, not tried. The files load without a complaint, and drawing them in the map or in the library preview, or describing
them there, reads from an empty vector:
- a facade of the new kind (type 2) with a `WALL` without a `SPELLING`: `UTL_pick_spelling` (`src/WEDEntities/WED_FacadePreview.cpp:75`,
  called at `:1060`);
- one with a floor without `ROOF_HEIGHT`, while another floor has one: `bestFloor->roofs` at `:1312` (preview only) and `:1347`;
- a facade of the old kind whose first wall has no `BOTTOM`, `MIDDLE` or `TOP`: `t_floors.back()` at `:683`, in the text of the preview;
- a word where a list of numbers belongs (`SPELLING`, `IDX`, `ROOF_HEIGHT`, pins of a scraper): `while (MFS_has_word(&s))` never ends and fills the memory, as `MFS_int` and `MFS_double` stay
  where they are. `GetAGP` had the same and uses `has_number` since 2026-12-29;
- an object with `ANIM_rotate_begin` or `ANIM_trans_begin` and no keys: `keyframes.front()` at `src/Obj/ObjDraw.cpp:399` and `:409`.

Likely fix direction: refuse or complete such files where they are loaded (`WED_ResourceMgr::GetFac`, `src/Obj/XObjReadWrite.cpp`).

### Library preview: a facade is flat after an `.agp` was selected
`WED_LibraryPreview::SetResource` sets the height to 0 for an `.agp`. A facade of the new kind keeps the last height, so it
is drawn without storeys and its text says "h=0m" until the user drags with the right button. Old behaviour, not from the Qt port.

### Two screens of different scale: old text fields can measure for the wrong one
From source, 2026-12-25, not tried: the pixel scale (`GUI_SetPixelScale`, `src/GUI/GUI_PixelScale.cpp`) is one global number, which each OpenGL widget sets when it draws. Between frames it is
that of the widget drawn last, for example the library preview on another screen than the document. `GUI_TextField::MeasureString`
(`src/GUI/GUI_TextField.cpp:433`) also measures outside of a frame, for a click or a key, and the fonts are per scale. So the cursor could
be placed a little off. Goes away with the old text fields.
See [gui-framework.md](knowledge/gui-framework.md#hidpi-and-scaling).

### Accessibility tools: pressing a strip button leaves an open edit open
From source, 2026-12-25, not tried: a screen reader that presses the button of a panel triggers its action without `nextCheckState`
(`src/UI/XWinPanelStrip.qt.cpp`), so `XWin::PanelButton` isn't called, and an open cell edit in WED's own panes stays open. The panel does
show or hide. It also works while WED is busy. In the hierarchy and the properties nothing is lost: hiding them, or the next command, saves. What is left goes away when the options of the map's tools are Qt widgets.
See [gui-framework.md](knowledge/gui-framework.md#qt-panels-xwinpanelsqtcpp-xwinpanelstripqtcpp-gui_qtfocusqth).

### Large documents: each redraw of the map walks all objects three times
Measured with 50 000 objects, 2026-12-27: a click, or anything else that redraws the window, takes about 50 ms, of which 95 % is `WED_Map::Draw`.
`DrawVisFor` and `DrawStrFor` (`src/WEDMap/WED_Map.cpp`) walk the whole tree for each layer that wants it, so three times, and half of the time is
`dynamic_cast`. Culling only comes at each object. Selecting all 50 000 rows with Shift+End takes 0.7 to 1 s: about as much for the map with its handles as for the six
tables of properties, which all look at each property of each selected object (`WED_PropertyTable::RecalculateColumns`), also those behind another tab.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md).

### XGrinder: long converter output overflows the message buffer
`XGrinder_ShowMessage` (`src/UI/XGrinderApp.cpp:144`, `vsprintf` at `:149`) writes into `gCurMessage`, 1024 bytes
(`:42`), without a limit. `spool_job` (`src/XPTools/XGrinderShell.cpp:348`) passes it all the output of a converter that
failed, and before that the whole command line (`:325`), so a long error text or very long paths overwrite the memory behind
it. From source, 2026-12-24; not reproduced. All platforms. Fix: `vsnprintf`, or a `std::string`.
Priority not set; filed low.
See [gui-framework.md](knowledge/gui-framework.md#xgrinder-and-objview-xwintoolsqtcpp).

### XGrinder: two converters with the same option names get every option twice
`grind_file` (`src/XPTools/XGrinderShell.cpp:382-394`) collects the enabled options of all menus by token, not only those of
the converter that runs. If two tools in `tools/` use the same tokens (observed 2026-12-23 with a second copy of DDSTool),
their flags are joined (`:388-390`), so the command gets every option twice and the conversion fails. Fix: remember which
tool each options menu came from (`file_cb`, `:245-250`) and use only the menus of the chosen one.
Priority not set; filed low.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#ddstool-srcxptoolsddstoolcpp).

### XGrinder on Windows can't convert files with non-ASCII paths
A dropped `pic ü.png`, or any file in a folder `ü`, gives "Unable to open png file" (observed 2026-12-24). The drop
delivers UTF-8 (`LocalFiles` in `src/UI/XWin.qt.cpp`), `grind_file` puts it into the command line
(`src/XPTools/XGrinderShell.cpp:396-401`), and `spawn_process` passes that to `CreateProcessA` (`:67`), which reads it in the
system's code page. Fix: `CreateProcessW` with `convert_str_to_utf16`. That alone helps only for characters of the code page, as
DDSTool and DSFTool take `argv` and call `fopen` in the code page too. `log.txt` is found relative to the current folder and
is not affected.
Priority not set; filed low.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md#paths-and-unicode-the-classic-bug-source).

### macOS: Cmd+A, C, V, X and Z do nothing in the name field of a save panel
Observed 2026-12-24 at 6e5ba0ca5 in the panel of "Export apt.dat": 3 tries each. Typing works. Edit > Paste is greyed out there. A name can't be pasted, then. In the text fields of WED's own dialogs these keys work. Cause not looked for.
Priority: low.

### "Export apt.dat" without an airport writes no file, and removes an existing one
Observed 2026-12-24 on macOS: a package with one object and no airport passes validation, the save panel asks for a name, and then no
file is there and nothing says so (6 times). **By reading, not tried:** `WriteAptFile` (`src/XESCore/AptIO.cpp:1280`) calls `remove` on the
name if there are no airports, so "Replace" deletes the chosen file. WED_AptIE should say that there is nothing to export instead.
Priority: low.

### The visible map area and the 3D camera change a little at each open and save
`WED_MapPane::ToPrefs` writes the visible bounds (`src/WEDMap/WED_MapPane.cpp:616`), and `FromPrefs` (`:545`) gives them to
`ZoomShowArea`, which doesn't give back exactly the same area. Observed on Linux, 2026-12-24, over 4 cycles of
open, save and close with nothing touched: `map/east` went from 7.215559 to 7.215555. The place of the 3D preview's camera
(`WED_MapPreviewPane::FromPrefs` / `ToPrefs`) was seen to change in the same way. No scenery is changed, but each save makes a
different file, which is a nuisance in version control. The cause inside `ZoomShowArea` is not confirmed.
A view of about the whole world changes a lot, for another reason: see "A view of the whole world doubles its width".
Priority not set; filed low.

### Wayland: Restore Frames right after a resize can leave the preview a little too high or low
Seen in a random test with two panels, Linux, headless KWin, 2026-12-25: 1 of 70 restores in each of two runs, 5 and 18 pixels off, each about 0.1 s after the
window got a new size. Not on X11 (70 restores). Restore Frames once more gives the right height. Likely cause: the compositor's answer to the new size comes after the restore, and Qt then
shares out the height anew. See decision 38 in `docs/superpowers/qt-widgets/decisions.md`.

### Wayland: the test forceRefreshIsAsync sometimes sees two draws instead of one
`test/qt/test_xwingl.cpp`, observed on Linux, headless KWin, 2026-12-25: 1 of 80 runs at 4cad6a925, 1 of 25 with the panel strip. The window
has no panels. Cause unknown; perhaps the system asks for a draw of the new window after the test has set its count to 0.

### Wayland: a new size can get lost when the focus changes at the same time
Observed 2026-12-24 with KWin 6.8.4 and Qt 6.12.1, at d50f2ebde and later. When a window gains or loses the focus, the compositor
sends it a message with its present size. If the program changes the size after that is sent but before Qt reads it, Qt takes the
older size from the message, and the window stays at it. `XWin::Resize`, the growth of a window that gets its first menu bar
(`XWin::SetMenuBarModel`), and a plain `QWidget::resize` are all hit; X11 isn't.
- To reproduce: open window A, then B, don't handle events for 300 ms, resize A, handle events. A goes back to its old size every time.
- Where it could happen in WED, from source, not seen there:
  - `File > Revert To Saved` with the 3D preview open. `WED_MapPreviewWindow::FromPrefs` gives the visible preview its stored size, and if
    the preview was open when the document was saved, calls `Show()` right after, which asks for the focus. If the size gets lost, the next
    save stores the wrong one. Whether the timing can be right for that isn't known: `Resize` and then `Show()` on a window without the
    focus kept the new size 10 of 10 times on an idle machine.
  - Docking the floating library panel in a document window that is too narrow for it. `QLayout::activate` raises the minimum
    size of the window, and `QWidget::setMinimumSize` then makes it larger, about when the focus comes back from the panel.
  - A dialog whose layout has a fixed size and that needs more room right after it was shown: its last line stayed cut. Seen in the
    metadata update on 2026-12-26, every time in some states. It has room for five lines from the start now, so its size only changes for a
    longer text: a server's 200 characters if they are very wide, or the long path of a file that could not be saved.
  - Not a document window with a stored size: it gets that while it opens, when it is hidden for a moment and gets a new surface.
- Fix direction: in `src/UI`, for every size that the program sets, so also for the menu bar and the growth by Qt's layout, not only in
  `Resize`. Set it again, once, if the size from just before comes back right after. Not if the compositor means it: a window that became
  maximised, full screen or tiled must keep the size it was given. Qt's window states don't tell about tiled.

### Dead `AsyncDestroy()` in `WED_Document::TryClose` (cleanup)
Followed immediately by `delete this`; the destructor cancels the async entry. Leftover from
`e166f33d7` — drop it.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md).

### Automate the DSF test fixtures
`test/dsftool_elevations/` (expected `--dsf2text` output predates `fe6b094c6`'s `%.5lf`/`%.3lf`
precision change; `dsf_out.txt` is an empty placeholder) and `test/dsf_export/uv_mapping.xml`
have no procedure. Decision (2026-09-25): turn them into a scripted regression check (refresh the
baseline first).
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md).

### Delete dead files (cleanup)
Decision (2026-09-25): remove `src/Utils/CarbonMemMap.h` and `src/Utils/MemIStreamBuf.h` (included
nowhere), `src/WEDWindows/WED_GroupCommands.cpp.better` (no build reference), and
`WED_TerraserverLayer` (never instantiated, not in `cmake/WED.cmake`). Keep `ObjUtils.cpp` in the
WED target.

### Wire up the Texture tab's (WEDTCE) keys, commands and view persistence
`WED_TCEPane::TCE_KeyPress`, `TCE_HandleCommand`, `TCE_CanHandleCommand`, `FromPrefs`, `ToPrefs`
have no callers, so the 'v'/'e' hot-keys, TCE menu commands and zoom/pan persistence do nothing.
Forward them from `WED_DocumentWindow` like `Map_KeyPress` / `Map_HandleCommand`, and fix
`FromPrefs` reading `"tce/top"` where `ToPrefs` writes `"tce/left"`.
See [wed-map-and-tce.md](knowledge/wed-map-and-tce.md#wedtce-where-it-really-differs-from-wedmap).

### GUI → WED layering violations
`GUI/GUI_TextTable.cpp` includes `WED_UIDefs.h`, `WED_ToolUtils.h`, `WED_Sign_Editor.h`,
`WED_Line_Selector.h`, `WED_Road_Selector.h`. Move the WED-specific editors/theming to the WED side (principle 8).
See [wed-design-principles.md](knowledge/wed-design-principles.md#8-wed-is-strictly-layered-on-top-of-gui).

### Reverse and Rotate work twice if a polygon and its ring are both selected
`IterateDoReverse` and `IterateDoRotate` (`src/WEDWindows/WED_GroupCommands.cpp`) run for each selected object, and a polygon passes them on to its rings. So Reverse then does nothing, and Rotate goes two steps.
Nothing is lost, and it can be undone. Found by reading, 2026-12-25. Fix: skip objects with a selected ancestor (`Iterate_HasSelectedParent`).
See [wed-ui-panes.md](knowledge/wed-ui-panes.md#a-selection-can-have-an-object-and-one-inside-it).

### Casts to intermediate `WED_GIS*` classes
Principle 3 forbids casting to concrete intermediate GIS implementations. Existing casts are
concentrated in `WED_GroupCommands.cpp` and `WED_ConvertCommands.cpp` (plus single instances in
`WED_DSFImport.cpp`, `WED_GISEdge.cpp`, `WED_ValidateATCRunwayChecks.h`, `WED_Orthophoto.cpp`).
Convert to interface or final-class casts opportunistically.
See [wed-design-principles.md](knowledge/wed-design-principles.md#3-concrete-classes-vs-gis-interfaces).

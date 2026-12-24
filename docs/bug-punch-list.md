# Bug Punch List

Bugs confirmed (or suspected and worth verifying) during knowledge-base compilation and
triage. Not fixed yet. Each entry links to the knowledge article that describes the mechanism.
When a bug is fixed, delete its entry and update the article in the same commit.

## High priority

### Save / backup logic can lose or strand the document
`WED_Document::Save` (`src/WEDCore/WED_Document.cpp`) — confirmed real, 2026-09-25.
- If `fopen` of the new `earth.wed.xml` fails, `Save` returns without renaming
  `earth.wed.bak.xml` back — the document is left existing only as the backup.
- Uses CRT `rename()`: on Windows it fails when the destination exists (so the `.bak` may never
  refresh, and the recovery rename can't restore the original) and it isn't UTF-8 wrapped like
  `fopen` is in `Obj/XDefs.h`, so non-ASCII paths may fail.
- The older `.bak.bak` scheme using `FILE_rename_file` (`MoveFileW` on Windows) is `#if 0`'d out.
- **DATA LOSS when closing, native and Qt alike.** Observed on macOS at 6e5ba0ca5, with the package folder and `earth.wed.xml` read-only: close with Cmd+W
  and choose Save (1 of 1 in each), or quit with Cmd+Q and choose Save (native 2 of 2, Qt 1 of 1). WED says "Can not open '...' for writing.", and after OK the
  document closes anyway. The change is gone, the old file is untouched. Cause, by reading: `WED_Document::TryClose` calls `Save()` and
  doesn't look at whether it worked. The document should stay open, and a quit should stop.
- Likely fix direction: write to a temp file, then atomically swap (`FILE_rename_file` / `MoveFileExW(MOVEFILE_REPLACE_EXISTING)`).

See [wed-object-model.md → Persistence](knowledge/wed-object-model.md#persistence-earthwedxml).

### DATA LOSS: text typed in a table cell without Enter isn't saved
Observed 2026-12-24 on Windows, native and Qt alike (each case once per build):
1. Select an object in the hierarchy, click its Name in the Selection tab, select all and type a new name. Don't press Enter.
2. Press Ctrl+S. The file gets the old name, while the cell still shows the new one.
3. Press Alt+F4. WED closes without asking, and the new name is gone.

Closing with Alt+F4 or File > Exit instead of step 2 does ask, but "Save" writes the old name too.
Cause, confirmed from source: the text is only in the cell's text field until `GUI_TextTable::TerminateEdit`
(`src/GUI/GUI_TextTable.cpp:1273`) hands it to the document. Neither `case gui_Save`
(`src/WEDWindows/WED_DocumentWindow.cpp:456`) nor `WED_DocumentWindow::Closed` (`:732`) ends the edit first, and `IsDirty`
doesn't know about it. Fix: end the open edit with saving (`KillEditing(true)`) before Save, Close and Quit.
See [gui-framework.md](knowledge/gui-framework.md#table-editing-lifetime-gui_table--gui_texttable).

### DATA LOSS (Windows, native): `WM_CLOSE` closes a document without asking
`GUI_Window::SubclassFunc` (`src/GUI/GUI_Window.cpp:1725`) answers `WM_CLOSE` with `delete me`. Only `SC_CLOSE` asks
`Closed()` first (`src/UI/XWin.win.cpp:509`), so a `WM_CLOSE` that comes from elsewhere skips the save question. Confirmed from
source. Observed 2026-12-24 with a posted `WM_CLOSE`:
- Document window with unsaved changes (1 run): it closes without asking. The document stays in memory without a window,
  and quitting WED still asks whether to save it. Whether "Save" then works wasn't tried.
- The same during a drag in the hierarchy (1 run): WED then crashed (0xc0000005) and the change was not saved. Suspected cause:
  the window is deleted while `DoDragAndDrop` (`GUI_Window.cpp:1609`) is still running in it.
- Start window (2 of 2): the window goes, but WED keeps running without one, because `WED_StartWindow::Closed`
  (`src/WEDWindows/WED_StartWindow.cpp:260`), which quits, is never called.

Not with Qt, which asks, and during a drag waits for its end. Fix: let `WM_CLOSE` call `Closed()` too, and delete only if it
returns true.
See [gui-framework.md](knowledge/gui-framework.md#closing-a-window-differs-per-platform).

### DATA LOSS (Windows, native): `SC_CLOSE` to all windows with two unsaved documents crashes WED
Observed 2026-12-24 with an `SC_CLOSE` posted to every window of WED at the same time, with an unsaved change in both documents: 3 of 3
runs crashed (0xc0000005, 0xc0000409, 0xc0000374), and in 2 of them one of the two changes was not saved. That the taskbar's "Close all
windows" does the same is inferred, not tried.
Suspected, not proven: `SC_CLOSE` calls `Closed()` at once (`src/UI/XWin.win.cpp:509`), also from the message loop of a save question
that is already open. So one document is closed while `TryClose` (`src/WEDCore/WED_Document.cpp`) of the other is on the stack.
Not with Qt, which asks for one document at a time; the other one stays open.
See [gui-framework.md](knowledge/gui-framework.md#closing-a-window-differs-per-platform).

### Hierarchy accepts a selection dragged from a second WED (native)
The target then moves *its own* selection to where the mouse is released. Observed 2026-12-24 on Windows in 2 of 2 drops on the
hierarchy; the source stays unchanged. The target gets a normal "Reorder" that can be undone, but nothing tells the user that
the wrong objects moved.
Cause, confirmed from source: `WED_IsDragSelection` (`src/WEDMap/WED_ToolUtils.cpp:743`) only checks the clip type, which is the
same in every WED, and the drop (`WED_PropertyTable.cpp:823-884`) calls `WED_DoMoveSelectionTo` without looking at the
drag data. From source, not tried: macOS has the same check, and on native Linux `NthItemHasClipType` is always true
(`src/GUI/GUI_Clipboard.cpp:855`), so any drag would do. Not with Qt, which hides the type from other programs. Fix: refuse a
drag that didn't start in this process.
See [gui-framework.md](knowledge/gui-framework.md#qt-timers-clipboard-and-drags-gui_timerqtcpp-gui_clipboardqtcpp-xwinqtcpp-only-with-wed_toolkitqt).

### Cancelling "Open backup" in Revert crashes WED
`WED_Document::Revert` (`src/WEDCore/WED_Document.cpp`) — confirmed from source, 2026-09-25.
When the main XML fails to load and a good `.bak.xml` exists, clicking "Cancel" on the
"Open backup" prompt runs a bare `throw;` with no active exception → `std::terminate`. The
surrounding `catch(...)` (which aborts the undo command) never runs. Fix: throw a real
exception (e.g. `WED_ThrowPrintf`) or return cleanly.
See [wed-object-model.md](knowledge/wed-object-model.md#persistence-earthwedxml).

### macOS: quitting with a dialog open (Validation Result List, Gateway export, Update Metadata) discards a second package without asking
**Data loss.** Native WED on macOS only; not in WED on Qt. Confirmed by running it, 2026-12-24.
1. Open two packages and leave an unsaved change in both.
2. Run Validate in one of them, so that its Validation Result List opens, and leave the list open.
3. Quit with Cmd+Q. If the first question is about the package with the list, choose Discard. (The order is that of the
   pointers in `sDocuments`, `WED_Document.cpp:554`. If the other package comes first, cancel and try again with the list there.)
- **Observed:** the other package closes too, unsaved, and no question for it can be seen, every time (3 of 3 runs, and 5 of 5 in
  a build with logging). With the list on the package that is asked second, both questions appear (7 of 7).
- **Cause, observed in that build:** deleting the first document sends `msg_DocumentDestroyed`, on which the list calls
  `AsyncDestroy()` (`WED_ValidateList.cpp:264`). `TryCloseAll` is already in the next `TryClose` (`WED_Document.cpp:557`), so the
  timer that deletes the list fires inside `[alert runModal]` of the second question (`PlatformUtils.mac.mm:223`). `~XWin` then
  calls `stopModal` for the list (`XWin.mac.mm:721`), but that ends the alert. It returns -1000 (`NSModalResponseStop`), and
  `DoSaveDiscardDialog` takes every answer except Save and Cancel for Discard (`PlatformUtils.mac.mm:230`).
- **The same with the Gateway export and Update Metadata dialogs** of the package that is asked first, at 6e5ba0ca5: 1 of 1 and 2 of 2; the list again 1 of 1.
- **With Qt**, at 6e5ba0ca5, the second question appeared every time, with each of the three dialogs.
- **Inferred, not tried:** Save for the first package has the same effect on the second. So do the apt.dat and Gateway import
  dialogs, which are modal and close with their document in the same way.

See [gui-framework.md](knowledge/gui-framework.md#modality-is-modeless-code-flow).

### macOS: after a cancelled quit, the package that stays open can't be saved with Cmd+S or the menu
**Risk of losing work.** Native WED on macOS only; not in WED on Qt. Found by running it, 2026-12-24.
1. Open two packages and leave an unsaved change in both.
2. Quit, answer the first question with Save or Discard and the second one with Cancel.
- **Observed:** if the package that stays open is the one whose window was in front, nearly all commands are disabled: Undo, Save, Close, Validate. Cmd+S and
  Cmd+W do nothing, and nothing says so. Clicks in the window don't help. Every time under that condition (11 of 11 runs at 6e5ba0ca5 and 4 of 4 at
  d18079ad4, so it isn't new). If the other package stays, all is well. Which one is asked first varies from start to start.
- **Way out:** quit again and choose Save: that writes the file (7 of 7). Also worked, once each: the window's close button and Save; minimising the window
  and bringing it back; clicking a package in the start window and going back. After the last two all commands work again.
- **With Qt:** 3 of 3 runs under the same condition keep all commands, and Cmd+S writes the file.
- The cause wasn't looked for.

### macOS: Shift+Cmd+Q logs out when "Make Regular Poly" is disabled
`src/WEDWindows/WED_Menus.cpp:122` gives this command Shift+Cmd+Q, which is also the system's shortcut for "Log Out...".
Native and with Qt.
- **Observed**, 2026-12-24, in the system log, once in each: while a test program sent keys to WED from inside the process, WED on Qt and,
  10 seconds later, native WED asked `loginwindow` to log out ("Received a kAELogOutEvent", with WED's process id). The logout began and stopped
  at a program that didn't quit. "Make Regular Poly" was disabled in both, as listed right after.
- **Inferred:** the key was Shift+Cmd+Q. AppKit gives a key to the first enabled menu item that has it; with WED's item disabled that is the one
  in the Apple menu.
- **Not known:** which of the two wins when "Make Regular Poly" is enabled, and what a real keyboard does. Don't try it in a session that matters:
  a logout quits every program.

The shortcut hasn't been changed; that needs a decision. Orthogonalize (Cmd+Q, line 121) clashes with Quit in the same way.

### Failed airport-metadata CSV download crashes Gateway export / Update Metadata
`WED_GatewayExportDialog` (`WED_GatewayExport.cpp`) and `WED_UpdateMetadataDialog`
(`WED_MetadataUpdate.cpp`) — confirmed from source, 2026-09-25. `mAirportMetadataCURLHandle`
is initialized to `NULL` and never assigned, but on `cache_status_error` both call
`InterpretNetworkError(&mAirportMetadataCURLHandle->get_curl_handle())`. Any network failure
fetching the CSV → null dereference. Fix: take the error from the `WED_file_cache_response`.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### Airport metadata edits bypass undo
`WED_Airport::AddMetaDataKey` / `EditMetaDataKey` (`src/WEDEntities/WED_Airport.cpp`) —
confirmed 2026-09-25. They mutate `meta_data_vec_map` without calling `StateChanged()` first,
so edits made inside commands (Gateway-target pack export heuristics such as country codes;
Update Metadata) aren't captured: `UndoToMark` after Gateway export can't revert them and
Update Metadata can't be undone. Fix: call `StateChanged()` before mutating (as
`WED_Airport::SetNthProperty` does).
See [wed-entities.md](knowledge/wed-entities.md#writing-value-directly-bypasses-undo).

### Property edits of a draped orthophoto can't be undone (native, shared code)
`WED_DrapedOrthophoto::PropEditCallback` (`src/WEDEntities/WED_DrapedOrthophoto.cpp:219`) is the only override that never calls
`StateChanged()`, so the undo system doesn't see the edit. Observed 2026-12-24 on Windows, native and Qt alike:
- Resource and Decal: no undo step. Ctrl+Z then undoes the step before that. Right after an import it removes the whole
  orthophoto; redo brings it back. The document does become dirty, and saving writes the new value.
- Texture Top: Ctrl+Z restores the nodes, which `Redrape` moved, but the property keeps the new value. The two no longer match.
- The property pane isn't told either. After changing Resource from an image to a `.pol` it keeps the old rows until the selection
  changes, see "A property that should be hidden shows garbage".

From source, not tried: the other properties of the class (Name, Locked, Texture Heading, ...) go the same way.
Fix: `if (before) StateChanged(wed_Change_Properties);` first in the callback.
See [wed-entities.md](knowledge/wed-entities.md#propeditcallback-overrides).

### Audit `doc/xml_compatibility` — may be stale since 2.5
`WED_DocumentWindow` `msg_DocWillSave` handler writes a hard-coded `205`. Policy (2026-09-25): bump
on every format change. Check what 2.6 / 2.7 added since the 2.5 tag — new `DEFINE_PERSISTENT`
classes, new `XML_Name(...)` attributes/elements, new enum descriptions in `WED_EnumSystem` /
`WED_Enums.h` — and bump to the right minimum version if any would be dropped or break an older
WED. Also consider moving the version check ahead of / into the load-failure path so an unknown
class reports "file is from a newer WED" instead of "Create obj failed."
See [wed-object-model.md](knowledge/wed-object-model.md#format-compatibility-rules-non-obvious).

### Older WED crashes saving a newer file's unknown enum values
`ENUM_LookupDesc` yields -1 for an unknown description on load; on save `ENUM_Desc(-1)` returns
NULL into `add_attr_c_str` (only a `DebugAssert` guards it), so release builds construct
`std::string` from NULL. Fix: preserve the original description string, or skip the attribute.
Confirmed from source 2026-09-25. Pairs with the `xml_compatibility` audit above.
See [wed-entities.md](knowledge/wed-entities.md#what-is-persisted-and-so-must-never-change).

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

### Splitter positions creep on every save / reopen
`GUI_Splitter::GetSplitPoint` is asymmetric: vertical splitters return child 1's bottom (split +
gap) while `AlignContentsAt` expects child 0's edge. `WED_DocumentWindow` saves `prop_split` /
`prev_split` with one and restores with the other, so they drift by the gap width each cycle.
See [gui-framework.md](knowledge/gui-framework.md#layout-traps).

### Main-thread blocking waits on network
`WED_DoInvisibleUpdateMetadata` busy-spins on `gFileCache.request_file`; `ReadCIFP` (validation) and
the moderator prefetch in `FillICAOFromJSON` `sleep_for` in loops on the main thread. UI freezes.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### DSFLib: 7z extraction failure returns `dsf_ErrOK` and leaks
`DSFReadFile`'s 7z path (since `be66053ad`) reports success on a failed extract and leaks the
extracted buffer.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#7z-compressed-dsfs-use_7z-set-in-objxdefsh).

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
declared depth.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#dsftool-and-the-dsf2text-format-srcdsftools).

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

### Gateway upload may delete the user's exported DSFs
`WED_GatewayExportDialog::Submit` → `WED_ExportPackToPath` → `DSF_Export(…, mResolver, temp folder)`
constructs `DSF_export_info_t(resolver)`, whose destructor deletes previously exported DSFs (per
doc pref `export/last`) under the *document's own* package. Unconfirmed.
- Repro: in a pack with several exported DSF tiles, export the pack, then Gateway-upload a
  single airport. Check whether the other `Earth nav data/` DSFs survive and whether
  `export/last` changed.

See [wed-import-export.md → DSF export](knowledge/wed-import-export.md#dsf-export-tiling-clipping-and-the-safe-bounds).

### Is WEDNetwork's absence from `cmake/WED.cmake` an oversight?
Only `src/WEDNetwork/RAII_Classes.*` is listed in `cmake/WED.cmake`; the rest (`WED_Server`,
`WED_Connection`, `WED_NWLinkAdapter`, `WED_NWInfoLayer`) is also behind `WITHNWLINK 0` in
`Obj/XDefs.h`. Decision (2026-09-25): keep the code; check with the original author (added in
`9ec2a3a96`, 2012) whether dropping it from the build was intentional.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#nothing-in-srcwednetwork-except-raii_classes-is-compiled).

### Do shipped Mac/Linux builds find CA certificates?
Conan libcurl uses OpenSSL with `with_ca_bundle=auto` / `with_ca_path=auto`, so the CA path is
chosen on the build machine and compiled in. Unknown whether release builds work on user
machines unlike the CI runner. Test: Gateway import/upload from a release build on a different
Linux distro and a clean macOS install.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#tls--certificates).

## Low priority

### Gateway import crashes when the downloaded apt.dat has no airport
`WED_GatewayImportDialog::ImportSpecificVersion` (`WED_GatewayImport.cpp`) — confirmed from
source, 2026-09-25. `g` stays NULL if `out_apt` is empty; the code guards `has_dsf && g` but
then calls `g->CountChildren()` unguarded. Regressed in `6b835b390`. Only hit by a malformed
Gateway scenery pack.
See [wed-import-export.md](knowledge/wed-import-export.md).

### Gateway-target pack export selects possibly-deleted objects
`WED_DoExportPack` (`WED_SceneryPackExport.cpp`) — confirmed from source, 2026-09-25. It collects
`set<WED_Thing*> problem_children`, then `UndoToMark()`s the upgrade heuristics, then selects the
problem children. Undo `Delete()`s objects the heuristics created (e.g. vehicle-object
replacements), so if one of those failed export its pointer dangles. Unlikely in practice
(problem children are usually polygons/facades). Fix: collect IDs, `Fetch` after the undo,
skip NULLs.
See [wed-object-model.md](knowledge/wed-object-model.md#raw-pointers-do-not-survive-undo-redo-or-revert).

### DSF export doesn't abort when ortho / terrain-OBJ export fails
`DSF_ExportTileRecursive` (`WED_DSFExport.cpp`) — confirmed 2026-09-25. `if (int result = WED_ExportTerrObj(...) < 0) return result;`
(and the `WED_ExportOrtho` line) bind `result = (X < 0)`, so failure returns 1 and export
continues, although the user is told it's aborting. Intended: abort. Fix: parenthesize
`(result = X(...)) < 0`.
See [wed-import-export.md](knowledge/wed-import-export.md#dsf-export-tiling-clipping-and-the-safe-bounds).

### Wrong entries in the iso3166 country table
`add_iso3166_country_metadata` (`src/WEDImportExport/WED_MetaDataDefaults.cpp`) — confirmed 2026-09-25. `EK` → `"DAN "` (should
be DNK), `LK` → `"SWI "` (LK is Czechia); the fallback reads `apt.GetName()` instead of the
airport ID; with no match it still adds an empty `country` key and returns true.
See [wed-import-export.md](knowledge/wed-import-export.md).

### Block changing the X-Plane folder while documents are open
`wed_ChangeSystem` (handled in `WED_StartWindow`). Each open document keeps its file path on the
old install while library, texture and export paths move to the new one. Decision (2026-09-25):
unsupported — block it (or require closing documents first). Priority not set; filed low.
See [wed-core-services.md](knowledge/wed-core-services.md#changing-the-x-plane-folder-with-documents-open-leaves-mixed-state).

### DSF polygon pools: switch first-fit to best-fit
DSFLib assigns each polygon to the first existing pool whose bounds contain it, so a small polygon
exported after a big one inherits coarse quantization (~1.7 m in a 1° pool). Decision
(2026-09-25): worth switching to best-fit. Priority not set; filed low.
See [dsf-library-and-dsftool.md](knowledge/dsf-library-and-dsftool.md#polygon-pools-are-first-fit-so-one-big-polygon-can-wreck-precision-for-later-ones).

### DSF import collapses genuine zero-length sides
`BezierPointSeqFromTriple` merges runs of co-located consecutive points into one node on DSF
import. apt.dat import got a guard for this (WED-787, `022c6412e`); DSF import should mirror it.
See [utils-geometry.md](knowledge/utils-geometry.md#dsf-triple-bezier-notation-collapses-co-located-vertices-on-import).

### Upload stall timeout ignores upload progress
`curl_http_get_file` (`src/Network`): the 30 s stall check counts only downloaded bytes, so a slow
Gateway upload can be aborted as "Upload failed: Timeout". The POST/PUT constructor also leaves
`m_last_dl_amount` and `m_errcode` uninitialized. Not seen in the wild.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#timeouts-60-s-to-connect-30-s-of-stall-and-no-total-limit).

### Validation results dialog doesn't gate export (esp. macOS)
`WED_ValidateDialog` is `xwin_style_modal`, but XWin modality doesn't block: on macOS the modal
loop starts from `dispatch_async`, so `WED_ValidateApt` returns and export finishes before the
user sees the list. "Waive warnings & proceed" only closes the dialog. Decision (2026-09-25): bug —
export should wait for the user's choice (or the button wording must change). Priority not set; filed low.
See [wed-validation.md](knowledge/wed-validation.md#the-results-dialog-does-not-gate-anything).

### Pack export validation dialog lost its "Cancel Export" label
`WED_DoExportPack` stopped passing `"Cancel Export"` as `abortMsg` in the TYLER_MODE merge
`e25e63964`, so the dialog shows "Dismiss". Unintended; restore it.
See [wed-validation.md](knowledge/wed-validation.md).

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

### `WED_PackageMgr::Rescan` change detection compares a field with itself
`if(o->hasAnyItems != o->hasAnyItems)` — a pack gaining/losing `library.txt` isn't a change.
See [wed-core-services.md](knowledge/wed-core-services.md).

### `GetDem` caches failures; other loaders never cache misses
`GetDem` inserts before parsing, so after one failure it returns true with a 0×0 DEM (`GetAGP`
similarly caches partial entries). Conversely `GetObj/Fac/Pol/Lin/Str/AGP` and
`WED_TexMgr::LookupTexture` don't record misses, so missing assets are re-read from disk every
frame (and `LookupTexture` leaks a GL texture name per failure).
See [wed-core-services.md](knowledge/wed-core-services.md#failed-loads-are-not-cached-so-they-retry-every-frame-mostly).

### `WED_TexMgr` cache key ignores load flags
Key is the raw path string; `flags` (wrap, mipmap, linear, compress) aren't part of it, so the
first loader decides sampling for all users of that texture.
See [wed-core-services.md](knowledge/wed-core-services.md#wed_texmgr-keys-on-the-path-string-alone-and-ignores-flags).

### `GetFac` facade-variant vector can invalidate handed-out pointers
`WED_ResourceMgr::GetFac` `push_back`s new variants into a `vector<fac_info_t>`; reallocation
dangles earlier `fac_info_t*` (including one cached by an `.agp`). Not seen as a crash.
See [wed-core-services.md](knowledge/wed-core-services.md).

### macOS window close box doesn't close / free windows without a `Closed()` override
`-[XWinCocoa close]` skips `super` and does `mOwner = NULL; delete mOwner;` (a no-op, since
`cb090b625`).
See [gui-framework.md](knowledge/gui-framework.md#closing-a-window-differs-per-platform).

### Start window: a double-click can open the wrong package
With the name cell of one package open for renaming, a double-click on another package opens the first one. Native and Qt
alike on Windows, 3 of 3 each (2026-12-24). The cause wasn't looked into.

### Text tables share their double-click state
The last click in `GUI_TextTable::CellMouseDown` is a function static shared by every text table.
See [gui-framework.md](knowledge/gui-framework.md).

### Table cell-edit trap holds raw pointers
Tables in the window root's `mTrap` set are removed only by their own `TrapNotify`; deleting a
table mid-edit leaves a dangling pointer for the next click.
See [gui-framework.md](knowledge/gui-framework.md#table-editing-lifetime-gui_table--gui_texttable).

### macOS `GUI_Timer` start semantics differ
`Start(s)` passes `s` as CF's absolute fire date (first fire is immediate); `Start(0)` is one-shot
on Mac but repeating on Windows/Linux.
See [gui-framework.md](knowledge/gui-framework.md).

### No Windows DPI awareness
No manifest or API call; Windows bitmap-stretches WED on high-DPI monitors. Add per-monitor DPI
awareness.
See [gui-framework.md](knowledge/gui-framework.md#hidpi-and-scaling).

### File cache serves truncated downloads as valid
`RAII_FileHandle::path()` returns `""`, so failed-write cleanup deletes nothing, and a disk-write
failure still reports `cache_status_available`.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### Slippy map stalls on one failed tile
On error `WED_SlippyMap` records the miss under `res.out_path` = `""`, so it retries the bad tile
through its 60 s cool-down while every other tile waits.
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md).

### Gateway export / metadata update hang on `cache_status_cooling`
Both dialogs stop their timer on cooling and never advance (import advances silently instead).
See [wed-network-and-filecache.md](knowledge/wed-network-and-filecache.md#what-consumers-do-with-each-status).

### Ortho import "Kpix" sizing uses the clamped texture size
Uses the size after `GL_MAX_TEXTURE_SIZE` clamping rather than the file's real size.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md).

### Create-tool heading readout wrong at high latitude
`WED_CreateToolBase::RecalcHeadings` passes a lon/lat vector to `VectorMeters2NorthHeading`.
See [utils-geometry.md](knowledge/utils-geometry.md#point2-is-lon-lat-in-degrees-and-every-predicate-works-in-raw-degree-space).

### `SimplifyPolygonMaxMove` allow-in/out restriction broken
`calc_error` dots against the wrong vector (WED only calls it with both allowed).
See [utils-geometry.md](knowledge/utils-geometry.md).

### Windows `mkdtemp` shim is a no-op
Never rewrites the template, so Gateway export always uses a literal `tempXXXXXX` folder that is
never cleaned up.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md).

### `WED_Log.txt` lives next to the app
If the install folder isn't writable, logging silently stops.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md).

### Library "new until" date is off by a month
Uses 0-based `tm_mon` as if 1-based.
See [wed-core-services.md](knowledge/wed-core-services.md).

### Default file name for "Export apt.dat" is never shown
`WED_DoExportApt` puts `apt.dat` in the path buffer before it asks where to save
(`src/WEDImportExport/WED_AptIE.cpp:497`, the only `getFile_Save` caller), but no version of `GetFilePathFromUser` shows it: the
Mac one passes it on as `inDefaultFileName`, which nothing reads, and the Windows, Linux and Qt ones ignore the
buffer. The user has to type the name.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md).

### `AbortCommand` doesn't broadcast `msg_ArchiveChanged`
Views that refresh only on that message may show stale state after an aborted command.
See [wed-object-model.md](knowledge/wed-object-model.md).

### 3D preview window isn't in the command chain
`WED_MapPreviewWindow` has a `nullptr` commander parent. Native builds compute the menus from the app's
chain, so while it is the key window, they show items enabled that do nothing. Not with Qt, which asks its `CanHandleCommand`. Decision (2026-09-25): route commands to
its document window. Priority not set; filed low.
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

### Library filter bar and list start on different packs
`WED_LibraryFilterBar` starts on `pack_Default` ("Laminar Library"); `WED_LibraryListAdapter`
starts on `pack_Library`.
See [wed-ui-panes.md](knowledge/wed-ui-panes.md).

### XGrinder: long converter output overflows the message buffer
`XGrinder_ShowMessage` (`src/UI/XGrinderApp.cpp:144`, `vsprintf` at `:149`) writes into `gCurMessage`, 1024 bytes
(`:42`), without a limit. `spool_job` (`src/XPTools/XGrinderShell.cpp:348`) passes it all the output of a converter that
failed, and before that the whole command line (`:325`), so a long error text or very long paths overwrite the memory behind
it. From source, 2026-12-24; not reproduced. All platforms, native and Qt. Fix: `vsnprintf`, or a `std::string`.
Priority not set; filed low.
See [gui-framework.md](knowledge/gui-framework.md#xgrinder-and-objview-with-qt-xwintoolsqtcpp-only-with-wed_toolkitqt).

### XGrinder: two converters with the same option names get every option twice
`grind_file` (`src/XPTools/XGrinderShell.cpp:382-394`) collects the enabled options of all menus by token, not only those of
the converter that runs. If two tools in `tools/` use the same tokens (observed 2026-12-23 with a second copy of DDSTool),
their flags are joined (`:388-390`), so the command gets every option twice and the conversion fails. Fix: remember which
tool each options menu came from (`file_cb`, `:245-250`) and use only the menus of the chosen one.
Priority not set; filed low.
See [bitmap-texture-and-ddstool.md](knowledge/bitmap-texture-and-ddstool.md#ddstool-srcxptoolsddstoolcpp).

### XGrinder on Windows can't convert files with non-ASCII paths
A dropped `pic ü.png`, or any file in a folder `ü`, gives "Unable to open png file" (observed 2026-12-24, native and Qt). The drop
delivers UTF-8 (`src/UI/XWin32DND.cpp:327-328`; with Qt `src/UI/XWin.qt.cpp:651`), `grind_file` puts it into the command line
(`src/XPTools/XGrinderShell.cpp:396-401`), and `spawn_process` passes that to `CreateProcessA` (`:67`), which reads it in the
system's code page. Fix: `CreateProcessW` with `convert_str_to_utf16`. That alone helps only for characters of the code page, as
DDSTool and DSFTool take `argv` and call `fopen` in the code page too. `log.txt` is found relative to the current folder and
is not affected.
Priority not set; filed low.
See [utils-platform-and-files.md](knowledge/utils-platform-and-files.md#paths-and-unicode-the-classic-bug-source).

### Closing a window with the mouse button down opens the save question inside the drag (Windows, native)
`SC_CLOSE` calls `Closed()` at once (`src/UI/XWin.win.cpp:509`), even while `DoDragAndDrop` or `IsDragClick`
(`src/GUI/GUI_Window.cpp`) runs its own loop. Observed 2026-12-24 with a posted `SC_CLOSE` while the button was held on a
hierarchy row: the question came up at once in 4 of 4 runs, and in 2 of them it didn't react to clicks on its buttons.
Suspected, not proven: one crash (0xc0000005) fits the moment one of those two was answered with Enter. `TryClose` deletes the
document and its window is destroyed while the drag code is still on the stack. Whether that run saved the change
is unknown, so data loss can't be ruled out. Not with Qt, which waits for the end of the drag.
Priority not set; filed low.
See [gui-framework.md](knowledge/gui-framework.md#closing-a-window-differs-per-platform).

### Closing a window with a property popup open crashes WED when it exits (Windows, native)
Observed 2026-12-24 with a posted `SC_CLOSE` while the popup of a property cell was open and the document had an unsaved change: the
question came up at once, over the popup. After Save, WED crashed at exit (0xc0000005) in 3 of 3 runs. The change was in the file each
time, so nothing was lost. The cause is not known; probably the document window is destroyed while
`TrackPopupMenuEx` (`src/UI/XWin.win.cpp:669`) is still running for it. Not with Qt, which waits until the popup is closed.
Priority not set; filed low.
See [gui-framework.md](knowledge/gui-framework.md#closing-a-window-differs-per-platform).

### Shortcuts are dead after picking from a property popup, until the next click (Windows, native)
Observed 2026-12-24: pick another surface for a runway with the mouse, then press Ctrl+Z. Nothing happens (6 of 6). After one click anywhere in the window it works again.
Cause: `WM_LBUTTONDOWN` calls `SetCapture` (`src/UI/XWin.win.cpp:333`) after `ClickDown` returns. The popup has taken the button-up by
then, so nothing releases the mouse, and `TranslateAccelerator` (`src/GUI/GUI_Application.cpp:418`) sends no command while it is captured.
`GetGUIThreadInfo` showed the capture after the pick, and none after the click. Not with Qt.
Fix: no `SetCapture` if the click is already over (`mDragging` is -1).
Priority not set; filed low.

### Copying text with non-ASCII characters adds garbage to it (Windows, native)
`GUI_SetTextToClipboard` (`src/GUI/GUI_Clipboard.cpp:387`) takes the size of the UTF-16 text from the number of UTF-8 bytes. With "ü" or
Greek text it reads past the end of the string and puts that on the clipboard too. Pasting in WED then shows it: observed 2026-12-24,
2 of 2, the pasted name ended in random characters. Other programs stop at the terminating zero. Not with Qt.
Fix: `2 * (str16.size() + 1)`.
Priority not set; filed low.

### Typing the euro sign or a dead key gives wrong characters (Windows, native)
`ToAsciiEx` (`src/GUI/GUI_Window.cpp:1285`, also `src/UI/XWin.win.cpp:453`) returns a character of the system's code page, which is then used as
Unicode. Correct for é and ü, but the euro sign becomes U+0080. Observed 2026-12-24 with the US International layout, 3 of 3.
From source, not tried: letters outside Latin-1, for example Greek or Cyrillic, are wrong in the same way.
Dead keys aren't combined either: ' and e give 'e instead of é (2 of 2). Not with Qt.
Fix: `ToUnicodeEx`, or `WM_CHAR` for the text.
Priority not set; filed low.

### macOS: Cmd+A, C, V, X and Z do nothing in the name field of a save panel (native and Qt)
Observed 2026-12-24 at 6e5ba0ca5 in the panel of "Export apt.dat": 3 tries each, one run per program. Typing works. Edit > Paste is greyed out there
in both. A name can't be pasted, then. In the text fields of WED's own dialogs these keys work. Cause not looked for.
Priority: low.

### "Export apt.dat" without an airport writes no file, and removes an existing one (native and Qt)
Observed 2026-12-24 on macOS, native and Qt: a package with one object and no airport passes validation, the save panel asks for a name, and then no
file is there and nothing says so (native twice, Qt 6 times). **By reading, not tried:** `WriteAptFile` (`src/XESCore/AptIO.cpp:1280`) calls `remove` on the
name if there are no airports, so "Replace" deletes the chosen file. WED_AptIE should say that there is nothing to export instead.
Priority: low.

### macOS: keys go to the document behind an alert or a question (native)
Observed 2026-12-24 at 6e5ba0ca5, one run each. With an alert open, and with "Save changes?" open, Shift+Cmd+A added an airport to the document
behind, and Cmd+S saved it. The menu items stay enabled. With Qt the document didn't change.
Priority: low.

### "Export apt.dat" overwrites a file without asking (Windows, native)
The save dialog (`src/Utils/PlatformUtils.win.cpp:114`) is opened without `OFN_OVERWRITEPROMPT`. Observed 2026-12-24: the name of an existing
file is accepted and the file replaced (1 of 1). With Qt, Windows asks first. Fix: set the flag for `getFile_Save`.
Priority not set; filed low.

### The two horizontal splitters move up by 10 with every save and reopen (native, shared code)
`GUI_Splitter::GetSplitPoint` (`src/GUI/GUI_Splitter.cpp:277`) returns the upper edge of the bar for a vertical split, but
`AlignContentsAt` (`:249`) takes the lower one. So `window/prop_split` and `window/prev_split` grow by the height of the bar each time.
Observed 2026-12-24 on Windows, native: 495, 505, 515, 525 after three saves with reopening, nothing moved by hand (2 of 2 runs).
With Qt they stay, because only what the user has changed is stored; but they still move by 10 in every session in which the
window was resized (5 of 5). Fix: return `b1[3]`.
The same on macOS, native, 7 cycles in a row. Native there also opens a stored window that doesn't fit over the edge or wider than the screen, and stores
the changed place and size at the next save, without the user having moved it; Qt keeps the stored values.
Priority not set; filed low.

### The visible map area and the 3D camera change a little at each open and save (native, shared code)
`WED_MapPane::ToPrefs` writes the visible bounds (`src/WEDMap/WED_MapPane.cpp:616`), and `FromPrefs` (`:545`) gives them to
`ZoomShowArea`, which doesn't give back exactly the same area. Observed on Linux, native and Qt alike, 2026-12-24, over 4 cycles of
open, save and close with nothing touched: `map/east` went from 7.215559 to 7.215555. The place of the 3D preview's camera
(`WED_MapPreviewPane::FromPrefs` / `ToPrefs`) was seen to change in the same way. No scenery is changed, but each save makes a
different file, which is a nuisance in version control. The cause inside `ZoomShowArea` is not confirmed.
Priority not set; filed low.

### A property that should be hidden shows garbage in the property pane (native, shared code)
Import an orthophoto and type a `.pol` as its Resource: the Decal row stays, with a number and "..." in it, until the selection
changes. Observed 2026-12-24 on Windows, native ("386 ...") and Qt ("486 ...", or blanks and "..."). The property is empty, the cell can't
be edited, and clicking, typing, Enter, Tab and Escape in it changed neither the document nor the undo list.
Cause: for a hidden property, `GetNthPropertyInfo` (`WED_DrapedOrthophoto.cpp:247`) sets only the name ".", `can_edit` and `can_delete`.
`WED_PropertyTable::GetCellContent` (`src/WEDProperties/WED_PropertyTable.cpp:190`) finds the property by its real name, doesn't look at
the ".", and uses the uninitialised `prop_kind`, `digits` and `int_val`. The row is still there because the pane isn't told about the change
(see "Property edits of a draped orthophoto can't be undone"). An image and a `.pol` orthophoto selected together also have the row; there the
cell was blank, but Ctrl+Enter in the other column writes the decal to the hidden one too.

From source, not tried: `WED_ObjPlacement`, `WED_AutogenPlacement`, `WED_AutogenNode` and `WED_TruckParkingLocation` don't set `can_edit` either, so
their hidden cells could be editable when several objects are selected. As `prop_Double`, garbage `digits` and `decimals` could
overflow `fmt[16]` (`:211`).
Fix: leave the cell empty, and skip it in `AcceptEdit`, if the name is "."; initialise `PropertyInfo_t`.
Priority not set; filed low.

### Debug builds on Windows stop on `&*buf.begin()` with an empty vector
The debug runtime reports "can't dereference value-initialized vector iterator". Observed 2026-12-24 in the Qt Debug build with
`test/mcp/test_parity.py`:
- `WED_PropStringText::ReadFrom` (`src/WEDCore/WED_PropertyHelper.cpp:565`), on undo of an object with an empty text property:
  2 of 2 runs. "Ignore" ends WED.
- `DSF32BitPointPool::WritePoolAtoms` (`src/DSF/DSFPointPool.cpp:601`), on DSF export with an empty 32-bit pool: 1 of 1 run
  that got that far (without the undo steps).
- `DSFLib.cpp:640` (`src/DSF`), in DSFTool when it reads the exported DSF: `planarData32.back().begin()` of an empty 32-bit pool.

From source, not seen: `WED_PropFileText::ReadFrom` (`WED_PropertyHelper.cpp:635`) has the same code. The native Debug build of WED stops at
the first two places as well. Release builds don't check this, and the same steps run through there.
Fix: `buf.data()`.
Priority not set; filed low.
See [wed-object-model.md](knowledge/wed-object-model.md).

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
`WED_Line_Selector.h`, `WED_Road_Selector.h`; `GUI_FilterBar.cpp` and `GUI_FormWindow.cpp`
include `WED_Colors.h`. Move the WED-specific editors/theming to the WED side (principle 8).
See [wed-design-principles.md](knowledge/wed-design-principles.md#8-wed-is-strictly-layered-on-top-of-gui).

### Casts to intermediate `WED_GIS*` classes
Principle 3 forbids casting to concrete intermediate GIS implementations. Existing casts are
concentrated in `WED_GroupCommands.cpp` and `WED_ConvertCommands.cpp` (plus single instances in
`WED_DSFImport.cpp`, `WED_GISEdge.cpp`, `WED_ValidateATCRunwayChecks.h`, `WED_Orthophoto.cpp`).
Convert to interface or final-class casts opportunistically.
See [wed-design-principles.md](knowledge/wed-design-principles.md#3-concrete-classes-vs-gis-interfaces).

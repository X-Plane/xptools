# WED Import / Export (apt.dat, DSF, Scenery Pack, Ortho, Gateway)

> Source: `src/WEDImportExport/`, plus the apt.dat reader/writer WED borrows from
> `src/XESCore/AptIO.{h,cpp}` and `src/XESCore/AptDefs.h`. Per-entity field mapping lives in each
> entity's `Import()`/`Export()` in `src/WEDEntities/` (see [wed-entities.md](wed-entities.md)).

## Things That Will Bite You

### The export target is a global, it is sticky, and some code switches it for you

- **`gExportTarget` (`WEDCore/WED_Globals.h`) is one process-wide global**, not a document
  property. `WED_DocumentWindow` loads it from the doc pref `doc/export_target` when a document
  is created or loaded, and writes it back on save. `WED_Document::ReadIntPref` ignores the
  *global* value of `doc/export_target` on purpose, so new documents always start at
  `wet_latest_xplane`. An unknown value (above `wet_latest_xplane` and not `wet_gateway`, e.g.
  from a newer WED) is clamped only in the `msg_DocLoaded` handler, not in the
  `WED_DocumentWindow` constructor, which is the path taken when a document is first opened.
  `GATEWAY_IMPORT_MODE` builds ignore the pref and always use `wet_latest_xplane`.
- **`wet_gateway = 99` sits above every X-Plane target**, so `gExportTarget >= wet_xplane_1200`
  is true for gateway and `< wet_xplane_1200` is false. Most code relies on this ("gateway means
  latest format plus strict checks"). A new `>`/`>=` test that is meant for real X-Plane versions
  only also fires for gateway. `encode_spacing()` in `WED_DSFExport.cpp` uses
  `> wet_xplane_1200`, so gateway output gets the 12.1.2 string-spacing encoding.
- **The target is saved in the document as a raw integer.** The `wet_xplane_*` values must stay
  contiguous and in the same order as the `wed_Export900…wed_Export1212` menu commands
  (`WED_DocumentWindow` computes `wet_xplane_900 + (cmd - wed_Export900)`) and as
  `kExportTargetMenu` in `WED_Menus.cpp`. Inserting a target in the middle silently moves every
  saved document to a different target. To add a target, append it before `wet_gateway`, move
  `wet_latest_xplane`, add a menu row, and add a `case` in `get_apt_export_version()`
  (`WED_AptIE.cpp`). That function hits `DebugAssert` on an unknown target and falls back to
  1000. `WriteAptFileProcs` also asserts the version is one of 850/1000/1050/1100/1130/1200.
- **Code that silently switches the target to `wet_gateway`:** a successful Gateway import
  (`WED_ImportGatewayPacks`), a Gateway upload whose validation fails (left at
  gateway on purpose, see the comment in `WED_MakeGatewayUpload`), and
  `WED_DoImportExtracts`. After a Gateway import, a plain "Export Scenery Pack" runs the gateway
  heuristics and the strict validation.
- `wet_xplane_1212` ("X-Plane 12.1.2") changes **no apt.dat output**, because it maps to apt 1200.
  It exists only for the fractional string-spacing DSF encoding.

### apt.dat round-trip is lossy by design — know what gets normalized

- **Taxi-route topology is rewritten on every import.** In `WED_AptImport`, each 1202/1206 edge
  that has 1203 shape points is split into several `WED_TaxiRouteNode`/`WED_TaxiRoute` pieces
  (one new node per shape point). On export, node IDs are renumbered in hierarchy order
  (`MakeNodeRouting`), every 1201 node is written with type `both`, and only nodes that touch a
  **visible** edge are written (WED-824).
- **Curved taxi routes do not round-trip.** `HAS_CURVED_ATC_ROUTE` is 0 in `Obj/XDefs.h`. If a
  `WED_TaxiRoute` has bezier handles, `MakeEdgeRouting` still pushes the control points and the
  writer emits them as plain **1203 shape points**. On re-import they become real vertices (more
  split edges). 1205 rows are silently dropped on read.
- **Legacy ramp-start row trap.** `WriteAptFileProcs` writes the old row **15** (location,
  heading and name only, with **no 1301 row**) when a ramp is type `misc` *and* equipment is
  `all`, when equipment is empty, or when the target is below 1000. That drops size, operation
  type and airlines. Otherwise it writes 1300, plus 1301 when the version is 1050 or later.
  **Deliberate (maintainer, 2026-09-25)** — legacy compatibility; don't "modernize" it to 1300.
  Airline codes are lowercased on export (`WED_RampPosition::CorrectAirlinesString`).
- **`WED_RampPosition::Import` bug:** on an illegal width it assigns `ramp_type = width_E`
  instead of `width`, so the width stays -1.
- **Jetways split on user round-trip.** For targets 12.00 and later, a facade whose ring ends in a
  docking cabin (`WED_FacadePlacement::HasDockingCabin`, which returns false below
  `wet_xplane_1200`) has its last two segments popped off in the DSF, and the tunnel/cabin is
  written as an apt.dat 1500 row (`ExportJetway`). Re-importing a user pack produces **two**
  things: the building facade without its tunnel (from the DSF) and a separate jetway facade in
  a "Jetways" group (from `ImportJetway`). Gateway uploads avoid this by passing
  `DockingJetways=false` to both `WED_AptExport` and `DSF_ExportAirportOverlay` (commit 48cb98d20).
- **Jetway style codes are the facade's `#cabin <n>` value**, read by `WED_ResourceMgr` into
  `fac_info_t::style_code` and written verbatim into row 1500. X-Plane's codes (confirmed by the maintainer,
  2026-09-25): 0 = light_solid (`1s`, `Jetway_1_solid.fac`), 1 = light_glass (`1g`), 2 = dark_solid
  (`2s`), 3 = dark_glass (`2g`). The hard-coded fallback table in `WED_FacadePlacement::ImportJetway`
  (used when the row has no vpath) is **wrong for every code** (0→1_glass, 1→1_solid, 2→2_glass,
  3→1_solid), so a vpath-less round trip swaps glass/solid — on [the punch list](../bug-punch-list.md), high.
- **Airport-level normalizations** (`WED_Airport::Import/Export`): the `flatten` and
  `drive_on_left` 1302 keys are pulled out of the metadata into bool properties. Presence alone
  means true, whatever the value, and they are written back as `… 1` at the end of the
  metadata. Elevation is stored in meters and written as a truncated `int` of feet. The has-ATC
  flag in row 1 is written only for 850. `faa_code`, `iata_code`, `icao_code` and `region_code`
  values are uppercased at write time (`WriteAptFileProcs`). A duplicate metadata key is only
  logged on import. Both copies are kept.
- **Row 105 (runway skids and marking size) is read by AptIO but ignored by WED** (`ROWCODE_105 0`).
  It is lost on the next export.
- **Scenery ID is not in apt.dat.** `WED_Airport::scenery_id` survives only in the `.earth.wed.xml`
  (and is set by Gateway import and by a successful upload). Importing the same airport from a
  pack on disk gives -1. That means a null `parentId` on upload, and the "pre-94010" XP12-reset
  heuristics treat the airport as old.
- **The apt.dat reader is all-or-nothing.** `ReadAptFileMem` stops at the first bad row: a row
  code not allowed for the header version, a second 1301 for one gate, 1302 before any airport
  (no guard, UB), and so on. WED then refuses the **whole file**. The 1302 parser assumes exactly
  `"1302 "` (5 chars). A key without a value gets its value set to the key text. Hierarchy
  buckets are deleted when empty only if taxi-routing checks passed (`if(apt_ok)` wraps the
  cleanup), so a broken airport keeps its empty groups.

### Version gating and precision in `WriteAptFileProcs` (XESCore/AptIO.cpp)

| Target → apt ver | What changes |
|---|---|
| < 1000 (XP9) | no 1300/1301, no ATC flows (1000–1110), no taxi routes |
| < 1050 | no 1301, taxi edge width suffix (`taxiway_A…`) dropped |
| < 1100 | no 1206 truck edges, no 1400/1401 |
| < 1130 | freqs written as old 50–56 codes with `freq/10` (8.33 kHz and 1 kHz precision lost), 1100 instead of 1110, XP11.26+ line styles mapped to "classic" ones |
| < 1200 | pavement types 20–39 become asphalt 1, 50–59 become concrete 2 (`backport_pave_type`), ESA markings 6/7 become 2/3, REIL codes above 2 become 0, A-PAPI light codes shifted down, no 1402 truck vpath, no 1500/1501 jetways |

Fixed formats that quietly round: runway displaced threshold and blast pad lengths are `%.0f`
(whole meters), gate/sign/helipad/taxiway headings are `%.1f`, tower height is `%.0f` ft.
Lat/lon is `% 012.8lf`. In `GATEWAY_IMPORT_MODE` builds only, it is `%.7lf` (`LLFMT`) or
`%.6lf` for "dynamic" rows (`LLFMT2`), and names are dropped from most rows (`NFMT`/`N()`).

### DSF export: tiling, clipping and the "safe bounds"

- **Tiling depends on the target.** For `wet_xplane_1021` and later, facades are **not clipped**.
  The whole facade goes into the one tile containing its **bbox centroid**, and points may lie up
  to `DSF_EXTRA_1021` (0.25°) outside the tile (`safe_bounds`). Below 1021 facades are
  `clip_polygon`/`clip_segments`-cut to the tile. **Forests, draped polygons, orthophotos, lines,
  strings, autogen and exclusion polygons are always clipped** to the tile, whatever the target.
  Objects go to the tile containing their point.
- **A point is clamped whenever it falls outside `safe_bounds`** (`gentle_crop` sets
  `g_dropped_pts`), so the shape is wrong, and the export [gives up](#an-export-that-gives-up) after the last tile. On 10.21+ that takes
  a facade with a node or a curve handle more than 0.25° outside its tile; the validation doesn't look at handles, so even an airport that the Gateway accepts can have
  one (`kFacadeOutOfTile` in `WEDQtTest.h`). Below 1021 each curve that crosses the edge of a tile can do it.
- **Non-object/facade primitives are emitted only in the `show_level == 6` pass.**
  `DSF_ExportTile` walks the tree six times (show levels 6 down to 1). Objects and facades match
  on their own show level. Everything else sits inside `if(show_level == 6)`. A new primitive type
  added outside that block is written six times.
- **Exclusions inside an airport become per-airport** (they follow that airport's
  `sim/filter/aptid` property in `write_tables`). The filter ID is uppercased because X-Plane
  compares filters case-sensitively against its uppercased apt.dat IDs (`accum_filter`).
- **Stale-DSF auto-deletion** (`DSF_export_info_t` in `WED_OrthoExport.{h,cpp}`). The doc pref
  `export/last` remembers the DSFs written last time, capped at about 200 characters (roughly 10
  files; beyond that they are not remembered). The destructor **deletes any previously written
  DSF not written again this time**, under the *document's own* package `Earth nav data/`. If the export didn't get through all tiles
  (`allTilesDone`), also by an `Assert` that throws, it deletes nothing, and `export/last` names those DSFs too. Only an export into the package itself does this: `DSF_Export` compares its path with
  `LookupPath("")` as text, and leaves files and pref alone for any other folder, such as the temporary one of
  the Gateway upload. (Until 2026-12-26 an upload deleted the DSFs of the user's other airports.)
  The document can come from anybody, so only names of the form `+40-080/+42-071.dsf` are taken from the pref (with `\` turned into `/`, as WED 2.5.2 on Windows wrote that), and nothing is deleted if `Earth nav data` or the folder in it is a symlink (decision 355). Until 2026-12-31
  a name such as `../../X/earth.wed.xml` deleted that file.
- **Parameter encodings that the importer must mirror**:
  - Draped polygon heading: `encode_heading` → `whole_deg + 360*(int)(128*frac)`, which gives
    1/128° resolution. Flatten polygons (`WED_LibraryMgr::CheckFlattenPolygon`) take the raw heading
    on both sides.
  - Orthophoto: param `65535`, coord depth 4 or 8 (UV).
  - Forest: `density*255 + fill_mode*256`.
  - Autogen: `(round(height/4) << 8) | spelling_or_spawning_count`, so heights are quantized to
    4 m.
  - Facade: height (integer), with coord depth 3/5 when it has custom walls.
  - String spacing: for 12.1.2 and gateway targets, `10000 + round(128*s)` when not near a whole
    meter and s < 433.8. Otherwise the value is **truncated** to an int.
    **`WED_DSFImport` does not decode the 10000+ form**: it calls `SetSpacing(inParam)` raw, so a
    re-imported fractional string has spacing ≥ 10000 m. The preview (`WED_PreviewLayer`) uses
    `< wet_xplane_1200` for integer spacing while export uses `> wet_xplane_1200`, so they
    disagree at exactly 12.00. Both on [the punch list](../bug-punch-list.md), high priority (maintainer, 2026-09-25).
- **Object MSL is clamped** to [-500, 10000] m (XPD-15378).

### DSF import quirks

- Exclusions are created from DSF *properties*, which come before any filter, so
  `DSF_Import_Partial(…, ICAO)` imports **every** exclusion in the file. `WED_SceneryImport`
  works around this: it imports per airport with `dsf_filter_all - dsf_filter_exclusion`, then
  once more with `""` (off-airport). It then re-parents `WED_ExclusionZone`s into airports by bbox
  overlap. `WED_ExclusionPoly` is **not** re-parented.
- Imported content lands in named groups from `k_dsf_cat_names`. The Gateway heuristics in
  `WED_SceneryPackExport.cpp` find the `"Terrain FX"` and `"Pavement FX"` groups **by name**
  (with an `IHasResource` scan outside `GATEWAY_IMPORT_MODE`). Renaming those groups changes
  heuristic behavior.
- `DSF_Import` alerts when `sim/overlay` is not 1. `DSF_Import_Partial` does not.
- Imported backslash vpaths are normalized to `/`.

### Gateway

- **What `has_dsf()` counts decides whether `ICAO.txt` is uploaded.** `k_dsf_classes` in
  `WED_GatewayExport.cpp` lists obj, facade, forest, exclusion zone, ortho, line, string and
  polygon. It leaves out `WED_ExclusionPoly`, `WED_AutogenPlacement`, `WED_TerPlacement` and
  `WED_RoadEdge`. An airport whose only DSF content is one of those uploads **no DSF**, yet it
  still advertises the `ROADS_TAG` feature. A bug (maintainer, 2026-09-25) — on [the punch list](../bug-punch-list.md), low priority. `k_3d_classes` (which drives the "3D"/"2D" type and
  the `gui_label`) is obj, facade, forest and string.
- **Only known metadata keys reach the Gateway JSON.** `additionalMetadata` iterates
  `wed_AddMetaDataBegin+1 … End`. Unknown 1302 keys still go into the uploaded apt.dat, but not
  into the JSON.
- **The metadata-key enum is order-coupled.** The `wed_AddMetaData*` command IDs in `WED_Menus.h`
  must match `known_keys[]` in `WED_MetaDataKeys.cpp` **exactly, in alphabetical order**,
  including the `#if GATEWAY_IMPORT_FEATURES` `gw_credits` entry on both sides.
  `WED_Airport::FindProperty` looks keys up by **display text**, so renaming a display string
  (for example the "Local Authorithy" fix in 43843fce4) changes property identity.
- **`fill_in_airport_metadata_defaults` gives up early** when `icao_code` and `faa_code` are empty
  but `local_code` is set. It returns false *before* `Enforce_MetaDataGuiLabel`, so such airports
  never get `gui_label` enforced on that path. Its CSV lookup order is `icao_code` meta, then
  `faa_code`, then the airport ID. It only fills keys that are missing or empty, never overwrites.
  It also returns true if only `gui_label` changed; `in_table` tells whether the CSV has the airport.
- **Upload mutates the document before validation.** `WED_MakeGatewayUpload` commits an "Update metadata"
  operation (CSV defaults and `gui_label`) *before* `WED_ValidateApt`, and the operation stays
  committed if validation fails or the upload stops for another reason. It can be undone, and there is none if nothing was missing.
- `WED_DoInvisibleUpdateMetadata` **busy-waits** on `gFileCache.request_file` on the main thread
  the first time it runs.
- **`add_iso3166_country_metadata` has bad table entries**: `EK` becomes `"DAN "` (should be DNK)
  and `LK` becomes `"SWI "` (LK is Czechia). Its fallback reads `apt.GetName()` (the airport
  *name*) where the comment says airport ID. When nothing matches it still adds an empty
  `country` key and returns true. On [the punch list](../bug-punch-list.md), low priority.
- The **94010 scenery-ID cutoff** ("XP12-era submission") is hardcoded in both
  `WED_GatewayImport.cpp` (prompt to delete exclusion zones and `flatten`) and
  `WED_SceneryPackExport.cpp` (the `GATEWAY_IMPORT_MODE` reset).

### Gateway-target export mutates, then undoes

In a normal build, `WED_DoExportPack` with `gExportTarget == wet_gateway` does four things in
order: `MarkUndo()`, `DoHueristicAnalysisAndAutoUpgrade()` (one `StartCommand`), export, then
`UndoToMark()`. If undo cannot rewind, the user is told the scenery was permanently altered. The
heuristics that run in a normal build are:

- illegal ICAO → `local_code`, and a `local_code` guard when the airport ID is not a legal ICAO
- oil-rig tagging
- iso3166 country prefix
- `wed_upgrade_ramps`, seeded by airport location so the output is repeatable (its `rand()&1`
  half-split erased airlines until 51ce190ca)
- leading-zero runway names removed inside the FAA box
- `WED_DoConvertToJW`; a jetway `.agp` that can't be read, or has an object that can't, stays an `.agp` in the export (decision 221)

Everything after `#if GATEWAY_IMPORT_MODE` runs only in LR's bulk Global Airports build: grass
mowing, trees to forests, AG_ forests to 3D, the XP12 reset (delete terrain polys, grunges,
exclusions and flatten), and `allows_circuits=0` on one-way patterns. When changing a heuristic,
check which side of that `#if` it is on. Normal builds also run `WED_ValidateApt` before any
pack export, and `GATEWAY_IMPORT_MODE` builds skip it.

### Small latent bugs worth knowing before touching the code

- `escape()` in `WED_SceneryPackExport.cpp` (KML/OSM): `*b & 0xC0 == 0xC0` parses as `*b & 1`.
  Any odd byte copies the *next* byte unescaped, so `a<b` produces raw `<`, and the check can
  read one past the end.
- `WED_DoImportScenery` compares against `sizeof("Earth nav data")`, which counts the NUL and so
  is off by one. Picking the `Earth nav data` folder itself appends it a second time and fails.

## Architecture

**Data flow.** WED never writes apt.dat text itself.
`AptExportRecursive` (WED_AptIE) walks the tree (hidden entities and their subtrees are skipped;
`WED_OverlayImage` is never recursed). Each entity's `Export()` fills an `AptInfo_t`
(`XESCore/AptDefs.h`), and `WriteAptFile`/`WriteAptFileProcs` (`XESCore/AptIO.cpp`) formats it
for a version from `get_apt_export_version()`. Import runs the other way:
`ReadAptFile` → `CheckATCRouting` → `ConvertForward` (upgrades legacy row-10 pavements) →
`WED_AptImport`. It and `WED_ImportOneAptFile` run inside a command, so they show nothing themselves: they return what to tell the user, and who owns the command tells it after the commit or abort. `WED_AptImport` creates the airport, then fixed buckets ("Runways", "Taxiways",
"Ramp Starts", …), then entities via `Import()`, then the taxi graph. Linear features go
through `ImportLinearPath`/`ExportLinearPath`. apt.dat cannot express a split bezier, so a split
node is written as 2–3 co-located rows (curve / segment / curve), and the importer collapses them
back. See the "Ben says" comment in `ImportLinearPath`. Co-located **non**-bezier nodes are
deliberately kept (WED-787).

DSF export (`DSF_Export` → `DSF_ExportTile` per 1°×1° tile over the world bbox →
`DSF_ExportTileRecursive`) writes through the `DSFCallbacks_t` writer from `DSF/DSFLib`. Only
`WED_Airport` and `WED_Group` are recursed into. `DSF_HeightRangeRecursive` pre-culls empty
tiles and picks the MSL range. Empty tiles are not written. `DSF_ExportAirportOverlay` reuses the
same recursion with world-sized bounds and the DSF2Text writer to produce the Gateway `ICAO.txt`.
DSF import (`DSF_Importer` in WED_DSFImport) is the matching callback sink. Show levels come back
from `sim/require_*` properties (`GetShowForObjID`/`GetShowForFacID`).

Orthophoto export (`WED_ExportOrtho`) runs in the middle of DSF export for any
`WED_DrapedOrthophoto` whose resource is still an image (`IsNew()`). It cuts the UV-bounded part
of the source image into `<dir>/<polygon name>.dds` (or `.png` when `gOrthoExport` is 0),
or `<polygon name>_crop` if that name is taken (`name_orthos`, decisions 226 and 233; the `.pol` and a terrain's `.obj` use it too),
regenerating only when the source image is not older than the output. A name is taken if
- the file is an image of any new orthophoto or reference image of the document, whatever path or link leads to it (`FILE_get_id`; by name on a drive without file numbers), or
- there is a picture of that name with **another** of the extensions `.ktx2`, `.dds`, `.png`, `.bmp`. X-Plane drops the extension that a `.pol` or `.obj` names, and takes the first of these four that
  exists, whatever their dates. If textures aren't compressed, which X-Plane 11 can be set to, `.png` comes before `.dds`. So never write a picture beside one of the same name.
  Only the polygon's own `.png` or `.bmp` is no obstacle for a `.dds`: `photo.dds` is made of `photo.png`.

All names are given out at the first orthophoto of an export, sorted. If they depended on the hierarchy, two polygons could swap theirs, and the pictures wouldn't be written again.

It writes a `.pol` **only if none exists**. Its extension may be that of the other setting, which doesn't matter. So later decal or other changes do not update an existing `.pol`. It needs the
height of the picture for that, so a picture that is up to date but can't be read stops the export. It then
temporarily rescales UVs inside a `StartOperation("Norm Ortho")` that the DSF exporter later
`AbortOperation()`s. Because regeneration is keyed on file dates only, reshaping the polygon
(new UV crop) with an unchanged source image leaves a stale DDS crop / `.pol` — on [the punch list](../bug-punch-list.md),
high priority (maintainer, 2026-09-25). The
same file also holds `WED_ExportTerrObj` (terrain OBJ from DEM) and `DSF_export_info_t`. `XObj8` doesn't initialise its numbers, and `XObj8Write` takes the decimals
of the points from `xyz_min`/`xyz_max`: whoever makes an object without `XObj8Read` has to set all that is written (decision 246).

**Scenery pack export.** `WED_DoExportPack` → `WED_ExportPackToPath` runs DSFs first, then
`Earth nav data/apt.dat`, then (normal builds) `doc.kml`/`doc.osm` from `WED_ShapePlacement`s.

#### An export that gives up

`DSF_Export` (-1) and `WED_ExportPackToPath` (false) set `error`, a text for the user, and show nothing themselves. The caller tells it, once: `WED_DoExportPack` in an alert after the roll-back, with
"The scenery pack is not complete" and the object selected; `WED_MakeGatewayUpload` in its own `error`. Inside of the DSF export the text goes up in `DSF_export_info_t::error`.
So don't call `DoUserAlert` for a new failure in there. What is wrong with an export that goes on is added to `DSF_export_info_t::warning`; it comes back in `error` too, with 0 or true
(only a terrain whose orthophoto has its texture elsewhere). An upload ignores it, as the validation for the Gateway refuses local elevation files. `DSF_ExportAirportOverlay` sets `error` when it returns 0.
- Reasons: an orthophoto or a terrain that can't be made, clamped points, or a file that can't be written (decision 223): a DSF, `apt.dat`, the picture and `.pol` of an orthophoto, the `.obj` of a terrain, `doc.kml`, `doc.osm`. DSFs from before the failure are on disk by then, beside an `apt.dat`, `doc.kml` and `doc.osm`
  from the last export, if any.
- A forest of points on a terrain gets its heights from the terrain's elevation file. If that can't be read (decision 224), or has no height for one of the trees that a DSF can hold (decision 227), the export stops and
  names both. `DSF_CheckTreeHeights` looks at all forests before the first file is written. Also if the terrain itself isn't exported:
  `DSF_export_info_t::GetTerrains` collects them once for each export from the whole document, so in an upload the terrain may be outside of the airport.
- An upload also stops if `README.txt` or `COPYING` can't be written (`WED_WriteUploadTexts`).
- `WED_AptExport` returns false if the file can't be written, but true without a file if there is no visible airport.
- What was written of a picture or `.pol` is deleted then. The next export would take it for a good one: a picture that is newer than the source image, and any `.pol`. An old picture that can't be opened stays.
- Until 2026-12-26 failures got lost on the way up, and an airport went to the Gateway with a pack without `apt.dat`.

**Gateway upload**: `WED_MakeGatewayUpload` does steps 2 to 6 without a window, `WED_SendToGateway` sends, `WED_ReadUploadAnswer` and `WED_UploadErrorText` read what comes back.
`WED_GatewayExportDialog` calls them:

1. Download the metadata CSV through `gFileCache`. The dialog reads it once and passes the table on.
2. Refuse an airport that is hidden: everything below leaves hidden things out, so an empty one would arrive. Then fill metadata defaults.
3. Force `wet_gateway` and run `WED_ValidateApt(…, apt, true)`. Warnings get a confirm; errors
   abort.
4. In a temp dir, write `ICAO.dat` (`DockingJetways=false`) and `ICAO.txt`, but only if
   `has_dsf`.
5. Build `ICAO_Scenery_Pack/` with **`wet_latest_xplane`** (README, and COPYING from the GUI
   resource), and zip it inside the master zip.
6. Base64 the master zip into `masterZipBlob`.
7. PUT `{scenery:{…}}` to `<api>/scenery` (`curl_http_get_file` with the body as its
   put argument, not through `gFileCache`), only ever through `WED_SendToGateway`. The API URL can be overridden with
   `--gateway_api_url`. A WED that was started for a test sends only to this computer
   ([wed-mcp.md](wed-mcp.md#isolation-flags-wed_appmaincpp)).
8. On success, store the returned `sceneryId`. If the airport is gone by then, the text gives the ID.

Other JSON fields: `additionalMetadata`, `aptName`, `artistComments`, `clientVersion`
(`WED_VERSION_NUMERIC`, which the Gateway uses to detect outdated WED), `latitude`/`longitude`
(bbox centroid), `features` (1 flow, 2 taxi routes, 8 truck routes, 86 roads), `validatedAgainst`,
`icao`, `parentId`, `type` 2D/3D, `userId`, `password`. The export target is restored at the end.
- **The request holds the password,** so only log the JSON before it goes in, as `WED_MakeGatewayUpload` does.
- **Both temporary things are in the package:** the folder `tempXXXXXX` and `<ID>_gateway_upload.zip`. Each way out deletes them.
- **Problem objects come back as IDs,** as the upload takes a while and the user may have undone something by then.
- **An upload that failed may have arrived.** `WED_UploadErrorText` says so, except after 400 to 499 without a redirect and if curl never asked for the body
  (`curl_http_get_file::is_nothing_sent`). A 303 comes after the whole body, and the 404 after it is from another address (`is_redirected`). An answer without a scenery ID gets the same warning. Keep it: else the user sends the airport twice.
  The dialog remembers such airports in `sUncertain`, by the path of the document and the object ID, also if the document closes during the upload. The form shows the warning, also when it is opened again,
  until an upload of that airport succeeds or WED ends. A package that is deleted and made again with the same name can get the warning of the first one,
  and one that is renamed loses it. It can be about an earlier upload than the last one, for example if that one got a 401. While it is there, the form doesn't tell the user to click "Upload".
- **One press of "Upload" sends at most once.** `mBusy` is set from the press until the result is known: all buttons are disabled then, and `reject` does nothing, so Esc and the close box don't
  either. The command for a second document only raises the dialog. What still ends an upload is the end of its document.
- The user name, the password and the comment live in statics until WED ends. They are never saved or logged.
- To test it: an airport without errors for the Gateway needs a boundary, a country with its iso3166 code and objects from X-Plane's own library (`GatewayReady` in `WEDQtTest.h`).

**Gateway import** (`WED_GatewayImportDialog.qt.cpp`): metadata CSV → `<api>/airports` → one airport: `<api>/airport/<ID>`, the versions, several: straight on → `<api>/scenery/<id>` for each →
import. A `QStackedWidget` with three pages: a `WED_Download`, the airports and the versions. There is no phase number: each step ends by starting the next download or shows a page.
- **Nothing changes before all packs are there and read.** Then the question about the zones of X-Plane 11 comes, once for all, and then one command, "Import Scenery Pack". A failure undoes all and is
  shown; "Back" leads to the page where the user chose.
- **The CSV comes first,** and the import gets its table. It must not call `WED_DoInvisibleUpdateMetadata`, which would wait for the network on the main thread. If the file isn't the list (`WED_ReadMetadataCSV`,
  which then deletes it), the airports come in without it, and a note in the dialog says so.
- **A damaged answer is deleted from the cache** by its path, so the next try loads it again; also a pack that fails only when it is imported (`bad_pack`). For the cache that is enough: it starts anew if a file is gone.
- **A pack must have the number that was asked for,** but its airport ID can differ from the list's: airports get new IDs on the Gateway. The airport gets the ID of the pack. So two packs of one import can have the same.
- **The buttons never move or hide,** they are only disabled, and "Next" is as wide as its longest text. Else a second click at the same place pressed Cancel (Mac, GNOME) or Back (KDE), as `QDialogButtonBox` takes hidden buttons out.
- **Slow work starts from a timer,** 50 ms after its text was set. On Wayland `repaint()` doesn't get the text to the screen, only the event loop does (tried).
- **The focus is set after each change of page and after a failure.** When "Next" is disabled while it has the focus, Qt moves on to another button, and the next Return would press Cancel.
- Moderators: before the list appears, the versions of each airport with one to approve are loaded, one after the other, to find the accepted one. One that fails is "Unknown" and can't be imported together with others. "Skip" goes on without the rest; a note says how many are missing.

Reading and importing work without the window: `WED_ReadGatewayAirports`, `WED_ReadGatewayVersions`, `WED_ReadGatewayPack` and `WED_ImportGatewayPacks`
(`WED_GatewayImport.h`). They return false with a text for the user. For each pack, `<ID>.dat` is imported with `WED_ImportOneAptFile`, and `<ID>.txt` with `WED_ImportText` *into the airport*. Then the
metadata and the iso3166 country, the optional purge of zones and flatten for packs before 94010, and at the end `gExportTarget = wet_gateway`.
The import knows no panes: it gives back the IDs of the groups it has made, and `WED_DocumentWindow` closes them in the hierarchy (`WED_HierarchyPanel::Close`) and zooms the map.
- **What the server sends is data from outside.** A member of the wrong type ends the reading, where JsonCpp throws. Names in a zip, and the airport's ID, with `/`, `\`, `:` or
  control characters are refused before a file of the zip is written, as they become names of files. `WED_ReadGatewayAirports` leaves out airports with such IDs, which become folders in the cache.
- **Nothing is written into the package.** Each pack is unpacked into a new folder `wed_import_XXXXXX` in the system's temporary folder, which goes on each way out (`TempFolder`). Nothing needs its files after the import. In the package
  they replaced files of the user, and saving those is hard: `XGWA.dat` also opens `xgwa.dat`, as `x_fopen` ignores the case. Only `<ID>.zip`, `<ID>.dat` and `<ID>.txt` are written. Packages can still have such files from imports with an
  earlier WED. The upload to the Gateway still has its temporary things in the package.
- **A type without a definition in the `.txt` (or in a DSF) is skipped,** with a line in the log: `OBJECT`, `BEGIN_POLYGON` and `BEGIN_SEGMENT` index the tables of `DSF_Importer`, and neither
  `DSF2Text.cpp` nor DSFLib checks the number.
- **Commands in a wrong order are skipped too,** as `DSF_Importer` keeps track of what is open: `accum_road` isn't empty in a road, `poly` or `ring` is set in a polygon, `in_winding` in a ring.
  An end or a point without its start does nothing. A polygon or a ring without its end is closed by the next one or by the end of the file; a road without its end is dropped. A ring without points
  and a polygon without a ring are left out, as `WED_GISPolygon::GetOuterRing` crashes without a ring.
  So is a ring, line or string with only one point (decision 202), also if curves have all their points at one place: `WED_Repair` would delete it when the document is opened again.
  Not so in autogen: a ring there can come in pieces, which `EndPolygon` joins, and real `.agb` polygons have a first piece of one point. Only what is left with one point after that goes. A binary DSF can do some of this too, for example a road that starts with a shape point.
- **Walls and texture coordinates follow the place of their point.** In a polygon with curves, points at the same place become one node. Don't merge the `uvs` by their own values: different points can have the same.
  Until 2026-12-28 they went by their own values: walls came to the wrong points, and texture coordinates were read past the end of their list.
- **A number that `ENUM_Import` doesn't know must not get into an entity.** It becomes -1, which `Save` leaves out of `earth.wed.xml` and tells the user (decision 203), so the value is lost. Until 2026-12-28 `Save` crashed on it. A forest with an unknown fill
  mode becomes an area, and a facade's node with a wall of 40 or more gets the first wall (decision 201).
- **Levels, node IDs and walls are rounded, never cut off** (decision 231): on Apple silicon a level of 1 comes out of a binary DSF as 0.99999999999999822. Cut off, bridges were one level too low, and curves
  became corners, as their control points are known by level 1. `dsfFusedNumbers` in `WEDQtTest_dsf.cpp` calculates such values on every system.
- **An item with a number that can't be right is left out whole** (decision 205): objects, roads, polygons and exclusion zones. That is NaN, a place that isn't on the earth, a heading beyond a million degrees (others are reduced to 0 to 360), a height beyond 100 km,
  a texture coordinate beyond 65535, a level or node that a DSF can't hold, a road's subtype beyond 255: `dsf_Cmd_SetRoadSubtype8` is the only command for it, and DSFLib's writer asserts above that. The checks are written so that NaN fails them (`InRange`). A wall is the exception, see above.
- **A line of the text with a known command, but missing or bad numbers,** comes to `DSF_Importer::UnusedLine`, which logs it. The log has no line numbers or places of what is left out. It counts an object directly. For roads and polygons it calls the function for that command with NaN, so the whole item is left out and counted like any other.
  Not told: lines of base meshes, `FILTER`, and definitions without a name, which shift the numbers of those behind them.
- **A road gets both ends before its first side.** `SetSideBezier` calls `WED_GISEdge::RebuildCache`, which reads both sources; the second was added with the last side until 2026-12-29, so it read past the end of the list for each road with an earlier curve.
- **Groups such as "Facades" that the import has made,** and in which nothing is left, are deleted in `EndFile`.
- **`LOG_MSG` is an `if` without braces,** so an `else` behind it belongs to it.
- **What is left out is counted** in a `DSF_LeftOut`, apart from forests and facades that came in with another fill or wall, and `WED_TellLeftOut` shows it once for all files, after the command is committed; the Gateway's dialog does it after it has closed. New code that skips something
  has to count it (`CountLeftOut`) and log it, with its type and with `Where`: that gives the place, unless the place is what is wrong, and the line of a text (`DSF_Importer::line`, set by `Text2DSFWithWriter`; 0 for a binary DSF). One fault counts once: what is wrong inside a polygon is only counted in `EndPolygon`, if the polygon stays (`CountFaults`), and shape points
  not at all if an end of a road follows. Import Roads doesn't count what is outside of its zones, nor polygons of an undefined type. What the filter for airports hides isn't counted, as `WED_SceneryImport` reads each DSF once per airport. A DSF that it can't read is only left out, and named in the message (`DSF_LeftOut::refused`, decision 235). Rasters are only logged.
- It reads the zip with minizip and not `FileSet_Open`: that also takes tarballs, returns null for a file it can't unpack, ignores checksums, and asks for as much memory as the zip says.

`WED_DoImportExtracts` (GATEWAY_IMPORT_FEATURES) is LR's bulk loader for Global Airports. It
buckets airports into latitude groups because a flat list of about 40,000 airports made per-tile
culling dominate export time (a 5× speed-up, per the comment). It is split by hemisphere so two
WED instances can export in parallel.

## Connections to Other Systems

- **Design rules** ([wed-design-principles.md](wed-design-principles.md)): the stated rules for new code and reviews that this subsystem's conventions should follow — command ownership, pointer vs ID, class vs interface casts, error handling, layering, per-doc prefs, platform reference.
- [wed-entities.md](wed-entities.md) — every entity's `Import(AptX_t, print_func, ref)` /
  `Export(AptX_t&)`. Field-level rounding and enum mapping (`ENUM_Import`/`ENUM_Export`) live there.
- [wed-validation.md](wed-validation.md) — `WED_ValidateApt` gates every export. Many rules
  switch on `gExportTarget` (gateway turns warnings into errors).
- [wed-core-services.md](wed-core-services.md) — document prefs (`doc/export_target`,
  `export/last`), `ILibrarian`/`gPackageMgr` path resolution, and the `Rescan(true)` /
  `Purge(vpath)` / `DropTexture` calls ortho export makes after writing assets.
- [utils-geometry.md](utils-geometry.md) — `WED_Clipping` (`clip_polygon`, `clip_segments`) and
  its winding and exact-equality rules, the bezier "triple" notation that DSF export writes and
  that DSF import collapses (co-located vertices are lost), and the GeoTIFF control-point grid
  used by ortho placement.
- [utils-platform-and-files.md](utils-platform-and-files.md) — the Windows `mkdtemp` shim for
  the temporary folder of an upload, `FILE_compress_dir`,
  `XObj8Write` for terrain OBJs, and `FILE_find_dsfs`.
- [qt-window-layer.md](qt-window-layer.md#dialogs-about-one-document-wed_docdialog-wed_download) — the rules for the dialogs of the imports, the upload and the metadata update.
- [wed-map-and-tce.md](wed-map-and-tce.md) — `WED_AptImportDialog` holds
  the `WED_MapPane*` and calls `ZoomShowSel()` after importing. After a Gateway import `WED_DocumentWindow` does.
- [wed-network-and-filecache.md](wed-network-and-filecache.md) — `gFileCache` domains used for the
  CSV, airport list, versions and scenery blobs, and `curl_http_get_file` for upload.
- [dsf-library-and-dsftool.md](dsf-library-and-dsftool.md) — `DSFCallbacks_t` writer and reader,
  DSF2Text (used both for the Gateway `ICAO.txt` and for `.txt` DSF import).
- [bitmap-texture-and-ddstool.md](bitmap-texture-and-ddstool.md) — `WriteBitmapToDDS_MT`, BC1/BC3
  choice (`hasPartialTransparency`), bitmap loading for ortho export.
- [wed-ui-panes.md](wed-ui-panes.md) — menu wiring (`WED_DocumentWindow`), the hierarchy panel's
  `Close` after a Gateway import, metadata properties on `WED_Airport`.
- [wed-object-model.md](wed-object-model.md) — undo (`MarkUndo`/`UndoToMark`, the operations
  around imports), and hierarchy traversal (`CollectRecursive`, hidden flags) that decides what
  gets exported.
- `WEDWindows/WED_GroupCommands.cpp` supplies the heuristics called from here
  (`wed_upgrade_ramps`, `WED_DoConvertToJW`, `WED_DoMowGrass`, `WED_DoConvertToForest`).

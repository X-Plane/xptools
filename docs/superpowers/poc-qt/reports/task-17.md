# Task 17: licences and notices

Done on macOS 27.2 (Apple silicon) and Windows 11, Qt 6.12.1, 2026-12-24. **The Linux entries are missing**, and the scripts have not
been tried on a real map of GNU ld. The sections up to "Tests" are about macOS unless they say otherwise; [Windows](#windows) has its own.

## Questions for Stefan or a lawyer

Nothing here was decided. The facts are below each question.

1. **Is linking Qt statically fine under the LGPL the way we do it?** The spec reads section 4d0 as: users can relink because WED's source and
   lockfile are public, and says Laminar should confirm that. The About box and READMEs say, as the plan asks, that this can be done. Other ways: also offer the object files, link Qt dynamically, or buy a
   commercial licence. Nobody has yet tried to build WED with a modified Qt.
2. **Where do we offer Qt's source, and for how long?** The About box and READMEs point to Qt's own server. The CI artifact can only be
   downloaded with a GitHub login and expires after 90 days. A release might need a copy of our own. The recipe also applies one small patch (a build fix, `6.12.1-entrypoint-sync-headers.patch`),
   which Qt's server doesn't have in that archive: the READMEs name the script that fetches both, the About box doesn't.
3. **What does WED's MIT licence mean for the combined program,** which also contains Qt (LGPL) and the other licences in the list? The notices
   say only that WED's own source is under MIT/X11.
4. **Which licence do we choose where there is a choice?** Nothing was chosen; the file has the texts as supplied.
   - FreeType, and the rasterizer from it inside Qt: FTL or GPL 2. Conan's recipe says only FTL.
   - A recipe that lists several licences, some of them GPL, passes the script with a remark (now xz), because it isn't GPL-only. Should
     that fail instead?
   - BLAKE2 in Qt: CC0 or Apache 2.0.
   - Qt: the recipe says LGPL 3; Qt's own list says commercial, LGPL 3, GPL 2 or GPL 3.
5. **What do we do about code without a licence text?**
   - `src/Network/b64.c`: no author and no licence. Not in the notices file.
   - `src/Utils/MatrixUtils.cpp`: "Copyright NVIDIA Corporation, 2000" and no terms. The file has only that line.
   - `libclang_rt.osx.a`, two objects of Apple's compiler runtime: no text comes with it. Not in the file.
   The first two are in native WED as well.
6. **Which is right where recipe and text disagree?** The text was copied; the "as declared" line has the recipe's word.
   - xz: the recipe lists Unlicense, LGPL and GPL; its `COPYING` says that liblzma, the only part linked, is under 0BSD. The text of 0BSD
     itself, `COPYING.0BSD`, is not in the package.
   - SQLite: the recipe says Unlicense; the text is SQLite's own "blessing".
   - libgeotiff: the recipe lists MIT and BSD; its `LICENSE` says that BSD covers only CMake files.
7. **Do the pictures and the font need an entry?** They are not in a link map. `sans.ttf` is DejaVu Sans, with the Bitstream and Arev notices
   inside the font file.
   On Windows the pictures, `sans.ttf` and `COPYING` are resources inside `WED.exe`, and the map shows them as `WED.res`.
8. **Should native WED get such a file too?** It contains OpenSSL, curl, libtiff and so on, and has never come with their notices. Not changed.

9. **Windows: what do we do about Microsoft's code inside the programs?**
   - Small parts of seven libraries of the compiler and the SDK are linked statically (list under [Windows](#windows)). The notices file names
     them without a text. The folders of the compiler's tools and of the SDK's libraries have no licence file. The SDK has `sdk_license.rtf` and
     `sdk_third_party_notices.rtf`, and Visual Studio a `Licenses` folder with a `ThirdPartyNotices.txt`; none of them was read or copied.
   - Three object files of Qt (`qwindowsintegration`, `qwindowsscreen`, `qwindowstheme`) and `qlocale_win` contain code from the C++/WinRT headers of
     the SDK. Qt's SPDX file has no licence entry for them. The SDK here has a `LICENSE.txt` with the MIT licence next to those headers. Not in the
     notices file: Qt was compiled elsewhere, with an SDK we don't know.
10. **Windows: is "MIT" right for GLEW?** The recipe says MIT. The text in the package has three parts: one with three conditions for redistribution
   (like BSD-3-Clause), and two in the words of MIT (Mesa, Khronos). All three were copied.

## What was done

- **Step 1, done.** `scripts/list_linked_licenses.py`, tests first. The Qt targets write `<target>.map` into the build folder, with the
  linker option for each platform (`cmake/Qt.cmake`, which native builds don't read). Exit 1: something linked is only under the GPL, or
  its licence is unknown. Exit 2: a line it doesn't understand, or a linked file that belongs to nothing it knows; it lists those.
- **Step 2, macOS only.** `scripts/write_license_notices.py` writes `src/WEDResources/LICENSES-ThirdParty.txt`. Each platform replaces only
  its own entries, and the file says at the top which platforms it covers.
- **Not in the plan's file list:** `write_license_notices.py`, `test/licenses/`, `.github/scripts/fetch_qt_source.sh`, `cmake/Qt.cmake` (the maps) and
  `__pycache__/` in `.gitignore`. The graph has to come from `conan install`, because `conan graph info` gives no package folders.
- **Step 3, done.** About box and both READMEs. The FLTK line was already only in native Linux builds. A native WED has no Qt text.
- **Step 4, done.** A job of its own, `qt-source`, runs `.github/scripts/fetch_qt_source.sh`: archive, patch and recipe
  of the revision in `conan/qt.lock`. The archive is checked against the recipe's SHA-256, the rest against the recipe's manifest. It worked
  on the Mac and in CI (run 51478806332: artifact of 444 MB, kept until 2027-03-24). The macOS artifacts now include the notices file.

## What is linked on macOS

From the maps of WED, ObjView and XGrinder. Every linked file could be matched.

| | |
|---|---|
| All three | brotli, bzip2, double-conversion, freetype, harfbuzz, libpng, md4c, openssl, pcre2, qt, zlib |
| WED and ObjView | also libjpeg, libsquish, libtiff, xz_utils |
| Only WED | also expat, jsoncpp, libcurl, libgeotiff, proj, sqlite3 and nlohmann_json (header-only, in PROJ) |
| Listed for all three | the header-only cpp-httplib: a map can't show it, so every direct requirement of ours is listed. Only WED uses it |
| Qt | Core, Gui, Widgets, OpenGL, OpenGLWidgets, the Cocoa plugin and the macOS style |
| Third-party parts of Qt | 31 entries, see the notices file |
| From this repository | libtess2, Tri Stripper, LZMA SDK, minizip, RSA MD5, SGI trackball (ObjView), and the two of question 5 |

In the graph but not linked: glib, libiconv, libgettext, libffi, libpq, odbc, lz4, libtool, m4, autoconf, automake, glew, shapelib. So
on the Mac nothing under the LGPL is linked except Qt, going by the declared licences and the text of xz.

**The Qt parts are a superset.** Most of that code is compiled into Qt's own object files, so the map can't show it. The list is what Qt's SPDX
file names for the linked libraries. It includes parts for other systems (the D3D12 mipmap generator) and two sets of build files
(extra-cmake-modules, KWin).

## How the texts were checked

- Qt's texts are from `qt-everywhere-src-6.12.1.tar.xz`, with the SHA-256 from the recipe; the others from the packages' `licenses` folders
  or this repository. Each entry names its files.
- A second script, not in the repository and sharing no code with the first, read each source again: 61 entries with 100 texts, all equal
  byte for byte except for line ends.
- The 107 licence files in Qt's package that the archive's `qtbase` also has are the same. The package's top-level `LICENSE.md` was not compared.
- That the prebuilt Qt was made from exactly this archive and patch is inferred from the recipe revision.
- The 61 entries include some texts that apply to other parts of a package: FreeType's GPL 2 and the GPL 3 in the folder of nlohmann_json.
- Windows and Linux have only `--check`, which uses the generator's own code. My second script has paths of this machine in it.
- Left out on purpose: `external/perl/Text-Template` in OpenSSL's package, a Perl module for building it.

## Tests

`python3 -m unittest discover -s test/licenses`: 36 passed. The 30 for the list were written first and failed first; the 6 for the notices were written
after the code. The GNU ld map and the first MSVC one in them are small ones written from the documented formats. lld and mold are not used by the project, so a map
from them is refused. The real macOS map was also tried cut in half and with an unknown library in it: both are refused with exit 2. A map of
MSVC that is cut off between two lines of its last part is not noticed.

```
FAILED (errors=1)   ImportError: ... test_list_linked_licenses   (the script did not exist yet)
Ran 28 tests: failures=2, errors=1   (one real fault, in expressions with AND; two wrong line numbers in the tests)
FAIL: test_map_that_was_cut_off_fails, twice   (written after a real map cut in half had passed)
Ran 36 tests   OK
```

**About box,** looked at in the Qt WED at font sizes 12, 14 and 18: nothing overlaps and the new lines fit. My first text was a line longer and ran into
the "compiled on" line at 14. At 14 the old line with `developer.x-plane.com/code` touches the right edge; not changed. Native WED still builds,
and its binary has no "WED uses Qt".

## Windows

Visual Studio 2026 with the 14.44 tools, Windows SDK 10.0.26100, Release, with the packages of `conan/qt.lock`. `/MAP` was already in `cmake/Qt.cmake`.

| | WED | ObjView | XGrinder |
|---|---|---|---|
| Linked files in the map | 2515 | 1864 | 1680 |
| from Conan packages | 2155 | 1761 | 1591 |
| from this repository | 280 | 32 | 18 |
| from the compiler and the SDK | 80 | 71 | 71 |
| unknown | 0 | 0 | 0 |

- **Linked on Windows but not on macOS:** GLEW 2.2.0, and in Qt the D3D12 Memory Allocator and the Wintab API. These three are new in the notices file, with their texts,
  and so is an entry without a text for Microsoft's libraries. 58 entries are shared with macOS; the texts are the same. The other three
  (Cocoa plugin, forkfd, `QEventDispatcher` on macOS) are not listed for Windows. `b64.c` is linked and still not in the file (question 5).
- **Microsoft, static:** `msvcrt` (start-up code), `msvcprt`, `vcruntime`, `delayimp`, `dxguid`, `uuid`, and only in WED `volatileaccessu`.
  **Dynamic:** `msvcp140`, `msvcp140_1`, `msvcp140_2`, `vcruntime140`, `vcruntime140_1`, the Universal C Runtime and DLLs of Windows. No other DLL is needed.
- **glib, libiconv, libgettext and shapelib (LGPL) are not linked.** They are in the graph.
- **Fixes in the script.** Real maps have the compiled resources (`WED.res`), a manifest that the linker makes, and two SDK libraries it didn't know.
  It also accepted every DLL without looking; now a DLL must be on a list of Windows' own, so one from a package stops it. The tests use lines of
  the real maps. Failing first: 3 of the 4 new tests; the fourth, for unknown resources, passed before only because all resources were refused.
- **Three checks that don't use the script's rules.** A map gives only the name of a library, not its path.
  1. The linker's log of files it read: every library name in the maps is the one file of that name in the Conan package or in Microsoft's folders.
  2. The three programs linked again with `/VERBOSE`: every library from which it loaded something is in the map, except `oldnames` (only other
     names for C functions). Nothing of the LGPL packages above was loaded. That second link of WED stopped at the resources, after loading.
  3. The compiler's log: each vendored source in the list was compiled into that program. The sources and headers of this repository that were
     read name no other copyright holder than those in the list. 28 sources have no notice at all: besides `b64.c` they are the new Qt files and
     16 others such as `CSVParser.cpp` and `CmdLine.cpp`. Where those came from was not traced.
- **Texts:** a script that shares no code with the generator compared 61 entries with 99 texts: all equal byte for byte except for line ends.
- **CI:** the Windows Qt download now has the notices file, copied into `results/` in "Write a note for whoever downloads the tools". The
  path list of "Upload the results" would have put it into the native, macOS and Linux downloads too.
- **Unverified:** the maps are from this machine. CI links with Visual Studio 2022 and maybe another SDK, so its list of Microsoft's libraries can
  differ; CI doesn't run the scripts. Native WED was not rebuilt: nothing that it is built from changed.
- **To repeat it:** unpack Qt's source with long paths allowed, or some files are missing and the script stops at the first one it needs.

`python -m unittest discover -s test/licenses`: 41 passed. The fifth new test, for the entry about Microsoft's libraries, was written with its code.

## For Linux

1. Build `WED`, `ObjView` and `XGrinder` with Qt. The maps are in `build_qt`.
2. Make the graph with the command at the top of `list_linked_licenses.py`, with your own profile.
3. Run `list_linked_licenses.py` on each map. If it stops at a line of a real map, fix the parser and add that line to the tests; don't skip
   the line. New compiler runtime files go into `TOOLCHAIN_FILES` or `TOOLCHAIN_MSVC`. Add to `KNOWN_LICENSES` only
   spellings that a recipe or Qt's SPDX file really uses.
4. Unpack `qtbase` from the source archive (artifact `qt-source`, or `fetch_qt_source.sh`) and run
   `write_license_notices.py <Windows|Linux> graph.json qt-everywhere-src-6.12.1 build_qt/WED.map build_qt/ObjView.map build_qt/XGrinder.map`.
   Commit the notices file. A text that differs from another platform's stops it.
5. Linux: Qt is compiled there, so check that its package has `sbom/*.spdx`. Without it the script stops.

## Left out

- `scripts/bundle.sh` packs releases and doesn't include the notices file. It isn't in the plan's list and still expects old build
  folders, so I didn't touch it. **Whoever makes the first Qt release must add the file.**
- `Building.md` doesn't explain how to build with a modified Qt, and still says that WED doesn't link with Qt.
- The About box doesn't mention the notices file, because not every download has it yet.

## Proposed entry for `decisions.md`

**Qt's third-party parts are listed by library, not by object file.**
- **Options:** only what the map proves; everything Qt names for a linked library; everything in Qt.
- **Reason:** the map can't show code that is compiled into Qt's own objects, and an entry too many does less harm than one missing.
- **Reverse:** `list_qt_parts` in `scripts/list_linked_licenses.py`.

**Microsoft's static libraries have an entry without a licence text.**
- **Options:** leave them out, as for macOS' `libclang_rt.osx.a`; name them without a text; copy a text of Microsoft's.
- **Reason:** the file should name what is linked, and which text applies is question 9.
- **Reverse:** `microsoft_entry` in `scripts/write_license_notices.py`, then run it again for Windows.

**The Windows download gets the notices file through `results/`.**
- **Options:** the path list of "Upload the results", which all six jobs share; a copy into `results/` on Windows only.
- **Reason:** the other downloads stay as they are.
- **Reverse:** one line in "Write a note for whoever downloads the tools" in `build_qt.yml`.

# Task 17: licences and notices

Done on macOS 27.2 (Apple silicon), Windows 11 and Fedora 45, Qt 6.12.1, 2026-12-24. The sections up to "Tests" are about macOS unless they
say otherwise; [Windows](#windows) and [Linux](#linux) have their own.

## Questions for the maintainer or a lawyer

Nothing here was decided. The facts are below each question.

1. **Is linking Qt statically fine under the LGPL the way we do it?** The spec reads section 4d0 as: users can relink because WED's source and
   lockfile are public, and says Laminar should confirm that. The About box, `README.md` and the notices file say, as the plan asks, that this can be done. Other ways: also offer the object files, link Qt dynamically, or buy a
   commercial licence. Building WED with a modified Qt was tried on Windows and works, see [below](#building-wed-with-a-modified-qt); macOS and Linux were not tried.
2. **Where do we offer Qt's source, and for how long?** The About box, `README.md` and the notices file point to Qt's own server. The CI artifact can only be
   downloaded with a GitHub login and expires after 90 days. A release might need a copy of our own. The recipe also applies one small patch (a build fix, `6.12.1-entrypoint-sync-headers.patch`),
   which Qt's server doesn't have in that archive: `README.md` and the notices file name the script that fetches both, the About box doesn't.
3. **What does WED's MIT licence mean for the combined program,** which also contains Qt (LGPL) and the other licences in the list? The notices
   say only that WED's own source is under MIT/X11.
4. **Which licence do we choose where there is a choice?** Nothing was chosen; the file has the texts as supplied.
   - FreeType, and the rasterizer from it inside Qt: FTL or GPL 2. Conan's recipe says only FTL.
   - A recipe that lists several licences, some of them GPL, now makes the script fail, unless the package was looked at and is
     named in it. Only xz 5.8.5 is (question 6). Is that reading of xz right?
   - BLAKE2 in Qt: CC0 or Apache 2.0.
   - Qt: the recipe says LGPL 3; Qt's own list says commercial, LGPL 3, GPL 2 or GPL 3.
5. **What do we do about code without a licence text?**
   - `src/Network/b64.c`: no author and no licence. The notices file says that no licence text was found.
   - `src/Utils/MatrixUtils.cpp`: "Copyright NVIDIA Corporation, 2000" and no terms. The file has only that line.
   - `libclang_rt.osx.a`, two objects of Apple's compiler runtime: no text comes with it. The notices file says so.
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

11. **Linux: what do we do about the compiler's and glibc's start-up code inside the programs?** `crtbegin.o` and `crtend.o` are from GCC;
   `crt1.o`, `crti.o`, `crtn.o` and two objects of `libc_nonshared.a` are from glibc. Fedora declares both packages under long lists with GPL and LGPL,
   some with exceptions for compiled programs; which part applies to these files was not looked up. The notices file names them and says that no licence text was found. The
   script names them without checking a licence, so they don't make it fail.
12. **Linux: are these recipes' words right?** All texts were copied.
   - fontconfig: the recipe says MIT. The text has several parts; the main one is worded like HPND, and one is in the words of MIT.
   - xkbcommon: the recipe says MIT. The text calls its parts "derivative of the MIT/X11 license"; some have an extra clause about names.
   - ICU: the recipe says Unicode-3.0. The text also has those of other parts, among them the GPL with an exception for `aclocal.m4`
     and `config.guess`, two files of ICU's build system.
   - GLEW: as in question 10.
13. **Does the About box have to show more, under section 4c of the LGPL?** That section is about a program that "displays copyright notices during
   execution": it asks for the library's copyright notice among them, and a reference to the copies of the GPL and LGPL. WED's About box shows
   Laminar's copyright. For Qt it shows the version, "under the LGPL version 3" and where the source is, but no copyright notice of Qt and not where
   the licence texts are (`LICENSES-ThirdParty.txt`). Other ways: add both to the box; open the file from the box or the Help menu; leave it. ObjView
   and XGrinder were not looked at for this.

## What was done

- **Step 1, done.** `scripts/list_linked_licenses.py`, tests first. The Qt targets write `<target>.map` into the build folder, with the
  linker option for each platform (`cmake/Qt.cmake`, which native builds don't read). Exit 1: something linked is only under the GPL, or
  its licence is unknown, or its recipe lists the GPL among others and nobody reviewed it. Exit 2: a line it doesn't understand, or a linked file that belongs to nothing it knows; it lists those.
- **Step 2, macOS only.** `scripts/write_license_notices.py` writes `src/WEDResources/LICENSES-ThirdParty.txt`. Each platform replaces only
  its own entries, and the file says at the top which platforms it covers.
- **Not in the plan's file list:** `write_license_notices.py`, `test/licenses/`, `.github/scripts/fetch_qt_source.sh`, `cmake/Qt.cmake` (the maps) and
  `__pycache__/` in `.gitignore`. The graph has to come from `conan install`, because `conan graph info` gives no package folders.
- **Step 3, done.** About box, `README.md` and the top of the notices file (the release notes `README.WorldEditor` also go into native packages, so they are as before). The FLTK line was already only in native Linux builds. A native WED has no Qt text.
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
  (Cocoa plugin, forkfd, `QEventDispatcher` on macOS) are not listed for Windows. `b64.c` is linked and named without a text (question 5).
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
- **CI:** the Windows Qt download now has the notices file, copied into `results/` (since fix round 1 in "Show the probe results", for all systems). The
  path list of "Upload the results" would have put it into the native, macOS and Linux downloads too.
- **Unverified:** the maps are from this machine. CI links with Visual Studio 2022 and maybe another SDK, so its list of Microsoft's libraries can
  differ; CI doesn't run the scripts. Native WED was not rebuilt: nothing that it is built from changed.
- **To repeat it:** unpack Qt's source with long paths allowed, or some files are missing and the script stops at the first one it needs.

`python -m unittest discover -s test/licenses`: 41 passed. The fifth new test, for the entry about Microsoft's libraries, was written with its code.

## Linux

Fedora 45, GCC 16.2, GNU ld 2.47, Release, with the packages of `conan/qt.lock`. Qt was compiled on this machine; its package has
`sbom/qtbase-6.12.1.spdx` and `sbom/qtwayland-6.12.1.spdx`.

| | WED | ObjView | XGrinder |
|---|---|---|---|
| Linked files in the map | 3081 | 2229 | 2071 |
| from Conan packages | 2664 | 2185 | 2046 |
| from this repository | 410 | 38 | 19 |
| from GCC and glibc | 7 | 6 | 6 |
| unknown | 0 | 0 | 0 |

The script ends with 0 for all three.

| | |
|---|---|
| All three | brotli, bzip2, double-conversion, expat, fontconfig, freetype, glew, harfbuzz, icu, libpng, md4c, openssl, pcre2, qt, xkbcommon, zlib, and the header-only cpp-httplib |
| WED and ObjView | also libjpeg, libsquish, libtiff, xz_utils |
| Only WED | also jsoncpp, libcurl, libgeotiff, proj, sqlite3 and the header-only nlohmann_json |
| Qt | Core, Gui, Widgets, OpenGL, OpenGLWidgets, WaylandClient, XcbQpa, the Wayland and XCB plugins |

- **Linked on Linux but not on macOS:** fontconfig, ICU, xkbcommon and GLEW (Windows has GLEW too), 17 Wayland protocols and XCB-XInput in Qt. expat is
  in all three programs, because fontconfig needs it. **Not on Linux:** the Cocoa plugin and `QEventDispatcher` on macOS.
- **Nothing of these is linked,** though they are in the graph: glib, libiconv, libmount, libselinux, elfutils, odbc, shapelib, libtool (LGPL or GPL),
  and libffi, libxml2, zstd, lz4, libpq.
- **Not inside the programs:** libstdc++, libgcc_s, glibc, OpenGL, X11 and Wayland libraries. The script lists every shared library the linker read, also
  those it then left out, and does not check them as it does on Windows.
- **The notices file** has 81 entries for Linux, 21 of them new. The 65 older entries are unchanged except for "Linked on".

### Fixes in the script

The real maps were read correctly from the start. Two faults showed up when looking closer:

1. **A line of a GNU map that it didn't know was skipped,** and the file in it with it. Now it stops, as this report already said it did. With one line of
   the real map damaged, zlib moved to "nothing of it in the map" and the script ended with 0.
2. **Header-only packages were listed for every program.** Conan's graph also names what is only needed indirectly, so ObjView and
   XGrinder got nlohmann_json. The notices file is the same either way.

```
FAIL: test_header_only_packages_are_listed            (nlohmann_json's case, on an extended old test)
FAIL: test_real_map_with_a_broken_line_fails          AssertionError: 0 != 2
Ran 43 tests   FAILED (failures=2)
Ran 43 tests   OK
```

`test/licenses/gnu_ld_2.47.map` is the map of XGrinder, shortened from 36 MB to 6 KB, with the packages' folders replaced.

### Checks

- **Nothing dropped:** the first part of a GNU map lists each object taken from a library. A separate script compared that list with what the parser
  counts as linked: 2660, 2180 and 2041 objects, none missing. Every line of the three maps has a known form.
- **ld 2.38,** the version of Ubuntu 22.04: three small programs linked in a container, one of them fully static, are read as well.
- **Refused with exit 2:** the map of XGrinder cut in half, cut at a line end after three quarters, and with zlib's folder changed.
- **Texts:** a script that shares no code with the generator compared the 81 entries for Linux with their 88 files: equal byte for byte except for
  line ends. It also compared the 65 older entries with the file before.
- **About box, Qt:** looked at on X11 in a headless compositor at font sizes 12, 14 and 18. Nothing overlaps and the new lines fit. At 14 the old line with
  `developer.x-plane.com/code` touches the right edge, as on the Mac.
- **About box, native:** built from this branch and looked at in the same way at size 12: it has the FLTK lines and nothing about Qt. The source for it is the same
  as on `master`.
- **`bundle.sh`:** with `WED_TOOLKIT=qt` in the environment it adds the notices file for `wed` and `tools`. Run on scratch folders with a stand-in for `scp`:
  without the variable, or with `native`, the archives have the same files as before; with `qt`, one more. It was not run on a real release, and still expects
  the old build folders.

### Unverified

- The maps are from this machine. CI builds on Ubuntu 22.04 with GCC 11, where the files of GCC and glibc can differ; CI doesn't run the scripts.
- The About box was not looked at on Wayland.

## Fix round 1

After a review, on Linux, for all three platforms. The numbers are those of the review's list.

1. **Licence names:** only four `LicenseRef-` names are known now, those of Qt that were looked at. Any other is unknown: exit 1.
2. **GNU maps:** a row without its file name stops the script, and so does a library member that the map says was included but that has no section.
   If Qt is linked and no third-party parts of it were found, it stops too.
3. **Minor ones:** compiler runtime files count only from `/lib`, `/usr/lib` or Apple's developer folders; code under `SDK/` needs an entry; a recipe's list with a
   GPL-only licence in it is exit 1 unless the package is in `REVIEWED_LISTS`.
4. **Qt's address** is now the one under `archive/qt`, which exists and has the file.
5. **`README.WorldEditor`** is as before Task 17. The Qt paragraph is at the top of the notices file; `README.md` keeps its own.
6. **Named without a text:** `b64.c`, Apple's compiler runtime, the start-up files of GCC and glibc. The entry for `MatrixUtils.cpp` says that the text has no terms.
7. **`bundle.sh`** stops before packing if a program has Qt inside and `WED_TOOLKIT` isn't `qt`. It looks for the text `QT_QPA_PLATFORM` in the programs.
8. **CI:** all Qt jobs put the notices file into `results/`, which "Upload the results" takes. The same step runs the script tests.
9. **Question 13** is new.

**Tests:** 9 new ones and 2 extended ones, written first: `Ran 52 tests  FAILED (failures=10, errors=1)`, now `Ran 52 tests  OK`.

**Checks**
- The three real Linux maps: exit 0, with the same packages as before. Two small maps of ld 2.38 are read as well.
- The reviewer's changed maps and graphs again: those that this round is about now give 1 or 2. Not changed, and still 0:
  - a quarter of the lines gone from the middle: every library member still has other rows, so the list is the same;
  - a header-only package whose recipe doesn't say so (tried with cpp-httplib): it is missing from the list, and only shows under "In the graph, but nothing of it in the map".
    Since then changed for the packages that we require ourselves: exit 2. One that only a linked package requires is still missed;
  - a shared library from a Conan package: on Linux it is only listed, as the Wayland ones are on purpose.
- Notices: none of the 86 entries is gone, and only that of `MatrixUtils.cpp` changed. 3 are new. The 81 Linux entries with a text were compared with their sources again.
- `bundle.sh` with a stand-in for `scp`, real native and Qt programs from Linux, also inside made-up `.app` folders: Qt without the variable gives exit 1, no
  archive and no upload; native packages have no notices file.

**Unverified**
- The new entries for macOS and Windows (`b64.c`, Apple's runtime) come from what this report says is linked there, not from their maps. The Mac and Windows should run
  both scripts again, with `--check` for the notices. The folders for Apple's runtime are from the usual place of Xcode, not from a real map.
- That Mac and Windows programs contain the text `QT_QPA_PLATFORM` as it is: only tried with Linux programs.
- The changed CI step has not run yet.

## Building WED with a modified Qt

Tried on Windows 11 with Visual Studio 2026 (v143 tools), Conan 2.35.0 and a new, empty Conan cache with only conan-center. It works without changes
to our scripts. The steps are in `Building.md`, under "Building WED with a modified Qt". The clone was an existing one with a new `build_qt`.

- **The change:** a patch to `QMenuBar::paintEvent` that draws "This Qt was modified" in red at the right end of the menu bar.
- **Recipe:** exporting the copied recipe unchanged gives the locked revision `8eeb055e…`, so the copy is right. With the patch it is a new one.
- **Unchanged lockfile:** no error. Conan ignores the changed recipe and downloads the normal Qt. `conan lock add` leaves the old revision in the
  file, and Conan still uses that one. `conan lock update` replaces it. The other 54 packages in the graph keep their revisions.
- **Qt from source:** Conan's log says "Building from source" and applies the patch; 1556 build steps. The package id, `000feb0c…`, is the one
  that our normal build asks for first, so settings and options are the same (`shared=False`). For the normal build no such package exists, and Conan takes
  the prebuilt one, which differs only in C++17 instead of 20.
- **In WED:** `WED.exe` has the text once (UTF-16) and shows it in the menu bar. WED starts, makes a package and quits normally.
- **Cross-check:** WED built with the unchanged lockfile, and again after `git checkout conan/qt.lock`, doesn't have the text. Those two use the prebuilt
  Qt; an unchanged Qt was not compiled from source here.
- **Unverified:** Visual Studio 2022, and Conan's cache in its usual folder (this one had a very short path). macOS and Linux. The steps for them follow from `cmake.sh`. macOS normally downloads Qt, so there too it would be compiled for the first time.
- **macOS, later:** steps 1 and 3 to 5 work, with a small test patch and a Conan cache of its own; `conan graph info` then says `Build` for Qt. The old
  step 1 was wrong for a cache that already has the recipe: Conan skips the download and has no folder with the patches, and the `cp` would then have copied
  from `/`. The Windows commands have the same first fault. **Only a real build can show:** whether Qt compiles with the Mac's Xcode and SDK, for macOS 14.4 as the
  profile asks; whether the Xcode generator, the default of `cmake.sh`, links WED with it; whether the change shows in WED; time and disk space.

## Left out

- `scripts/bundle.sh` packs the notices file only with `WED_TOOLKIT=qt` in the environment (see [Linux](#linux)). Without it, it refuses a program with Qt inside.
- The About box doesn't mention the notices file, see question 13.

## Proposed entry for `decisions.md`

**Qt's third-party parts are listed by library, not by object file.**
- **Options:** only what the map proves; everything Qt names for a linked library; everything in Qt.
- **Reason:** the map can't show code that is compiled into Qt's own objects, and an entry too many does less harm than one missing.
- **Reverse:** `list_qt_parts` in `scripts/list_linked_licenses.py`.

**Microsoft's static libraries have an entry without a licence text.**
- **Options:** leave them out; name them without a text; copy a text of Microsoft's.
- **Reason:** the file should name what is linked, and which text applies is question 9.
- **Reverse:** `microsoft_entry` in `scripts/write_license_notices.py`, then run it again for Windows.

**The Qt downloads get the notices file through `results/`.**
- **Options:** the path list of "Upload the results", which all six jobs share; a copy into `results/` in the Qt jobs.
- **Reason:** the native downloads stay as they are.
- **Reverse:** one line in "Show the probe results" in `build_qt.yml`.

**`bundle.sh` learns from `WED_TOOLKIT` that a build uses Qt.**
- **Options:** the variable that `cmake.sh` already uses; a new argument; looking into the program.
- **Reason:** the arguments stay as they are, and native packages can't change by accident.
- **Reverse:** the `if` before "cd" in `scripts/bundle.sh`.

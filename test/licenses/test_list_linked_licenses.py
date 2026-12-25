"""Tests for scripts/list_linked_licenses.py: python3 -m unittest discover -s test/licenses

The macOS maps follow real ones from Apple's ld. MSVC_REAL is shortened from the maps of WED and XGrinder, and
gnu_ld_2.47.map from that of XGrinder on Linux, with the packages' folders replaced. GNU_MAP and MSVC_MAP were written from the linkers' documented format.
"""
import contextlib
import io
import json
import re
import sys
import tempfile
import unittest
import unittest.mock
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))
import list_linked_licenses as lll

APPLE_MAP = """\
# Path: WED.app/Contents/MacOS/WED
# Arch: arm64
# Object files:
[  0] linker synthesized
[  1] {root}/qt/lib/objects-Release/Gui_resources_1/.qt/rcc/qrc_qpdf_init.cpp.o
[  2] CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o
[  3] CMakeFiles/WED.dir/src/lzma19/C/LzmaDec.c.o
[  4] {root}/zlib/lib/libz.a(adler32.o)
[  5] {root}/qt/lib/libQt6Gui.a[12](qimage.cpp.o)
[  6] /Xcode.app/SDKs/MacOSX.sdk/usr/lib/libSystem.tbd
[  7] /Applications/Xcode.app/Contents/Developer/Toolchains/XcodeDefault.xctoolchain/usr/lib/clang/21/lib/darwin/libclang_rt.osx.a(divdc3.c.o)
[  8] {root}/m4/lib/libm4.a(unused.o)
# Sections:
# Address	Size    	Segment	Section
0x100008100	0x0000041C	__TEXT	__text
# Symbols:
# Address	Size    	File  Name
0x100000000	0x00000000	[  0] __mh_execute_header
0x100008100	0x0000001C	[  1] _init
0x100008200	0x0000001C	[  2] _main
0x100008300	0x0000001C	[  3] _LzmaDec_Init
0x100008400	0x0000001C	[  4] _adler32
0x100008500	0x0000001C	[  5] __ZN6QImageC1Ev
0x100008500	0x0000001C	[  7] ___divdc3
"""

APPLE_DEAD = """
# Dead Stripped Symbols:
#        	Size    	File  Name
<<dead>> 	0x00000010	[  8] _unused
"""

GNU_MAP = """\
Archive member included to satisfy reference by file (symbol)

{root}/zlib/lib/libz.a(adler32.o)
                              CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o (adler32)

Discarded input sections

 .text.gone     0x0000000000000000       0x20 {root}/m4/lib/libm4.a(unused.o)

Memory Configuration

Name             Origin             Length             Attributes
*default*        0x0000000000000000 0xffffffffffffffff

Linker script and memory map

LOAD /usr/lib/gcc/x86_64-linux-gnu/11/../../../x86_64-linux-gnu/Scrt1.o
LOAD CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o
LOAD COPYING.res.o
LOAD {root}/zlib/lib/libz.a
LOAD {root}/m4/lib/libm4.a
LOAD /usr/lib/x86_64-linux-gnu/libX11.so
START GROUP
LOAD /lib/x86_64-linux-gnu/libc.so.6
END GROUP
                [!provide]                        PROVIDE (__executable_start = SEGMENT_START ("text-segment", 0x0))

.text           0x0000000000001000     0x2000
 *(.text.unlikely .text.*_unlikely .text.unlikely.*)
 .text          0x0000000000001000       0x26 /usr/lib/gcc/x86_64-linux-gnu/11/../../../x86_64-linux-gnu/Scrt1.o
 *fill*         0x0000000000001026        0xa
 .text.startup  0x0000000000001030       0x40 CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o
                0x0000000000001030                main
 .text._ZN8AVeryLongSectionName3fooEv
                0x0000000000001070       0x10 CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o
 .text          0x0000000000001080      0x100 {root}/zlib/lib/libz.a(adler32.o)
                0x0000000000001080                adler32
 .plt           0x0000000000001180       0x10 linker stubs

.data           0x0000000000004000       0x30
 .data          0x0000000000004000       0x10 COPYING.res.o
 COMMON         0x0000000000004010        0x4 CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o

/DISCARD/
 *(.note.GNU-stack)

.comment        0x0000000000000000       0x2b
 .comment       0x0000000000000000       0x2b {root}/m4/lib/libm4.a(comment.o)
OUTPUT(WED elf64-x86-64)
"""

MSVC_MAP = """\
 WED

 Timestamp is 6769f1a0 (Tue Dec 24 00:00:00 2026)

 Preferred load address is 0000000140000000

 Start         Length     Name                   Class
 0001:00000000 0004a3f0H .text$mn                CODE
 0002:00000000 00000a10H .idata$5                DATA

  Address         Publics by Value              Rva+Base               Lib:Object

 0000:00000000       __guard_flags              0000000000000000     <absolute>
 0001:00000000       main                       0000000140001000 f   WED_AppMain.obj
 0001:00000100       ?Foo@@YAXXZ                0000000140001100 f i WED_AppMain.obj
 0001:00000200       adler32                    0000000140001200 f   zlib:adler32.obj
 0001:00000300       ??0QImage@@QEAA@XZ         0000000140001300 f   Qt6Gui:qimage.cpp.obj
 0001:00000400       ?qInit@@YAHXZ              0000000140001400 f   qrc_qpdf_init.cpp.obj
 0001:00000500       mainCRTStartup             0000000140001500 f   MSVCRT:exe_main.obj
 0002:00000000       __imp_GetLastError         000000014004b000     kernel32:KERNEL32.dll
 0002:00000008       __ImageBase                0000000140000000     <linker-defined>

 entry point at        0001:00000500

 Static symbols

 0001:00000600       LzmaDec_DecodeReal         0000000140001600 f   LzmaDec.obj
"""

# Real lines: the resources and the manifest row are from different programs
MSVC_REAL = r"""
 WED

 Preferred load address is 0000000140000000

 Start         Length     Name                   Class
 0001:0011b310 014b6ab0H .text$mn                CODE
 0002:00000000 00002638H .idata$5                DATA

  Address         Publics by Value              Rva+Base               Lib:Object

 0000:00000000       __AbsoluteZero             0000000000000000     <absolute>
 0001:0011e130       ?_Xlength@?$vector@PEADV?$allocator@PEAD@std@@@std@@CAXXZ 000000014011f130 f i WED_AppMain.obj
 0001:013e9880       RoGetActivationFactory     00000001413ea880 f   runtimeobject:api-ms-win-core-winrt-l1-1-0.dll
 0001:013e9880       WINRT_IMPL_RoGetActivationFactory 00000001413ea880 f   runtimeobject:api-ms-win-core-winrt-l1-1-0.dll
 0001:015c9f60       adler32                    00000001415caf60 f   zlib:adler32.c.obj
 0001:015ccd98       mainCRTStartup             00000001415cdd98 f   MSVCRT:exe_main.obj
 0001:015d1320       __std_exception_copy       00000001415d2320 f   vcruntime:VCRUNTIME140.dll
 0001:015d1a98       __delayLoadHelper2         00000001415d2a98 f   delayimp:delayhlp.obj
 0001:015d1e10       RtlCopyVolatileMemory      00000001415d2e10 f   volatileaccessu:volatileaccess.obj
 0002:00000178       \177ADVAPI32_NULL_THUNK_DATA 0000000141614178     advapi32:ADVAPI32.dll
 0002:00000848       __imp_GetProcAddress       0000000141614848     kernel32:KERNEL32.dll
 0002:00002668       __guard_memcpy_fptr        0000000141616668     vcruntime:softmemtag.obj
 0002:0107cec0       IID_IUnknown               0000000142690ec0     uuid:unknwn_i.obj

 entry point at        0001:015ccd98

 Static symbols

 0001:003e53d0       LzmaDec_AllocateProbs      00000001403e63d0 f   LzmaDec.obj
 0006:00000060       $R000000                   0000000141834060     * linker generated manifest res *
 0007:00002ca0       $R000000                   0000000142b0eca0     WED.res
"""

SPDX = """\
SPDXVersion: SPDX-2.3
DocumentName: qtbase-6.12.1

PackageName: Core
SPDXID: SPDXRef-Core
PackageLicenseConcluded: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

FileName: ./lib/{core}
SPDXID: SPDXRef-File-Core
Relationship: SPDXRef-Core CONTAINS SPDXRef-File-Core

PackageName: Gui
SPDXID: SPDXRef-Gui
PackageLicenseConcluded: {gui_license}
Relationship: SPDXRef-Gui DEPENDS_ON SPDXRef-Core
Relationship: SPDXRef-Gui DEPENDS_ON SPDXRef-Raster

FileName: ./lib/{gui}
SPDXID: SPDXRef-File-Gui
Relationship: SPDXRef-Gui CONTAINS SPDXRef-File-Gui

PackageName: Gui_Attribution_grayraster
SPDXID: SPDXRef-Raster
PackageLicenseConcluded: FTL OR GPL-2.0-only
PackageCopyrightText: <text>Copyright 2000-2016 by David Turner.
Second line</text>
PackageComment: <text>
    Information extracted from:
     /src_dir/qtbase/src/gui/painting/qt_attribution.json
    Id: grayraster
    Name: Anti-aliasing rasterizer
    License file: ../../3rdparty/freetype/LICENSE.txt
</text>
"""
WAYLAND_SPDX = """
PackageName: QWaylandIntegrationPlugin
SPDXID: SPDXRef-Wayland
PackageLicenseConcluded: LGPL-3.0-only

FileName: ./plugins/platforms/libqwayland.a
SPDXID: SPDXRef-File-Wayland
Relationship: SPDXRef-Wayland CONTAINS SPDXRef-File-Wayland
"""
QT_LICENSE = "LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only"


class Case(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.nodes = {"0": {"ref": "conanfile", "name": None, "context": "host", "license": None,
                            "package_folder": None, "package_type": "unknown", "dependencies": {}}}

    def package(self, name, license, files=(), direct=True, **extra):
        folder = self.root / name
        for f in files:
            (folder / f).parent.mkdir(parents=True, exist_ok=True)
            (folder / f).touch()
        folder.mkdir(exist_ok=True)
        key = str(len(self.nodes))
        self.nodes[key] = {"ref": f"{name}/1.0#abc", "name": name, "context": "host", "license": license,
                           "package_folder": str(folder), "package_type": "static-library", "dependencies": {}, **extra}
        if direct:
            self.nodes["0"]["dependencies"][key] = {"direct": True}
        return key

    def unix_packages(self, zlib_license="Zlib", gui_license=QT_LICENSE):
        self.package("zlib", zlib_license, ["lib/libz.a"])
        self.package("m4", "GPL-3.0-only", ["lib/libm4.a"])
        self.package("qt", "LGPL-3.0-only", ["lib/libQt6Gui.a", "lib/libQt6Core.a"])
        self.sbom("libQt6Core.a", "libQt6Gui.a", gui_license)

    def windows_packages(self):
        self.package("zlib", "Zlib", ["lib/zlib.lib"])
        self.package("qt", "LGPL-3.0-only", ["lib/Qt6Gui.lib", "lib/Qt6Core.lib",
                                             "lib/objects-Release/Gui_resources_1/.qt/rcc/qrc_qpdf_init.cpp.obj"])
        self.sbom("Qt6Core.lib", "Qt6Gui.lib", QT_LICENSE)

    def sbom(self, core, gui, gui_license):
        (self.root / "qt/sbom").mkdir()
        (self.root / "qt/sbom/qtbase.spdx").write_text(SPDX.format(core=core, gui=gui, gui_license=gui_license))

    def run_on(self, text):
        map_file = self.root / "WED.map"
        map_file.write_bytes(text.replace("{root}", str(self.root)).encode("utf-8", "surrogateescape"))
        graph = self.root / "graph.json"
        graph.write_text(json.dumps({"graph": {"nodes": self.nodes}}))
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            status = lll.main([str(map_file), str(graph)])
        return status, out.getvalue(), err.getvalue()

    def assert_fails(self, text, message):
        status, out, err = self.run_on(text)
        self.assertEqual(status, 2, out + err)
        self.assertIn(message, err)


class AppleTests(Case):
    def test_lists_packages_and_parts(self):
        self.unix_packages()
        status, out, err = self.run_on(APPLE_MAP)
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 +Zlib")
        self.assertRegex(out, r"qt/1\.0 +LGPL-3\.0-only")
        self.assertIn("Gui_Attribution_grayraster", out)
        self.assertIn("src/lzma19", out)
        self.assertIn("libclang_rt.osx.a", out)
        self.assertIn("libSystem.tbd", out)

    def test_package_without_symbols_is_not_linked_but_named(self):
        self.unix_packages()
        for text in (APPLE_MAP, APPLE_MAP + APPLE_DEAD):
            status, out, _ = self.run_on(text)
            self.assertEqual(status, 0)
            self.assertRegex(out, r"(?s)In the graph, but nothing of it in the map:.*m4/1\.0")

    def test_gpl_only_package_fails(self):
        self.unix_packages(zlib_license=["GPL-2.0-or-later", "GPL-3.0-or-later"])
        status, out, err = self.run_on(APPLE_MAP)
        self.assertEqual(status, 1)
        self.assertIn("zlib/1.0: only under the GPL", err)

    def test_unknown_license_fails(self):
        for license in (None, "", [], "Zlibb", "Zlib OR", "LicenseRef-Proprietary", "MIT OR LicenseRef-Proprietary"):
            self.nodes = {"0": self.nodes["0"]}
            self.nodes["0"]["dependencies"] = {}
            if (self.root / "qt/sbom").exists():
                (self.root / "qt/sbom/qtbase.spdx").unlink()
                (self.root / "qt/sbom").rmdir()
            self.unix_packages(zlib_license=license)
            status, _, err = self.run_on(APPLE_MAP)
            self.assertEqual(status, 1, license)
            self.assertIn("zlib/1.0: unknown licence", err)

    def test_mixed_list_is_reported_for_a_person(self):
        self.unix_packages(zlib_license=["Unlicense", "LGPL-2.1-or-later"])
        status, out, _ = self.run_on(APPLE_MAP)
        self.assertEqual(status, 0)
        self.assertRegex(out, r"(?s)Needs a person to look at:.*zlib/1\.0")

    def test_mixed_list_with_gpl_fails_unless_reviewed(self):
        self.unix_packages(zlib_license=["Unlicense", "GPL-2.0-or-later"])
        status, _, err = self.run_on(APPLE_MAP)
        self.assertEqual(status, 1)
        self.assertIn("zlib/1.0: GPL-2.0-or-later is in the recipe's list", err)
        with unittest.mock.patch.dict(lll.REVIEWED_LISTS, {"zlib/1.0": "looked at"}):
            status, out, _ = self.run_on(APPLE_MAP)
        self.assertEqual(status, 0)
        self.assertRegex(out, r"(?s)Needs a person to look at:.*zlib/1\.0.*looked at")

    def test_corrected_license_replaces_that_of_the_recipe(self):
        self.unix_packages(zlib_license="Zlib AND DocumentRef-COPYING")
        with unittest.mock.patch.dict(lll.CORRECTED_LICENSES, {"zlib/1.0": "(AFL-2.1 OR GPL-2.0-or-later) AND TCL"}):
            status, out, err = self.run_on(APPLE_MAP)
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 +\(AFL-2\.1 OR GPL-2\.0-or-later\) AND TCL")

    def test_qt_without_parts_fails(self):
        self.unix_packages()
        self.nodes["3"].update(name="qtbase", ref="qtbase/6.12.1")
        self.assert_fails(APPLE_MAP, "no third-party parts of Qt")

    def test_runtime_from_another_folder_fails(self):
        self.unix_packages()
        for folder in ("/opt/lib", "/Applications/Other.app/lib"):
            self.assert_fails(re.sub(r"/Applications/\S*/darwin", folder, APPLE_MAP), "libclang_rt.osx.a")

    def test_code_under_sdk_needs_an_entry(self):
        self.unix_packages()
        self.assert_fails(APPLE_MAP.replace("src/lzma19/C/LzmaDec.c.o", "SDK/nedmalloc/nedmalloc.c.o"), "SDK/nedmalloc/nedmalloc.c")

    def test_gpl_only_qt_module_fails(self):
        self.unix_packages(gui_license="LicenseRef-Qt-Commercial OR GPL-3.0-only")
        status, _, err = self.run_on(APPLE_MAP)
        self.assertEqual(status, 1)
        self.assertIn("Gui: only under the GPL", err)

    def test_unmatched_archive_fails(self):
        self.unix_packages()
        self.assert_fails(APPLE_MAP.replace("{root}/zlib/lib/libz.a", "/opt/lib/libz.a"), "/opt/lib/libz.a")

    def test_unknown_project_object_fails(self):
        self.unix_packages()
        self.assert_fails(APPLE_MAP.replace("WED_AppMain.cpp.o", "NoSuchFile.cpp.o"), "NoSuchFile.cpp.o")

    def test_broken_rows_fail(self):
        self.unix_packages()
        self.assert_fails(APPLE_MAP.replace("0x100008400	0x0000001C	[  4] _adler32", "what is this"), "line 22")
        self.assert_fails(APPLE_MAP.replace("[  4] _adler32", "[ 44] _adler32"), "44")
        self.assert_fails(APPLE_MAP[:APPLE_MAP.index("# Symbols:")], "Symbols")
        self.assert_fails(APPLE_MAP + "# Something new:\n", "Something new")

    def test_map_that_was_cut_off_fails(self):
        self.unix_packages()
        self.assert_fails(APPLE_MAP[:APPLE_MAP.index("0x100008400")], "cut off")
        self.assert_fails(APPLE_MAP[:-3], "cut off")

    def test_symbol_names_need_not_be_utf8(self):
        self.unix_packages()
        self.assertEqual(self.run_on(APPLE_MAP + "0x100008600\t0x1\t[  2] literal string: \udcff\n")[0], 0)

    def test_header_only_packages_are_listed(self):
        self.unix_packages()
        self.package("httplib", "MIT", package_type="header-library")
        json_key = self.package("json", "MIT", direct=False, package_type="header-library")
        other_key = self.package("other", "MIT", direct=False, package_type="header-library")
        deep_key = self.package("deep", "MIT", direct=False, package_type="header-library")
        self.nodes["1"]["dependencies"][json_key] = {"direct": True}
        self.nodes["2"]["dependencies"][other_key] = {"direct": True}
        self.nodes[json_key]["dependencies"][deep_key] = {"direct": True}
        for key in (json_key, other_key, deep_key):         # Conan also lists what is only needed indirectly
            self.nodes["0"]["dependencies"][key] = {"direct": False}
        status, out, _ = self.run_on(APPLE_MAP)
        self.assertEqual(status, 0)
        self.assertRegex(out, r"httplib/1\.0 .*header-only")
        self.assertRegex(out, r"json/1\.0 .*header-only")
        self.assertRegex(out, r"deep/1\.0 .*header-only")
        self.assertNotRegex(out, r"other/1\.0 .*header-only")

    def test_direct_package_of_unknown_type_fails(self):
        self.unix_packages()
        key = self.package("httplib", "MIT", ["include/httplib.h"], package_type="unknown")
        for change in ({}, {"package_type": None}, None):
            with self.subTest(change=change):
                if change is None:
                    del self.nodes[key]["package_type"]
                else:
                    self.nodes[key].update(change)
                self.assert_fails(APPLE_MAP, "httplib/1.0")

    def test_unknown_type_is_fine_if_linked_or_not_ours(self):
        self.unix_packages()
        self.nodes["1"]["package_type"] = "unknown"
        self.package("indirect", "MIT", direct=False, package_type="unknown")
        self.package("shapelib", "MIT", ["lib/libshp.a"])
        status, out, err = self.run_on(APPLE_MAP)
        self.assertEqual(status, 0, err)
        self.assertRegex(out, r"zlib/1\.0 .*libz\.a")

    def test_missing_sbom_fails(self):
        self.unix_packages()
        (self.root / "qt/sbom/qtbase.spdx").unlink()
        self.assert_fails(APPLE_MAP, "sbom")

    def test_qt_library_missing_from_sbom_fails(self):
        self.unix_packages()
        p = self.root / "qt/sbom/qtbase.spdx"
        p.write_text(p.read_text().replace("libQt6Gui.a", "libQt6Other.a"))
        self.assert_fails(APPLE_MAP, "libQt6Gui.a")

    def test_graph_without_folders_fails(self):
        self.unix_packages()
        for n in self.nodes.values():
            n["package_folder"] = None
        self.assert_fails(APPLE_MAP, "conan install")


class GnuTests(Case):
    def test_lists_packages(self):
        self.unix_packages()
        status, out, err = self.run_on(GNU_MAP)
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 +Zlib")
        self.assertRegex(out, r"(?s)In the graph, but nothing of it in the map:.*m4/1\.0")
        self.assertIn("Scrt1.o", out)
        self.assertIn("libX11.so", out)
        self.assertIn("libc.so.6", out)

    def real_map(self):
        self.package("zlib", "Zlib", ["lib/libz.a"])
        self.package("glib", "LGPL-2.1-or-later", ["lib/libglib-2.0.a"])
        self.package("openssl", "Apache-2.0", ["lib/libcrypto.a"])
        self.package("qt", "LGPL-3.0-only", ["lib/libQt6Gui.a", "plugins/platforms/libqwayland.a"])
        self.sbom("libQt6Core.a", "libQt6Gui.a", QT_LICENSE)
        with open(self.root / "qt/sbom/qtbase.spdx", "a") as f:
            f.write(WAYLAND_SPDX)
        return (Path(__file__).parent / "gnu_ld_2.47.map").read_text(encoding="utf-8")

    def test_real_map(self):
        status, out, err = self.run_on(self.real_map())
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 .*1 objects from libz\.a")
        self.assertRegex(out, r"openssl/1\.0 .*1 objects from libcrypto\.a")
        self.assertRegex(out, r"qt/1\.0 .*3 objects from libQt6Gui\.a, libqwayland\.a, qrc_qpdf_init\.cpp\.o")
        self.assertRegex(out, r"(?s)In the graph, but nothing of it in the map:.*glib/1\.0")

    def test_real_map_with_a_broken_line_fails(self):
        text = self.real_map()
        file = "{root}/zlib/lib/libz.a(adler32.c.o)"
        row = " .text          0x0000000002494910      0x8d6 " + file
        self.assertIn(row, text)
        for broken in (" " * 16 + row[16:], "\t" + row, file, row.removesuffix(" " + file)):
            for folder in ("/conan", "C:\\conan"):       # not the real one, which looks different on Windows
                self.assert_fails(text.replace(row, broken).replace("{root}", folder), "is not understood")

    def test_real_map_without_the_file_of_a_long_row_fails(self):
        text = self.real_map()
        self.assert_fails(text.replace("0x4f CMakeFiles/XGrinder.dir/src/UI/XGrinderApp.cpp.o", "0x4f"), "is not understood")

    def test_real_map_with_a_lost_row_fails(self):
        text = self.real_map()
        lines = text.splitlines(keepends=True)
        kept = [l for l in lines if not l.startswith(" .text          0x0000000002494910")]
        self.assertEqual(len(kept), len(lines) - 1)
        self.assert_fails("".join(kept), "libz.a(adler32.c.o)")

    def test_runtime_from_another_folder_fails(self):
        text = self.real_map()
        folder = "/usr/lib/gcc/x86_64-redhat-linux/16/../../../../lib64/"
        self.assertIn(folder + "crti.o", text)
        for other in ("/opt/gpl/lib64/", "/usr/lib/gcc/x86_64-redhat-linux/16/../../../../../opt/"):
            self.assert_fails(text.replace(folder + "crti.o", other + "crti.o"), other + "crti.o")

    def test_long_section_name_is_counted(self):
        parsed = lll.parse_map(GNU_MAP.replace("{root}", "/x").encode())
        self.assertEqual(parsed.linked["CMakeFiles/WED.dir/src/WEDCore/WED_AppMain.cpp.o"], 0x40 + 0x10 + 4)

    def test_unmatched_archive_fails(self):
        self.unix_packages()
        self.assert_fails(GNU_MAP.replace("{root}/zlib/lib/libz.a", "/usr/lib/x86_64-linux-gnu/libz.a"),
                          "/usr/lib/x86_64-linux-gnu/libz.a")

    def test_broken_row_fails(self):
        self.unix_packages()
        self.assert_fails(GNU_MAP.replace("0x0000000000001080      0x100 {root}", "0x0000000000001080 {root}"), "line")

    def test_map_that_was_cut_off_fails(self):
        self.unix_packages()
        self.assert_fails(GNU_MAP[:GNU_MAP.index("OUTPUT(")], "cut off")
        self.assert_fails(GNU_MAP[:-3], "cut off")

    def test_lld_map_fails(self):
        self.unix_packages()
        self.assert_fails("             VMA              LMA     Size Align Out     In      Symbol\n"
                          "          201120           201120       10     4 .text\n", "not a link map")


class MsvcTests(Case):
    def test_lists_packages_and_parts(self):
        self.windows_packages()
        status, out, err = self.run_on(MSVC_MAP)
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 +Zlib")
        self.assertIn("Gui_Attribution_grayraster", out)
        self.assertIn("src/lzma19", out)
        self.assertIn("MSVCRT", out)
        self.assertIn("KERNEL32.dll", out)

    def test_windows_line_ends(self):
        self.windows_packages()
        self.assertEqual(self.run_on(MSVC_MAP.replace("\n", "\r\n"))[0], 0)

    def test_unmatched_library_fails(self):
        self.windows_packages()
        self.assert_fails(MSVC_MAP.replace("zlib:adler32", "foreign:adler32"), "foreign")

    def test_library_name_in_two_packages_fails(self):
        self.windows_packages()
        self.package("other", "MIT", ["lib/zlib.lib"])
        self.assert_fails(MSVC_MAP, "more than one package")

    def test_unknown_object_fails(self):
        self.windows_packages()
        self.assert_fails(MSVC_MAP.replace("LzmaDec.obj", "nosuchfile.obj"), "nosuchfile.obj")

    def test_broken_row_fails(self):
        self.windows_packages()
        self.assert_fails(MSVC_MAP.replace(" 0001:00000200       adler32  ", " 0001:0000 adler32 "), "line 16")

    def test_static_symbols_section_is_required(self):
        self.windows_packages()
        self.assert_fails(MSVC_MAP[:MSVC_MAP.index(" Static symbols")], "Static symbols")

    def test_lines_of_real_maps(self):
        self.package("zlib", "Zlib", ["lib/zlib.lib"])
        status, out, err = self.run_on(MSVC_REAL)
        self.assertEqual((status, err), (0, ""))
        self.assertRegex(out, r"zlib/1\.0 +Zlib")
        self.assertIn("src/lzma19/C/LzmaDec.c", out)
        self.assertRegex(out, r"(?s)Compiler runtime, linked in:.*MSVCRT.*delayimp.*uuid.*vcruntime.*volatile")
        self.assertIn("runtimeobject:api-ms-win-core-winrt-l1-1-0.dll", out)

    def test_unknown_resources_fail(self):
        self.package("zlib", "Zlib", ["lib/zlib.lib"])
        self.assert_fails(MSVC_REAL.replace("WED.res", "nosuchfile.res"), "nosuchfile.res")
        self.assert_fails(MSVC_REAL.replace("manifest res *", "something else *"), "something else")

    def test_foreign_dll_fails(self):
        self.package("zlib", "Zlib", ["lib/zlib.lib"])
        self.assert_fails(MSVC_REAL.replace("kernel32:KERNEL32.dll", "foreign:foreign.dll"), "foreign:foreign.dll")

    def test_dll_of_a_package_fails(self):
        self.package("zlib", "Zlib", ["lib/zlib.lib"])
        self.package("version", "MIT", ["lib/version.lib"])
        self.assert_fails(MSVC_REAL.replace("kernel32:KERNEL32.dll", "zlib:zlib1.dll"), "zlib:zlib1.dll")
        self.assert_fails(MSVC_REAL.replace("kernel32:KERNEL32.dll", "version:version.dll"), "version:version.dll")


class OtherTests(Case):
    def test_empty_and_foreign_files_fail(self):
        for text in ("", "hello\n", "Archive : foo\n"):
            self.assert_fails(text, "not a link map")

    def test_gpl_only(self):
        for text, expected in (("GPL-3.0-only", True), ("GPL-2.1", True), ("LGPL-3.0-only", False),
                               ("FTL OR GPL-2.0-only", False), ("MIT AND GPL-2.0-only", True),
                               ("LicenseRef-Qt-Commercial OR GPL-3.0-only", True),
                               ("(MIT OR GPL-2.0-only) AND Zlib", False),
                               ("GPL-3.0-only WITH Qt-GPL-exception-1.0", True)):
            self.assertEqual(lll.gpl_only(text), expected, text)


if __name__ == "__main__":
    unittest.main()

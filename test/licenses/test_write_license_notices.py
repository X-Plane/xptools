"""Tests for scripts/write_license_notices.py: python3 -m unittest discover -s test/licenses"""
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))
import write_license_notices as wln


def entry(title, body=b"text\n", platforms=()):
    return wln.Entry(title, set(platforms), "MIT", "somewhere", body)


class NoticeTests(unittest.TestCase):
    def test_file_round_trip(self):
        old = {"b": entry("b", b"\n\nblank lines\n\n", ["Linux"]), "a": entry("a", b"no line end \xe9", ["macOS"])}
        data = wln.to_bytes(old)
        self.assertEqual(wln.read_notices(data), old)
        self.assertEqual(wln.read_notices(data.replace(b"\n", b"\r\n")), old)

    def test_platform_replaces_only_its_own(self):
        old = {"gone": entry("gone", platforms=["macOS"]), "both": entry("both", platforms=["macOS", "Linux"]),
               "linux": entry("linux", platforms=["Linux"])}
        merged = wln.merge(old, {"new": entry("new"), "linux": entry("linux")}, "macOS")
        self.assertEqual({t: e.platforms for t, e in merged.items()},
                         {"both": {"Linux"}, "linux": {"Linux", "macOS"}, "new": {"macOS"}})

    def test_different_text_on_another_platform_fails(self):
        with self.assertRaises(wln.NoticeError):
            wln.merge({"a": entry("a", platforms=["Linux"])}, {"a": entry("a", b"other")}, "macOS")

    def test_separator_inside_a_text_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp, "LICENSE")
            path.write_bytes(b"a\r\n" + wln.THIN + b"\r\nb")
            with self.assertRaises(wln.NoticeError):
                wln.read_text(path)

    def test_texts_of_vendored_code_start_and_end_where_they_should(self):
        self.assertEqual(set(wln.VENDORED_TEXTS) | set(wln.WITHOUT_TEXT),
                         set(wln.lll.VENDORED.values()))
        for title in wln.VENDORED_TEXTS:
            body = wln.vendored_entry(title).body
            self.assertRegex(body, rb"(?i)copyright|public domain", title)
            self.assertNotIn(b"#include", body, title)

    def test_code_without_text_is_named(self):
        for linker, files in (("Apple ld", {"/a/libclang_rt.osx.a"}), ("GNU ld", {"/a/crti.o", "/b/crt1.o"})):
            e = wln.runtime_entry(linker, files)
            for f in files:
                self.assertIn(Path(f).name.encode(), e.body)
            self.assertIn(b"no licence text was found", e.body)
        e = wln.vendored_entry("b64.c")
        self.assertIn(b"no licence text was found", e.body)
        self.assertIn("src/Network/b64.c", e.sources)
        self.assertIn("no terms", wln.vendored_entry("NVIDIA matrix routines").license)

    def test_only_the_chosen_license_is_quoted(self):
        with tempfile.TemporaryDirectory() as tmp:
            package = wln.lll.Package(ref="dbus/1.15.8", name="dbus", license=wln.lll.CORRECTED_LICENSES["dbus/1.15.8"], folder=Path(tmp))
            Path(tmp, "licenses").mkdir()
            for name in wln.ONLY_TEXTS["dbus"] + ["GPL-2.0-or-later.txt"]:
                Path(tmp, "licenses", name).write_text(f"text of {name}")
            e = wln.package_entry(package)
            self.assertIn("We use it under AFL-2.1, not the GPL", e.license)
            self.assertIn(b"text of AFL-2.1.txt", e.body)
            self.assertNotIn(b"text of GPL", e.body)
            Path(tmp, "licenses/AFL-2.1.txt").unlink()
            with self.assertRaises(wln.NoticeError):
                wln.package_entry(package)

    def test_qt_notice_is_at_the_top(self):
        data = wln.to_bytes({"Qt 6.12.1": entry("Qt 6.12.1", platforms=["Linux"])})
        top = data[:data.index(wln.LINE)]
        self.assertIn(b"Qt 6.12.1 under the LGPL version 3", top.replace(b"\n", b" "))
        self.assertIn(b"https://download.qt.io/archive/qt/6.12/6.12.1/single/", top)

    def test_microsoft_libraries_are_named(self):
        body = wln.microsoft_entry({"MSVCRT", "msvcrt", "uuid"}, {"vcruntime:VCRUNTIME140.dll", "kernel32:KERNEL32.dll"}).body
        static, dynamic = body.split(b"Dynamically linked")
        self.assertIn(b"\n  msvcrt, uuid\n", static)
        self.assertIn(b"\n  vcruntime140.dll\n", dynamic)
        self.assertNotIn(b"kernel32", body)

    def test_committed_file_is_well_formed(self):
        data = wln.NOTICES.read_bytes().replace(b"\r\n", b"\n")
        self.assertEqual(wln.to_bytes(wln.read_notices(data)), data)


if __name__ == "__main__":
    unittest.main()

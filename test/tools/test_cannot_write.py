#!/usr/bin/env python3
"""DSFTool and DDSTool have to end with 1 if they can't write, and may leave nothing that looks like a good file.

usage: test_cannot_write.py <folder with both programs>
"""
import os
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

try:
    import resource
    import signal
except ImportError:             # Windows
    resource = None

TOOLS = Path(sys.argv.pop(1) if len(sys.argv) > 1 and not sys.argv[1].startswith("-") else "build_Release").resolve()
END = ".exe" if os.name == "nt" else ""
TEXT = """I
800
DSF2TEXT

PROPERTY sim/west -72
PROPERTY sim/east -71
PROPERTY sim/north 43
PROPERTY sim/south 42
OBJECT_DEF a.obj
""" + "OBJECT 0 -71.5 42.5 90\n" * 200


def png(side, colour=None):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + (colour * side if colour else bytes((x * 7 + y * 13) % 256 for x in range(side * 3))) for y in range(side))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


def pixels(data):
    """The colours in a PNG with 8 bits per channel."""
    at, packed = 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        if kind == b"IHDR": width, height, _, colour = struct.unpack(">IIBB", data[at + 8:at + 18])
        if kind == b"IDAT": packed += data[at + 8:at + 8 + size]
        at += size + 12
    raw, step = zlib.decompress(packed), {2: 3, 6: 4}[colour]
    above, found = bytes(width * step), set()
    for y in range(height):
        start = y * (width * step + 1)
        row = bytearray(raw[start + 1:start + 1 + width * step])
        for x in range(len(row)):
            a, b, c = row[x - step] if x >= step else 0, above[x], above[x - step] if x >= step else 0
            paeth = min((a, b, c), key=lambda v: abs(a + b - c - v))
            row[x] = (row[x] + (0, a, b, (a + b) // 2, paeth)[raw[start]]) % 256
        found |= {bytes(row[x:x + step]) for x in range(0, len(row), step)}
        above = row
    return width, height, found


class CannotWrite(unittest.TestCase):

    def setUp(self):
        self.new_folder()

    def new_folder(self):
        """Each case has one of its own, so what a failed one leaves can't make the next one fail."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.dir = Path(folder.name)
        self.out = self.dir / "out"
        (self.dir / "a.txt").write_text(TEXT)
        (self.dir / "a.png").write_bytes(png(64))
        self.assertEqual(self.run_tool("DSFTool", "--text2dsf", self.dir / "a.txt", self.dir / "a.dsf")[0], 0)
        self.modes = {
            "dsf2text": ("DSFTool", "--dsf2text", self.dir / "a.dsf", self.out),
            "text2dsf": ("DSFTool", "--text2dsf", self.dir / "a.txt", self.out),
            "quilt": ("DDSTool", "--quilt", self.dir / "a.png", 72, 72, 16, 4, 1, self.out),
            "info": ("DDSTool", "--info", self.dir / "a.png", self.out),
        }

    def run_tool(self, name, *args, limit=None, stdout=subprocess.PIPE):
        def less():
            signal.signal(signal.SIGXFSZ, signal.SIG_IGN)       # else it is killed, where a full disk gives an error
            resource.setrlimit(resource.RLIMIT_FSIZE, (limit, limit))
        done = subprocess.run([str(TOOLS / (name + END)), *map(str, args)], stdout=stdout, stderr=subprocess.PIPE, timeout=60, preexec_fn=None if limit is None else less)
        return done.returncode, (done.stdout or b"") + done.stderr

    def test_works(self):
        for name in self.modes:
            with self.subTest(name):
                self.new_folder()
                code, said = self.run_tool(*self.modes[name])
                self.assertEqual(code, 0, said)
                self.assertGreater(self.out.stat().st_size, 0)

    def test_quilt_of_one_colour(self):
        """Patches of one colour give that colour. Anything else is from outside of the picture."""
        (self.dir / "a.png").write_bytes(png(64, b"\x20\x80\xe0"))
        code, said = self.run_tool(*self.modes["quilt"])
        self.assertEqual(code, 0, said)
        width, height, found = pixels(self.out.read_bytes())
        self.assertEqual((width, height), (72, 72))
        self.assertEqual({colour[:3] for colour in found}, {b"\x20\x80\xe0"})

    def test_one_of_several_is_damaged(self):
        good = self.dir / "a.dsf"
        bad = self.dir / "bad.dsf"
        bad.write_bytes(good.read_bytes()[:-17])
        code, said = self.run_tool("DSFTool", "--dsf2text", good, bad, self.out)
        self.assertEqual(code, 1, said)
        errors = [line for line in said.splitlines() if line.startswith(b"ERROR")]
        self.assertTrue(any(b"bad.dsf" in line for line in errors), said)
        self.assertFalse(any(b"a.dsf" in line.replace(b"bad.dsf", b"") for line in errors), said)
        self.assertEqual(self.out.read_text().count("OBJECT "), 200)

    def test_folder_is_missing(self):
        for name in self.modes:
            with self.subTest(name):
                self.new_folder()
                code, said = self.run_tool(*self.modes[name][:-1], self.dir / "no" / "out")
                self.assertEqual(code, 1, said)

    def test_name_of_a_folder(self):
        for name in self.modes:
            with self.subTest(name):
                self.new_folder()
                self.out.mkdir()
                code, said = self.run_tool(*self.modes[name])
                self.assertEqual(code, 1, said)
                self.assertTrue(self.out.is_dir())

    @unittest.skipUnless(resource, "Windows has no limit for the size of files")
    def test_breaks_off(self):
        for limit in (0, 10, 2000):
            for name in self.modes:
                if name in ("info", "text2dsf") and limit > 10: continue        # these are shorter
                with self.subTest(name, limit=limit):
                    self.new_folder()
                    self.out.write_text("old")
                    code, said = self.run_tool(*self.modes[name], limit=limit)
                    self.assertEqual(code, 1, said)
                    self.assertFalse(self.out.exists(), f"{limit} bytes")

    @unittest.skipUnless(os.path.exists("/dev/full"), "only Linux has /dev/full")
    def test_full_device(self):
        for name in self.modes:
            if name == "text2dsf": continue                     # it deletes the link, and signs the file by its name
            with self.subTest(name):
                self.new_folder()
                self.out.symlink_to("/dev/full")                # never the device itself: root could delete it
                code, said = self.run_tool(*self.modes[name])
                self.assertEqual(code, 1, said)
                self.assertTrue(self.out.is_symlink())

    @unittest.skipUnless(resource, "Windows has no limit for the size of files")
    def test_other_name(self):
        """The file that was written has to go, not the link to it. On Linux OUT is opened for out."""
        for how in ("link", "case"):
            for name in self.modes:
                if name == "text2dsf": continue                 # it deletes the link and writes to a file of its own
                with self.subTest(name, how=how):
                    self.new_folder()
                    real = self.dir / ("real" if how == "link" else "OUT")
                    real.write_text("old")
                    if how == "link": self.out.symlink_to(real)
                    code, said = self.run_tool(*self.modes[name], limit=10)
                    self.assertEqual(code, 1, said)
                    self.assertFalse(real.exists())

    @unittest.skipUnless(os.path.exists("/dev/full"), "only Linux has /dev/full")
    def test_full_stdout(self):
        with open("/dev/full", "w") as full:
            code, said = self.run_tool("DSFTool", "--dsf2text", self.dir / "a.dsf", "-", stdout=full)
        self.assertEqual(code, 1, said)
        code, said = self.run_tool("DSFTool", "--dsf2text", self.dir / "a.dsf", "-")
        self.assertEqual(code, 0)
        self.assertIn(b"OBJECT_DEF a.obj", said)

    def test_list_of_infos(self):
        """--one_file adds a line, so the lines of other pictures have to stay"""
        args = ("DDSTool", "--info", "--one_file", self.dir / "a.png", self.dir / "x")
        for _ in range(2): self.assertEqual(self.run_tool(*args)[0], 0)
        info = self.dir / "info.txt"
        lines = info.read_bytes()
        self.assertEqual(lines.count(b"a.png"), 2)
        if not resource: self.skipTest("Windows has no limit for the size of files")
        code, said = self.run_tool(*args, limit=len(lines))
        self.assertEqual(code, 1, said)
        self.assertEqual(info.read_bytes(), lines)


if __name__ == "__main__":
    unittest.main()

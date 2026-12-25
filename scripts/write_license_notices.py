#!/usr/bin/env python3
"""Writes src/WEDResources/LICENSES-ThirdParty.txt: the licence texts of what is linked into the programs.

Usage: write_license_notices.py [--check] <macOS|Windows|Linux> <conan-graph.json> <qt-source> <link-map>...

<conan-graph.json> and <link-map> are those of list_linked_licenses.py, which decides what is linked. <qt-source> is the
folder qt-everywhere-src-<version>, unpacked from the archive that the Conan recipe names.

Each platform replaces only its own entries. Texts are copied byte for byte, except for line ends; do not edit the file.
--check changes nothing and exits 1 if the file does not have exactly these entries for the platform.
"""
import json
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

import list_linked_licenses as lll

REPO = lll.REPO
NOTICES = REPO / "src/WEDResources/LICENSES-ThirdParty.txt"
PLATFORMS = ("macOS", "Windows", "Linux")
LINE = b"=" * 100
THIN = b"-" * 100

# Where the licence of the third-party code in this repository is: file, first and last line
VENDORED_TEXTS = {
    "libtess2": [("SDK/libtess2/LICENSE.txt", None, None)],
    "Tri Stripper": [("src/DSF/tri_stripper_101/tri_stripper.h", 1, 51)],
    "LZMA SDK": [("src/lzma19/DOC/lzma-sdk.txt", 27, 41)],
    "NVIDIA matrix routines": [("src/Utils/MatrixUtils.cpp", 29, 29)],
    "RSA MD5": [("src/Utils/md5.c", 10, 32)],
    "SGI trackball": [("src/Utils/trackball.c", 1, 36)],
    "minizip": [("src/Utils/zip.h", 1, 37), ("src/Utils/unzip.h", 1, 35)],
}
WITHOUT_TEXT = {"b64.c": "src/Network/b64.c"}
WITHOUT_TERMS = {"NVIDIA matrix routines"}

# Licences of things in a package that are only used to build it
NOT_LINKED = {"openssl": "external/"}
# The licence texts of a package that apply to what is linked, if it has others too
ONLY_TEXTS = {"dbus": ["COPYING", "AFL-2.1.txt", "TCL.txt", "LicenseRef-pycrypto-orig.txt"]}
# Where a licence offers a choice, and we have to say which one we take
CHOICES = {"AFL-2.1 OR GPL-2.0-or-later": "AFL-2.1, not the GPL"}


class NoticeError(Exception):
    pass


@dataclass
class Entry:
    title: str = ""
    platforms: set = field(default_factory=set)
    license: str = ""
    sources: str = ""
    body: bytes = b""

    def same_text(self, other):
        return (self.license, self.sources, self.body) == (other.license, other.sources, other.body)

    def to_bytes(self):
        head = (f"{self.title}\n"
                f"Linked on: {', '.join(p for p in PLATFORMS if p in self.platforms)}\n"
                f"Licence, as declared there: {self.license}\n"
                f"Copied from: {self.sources}\n").encode()
        return LINE + b"\n" + head + THIN + b"\n" + self.body + b"\n"


def read_text(path, first=None, last=None):
    lines = [l.rstrip(b"\r") for l in path.read_bytes().split(b"\n")]
    if first:
        lines = lines[first - 1:last]
    if LINE in lines or THIN in lines:
        raise NoticeError(f"{path} has a line that separates entries")
    return b"\n".join(lines)


def join(texts):
    return b"\n\n".join(texts)


def license_line(license):
    text = ", ".join(lll.as_list(license))
    return text + "".join(f". We use it under {ours}" for offer, ours in CHOICES.items() if offer in text)


def package_entry(package):
    if not package.folder:
        raise NoticeError(f"{package.ref} has no folder in the graph: see list_linked_licenses.py for the command")
    folder = package.folder / "licenses"
    skip = NOT_LINKED.get(package.name)
    files = sorted(f.relative_to(folder).as_posix() for f in folder.rglob("*") if f.is_file())
    files = [f for f in files if not (skip and f.startswith(skip))]
    only = ONLY_TEXTS.get(package.name)
    if only and not set(only) <= set(files):
        raise NoticeError(f"{package.ref} lacks one of these texts: {', '.join(only)}")
    files = only or files
    if not files:
        raise NoticeError(f"{package.ref} has no licence text")
    return Entry(title=package.ref.replace("/", " "), license=license_line(package.license),
                 sources=f"Conan package {package.ref}, " + ", ".join("licenses/" + f for f in files),
                 body=join(read_text(folder / f) for f in files))


def qt_entries(package, parts, source):
    version = package.ref.split("/")[1]
    if source.name != f"qt-everywhere-src-{version}":
        raise NoticeError(f"{source} is not the source of Qt {version}")
    texts = ["LGPL-3.0-only.txt", "GPL-3.0-only.txt"]
    spdx, _ = lll.read_spdx(package.folder / "sbom")
    copyright = next(p.copyright for p in spdx.values() if p.name == "qtbase")
    yield Entry(title=f"Qt {version}", license=", ".join(lll.as_list(package.license)),
                sources=f"{source.name}, the copyright in Qt's SPDX file, "
                        + ", ".join("qtbase/LICENSES/" + t for t in texts),
                body=join([copyright.encode()] + [read_text(source / "qtbase/LICENSES" / t) for t in texts]))
    for part in parts:
        m = re.search(r"/src_dir/(\S+/qt_attribution\.json)", part.comment)
        if not m:
            raise NoticeError(f"{part.name}: its attribution file is unknown")
        attribution = source / m[1]
        entries = json.loads(attribution.read_text(encoding="utf-8"), strict=False)
        entries = entries if isinstance(entries, list) else [entries]
        found = [e for e in entries if e["Id"] == part.comment_field("Id")]
        if len(found) != 1:
            raise NoticeError(f"{part.name} is not in {m[1]}")
        e = found[0]
        if e["LicenseId"] != part.license:
            raise NoticeError(f"{part.name}: {e['LicenseId']} in {m[1]}, but {part.license} in the SPDX file")
        files = e.get("LicenseFiles") or ([e["LicenseFile"]] if e.get("LicenseFile") else [])
        if files:
            paths = [(attribution.parent / f).resolve() for f in files]
        else:
            ids = sorted(set().union(*lll.parse_expression(e["LicenseId"])))
            paths = [source / "qtbase/LICENSES" / f"{i}.txt" for i in ids]
        paths = [p.relative_to(source.resolve()) if p.is_relative_to(source.resolve()) else p.relative_to(source)
                 for p in paths]
        copyright = e.get("Copyright", "")
        copyright = "\n".join(copyright) if isinstance(copyright, list) else copyright
        yield Entry(title=f"{e['Name']}, in Qt {version} ({e['Id']})", license=license_line(e["LicenseId"]),
                    sources=f"{source.name}, " + ", ".join([f"{m[1]} (copyright)"] + [p.as_posix() for p in paths]),
                    body=join([copyright.encode()] + [read_text(source / p) for p in paths]))


def entry_without_text(title, files, sources):
    body = "These are linked into the programs, but no licence text was found:\n" + "".join(f"  {f}\n" for f in files)
    return Entry(title=title, license="none was found", sources=sources, body=body.encode())


def runtime_entry(linker, files):
    title = "Apple compiler runtime" if linker == "Apple ld" else "GCC and glibc start-up files"
    return entry_without_text(title, sorted({Path(f).name for f in files}), "nothing; the names are from the link maps")


def vendored_entry(title):
    if title in WITHOUT_TEXT:
        return entry_without_text(title, [WITHOUT_TEXT[title]], f"nothing; the file is {WITHOUT_TEXT[title]} in this repository")
    texts = VENDORED_TEXTS[title]
    names = [f + (f" lines {a}-{b}" if a else "") for f, a, b in texts]
    license = "none; the text has no terms" if title in WITHOUT_TERMS else "see the text"
    return Entry(title=title, license=license, sources="this repository, " + ", ".join(names),
                 body=join(read_text(REPO / f, a, b) for f, a, b in texts))


def microsoft_entry(static, shared):
    """Names what a map of MSVC shows of Microsoft's libraries. <shared> has "library:DLL"."""
    static = sorted({name.lower() for name in static})
    runtime = sorted({dll.lower() for library, _, dll in (name.partition(":") for name in shared)
                      if library.lower() in ("msvcprt", "vcruntime")})
    body = f"""\
Statically linked: small parts of these libraries of the Visual C++ compiler and the Windows SDK are inside the programs:
  {", ".join(static)}

Dynamically linked: the programs load these Visual C++ runtime DLLs, and the Universal C Runtime and other DLLs of
Windows, when they run. They do not contain them:
  {", ".join(runtime)}
"""
    return Entry(title="Microsoft Visual C++ runtime and Windows SDK libraries",
                 license="none is declared in the link map; no text was copied",
                 sources="nothing; the names are from the link maps", body=body.encode())


def collect(graph, source, maps):
    entries = {}
    runtime, static, shared = set(), set(), set()
    for link_map in maps:
        report = lll.analyse(lll.parse_map(Path(link_map).read_bytes()), *lll.read_graph(graph))
        if report.problems:
            raise NoticeError("\n".join(report.problems))
        new = []
        for p in report.packages:
            new += qt_entries(p, report.qt_parts, source) if p.name == "qt" else [package_entry(p)]
        for title in report.vendored:
            if title in WITHOUT_TEXT or title in VENDORED_TEXTS:
                new.append(vendored_entry(title))
            else:
                raise NoticeError(f"no licence text is known for {title}")
        if report.linker.startswith("MSVC"):
            static |= report.toolchain
            shared |= report.shared
        else:
            runtime |= report.toolchain
        entries |= {e.title: e for e in new}
    if static:
        entry = microsoft_entry(static, shared)
        entries[entry.title] = entry
    if runtime:
        entry = runtime_entry(report.linker, runtime)
        entries[entry.title] = entry
    return entries


def read_notices(data):
    entries = {}
    for block in data.replace(b"\r\n", b"\n").split(LINE + b"\n")[1:]:
        head, _, body = block.partition(THIN + b"\n")
        title, *fields = head.decode().rstrip("\n").split("\n")
        values = [f.split(": ", 1)[1] for f in fields]
        entries[title] = Entry(title, set(values[0].split(", ")), values[1], values[2], body[:-1])
    return entries


def merge(old, new, platform):
    merged = {}
    for title, entry in old.items():
        entry.platforms.discard(platform)
        if entry.platforms:
            merged[title] = entry
    for title, entry in new.items():
        if title in merged and not merged[title].same_text(entry):
            raise NoticeError(f"{title}: the text differs from that of {', '.join(merged[title].platforms)}")
        entry = merged.setdefault(title, entry)
        entry.platforms.add(platform)
    return merged


QT_NOTICE = """\
These builds use Qt {0} under the LGPL version 3. Qt's source is at
https://download.qt.io/archive/qt/{1}/{0}/single/
The script .github/scripts/fetch_qt_source.sh in WorldEditor's source, https://github.com/X-Plane/xptools, fetches it together
with the patch and recipe that this Qt is built with. With WorldEditor's source and the lockfile conan/qt.lock in it, the
programs can be built with a modified Qt. The licences of Qt and of the other third-party software are below.
"""


def to_bytes(entries):
    done = set().union(*(e.platforms for e in entries.values()))
    status = ", ".join(f"{p}: {'yes' if p in done else 'NOT YET'}" for p in PLATFORMS)
    qt = [e.title.split()[1] for e in entries.values() if re.fullmatch(r"Qt [\d.]+", e.title)]
    qt_notice = "\n".join(QT_NOTICE.format(v, v.rsplit(".", 1)[0]) for v in qt)
    text = f"""\
Third-party software in WorldEditor, ObjView and XGrinder.

{qt_notice}
Made by scripts/write_license_notices.py from the linkers' map files. Do not edit.
Platforms it covers: {status}

"Linked on" says for which platforms at least one of the three programs contains or requires the entry. Entries "in Qt"
are all those that Qt lists for the parts of it that are linked; not all of that code is used on every platform.
"""
    # Qt first, because its licences are the ones the About box refers to
    ordered = sorted(entries.values(), key=lambda e: (not re.fullmatch(r"Qt [\d.]+", e.title), e.title.lower()))
    return text.encode() + b"\n" + b"".join(e.to_bytes() for e in ordered)


def main(args):
    check = "--check" in args
    args = [a for a in args if a != "--check"]
    if len(args) < 4 or args[0] not in PLATFORMS:
        print(__doc__, file=sys.stderr)
        return 2
    platform, graph, source, *maps = args
    try:
        new = collect(graph, Path(source).resolve(), maps)
        old_data = NOTICES.read_bytes() if NOTICES.is_file() else b""
        data = to_bytes(merge(read_notices(old_data), new, platform))
    except (NoticeError, lll.MapError) as e:
        print(e, file=sys.stderr)
        return 2
    if check:
        if data != old_data.replace(b"\r\n", b"\n"):
            print(f"{NOTICES.name} is not up to date for {platform}", file=sys.stderr)
            return 1
        return 0
    NOTICES.write_bytes(data)
    print(f"{NOTICES.name}: {len(new)} entries for {platform}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

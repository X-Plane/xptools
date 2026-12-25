#!/usr/bin/env python3
"""Lists the third-party code that a linker's map file shows inside a program, with its licences.

Usage: list_linked_licenses.py <link-map> <conan-graph.json>

The build writes <target>.map into its build folder (cmake/Qt.cmake). Make the graph on the machine that linked the
program, because the packages are recognised by their folders (on Windows with conan/profiles/qt-windows, and so on):

  conan install . -pr:a conan/profiles/qt-macos --lockfile conan/qt.lock --build=never \\
      --output-folder=<an empty folder> -c "&:tools.cmake.cmaketoolchain:user_presets=" \\
      -c tools.graph:skip_binaries=False --format=json > graph.json

It reads the maps of Apple's ld, GNU ld and MSVC's link.exe.

Exit status: 1 if something linked is only under the GPL, has an unknown licence, or has the GPL in a list of licences
that nobody has reviewed; 2 if the map has a line that this script does not understand, or names a file that belongs to
nothing it knows, or if a package that we require has nothing in the map and a recipe that doesn't say what type it is.

Limits: a map of MSVC that was cut off between two lines of its last part is not noticed. A map does not show code that
comes from headers. Header-only packages are listed if the program or a linked package requires them. For Qt it lists all
third-party code that Qt's own bill of materials names for a linked library, because most of that is compiled into Qt's
object files under other names; some of it may be unused or for another OS.
"""
import json
import posixpath
import re
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

REPO = Path(__file__).resolve().parents[1]

# Third-party code in this repository, by source path
VENDORED = {
    "SDK/libtess2/": "libtess2",
    "src/DSF/tri_stripper_101/": "Tri Stripper",
    "src/lzma19/": "LZMA SDK",
    "src/Network/b64.c": "b64.c",
    "src/Utils/MatrixUtils.cpp": "NVIDIA matrix routines",
    "src/Utils/md5.c": "RSA MD5",
    "src/Utils/trackball.c": "SGI trackball",
    "src/Utils/unzip.c": "minizip",
    "src/Utils/zip.c": "minizip",
}

SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".m", ".mm"}
LIBRARY_SUFFIXES = {".a", ".lib"}
OBJECT_SUFFIXES = {".o", ".obj"}
QT_LIBRARY = re.compile(r"(^|/)(lib)?Qt\d+[A-Z]\w*(\.a$|:)")
SHARED_LIBRARY = re.compile(r"\.(tbd|dylib|dll|drv|so(\.[0-9.]+)?)$", re.IGNORECASE)

# Compiler and C runtime pieces that every program gets, in the folders of the system or of Xcode
TOOLCHAIN_FILES = re.compile(
    r"/(usr/)?lib(32|64)?/(.+/)?([SgrM]?crt[1in]\.o|crt(begin|end)[ST]?\.o|libgcc(_eh)?\.a|libc_nonshared\.a)"
    r"|/(Applications/[^/]+\.app|Library/Developer)/(.+/)?usr/lib/clang/[^/]+/lib/darwin/libclang_rt\.\w+\.a")
TOOLCHAIN_MSVC = {"msvcrt", "msvcprt", "vcruntime", "ucrt", "libcmt", "libcpmt", "libvcruntime", "libucrt",
                  "oldnames", "uuid", "dxguid", "delayimp", "volatileaccessu"}
# Import libraries of the Windows SDK. A map of MSVC has no paths; that these are the SDK's was checked in the linker's
# log of the files it read. Check a new one the same way.
WINDOWS_IMPORTS = {
    "advapi32", "authz", "bcrypt", "comdlg32", "crypt32", "d3d11", "d3d12", "d3d9", "dwmapi", "dwrite", "dxgi", "gdi32",
    "glu32", "icuuc", "imm32", "iphlpapi", "kernel32", "mscms", "netapi32", "ntdll", "ole32", "oleaut32", "opengl32",
    "rpcrt4", "runtimeobject", "secur32", "setupapi", "shcore", "shell32", "shlwapi", "synchronization",
    "uiautomationcore", "user32", "userenv", "usp10", "uxtheme", "version", "winmm", "ws2_32", "wtsapi32",
}

# Not a judgement, only names that are spelled correctly. Everything of the GPL family is recognised by its prefix.
KNOWN_LICENSES = {
    "AFL-2.1", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "BSD-4-Clause", "BSL-1.0", "CC0-1.0", "FTL", "HPND",
    "HPND-sell-variant", "IJG", "Imlib2", "MIT", "MPL-2.0", "PostgreSQL", "SGI-B-2.0", "TCL", "Unicode-3.0", "Unlicense",
    "X11", "Zlib", "blessing", "bzip2-1.0.6", "curl", "libpng-2.0", "libtiff",
    # Names that only Qt uses. Read the text before adding one
    "LicenseRef-ICC-License", "LicenseRef-Lcs-Telegraphics", "LicenseRef-Qt-Commercial", "LicenseRef-SHA1-Public-Domain",
    "LicenseRef-pycrypto-orig",     # only in libdbus
}
# What the sources of a linked library say, where the recipe has something else that is no SPDX expression
CORRECTED_LICENSES = {
    "dbus/1.15.8": "(AFL-2.1 OR GPL-2.0-or-later) AND TCL AND LicenseRef-pycrypto-orig",
}
# Packages whose recipe lists the GPL among several licences, and what a look at their texts showed
REVIEWED_LISTS = {
    "xz_utils/5.8.5": "only liblzma is linked, and COPYING says that it is under 0BSD",
}
GPL = re.compile(r"GPL-\d")
LGPL = re.compile(r"LGPL-\d")
COMMERCIAL_QT = "LicenseRef-Qt-Commercial"


class MapError(Exception):
    pass


@dataclass
class LinkMap:
    linker: str = ""
    linked: dict = field(default_factory=lambda: defaultdict(int))      # input -> bytes, 0 where the map has none
    opened: set = field(default_factory=set)                            # read, but nothing of it is in the program
    shared: set = field(default_factory=set)


# --- Reading the maps. Inputs are "path" or "path(member)"; MSVC gives "library:object" or "object".

def parse_map(data):
    lines = data.decode("utf-8", "surrogateescape").replace("\r\n", "\n").split("\n")
    if lines[-1]:
        raise MapError("the map is cut off in its last line")
    if lines[0].startswith("# Path: "):
        result = parse_apple(lines)
    elif any(l == "Linker script and memory map" for l in lines):
        result = parse_gnu(lines)
    elif any("Publics by Value" in l and "Lib:Object" in l for l in lines):
        result = parse_msvc(lines)
    else:
        raise MapError("not a link map of Apple's ld, GNU ld or MSVC's link.exe")
    if not result.linked:
        raise MapError("the map lists no linked files")
    return result


def broken(number, line):
    return MapError(f"line {number} is not understood: {line[:200]}")


def parse_apple(lines):
    result = LinkMap("Apple ld")
    files = {}
    live = set()
    sizes = defaultdict(int)
    seen = set()
    section = None
    program_end = 0
    symbols_end = 0
    for number, line in enumerate(lines, 1):
        if not line:
            continue
        if line.startswith("#"):
            title = line[1:].strip()
            if title in ("Object files:", "Sections:", "Symbols:", "Dead Stripped Symbols:"):
                section = title
                seen.add(title)
            elif not title.startswith(("Path:", "Arch:", "Address", "Size")):
                raise broken(number, line)
        elif section == "Object files:":
            m = re.fullmatch(r"\[ *(\d+)\] (.+)", line)
            if not m:
                raise broken(number, line)
            files[int(m[1])] = re.sub(r"\[\d+\](?=\([^()]*\)$)", "", m[2])
        elif section == "Sections:":
            m = re.match(r"0x([0-9A-Fa-f]+)\t0x([0-9A-Fa-f]+)\t", line)
            if not m:
                raise broken(number, line)
            program_end = max(program_end, int(m[1], 16) + int(m[2], 16))
        elif section in ("Symbols:", "Dead Stripped Symbols:"):
            m = re.match(r"(0x[0-9A-Fa-f]+|<<dead>>)\s+0x([0-9A-Fa-f]+)\t\[ *(\d+)\] ", line)
            if not m or int(m[3]) not in files:
                raise broken(number, line)
            if m[1] != "<<dead>>":
                live.add(int(m[3]))
                symbols_end = max(symbols_end, int(m[1], 16) + int(m[2], 16))
                sizes[int(m[3])] += int(m[2], 16)
        else:
            raise broken(number, line)
    for title in ("Object files:", "Sections:", "Symbols:"):
        if title not in seen:
            raise MapError(f"the map has no part '# {title}'")
    if symbols_end < program_end:
        raise MapError("the map is cut off: its symbols end before the program does")
    for index, name in files.items():
        if name == "linker synthesized":
            continue
        if SHARED_LIBRARY.search(name):
            result.shared.add(name)
        elif index in live:
            result.linked[name] += sizes[index]
        else:
            result.opened.add(name)
    return result


# Lines of a GNU ld map that name no linked file. Any other line stops the script, because it could name one.
GNU_OTHER = re.compile(
    r"|(START|END) GROUP|/DISCARD/|OUTPUT\(.*\)"
    r"|[^\s/(:\\]+(\s+0x[0-9a-f]+\s+0x[0-9a-f]+( load address 0x[0-9a-f]+)?)?"       # output section, not a path
    r"|\s+0x[0-9a-f]+\s+0x[0-9a-f]+( load address 0x[0-9a-f]+)?"                   # the rest of one with a long name
    r"| \*.*"                                                                     # pattern of the linker script, fill
    r"| {16}(0x[0-9a-f]+|\[!provide\]) {16,}\S.*"                                 # symbol, assignment
    r"|\s+0x[0-9a-f]+ \(size before relaxing\)")


def parse_gnu(lines):
    result = LinkMap("GNU ld")
    start = lines.index("Linker script and memory map")
    row = re.compile(r"(?P<address>0x[0-9a-f]+)\s+(?P<size>0x[0-9a-f]+) (?P<file>\S.*)")
    pending = False
    for number, line in enumerate(lines[start + 1:], start + 2):
        if pending:
            m = re.fullmatch(r"\s+" + row.pattern, line)
            pending = False
            if not m:
                raise broken(number, line)
        elif line.startswith("LOAD "):
            name = line[5:]
            if SHARED_LIBRARY.search(name):
                result.shared.add(name)
            elif name != "linker stubs":
                result.opened.add(name)
            continue
        elif re.match(r" [^ *]", line):
            if re.fullmatch(r" \S+", line):         # a long section name has the rest on the next line
                pending = True
                continue
            m = re.fullmatch(r" \S+\s+" + row.pattern, line)
            if not m:
                raise broken(number, line)
        elif GNU_OTHER.fullmatch(line):
            continue
        else:
            raise broken(number, line)
        name = m["file"]
        if name == "linker stubs" or SHARED_LIBRARY.search(name):
            continue
        # Sections at address 0, such as .comment and debug information, are not loaded
        if int(m["address"], 16) and int(m["size"], 16):
            result.linked[name] += int(m["size"], 16)
        else:
            result.opened.add(name)
    if not any(l.startswith("OUTPUT(") for l in lines[start:]):
        raise MapError("the map is cut off: it has no OUTPUT line")
    result.opened -= set(result.linked)
    members = archive_members(lines[:start])
    if not members and any(split_member(name)[1] for name in result.linked):
        raise MapError("the map has no list of the archive members that were included")
    lost = members - set(result.linked)
    if lost:
        raise MapError("the map says that these were included, but has no section of them:\n  " + "\n  ".join(sorted(lost)))
    return result


def archive_members(lines):
    """The list at the start of a GNU map: each member, and on the same or the next line the file that needed it."""
    title = "Archive member included to satisfy reference by file (symbol)"
    if title not in lines:
        return set()
    members = set()
    for line in lines[lines.index(title) + 2:]:
        if not line:
            break
        m = re.match(r"(\S.*?\([^()]*\))(\s|$)", line)
        if m:
            members.add(m[1])
    return members


def parse_msvc(lines):
    result = LinkMap("MSVC link")
    header = next(i for i, l in enumerate(lines) if "Publics by Value" in l)
    static = False
    for number, line in enumerate(lines[header + 1:], header + 2):
        if not line.strip() or re.fullmatch(r" entry point at\s+[0-9a-f]{4}:[0-9a-f]{8}", line):
            continue
        if line.strip() == "Static symbols":
            static = True
            continue
        m = re.fullmatch(r" [0-9a-f]{4}:[0-9a-f]{8}\s+\S.*?\s+[0-9a-f]{8,16}\s(?:\s*[a-z]\s)*\s*(\S.*)", line)
        if not m:
            raise broken(number, line)
        name = m[1].rstrip()
        if name.startswith("<") or name == "* linker generated manifest res *":
            continue
        if SHARED_LIBRARY.search(name):
            result.shared.add(name)
        else:
            result.linked[name] += 0
    if not static:
        raise MapError("the map has no part 'Static symbols'")
    return result


# --- Licences

def parse_expression(text):
    """Returns the ways to satisfy an SPDX expression, each as a set of licences."""
    tokens = re.findall(r"[()]|[^\s()]+", text)

    def alternatives():
        ways = combined()
        while tokens and tokens[0] == "OR":
            tokens.pop(0)
            ways = ways + combined()
        return ways

    def combined():
        ways = single()
        while tokens and tokens[0] == "AND":
            tokens.pop(0)
            other = single()
            ways = [a | b for a in ways for b in other]
        return ways

    def single():
        token = tokens.pop(0) if tokens else ""
        if token == "(":
            ways = alternatives()
            if not tokens or tokens.pop(0) != ")":
                raise ValueError(text)
            return ways
        if token in ("", ")", "AND", "OR", "WITH"):
            raise ValueError(text)
        if tokens and tokens[0] == "WITH":
            tokens.pop(0)
            if not tokens:
                raise ValueError(text)
            tokens.pop(0)
        return [{token}]

    ways = alternatives()
    if tokens:
        raise ValueError(text)
    return ways


def known(text):
    try:
        ids = set().union(*parse_expression(text))
    except ValueError:
        return False
    return all(i in KNOWN_LICENSES or GPL.match(i) or LGPL.match(i) for i in ids)


def gpl_only(text):
    """True if every way needs the GPL. The one with a commercial Qt licence does not count: we use Qt under the LGPL."""
    ways = [w for w in parse_expression(text) if COMMERCIAL_QT not in w]
    return all(any(GPL.match(i) for i in w) for w in ways)


def as_list(license):
    if not license:
        return []
    return [license] if isinstance(license, str) else list(license)


def license_problem(license, ref=None):
    entries = as_list(license)
    if not entries or not all(known(e) for e in entries):
        return f"unknown licence {license!r}"
    if all(gpl_only(e) for e in entries):
        return f"only under the GPL: {', '.join(entries)}"
    gpl = [e for e in entries if gpl_only(e)]
    if gpl and ref not in REVIEWED_LISTS:
        return f"{', '.join(gpl)} is in the recipe's list. Read the texts, then add the package to REVIEWED_LISTS"
    return None


# --- Matching the inputs

@dataclass
class Package:
    ref: str = ""
    name: str = ""
    license: object = None
    folder: Path = None
    type: str = "unknown"
    requires: tuple = ()
    files: set = field(default_factory=set)         # linked libraries and objects, relative to the folder
    objects: int = 0


@dataclass
class Report:
    linker: str = ""
    packages: list = field(default_factory=list)
    unused: list = field(default_factory=list)
    qt_parts: list = field(default_factory=list)
    vendored: dict = field(default_factory=dict)
    toolchain: set = field(default_factory=set)
    shared: set = field(default_factory=set)
    opened: set = field(default_factory=set)
    problems: list = field(default_factory=list)
    to_check: list = field(default_factory=list)


def direct_requires(node):
    return tuple(key for key, d in (node.get("dependencies") or {}).items() if d["direct"])


def read_graph(path):
    nodes = json.loads(Path(path).read_text(encoding="utf-8"))["graph"]["nodes"]
    packages = {}
    for key, n in nodes.items():
        if n.get("context") != "host" or not n.get("name"):
            continue
        folder = n.get("package_folder")
        ref = n["ref"].split("#")[0]
        packages[key] = Package(ref=ref, name=n["name"], license=CORRECTED_LICENSES.get(ref, n.get("license")),
                                folder=Path(folder).resolve() if folder else None,
                                type=n.get("package_type") or "unknown",
                                requires=direct_requires(n))
    if not any(p.folder for p in packages.values()):
        raise MapError("the graph has no package folders: make it with 'conan install', not 'conan graph info'")
    root = direct_requires(nodes.get("0", {}))
    return packages, root


def split_member(name):
    m = re.fullmatch(r"(.+)\(([^()]*)\)", name)
    return (m[1], m[2]) if m else (name, None)


def source_files():
    names = defaultdict(set)
    for top in ("src", "SDK", "test/qt"):
        for f in (REPO / top).rglob("*"):
            if f.suffix in SOURCE_SUFFIXES:
                path = f.relative_to(REPO).as_posix()
                names[f.name.lower()].add(path)
                names[f.stem.lower()].add(path)
            elif f.suffix == ".rc":
                names[f.stem.lower() + ".res"].add(f.relative_to(REPO).as_posix())
    return names


def project_source(name, sources):
    """The sources that a project object can come from; the map of MSVC gives only its name."""
    path = PurePosixPath(name.replace("\\", "/"))
    if path.name.endswith(".res.o") and (REPO / "src/WEDResources").is_dir():
        wanted = path.name[:-len(".res.o")]
        return {f.relative_to(REPO).as_posix() for f in (REPO / "src/WEDResources").rglob(wanted)}
    if path.name.startswith("mocs_compilation"):
        return {path.name}
    if path.suffix == ".res":
        return set(sources.get(path.name.lower(), ()))
    if path.suffix not in OBJECT_SUFFIXES:
        return set()
    m = re.search(r"(?:^|/)CMakeFiles/[^/]+\.dir/(.+)\.(?:o|obj)$", path.as_posix())
    if m:
        return {m[1]} if (REPO / m[1]).is_file() else set()
    return set(sources.get(path.stem.lower(), ())) if len(path.parts) == 1 else set()


def is_runtime(name, linker):
    if linker.startswith("MSVC"):
        return name.partition(":")[0].lower() in TOOLCHAIN_MSVC
    return bool(TOOLCHAIN_FILES.fullmatch(posixpath.normpath(split_member(name)[0])))


def analyse(link_map, packages, root):
    report = Report(linker=link_map.linker, shared=link_map.shared, opened=link_map.opened)
    by_name = defaultdict(set)
    if link_map.linker.startswith("MSVC"):
        for key, p in packages.items():
            for f in p.folder.rglob("*") if p.folder else ():
                if f.suffix.lower() in LIBRARY_SUFFIXES:
                    by_name[f.stem.lower() + ":"].add((key, f.relative_to(p.folder).as_posix()))
                elif f.suffix.lower() in OBJECT_SUFFIXES:
                    by_name[f.name.lower()].add((key, f.relative_to(p.folder).as_posix()))
    sources = source_files()
    unmatched = []

    def package_file(name):
        if link_map.linker.startswith("MSVC"):
            library, colon, _ = name.partition(":")
            found = by_name.get((library + colon).lower(), set())
            if len({key for key, _ in found}) > 1:
                refs = ", ".join(sorted(packages[key].ref for key, _ in found))
                raise MapError(f"{name} can be from more than one package: {refs}")
            return min(found) if found else None
        path = Path(split_member(name)[0])
        if path.is_absolute():
            path = path.resolve()
            for key, p in packages.items():
                if p.folder and path.is_relative_to(p.folder):
                    return key, path.relative_to(p.folder).as_posix()
        return None

    for name in link_map.linked:
        found = package_file(name)
        if found:
            packages[found[0]].files.add(found[1])
            packages[found[0]].objects += 1
        elif is_runtime(name, link_map.linker):
            report.toolchain.add(split_member(name)[0] if "/" in name else name.partition(":")[0])
        else:
            origin = project_source(name, sources)
            if not origin:
                unmatched.append(name)
            for path in origin:
                titles = [title for prefix, title in VENDORED.items() if path.startswith(prefix)]
                for title in titles:
                    report.vendored.setdefault(title, set()).add(path)
                if path.startswith("SDK/") and not titles:
                    unmatched.append(f"{name}: {path} has no entry in VENDORED")
    if link_map.linker.startswith("MSVC"):
        for name in link_map.shared:
            library = name.partition(":")[0].lower()
            if library + ":" in by_name or library not in TOOLCHAIN_MSVC | WINDOWS_IMPORTS:
                unmatched.append(name)
    if unmatched:
        raise MapError("these linked files belong to no package, to no source file of this repository and not to the "
                       "compiler or system (a DLL of a package is not expected either):\n  "
                       + "\n  ".join(sorted(unmatched)))

    linked = {key for key, p in packages.items() if p.objects}
    untyped = sorted(p.ref for key, p in packages.items() if key in root and key not in linked and p.type == "unknown")
    if untyped:
        raise MapError("nothing of these packages is in the map, and their recipes don't say what type they are. Find out whether "
                       "they are header-only, because then their licence counts:\n  " + "\n  ".join(untyped))
    header_only = set()
    waiting = list(root) + [r for key in linked for r in packages[key].requires]
    while waiting:
        key = waiting.pop()
        if key in packages and packages[key].type == "header-library" and key not in header_only:
            header_only.add(key)
            waiting += packages[key].requires
    for key, p in packages.items():
        if key in linked | header_only:
            report.packages.append(p)
            problem = license_problem(p.license, p.ref)
            if problem:
                report.problems.append(f"{p.ref}: {problem}")
            elif len(as_list(p.license)) > 1:
                report.to_check.append(f"{p.ref}: the recipe lists several licences without saying how they combine: "
                                       + ", ".join(p.license)
                                       + (f" ({REVIEWED_LISTS[p.ref]})" if p.ref in REVIEWED_LISTS else ""))
        else:
            report.unused.append(p)
        if key in linked and p.name == "qt":
            list_qt_parts(p, report)
    if not report.qt_parts and any(QT_LIBRARY.search(split_member(name)[0]) for name in link_map.linked):
        raise MapError("Qt is linked, but no third-party parts of Qt were found: is its package still called qt?")
    return report


# --- Third-party code inside Qt, from the SPDX files that Qt's build system writes

@dataclass
class SpdxPackage:
    name: str = ""
    license: str = ""
    copyright: str = ""
    comment: str = ""
    depends_on: list = field(default_factory=list)
    files: set = field(default_factory=set)

    def comment_field(self, title):
        m = re.search(rf"^ *{title}: (.+)$", self.comment, re.MULTILINE)
        return m[1].strip() if m else ""


def read_spdx(folder):
    """Returns the packages of all SPDX files by id, and the package id of each file."""
    packages = {}
    file_names = {}
    relations = []
    for path in sorted(folder.glob("*.spdx")):
        text = path.read_text(encoding="utf-8")
        for block in re.split(r"\n\n(?=PackageName: |FileName: |LicenseID: )", text):
            tags = {}
            for m in re.finditer(r"^(\w+): (<text>.*?</text>|[^\n]*)$", block, re.MULTILINE | re.DOTALL):
                value = m[2].removeprefix("<text>").removesuffix("</text>")
                if m[1] == "Relationship":
                    relations.append(value.split())
                else:
                    tags.setdefault(m[1], value)
            if block.startswith("PackageName: "):
                packages[tags["SPDXID"]] = SpdxPackage(tags["PackageName"], tags.get("PackageLicenseConcluded", ""),
                                                       tags.get("PackageCopyrightText", ""),
                                                       tags.get("PackageComment", ""))
            elif block.startswith("FileName: "):
                file_names[tags["SPDXID"]] = tags["FileName"].removeprefix("./")
    owner = {}
    for subject, relation, target, *_ in relations:
        if relation == "DEPENDS_ON" and subject in packages:
            packages[subject].depends_on.append(target)
        elif relation == "CONTAINS" and subject in packages and target in file_names:
            packages[subject].files.add(file_names[target])
            owner[file_names[target]] = subject
    return packages, owner


def list_qt_parts(qt, report):
    spdx, owner = read_spdx(qt.folder / "sbom")
    if not spdx:
        raise MapError(f"no SPDX file in {qt.folder / 'sbom'}: Qt has to be configured with -sbom")
    by_name = {p.name: key for key, p in spdx.items()}
    modules = {}
    for f in sorted(qt.files):
        # Resources are linked as lib/objects-<Type>/<Target>_resources_<n>/...
        m = re.match(r"(?:.*/)?objects-\w+/(\w+?)_(?:resources_\d+|init)/", f)
        key = by_name.get(m[1]) if m else owner.get(f)
        if key is None:
            raise MapError(f"Qt's bill of materials does not list {f}")
        modules[key] = spdx[key]
    for key, module in modules.items():
        problem = license_problem(module.license)
        if problem:
            report.problems.append(f"Qt's {module.name}: {problem}")
        waiting = list(module.depends_on)
        done = set()
        while waiting:
            part = waiting.pop(0)
            if part in done or part not in spdx or spdx[part].files:       # other libraries count if they are linked
                continue
            done.add(part)
            waiting += spdx[part].depends_on
            if "_Attribution_" not in spdx[part].name:
                continue
            if spdx[part] not in report.qt_parts:
                report.qt_parts.append(spdx[part])
                problem = license_problem(spdx[part].license)
                if problem:
                    report.problems.append(f"{spdx[part].name}: {problem}")


# --- Output

def print_report(report):
    print(f"Linked packages (map of {report.linker}):")
    for p in sorted(report.packages, key=lambda p: p.ref):
        note = f"{p.objects} objects from " + ", ".join(sorted({PurePosixPath(f).name for f in p.files})) \
            if p.objects else "header-only, so not visible in the map"
        print(f"  {p.ref:26} {' | '.join(as_list(p.license)) or '?'}  ({note})")
    print("\nThird-party code that Qt's linked libraries can contain:")
    for part in report.qt_parts:
        print(f"  {part.name:52} {part.license}")
    print("\nThird-party code in this repository that is linked (read its licence in the source):")
    for title, paths in sorted(report.vendored.items()):
        print(f"  {title:32} {', '.join(sorted(paths))}")
    print("\nCompiler runtime, linked in:")
    for name in sorted(report.toolchain):
        print(f"  {name}")
    print("\nShared libraries, not part of the program:")
    for name in sorted(report.shared):
        print(f"  {PurePosixPath(name).name}")
    print("\nIn the graph, but nothing of it in the map:")
    for p in sorted(report.unused, key=lambda p: p.ref):
        print(f"  {p.ref}")
    print("\nRead by the linker, but nothing of it is in the program:")
    for name in sorted({PurePosixPath(n).name for n in report.opened}):
        print(f"  {name}")
    if report.to_check:
        print("\nNeeds a person to look at:")
        for line in report.to_check:
            print(f"  {line}")


def main(args):
    if len(args) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        report = analyse(parse_map(Path(args[0]).read_bytes()), *read_graph(args[1]))
    except MapError as e:
        print(f"{args[0]}: {e}", file=sys.stderr)
        return 2
    print_report(report)
    for problem in report.problems:
        print(problem, file=sys.stderr)
    return 1 if report.problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

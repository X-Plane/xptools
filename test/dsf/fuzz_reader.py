"""Builds read_dsf.cpp with sanitizers and has it read damaged DSFs. Nothing but DSFLib is in it, so it builds in seconds, in a folder of its own.

  fuzz_reader.py [--src SRC] [--build DIR] [--count N] [--plain] [file.dsf ...]

Without files it makes one with each command that a DSF can have, one with little in it, and the first one as a 7z archive.
A .7z, or a DSF that is one, is read by way of a file. So is each other file once more, for a tenth of the changes.
--plain builds without sanitizers, for "read_dsf hash". --src: another src folder, to compare. Ends with 1 if a file was read wrong.
MSVC has the address sanitizer only (run it from any shell, it finds Visual Studio). Clang and GCC have both."""
import argparse, lzma, os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WINDOWS = sys.platform == "win32"

def atom(name, content):
    return name[::-1] + struct.pack("<I", len(content) + 8) + content

def strings(*all):
    return b"".join(s.encode() + b"\0" for s in all)

def pool(points, planes, kind="H", mode=0):
    """mode: 0 raw, 1 differences, 2 runs, 3 runs of differences, for each plane"""
    wrap = 0xFFFF if kind == "H" else 0xFFFFFFFF
    out = struct.pack("<iB", len(points), planes)
    for p in range(planes):
        values, last = [], 0
        for point in points:
            values.append((point[p] - last) & wrap if mode & 1 else point[p])
            last = point[p]
        out += bytes([mode])
        if mode < 2:
            out += struct.pack("<%d%s" % (len(values), kind), *values)
            continue
        at = 0
        while at < len(values):
            n = 1
            while at + n < len(values) and n < 127 and values[at + n] == values[at]: n += 1
            out += bytes([0x80 | n if n > 1 else 1]) + struct.pack("<" + kind, values[at])
            at += n
    return out

def scales(*pairs):
    return b"".join(struct.pack("<ff", *p) for p in pairs)

def dsf(commands, pools, pools32=(), rasters=(), props=("sim/west", "-71", "sim/east", "-70", "sim/north", "42", "sim/south", "41", "sim/overlay", "1")):
    """pools: (content of the pool, content of its scales)"""
    import hashlib
    geo = b"".join(atom(b"POOL", p) for p, s in pools) + b"".join(atom(b"SCAL", s) for p, s in pools)
    geo += b"".join(atom(b"PO32", p) for p, s in pools32) + b"".join(atom(b"SC32", s) for p, s in pools32)
    out = b"XPLNEDSF" + struct.pack("<i", 1) + atom(b"HEAD", atom(b"PROP", strings(*props)))
    out += atom(b"DEFN", atom(b"TERT", strings("terrain_Water", "a.ter")) + atom(b"OBJT", strings("a.obj", "b.obj")) + atom(b"POLY", strings("a.pol", "a.fac", "a.for")) +
                atom(b"NETW", strings("a.net")) + atom(b"DEMN", strings(*["elevation"] * len(rasters))))
    out += atom(b"GEOD", geo) + atom(b"CMDS", commands)
    if rasters:
        out += atom(b"DEMS", b"".join(atom(b"DEMI", h) + atom(b"DEMD", d) for h, d in rasters))
    return out + hashlib.md5(out).digest()

def all_commands():
    ll = [(1 / 32, -71), (1 / 32, 41)]
    full = lambda n, planes: [tuple((i * 977 + p * 4001) & 0xFFFF for p in range(planes)) for i in range(n)]
    pools = [(pool(full(20, 3), 3, mode=0), scales(*ll, (360, 0))),
             (pool(full(20, 4), 4, mode=1), scales(*ll, (360, 0), (1000, -100))),
             (pool(full(20, 2), 2, mode=2), scales(*ll)),
             (pool(full(40, 7), 7, mode=3), scales(*ll, (1000, 0), (2, -1), (2, -1), (1, 0), (1, 0))),
             (pool([(5, 6, 7, 8, 9, 10, 11)] * 300, 7, mode=2), scales(*ll, (1000, 0), (2, -1), (2, -1), (1, 0), (0, 0)))]
    ends = [(i * 100000000, i * 90000000, 0x80000000, 0 if i in (2, 5) else i + 1) for i in range(10)]
    pools32 = [(pool(ends, 4, "I", 1), scales((1, -71), (1, 41), (65535, -32768), (0, 0))),
               (pool([e + (e[0], e[1], e[2]) for e in ends], 7, "I", 3), scales((1, -71), (1, 41), (65535, -32768), (0, 0), (1, -71), (1, 41), (65535, -32768)))]
    b, h, i = (lambda v: struct.pack("<B", v)), (lambda *v: struct.pack("<%dH" % len(v), *v)), (lambda v: struct.pack("<I", v))
    c = b(1) + h(0) + b(3) + b(0) + b(7) + h(3) + b(8) + h(4, 9)                                                    # objects
    c += b(1) + h(1) + b(4) + h(1) + b(7) + h(0) + b(32) + b(6) + struct.pack("<Hi", 2, 1) + b(8) + h(1, 20)          # on the ground
    c += b(33) + h(6) + struct.pack("<Hi", 1, 0) + b(34) + i(5) + b"hello" + b(34) + i(6) + struct.pack("<Hi", 1, -1)  # filters
    c += b(1) + h(2) + b(5) + i(0) + b(12) + h(7) + b(3) + h(1, 2, 3) + b(13) + h(7, 5, 20)                          # polygons
    c += b(14) + h(7) + b(2) + b(3) + h(0, 1, 2) + b(4) + h(3, 4, 5, 6) + b(15) + h(7) + b(2) + h(3, 9, 20)
    c += b(1) + h(0) + b(6) + b(3) + b(2) + i(1) + b(9) + b(4) + h(0, 1, 2, 3) + b(10) + h(0, 9) + b(11) + b(3) + i(3) + i(4) + i(5)     # roads
    c += b(1) + h(1) + b(2) + i(0) + b(10) + h(0, 10)
    c += b(1) + h(3) + b(3) + b(1) + b(18) + b(1) + struct.pack("<ff", 0, -1) + b(23) + b(3) + h(0, 1, 2) + b(25) + h(0, 30)                  # terrain
    c += b(26) + b(4) + h(0, 1, 2, 39) + b(28) + h(3, 9) + b(29) + b(3) + h(0, 1, 2) + b(31) + h(3, 9)
    c += b(17) + b(2) + b(24) + b(3) + h(3, 0, 4, 299, 3, 39) + b(27) + b(3) + h(3, 0, 4, 1, 3, 2) + b(30) + b(3) + h(3, 0, 4, 1, 3, 2) + b(16) + b(1) + h(4) + b(25) + h(290, 300)
    raster = [(struct.pack("<BBHIIff", 1, 2, 5, 9, 7, 1, 0), bytes(9 * 7 * 2)), (struct.pack("<BBHIIff", 1, 4, 4, 3, 5, 1, 0), bytes(60))]
    return dsf(c, pools, pools32, raster)

def archive(data):
    """A 7z archive with this one file, packed with LZMA"""
    from zlib import crc32
    number = lambda n: b"\xff" + struct.pack("<Q", n)
    filters = [{"id": lzma.FILTER_LZMA1, "dict_size": 1 << 16, "lc": 3, "lp": 0, "pb": 2}]
    packed = lzma.compress(data, lzma.FORMAT_RAW, filters=filters)
    header = b"\1\4" + b"\6" + number(0) + b"\1\x09" + number(len(packed)) + b"\0"                             # where the packed bytes are
    header += b"\7\x0b\1\0" + b"\1\x23\3\1\1\5" + b"\x5d" + struct.pack("<I", 1 << 16) + b"\x0c" + number(len(data)) + b"\0"      # LZMA
    header += b"\x08\x0a\1" + struct.pack("<I", crc32(data)) + b"\0\0" + b"\5\1\x11\5\0a\0\0\0" + b"\0\0"                      # one file, "a"
    start = struct.pack("<QQI", len(packed), len(header), crc32(header))
    return b"7z\xbc\xaf\x27\x1c\0\4" + struct.pack("<I", crc32(start)) + start + packed + header

def build(src, folder, plain):
    os.makedirs(folder, exist_ok=True)
    exe = os.path.join(folder, "read_dsf.exe" if WINDOWS else "read_dsf")
    packer = [os.path.join(src, "lzma19", "C", f + ".c") for f in "7zArcIn 7zAlloc 7zBuf 7zCrc 7zCrcOpt 7zDec 7zFile 7zStream Bcj2 Bra Bra86 BraIA64 CpuArch Delta LzmaDec Lzma2Dec".split()]
    files = [os.path.join(HERE, "read_dsf.cpp"), os.path.join(src, "DSF", "DSFLib.cpp"), os.path.join(src, "Utils", "XChunkyFileUtils.cpp"), os.path.join(src, "Utils", "AssertUtils.cpp"),
             os.path.join(src, "Utils", "md5.c")] + packer
    include = [os.path.join(src, d) for d in ("DSF", "Utils", os.path.join("lzma19", "C"))]
    header = os.path.join(src, "Obj", "XDefs.h")
    if WINDOWS:
        vswhere = os.path.join(os.environ["ProgramFiles(x86)"], "Microsoft Visual Studio", "Installer", "vswhere.exe")
        vs = subprocess.run([vswhere, "-latest", "-prerelease", "-property", "installationPath"], capture_output=True, text=True, check=True).stdout.strip()
        options = ["/nologo", "/Zi", "/O2", "/EHsc", "/MD", "/std:c++17", "/DIBM=1", "/DAPL=0", "/DLIN=0", "/DDEV=0", "/DBIG=0", "/DLIL=1", "/DNOMINMAX", "/D_CRT_SECURE_NO_WARNINGS", "/w",
                   "/FI" + header] + ([] if plain else ["/fsanitize=address"]) + ["/I" + d for d in include]
        with open(os.path.join(folder, "build.rsp"), "w") as f:
            f.write("\n".join('"%s"' % o for o in options + files) + '\n"/Fe%s"\n/link /INCREMENTAL:NO\n' % exe)
        with open(os.path.join(folder, "build.bat"), "w") as f:
            f.write('@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n@cl @build.rsp\n' % vs)
        done = subprocess.run(["cmd", "/c", os.path.join(folder, "build.bat")], cwd=folder, capture_output=True, text=True, errors="replace")
        if done.returncode: sys.exit(done.stdout + done.stderr)
        if not plain:                       # its runtime is beside the compiler
            where = subprocess.run('"%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul && where cl' % vs, shell=True, capture_output=True, text=True).stdout.splitlines()[0]
            os.environ["PATH"] = os.path.dirname(where) + os.pathsep + os.environ["PATH"]
        return exe
    mac = sys.platform == "darwin"
    options = ["-g", "-O1", "-w", "-DIBM=0", "-DAPL=%d" % mac, "-DLIN=%d" % (not mac), "-DDEV=0", "-DBIG=0", "-DLIL=1", "-include", header]
    options += ["-I" + d for d in include]
    # The 7z code is not ours, and reads numbers at odd addresses
    sanitize = lambda f: [] if plain else ["-fsanitize=address"] if f in packer else ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
    objects = []
    for f in files:
        objects.append(os.path.join(folder, os.path.basename(f) + ".o"))
        cpp = f.endswith(".cpp")
        subprocess.run([os.environ.get("CXX" if cpp else "CC", "c++" if cpp else "cc")] + (["-std=c++17"] if cpp else []) + options + sanitize(f) + ["-c", f, "-o", objects[-1]], check=True)
    subprocess.run([os.environ.get("CXX", "c++")] + options[:1] + ([] if plain else ["-fsanitize=address,undefined"]) + objects + ["-o", exe], check=True)
    return exe

def fuzz(exe, path, count, scratch=None):
    """How many changed files were read wrong. The program ends at the first, so it starts again behind it."""
    at, wrong = 0, []
    mode, more = ("fuzzfile", [scratch]) if scratch else ("fuzz", [])
    while at < count:
        try:
            done = subprocess.run([exe, mode, path, str(at), str(count)] + more, capture_output=True, text=True, errors="replace", timeout=300 + (count - at) // 10)
            text, bad, ended = done.stderr, done.returncode != 0, hex(done.returncode & 0xFFFFFFFF)
        except subprocess.TimeoutExpired as e:
            text, bad, ended = (e.stderr or b"").decode(errors="replace"), True, "a timeout"
        lines = text.splitlines()
        if not bad:
            print("   ", ", ".join(l for l in lines if l.startswith("result")) if not at else "")
            break
        last = max([int(l) for l in lines if l.isdigit()] + [at])
        why = next((l for l in lines if "ERROR: AddressSanitizer" in l or "runtime error" in l or l.startswith("ASSERT")), "ended with " + ended)
        frame = next((l.strip() for l in lines if l.lstrip().startswith("#") and ("DSFLib.cpp" in l or "XChunky" in l)), "")
        wrong.append((last, why, frame))
        at = last + 1
    return wrong

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("files", nargs="*")
    p.add_argument("--src", default=os.path.join(HERE, "..", "..", "src"))
    p.add_argument("--build", default=os.path.join(tempfile.gettempdir(), "read_dsf"))
    p.add_argument("--count", type=int, default=2000)
    p.add_argument("--plain", action="store_true")
    a = p.parse_args()
    exe = build(os.path.abspath(a.src), os.path.abspath(a.build), a.plain)
    print("built", exe)
    if a.plain: return 0
    files = a.files
    if not files:
        for name, data in ("all_commands.dsf", all_commands()), ("little.dsf", dsf(b"", [])), ("packed.dsf", archive(all_commands())):
            files.append(os.path.join(a.build, name))
            with open(files[-1], "wb") as f: f.write(data)
    with open(os.path.join(a.build, "list.txt"), "w", encoding="utf-8") as f: f.write("\n".join(files))
    bad = 0
    good = subprocess.run([exe, "hash", os.path.join(a.build, "list.txt")], capture_output=True, text=True, errors="replace")
    print("as they are:", good.stderr[:3000])
    if good.returncode or any(not l.startswith("0 ") for l in good.stderr.splitlines() if l.strip()): bad += 1
    for f in files:
        with open(f, "rb") as file: packed = file.read(2) == b"7z"
        for by_file in ([True] if packed else [False, True]):
            count = a.count // 10 if by_file and not packed else a.count
            wrong = fuzz(exe, f, count, os.path.join(a.build, "changed.dsf") if by_file else None)
            bad += len(wrong)
            print("%d of %d changed files read wrong: %s%s" % (len(wrong), count, f, " (by way of a file)" if by_file else ""))
            for w in wrong[:12]: print("   ", *w)
    return 1 if bad else 0

if __name__ == "__main__":
    sys.exit(main())

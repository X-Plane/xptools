#!/usr/bin/env python3
"""Compare two results of test_parity.py.  Exits 0 if they are equal, else prints every difference and exits 1.

usage: compare_parity.py REF NEW
       compare_parity.py --self-test DIR      check, on altered copies of DIR, that differences are found

Everything must match exactly, except coordinates that a mouse step set: those may differ by up to 1.5 pixels, because
the size of the map depends on the toolkit.  test_parity.py records which ones they are.  IDs are already replaced by
labels, or are here.  The <prefs> of earth.wed.xml hold window and splitter positions: differences there are printed
separately and don't count, except in doc/*, which belongs to the document.  The versions of WED and DSFTool in the files
count too.  A result in which test_parity.py found a problem never passes.
"""
import copy, difflib, json, os, re, shutil, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

RESULTS = ("steps.json", "earth.wed.xml", "apt.dat", "dsf.txt", "validation.json")
PIXELS = 1.5
MAX_SCALE_RATIO = 1.3       # between the degrees per pixel of both results; windows of 1903x677 and 1400x900 differ by 1.29
APT_ROUNDING = 1.1e-8       # apt.dat has 8 decimals
DSF_ROUNDING = 1.0e-6       # DSF coordinates are 16-bit fractions of a 1/32 degree, read back as 32-bit floats

HEIGHTS = re.compile(r"^HEIGHTS \S+ \S+  # max encodeable \S+$")        # see Comparison.dsf

def read(folder, name):
    with open(os.path.join(folder, name), encoding="utf-8") as f:
        return f.read()

def axis(key):
    return "latitude" if "latitude" in key else "longitude"

class Result:
    def __init__(self, folder):
        self.folder = folder
        missing = [n for n in RESULTS if not os.path.isfile(os.path.join(folder, n))]
        if missing:
            sys.exit("%s is not a complete result of test_parity.py: no %s" % (folder, ", ".join(missing)))
        d = json.loads(read(folder, "steps.json"))
        self.header = {k: v for k, v in d.items() if k != "steps"}
        self.problems = self.header.pop("problems", [])
        self.steps = d["steps"]
        self.states = []                # label -> object, after each step
        self.pixel = {"latitude": 0, "longitude": 0}
        state = {}
        for s in self.steps:
            state = {l: o for l, o in state.items() if l not in s["removed"]}
            state.update(s["changed"])
            self.states.append(state)
            for a, v in s.get("degrees_per_pixel", {}).items():
                self.pixel[a] = max(self.pixel[a], v)

    def state(self, step):
        return self.states[[s["name"] for s in self.steps].index(step)]

class Comparison:
    def __init__(self, ref, new):
        self.ref, self.new = Result(ref), Result(new)
        self.tolerance = {a: PIXELS * max(self.ref.pixel[a], self.new.pixel[a]) for a in self.ref.pixel}
        self.count = 0

    def report(self, where, what, a, b):
        self.count += 1
        print("%s: %s: %s -> %s" % (where, what, show(a), show(b)))

    def close(self, key, a, b):
        return isinstance(a, float) and isinstance(b, float) and abs(a - b) <= self.tolerance[axis(key)]

    # ---- steps.json

    def objects(self, ref, new):
        """Differences between two document states, as {(label, what): (ref, new)}."""
        out = {}
        for label in list(ref) + [l for l in new if l not in ref]:
            a, b = ref.get(label), new.get(label)
            if a is None or b is None:
                out[label, "object"] = (a and a["class"], b and b["class"])
                continue
            who = "%s %s" % (a["class"], json.dumps(a["props"].get("hierarchy.name"), ensure_ascii=False))
            for k in ("class", "children", "sources", "extra"):
                if a.get(k) != b.get(k):
                    out[label, "%s, %s" % (who, k)] = (a.get(k), b.get(k))
            for k in list(a["props"]) + [k for k in b["props"] if k not in a["props"]]:
                va, vb = a["props"].get(k), b["props"].get(k)
                by_mouse = k in a.get("mouse", ()) and k in b.get("mouse", ())
                if va != vb and not (by_mouse and self.close(k, va, vb)):
                    out[label, "%s, %s" % (who, k)] = (va, vb)
        return out

    def steps(self):
        names = [[s["name"] for s in r.steps] for r in (self.ref, self.new)]
        if names[0] != names[1]:
            self.report("steps.json", "the steps", *names)
        before = {}
        for i, (a, b) in enumerate(zip(self.ref.steps, self.new.steps)):
            where = 'step %d "%s"' % (i + 1, a["name"])
            for k in ("mouse", "selection", "undo", "alerts"):
                if a.get(k) != b.get(k):
                    self.report(where, k, a.get(k), b.get(k))
            found = self.objects(self.ref.states[i], self.new.states[i])
            for (label, what), v in found.items():
                if before.get((label, what)) != v:          # a difference that stays is reported once
                    self.report(where, "%s (%s)" % (label, what), *v)
            before = found

    def scale(self):
        """The tolerance is in pixels, so a new layout that shows more degrees per pixel would loosen it."""
        print("tolerance for coordinates set by mouse: %g pixels, %s" %
              (PIXELS, ", ".join("%.2e degrees %s" % (v, a) for a, v in self.tolerance.items())))
        for a, b in zip(self.ref.steps, self.new.steps):
            pa, pb = a.get("degrees_per_pixel", {}), b.get("degrees_per_pixel", {})
            if set(pa) != set(pb) or any(max(pa[k], pb[k]) > MAX_SCALE_RATIO * min(pa[k], pb[k]) for k in pa):
                self.report('"%s"' % a["name"], "degrees per pixel differ by more than a factor %g" % MAX_SCALE_RATIO, pa, pb)
                break

    # ---- earth.wed.xml

    def xml(self):
        docs = [XmlDocument(r) for r in (self.ref, self.new)]
        a, b = (d.values for d in docs)
        for k in list(a) + [k for k in b if k not in a]:
            va, vb = a.get(k), b.get(k)
            if va == vb:
                continue
            label, _, attribute = k
            by_mouse = all(attribute in d.mouse.get(label, ()) for d in docs)
            if va is None or vb is None or not (by_mouse and self.close(attribute, number(va), number(vb))):
                self.report("earth.wed.xml", " ".join(str(x) for x in k), va, vb)
        a, b = (d.prefs for d in docs)
        changed = [k for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)]
        for k in changed:
            if k.startswith("doc/"):
                self.report("earth.wed.xml <prefs>", k, a.get(k), b.get(k))
        prefs = ["  %s: %s -> %s" % (k, show(a.get(k)), show(b.get(k))) for k in changed if not k.startswith("doc/")]
        if prefs:
            print("earth.wed.xml <prefs>, for information only:\n" + "\n".join(prefs))

    # ---- apt.dat and dsf.txt

    def dsf(self):
        # The values on DSFTool's HEIGHTS line are random when draped objects are present: DSFLib reads past the end of
        # their pools' planes to guess them.  Remove this when that is fixed: "DSFTool: `PointPoolInfo_f` reads out of
        # bounds" in docs/bug-punch-list.md.  The .dsf itself is not affected.
        def without_heights(lines):
            return [HEIGHTS.sub("HEIGHTS (values ignored)", l) for l in lines]
        a, b = ([l for l in read(r.folder, "dsf.txt").splitlines() if HEIGHTS.match(l)] for r in (self.ref, self.new))
        print("dsf.txt, for information only: %s -> %s" % (show(a), show(b)))
        self.text("dsf.txt", DSF_ROUNDING, without_heights)

    def text(self, name, rounding, prepare=lambda lines: lines):
        a, b = (prepare(read(r.folder, name).splitlines()) for r in (self.ref, self.new))
        mouse, fixed = positions(self.ref.state("reopen"))
        if len(a) != len(b):
            self.count += 1
            print("%s: %d lines -> %d lines" % (name, len(a), len(b)))
            print("\n".join(d for d in list(difflib.unified_diff(a, b, "REF", "NEW", n=0, lineterm=""))[2:]))
            return
        for n, (la, lb) in enumerate(zip(a, b)):
            if la != lb and not self.same_line(la, lb, mouse, fixed, rounding):
                self.report("%s line %d" % (name, n + 1), "text", la, lb)

    def same_line(self, a, b, mouse, fixed, rounding):
        """Equal, but for coordinate pairs that REF has at the position of an object placed by mouse."""
        a, b = (re.split(r"([\s/,;]+)", l) for l in (a, b))
        if len(a) != len(b):
            return False
        allowed = {}
        for i in range(0, len(a) - 2, 2):
            pair = number(a[i]), number(a[i + 2])
            if None in pair:
                continue
            for lat, lon in ((0, 1), (1, 0)):
                def at(p):
                    return abs(p[0] - pair[lat]) <= rounding and abs(p[1] - pair[lon]) <= rounding
                hits = [p for p in mouse if at(p)]
                if hits and not any(at(p) for p in fixed):
                    if any(p[2] for p in hits):
                        allowed[i + 2 * lat] = "latitude"
                    if any(p[3] for p in hits):
                        allowed[i + 2 * lon] = "longitude"
        for i, (ta, tb) in enumerate(zip(a, b)):
            if ta == tb:
                continue
            if i % 2:           # a separator: a coordinate that may differ can have another width, and so other spaces
                if ta.strip() == tb.strip() and (i - 1 in allowed or i + 1 in allowed):
                    continue
                return False
            va, vb = number(ta), number(tb)
            if i not in allowed or vb is None or abs(va - vb) > self.tolerance[allowed[i]] + 2 * rounding:
                return False
        return True

    def run(self):
        for name, r in (("REF", self.ref), ("NEW", self.new)):
            for p in r.problems:
                self.count += 1
                print("%s had a problem: %s" % (name, p))
        self.scale()
        self.steps()
        self.xml()
        self.text("apt.dat", APT_ROUNDING)
        self.dsf()
        a, b = (flat(json.loads(read(r.folder, "validation.json"))) for r in (self.ref, self.new))
        for k in list(a) + [k for k in b if k not in a]:
            if a.get(k) != b.get(k):
                self.report("validation.json", k, a.get(k), b.get(k))
        for k, v in self.ref.header.items():
            if v != self.new.header.get(k):
                print("%s, for information only: %s -> %s" % (k, v, self.new.header.get(k)))
        print("%d difference(s)" % self.count)
        return self.count

class XmlDocument:
    """earth.wed.xml with the labels of steps.json instead of IDs: values[label, nth element, element.attribute]."""
    def __init__(self, result):
        text = read(result.folder, "earth.wed.xml")
        root = ET.fromstring(text)
        objects = {o.get("id"): o for o in root.find("objects")}
        world = next(i for i, o in objects.items() if o.get("class") == "WED_Group" and o.get("parent_id") == "1")
        order = []
        def walk(i):
            order.append(i)
            for c in objects[i].findall("children/child"):
                walk(c.get("id"))
        walk(world)
        # steps.json has the same tree, so walking both in the same order gives each ID its label.
        state = result.state("save")
        labels = []
        def walk_labels(l):
            labels.append(l)
            for c in state[l]["children"]:
                walk_labels(c)
        walk_labels("n1")
        if len(order) != len(labels):
            sys.exit("%s: earth.wed.xml and steps.json have different objects" % result.folder)
        self.label = dict(zip(order, labels))
        others = {}
        for i, o in objects.items():                        # the root, the selection and the key objects
            if i not in self.label:
                n = others[o.get("class")] = others.get(o.get("class"), 0) + 1
                self.label[i] = o.get("class") + (" %d" % n if n > 1 else "")
        self.mouse = {l: o.get("mouse", ()) for l, o in state.items()}
        self.values = {("file", "", "before <objects>"): text[:text.index("<objects")]}
        self.add("file", root, "document", ("objects", "prefs"))
        for i, o in objects.items():
            self.add(self.label[i], o, "object")
        self.prefs = {p.get("name"): p.get("value") for p in root.iter("pref")}

    def add(self, label, element, path, attributes_only=()):
        """attributes_only: tags of children whose own children are compared elsewhere."""
        counts = {}
        if (element.text or "").strip():
            self.values[label, path, element.tag] = element.text
        for k, v in element.attrib.items():
            if k in ("id", "parent_id"):
                v = self.label.get(v, "none")
            self.values[label, path, "%s.%s" % (element.tag, k)] = v
        for e in element:
            if e.tag == "viewers":          # WED keeps these sorted by ID, not by label
                self.values[label, path, "viewers"] = ", ".join(sorted(self.label.get(v.get("id"), "none") for v in e))
                continue
            n = counts[e.tag] = counts.get(e.tag, 0) + 1
            self.add(label, ET.Element(e.tag, e.attrib) if e.tag in attributes_only else e, "%s/%s%d" % (path, e.tag, n))

def positions(state):
    """All points and their bezier handles, as exports write them: those a mouse step set, and the others.
    Each is (latitude, longitude, latitude is from the mouse, longitude is)."""
    mouse, fixed = [], []
    for o in state.values():
        p, tags = o["props"], o.get("mouse", ())
        if "point.latitude" not in p:
            continue
        lat, lon = p["point.latitude"], p["point.longitude"]
        for h in (None, "lo", "hi"):
            keys = [["point.%s" % a] + (["point.ctrl_%s_%s" % (a, h)] if h else []) for a in ("latitude", "longitude")]
            by_mouse = [any(k in tags for k in ks) for ks in keys]
            dlat, dlon = (p.get(ks[1], 0) if h else 0 for ks in keys)
            for sign in ((1, -1) if h else (1,)):           # apt.dat has handles mirrored
                (mouse if any(by_mouse) else fixed).append((lat + sign * dlat, lon + sign * dlon, *by_mouse))
    return mouse, fixed

def number(s):
    try:
        return float(s)
    except ValueError:
        return None

def flat(v, path=""):
    if isinstance(v, (dict, list)):
        out = {}
        for k, x in v.items() if isinstance(v, dict) else enumerate(v):
            out.update(flat(x, "%s/%s" % (path, k)))
        return out
    return {path: v}

def show(v):
    return "nothing" if v is None else v if isinstance(v, str) else json.dumps(v, ensure_ascii=False)

# ---- self-test

def self_test(folder):
    r = Result(folder)
    names = [s["name"] for s in r.steps]
    mouse_step = names.index("tool Vertex, drag the node")
    mouse_node = next(l for l, o in r.steps[mouse_step]["changed"].items() if "point.latitude" in o.get("mouse", ()))
    fixed_step = names.index("edit a property: number")
    state = r.states[fixed_step]
    fixed_node = next(l for l, o in state.items() if "point.latitude" in o["props"] and "point.latitude" not in o.get("mouse", ()))
    pixel = r.pixel["latitude"]

    def change_steps(step, label, delta):
        """Shift a latitude from this step on; one set by mouse only where it has that value, so not when undone."""
        by_mouse = "point.latitude" in r.states[step][label].get("mouse", ())
        def change(d):
            steps = json.loads(read(d, "steps.json"))
            steps["steps"][step]["changed"].setdefault(label, copy.deepcopy(r.states[step][label]))
            for s in steps["steps"][step:]:
                if label in s["changed"] and by_mouse == ("point.latitude" in s["changed"][label].get("mouse", ())):
                    s["changed"][label]["props"]["point.latitude"] += delta
            with open(os.path.join(d, "steps.json"), "w", encoding="utf-8") as f:
                json.dump(steps, f)
        return change

    def change_text(name, label, digits, delta):
        """Shift every occurrence of the final latitude of an object in an exported file."""
        def change(d):
            lat, text = r.states[-1][label]["props"]["point.latitude"], read(d, name)
            changed = re.sub(r"\d+\.\d+", lambda m: "%.*f" % (digits, float(m[0]) + delta) if abs(float(m[0]) - lat) < 1e-6 else m[0], text)
            assert changed != text, name
            with open(os.path.join(d, name), "w", encoding="utf-8") as f:
                f.write(changed)
        return change

    where = [' "%s"' % names[fixed_step], ' "%s"' % names[mouse_step]]
    cases = [
        ("no change", lambda d: None, 0, ""),
        ("untouched latitude, 1e-7 degrees", change_steps(fixed_step, fixed_node, 1e-7), 1, where[0]),
        ("mouse-set latitude, 3 pixels", change_steps(mouse_step, mouse_node, 3 * pixel), 1, where[1]),
        ("mouse-set latitude, 1 pixel", change_steps(mouse_step, mouse_node, pixel), 0, ""),
    ]
    for name, digits, fixed_delta in (("earth.wed.xml", 9, 1e-7), ("apt.dat", 8, 1e-7)):
        cases += [
            (name + ", untouched latitude, 1e-7 degrees", change_text(name, fixed_node, digits, fixed_delta), 1, name),
            (name + ", mouse-set latitude, 3 pixels", change_text(name, mouse_node, digits, 3 * pixel), 1, name),
            (name + ", mouse-set latitude, 1 pixel", change_text(name, mouse_node, digits, pixel), 0, ""),
        ]
    obj = next(l for l, o in r.states[-1].items() if o["class"] == "WED_ObjPlacement" and o.get("mouse"))
    cases += [
        ("dsf.txt, mouse-set latitude, 3 pixels", change_text("dsf.txt", obj, 9, 3 * pixel), 1, "dsf.txt"),
        ("dsf.txt, mouse-set latitude, 1 pixel", change_text("dsf.txt", obj, 9, pixel), 0, ""),
    ]
    hangar = next(o for o in r.states[-1].values() if o["class"] == "WED_FacadePlacement" and not
                  any(r.states[-1][n].get("mouse") for ring in o["children"] for n in r.states[-1][ring]["children"]))
    corner = r.states[-1][hangar["children"][0]]["children"][0]
    cases.append(("dsf.txt, untouched latitude, 5e-7 degrees", change_text("dsf.txt", corner, 9, 5e-7), 1, "dsf.txt"))

    def replace(name, old, new):
        def change(d):
            text = read(d, name)
            assert re.search(old, text), (name, old)
            with open(os.path.join(d, name), "w", encoding="utf-8") as f:
                f.write(re.sub(old, new, text, count=1))
        return change

    def edit_steps(edit):
        def change(d):
            steps = json.loads(read(d, "steps.json"))
            edit(steps)
            with open(os.path.join(d, "steps.json"), "w", encoding="utf-8") as f:
                json.dump(steps, f)
        return change

    def scale(factor):
        def edit(d):
            for s in d["steps"]:
                for a in s.get("degrees_per_pixel", {}):
                    s["degrees_per_pixel"][a] *= factor
        return edit_steps(edit)

    heights = r"(?m)^HEIGHTS .*\n"
    cases += [
        ("dsf.txt, other HEIGHTS values", replace("dsf.txt", heights, "HEIGHTS 1.00000 32767.0  # max encodeable 98302.00000\n"), 0, "32767.0"),
        ("dsf.txt, no HEIGHTS line", replace("dsf.txt", heights, ""), 1, "-HEIGHTS"),
        ("dsf.txt, a comment instead of the HEIGHTS line", replace("dsf.txt", heights, "# HEIGHTS\n"), 1, "dsf.txt line"),
        ("dsf.txt, other DIVISIONS", replace("dsf.txt", "DIVISIONS 32", "DIVISIONS 16"), 1, "DIVISIONS 16"),
    ]
    alert = {"kind": "alert", "text": "self-test", "answer": "ok", "preset": False}
    lat = r.states[-1][mouse_node]["props"]["point.latitude"]
    lat = next(t for t in re.findall(r"\d+\.\d+", read(folder, "apt.dat")) if abs(float(t) - lat) < 1e-6)     # may be rounded the other way
    cases += [
        ("apt.dat, other spaces in an untouched line", replace("apt.dat", r"(?m)^100 (\S+) 2 0", "100  \\1\t2 0"), 1, "apt.dat"),
        ("apt.dat, other spaces next to a mouse-set latitude", replace("apt.dat", " " + re.escape(lat), "   " + lat), 0, ""),
        ("a dialog", edit_steps(lambda d: d["steps"][mouse_step]["alerts"].append(alert)), 1, where[1]),
        ("a problem while recording", edit_steps(lambda d: d["problems"].append("self-test")), 1, "NEW had a problem"),
        ("earth.wed.xml, text before <objects>", replace("earth.wed.xml", "written by WED", "written by"), 1, "before <objects>"),
        ("earth.wed.xml, an attribute of <doc>", replace("earth.wed.xml", "<doc>", '<doc a="1">'), 1, "doc.a"),
        ("earth.wed.xml, another child of <doc>", replace("earth.wed.xml", "</objects>", '</objects><other a="1"/>'), 1, "other.a"),
        ("earth.wed.xml, a doc/ pref", replace("earth.wed.xml", '(doc/xml_compatibility" value=)"', '\\1"9'), 1, "doc/xml_compatibility"),
        ("earth.wed.xml, a window pref", replace("earth.wed.xml", '(window/width" value=)"', '\\1"9'), 0, "window/width"),
        ("degrees per pixel 1.25 times as large", scale(1.25), 0, ""),
        ("degrees per pixel 1.4 times as large", scale(1.4), 1, "degrees per pixel differ"),
        ("validation.json, a deleted file", replace("validation.json", r'"deleted": \[', '"deleted": ["a.txt" '), 1, "deleted"),
        ("no apt.dat", lambda d: os.remove(os.path.join(d, "apt.dat")), 1, "not a complete result"),
    ]
    failures = 0
    for name, ok in recorder_tests():
        failures += not ok
        print("%s %s" % ("PASS" if ok else "FAIL", name))
    for name, change, code, expect in cases:
        with tempfile.TemporaryDirectory() as t:
            d = os.path.join(t, "new")
            shutil.copytree(folder, d, ignore=shutil.ignore_patterns("shots"))
            change(d)
            p = subprocess.run([sys.executable, os.path.abspath(__file__), folder, d], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               env=dict(os.environ, PYTHONIOENCODING="utf-8"))
            text = p.stdout.decode("utf-8")
        ok = p.returncode == code and expect in text
        failures += not ok
        print("%s %s: exit %d\n    %s" % ("PASS" if ok else "FAIL", name, p.returncode, "\n    ".join([l for l in text.splitlines() if not l.startswith(("tolerance", "dsf.txt, for information"))][:3])))
    print("%d failure(s)" % failures)
    return failures

def recorder_tests():
    """Checks of test_parity.py and wed_mcp.py that need no WED.  Yields (name, passed)."""
    import contextlib, http.server, io, threading
    import test_parity, wed_mcp
    home = os.path.expanduser("~")
    node = lambda i, *children: {"id": i, "class": "WED_Group", "props": {"hierarchy.name": "g%d" % i}, "children": list(children)}
    answers = {"get_state": {"documents": [{"undo": []}]}, "get_alerts": {"alerts": [
        {"seq": 7, "kind": "alert", "text": "Can't write %s and %s" % (os.path.join("SCRATCH", "a", "b"), home), "answer": "ok"}]}}
    test_parity.call = lambda tool, **args: answers[tool]
    r = test_parity.Recorder(".", "SCRATCH")
    with contextlib.redirect_stdout(io.StringIO()):
        answers["dump_document"] = {"root": node(1, node(2), node(3)), "selection": []}
        first = r.step("first")
        second = r.step("second")
        r.step("reopen", reopened=True)
        good = not r.problems
        answers["dump_document"] = {"root": node(1, node(3)), "selection": []}
        r.step("reopen", reopened=True)
    yield "dialogs are recorded once, without paths", second["alerts"] == [] and first["alerts"] == [
        {"kind": "alert", "text": "Can't write <scratch>/a/b and <home>", "answer": "ok"}]
    yield "an object lost on reopen is a problem", good and len(r.problems) == 1 and "g2" in r.problems[0]

    class OtherWED(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            self.rfile.read(int(self.headers["Content-Length"]))
            text = json.dumps({"xsystem_folder": os.path.abspath(os.sep)})
            body = json.dumps({"result": {"content": [{"type": "text", "text": text}]}}).encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        def log_message(self, *args):
            pass
    server = http.server.HTTPServer(("127.0.0.1", 0), OtherWED)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    for name, url, expect in (
            ("launch() refuses the answer of another WED", "http://127.0.0.1:%d/mcp" % server.server_port, "another WED"),
            ("launch() wants a port in WED_MCP_URL", "http://127.0.0.1/mcp", "needs a port")):
        wed_mcp.URL = url
        with tempfile.TemporaryDirectory() as t:
            tempfile.tempdir, before = t, tempfile.tempdir
            try:
                wed_mcp.launch(sys.executable)      # not WED, but it never gets to matter
                message = ""
            except SystemExit as e:
                message = str(e)
            finally:
                tempfile.tempdir = before
        yield name, expect in message
    server.shutdown()

if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")        # a Windows console may not know every character
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    if sys.argv[1] == "--self-test":
        sys.exit(1 if self_test(sys.argv[2]) else 0)
    sys.exit(1 if Comparison(sys.argv[1], sys.argv[2]).run() else 0)

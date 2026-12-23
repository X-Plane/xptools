#!/usr/bin/env python3
"""Compare two results of test_parity.py.  Exits 0 if they are equal, else prints every difference and exits 1.

usage: compare_parity.py REF NEW
       compare_parity.py --self-test DIR      check, on altered copies of DIR, that differences are found

Everything must match exactly, except coordinates that a mouse step set: those may differ by up to 1.5 pixels, because
the size of the map depends on the toolkit.  test_parity.py records which ones they are.  IDs are already replaced by
labels, or are here.  The <prefs> of earth.wed.xml hold window and splitter positions: differences there are printed
separately and don't count.
"""
import copy, difflib, json, os, re, shutil, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

PIXELS = 1.5
APT_ROUNDING = 1.1e-8       # apt.dat has 8 decimals
DSF_ROUNDING = 1.0e-6       # DSF coordinates are 16-bit fractions of a 1/32 degree, read back as 32-bit floats

def read(folder, name):
    with open(os.path.join(folder, name), encoding="utf-8") as f:
        return f.read()

def axis(key):
    return "latitude" if "latitude" in key else "longitude"

class Result:
    def __init__(self, folder):
        self.folder = folder
        d = json.loads(read(folder, "steps.json"))
        self.header = {k: v for k, v in d.items() if k != "steps"}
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
            for k in ("mouse", "selection", "undo"):
                if a[k] != b[k]:
                    self.report(where, k, a[k], b[k])
            found = self.objects(self.ref.states[i], self.new.states[i])
            for (label, what), v in found.items():
                if before.get((label, what)) != v:          # a difference that stays is reported once
                    self.report(where, "%s (%s)" % (label, what), *v)
            before = found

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
        prefs = ["  %s: %s -> %s" % (k, show(a.get(k)), show(b.get(k))) for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)]
        if prefs:
            print("earth.wed.xml <prefs>, for information only:\n" + "\n".join(prefs))

    # ---- apt.dat and dsf.txt

    def text(self, name, rounding):
        a, b = (read(r.folder, name).splitlines() for r in (self.ref, self.new))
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
            if ta == tb or (i % 2 and ta.strip() == tb.strip()):        # odd: separators; spaces depend on the number
                continue
            va, vb = number(ta), number(tb)
            if i not in allowed or vb is None or abs(va - vb) > self.tolerance[allowed[i]] + 2 * rounding:
                return False
        return True

    def run(self):
        self.steps()
        self.xml()
        self.text("apt.dat", APT_ROUNDING)
        self.text("dsf.txt", DSF_ROUNDING)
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
        root = ET.fromstring(read(result.folder, "earth.wed.xml"))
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
        for i, o in objects.items():
            self.label.setdefault(i, o.get("class"))        # the root, the selection and the key objects
        self.mouse = {l: o.get("mouse", ()) for l, o in state.items()}
        self.values = {}
        for i, o in objects.items():
            self.add(self.label[i], o, "object")
        self.prefs = {p.get("name"): p.get("value") for p in root.iter("pref")}

    def add(self, label, element, path):
        counts = {}
        for k, v in element.attrib.items():
            if k in ("id", "parent_id"):
                v = self.label.get(v, "none")
            self.values[label, path, "%s.%s" % (element.tag, k)] = v
        for e in element:
            if e.tag == "viewers":          # WED keeps these sorted by ID, not by label
                self.values[label, path, "viewers"] = ", ".join(sorted(self.label.get(v.get("id"), "none") for v in e))
                continue
            n = counts[e.tag] = counts.get(e.tag, 0) + 1
            self.add(label, e, "%s/%s%d" % (path, e.tag, n))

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
    failures = 0
    for name, change, code, expect in cases:
        with tempfile.TemporaryDirectory() as t:
            d = os.path.join(t, "new")
            shutil.copytree(folder, d, ignore=shutil.ignore_patterns("shots"))
            change(d)
            p = subprocess.run([sys.executable, os.path.abspath(__file__), folder, d], stdout=subprocess.PIPE,
                               env=dict(os.environ, PYTHONIOENCODING="utf-8"))
            text = p.stdout.decode("utf-8")
        ok = p.returncode == code and expect in text
        failures += not ok
        print("%s %s: exit %d\n    %s" % ("PASS" if ok else "FAIL", name, p.returncode, "\n    ".join(text.splitlines()[:3])))
    print("%d failure(s)" % failures)
    return failures

if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")        # a Windows console may not know every character
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    if sys.argv[1] == "--self-test":
        sys.exit(1 if self_test(sys.argv[2]) else 0)
    sys.exit(1 if Comparison(sys.argv[1], sys.argv[2]).run() else 0)

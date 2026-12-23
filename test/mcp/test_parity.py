#!/usr/bin/env python3
"""Record what WED does with a small scenery package, so that two builds can be compared (see compare_parity.py).

usage: test_parity.py <path to the WED executable> --out DIR [--package DIR] [--dsftool PATH]
   e.g. test_parity.py build_Release/Release/WED.app/Contents/MacOS/WED --out result

Uses every map tool, edits one property of each kind, undoes and redoes everything, saves, reopens, validates and
exports.  Works on a copy of the package, in a throwaway X-Plane folder.  Uses a free port, or the one in WED_MCP_URL.
DSFTool is looked for next to WED (on a Mac: next to WED.app).

Writes to DIR:
  steps.json        the document after each step.  A step lists only the objects that differ from the step before,
                    and the dialogs WED raised since then ("alerts").  "problems" are what this script found wrong.
                    Objects have labels (n1, n2...) in order of appearance instead of IDs.  "mouse" in an object names
                    the coordinates whose value came from a mouse position.
  earth.wed.xml, apt.dat, dsf.txt, validation.json
  shots/*.png       to look at; never compared
"""
import argparse, collections, glob, json, os, re, shutil, socket, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wed_mcp
from wed_mcp import ToolError, call, launch, quit

HERE = os.path.dirname(os.path.abspath(__file__))
VIEW = [-71.719, 42.287, -71.681, 42.318]       # west, south, east, north; the whole fixture and all the cells below
RESULTS = ("steps.json", "earth.wed.xml", "apt.dat", "dsf.txt", "validation.json")
CLICK_GAP = 1.0                                 # seconds between clicks that must not count as a double-click

# Tool -> (cells used, tool settings, points).  A point is (u, v) in the tool's own cell, or a ((u, v), (u, v)) drag.
# Points that aren't dragged matter: a drag would also set the heading of point objects, from pixels.
TRIANGLE = [(0, 0), (1, 0), (1, 1)]
TOOLS = [
    ("Shapes",            1, {"Property Text": "parity"}, TRIANGLE),
    ("Roads",             1, {"Resource": "art/parity.net"}, TRIANGLE),
    ("Autogen",           1, {"Resource": "art/parity.ags"}, TRIANGLE),
    ("Truck Parking",     1, {}, [(.5, .5)]),
    ("Truck Destination", 1, {"Truck Types": ["Fuel Truck (Props)"]}, [(.5, .5)]),
    ("Exclusion Zones",   1, {"Exclusions": ["Objects"]}, [((0, 0), (1, 1))]),
    ("Exclusion Polys",   1, {"Exclusion": ["Facades"]}, TRIANGLE),
    ("Lines",             1, {"Resource": "art/parity.lin"}, TRIANGLE),
    ("Polygons",          1, {"Resource": "art/parity.pol"}, [(0, 0), ((1, 0), (1, .8)), (0, 1)]),
    ("Forests",           1, {"Resource": "art/parity.for"}, TRIANGLE),
    ("Strings",           1, {"Resource": "art/parity.str"}, TRIANGLE),
    ("Objects",           1, {"Object": "art/parity.obj"}, [(.5, .5)]),
    ("Facades",           1, {"Resource": "art/parity.fac"}, TRIANGLE),
    ("Boundary",          0, {}, [(42.2915, -71.7165), (42.2915, -71.6835), (42.3135, -71.6835), (42.3135, -71.7165)]),
    ("Taxi Routes",       1, {"Name": "P", "Allowed Vehicles": "Ground Trucks"}, TRIANGLE),
    ("Tower Viewpoint",   1, {}, [(.5, .5)]),
    ("Ramp Start",        1, {"Ramp Start Type": "Gate"}, [(.5, .5)]),
    ("Airport Beacon",    1, {}, [(.5, .5)]),
    ("Windsock",          1, {}, [(.5, .5)]),
    ("Light Fixture",     1, {}, [(.5, .5)]),
    ("Sign",              1, {}, [(.5, .5)]),
    ("Taxilines",         1, {}, TRIANGLE),
    ("Helipad",           1, {}, [(.5, .5)]),
    ("Taxiway",           1, {}, [(0, 0), (1, 0), (.5, 1)]),
    ("Hole",              -1, {}, [(.4, .2), (.6, .2), (.5, .4)]),      # inside the new taxiway, which is still selected
    ("Runway",            1, {}, [(0, 1), (1, .2)]),
    ("Sealane",           1, {}, [(.2, 0), (.6, 1)]),
]
AUTO_FINISH = ("Runway", "Sealane")             # done at the second point; other shapes need Return
OTHER_TOOLS = ("Vertex", "Marquee")

# One property of each kind: (kind, class, name, property, value)
EDITS = [
    ("integer",     "WED_RoadEdge",         "N",            "road_edge.end_layer", 1),
    ("number",      "WED_PolygonPlacement", "Apron",        "polygon_placement.heading", 30.5),
    ("coordinate",  "WED_TaxiRouteNode",    "A1",           "point.latitude", 42.2957),
    ("meters",      "WED_Runway",           "09/27",        "line.width", 50.5),
    ("frequency",   "WED_ATCFrequency",     "Parity Tower", "atc_frequency.freq", 119.705),
    ("bool",        "WED_Runway",           "09/27",        "runway.center_lites", False),
    ("text",        "WED_FacadePlacement",  "Hangar",       "hierarchy.name", "Hangar \u00dc"),
    ("taxi sign",   "WED_AirportSign",      None,           "hierarchy.name", "{@Y}B"),
    ("choice",      "WED_Runway",           "09/27",        "runway.surface", "Concrete"),
    ("choices",     "WED_ExclusionZone",    None,           "excluzions.exclusion", ["Facades", "Objects"]),
    ("choices, stored as bits", "WED_RampPosition", None,   "ramp_start.traffic", ["Heavy Jets", "Jets"]),
]

COORDINATE = re.compile("latitude|longitude")

def cell_point(cell, uv):
    return {"lat": 42.3005 + .0032 * (cell // 7) + .0018 * uv[1], "lon": -71.714 + .004 * (cell % 7) + .0026 * uv[0]}

def latlon(p):
    return {"lat": p[0], "lon": p[1]}

class Recorder:
    def __init__(self, out, scratch):
        self.out = out
        self.scratch = scratch
        self.steps = []
        self.labels = {}            # object ID -> label
        self.state = {}             # label -> object, as of the last step
        self.from_mouse = {}        # (label, property) -> values that a mouse step gave it
        self.problems = []
        self.last_click = 0
        self.label_count = 0
        self.next_alert = 0         # number of the first dialog not recorded yet

    def without_paths(self, text):
        """The results get committed to a public repository, and must not depend on the scratch folder."""
        for path, name in ((self.scratch, "<scratch>"), (os.path.expanduser("~"), "<home>")):
            for p in (os.path.realpath(path), path):            # on a Mac the first contains the second
                for p in (p, p.replace("\\", "/")):
                    if p in text:
                        text = text.replace(p, name).replace("\\", "/")
        return text

    def problem(self, text):
        text = self.without_paths(text)
        print("PROBLEM: " + text)
        self.problems.append(text)

    # ---- the document

    def walk(self, node, order):
        order.append(node)
        for c in node.get("children", []):
            self.walk(c, order)
        return order

    def dump(self, reopened=False):
        d = call("dump_document", file_precision=True)
        nodes = self.walk(d["root"], [])
        if reopened:                # IDs may be new; the order isn't
            count = lambda objects: collections.Counter((o["class"], o["props"].get("hierarchy.name")) for o in objects)
            before, after = count(self.state.values()), count(nodes)
            if before != after:
                self.problem("reopening lost %s and added %s" % (list((before - after).elements()), list((after - before).elements())))
            self.labels = dict(zip((n["id"] for n in nodes), self.order))
        for n in nodes:
            if n["id"] not in self.labels:
                self.label_count += 1
                self.labels[n["id"]] = "n%d" % self.label_count
        self.order = [self.labels[n["id"]] for n in nodes]
        state = {}
        for n in nodes:
            o = {k: n[k] for k in ("class", "props", "extra") if k in n}
            o["children"] = [self.labels[c["id"]] for c in n.get("children", [])]
            if "sources" in n:
                o["sources"] = [self.labels[s] for s in n["sources"]]
            state[self.labels[n["id"]]] = o
        return state, [self.labels[s] for s in d["selection"]]

    def alerts(self, new):
        """The dialogs in new that aren't recorded yet, without numbers and paths."""
        new = [a for a in new if a["seq"] >= self.next_alert]
        if new:
            self.next_alert = new[-1]["seq"] + 1
        return [{k: self.without_paths(v) if isinstance(v, str) else v for k, v in a.items() if k != "seq"} for a in new]

    def step(self, name, mouse=False, reopened=False):
        """Record the document as it is now.  mouse: the change since the last step came from mouse positions."""
        state, selection = self.dump(reopened)
        for label, o in state.items():
            before = self.state.get(label, {"props": {}})["props"]
            for k, v in o["props"].items():
                # Exactly 0 is "no handle", not a position.
                if mouse and COORDINATE.search(k) and v != 0 and v != before.get(k):
                    self.from_mouse.setdefault((label, k), set()).add(v)
            tags = [k for k, v in o["props"].items() if v in self.from_mouse.get((label, k), ())]
            if tags:
                o["mouse"] = sorted(tags)
        s = {"name": name, "mouse": mouse, "selection": selection,
             "undo": call("get_state")["documents"][0]["undo"][:1],
             "alerts": self.alerts(call("get_alerts", since=self.next_alert)["alerts"]),
             "removed": sorted(l for l in self.state if l not in state),
             "changed": {l: o for l, o in state.items() if o != self.state.get(l)}}
        if mouse:
            v = call("get_viewport")
            (w, s_, e, n), (x1, y1, x2, y2) = v["bounds"], v["map_rect"]
            s["degrees_per_pixel"] = {"latitude": (n - s_) / (y2 - y1), "longitude": (e - w) / (x2 - x1)}
        self.state = state
        self.steps.append(s)
        print("%3d  %s" % (len(self.steps), name))
        return s

    def find(self, cls, name=None):
        for i, label in self.labels.items():
            o = self.state.get(label)
            if o and o["class"] == cls and name in (None, o["props"].get("hierarchy.name")):
                return i
        raise LookupError("no %s named %s" % (cls, name))

    # ---- input

    def tool(self, name, props):
        call("set_tool", name=name, props=props)
        self.last_click = 0

    def mouse(self, *points):
        time.sleep(max(0, self.last_click + CLICK_GAP - time.monotonic()))
        # Few steps, so that the first is well over the 3 pixels under which a create tool still moves the point itself.
        call("mouse", action="drag" if len(points) > 1 else "click", points=list(points), steps=2)
        self.last_click = time.monotonic()

    def shot(self, name):
        for last_try in (False, True):          # a busy machine can take longer than the tool waits
            try:
                return call("capture_screenshot", path=os.path.join(self.out, "shots", name + ".png"), max_width=0)
            except ToolError as e:
                if last_try or e.args[0]["error"] != "capture_timeout":
                    return self.problem("screenshot %s: %s" % (name, e.args[0]["message"]))

    # ---- results

    def write_text(self, name, text):
        with open(os.path.join(self.out, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text.replace("\r\n", "\n"))

    def copy_text(self, name, path):
        with open(path, encoding="utf-8", newline="") as f:
            self.write_text(name, f.read())

    def write_steps(self, header):
        """One object per line, so the file is compact and still diffs well."""
        def line(v):
            return json.dumps(v, sort_keys=True, ensure_ascii=False, separators=(",", ":"))
        steps = []
        for s in self.steps:
            head = {k: v for k, v in s.items() if k != "changed"}
            objects = ",\n".join("  %s:%s" % (line(l), line(o)) for l, o in s["changed"].items())
            steps.append(line(head)[:-1] + ',"changed":{\n' + objects + "}}")
        self.write_text("steps.json", line(header)[:-1] + ',"steps":[\n' + ",\n".join(steps) + "\n]}\n")

    def labelled(self, r):
        """A validate or export result without IDs and paths."""
        messages = []
        for m in r["messages"]:
            m = dict(m, objects=[self.labels.get(i, "?") for i in m.pop("object_ids")])
            m.pop("airport_id", None)
            messages.append(m)
        return {k: messages if k == "messages" else r[k]
                for k in ("result", "export_target", "error_count", "warning_count", "messages")}

def use_tools(r):
    names = [t["name"] for t in call("list_tools")["tools"]]
    known = [t[0] for t in TOOLS] + list(OTHER_TOOLS)
    if sorted(names) != sorted(known):
        r.problem("map tools not covered here: %s; not in this WED: %s" %
                  (sorted(set(names) - set(known)), sorted(set(known) - set(names))))
    cell = 0
    for name, cells, props, points in TOOLS:
        if name not in names:
            continue
        use = cell if cells >= 0 else cell - 1
        cell += max(cells, 0)
        at = latlon if cells == 0 else lambda p: cell_point(use, p)
        r.tool(name, props)
        for p in points:
            r.mouse(*([at(q) for q in p] if isinstance(p[0], tuple) else [at(p)]))
        if len(points) > 1 and name not in AUTO_FINISH:
            call("key", key="return")
        s = r.step("tool " + name, mouse=True)
        if not s["changed"]:
            r.problem("the %s tool made nothing" % name)

    call("set_selection", ids=[r.find("WED_TaxiRouteNode", "A3")])
    r.step("select a taxi route node")
    r.tool("Vertex", {})
    r.mouse(latlon((42.2975, -71.704)), latlon((42.2982, -71.7055)))
    r.step("tool Vertex, drag the node", mouse=True)

    call("set_selection", ids=[r.find("WED_ObjPlacement", "Beacon tower")])
    r.step("select an object")
    r.tool("Marquee", {})
    r.mouse(latlon((42.2972, -71.69)), latlon((42.2982, -71.6885)))
    r.step("tool Marquee, drag the object", mouse=True)
    call("set_selection", ids=[])
    r.mouse(latlon((42.2951, -71.6991)), latlon((42.2974, -71.6959)))
    if not r.step("tool Marquee, box around the apron", mouse=True)["selection"]:
        r.problem("the Marquee box selected nothing")

def undo_and_redo(r):
    start, end = r.states[0], r.state
    for command, stack, expect in (("gui_Undo", "undo", start), ("gui_Redo", "redo", end)):
        n = 0
        while call("get_state")["documents"][0][stack]:
            call("execute_command", name=command)
            n += 1
        r.step("%s everything (%d times)" % (stack, n))
        if [l for l in expect if without_tags(r.state.get(l)) != without_tags(expect[l])] or len(r.state) != len(expect):
            r.problem("%s everything did not restore the document" % stack)

def without_tags(o):
    return o and {k: v for k, v in o.items() if k != "mouse"}

def find_dsftool(wed):
    folder = os.path.dirname(wed)
    if ".app" in folder:
        folder = os.path.dirname(folder[:folder.rindex(".app")])
    return os.path.join(folder, "DSFTool" + (".exe" if os.name == "nt" else ""))

def export(r, package, dsftool):
    results = {"validate": r.labelled(call("validate"))}
    if results["validate"]["error_count"]:
        r.write_text("validation.json", json.dumps(results, indent=1, sort_keys=True, ensure_ascii=False) + "\n")
        sys.exit("The document has validation errors, so WED won't export it: see validation.json")
    apt = os.path.join(os.path.dirname(package), "parity_apt.dat")
    results["export_apt"] = r.labelled(call("export_apt", path=apt))
    r.copy_text("apt.dat", apt)

    p = call("export_pack")
    results["export_pack"] = r.labelled(p)
    # Of the written files, only the exported ones: WED decides "written" by time, to the second, so a save just before can be listed too.
    written, deleted = (sorted(f.replace("\\", "/") for f in p[k]) for k in ("written", "deleted"))
    results["export_pack"]["written"] = [f for f in written if f.startswith("Earth nav data/")]
    results["export_pack"]["deleted"] = deleted
    r.write_text("validation.json", json.dumps(results, indent=1, sort_keys=True, ensure_ascii=False) + "\n")

    nav = os.path.join(package, "Earth nav data")
    with open(apt, "rb") as a, open(os.path.join(nav, "apt.dat"), "rb") as b:
        if a.read() != b.read():
            r.problem("export_pack and export_apt wrote different apt.dat files")
    text = ""
    for dsf in sorted(glob.glob(os.path.join(nav, "*", "*.dsf"))):
        out = dsf + ".txt"
        subprocess.run([dsftool, "--dsf2text", dsf, out], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        with open(out, encoding="utf-8") as f:
            text += "# FILE %s\n%s" % (os.path.basename(dsf), f.read().replace(dsf, os.path.basename(dsf)))
    if not text:
        r.problem("export_pack wrote no DSF")
    r.write_text("dsf.txt", text)

def check_private(r, scratch):
    """Last check before the results get committed to a public repository."""
    for name in RESULTS:
        with open(os.path.join(r.out, name), encoding="utf-8") as f:
            text = f.read().replace("\\\\", "/").replace("\\", "/")
        for path in (scratch, os.path.realpath(scratch), os.path.expanduser("~")):
            if path.replace("\\", "/") in text:
                r.problem("%s contains a path of this machine" % name)

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("wed")
    ap.add_argument("--out", required=True)
    ap.add_argument("--package", default=os.path.join(HERE, "parity_package"))
    ap.add_argument("--dsftool")
    a = ap.parse_args()
    wed = os.path.abspath(a.wed)
    dsftool = os.path.abspath(a.dsftool) if a.dsftool else find_dsftool(wed)
    for f in (wed, dsftool):
        if not os.path.isfile(f):
            sys.exit("no such file: " + f)
    out = os.path.abspath(a.out)
    os.makedirs(os.path.join(out, "shots"), exist_ok=True)
    for old in RESULTS:
        if os.path.exists(os.path.join(out, old)):
            os.remove(os.path.join(out, old))

    if "WED_MCP_URL" not in os.environ:
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            wed_mcp.URL = "http://127.0.0.1:%d/mcp" % s.getsockname()[1]
    started = time.monotonic()
    proc, scratch = launch(wed)
    r = Recorder(out, scratch)
    try:
        name = "parity_package"
        package = os.path.join(scratch, "xp", "Custom Scenery", name)
        shutil.copytree(a.package, package)
        call("open_package", name=name)
        v = call("set_viewport", bounds=VIEW, margin=0)
        header = {"window_size": v["window_size"], "map_rect": v["map_rect"]}
        r.step("open")
        r.states = [r.state]
        r.shot("1 open")
        use_tools(r)
        r.shot("2 tools used")
        for kind, cls, obj, prop, value in EDITS:
            call("set_properties", id=r.find(cls, obj), props={prop: value})
            r.step("edit a property: " + kind)
        undo_and_redo(r)
        r.shot("3 edited, undone and redone")

        call("execute_command", name="gui_Save")
        r.copy_text("earth.wed.xml", os.path.join(package, "earth.wed.xml"))
        r.step("save")
        call("close_document")
        call("open_package", name=name)
        r.step("reopen", reopened=True)
        r.shot("4 reopened")
        export(r, package, dsftool)
        r.step("export")
        call("close_document", if_dirty="discard")
        if not quit(proc):
            r.problem("WED did not quit")
        elif proc.returncode:
            r.problem("WED exited with code %d" % proc.returncode)
        # No document any more, but there may have been dialogs.
        r.steps.append({"name": "close and quit", "mouse": False, "selection": [], "undo": [], "removed": [], "changed": {},
                        "alerts": r.alerts(wed_mcp.alerts)})
        header["problems"] = r.problems             # the list itself, so check_private's are in the second version
        r.write_steps(header)
        check_private(r, scratch)
        r.write_steps(header)
    finally:
        if proc.poll() and sys.exc_info()[0]:
            print("PROBLEM: WED died with exit code %d after step %d" % (proc.returncode, len(r.steps)))
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        shutil.rmtree(scratch, ignore_errors=True)
    print("%d steps, %d problem(s), %.0f s" % (len(r.steps), len(r.problems), time.monotonic() - started))
    sys.exit(1 if r.problems else 0)

if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""End-to-end check of WED's MCP map/UI tools: viewport, screenshots, map tools, mouse gestures, keys.

usage: test_phase2.py <path to the WED executable>
"""
import base64, json, os, shutil, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wed_mcp import call, rpc, launch, quit, ToolError

HERE = os.path.dirname(os.path.abspath(__file__))
failures = 0
def check(label, ok):
    global failures
    print(("PASS " if ok else "FAIL ") + label)
    failures += 0 if ok else 1

def children(cls=None, name=None):
    d = call("dump_document")
    return [c for c in d["root"]["children"][0]["children"]
            if (cls is None or c["class"] == cls) and (name is None or c["props"].get("hierarchy.name") == name)]

def pixels(scratch, region):
    """A screenshot as rows of RGB bytes, and what the tool says about it."""
    p = call("capture_screenshot", region=region, max_width=0, path=os.path.join(scratch, region + ".png"))
    data, at, idat = open(p["path"], "rb").read(), 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        if kind == b"IDAT":
            idat += data[at + 8:at + 8 + size]
        at += size + 12
    raw, line, rows = zlib.decompress(idat), p["width"] * 3, []
    before = bytes(line)
    for y in range(p["height"]):
        kind, row = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
        for i in range(line if kind else 0):                            # PNG's filters
            a, b, c = row[i - 3] if i >= 3 else 0, before[i], before[i - 3] if i >= 3 else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            row[i] = row[i] + (0, a, b, (a + b) // 2, near)[kind] & 255
        rows.append(bytes(row))
        before = row
    return rows, p

def refusal(action, *points, **more):
    """Of the mouse in the full image. Returns the error, or None."""
    try:
        call("mouse", space="full", action=action, points=list(points), **more)
    except ToolError as ex:
        return ex.args[0]["error"]

def click(x, y, **more):
    return refusal("click", {"x": x, "y": y}, **more)

def test_library_panel(scratch):
    """Finds things by what a click there does, as places and sizes differ per system."""
    package = os.path.join(scratch, "xp", "Custom Scenery", "Panel")
    shutil.copytree(os.path.join(HERE, "parity_package"), package)
    shutil.copy(os.path.join(package, "art", "parity.fac"), package)    # directly in the library's folder "Local"
    call("open_package", name="Panel")
    runway = children(cls="WED_Runway")[0]
    call("set_viewport", ids=[runway["id"]])
    tool = lambda: [t["name"] for t in call("list_tools")["tools"] if t["current"]][0]
    width = lambda: call("get_viewport")["window_size"][0]
    panels = lambda: [r[40 * 3:(left - 10) * 3] for r in pixels(scratch, "full")[0]]      # without the strip

    window, in_window = pixels(scratch, "window")
    full, f = pixels(scratch, "full")
    left, top, right, bottom = f["canvas_rect"]
    check("the full image has a panel beside the window image", left > 100 and f["width"] > in_window["width"] == right - left)
    canvas = [r[left * 3:right * 3] for r in full[top:bottom]]
    off = sum(abs(a - b) for r1, r2 in zip(canvas, window) for a, b in zip(r1, r2)) / len(canvas) / len(canvas[0])
    print("mean difference between the two images of the canvas: %.3f of 255" % off)      # other rounding on scaled screens
    check("the canvas is in its place in the full image, and not black", off < 1 and len(set(canvas)) > 10)

    # Down the middle of the panel: the menu bar (none on the Mac), title, search field, the box with the libraries, "Local"
    refused = [y for y in range(top + 140) if y % 3 == 0 and click(left // 2, y) == "not_possible"]
    check("what opens a popup is refused", refused and refused[-1] > top + 20)
    check("a right click on a panel is refused", click(left // 2, refused[-1] + 40, button=1) == "not_possible")
    check("a point outside is refused", click(f["width"], 5) == "offscreen")
    check("a drag into a panel is refused", refusal("drag", {"x": left + 200, "y": top + 200}, {"x": left // 2, "y": top + 200}) == "not_possible")
    check("a move with a point in a panel is refused", refusal("move", {"x": left // 2, "y": top + 200}) == "not_possible")
    check("a map point together with one in a panel is refused", refusal("drag", {"lat": 0, "lon": 0}, {"x": left // 2, "y": top + 200}) == "not_possible")

    v = call("get_viewport")
    (w, s, e, n), (x1, y1, x2, y2) = v["bounds"], v["map_rect"]
    ends = [c["props"] for c in runway["children"]]
    lat, lon = (sum(p["point." + a] for p in ends) / 2 for a in ("latitude", "longitude"))
    call("set_tool", name="Vertex")
    click(left + x1 + round((lon - w) / (e - w) * (x2 - x1)), top + y1 + round((n - lat) / (n - s) * (y2 - y1)))
    check("a click on the canvas goes to the map", call("dump_document", max_depth=0)["selection"] == [runway["id"]])

    def find_facade():
        for y in range(refused[-1] + 9, refused[-1] + 45, 6):
            for x in range(40, 80, 4):
                click(x, y)                                             # opens "Local" if this is its triangle
                for row in range(y + 9, y + 36, 9):
                    click(left // 2, row)
                    if tool() == "Facades":
                        return True
    check("clicks open a folder of the library and choose an item", tool() != "Facades" and find_facade())

    drag = lambda y: not refusal("drag", {"x": left // 2, "y": y}, {"x": left // 2 + 60, "y": y - 10})
    y = next((y for y in range(bottom - 10, top, -20) if drag(y)), None)        # only the picture of the preview takes a drag
    before = panels()                                                   # it has the focus now, which changes the look of the list
    check("a drag in the preview turns the object", y and drag(y) and panels() != before)
    check("a right click in the preview works", y and click(left // 2, y, button=1) != "not_possible")

    # A name in the hierarchy, by its distance from the right edge of the canvas: WED draws that part itself
    name = lambda: [c["props"]["hierarchy.name"] for c in children(cls="WED_FacadePlacement")][0]
    for new, space, dx, dy in ("q", "full", left, top), ("z", "full", left, top), ("x", "canvas", 0, 0), ("w", "canvas", 0, 0):
        for _ in range(2):
            call("mouse", space=space, points=[{"x": dx + in_window["width"] - 231, "y": dy + 205}])
        call("key", key=new)
        typing = new not in name()
        click(left // 2, refused[-1] + 40)
        check("a click in a panel saves the name that was typed (%s, %s)" % (space, new), typing and new in name())

    # From the top, the strip has a button for the library, the preview, and the hierarchy, which is a tab behind the library
    before, buttons, looks = width(), [], []
    for y in range(top + 5, bottom - 20, 24):
        call("execute_command", name="wed_RestorePanes")
        shown = panels()
        click(9, y)
        look = panels(), width()
        if look[0] != shown and look not in looks:                      # else it is the button before, or none
            buttons.append(y); looks.append(look)
    check("the strip has three buttons", len(buttons) == 3)
    call("execute_command", name="wed_RestorePanes")
    for y in buttons: click(9, y)                                       # with the library gone, the hierarchy is in front
    check("clicks on the strip hide all panels", width() > before + 100)
    for y in buttons: click(9, y)
    check("and show them again", width() == before)
    call("close_document", if_dirty="discard")

def main(wed):
    proc, scratch = launch(wed)
    call("new_package", name="MCP Map")
    call("execute_command", name="wed_CreateApt")
    fix = call("inject_fixture", **json.load(open(os.path.join(HERE, "fixture_runway_taxiroute.json"))))

    v = call("set_viewport", ids=fix["ids"])
    w, s, e, n = v["bounds"]
    x1, y1, x2, y2 = v["map_rect"]
    px_lon, px_lat = (e - w) / (x2 - x1), (n - s) / (y2 - y1)       # degrees per pixel: depends on the window size
    check("set_viewport fits the fixture", w < -71.01 and e > -70.99 and s < 42.0 and n > 42.002)

    r = rpc("tools/call", {"name": "capture_screenshot", "arguments": {"region": "map", "max_width": 400}})["result"]
    img = [c for c in r["content"] if c["type"] == "image"]
    info = json.loads([c for c in r["content"] if c["type"] == "text"][0]["text"])
    check("screenshot returns a PNG of the requested size",
          img and base64.b64decode(img[0]["data"])[:4] == b"\x89PNG" and info["width"] <= 400)
    p = call("capture_screenshot", path=os.path.join(scratch, "shot.png"))
    check("screenshot to file", os.path.getsize(p["path"]) == p["bytes"])

    base = call("dump_document", ids=False)
    call("set_tool", name="Vertex")
    r = call("mouse", action="drag", points=[{"lat": 42.002, "lon": -71.0}, {"lat": 42.003, "lon": -70.998}])
    a2 = children(name="A2")[0]["props"]
    check("vertex drag moves the node (to within a pixel)",
          abs(a2["point.latitude"] - 42.003) < px_lat and abs(a2["point.longitude"] + 70.998) < px_lon and r["undo"][0] == "Vertex Modification")
    call("execute_command", name="gui_Undo")
    check("undo of the drag restores", call("dump_document", ids=False) == base)

    rwy = children(cls="WED_Runway")[0]["id"]
    a1 = children(name="A1")[0]["id"]
    call("mouse", action="click", points=[{"lat": 42.0, "lon": -71.005}])
    check("click selects the runway", call("dump_document", max_depth=0)["selection"] == [rwy])
    call("mouse", action="click", points=[{"lat": 42.001, "lon": -71.0}], modifiers=["shift"])
    check("shift-click adds to the selection", sorted(call("dump_document", max_depth=0)["selection"]) == sorted([rwy, a1]))

    try:
        call("mouse", action="click", points=[{"lat": 45.0, "lon": -71.0}]); check("offscreen point rejected", False)
    except ToolError as ex:
        check("offscreen point rejected", ex.args[0]["error"] == "offscreen")

    call("set_viewport", bounds=[-71.01, 41.998, -70.99, 42.008])      # the fitted view can be too low in a wide window
    base = call("dump_document", ids=False)
    call("set_tool", name="Taxi Routes")
    for lat, lon in [(42.004, -71.006), (42.004, -71.002), (42.006, -71.002)]:
        call("mouse", action="click", points=[{"lat": lat, "lon": lon}])
    r = call("key", key="return")
    check("clicks + Return create a taxi route", r["handled"] and r["undo"][0] == "Create Taxiway Route Line"
          and len(children(cls="WED_TaxiRoute")) == 3)
    call("execute_command", name="gui_Undo")
    check("undo of the created route restores", call("dump_document", ids=False) == base)

    call("key", key="m")
    check("tool shortcut key switches tools", [t["name"] for t in call("list_tools")["tools"] if t["current"]] == ["Marquee"])

    call("close_document", if_dirty="discard")
    test_library_panel(scratch)
    check("WED exits on gui_Quit", quit(proc))
    print("%d failure(s); scratch folder %s" % (failures, scratch))
    sys.exit(1 if failures else 0)

if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])

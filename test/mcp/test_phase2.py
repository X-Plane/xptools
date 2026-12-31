#!/usr/bin/env python3
"""End-to-end check of WED's MCP map/UI tools: viewport, screenshots, map tools, mouse gestures, keys.

usage: test_phase2.py <path to the WED executable>
"""
import base64, functools, json, os, shutil, struct, sys, time, zlib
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

@functools.lru_cache(maxsize=8192)      # most rows of a picture were in the one before too, and this is slow
def unfiltered(data, before):
    """A row of a PNG: its filter and bytes, and the row above it."""
    kind, row = data[0], bytearray(data[1:])
    for i in range(len(row) if kind else 0):
        a, b, c = row[i - 3] if i >= 3 else 0, before[i], before[i - 3] if i >= 3 else 0
        near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2] if kind == 4 else 0
        row[i] = row[i] + (0, a, b, (a + b) // 2, near)[kind] & 255
    return bytes(row)

def pixels(scratch, region):
    """A screenshot as rows of RGB bytes, and what the tool says about it."""
    p = call("capture_screenshot", region=region, max_width=0, path=os.path.join(scratch, region + ".png"))
    data, at, idat = open(p["path"], "rb").read(), 8, b""
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        if kind == b"IDAT":
            idat += data[at + 8:at + 8 + size]
        at += size + 12
    raw, line, rows = zlib.decompress(idat), p["width"] * 3 + 1, []
    for y in range(p["height"]):
        rows.append(unfiltered(raw[y * line:(y + 1) * line], rows[-1] if rows else bytes(line - 1)))
    return rows, p

def refusal(action, *points, **more):
    """Of the mouse in the full image. Returns the error, or None."""
    try:
        call("mouse", space="full", action=action, points=list(points), **more)
    except ToolError as ex:
        return ex.args[0]["error"]

def click(x, y, **more):
    return refusal("click", {"x": x, "y": y}, **more)

def press(name, **more):
    """Returns the error, or None."""
    try:
        call("key", key=name, **more)
    except ToolError as ex:
        return ex.args[0]["error"]

GRID = 64      # the buttons of the map's tools, at the left of the canvas, are at least so wide

def beside(scratch, side):
    """The picture of the panels at this side ("left" or "right") of the canvas, with the strip."""
    rows, p = pixels(scratch, "full")
    left, top, right, bottom = p["canvas_rect"]
    return [r[:(left - GRID) * 3] if side == "left" else r[right * 3:] for r in rows[top:bottom]]

def find_strip(scratch, side):
    """The strip at this side: where to click for each of its buttons, from the top. The panels are as before after it, but for one that a tab covers."""
    p = call("capture_screenshot", region="full", path=os.path.join(scratch, "full.png"))
    canvas_top, canvas_bottom, wide = p["canvas_rect"][1], p["canvas_rect"][3], p["window_size"][0]
    place = lambda x: x if side == "left" else wide - 1 - x
    def look(x, y):
        """Of the strip alone after a click there: the panels beside it look different for other reasons too, such as the focus."""
        click(place(x), y)
        rows = [row[place(x) * 3:place(x) * 3 + 3] for row in pixels(scratch, "full")[0][canvas_top:canvas_bottom]]
        click(place(x), y)                                              # back
        return rows
    x = next((x for x in range(3, 40, 4) if look(x, canvas_top + 15) != look(x, canvas_bottom - 20)), None)     # no button is that far down
    looks, buttons = [look(x or 3, canvas_bottom - 20)], []
    for y in range(canvas_top + 5, canvas_bottom - 20, 24) if x else []:
        now = look(x, y)
        if now not in looks:                                            # else it is the button before, or none
            buttons.append((place(x), y)); looks.append(now)
    return buttons

def settle():
    """Waits until the window that was just opened has its size, which the system can change once more."""
    size, since = None, 0
    while size is None or time.time() - since < 0.5:
        now = call("get_viewport")["window_size"]
        if now != size:
            size, since = now, time.time()
        time.sleep(0.05)

def test_library_panel(scratch):
    """Finds things by what a click there does, as places and sizes differ per system."""
    package = os.path.join(scratch, "xp", "Custom Scenery", "Panel")
    shutil.copytree(os.path.join(HERE, "parity_package"), package)
    shutil.copy(os.path.join(package, "art", "parity.fac"), package)    # directly in the library's folder "Local"
    call("open_package", name="Panel")
    settle()
    runway = children(cls="WED_Runway")[0]
    call("set_viewport", ids=[runway["id"]])
    tool = lambda: [t["name"] for t in call("list_tools")["tools"] if t["current"]][0]
    width = lambda: call("get_viewport")["window_size"][0]

    window, in_window = pixels(scratch, "window")
    full, f = pixels(scratch, "full")
    left, top, right, bottom = f["canvas_rect"]
    panel = (left - GRID) // 2                                           # the middle of the library
    check("the full image has a panel beside the window image", left > 100 and f["width"] > in_window["width"] == right - left)
    canvas = [r[left * 3:right * 3] for r in full[top:bottom]]
    off = sum(abs(a - b) for r1, r2 in zip(canvas, window) for a, b in zip(r1, r2)) / len(canvas) / len(canvas[0])
    print("mean difference between the two images of the canvas: %.3f of 255" % off)      # other rounding on scaled screens
    check("the canvas is in its place in the full image, and not black", off < 1 and len(set(canvas)) > 10)

    # From the top: the library and its preview, and at the right the hierarchy and the properties
    before, strips = width(), {side: find_strip(scratch, side) for side in ("left", "right")}
    check("each strip has two buttons", [len(b) for b in strips.values()] == [2, 2])
    check("the panels are as before", width() == before)
    for side, buttons in strips.items():
        for b in buttons: click(*b)
        check("clicks on the strip hide the panels at the " + side, width() > before + 100)
        if side == "left": strip = pixels(scratch, "full")[1]["canvas_rect"][0] - GRID     # all else that is left of the canvas now
        for b in buttons[:1]: click(*b)                                 # as with both, it finds the strip with one of them closed
        check("the strip with a closed panel has the same buttons", find_strip(scratch, side) == buttons)
        for b in buttons[1:]: click(*b)
        check("and show them again", width() == before)

    # Down the middle of the panel: title, search field, the box with the libraries, "Local"
    refused = [y for y in range(top, top + 140, 3) if click(panel, y) == "not_possible"]
    check("what opens a popup is refused", refused and refused[-1] > top + 20)
    check("a right click on a panel is refused", click(panel, refused[-1] + 40, button=1) == "not_possible")
    check("a point outside is refused", click(f["width"], 5) == "offscreen")
    check("a drag into a panel is refused", refusal("drag", {"x": left + 200, "y": top + 200}, {"x": panel, "y": top + 200}) == "not_possible")
    check("a move with a point in a panel is refused", refusal("move", {"x": panel, "y": top + 200}) == "not_possible")
    check("a map point together with one in a panel is refused", refusal("drag", {"lat": 0, "lon": 0}, {"x": panel, "y": top + 200}) == "not_possible")

    v = call("get_viewport")
    (w, s, e, n), (x1, y1, x2, y2) = v["bounds"], v["map_rect"]
    ends = [c["props"] for c in runway["children"]]
    lat, lon = (sum(p["point." + a] for p in ends) / 2 for a in ("latitude", "longitude"))
    call("set_tool", name="Vertex")
    click(left + x1 + round((lon - w) / (e - w) * (x2 - x1)), top + y1 + round((n - lat) / (n - s) * (y2 - y1)))
    check("a click on the canvas goes to the map", call("dump_document", max_depth=0)["selection"] == [runway["id"]])

    def find_facade():
        for y in range(refused[-1] + 9, refused[-1] + 45, 6):
            for x in range(strip, strip + 40, 4):
                click(x, y)                                             # opens "Local" if this is its triangle
                for row in range(y + 9, y + 36, 9):
                    click(panel, row)
                    if tool() == "Facades":
                        return True
    check("clicks open a folder of the library and choose an item", tool() != "Facades" and find_facade())

    drag = lambda y: not refusal("drag", {"x": panel, "y": y}, {"x": panel + 60, "y": y - 10})
    y = next((y for y in range(bottom - 10, top, -20) if drag(y)), None)        # only the picture of the preview takes a drag
    before = beside(scratch, "left")                                    # it has the focus now, which changes the look of the list
    check("a drag in the preview turns the object", y and drag(y) and beside(scratch, "left") != before)
    check("a right click in the preview works", y and click(panel, y, button=1) != "not_possible")

    if [len(b) for b in strips.values()] == [2, 2]:
        test_hierarchy_panel(scratch, strips["left"][0])
        test_properties_panel(scratch)
    call("close_document", if_dirty="discard")

    if call("get_state")["platform"] != "mac":    # should work there too, not tried
        call("open_package", name="Panel")
        settle()
        click(panel, refused[-1] + 40)
        check("a menu's shortcut in a panel can close the document", not press("w", modifiers=["ctrl"]) and not call("get_state")["documents"])

def test_hierarchy_panel(scratch, library):
    """The keys go to the panel that was clicked last. library is its button in the strip. All panels are shown."""
    tool = lambda: [t["name"] for t in call("list_tools")["tools"] if t["current"]][0]
    selection = lambda: call("dump_document", max_depth=0)["selection"]
    facades = lambda: children(cls="WED_FacadePlacement")
    name = lambda: facades()[0]["props"]["hierarchy.name"]
    edit = "return" if call("get_state")["platform"] == "mac" else "f2"
    (left, top, right, bottom), wide = [pixels(scratch, "full")[1][k] for k in ("canvas_rect", "width")]
    middle = (right + wide) // 2                            # of the hierarchy
    map_rect = call("get_viewport")["map_rect"]
    click_map = lambda: click(left + map_rect[0] + 20, top + map_rect[1] + 20)
    facade = facades()[0]["id"]
    def pick():
        for y in range(top, bottom, 9):
            click(middle, y)
            if selection() == [facade]:
                return True

    check("a click in the hierarchy selects the facade", pick())
    check("keys rename it, and a click on the map saves that", not press(edit) and not press("q") and name() != "q" and not click_map() and name() == "q")
    pick()
    check("so does a click on the library's button", not press(edit) and not press("w") and not press("z") and name() == "q" and not click(*library) and name() == "wz")
    click(*library)                                         # it was hidden with that
    check("return saves it too", pick() and not press(edit) and not press("t") and not press("return") and name() == "t")

    call("set_tool", name="Vertex")
    pick()
    check("a letter in the hierarchy chooses no tool", not press("m") and tool() == "Vertex")
    click_map()
    check("after a click on the map it does", not press("m") and tool() == "Marquee")
    pick()
    check("a letter with alt would open a menu", press("f", modifiers=["alt"]) == "not_possible" and not press("down") and selection() != [facade])
    pick()
    check("delete in the hierarchy removes the facade", not press("delete") and not facades())
    call("execute_command", name="gui_Undo")
    check("undo brings it back", name() == "t")
    pick()
    check("the facade is selected", selection() == [facade])
    def typing(letter):
        return not press(edit) and not press(letter) and name() != letter
    check("validate changes nothing while a name is being typed", typing("v") and call("validate")["typing"] and name() == "t" and call("get_state")["documents"][0]["typing"])
    try:
        call("export_pack")
    except ToolError as ex:
        check("only the validation can refuse the export", ex.args[0]["error"] == "validation_failed")
    check("export_pack saves the name", name() == "v" and not call("validate")["typing"])
    check("a tool that adds objects doesn't lose it", pick() and typing("n") and call("inject_fixture", objects=[{"class": "WED_Group", "props": {"hierarchy.name": "New"}}])
          and any(name() == "n" or time.sleep(0.1) for _ in range(50)))
    pick()                                                  # before it is saved, as a selection is a change too
    call("execute_command", name="gui_Save")
    check("typing isn't a change yet", typing("c") and not call("get_state")["documents"][0]["dirty"])
    try:
        call("close_document", if_dirty="fail"); check("close_document counts what is typed as a change", False)
    except ToolError as ex:
        check("close_document counts what is typed as a change", ex.args[0]["error"] == "dirty" and name() == "c")
    pick()
    before = call("dump_document")
    click((left - GRID) // 2, top + 200)                             # in the list of the library
    check("delete does nothing if the library has the keys", not press("delete") and call("dump_document") == before)

PHOTO = {"class": "WED_DrapedOrthophoto", "props": {"hierarchy.name": "Photo", "draped_orthophoto.resource": "art/parity.pol"}, "children": [
    {"class": "WED_Ring", "children": [{"class": "WED_TextureNode", "props": {"point.latitude": 42.01 + t / 100, "point.longitude": -71.02 + s / 100,
        "texture_node.s": s, "texture_node.t": t}} for s, t in ((0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75))]}]}

def test_properties_panel(scratch):
    """At the right, below the hierarchy. All panels are shown."""
    (left, top, right, bottom), wide = [pixels(scratch, "full")[1][k] for k in ("canvas_rect", "width")]
    x = right + (wide - right) * 6 // 10                    # of the values
    undo = lambda: call("get_state")["documents"][0]["undo"]
    runway = children(cls="WED_Runway")[0]["id"]
    width = lambda: children(cls="WED_Runway")[0]["props"]["line.width"]
    call("set_selection", ids=[runway])
    before, steps = call("dump_document", ids=False), undo()
    def set_width():
        for y in range((top + bottom) // 2, bottom, 10):
            if click(x, y) or press("3") or press("3") or press("return"):
                return False
            if width() == 33:
                return True
            for _ in range(5):                              # that was something else
                if call("dump_document", ids=False) == before: break
                call("execute_command", name="gui_Undo")
    check("a click in the properties and keys set the width of the runway", set_width())
    now = undo()
    check("that is one step", now[0] == "Change Width" and now[1:] == steps[:len(now) - 1])
    call("execute_command", name="gui_Undo")
    check("undo takes it back", call("dump_document", ids=False) == before)

    looks = []
    for mode in ("Texture", "Lights", "Selection"):
        call("execute_command", name="wed_Map" + mode)
        settle()
        looks.append(pixels(scratch, "map")[0])
        check("WED lives in the mode " + mode, len(call("get_state")["documents"]) == 1)
    check("the map looks different in each mode", looks[0] != looks[1] != looks[2] != looks[0])

    photo = call("inject_fixture", objects=[PHOTO])["ids"][0]
    call("execute_command", name="wed_MapTexture")
    settle()
    points = lambda: [(p["props"]["texture_node.s"], p["props"]["texture_node.t"]) for p in call("dump_document", root_id=photo)["root"]["children"][0]["children"]]
    was = points()
    x = (right + wide - 32) // 2                            # without the strip
    picture = [y for y in range((top + bottom) // 2, bottom, 10) if not refusal("drag", {"x": x, "y": y}, {"x": x, "y": y})]     # nothing else there takes a drag
    y = (picture[0] + picture[-1]) // 2 if picture else 0   # the texture is in the middle, and so is this part of it
    check("a drag in the texture editor changes the UVs", picture and points() == was and not refusal("drag", {"x": x, "y": y}, {"x": x + 12, "y": y - 12}) and points() != was)
    check("it is one step", call("execute_command", name="gui_Undo") and points() == was)
    call("execute_command", name="wed_MapSelection")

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

    def bar():
        rows, p = pixels(scratch, "full")
        return rows[:p["canvas_rect"][1]]                               # above the map
    looks = [bar()]
    for name, props in (("Runway", {}), ("Runway", {"Surface": "Asphalt"}), ("Facades", {"Resource": "lib/a.fac", "Height": 12.0})):
        r = call("set_tool", name=name, props=props)
        check("set_tool returns what it has set: %s %s" % (name, props), r["name"] == name and r["current"] and all(r["props"][k] == v for k, v in props.items()))
        looks.append(bar())
    check("the options of the tool are in the picture at once", all(a != b for a, b in zip(looks, looks[1:])))

    call("close_document", if_dirty="discard")
    test_library_panel(scratch)
    check("WED exits on gui_Quit", quit(proc))
    print("%d failure(s); scratch folder %s" % (failures, scratch))
    sys.exit(1 if failures else 0)

if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])

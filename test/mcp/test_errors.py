#!/usr/bin/env python3
"""End-to-end check of what WED's MCP server refuses: values of a wrong type, web pages, files that can't be written whole.

usage: test_errors.py <path to the WED executable>
"""
import os, sys, urllib.error, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wed_mcp
from wed_mcp import call, rpc, launch, quit, ToolError

failures = 0
def check(label, ok):
    global failures
    print(("PASS " if ok else "FAIL ") + label, flush=True)
    failures += 0 if ok else 1

def error(tool, **args):
    """The error of a call, or an empty one."""
    try:
        call(tool, **args)
    except ToolError as e:
        return e.args[0]
    return {"error": None, "message": ""}

def status(**headers):
    """What a ping with these headers gets."""
    request = urllib.request.Request(wed_mcp.URL, b'{"jsonrpc": "2.0", "id": 1, "method": "ping"}', {"Content-Type": "application/json", **headers})
    try:
        return urllib.request.urlopen(request, timeout=20).status
    except urllib.error.HTTPError as e:
        return e.code

def test_web_pages():
    check("a client that isn't a browser is served", status() == 200)
    for origin in ("http://localhost:3000", "http://127.0.0.1:8087", "http://example.com", "null"):
        check("no page is served: " + origin, status(Origin=origin) == 403)

def test_hints():
    hints = {t["name"]: t["annotations"] for t in rpc("tools/list")["result"]["tools"]}
    for tool in ("dump_document", "capture_screenshot", "export_apt"):
        check("%s can replace a file, and says so" % tool, not hints[tool]["readOnlyHint"] and hints[tool]["destructiveHint"])
    check("get_state is read-only", hints["get_state"]["readOnlyHint"] and not hints["get_state"]["destructiveHint"])

def test_full_disk():
    if not os.path.exists("/dev/full"):
        return
    # So small that only fclose writes it
    check("dump_document sees a full disk", error("dump_document", max_depth=0, path="/dev/full")["error"] == "write_failed")
    check("capture_screenshot sees a full disk", error("capture_screenshot", max_width=1, path="/dev/full")["error"] == "write_failed")

def test_wrong_types():
    """The document has unsaved changes, so WED must not end."""
    call("execute_command", name="wed_CreateApt")
    base, undo = call("dump_document"), call("get_state")["documents"][0]["undo"]
    big = 3000000000
    node = {"class": "WED_RampPosition"}
    for tool, args, says in (
            ("mouse", {"points": [{"x": "100", "y": "50"}]}, "Int"),
            ("mouse", {"points": [[100, 50]]}, "object"),
            ("set_viewport", {"ids": ["12"]}, "Int"),
            ("set_viewport", {"center": {"lat": "47", "lon": "8"}}, "double"),
            ("dump_document", {"root_id": big}, "root_id"),
            ("set_selection", {"ids": [big]}, "Int"),
            ("inject_fixture", {"objects": [node, {"class": {}}]}, "string"),               # these two with a command open
            ("inject_fixture", {"objects": [node, {"class": "WED_RampPosition", "ref": {}}]}, "string"),
            ("set_dialog_answers", {"answers": [{"kind": "confirm", "answer": "proceed"}, {"answer": {}}]}, "string")):
        try:
            e = error(tool, **args)
            check("%s %s: %s" % (tool, args, e["message"]), e["error"] == "invalid_argument" and says.lower() in e["message"].lower())
        except OSError as gone:
            check("%s %s: WED is gone (%s)" % (tool, args, gone), False)
            return False
    state = call("get_state")
    check("nothing has changed, and no command, button or answer is left", call("dump_document") == base and state["documents"][0]["undo"] == undo
          and not state["mouse_down"] and not state["pending_dialog_answers"])

    e = error("set_properties", id=base["root"]["children"][0]["id"], props={"airport.scenery_id": big})
    check("a number that is too large for a property: " + e["message"], e["error"] == "invalid_value_type" and "scenery_id" in e["message"])
    r = call("inject_fixture", objects=[node])
    check("the next edit is one step", r["undo"] == ["MCP: Inject Fixture"] + undo)
    call("mouse", points=[{"x": 300, "y": 300}])
    check("the next click works", not call("get_state")["mouse_down"])
    return True

def main(wed):
    proc, scratch = launch(wed)
    call("new_package", name="MCP Errors")
    test_web_pages()
    test_hints()
    test_full_disk()
    if test_wrong_types():
        call("close_document", if_dirty="discard")
        check("WED exits on gui_Quit", quit(proc))
    elif proc.poll() is None:
        proc.kill()
    print("%d failure(s); scratch folder %s" % (failures, scratch))
    sys.exit(1 if failures else 0)

if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])

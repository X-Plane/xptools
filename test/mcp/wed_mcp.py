"""Minimal client for WED's MCP server (see docs/knowledge/wed-mcp.md). Standard library only."""
import json, os, subprocess, sys, tempfile, time, urllib.parse, urllib.request

URL = os.environ.get("WED_MCP_URL", "http://127.0.0.1:8087/mcp")

alerts = []         # every dialog WED answered by itself during a call(), oldest first

class ToolError(Exception):
    """A tool returned isError; args[0] is the decoded {error, message, ...} object."""

def rpc(method, params=None, timeout=400):
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}}).encode()
    req = urllib.request.Request(URL, body, {"Content-Type": "application/json"})
    return json.load(urllib.request.urlopen(req, timeout=timeout))

def call(tool, **args):
    """Call a tool; returns its decoded JSON result, with any auto-answered dialogs under '_alerts'."""
    r = rpc("tools/call", {"name": tool, "arguments": args})
    if "error" in r:
        raise RuntimeError(r["error"])
    res = r["result"]
    texts = [c["text"] for c in res["content"] if c["type"] == "text"]
    data = json.loads(texts[0])
    for t in texts[1:]:
        if t.startswith("alerts: "):
            data["_alerts"] = json.loads(t[len("alerts: "):])
            alerts.extend(data["_alerts"])
    if res.get("isError"):
        raise ToolError(data)
    return data

def launch(wed, *options, scratch=None):
    """Start WED with MCP, on the port in URL, against a throwaway X-Plane folder and prefs file, or those of an earlier run.
    Returns (process, scratch folder)."""
    port = urllib.parse.urlsplit(URL).port
    if port is None:
        sys.exit("WED_MCP_URL needs a port, e.g. http://127.0.0.1:8087/mcp; it is " + URL)
    scratch = scratch or tempfile.mkdtemp(prefix="wed_mcp_")
    xp = os.path.join(scratch, "xp")
    os.makedirs(os.path.join(xp, "Custom Scenery"), exist_ok=True)
    os.makedirs(os.path.join(xp, "Resources", "default scenery"), exist_ok=True)
    wed = os.path.abspath(wed)          # Windows doesn't find a relative path with forward slashes
    proc = subprocess.Popen([wed, "--mcp", "--mcp_port=%d" % port, "--prefs=" + os.path.join(scratch, "test.prefs"), "--xsystem=" + xp, *options],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(60):
        try:
            rpc("ping", timeout=2)
            if os.path.realpath(call("get_state")["xsystem_folder"]) == os.path.realpath(xp):
                return proc, scratch
            proc.kill()
            sys.exit("Port %d belongs to another WED, not to the one just started" % port)
        except Exception:
            if proc.poll() is not None:
                sys.exit("WED exited during startup (port %d in use?)" % port)
            time.sleep(0.5)
    proc.kill()
    sys.exit("WED's MCP server never answered")

def quit(proc, timeout=20):
    """Quit WED via its menu command; returns True if it exited."""
    call("execute_command", name="gui_Quit")
    try:
        proc.wait(timeout=timeout)
        return True
    except subprocess.TimeoutExpired:
        proc.kill()
        return False

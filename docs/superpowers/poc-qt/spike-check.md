# Trying the spike on macOS and Windows (Task 2 Step 4)

Branch `poc/qt-spike`, never merged. Use a separate git worktree.

The spike is untested on both. Expect compile errors first; fix them on `poc/qt-spike`.

Build, from a clean checkout of `poc/qt-spike`:
- macOS: `WED_TOOLKIT=qt BUILD_TYPES=Release ./cmake.sh`, then `cmake --build build_qt --config Release --target WED`
- Windows: `$env:WED_TOOLKIT="qt"; ./cmake.ps1`, then `cmake --build build_qt --config Release --target WED`

Start it with `--mcp --mcp_port=8191 --prefs=<scratch>/p.prefs --xsystem=<scratch>/xp`, with `SPIKE_LOG=1` in the environment and stderr sent to a file. On Windows a GUI program may need that redirect to show anything.

Try, and keep the log of each:
1. Start window and a new document against native: text, icons, map. On a Retina or scaled screen: do clicks land where they should?
2. Open a document with objects, then View > 3D Preview Window. Are the textures there?
3. Library filter popup: click and pick; hold and release on an item; Escape; click outside. Then a table row: click; drag to another row; drag and press Escape. Each must log one `cb ClickDown` and one `cb ClickUp`, the second after the first's closing brace.
4. Close a document by close box, by Ctrl+W / Cmd+W, and quit with a document open (macOS: also from the Dock). Request a close while a popup is open.
5. In the 3D preview hold Ctrl+Up (Cmd+Up on macOS). The log must show `filter ShortcutOverride key 1000013`, and the camera must move.
6. macOS: Control+click counts as a right click (`cb ClickDown x,y,1`).
7. Panning, on macOS (the plan asks for only Step 2 on Windows). The same commit also builds natively (`./cmake.sh` without `WED_TOOLKIT`). For each build:
   - Start with `SPIKE_FRAMES=<file>` and open a **copy** of a large airport. Same screen, no build running.
   - Make the windows the same size. `get_viewport` must give the same `window_size` (about 1400x900) and `map_rect` in both builds.
   - Using `test/mcp/wed_mcp.py` (set `WED_MCP_URL` to the port):

```python
from wed_mcp import call
import time, statistics as st
call("set_viewport", bounds=[W, S, E, N])          # the whole airport; the same numbers in both builds
time.sleep(3)
r = call("get_viewport")["map_rect"]; cx, cy = (r[0]+r[2])//2, (r[1]+r[3])//2
pts = [{"x": cx+dx, "y": cy+dy} for dx, dy in ((0,0),(100,0),(100,100),(0,100),(-100,0),(-50,-100),(0,0))]
call("mouse", action="drag", button=1, points=pts, steps=50); time.sleep(.5)      # warm-up: loads textures
n = len(open(FRAMES).readlines())
call("mouse", action="drag", button=1, points=pts, steps=50)                      # 300 moves
rows = [l.split() for l in open(FRAMES).readlines()[n:]]                          # window, start ms, ms in GLDraw
win = max({x[0] for x in rows}, key=[x[0] for x in rows].count)                   # the document window
t = [float(x[1]) for x in rows if x[0] == win]
d = sorted(b - a for a, b in zip(t, t[1:]))
print("median %.1f p95 %.1f" % (st.median(d), d[int(len(d) * .95)]))
```
   - Repeat at least three times, alternating the builds: the p95 is noisy.

Other switches: `SPIKE_SWAP=0` (no vsync), `SPIKE_TICK=0.001` (faster MCP mouse), `SPIKE_NO_RESTORE`, `SPIKE_INIT_ONCE`, `SPIKE_ASYNC_SIZE`.

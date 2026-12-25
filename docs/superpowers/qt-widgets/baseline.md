# Baseline before the Qt widgets

What the tests gave before any widget was replaced. A failure that is not listed here is new.

- **Code:** commit 23aa302cd (`poc/qt`), Release build with Qt 6.12.1, recorded on 2026-12-24.
- **Linux:** below. KWin 6.8.4, Xwayland 24.1.15, Mesa 26.3.2 on an AMD GPU, screen of 1920x1200 at scale 1.
- **Windows and macOS: open.** Nothing was run there for this baseline.

## Test programs on Linux

Run in full with `test/qt/headless.sh <wayland|x11> build_Release/<program>`, once each. All four runs had exit code 0.

| Program | Mode | Passed | Failed | Skipped |
|---|---|---|---|---|
| `XWinQtTest` | wayland | 480 | 0 | 16 |
| `XWinQtTest` | x11 | 490 | 0 | 6 |
| `WEDQtTest` | wayland | 53 | 0 | 4 |
| `WEDQtTest` | x11 | 56 | 0 | 1 |

Skipped:

- `XWinQtTest`, both modes: 6 rows of `dialogInSystemFrame`, which are for the Mac.
- `XWinQtTest`, wayland: 8 drag tests of `ServiceTests` and 2 rows of `noCommandsInNestedLoops`. A test can't start a drag there.
- `WEDQtTest`, wayland: `ownDragReachesPanes`, `dropInHierarchy` (drags), `offscreenPositionIsReachable`,
  `missingPositionIsStoredAsShown` (the system places the window).
- `WEDQtTest`, x11: `unknownPositionKeepsStoredValue`.

## MCP scripts on Linux

Run in **wayland** mode, for example `test/qt/headless.sh wayland python3 test/mcp/test_phase1.py build_Release/WED`. Record later
results in the same mode.

| Script | Result |
|---|---|
| `test_parity.py`, twice | 50 steps, 0 problems each time |
| `compare_parity.py` of the two | 0 differences, exit code 0 |
| `test_phase1.py` | 15 checks passed, 0 failed |
| `test_phase2.py` | 12 checks passed, 0 failed |
| `test_phase3.py` | 10 checks passed, 0 failed |

The first parity result was the reference at first. Since Task 6 the parity window is 1750 wide instead of 1400 (decision 29), and the reference is a new
run of the same baseline program with that window: 50 steps, 0 problems. It is kept outside the repository, with the `WED` program of this
baseline. The phase tests have more checks now than in this table, as tasks added some.

## Pictures

Also kept outside the repository, taken on Wayland, some with the library of a real X-Plane: start window, About, document window, the library
with open folders, a filter, its popup and previews, Preferences, 3D preview window, apt.dat import, validation results, metadata update, Gateway
export and import up to the list of packs, an alert, the save question, a file picker, a menu.

Not taken: an upload and its result, the import of a pack, a question with yes and no. The MCP server answers alerts, questions and file pickers, so
those pictures come from WED without it.

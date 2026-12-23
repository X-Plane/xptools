# Task 8: high-DPI drawing

Done on a Mac (apple-clang 21, OpenGL 2.1 Metal, Retina), 2026-12-23. The Qt side of `XWinGL` is not part of this: see
"For Task 7".

## What was done

- **Step 1, tests.** `test/qt/test_pixelscale.cpp`, 4 tests (8 with the five scales counted separately), including
  `adjacentEdgesMeet` and `scaleOneIsIdentity` of the plan. They were written first as a small program outside the
  repository, because `XWinQtTest` did not exist yet, and moved when Task 4 arrived. The three [WED] tests are not written.
- **Step 2, helpers.** `src/GUI/GUI_PixelScale.h/.cpp`. The plan's grep shows only that file and the off-screen
  `glViewport` in `WED_LibraryPreviewPane.cpp`.
- **Step 3, fonts.** One atlas per font and scale, made when first used. Widths, line heights and descents do not depend on
  the scale.
- **Step 4, capture and readers.** `GUI_Window` averages a capture down if the framebuffer is larger than the window.
  `GeoUtils.cpp`, `OE_Zoomer3d.cpp` and ObjView work in logical units.
- **Step 5, checks.** Below.

## Tests

Failing first, in the temporary program: it did not compile without the helpers. With them, 1 of 7527 checks failed, an
out-of-bounds read in the averaging at a scale of 0.5; after the fix 7527 checks, 0 failed.

`QT_SCALE_FACTOR=1`, `1.5` and `2`, each with `XWINQT_EXPECT_PLATFORM=cocoa ctest --test-dir build_qt -R XWinQtTest -V`:

```
Totals: 17 passed, 0 failed, 0 skipped, 0 blacklisted
Totals: 10 passed, 0 failed, 0 skipped, 0 blacklisted
2 test classes, 0 failed
```

These tests set the scale themselves, so the variable changes nothing for them; it starts to matter with the [WED] tests.

- **Do they catch anything?** Rounding widths instead of edges fails `adjacentEdgesMeet` at 1.25, 1.5 and 1.75. A stipple
  that ignores the scale fails `sizesGrowWithTheScale`.
- **Fonts**, in a temporary program with the real font file: `GUI_MeasureRange`, line height, descent, `GUI_FitForward` and
  `GUI_FitReverse` are equal at 1, 1.25, 1.5, 1.75, 2 and 3, for sizes 10, 12, 13 and 18. Six frames that alternate between
  two scales upload two atlases, not six.
- **MCP tests**, native Release build: `test_phase1.py` 15 passes, `test_phase2.py` 12, `test_phase3.py` 10, 0 failures.
  `test_parity.py` then `compare_parity.py test/mcp/baseline/mac`: 0 differences.
- **Builds.** All targets in Release, native and Qt. With `DEV=1` only the syntax of the changed files was checked, not a build.

## Native screenshots before and after

38 screenshots per run through MCP: start window, map at three zooms, every map tool used once, all 27 line and light types,
eight library previews, property panes of eight classes, the seven tabs, both search fields, the line selector. 93,069,632
pixels per run.

| Comparison | Images that differ | Pixels that differ |
|---|---|---|
| unmodified code, before and before | 3 | 3,936 |
| unmodified code, before and after | 36 | 73,647 |
| fixes 1 and 2 in both, before and before | 0 | 0 |
| fixes 1 and 2 in both, before and after | 0 | 0 |
| all three fixes in both, multisampling forced on, before and after | 0 | 0 |

**The unmodified code does not draw the same picture twice**, so the first two rows prove nothing either way. For the
others, both sides got the same temporary changes, which are not committed. The causes are older than this task, also exist on
master, and are not fixed here:

1. `preview_runway::draw_it` reads `skids` and `skid_len` of a local `AptRunway_t` that `WED_Runway::Export` does not
   fill, because `ROWCODE_105` is off. The dark skid marks on a runway come and go with what is on the stack.
2. The forest preview places its trees with `rand()`, so they depend on how often it was called before. It was seeded.
3. An object without a texture, such as `parity.obj`, is drawn with whatever texture was bound last, here one of the GUI. That
   one is padded to a power of two in `LoadTextureFromImage`, and the padding is never initialised, so it shows garbage.
   The padding was zeroed.

The third showed up with multisampling forced on: without fix 3 the picture of `parity.obj` changed from run to run, in 30
runs of the old code between 3 pictures and in 30 of the new one between 8. With it, 10 runs of each gave one and the same.
Multisampling had to be forced because WED turns it off on a Retina Mac; it is normally on elsewhere, and this task changed that
code.

These comparison builds came from the `build_qt` folder (Release, native `XWin` layer, `TOOLKIT_QT=0`), not from
`build_Release`.

**The 3D preview window** cannot be captured through MCP. A temporary dump of the framebuffer at the end of each frame gave
11 images of the start, document and 3D windows; before/before and before/after were identical byte for byte.

**ObjView** was checked with a temporary program that links its real window class to an off-screen framebuffer: open an object,
pan, rotate, zoom with the wheel, wireframe. Old and new code give the same 7,200,000 bytes at scale 1. At 1.5 and 2 the object
is at the same logical place to within a pixel and the zoomer ends with the same numbers; the old code drew it in a quarter of
the window at 2. ObjView itself was only built, not started.

**At scale 2**, a temporary native build with a full-resolution surface drew the panes, text, tables, map, library preview and
3D window sharp and in the right place. That was judged by eye.

## Deviations from the plan

- **Two more helpers:** `GUI_GetViewport` for code that reads the viewport back, and `GUI_AverageToLogical`, apart from
  `GUI_Window` so that it can be tested.
- **Glyph advances are loaded at the logical size**, not divided by the scale. Hinting rounds them to whole pixels: the ASCII
  characters at size 12 add up to 685 at scale 1, but 673.3 at 1.5 and 678.5 at 2. Dividing would move text and break
  `fontMetricsUnchanged`.
- **On Qt, every frame starts with line width and point size 1 in logical pixels.** Much code never sets them and would draw
  hairlines at 2. Native builds don't do this: there a width left over from an earlier frame shows, and pixels must not change.
- **Native `XWinGL::GetPixelScale()` is an inline that returns 1.**

Places the plan did not list:

- `ViewObj.cpp` had two `glPointSize` calls.
- `WED_SlippyMap.cpp` reads `GL_LINE_WIDTH` back, in debug code that is compiled out.
- `XWinGL.mac.mm` and `XWinGL.win.cpp` call `glViewport`; native only, left alone.
- Some commented-out calls match the plan's grep and were renamed too.

## Changes in files that others work on

- `cmake/Qt.cmake`: three lines, the new test and `GUI_PixelScale` in `XWinQtTest`.
- `src/UI/XWinGL.h`: the inline `GetPixelScale()`.
- `src/GUI/GUI_Window.cpp`: only `GLDraw`.
- `src/WEDLibrary/WED_LibraryPreviewPane.cpp`: `begin3d` and `end3d`, where Task 7 changes the framebuffer, and scissor calls.

## For Task 7

- Give `XWinGL` on Qt a real `GetPixelScale()` (the inline in `XWinGL.h` has to go for Qt) and `SetPixelScaleForTest()`.
  `GUI_Window::GLDraw` and ObjView already call `GetPixelScale()` every frame.
- `RequestCapture` and the library preview still assume framebuffer 0.
- Check that the first Windows and Linux builds of `XWinQtTest` accept `GUI_PixelScale.cpp`, which includes `glew.h` there.
- [WED] tests for `WEDQtTest`: `captureIsLogicalSize`, `fontMetricsUnchanged`, `scaleChangeRealigns`, at `QT_SCALE_FACTOR` 1,
  1.5 and 2.

## Not verified

- **Fractional scales in a window.** Only the helpers were tested there, not a drawn window. The review found one-pixel
  background lines between panes; see "Fix round 1".
- Windows and Linux: nothing was compiled or run there. `#if LIN` code cannot be tested on a Mac.
- Real windows at a scale other than 1, and moving one between screens. That needs Task 7.
- The road selector, and the ATC, Pavement, Selection and 3D map filters: not in the screenshots.
- `WED_NWInfoLayer.cpp` and the debug code in `WED_SlippyMap.cpp` are compiled out. The latter does not compile when switched
  on, for older reasons.
- Drivers limit the line width; on this Mac to 16 device pixels, so lines of 9 and 10 stay a little too thin at 2.
- Atlases are never freed. With one per scale in use that should stay small.

## For decisions.md

**Glyph advances come from the logical font size** (Task 8). Options: divide the advances of the enlarged font by the scale, or load
them at the logical size. Choice: the logical size, because otherwise the layout depends on the screen. Cost: letter spacing is
rounded as at scale 1. Reverse: `GUI_Fonts.cpp`, where the atlas is made.

## Fix round 1

The review found background lines between panes at 1.2, 1.25, 1.3, 1.5 and 1.75. `glOrtho` spanned the window size, not the
size of the viewport, and an edge exactly on a pixel centre left a gap. The old test compared scissor boxes only with each other.

**Fix.** `GUI_Ortho` replaces `glOrtho` in `GUI_Window::GLDraw`. It spans the real viewport, and at fractional scales it moves
everything by 0.005 device pixel. `GUI_ToDevice` rounds that same moved edge.

**Deviation from the proposed fix.** It moved the projection by 0.01 and left the rounding alone. That fails at 1.3 and about
80 other percentages, as `1.3f * 5` is 6.4999998. Also, all whole scales are exempt from the shift, not only 1.

**Tests.** `adjacentPanesLeaveNoGap` and `adjacentPanesLeaveNoGapAtAnyPercentage` (100 to 300 %) draw panes with OpenGL and look for
background. On this Mac:

| Projection | 1, 2 | 1.2 | 1.25 | 1.3 | 1.5, 1.75 | 100 to 300 % |
|---|---|---|---|---|---|---|
| as it was | pass | fail | fail | fail | fail | not run |
| real viewport size only | pass | pass | fail | pass | fail | fail |
| plus 0.01, rounding alone | pass | pass | pass | fail | pass | fail |
| shift with the wrong sign | pass | pass | fail | pass | fail | fail |
| final | pass | pass | pass | pass | pass | pass |

**Native WED, old and new.** Raw frames of 39 scenes, 78 per run, with random numbers pinned in both builds: 0 differ at scale 1
and at 2, each with and without multisampling.

Then the scale was forced and the background made magenta. Largest number of magenta pixels in a frame:

| Scale | Scenes, before | Splitter moved by single points, before | After, both |
|---|---|---|---|
| 1.2 | 36 | not run | 0 |
| 1.25 | 0 | 1535 | 0 |
| 1.3 | 78 | not run | 0 |
| 1.5 | 180 | 1932 | 0 |
| 1.75 | 0 | 2149 | 0 |

At 1.25 and 1.75 only every fourth position of an edge is on a pixel centre, and no pane of the scenes was at one.

**Other projections.** The 3D preview, the library preview and ObjView fill their own `GUI_Viewport`, whose edges are those of the
scissor box, so they don't have the fault. Captures use `GUI_ToDevice` edges, like the new projection.

`test_phase1.py` to `test_phase3.py`: 0 failures. Parity: 0 differences.

### Task 5 and 6 tests on macOS

Observed, not fixed, as the files belong to those tasks. `XWINQT_EXPECT_PLATFORM=cocoa`, `QT_SCALE_FACTOR` 1, 1.5 and 2: AppTests 17,
KeyTests 115, MenuTests 32 and PixelScaleTests 26 all pass, none skipped.

`XWinTests` doesn't get through on macOS: the program ends at its first hang, so `ctest` fails there. The four classes above were run in
a temporary build without `XWinTests`, and 92 tests of `XWinTests` each in a process of their own:

| | Pass | Fail or hang | Crash |
|---|---|---|---|
| scale 1, as committed | 80 | 11 hang | 1 |
| scale 1, with a wake-up in the test | 91 | 0 | 1 |
| scale 1.5, with the wake-up | 88 | 3 | 1 |
| scale 2, with the wake-up | 90 | 1 | 1 |

- **The hangs seem to be in the test only.** The mouse and key functions of QTest process events, which on macOS takes away the wake-up of
  `QEventLoop::exit()`. In 22 of 22 runs the loop had been told to exit and still slept. Calling
  `QCoreApplication::eventDispatcher()->interrupt()` after the callback in `Later()`, and from a timer after the release in
  `Release()`, cures all of them.
- **The crash is in `XWin.qt.cpp`** (`deleteThisInsideOtherCallbacks(activate, nested)`: "Pure virtual function called"). The
  constructor shows the window, and macOS at once sends `Activate(0)` to the window that was active. If that handler runs an event
  loop, the queued `Begin()` of the new window calls `Resized` while its constructor still runs.
- **At 1.5 positions can be one too small**: `PixelAt` rounds down 119.99999. Real fractional scales on
  Windows and Linux are probably affected too. This fails `clickIsBalanced`, `lostGrabEndsGesture` and
  `dragClickThreshold`.
- **At 2 `fullscreenStyleIsMaximised` expects more than 1000 points**, more than this screen has then.
- **`MoveTo` on a hidden window puts it 32 points too low** once it is shown. `frameGeometry()` has no title bar before that. For
  visible windows the position equals the native one.
- **`cleanExit` passes**, and with `XWinQtImpl::DeleteAll()` taken out three of its four cases fail. They fail because a widget was not
  deleted, not because of the crash that the prototype had.
- **`liveModifiersIncludeTheEvent` reads the real keyboard.** It failed while the system reported a Command key as held down, and passed
  once that was gone.
- **The first click in an inactive window** acts at once on Qt. Natively it only activates the window. A drag that starts with that click
  is complete on Qt: in 9 of 9 tries with another window of the program active, and 16 of 16 with another program active.
  The mouse events were synthetic, and macOS mostly went on naming the other program as the front one afterwards. A try by hand is
  worthwhile. That the native window only activates is inferred: none of 18 presses gave a `ClickDown`, but no press in a window that
  was already active was tried for comparison.

# Task 16: macOS

Round 1, 2026-12-24, macOS 27.2 on Apple silicon, one Retina screen. **Not finished: the automatic checks are verified (round 2) and the first part with real input (round 3); part B is left.**
Everything was built from 4950c4d71 (Release, Ninja, Qt from the Conan cache) and compared with a native Release build. Only the fix
below is newer.

A logout was waiting on the test machine, with two dialogs open. A stray key or click could have logged the user out, so nothing was allowed
that sends input or brings a window to the front: no test programs, no MCP tests, no parity, no real mouse or keyboard.
The logout came from an earlier test; see "Shift+Cmd+Q".

## Round 2: automatic checks, 87f7e651f

2026-12-24, after the logout was cancelled. Built Release from 87f7e651f, without real input and without a probe in the process; commits that arrived later are not in it.

| Check | Result |
|---|---|
| `XWinQtTest`, `XWINQT_EXPECT_PLATFORM=cocoa`, `QT_SCALE_FACTOR` 1, 1.5, 2 | each 484 passed, 0 failed, 10 skipped |
| the same through `ctest`, 1 and 2 | passed |
| `WEDQtTest`, 1, 1.5, 2 | each 36 passed, 0 failed, 7 skipped |
| `test_phase1.py`, `2`, `3` | 15, 12, 10 passed, 0 failed |
| `test_parity.py`, then `compare_parity.py` with `baseline/mac` | 0 problems, 0 differences; only the place of the 3D preview differs (548, 962 in the baseline, 547, 1099 now), which doesn't count |
| the same result with `baseline/win` | 4 differences: the first letter of two files (`I`, `A`) and the sign of a zero, twice. `baseline/mac` has the same 4 |

- **Scale:** the screen is Retina, so `QT_SCALE_FACTOR=1` draws at 2 device pixels per unit.
- **Skipped:** drags that need a real mouse, checks for Linux, a throw in a draw callback. Real drags are not covered by this.
- **Keys:** the MCP tool `key` calls `DispatchKeyPress` of WED's window directly, on Qt and native: no Qt event and no NSEvent. The scripts send only Return and M, without
  modifiers. `XWinQtTest` clicks buttons of a real alert with `performClick:` and makes no key event for AppKit.
- **No logout was asked for:** the system log from the start of the run has none. The same search finds the one of 00:50.
- The preferences in the user's Library are the same as before, byte for byte.

## Table after round 2

44 rows: 6 pass, 0 fail, 34 unverified, 4 not applicable.

| Reason | Rows |
|---|---|
| waiting for the full round, which needs real input (typing also needs other keyboard layouts) | 29 |
| no `DEV=1` build with Qt: too little disk space | 2 |
| not applicable (KDE, GNOME, Mesa, NVIDIA) | 4 |
| a logout with unsaved documents: not tried on purpose | 1 |
| no second screen | 1 |
| no clean Mac | 1 |

No result rests on events inside the process: none were sent.

## Found

**1. `WED.app` on Qt stated the wrong minimum system: fail at 4950c4d71, pass at 34c8bb6ad, checked on the file only.** The table has no row for it.
`LSMinimumSystemVersion` was 10.13, while the program needs 14.4 (`minos`). Inferred: on an older macOS the user would have got a loader error instead
of the system's message.

- **Cause:** 10.13 was written out in `cmake/Info.plist.in`. Xcode replaced it, Ninja didn't.
- **Fix:** the value is the deployment target, as in ObjView and XGrinder. `CMakeLists.txt` sets a default, but `-DCMAKE_OSX_DEPLOYMENT_TARGET=` on the command
  line leaves it empty (tried), so that now stops configuring with a message. The commit message says that this is the only way; that is wrong. A build
  folder from before aa712fcf5 (January 2026) has an empty value in its cache too, and stops at its next configure. Give it a value once, or remake it.

| Finished `Info.plist` of WED | Before | After | Rest of the file |
|---|---|---|---|
| Qt, Ninja, 14.4 | 10.13 | 14.4 | the same |
| native, Xcode, 12.0 | 12.0 | 12.0 | the same |
| native, Ninja, 12.0 | 10.13 | 12.0 | the same |

- ObjView and XGrinder on Qt say 14.4, before and after. All three equal their `minos`.
- **CI:** a new step of the macOS job compares the two. Run by hand it passes on the new apps, and ends with 1 on a WED with the old file
  (`LSMinimumSystemVersion is 10.13, but the program needs 14.4`) and on an XGrinder without the key (`is missing`).

**2. Shift+Cmd+Q** (`src/WEDWindows/WED_Menus.cpp:122`, "Make Regular Poly") is also the system's "Log Out...". Native and Qt.

- Observed in the system log: WED on Qt at 00:50:42 and native WED at 00:50:52 each asked for a logout, while an earlier test sent keys to them from inside
  the process. "Make Regular Poly" was disabled in both, as listed right after.
- Inferred: the key was Shift+Cmd+Q, and it went on to the Apple menu because WED's item was disabled. Not tried again. See the punch list.
- `XWinQtTest` and `WEDQtTest` don't do this, although their table has the key. By reading Qt 6.12.1, QTest makes no AppKit event. In the log, none
  of 905 processes of the two programs asked for a logout.

**3. The window position doesn't drift**, unlike on X11. Create Airport, save and close over MCP, 4 cycles, fresh preferences for each
series; x, y, width, height in `earth.wed.xml`:

| Start | Qt and native, in one session and with a restart each time |
|---|---|
| 200 1000 1200 700 | the same after every save |
| nothing saved, so zoomed | 64 1329 1992 1258 after every save |

After the 4 cycles no object was missing, and the files of Qt and native differ only in `map_preview_window/x_loc` and `y_loc` (547, 1099 against 548, 962).
Those two were read only after the last cycle. Earlier parity runs of Qt, with one save, have the same 547 and 1099, so they don't seem to drift either.

## Step 4: signing, on files only, 4950c4d71

| Check | WED | ObjView | XGrinder |
|---|---|---|---|
| straight from the build, `codesign --verify --deep --strict` | fails: only signed by the linker, resources not sealed | the same | the same |
| signed ad hoc with `--deep --options runtime`, then the same check | valid | valid | valid |
| entitlements | none | none | none |
| libraries outside the system | none | none | none |
| `minos` | 14.4 | 14.4 | 14.4 |
| architecture | arm64 | arm64 | arm64 |
| icon that the system gives for the bundle | right, the same as native | right | right |

- The first row is no fault: CI signs the bundles after the build.
- **Not checked:** whether they start with the hardened runtime, a Developer ID signature, notarising, x86_64, the icon in the Dock.

## Earlier results on the Mac, not repeated

From the round before (`task-9.md`): `WEDQtTest` passed at scale 1 and 2, going by the file times with the code of 4950c4d71 just before it was committed. `XWinQtTest` passed at
scale 1 and 2, but two of its files changed afterwards (dd0c359e3). They don't count as results of this task.

## Round 3, part A: real input, d73ce43ce

Qt (Release, Ninja) next to native, on one Mac with a 2x screen. The native WED was built about an hour earlier, from a slightly older commit.
Mouse and keys were real events of the window system, sent only while the program under test was in front. Trackpad events were made up: phased pixel
events, not fingers. Results that depend on timing were repeated 3 times. The table then had 20 pass, 1 fail, 19 unverified and 4 not applicable;
with the wheel fixed it has 20, 0, 20 and 4.

**The wheel and the trackpad were slower than native: fixed, a5cf564ad.** The same events for all, 3 runs each, "before" at d73ce43ce. One number means
that all 3 runs gave it.

| Events | Map, before | Map, now | Map, native | List of 400 objects, before | List, now | List, native |
|---|---|---|---|---|---|---|
| wheel, 3 x 1 line (map), 4 x 1 line (list) | 2, 2, 3 steps | 3 | 3 | 6 rows | 6 | 6 |
| wheel, 3 or 4 x 3 lines | 3 | 9 | 9 | 6 | 18 | 18 |
| wheel, 3 or 4 x 5 lines | 3 | 15 | 15 | 6 | 30 | 30 or 31 |
| wheel, 4 x 10 lines | | | | 6 | 61 | 60 or 61 |
| trackpad, 10 x 10 px | 1, 2, 2 | 5 | 10 | 3, 3, 1 | 7 | 15 |
| trackpad, 10 x 20 px | 4, 3, 3 | 10 | 20 | 4, 4, 6 | 15 | 30 |
| trackpad, 10 x 40 px | 6, 7, 7 | 20 | 40 | 11, 11, 9 | 30 | 60 |
| the same, then momentum 10 x 20 px | 11, 10, 10 | 31 | 44 | 14, 14, 16 | 46 | 94 |

- **The trackpad goes about half as far as native, on purpose** (`decisions.md`, 9). A person should still try it: these events are made up.
- **Momentum counts like the rest of the gesture**, in native too. By reading, native's 44 steps on the map end at its zoom limit of about 1 mm per pixel.
- A step on the map is x1.2.
- **Cause, by reading:** Qt's Cocoa plugin limits a plain wheel to 120 per event ("Remove acceleration") and gives 2 units per trackpad pixel; our code
  took 120 per step. `pixelDelta` is set for both; for a plain wheel it is 20 per line.
- The rest of a gesture was kept for the next one, so 3 wheel clicks right after a gesture the other way gave 2 steps. A new gesture or direction now drops it.
- **Not checked with a real mouse:** a wheel turned slowly. By reading, macOS reports a tenth of a line for it, and it counts as one step, as natively.
- Below 10 px per event the made-up events carry a whole line, so native's numbers there say little and are left out.

**Small differences from native, no fail:**

- A drag that another program takes returns 0 (`decisions.md`, 19).
- The first click on a window in the background already acts (`decisions.md`, 9). Seen on the map behind Preferences: native kept the selection, Qt cleared it.
- Popups: the arrow keys start at the top of the list, native starts at the current item. In a cell near the bottom of the screen Qt moves the whole list up, so
  the current item is not under the pointer; native scrolls the list instead (`decisions.md`, 20).
- Resize cursors on the splitters are plain double arrows; native's have a bar in the middle.
- Accents typed in a cell arrive; native loses them. Home and End work in a cell.
- After a drop in the hierarchy native WED thinks that the button is still down until the next click. Qt doesn't.
- Drawing is at the full resolution of the screen; native draws at half.
- Preferences and About have an active yellow button. Cmd+comma opens Preferences, native has no shortcut for it.
- While the 3D preview is in front, the menus show only the mark of "Toggle Window"; native keeps the others too.

**Without a row in the table:**

- **Cmd+arrow in the 3D preview**, 3 times each: the camera moves a little and stops, the selection stays. As native. Ctrl+arrow is unverified.
- **Ad hoc signature with the hardened runtime:** WED, ObjView and XGrinder start; WED opens a package; all quit with 0. No Developer ID signature.
- **Icons:** macOS gives the running programs the right icon, for WED the same as native. The Dock itself was not looked at.
- **Finder drops:** ObjView passes with and without Cmd. The drags on XGrinder never arrived, but neither did the control on ObjView in the same setup, so
  this says nothing about XGrinder. Native ObjView did not open the file in the one drag that got through. That was not repeated, so it is no result either.
- **Not tested here:** Globe+E, Ctrl+Cmd+Space and Ctrl+arrow (system keys), orbit and zoom with the mouse in the 3D preview, a sideways wheel over a table, handles in the texture
  editor, other font sizes, pinch.

**Safety:** the system log has no logout request since the start of the round. The preferences are the same byte for byte, and the clipboard was put back.
The input tool stopped one round, when another Finder window came forward and lay on the path of a drag; it released the button at the start point, and no
file moved.

The input tool's last changes (it clears flags that an arrow key leaves behind) have no unit test of their own; the other guard tests pass. About 20 presses of
the Finder test landed on the safety window behind the test windows, not on anything of the user's.

**Left for part B:** closing and quitting, "Save changes?", window position and size, the modal dialogs with their clipboard, file panels, two documents,
and the keys Cmd+Q, W, N, O, B and Shift+Cmd+V.

## Plan for the full round

Step 1 was done at 87f7e651f; repeat it on the commit of the round. The rest is not started and needs Stefan's word that real mouse and keyboard input is allowed. Rows are named as in `verification.md`. Durations are guesses for an
agent that drives the Mac, without repairs; about half a day in all.

### Before starting

1. Stefan has said that real input is allowed. Without that, only step 1.
2. Nobody uses the Mac: no input for 2 minutes (`HIDIdleTime` in `ioreg -c IOHIDSystem`). Look again before each program. If the time drops without your
   doing, stop everything that opens windows and wait. Save other programs' work first.
3. Save the preferences `com.qtproject.plist` and `org.LaminarResearch.WED.plist`; put them back at the end. Start WED only with `--prefs` and `--xsystem` in a scratch folder.
4. Merge `origin/poc/qt`, build Release with `WED_TOOLKIT=qt`, note the commit and stay on it. Make a native Release build of the same commit. Work with copies of the apps.
5. Every key goes through one function that refuses system keys. Such a tool exists on the test machine, outside the repository. If it is gone, make it again, with these rules:
   - it knows a key by its key code and the set of modifiers, left or right, in any order, also those held from an earlier step; a label doesn't count;
   - it has a list of what is allowed, not of what is forbidden: plain typing, Shift, Option with a letter, and WED's own shortcuts. So Shift+Cmd+Q, Option+Shift+Cmd+Q, Ctrl+Cmd+Q,
     Option+Cmd+Escape, Cmd+Tab, Cmd+Space, Cmd+H, Option+Cmd+H, Shift+Cmd+3 to 5, everything with Ctrl or Globe, and all that is not listed are refused;
   - before every key, and so before Cmd+Q, Cmd+W, Return and Escape, it checks that the front program is the WED that was started for the test, by process id;
   - the same function guards keys that a probe makes inside the process;
   - it stops on input that it didn't send, on a locked screen and on another window under the pointer, and then releases everything it holds.
   Test the refusing with a stand-in for the sending part before the first real key.
6. Note the time. At the end search the system log from then on for logout requests (`loginwindow`, `kAELogOutEvent`). There must be none.

**Evidence** for each check: commit, time, exact steps, a screenshot before and after, the document as JSON or the saved file, exit code, and the same from native. Repeat a failure once.
A row is **pass** only if all it asks for was seen with real input; otherwise write what is missing.

### 1. Automatic tests (about 15 minutes, no real input, but windows come to the front)

| Fills | Steps | Expected | Native |
|---|---|---|---|
| automatic: XWinQtTest | `XWINQT_EXPECT_PLATFORM=cocoa`, `QT_SCALE_FACTOR` 1, 1.5 and 2; also once through `ctest` | 0 failed | has none |
| automatic: WEDQtTest | the same scales | 0 failed | has none |
| automatic: MCP | `test_phase1.py` to `test_phase3.py` with the WED binary | 15, 12 and 10 passed, 0 failed | the same numbers |
| parity | `test_parity.py --out`, then `compare_parity.py test/mcp/baseline/mac <out>` | 0 differences | the baseline is native |

The MCP tool `key` calls WED's own key handling directly, so AppKit gets no event. The scripts send only Return and M, without modifiers.

### 2. Save, close and quit (about 60 minutes, real input)

Fills: save; windows: close boxes, two documents open; quit: from the menu, from the Dock; part of windows: modal dialogs.

Set-up for each: a scratch X-Plane folder with packages A and B, both opened, one airport added to each, not saved. Nothing selected, as Cmd+Q is also the shortcut of Orthogonalize.
Use WED without MCP: MCP answers the dialogs itself. Compare the saved `earth.wed.xml` with a copy from before.

| Check | Steps | Expected, and compare with native |
|---|---|---|
| Quit, one unsaved | open only A; by Cmd+Q, by WED > Quit, by the Dock icon's menu, by the red close box, by Cmd+W; each with Save, Discard and Cancel | Save: the airport is in the file. Discard: the file is unchanged. Cancel: WED runs, document open, still unsaved, Undo still there. After Save or Discard a quit ends with exit code 0; closing only closes the document |
| Quit, two unsaved | the same routes for quitting; answers Save+Save, Discard+Discard, Save+Discard, Cancel at the first, and Save or Discard at the first then Cancel at the second | one question per document that names it; Cancel at any point keeps WED running and loses nothing; the order as native |
| Real Return and Escape | each question once answered with Return, once with Escape | Return saves, Escape cancels, once each; no second dialog, no key reaches the map |
| Close box, two documents | close A with its box, then B | only that document goes, no crash; the start window as native |
| Quit in a gesture or popup | hold the left button on the map, then Cmd+Q; open a popup, then Cmd+Q | as native; nothing lost |
| Save, close, reopen | edit with real clicks and typing, Cmd+S, Cmd+W, open again; then save without a change | the document as JSON is equal before and after; the second save changes nothing except window positions |

Row "at logout": not in this round, see below.

### 3. Keyboard (about 60 minutes, real input)

| Fills | Steps | Expected, and compare with native |
|---|---|---|
| keyboard: every menu shortcut | go through the tables in `WED_Menus.cpp` with a document where each command is enabled, then with it disabled; watch the undo name or the menu's effect | each command runs once; disabled ones do nothing. At most "**pass**, except Shift+Cmd+Q (not sent)" |
| keyboard: typing in cells | names in the hierarchy and property cells: Shift, digits, comma, period, Backspace, arrows, Tab, Return, Escape; Option+E then E, Option+U then U; paste `é` | the text arrives once per character; Escape drops the edit, Return keeps it, as one undo step |
| keyboard: 3D preview | hold each arrow, comma and period, alone and with Shift; Cmd+Up and Cmd+Down on the preview and on the map | the camera moves while held and stops at release; no key stays down after switching windows |
| data: copy and paste | cell to a text editor and back, with accents; the same in a cell of a modal dialog | the same text, no format |
| popups: Escape | open each kind of popup, Escape | closes, nothing chosen |

Shift+Cmd+Q is never sent, because it is also the system's "Log Out..." and goes there when "Make Regular Poly" is disabled. The Qt tests send it only inside Qt.
Shift+Cmd+/ can open the system's Help menu; compare with native. Globe+E and Ctrl+Cmd+Space are for a person: the tool refuses them.

### 4. Mouse, popups and drags (about 75 minutes, real input)

| Fills | Steps | Expected, and compare with native |
|---|---|---|
| mouse: all buttons | left, right, middle and Ctrl+click on the map, the hierarchy and the library; double-click a name | select, context menu or pan as native |
| mouse: wheel and horizontal scroll | wheel over the map, hierarchy and property table, sideways over a wide table | zoom at the pointer or scroll, same direction and distance |
| mouse: drags that leave the window | drag a marquee, a node and the map out of the window, release outside; Escape during one | follows outside, ends at the release, one undo step; no button stays down |
| mouse: a second button | left drag, press and release right, release left; the other way round | the first gesture ends once, the second one starts nothing |
| popups: click-away, pick | open toolbar and cell popups, click elsewhere; pick the first and last item, also by press-drag-release | closes, and the click does nothing more than natively; the right value, one undo step |
| drags: dropped, cancelled, into another window | the table "Drags by hand" in `verification.md`, with `XWinQtTest --services-child` | the lines given there |
| data: hierarchy drag and drop | drag one and three objects into another group, before and after an object; Escape in one | the new order as native, one undo step; Escape changes nothing |
| windows: cursors, tooltips | rest on each toolbar button and handle; move out and in again | text and place as native, goes away on moving; the cursor changes back |
| windows: modal dialogs | Preferences, About, an alert, a Gateway dialog; click and type into the window behind | the window behind gets nothing; the dialog stays in front |

### 5. The rest (about 75 minutes)

| Fills | Steps | Expected, and compare with native | Real input |
|---|---|---|---|
| file panels (no row; task 11) | steps 1 in "To check by hand" of `task-11.md`, with accented names in both forms | all airports appear; same bytes in the name | yes |
| data: files dropped from the desktop | from the Finder: OBJ and PNG on ObjView, PNG on XGrinder's window and Dock icon, a picture on WED | opens or converts as native, also with accents and spaces | yes |
| 3D preview | orbit, pan and zoom with all buttons and the wheel; texture editor: move a handle | as native | yes |
| trackpad (no row) | slow and fast two-finger scrolling, pinch, momentum | zoom in whole steps, about half as far as native, runs on with the momentum as native does. Made-up events are only part of it: a person should try it | yes |
| screenshots, both rows | start, document, library preview, 3D preview, texture editor, Gateway dialogs with nothing uploaded; font sizes 12, 14, 18 | nothing cut off, overlapping or blurred | clicks only |
| speed | pan a large airport along the same path at the same size, three times each | at most 20% slower than native | yes |
| screens: sleep and wake | display sleep with a document and the preview open, wake after a minute; first agree with Stefan, as the lock screen may need a password | drawing goes on, nothing changed | yes |
| hardened runtime (no row) | start the copies signed with it | start, open a package, quit with 0 | no |

At the end: preferences back, system log searched, only programs that this round started are stopped, table and this report filled in.

### What stays unverified on this Mac

| Row or part | Why |
|---|---|
| Shift+Cmd+Q as a shortcut | never sent, see step 3 |
| quit: at logout | would end all other programs. Only Stefan can do it, or it takes a second account or Mac |
| two screens with different scaling | one screen. A window at `QT_SCALE_FACTOR` 1.5 is not the same |
| `DEV=1` rows | no such build with Qt: too little disk space for the packages that it compiles |
| clean systems, Intel Macs, macOS 14.4 | none here |
| non-US layouts | only US International is set up. Another layout can be added if Stefan agrees; accents work without it |
| Developer ID signature, notarising | not part of this work |

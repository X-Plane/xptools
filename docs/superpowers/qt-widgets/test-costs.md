# What the tests of WED cost, and why their order matters

About `WEDQtTest` at 61a0bad1d, a Release build on Linux, alone on the computer and with the graphics card. No test and no source was changed for this. Prototypes were built, measured and taken back.

## Summary

- **Order (part A):** none of the three cases is a fault that a user can meet. Each time a test leaves something behind that the usual order hides. One test makes WED quit, and nothing may run after it.
- **Cost (part B):** 159 of 1031 s on Wayland and 149 of 886 s on X11 could go, about 15 and 17 %.

| | Wayland | X11 |
|---|---|---|
| Nothing that is checked goes, only waiting; tried here | 45 s | 47 s |
| The same, an estimate that wasn't tried | 30 s | 30 s |
| Rows or steps go, so step 4 of the plan has to come first (coverage, and breaking the code on purpose) | 83 s | 71 s |
| **All** | **159 s** | **149 s** |

- The five largest: rows of `listEdits` (34 / 27), the second in `WaitUntilOpened` (32 / 34), the second half of `oldWindowPrefsStay` (21 / 20), the limits of the MCP server (18 / 18, a change in `src/`), and `uploadTimeouts` side by side (12 / 12).
- These are sums of row times. `run_wed_tests.py` runs parts side by side, so the time one waits for it shrinks by less, and by how much wasn't measured.

## Done (2027-01-01)

Part A, and of part B what only waits. No row and no check is gone: the four rows of `uploadTimeouts` are four cases of one test now, and each says its name when it fails.

| Seconds, all rows | Wayland before | after | X11 before | after |
|---|---|---|---|---|
| `oldWindowPrefsStay` | 55.3 | 32.9 | 52.8 | 29.6 |
| `storedPlaceStays` | 26.6 | 18.4 | 28.6 | 19.9 |
| `uploadTimeouts` | 19.0 | 7.0 | 19.0 | 7.0 |
| `maximizedComesBack` | 13.6 | 3.6 | 13.4 | 3.0 |
| `escapeGoesToTheMap` | 20.7 | 10.7 | 19.3 | 9.1 |
| `hiddenPropertiesWait` | 3.7 | 0.4 | 3.7 | 0.4 |
| `fileCells` | 5.3 | 2.0 | 5.3 | 2.0 |
| `oldHierarchySplitterStays` | 3.5 | 2.6 | 3.5 | 2.5 |
| **All** | **147.7** | **77.6** | **145.6** | **73.5** |

- **Order:** `init` refuses what comes after the quit, and that test runs last wherever it is named. The log of `TestApp` is emptied before each test. `scaleChangeRealigns` clicks into the content. `menusAndCommands` says in its failure that it has to be the first one with menus; nothing else in that
  process makes any now, as `refusedArrowKeepsTheSelection` is gone.
- **Also found by other orders, and repaired:** `dialogEndsWithItsDocument` closes a document during an upload, and WED tells that when the user quits. So `openEndsRename` hung with a real alert and `commandsEndRename` counted one too many: `cleanup` hears it now. `captureIsLogicalSize` had the fault of A3.
- **Runs in other orders.** A piece is one start of the program.
  - Wayland, alphabetical: all 608 functions, in six pieces. No failure.
  - Wayland, reversed: the same. Only `commandsEndRename` failed, before its repair.
  - Both systems, both orders: the 516 functions of under 2.2 s in one piece. Only `captureIsLogicalSize` failed (X11, reversed), before its repair.
- **`WaitUntilOpened`** waits for the first frame and for the system, and then takes a second off the clock. The system is done, on Wayland, when a frame and three round trips have brought no other size or state; on X11, when the window manager has shown a window that is newer, as it takes one after the
  other. Windows and the Mac still wait a second. `oldWindowPrefsStay` waits in the same way after each new width, there 300 ms on Windows and the Mac.
- **Broken on purpose**, in `GUI_Window`, `WED_DocumentWindow`, `WED_PropertyPanel` and `curl_http`: ten faults in what is stored, and one in each of the other two.
  - The tests with the shorter waits fail for each of them on at least one system. Where the old tests ran with the same fault, the same rows failed (six of the ten on Wayland, and the one in the panel on both systems).
  - The faults: the first second lasts three, or doesn't count; panels change the stored size; the size cut to the screen is stored, or the place moved onto it, or the size of a maximized window; a splitter without its limit, or with the wrong one; the width of the panel, or the old position, instead of the stored splitter.
- **`hiddenPropertiesWait`** still selects 200 times. What it waited for was a frame on the screen each time. Now the window draws nothing meanwhile, and a timer that starts after the panel's own shows that this one is over.
- **Left as they are:** in `oldWindowPrefsStay` the 30 ms after each change of a panel and the 300 ms at the beginning, and the 300 ms in `storedPlaceStays`: they show that nothing comes. An event that proves it costs as much as the 30 ms.
- **Not done here:** candidate 2 (it changes `src/`), and B2, where rows or steps go; what is done of that is said there. `longest` in `TakePart` still has the old order.
- **Not checked:** Windows and the Mac, `SOFTWARE=1`, on X11 the functions of more than 2.2 s in another order, and on both systems what such a function leaves for one in another piece.

## Where the time goes

One run on each system; for functions of 5 s or more on Wayland the median of three. X11 was measured once.

| | Wayland | X11 |
|---|---|---|
| functions / rows | 587 / 2537 | 587 / 2537 |
| sum of the rows | 1031 s | 886 s |
| functions of 20 s or more | 6, with 251 s | 5, with 197 s |
| functions of 5 to 20 s | 36, with 365 s | 34, with 313 s |
| functions under 1 s | 408, with 125 s | 429, with 121 s |
| `NewDoc`, with the `Front` in it | 159 s | 74 s |
| `Front` alone, wherever it is called | 159 s | 57 s |
| fixed waits, read off the source | 218 s | not counted |

Most of the 218 s can't go: many of these waits show that nothing happens, for example that no late answer of the system changes a size, or that a second click does nothing.

## Part A: why the order matters (repaired)

Names on the command line run in the order given, first those of `WEDTests`, then those of `RunningWEDTests` in a process of their own. All sequences were run; "both" is Wayland and X11.

| Fails | Smallest sequence | On | What is left over | Can a user meet it? |
|---|---|---|---|---|
| `closeWithTree(floating)` | `closeByBoxShortcutAndQuit` `closeWithPanelFocused` `closeWithTree` | both | the preference `qt/document_panels`, with the hierarchy closed | The state yes, by design. The failure no. |
| `doubleClickFinishesShape` | `closeByBoxShortcutAndQuit` `doubleClickFinishesShape` | both | WED is quitting | no |
| `menusAndCommands`, "`!w.Bar()`" | `refusedArrowKeepsTheSelection` `menusAndCommands` | both | a menu in the application's menu bar | no |
| `menusAndCommands`, "sizes 4 and 1" | `appCommandsReachTheApplication` `menusAndCommands` | both | the log of the test's own `TestApp` | no |
| `scaleChangeRealigns` | `refusedArrowKeepsTheSelection` `scaleChangeRealigns`, or `menusAndCommands` `scaleChangeRealigns` | both | a menu bar, 23 pixels high | no |

### A1. Everything from `closeWithTree(floating)` on

By the alphabet `closeByBoxShortcutAndQuit` runs early. In the source it is the last one, "as WED quits". It really quits WED and sets `sQuitTested`. That has two effects on whatever runs after it:

1. **`cleanup` returns at once.** Documents stay open, dialogs and packages stay, and `qt/document_panels` isn't emptied.
   - `closeWithPanelFocused` closes the hierarchy in its rows "floating, ..." and "closed" (`Library::Place` does that), and WED stores the layout, as it should.
   - The next document opens with the hierarchy closed. `closeWithTree` calls `setFloating(true)` on it. A closed panel gets no window from that, and the test waits 5 s for one.
   - Shown by printing the state: before the call the hierarchy was hidden, and afterwards floating and still hidden.
   - Without the quit, and with only the emptying of that preference switched off, `closeWithPanelFocused:closed` `closeWithTree:floating` fails in the same way. With the quit, but with a complete `cleanup`, it passes.
   - `closedFoldersAreStored`, `commandsEndRename` and `coveredEditorSaves` failed in the run after the quit too, and passed with a complete `cleanup`.
2. **WED is quitting.** `QCoreApplication::exit` was called, so every nested event loop ends at once and no popup or dialog stays. With a complete `cleanup` one test of the next 50 still failed for this: `doubleClickFinishesShape`, as its popup menu is gone at once.

Without the quit there is no problem: the same 50 functions from `closeWithPanelFocused` to `dsfRoadNodesToText`, with the quit moved to the end, gave 435 passed and none failed.

**A user:** who closes the hierarchy, closes the document and opens another one finds the hierarchy closed there as well. That is meant so (one layout for each user, not for each document), and the button at the edge or Restore Frames brings it back. A closed panel has no title to drag, so nobody can make it float as the test does. Nobody can work on in a WED that has quit either.

**Fix, in the tests:**
- Let nothing run after `sQuitTested`: `init` fails with "WED has quit, this test has to be the last one". Then a wrong order says so in one line. Or `main` moves that name to the end of the list.
- A complete `cleanup` alone isn't enough, because of the second effect.

### A2. `menusAndCommands`

- It wants to see that a window has no menu bar before there is a menu. `refusedArrowKeepsTheSelection` has made one by then, and `GUI_Application` keeps menus until it ends, as WED needs it.
- At the end it compares all of `TestApp::log` with "can quit?". `appCommandsReachTheApplication` has left three lines there. This is the one that an alphabetical run meets.

**Fix, in the tests:** empty the log in `init`. For the menu bar either say in the test that it must be the first with menus (`QVERIFY2`), or move this one check to where the program has just started.

### A3. `scaleChangeRealigns`

The order that failed is any one in which a test with menus comes before it. Each new window then has a menu bar. The test clicks 10 pixels below the top of the window and so hits the bar, not the content.

**Fix, in the test:** before the first picture wait until the window is `ready` and its content has 400 x 300, then click that far below the top of the content. Tried after both tests, twice on each system: it passes. Waiting for the size alone wasn't enough on X11, where the content is 277 high for a moment while the window makes room for the bar.

## Part B: candidates, by gain

Gains in seconds, Wayland / X11. "Tried": a prototype ran once on each system and passed. Rows that would go were added up from the measurement.

### B1. Nothing that is checked goes (done, except 2)

**1. `WaitUntilOpened`: 32 / 34, tried**
- Where: `oldWindowPrefsStay` (21 rows, 13 / 15), `storedPlaceStays` (9 rows), `maximizedComesBack` (2 rows) and `oldHierarchySplitterStays`, together 19 / 19.
- It waits until the first frame is a second old, 41 times. Before that WED takes a new size for the system's doing (`GUI_Window::GLReshaped`).
- Instead: wait for the first frame and set the stored time back by a second. `ExposeDrawnAt` in the test reads that member already.
- The rule itself, with a real second, stays tested by `sizeToStoreWithPanel` ("while it is opening, and later").
- Risk: medium. A size that the system sends late would now count as the user's, so a slow computer could make these tests fail now and then. They are about what is stored in users' files, though their checks all stay. Run them 20 times under load first.

**2. The two limits of 10 s in the MCP server: about 18 / 18, not tried**
- Where: `mcpGestureWaitsForTheUser(not answered)`, 12.2 s, and `mcpLeavesDialogsToTheUser(Cancel)`, 10.3 s.
- Both sit out a constant: `JOB_START_TIMEOUT` in `WED_MCPServer.cpp`, and the limit of a gesture in `WED_MCPToolsMap.cpp`.
- Instead: let a test set them to 1 s, as `curl_http_get_file::set_timeouts` does. The box in the first test then closes after 3 s, not 12.
- Risk: low, but it changes `src/`, which the plan doesn't foresee for this task.

**3. `uploadTimeouts`, its four rows at the same time: about 12 / 12, not tried**
- They take 4, 7, 5 and 3 s and only wait for the network. Side by side they need as long as the longest, 7 s.
- Each needs a `FakeGateway` of its own, as `hold` is for the whole server. `uploadIsNotRedirected` makes a second one already.
- Risk: medium. It guards against an upload that is sent twice or never ends, so each check has to stay and name its case. Whether four at once disturb each other's times is open.

**4. `escapeGoesToTheMap`, two rows: 9.7 / 9.8, tried**
- "open name" and "open sign in the hierarchy" first wait 5 s for a focus that can't come, and only then set it: `in.HasFocus() || (tree.list->setFocus(), in.HasFocus())`.
- Instead: set the focus first. Risk: none seen.

**5. `fileCells`: 3.2 / 3.2, tried**
- It sits out the double click time of the system plus 50 ms, 11 times, so that two clicks don't count as one double click.
- Instead: `QApplication::setDoubleClickInterval(100)` for this test, set back at the end. Risk: low. A real double click in the test still has to come within 100 ms.

### B2. Rows or steps go

**6. `listEdits`, 88 of its 184 rows: 34 / 27**
- What it checks: 52 ways to end the edit of a choice, each for a "choice", a "road" and a "line", and 28 rows on how the keys arrive.
- In `WED_PropertyDelegate.qt.cpp` all three are the same `ChoiceBox`. What ends the edit (`ChoiceBox::eventFilter`, the delegate's `eventFilter`, `WED_EndCellEdit`) never asks for the kind. Only `SetChoices`, `SetEditor`, `GetEditor` and `ForModel` do.
- Stays: everything for "choice". For "road" and "line" one row for each result: "Down, Return", "Down, Ctrl+Return", "Ctrl+Return", "mouse", "Down, Escape", "no list, Down, end, save", "no list, Ctrl+Return", "no list, no choice, Ctrl+Return".
- What covers the rest: the row "choice, ..." of the same name.
- Risk: low to medium. If someone later gives lines a box of their own, their other ends are untested.
- Another way keeps all rows: one document for many of them. 216 ms of the 384 ms of a row on Wayland, and 118 of 295 on X11, are gone before the edit begins. At most 40 / 21 s, but then each row depends on what the one before has left.
- **Done (2027-01-01), 74 rows, not 88.** Seconds: Wayland 76.2 before, 45.8 after; X11 63.0 before, 38.0 after.
  - The code was broken in 15 ways, one at a time, on X11. 11 of them were noticed by rows that go, and each of these also by a row that stays: the "choice" of the same name, and for a set of several lines another "line". Some ran with the rows of only one of the two other kinds.
  - For a road and a line 7 more rows stay than planned, as the 8 didn't notice some of the breaks: "Down, F4", "Down, Alt+Tab", "Down, repeated Ctrl+Return, Escape", "no list, Down, end, drop", "no list, Down, Alt+Tab" and "no list, Ctrl+Tab". "Down, Alt+Return" stays for the Alt.
  - No row noticed it when the delegate no longer ignored the repeats of a held key. Something else stops them too.
  - Found on the way: "road, Down, Ctrl+Return" and "road, Down, Alt+Return" can't fail if "for all" is lost, as the next type is the one that the other road has already. "road, Ctrl+Return" and the lines do.

**7. `oldWindowPrefsStay`, the second half of 16 of its 21 rows: 21 / 20, tried, on top of candidate 1**
- The first half opens a file with the panel at the left, right, bottom, closed or floating, and checks what is saved at once and a moment later. That stays for all rows.
- The second half begins with `ShowAllPanels()`, so all rows go on from the same layout. Then come 19 changes of panels and, in 11 rows, three widths.
- What covers it: the same steps in the rows "left", "left, wide", "left, larger than the screen", "left, hardly any map and list" and "low", which keep both halves. Their loop also calls `ShowAllPanels` after "closed", "floating", "right" and "bottom".
- Risk: medium. It guards what older versions find in users' files, so by step 5 it goes only if the rows that stay fail for the same faults.

**8. `dragFromTheProperties`, one property of each kind: 7.6 / 7.6, tried**
- It drags on every property of a taxiway and a tower, in two directions, 0.3 s each. The table decides by the kind of a property, not by its name.
- What covers it: the first property of each kind in the same test. `gestureLeavesNothingBehind` also clicks and drags on all cells of a facade.
- Risk: low. Better take "can be edited" and "only one choice" into account too, which costs a little of the gain; the prototype went by the kind alone.

**9. `keysOpenLists`, 8 of its 20 rows: 7.1 / 6.0**
- Five keys for four kinds of lists. `WED_PropertyView::keyPressEvent` asks only `HasList`, one line for all kinds.
- Goes: "road" and "line" with Enter, Space, F4 and Alt+Down. What covers them: "choice" with the same keys. "road, Return" and "line, Return" stay, and all of "several", which has another editor.
- Risk: low.
- **Done (2027-01-01), 6 rows, not 8.** Seconds: Wayland 18.3 before, 13.0 after; X11 16.1 before, 11.2 after. "road, Space" and "line, Space" stay: Space doesn't come through `keyPressEvent`, and the break for it was never reached. For the others 7 breaks, each noticed by a row that stays.

**10. `setEdits`, 9 of its 13 "ramp" rows: 4.1 / 3.3**
- "Stored in another way" matters where the value is read and written, not where the edit ends.
- Stays: "ramp" with "Return", "Ctrl+Return", "tick, Return" and "tick, Ctrl+Return". What covers the rest: the row "zone, ..." of the same name.
- Risk: low.
- **Done (2027-01-01), 9 rows.** Seconds: Wayland 38.7 before, 34.5 after; X11 33.4 before, 29.7 after. 7 breaks were noticed by a "ramp" row that goes, and each of them by the "zone" row of the same name.

**11. `signEnds`, 9 of its 14 "and back" rows: 3.4 / 2.6**
- The popup is a `WED_PopupEditor`, the same as for several choices. "And back" only asks whether an unchanged sign is saved.
- Stays: "and back" for "Return", "Escape", "outside", "Ctrl+Return" and "Ctrl+Tab". What covers the rest: the same ends with a changed sign in `signEnds`, and `setEdits` "zone, <end>" without a tick.
- Risk: low to medium: `IsUntouched` has a line of its own for signs.
- **Done (2027-01-01), 7 rows, not 9.** Seconds: Wayland 11.5 before, 8.7 after; X11 9.6 before, 7.3 after. "Alt+Return, and back" stays: nothing else of a sign notices it if Alt doesn't copy an untouched one. "Tab, and back" stays too. 3 breaks were noticed by a row that goes, and each of them by one that stays.

**12. `rightPanels`, the loop over the panels in 4 of its 6 rows: about 3 / 3, not tried**
- Closed, floating and moved, each followed by Restore Frames, for four panels. At least 0.8 s for each row are fixed waits.
- What covers it: the same loop in "wide in the file" and "small". The other rows still check the layout at the opening.
- Risk: medium, the least certain of this list: the height of the properties comes from the file, and "low properties" has another one.
- **Overtaken:** the test has 3 rows now, and "wide in the file" and "small" are gone since ef4ec0d4e. So nothing covers the loop any more, and it stays.

**13. `hiddenPropertiesWait`, 20 selections for 100: 2.6 / 2.6, tried** (done in another way, with all 100)
- It selects something 100 times with the panel closed, and 100 times with it covered, and wants no refill. What covers it: the first 20 of each.
- Risk: low. How the panel puts off its filling wasn't read.

### Looked at, stays

- **Users' files and damaged files:** `failedSave` (14.8 / 7.5), `everyStepOfSaving`, `openedWithoutLibrary`, `damagedAgp`, `damagedDSF`, `dsfTextWrongOrder`, and `dsfBadNumbers` (26.4 / 13.0).
  - In `dsfBadNumbers` only the rows with "inf" are clearly double: "1e10" fails in the same comparison (`InRange`). Without them, except for one kind, it is 3.1 / 1.5 s. Not counted, as each number was once a crash or a damaged file.
  - The last three make a document for each row (up to 7.8 / 3.4 s for `dsfTextWrongOrder`). They could share one without losing a check. Not tried, not counted.
- **Undo:** `walkKeepsTheRest`, `treeDrops`, `treeDeletes`.
- **Faults that were there once, or an overlap that isn't shown:** `renameAsks` (35.6 / 33.2; with a real box and with an answer of the test, which is also how WED runs for an agent), `typedNameIsKept` and `typedValueIsKept`, `numbersAsTyped` (German and C), `ticksAreKept`, `textureDragIsInterrupted`, `searchTableWithAllSelected`.
- **The wait is the test:** `stillWindowDrawsNothing`, `gatewayImportClickTwice` and `gatewayExportClickTwice`, `dragOpensFolder`, `panelsStayInTheSession`, and the other waits in `storedPlaceStays`.
- **`treeDragsWithARealMouse`** (14.3, only on Wayland): the only test there with a real drag.
- **`missingFileIsAdded`** (12.9 / 12.5): WED looks for a missing file once a second, and six rows wait 1.5 s for it. An attempt to wait for the line in the log failed, as reading the log also empties it. At most 3 s.
- **`escapeInPanel` in `XWinQtTest`** and `escapeGoesToTheMap`: the first has plain Qt widgets, the second WED's own editors, and those are what can swallow the key.

## What should be done first

1. `init` refuses to run after the quit, and the two small fixes of A2 and A3. Before the file is split, as that may change the order.
2. Candidates 4, 5 and 13: a few lines, hardly any risk, 15 s on each system.
3. Candidate 1, after a run under load.
4. Candidate 6, then 9, 10 and 11, which rest on the same argument, with the proof of step 4.
5. The others as wanted. Candidate 2 needs a decision, as it changes `src/`.
6. Afterwards measure again and correct the list `longest` in `TakePart`, else the parts are no longer equally long.

## What wasn't checked

- **Coverage.** No measurement with gcov, and no code was broken on purpose. That the rows of B2 are covered comes from reading the code.
- **`Front` on Wayland**, 159 s against 57 s on X11: measured since, see below.
- **Other orders.** Only the alphabetical one: all of `WEDTests`, and of `RunningWEDTests` the first 95 functions, in two runs. Other dependencies can be hidden behind these. On X11 only the sequences of the table were run. A whole alphabetical run with the quit at the end wasn't done.
- **`XWinQtTest`:** only its list of names was compared, and `escapeInPanel` read. Its overlap with the tests of panels and layouts here is open. The 30 functions of `WEDTests`, the nearest to it, take 13.5 / 13.0 s in all.
- **Functions under 3 s**, except where a wait stood out.
- **Windows and the Mac:** nothing was run there. On the Mac the double click time and the waits for the system matter more.
- **Load:** each prototype ran once, on a quiet computer.

## Afterwards: why `Front` takes 46 ms on Wayland

Measured at bfc8562cf with 312 calls in 20 functions, KWin 6.8.4 and an NVIDIA card. They take 57 ms on average, more than the 46 of a full run, as `failedSave` and others with several documents are among them. The stack was looked at every 0.5 ms.

| ms per call | Wayland | X11 |
|---|---|---|
| asleep in `swapBuffers`, until the system has taken the last frame | 39.9 | 8.9 |
| graphics driver, without that | 5.4 | 2.5 |
| Qt draws the widgets | 7.0 | 5.1 |
| WED draws the map and what else is in OpenGL | 1.0 | 0.8 |
| the 10 ms steps of `qWaitFor` | 1.3 | 0.9 |
| WED's own work when it becomes active | 0.4 | 0.3 |
| waiting for KWin in the round trip | 0.3 | - |
| the rest | 2.3 | 2.4 |
| **all** | **57.5** | **20.9** |

- **On X11** the first row is all the time in `swapBuffers`. Most of these calls return at once, and a quarter wait 4 to 16 ms.
- **The cause:** 310 of the 312 calls are for a document that has just opened, and its first frames are drawn in there. Every call waits, 3.3 times on average, mostly 10 to 16 ms: a screen of 60 Hz. With the swap interval of 0 the same calls took 19 ms on Wayland and 14 on X11.
- **Not the cause:** the answer of KWin. In a log of the protocol the keyboard came 1 to 5 ms after the first picture in most calls, usually before the test had asked for it. So no token, no focus stealing prevention and no animation.
- **Users:** an open document that is brought to the front is active in WED 1 ms after the system says so, and drawn 8 ms later, at most 19 (X11: 4 and 5). There is nothing to repair in WED.
- **Repaired in the test:** `Front` drew one more frame at its end. On Wayland it now does so only if the document hasn't drawn since `Front` began. 12 to 14 ms for each call, so 41 to 48 s in the sum of all rows of a full run; that is computed, not run, and nothing was measured with `SOFTWARE=1` or side by side.
- **Open:** a screen of 240 Hz for the tests (`kscreen-doctor output.1.addCustomMode`) saves far more: the 20 functions took 17.6 s instead of 34.8 on Wayland and 13.8 instead of 20.7 on X11. Not done, as it changes the timing of every test, and whether it works
  with `SOFTWARE=1` wasn't tried.

## Left for later

- The list `longest` in `TakePart` (`WEDQtTest.cpp`) has times from before the 96 rows went. Parts may end less evenly; nothing else depends on it.
- `rightPanels`, item 12 above: its loop stays, as the rows that were to cover it are gone. Nor were the second half of `oldWindowPrefsStay` and `dragFromTheProperties` made cheaper.
- On the Mac nobody has dragged tabbed or grouped floating panels, panels on a second screen or in full screen right after a document opened (decision 476).

# Verification of the Qt port

The checklist from the design's "Verification" section, one row per item, plus the automatic checks. MCP input enters above the
layer being replaced, so the manual items are checked by hand, or with input that the window system delivers.

A cell is **pass**, **fail** or **unverified**, followed by the commit and how it was checked, or **not applicable**. Partly checked is not a pass: write
what is missing. Each machine edits only its own columns and merges before it pushes.

The mouse, popups, drags, keyboard, windows (close boxes), quit and save groups must be verified on every platform before the native
code is deleted.

**System keys on a Mac:** never send them to a program under test, and not from inside its process either. AppKit looks for a key in the whole
menu bar, and the Apple menu is part of that. If the program's own item is disabled, the system's item takes the key. On 2026-12-24 a test asked for
a logout in this way, probably with Shift+Cmd+Q, which is also WED's "Make Regular Poly".

- Not to be sent: Shift+Cmd+Q, Option+Shift+Cmd+Q, Ctrl+Cmd+Q, Option+Cmd+Escape, Cmd+Tab, Cmd+Space, Cmd+H, Option+Cmd+H, Shift+Cmd+3 to 5.
  Compare any other key with the Apple menu and the system's shortcuts first.
- Cmd+Q only to a program that was started for the test, and only while it is in front.
- `XWinQtTest` and `WEDQtTest` may send Shift+Cmd+Q: QTest gives keys to Qt's own event handling and makes no AppKit event (Qt 6.12.1, by reading
  `qtestkeyboard.h` and `qt_handleKeyEvent` in `qwindowsysteminterface.cpp`).

| Group | Check | Linux Wayland | Linux X11 | Windows | macOS |
|---|---|---|---|---|---|
| mouse | all buttons | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, the same as native. Left, Shift, Cmd and Ctrl+click, right and middle on the map; double, right and middle click in the hierarchy; right and middle in the library |
| mouse | wheel and horizontal scroll | **unverified** | **unverified** | **unverified** | **fail**, d73ce43ce, fix under way: real wheel events, made-up trackpad events. One event counts as at most one step, however many lines it has: 3 x 5 lines zoom 3 steps, native 15; a trackpad scrolls about a sixth as far. Direction, single steps, zoom at the pointer and a sideways wheel on the map are right. Not tested: sideways over a table. Numbers in `reports/task-16.md` |
| mouse | drags that leave the window | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the same as native. Node, marquee and map, released outside, out and back, Escape |
| mouse | a second button during a drag | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the same as native |
| popups | dismissed by click-away | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the same as native. Cell, toolbar and library filter; also menus |
| popups | dismissed by Escape | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the same as native |
| popups | pick an item | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times. The item under the pointer is the one that is set, also the first and the last, in one undo step; press-drag-release on the toolbar. Two differences from native, in place and arrow keys: `reports/task-16.md` |
| drags | dropped | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the line of the table below |
| drags | cancelled | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times, the line of the table below; also Escape over the other program and a drop outside |
| drags | into another window | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce, with one accepted difference (`decisions.md`, 12): real input, 3 times. `text-target` prints `enter over drop`, but the source prints `result 0` and not 1 |
| data | hierarchy drag and drop | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real input, 3 times (native once): the same order as native, one undo step. One and three objects, into a group, before, after, Escape, released outside |
| data | files dropped from the desktop | **unverified** | **unverified** | **unverified** | **unverified**, d73ce43ce, partly checked: ObjView opens an OBJ from the Finder with and without Cmd, 3 times each; Escape does nothing. Missing: XGrinder (the drags did not arrive, also not in ObjView as a control), WED, names with accents, and native: its ObjView did not open the file in the only drag that got through |
| data | copy and paste with other apps | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real keys, 3 times, both ways and with cut, the same as native. Plain text, accents, two lines, Japanese, an emoji. The other side was `pbcopy` and `pbpaste` |
| data | copy and paste inside modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**: comes with the dialogs in part B |
| keyboard | every menu shortcut | **unverified** | **unverified** | **unverified** | **unverified**, d73ce43ce, partly tested with real keys: 37 commands act once and 20 disabled ones do nothing, the same as native. Missing: Cmd+Q, W, N, O, B, Shift+Cmd+V (part B), Shift+Cmd+/ and Shift+Cmd+Q (not sent, see above) |
| keyboard | typing in cells: non-US layouts and accents | **unverified** | **unverified** | **unverified** | **unverified**, d73ce43ce, partly checked: accents work with Option+E, Option+U and the dead keys of US International (native loses them); Shift, digits, symbols, Tab, Return and Escape as native. Missing: other layouts, none is set up |
| keyboard | arrows, comma and period in the 3D preview | **unverified** | **unverified** | **unverified** | **unverified**, d73ce43ce, partly checked with real keys: held 0.5 s, 3 times, the camera moves as far as native and stops; Shift and Cmd+arrow taps too. Missing: held with Shift, another window coming to the front while a key is held, Ctrl+arrow (a system key) |
| windows | tooltips | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real pointer on two tool buttons, 3 times. The right text, gone when the pointer moves away. It stands beside the pointer, native below it; native showed only one of the two |
| windows | cursors | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: real pointer, looked at. Double arrow on the splitters (native has the one with a bar), arrow elsewhere as native |
| windows | modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**: the modal ones (Validate, Gateway, Metadata, apt.dat import) come in part B. Preferences and About are not modal, so they say nothing about this |
| windows | close boxes | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| windows | two documents open | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, from the menu | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, from the Dock or taskbar | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, at logout | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: not tried on purpose, a logout would end the other programs on the test machine |
| screens | two screens with different scaling | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: one screen only |
| screens | screen sleep and wake | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| save | save, close and reopen; nothing changed or lost | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input. Over MCP only, 4950c4d71, 4 cycles: position and size stay, no object lost, same file as native except the position of the 3D preview |
| DEV | the whole list in a `DEV=1` build without asserts | **unverified** | **unverified** | **unverified** | **unverified**: no `DEV=1` build with Qt, too little disk space for it |
| automatic | XWinQtTest, Release, scale 1 | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 484 passed, 0 failed, 10 skipped (9 need a real drag; also through `ctest`) |
| automatic | XWinQtTest, Release, scale 1.5 | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 484 passed, 0 failed, 10 skipped, `QT_SCALE_FACTOR=1.5`; the same with 2 |
| automatic | WEDQtTest, Release, scale 1 | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 36 passed, 0 failed, 7 skipped (4 are for Linux, 2 need a real drag) |
| automatic | WEDQtTest, Release, scale 1.5 | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 36 passed, 0 failed, 7 skipped, `QT_SCALE_FACTOR=1.5`; the same with 2 |
| automatic | XWinQtTest and WEDQtTest, `DEV=1`, no asserts | **unverified** | **unverified** | **unverified** | **unverified**: no `DEV=1` build with Qt, too little disk space for it |
| automatic | MCP `test_phase1-3.py` | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 15, 12 and 10 passed, 0 failed |
| parity | `test_parity.py` against the Windows and Mac baselines | **unverified** | **unverified** | **unverified** | **pass**, 87f7e651f: 0 differences from `baseline/mac`, apart from the place of the 3D preview, which is not counted. From `baseline/win` 4, the same 4 as between native Mac and native Windows |
| systems | clean systems | **unverified** | **unverified** | **unverified** | **unverified**: no clean Mac |
| systems | desktops: KDE | **unverified** | **unverified** | **unverified** | **not applicable** |
| systems | desktops: GNOME (Linux only) | **unverified** | **unverified** | **unverified** | **not applicable** |
| systems | graphics: Mesa (Linux only) | **unverified** | **unverified** | **unverified** | **not applicable** |
| systems | graphics: NVIDIA | **unverified** | **unverified** | **unverified** | **not applicable** |
| screenshots | start, document, library preview, 3D preview, texture editor | **unverified** | **unverified** | **unverified** | **pass**, d73ce43ce: next to native at 2x, font size 12. Nothing cut off or blurred; Qt is sharper, because native draws at half the resolution |
| screenshots | Gateway dialogs | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| speed | panning a large airport, at most 20% slower than native | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |

## Drags by hand

Start `XWinQtTest --services-child source` and `XWinQtTest --services-child <target>` in two terminals. Press at about 100,100 in the
source window, drag, release. Then end the input of both (Windows: Ctrl+Z, Return; Mac and Linux: Ctrl+D). The last line of each must be:

| Drag | target | source | target prints |
|---|---|---|---|
| drop in the source window | target | down enter over drop result 1 down end up | nothing |
| Escape in the source window, then release | target | down enter over leave result 0 down end up | nothing |
| drop on the other window | target | down enter over leave result 0 down end up | enter over leave |
| drop on the other window | text-target | down enter over leave result 1 down end up | enter over drop |

These lines are from Wayland; elsewhere the order of `leave` and `result` could differ. What counts is the result and exactly one `up`.

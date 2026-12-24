# Verification of the Qt port

The checklist from the design's "Verification" section, one row per item, plus the automatic checks. MCP input enters above the
layer being replaced, so the manual items are checked by hand, or with input that the window system delivers.

A cell is **pass**, **fail** or **unverified**, followed by the commit and how it was checked, or **not applicable**. Partly checked is not a pass: write
what is missing. Each machine edits only its own columns and merges before it pushes.

The native code may not be deleted while anything in the spec's mouse-gesture, keyboard and shortcut, close and quit, or save groups is
unverified on any platform. In this table that is at least mouse, popups, drags, keyboard, close boxes, quit and save.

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
| mouse | all buttons | **unverified** | **unverified** | **pass**, 385e061fa: left, middle, right, plain and with modifier keys, real input next to native: same result on map, lists, toolbar and properties | **unverified**: waits for the full round, which needs real input |
| mouse | wheel and horizontal scroll | **unverified** | **unverified** | **pass**, 385e061fa: zoom, 3D preview and lists as native. A sideways wheel also scrolls the library list, native ignores it. Input was generated, not from a tilt wheel or touchpad | **unverified**: waits for the full round, which needs real input |
| mouse | drags that leave the window | **unverified** | **unverified** | **pass**, 385e061fa: object, marquee and hierarchy row, released outside: ends cleanly, one undo step, as native | **unverified**: waits for the full round, which needs real input |
| mouse | a second button during a drag | **unverified** | **unverified** | **pass**, 385e061fa: right and middle click during a left drag, and the reverse: as native, nothing sticks | **unverified**: waits for the full round, which needs real input |
| popups | dismissed by click-away | **unverified** | **unverified** | **pass**, 385e061fa: left and right click outside close it, the document is unchanged | **unverified**: waits for the full round, which needs real input |
| popups | dismissed by Escape | **unverified** | **unverified** | **pass**, 385e061fa: closes, the document is unchanged | **unverified**: waits for the full round, which needs real input |
| popups | pick an item | **unverified** | **unverified** | **pass**, 385e061fa: click, and press-drag-release: value changes, one undo step | **unverified**: waits for the full round, which needs real input |
| drags | dropped | **unverified** | **unverified** | **pass**, 385e061fa: the table below by hand, 2 rounds, exact lines; hierarchy drops as native | **unverified**: waits for the full round, which needs real input |
| drags | cancelled | **unverified** | **unverified** | **pass**, 385e061fa: Escape and drops outside, 2 rounds: exact lines, nothing changed | **unverified**: waits for the full round, which needs real input |
| drags | into another window | **unverified** | **unverified** | **pass**, 385e061fa: both targets of the table; Explorer, another program and a second WED: nothing changed in either | **unverified**: waits for the full round, which needs real input |
| data | hierarchy drag and drop | **unverified** | **unverified** | **pass**, 385e061fa: reorder, into and out of a group, three rows at once, autoscroll, Escape: as native, one undo step each | **unverified**: waits for the full round, which needs real input |
| data | files dropped from the desktop | **unverified** | **unverified** | **pass**, 385e061fa: png, txt and apt.dat from Explorer on map and hierarchy: refused as in native, nothing changed | **unverified**: waits for the full round, which needs real input |
| data | copy and paste with other apps | **unverified** | **unverified** | **pass**, 385e061fa: both directions, with German, Greek and Japanese text and the euro sign | **unverified**: waits for the full round, which needs real input |
| data | copy and paste inside modal dialogs | **unverified** | **unverified** | **pass**, 385e061fa: Comments field of the Gateway export dialog: copy, cut, paste, as native | **unverified**: waits for the full round, which needs real input |
| keyboard | every menu shortcut | **unverified** | **unverified** | **pass**, 385e061fa: all 48 with real keys and different selections, same result as native | **unverified**: waits for the full round, which needs real input |
| keyboard | typing in cells: non-US layouts and accents | **unverified** | **unverified** | **unverified**, 385e061fa: accents, AltGr and dead keys are right with US International. Missing: a non-US layout and an input method, neither is installed | **unverified**: waits for the full round, which needs real input; it also has only a US International layout |
| keyboard | arrows, comma and period in the 3D preview | **unverified** | **unverified** | **pass**, 385e061fa: also held, with Shift and Ctrl, and across a window switch: camera as native | **unverified**: waits for the full round, which needs real input |
| windows | tooltips | **unverified** | **unverified** | **pass**, 385e061fa: same texts and places as native; dark instead of yellow | **unverified**: waits for the full round, which needs real input |
| windows | cursors | **unverified** | **unverified** | **pass**, 385e061fa: same shapes as native over map, splitters and column headers | **unverified**: waits for the full round, which needs real input |
| windows | modal dialogs | **unverified** | **unverified** | **pass**, 385e061fa: alerts, save question, file pickers and Gateway dialogs; the document behind can't be used or closed. Nothing was uploaded | **unverified**: waits for the full round, which needs real input |
| windows | close boxes | **unverified** | **unverified** | **pass**, 385e061fa: close box, menu and Alt+F4, each with Save, Discard and Cancel. Known, accepted limitation: during a hierarchy drag, `SC_CLOSE` is lost while another program is stuck in its own drag; nothing is lost, and the next Alt+F4 asks (`reports/task-15.md`) | **unverified**: waits for the full round, which needs real input |
| windows | two documents open | **unverified** | **unverified** | **pass**, 385e061fa: an edit in each, a drag from one to the other, saving and closing one while the other stays open: as native | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, from the menu | **unverified** | **unverified** | **pass**, 385e061fa: all combinations of Save, Discard and Cancel: right files, exit code 0 | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, from the Dock or taskbar | **unverified** | **unverified** | **unverified**, 385e061fa: only with `SC_CLOSE` posted to all windows at once. One document asks, the other stays open, nothing lost (native crashes). Missing: "Close all windows" in the real taskbar | **unverified**: waits for the full round, which needs real input |
| quit | two unsaved documents, at logout | **unverified** | **unverified** | **unverified**: not tried, a logout would end the other programs on the test machine | **unverified**, 4950c4d71: not tried on purpose, a logout would end the other programs on the test machine |
| screens | two screens with different scaling | **unverified** | **unverified** | **unverified**: one screen only, at 100% | **unverified**, 4950c4d71: one screen only |
| screens | screen sleep and wake | **unverified** | **unverified** | **unverified**: not tried, waking up can lock the session, so it needs someone at the machine | **unverified**: waits for the full round, which needs real input |
| save | save, close and reopen; nothing changed or lost | **unverified** | **unverified** | **pass**, 11aecf213: position, size and splitters stay over 3 cycles, at 1 and `QT_SCALE_FACTOR=1.5`; also stored off screen, over an edge, 2560 and 7680 wide: all panes visible, the file keeps its values until the user moves or resizes. Edits by hand, save, reopen, and opening each other's files (385e061fa): nothing lost. As in native, text in a cell that is still open isn't saved, and a maximised window reopens as a large normal one | **unverified**: waits for the full round, which needs real input. Over MCP only, 4950c4d71, 4 cycles: position and size stay, no object lost, same file as native except the position of the 3D preview |
| DEV | the whole list in a `DEV=1` build without asserts | **unverified** | **unverified** | **unverified**: the list was only done in Release | **unverified**: no `DEV=1` build with Qt, too little disk space for it |
| automatic | XWinQtTest, Release, scale 1 | **unverified** | **unverified** | **pass**, 11aecf213: 481 passed, 0 failed, 9 skipped (all need a real drag; those of the table below were done by hand) | **pass**, 87f7e651f: 484 passed, 0 failed, 10 skipped (9 need a real drag; also through `ctest`) |
| automatic | XWinQtTest, Release, scale 1.5 | **unverified** | **unverified** | **pass**, 11aecf213: 481 passed, 0 failed, 9 skipped, `QT_SCALE_FACTOR=1.5` | **pass**, 87f7e651f: 484 passed, 0 failed, 10 skipped, `QT_SCALE_FACTOR=1.5`; the same with 2 |
| automatic | WEDQtTest, Release, scale 1 | **unverified** | **unverified** | **pass**, 11aecf213: 49 passed, 0 failed, 7 skipped (4 are for Linux, 2 need a real drag, 1 is for Wayland) | **pass**, 87f7e651f: 36 passed, 0 failed, 7 skipped (4 are for Linux, 2 need a real drag) |
| automatic | WEDQtTest, Release, scale 1.5 | **unverified** | **unverified** | **pass**, 11aecf213: 49 passed, 0 failed, 7 skipped, `QT_SCALE_FACTOR=1.5` | **pass**, 87f7e651f: 36 passed, 0 failed, 7 skipped, `QT_SCALE_FACTOR=1.5`; the same with 2 |
| automatic | XWinQtTest and WEDQtTest, `DEV=1`, no asserts | **unverified** | **unverified** | **fail**, 7b0a5751b: XWinQtTest passes. WEDQtTest stops on an assertion at `WED_PropertyHelper.cpp:565`, shared code, native Debug stops there too (punch list). With a local patch 33 passed, 0 failed | **unverified**: no `DEV=1` build with Qt, too little disk space for it |
| automatic | MCP `test_phase1-3.py` | **unverified** | **unverified** | **pass**, 11aecf213: 15, 12 and 10 passed, 0 failed, at 1 and 1.5 | **pass**, 87f7e651f: 15, 12 and 10 passed, 0 failed |
| parity | `test_parity.py` against the Windows and Mac baselines | **unverified** | **unverified** | **pass**, 11aecf213: 0 differences from `baseline/win`, at 1 and 1.5. From `baseline/mac` 4, the same 4 as between native Windows and native Mac | **pass**, 87f7e651f: 0 differences from `baseline/mac`, apart from the place of the 3D preview, which is not counted. From `baseline/win` 4, the same 4 as between native Mac and native Windows |
| systems | clean systems | **unverified** | **unverified** | **unverified**: no clean Windows system | **unverified**: no clean Mac |
| systems | desktops: KDE | **unverified** | **unverified** | **not applicable** | **not applicable** |
| systems | desktops: GNOME (Linux only) | **unverified** | **unverified** | **not applicable** | **not applicable** |
| systems | graphics: Mesa (Linux only) | **unverified** | **unverified** | **not applicable** | **not applicable** |
| systems | graphics: NVIDIA | **unverified** | **unverified** | **pass**, 385e061fa: whole round on a GeForce RTX 5060, OpenGL 4.6, driver 610.88 | **not applicable** |
| screenshots | start, document, library preview, 3D preview, texture editor | **unverified** | **unverified** | **pass**, 11aecf213: next to native: same content. Title bar, menus and popups are dark, the menu bar is higher (all but the texture editor on 385e061fa) | **unverified**: waits for the full round, which needs real input |
| screenshots | Gateway dialogs | **unverified** | **unverified** | **pass**, 11aecf213: export (385e061fa), import and metadata next to native: same content, dark title bar. Nothing was uploaded | **unverified**: waits for the full round, which needs real input |
| speed | panning a large airport, at most 20% slower than native | **unverified** | **unverified** | **pass**, 385e061fa: 2500 facades and 2500 polygons, 360 steps each: median 133 ms in both, mean 165 to 168 ms | **unverified**: waits for the full round, which needs real input |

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

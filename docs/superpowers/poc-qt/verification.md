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
| mouse | all buttons | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| mouse | wheel and horizontal scroll | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| mouse | drags that leave the window | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| mouse | a second button during a drag | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| popups | dismissed by click-away | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| popups | dismissed by Escape | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| popups | pick an item | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| drags | dropped | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| drags | cancelled | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| drags | into another window | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| data | hierarchy drag and drop | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| data | files dropped from the desktop | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| data | copy and paste with other apps | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| data | copy and paste inside modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| keyboard | every menu shortcut | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| keyboard | typing in cells: non-US layouts and accents | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input; it also has only a US International layout |
| keyboard | arrows, comma and period in the 3D preview | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| windows | tooltips | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| windows | cursors | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
| windows | modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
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
| screenshots | start, document, library preview, 3D preview, texture editor | **unverified** | **unverified** | **unverified** | **unverified**: waits for the full round, which needs real input |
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

# Verification of the Qt port

The checklist from the design's "Verification" section, one row per item, plus the automatic checks. MCP input enters above the
layer being replaced, so the manual items are checked by hand, or with input that the window system delivers.

A cell is **pass**, **fail** or **unverified**, followed by the commit and how it was checked. Partly checked is not a pass: write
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
| mouse | all buttons | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| mouse | wheel and horizontal scroll | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| mouse | drags that leave the window | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| mouse | a second button during a drag | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| popups | dismissed by click-away | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| popups | dismissed by Escape | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| popups | pick an item | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| drags | dropped | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| drags | cancelled | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| drags | into another window | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| data | hierarchy drag and drop | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| data | files dropped from the desktop | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| data | copy and paste with other apps | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| data | copy and paste inside modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| keyboard | every menu shortcut | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| keyboard | typing in cells: non-US layouts and accents | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine; it also has only a US International layout |
| keyboard | arrows, comma and period in the 3D preview | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| windows | tooltips | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| windows | cursors | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| windows | modal dialogs | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| windows | close boxes | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| windows | two documents open | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| quit | two unsaved documents, from the menu | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| quit | two unsaved documents, from the Dock or taskbar | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| quit | two unsaved documents, at logout | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: not tried on purpose, a logout would end the other programs on the test machine |
| screens | two screens with different scaling | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: one screen only |
| screens | screen sleep and wake | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| save | save, close and reopen; nothing changed or lost | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine. Over MCP only, 4 cycles: position and size stay, no object lost, same file as native except the position of the 3D preview |
| DEV | the whole list in a `DEV=1` build without asserts | **unverified** | **unverified** | **unverified** | **unverified**: no `DEV=1` build with Qt made |
| automatic | XWinQtTest, Release, scale 1 | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| automatic | XWinQtTest, Release, scale 1.5 | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| automatic | WEDQtTest, Release, scale 1 | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| automatic | WEDQtTest, Release, scale 1.5 | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| automatic | XWinQtTest and WEDQtTest, `DEV=1`, no asserts | **unverified** | **unverified** | **unverified** | **unverified**: no `DEV=1` build with Qt made |
| automatic | MCP `test_phase1-3.py` | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| parity | `test_parity.py` against the Windows and Mac baselines | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| systems | clean systems | **unverified** | **unverified** | **unverified** | **unverified**: no clean Mac |
| systems | desktops: KDE | **unverified** | **unverified** | **unverified** | **unverified**: not a check for macOS |
| systems | desktops: GNOME (Linux only) | **unverified** | **unverified** | **unverified** | **unverified**: not a check for macOS |
| systems | graphics: Mesa (Linux only) | **unverified** | **unverified** | **unverified** | **unverified**: not a check for macOS |
| systems | graphics: NVIDIA | **unverified** | **unverified** | **unverified** | **unverified**: not a check for macOS |
| screenshots | start, document, library preview, 3D preview, texture editor | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| screenshots | Gateway dialogs | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |
| speed | panning a large airport, at most 20% slower than native | **unverified** | **unverified** | **unverified** | **unverified**, 4950c4d71: waiting: logout dialog open on the test machine |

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

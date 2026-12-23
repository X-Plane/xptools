# Verification of the Qt port

The checklist from the design's "Verification" section. MCP input enters above the layer being replaced, so these are
checked by hand or with real Qt events. Fill in a cell with `pass` or `fail`, the commit and how it was checked.
An empty cell means **not verified**.

| Group | Check | Windows | macOS | Linux Wayland | Linux X11 |
|---|---|---|---|---|---|
| mouse | all buttons, wheel, horizontal scroll | | | | |
| mouse | drags that leave the window; a second button during a drag | | | | |
| popups | dismissed by click-away, Escape and pick | | | | |
| drags | dropped, cancelled, and into another window | | | | |
| data | hierarchy drag and drop; files dropped from the desktop | | | | |
| data | copy and paste with other apps, and inside modal dialogs | | | | |
| keyboard | every menu shortcut | | | | |
| keyboard | typing in cells with non-US layouts and accents | | | | |
| keyboard | arrows, comma and period in the 3D preview | | | | |
| windows | tooltips, cursors, modal dialogs, close boxes | | | | |
| quit | two unsaved documents: from the menu, the Dock and logout | | | | |
| windows | two documents open | | | | |
| screens | two screens with different scaling; sleep and wake | | | | |
| save | save, close and reopen; nothing changed or lost | | | | |
| DEV | the whole list in a DEV build without asserts | | | | |

The mouse, keyboard, quit and save groups must be verified on every platform before the native code is deleted.

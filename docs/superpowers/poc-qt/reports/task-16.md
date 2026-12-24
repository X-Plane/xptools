# Task 16: macOS

Round 1, 2026-12-24, macOS 27.2 on Apple silicon, one Retina screen. **Not finished: no row of the table is verified on macOS yet.**
Everything was built from 4950c4d71 (Release, Ninja, Qt from the Conan cache) and compared with a native Release build. Only the fix
below is newer.

A logout was waiting on the test machine, with two dialogs open. A stray key or click could have logged the user out, so nothing was allowed
that sends input or brings a window to the front: no test programs, no MCP tests, no parity, no real mouse or keyboard.
The logout came from an earlier test; see "Shift+Cmd+Q".

## Table

44 rows: 0 pass, 0 fail, 44 unverified.

| Reason | Rows |
|---|---|
| waiting for the logout to be cancelled (typing also needs other keyboard layouts) | 35 |
| no `DEV=1` build with Qt | 2 |
| not a check for macOS (KDE, GNOME, Mesa, NVIDIA) | 4 |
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

## Still to do, once input is allowed

1. The gate of Task 18: mouse, popups, drags, keyboard and shortcuts, close boxes, quit, save. All with real input.
2. `XWinQtTest`, `ctest`, `WEDQtTest`, `test_phase1-3.py`, parity against `baseline/mac`.
3. The checks by hand of tasks 8, 9, 11 and 13: real Return and Escape in "Save changes?", refused Cmd+arrow in the 3D preview, Finder drops on ObjView and
   XGrinder, file panels with accented names, Globe+E, Cmd+Q and quitting from the Dock, trackpad scrolling.
4. Start with the hardened runtime, screenshots, panning speed, a `DEV=1` build. Conan has Qt for that in its cache, but compiles many other packages.

# Task 5: keyboard mapping and key state

Done on Windows 11 (VS 2026 with the v143 toolset), 2026-12-23.

## What was done

- **Step 1, tests.** `test/qt/test_keys.cpp`: the table of the plan and rows for the other keys, the three tracker tests of the
  plan, and these: repeated events, release at another widget, two keys with one `GUI_VK_*`, Shift pressed or released while
  a key is down, events never held back, a real `QAction` shortcut, live modifiers, and on Windows every key of the native
  `gui_Key_Map` as a window message through Qt's own keyboard code.
- **Failing first:** `error LNK2019` for `XQt_MapKey`, `XQt_MapModifiers`, `XQt_LiveModifiers`, `XQtKeyTracker::Get` and
  `XQtKeyTracker::IsDown`, then `fatal error LNK1120: 5 unresolved externals`. The tests for modifiers in the middle of
  their own event came later, together with that code; without the correction four of them fail.
- **Step 2, implementation.** `src/UI/XQtKeys.qt.h/.cpp`. `XQt_Init` makes the tracker, so that it sees every press.
- **Results** of `ctest --test-dir <dir> -C <config> -R XWinQtTest --output-on-failure -V`:

| Build | `XWINQT_EXPECT_PLATFORM` | `AppTests` | `KeyTests` |
|---|---|---|---|
| Release, Debug | `windows` | 18 passed | 106 passed |
| Release, Debug | not set | 17 passed, 1 skipped | 106 passed |

  No failures. QtTest counts its own start and end, and each table row. Release also passed 15 times in a row.
- **Native build:** WED Release builds in a separate folder. No file that native targets compile was changed.

## Modifiers while their own event is handled

Asked for by Task 6. Seen on Windows with real key input, inside `KeyPress` and `KeyRelease` of Shift and Control:

| | `queryKeyboardModifiers()` | `keyboardModifiers()` | `XQt_LiveModifiers()` |
|---|---|---|---|
| press | new state | **old state** | new state |
| release | new state | **old state** | new state |

- Windows would not need a correction. For Wayland, where the compositor sends the modifiers after the key, the tracker applies
  the event itself until the system reports a change, for at most one second, or until the app is deactivated. So a lost
  release leaves nothing stuck.
- Both Shift keys: releasing one keeps Shift if the tracker saw both presses. This was wrong for real keys until fix round 1
  (below): Shift then counted as up for about a second. The same for both Controls, and for Command and Control on the Mac.
  On Windows Qt does not report the second press, so there the system's answer counts.
- Left over on Linux and the Mac: a Shift that was already held when the app became active, and the other Shift pressed and released. Shift can then count as
  up for up to a second.

## Compared with the native code

- **Windows:** when the event has a Windows VK, the mapping is that of `gui_Key_Map`, entry by entry, tested as above.
- **Mac:** the letters, digits and signs by place are those of the Mac `gui_Key_Map`; a script compared the two. The other keys go
  by Qt's key. Keypad Enter gives `GUI_VK_RETURN`, as the plan says, not `GUI_VK_NUMPAD_ENT`.
- **Letters** follow the keyboard layout on all platforms, as on Windows. The native Mac goes by place, which differs on
  French keyboards and the like.
- **Characters that natively are accidents** are now 0: the Windows code passes the VK as the character for keys that type
  nothing (F1 gives `p`, Page Up gives `!`), and Control+digit gives the digit. This comes from reading the code.

## Deviations from the plan

- **Home and End have the characters 1 and 4, not 0.** `GUI_TextField::HandleKeyPress` returns at once for character 0, before it
  looks at `GUI_VK_HOME`, so they would stop working in text fields. By the code both work natively on Mac and Windows; 1 and 4 are
  the Mac's characters for them and those of the text engine.
- **Native codes come before Qt's key.** With Qt's key alone, Shift+`.` has no fixed key: `>` on a US keyboard, `:` on a German
  one. "Fast" up and down in the 3D preview would fail, and a `.` released with Shift down would stay down forever.
- **The tracker remembers physical keys**, for the same reason, and also modifiers.
- **`test_app.cpp` got one line:** its logout test left Qt waiting for the end of the session, and then Qt drops all real keys
  for the rest of the program. Later test classes would have suffered.
- Tests are in `test_keys.cpp`, as `parallel-work.md` asks.

## Do the tests catch anything?

Broken on purpose in 24 ways, one at a time; at least one test failed each time.

- Tracker: ignoring `ShortcutOverride`; counting auto-repeat releases; ignoring auto-repeat presses; not clearing on
  deactivation; tracking by Qt's key; no fallback for a release with other codes; keeping made-up events; eating events;
  made at first use only.
- Mapping: positive values for F17 and up (both tables); one wrong Windows entry; ignoring the Windows VK; `,` for a German
  keypad; ignoring the keypad; typing with Control; AltGr that types nothing.
- Modifiers: `keyboardModifiers()`; the system's answer only; no time limit; ignoring a change of the system; going by Qt's key;
  not clearing on deactivation; forgetting the change before the last.

## For later tasks

- **Task 6:** call `KeyPressed` once per entry of `XQt_MapKey`; Shift and the like give none. `IsKeyDown` is
  `XQtKeyTracker::Get().IsDown(vk)`, `LiveModifiers` is `XQt_LiveModifiers()`.
- **Task 9:** `XQt_MapKey` gives Ctrl+Up as `GUI_KEY_UP` with `gui_ControlFlag`. On Windows a refused one comes again with every
  auto-repeat; the tracker is not affected by that.
- **Targets with `XQtApp.qt.cpp` now also need `XQtKeys.qt.cpp`** (noted in Tasks 7 and 13).
- **Task 11, macOS:** a native file panel may take the keyboard without `ApplicationDeactivate`. A key held while it opens would
  then count as down until it is pressed again. If so, also clear on `focusWindowChanged(nullptr)`.
- The MCP `key` tool sends Home and End with character 0, so they do nothing in a text field there.

## For `decisions.md`

- **What is a key's `GUI_VK_*` on other keyboard layouts?** Options: Qt's key only; place only (as the native Mac); the layout's
  key, and the place where that gives nothing. Choice: the last for Mac and Linux, the VK on Windows. Reverse: `VKForTypingKey`
  in `XQtKeys.qt.cpp`. (Fix round 1: the layout's key *without Shift*; before, Shift meant going by place.)
- **Home and End:** characters 1 and 4, or change `GUI_TextField`? Choice: the characters, as shared code stays as it is.
  Reverse: two lines in `XQt_MapKey`.

## Not verified

- **Linux and macOS:** nothing ran there. Their code was compiled on Windows by switching the `#if`s, without warnings from MSVC.
  - Linux: keys by place on Wayland and X11, the order of key and modifiers on Wayland, and `trackerSeesRealShortcut`, which
    needs a window that gets active.
  - macOS: Control and Command (`liveModifiersWithControlAndCommand` has never run), and the key-up while Command is held.
- Dead keys of the current keyboard layout are left out of `windowsKeys`, because Qt reports them only with the next key.

## Fix round 1

After a review on Linux with real keys.

1. **A release arrives several times**, at the window, the widget and its parents. The second arrival looked like a release with
   other codes and cleared every key with the same `GUI_VK_*` or modifier. The tracker now remembers the last released key until
   any key goes down. Failing first, with events that go through a parent: `trackerTwoKeysWithOneCode` and
   `liveModifiersWithBothShifts`. A release that really has other codes still clears the key (`trackerReleaseWithOtherCodes`).
   - **Side effect on Windows, solved:** the wrong clearing hid that Qt reports only one of two releases there when two keys share a
     VK (Return and keypad Enter, both Ups). One would have stayed down. So on Windows the tracker goes by VK: releasing one of the
     two counts as up, which is also what `GetKeyState` says (seen with real input). For modifiers with a native code, the system's
     answer counts there.
2. **Home and End in form windows** (Gateway upload). `GUI_FormWindow` hands them to the text field by VK, with a space as the
   character, which the field replaces. Characters 1 and 4 stay refused. Only with `TOOLKIT_QT`; native code is unchanged.
   The form file was compiled for Qt, but nobody has pressed the keys in a form yet: that is the `[WED]` test of Task 12.
3. **Shift on other keyboard layouts.** With Shift the place of the key decided, so French Shift+`,` was M. Now Linux and the Mac ask Qt
   for the key without Shift, and use the place only if that is no ASCII key. The tests put a layout in by hand
   (`otherLayouts`), so they check our rule and not Qt's answer.
   - It needs **a private Qt header**, `private/qkeymapper_p.h`, as Qt has no public way. No new library: the code is in `Qt6::Gui`.
     `cmake/Qt.cmake` adds the include folders. They must be checked again when Qt is updated.
4. **Small:** the whole Linux table is tested (`positionsOnLinux`), and `CorrectModifiers` is private.

**Native file dialog while a key is held (for Task 11), Windows:** nothing to do. Seen with real input, with `QFileDialog` and
`GetOpenFileName`: the app becomes inactive when the dialog opens, although it is our own process, and the tracker is cleared. The key-up goes
to the dialog, and the key is up afterwards. macOS is still open.

**Results:** Release and Debug on Windows with `XWINQT_EXPECT_PLATFORM=windows`: `KeyTests` 120 passed, all five classes without
failures or skips. 12 deliberate breakages of the changed tracker code were each caught. The Linux and Mac branches were compiled on
Windows by switching the `#if`s: all their layout and place rows passed, and with the old Shift rule the French `,` `;` and the Dvorak
`,` `.` failed. The remaining failures in those builds are tests that need Windows' or the Mac's own codes. Native WED Release
builds; it was not run.

**Extras, in their own commit:** the `helpTip` test waits for the tooltip, which Windows fades in, and `GUI_ToDevice` has an explicit
cast to `int`.

**Still to check:** Linux, real keys on Wayland and X11: French and Dvorak `,` `.` `;` with and without Shift, both Shifts, Return with
keypad Enter, and that it compiles with the private header. Mac: the same, and that a held key is up after a file panel.

**For `decisions.md`:** *Home and End in form windows.* Options: allow characters 1 and 4, or pass the keys by VK. Choice: by VK, as
Ctrl+A and Ctrl+D can produce those characters. Reverse: the `TOOLKIT_QT` block in `GUI_FormWindow::HandleKeyPress`.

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
- Both Shift keys: releasing one keeps Shift if the tracker saw both presses. Windows with Qt reports only the first press and the
  last release, which also comes out right. The same for Command and Control on the Mac.
- Left over: a Shift that was already held when the app became active, and the other Shift pressed and released. Shift can then count as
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
  key, and the place where Shift hides it. Choice: the last for Mac and Linux, the VK on Windows. Reverse: `VKForTypingKey` in
  `XQtKeys.qt.cpp`.
- **Home and End:** characters 1 and 4, or change `GUI_TextField`? Choice: the characters, as shared code stays as it is.
  Reverse: two lines in `XQt_MapKey`.

## Not verified

- **Linux and macOS:** nothing ran there. Their code was compiled on Windows by switching the `#if`s, without warnings from MSVC.
  - Linux: keys by place on Wayland and X11, the order of key and modifiers on Wayland, and `trackerSeesRealShortcut`, which
    needs a window that gets active.
  - macOS: Control and Command (`liveModifiersWithControlAndCommand` has never run), and the key-up while Command is held.
- Dead keys of the current keyboard layout are left out of `windowsKeys`, because Qt reports them only with the next key.

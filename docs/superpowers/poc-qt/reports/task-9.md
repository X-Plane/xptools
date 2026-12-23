# Task 9: menus and the application object

Part A (what does not need `XWin`), done on Windows 11 (VS 2026 with the v143 toolset, US International keyboard),
2026-12-23. No step of the plan is complete yet, so no box is ticked.

## What part A has

- `src/UI/XMenuModel.h`: the menu as data, as in the plan, and `XMenu_SetItems`, which fills it from a `GUI_MenuItem_t` table
  (`-` is a separator, `;` in front means disabled; separators count in the index).
- `src/UI/XQtMenus.qt.h/.cpp`: `XQt_SetMenus` gives a `QMainWindow` a menu bar, or only the shortcuts. `XQt_Shortcut` maps
  the keys. The owner answers through three functions: `query`, `picked` and `refused_arrow`.
- `test/qt/test_menus.cpp`.

**Failing first:** `error LNK2019: unresolved external symbol` for `XQt_SetMenus` and `XQt_Shortcut`, then
`fatal error LNK1120: 2 unresolved externals`. After that five tests failed because of the tests themselves: they counted the
press of Control as a key, and formatted a `GUI_VK_*` as a character.

**Results** of `ctest --test-dir <dir> -C <config> -R XWinQtTest --output-on-failure -V`, `XWINQT_EXPECT_PLATFORM=windows`,
Release and Debug the same: `AppTests` 18 passed, `KeyTests` 106, `MenuTests` 35, `PixelScaleTests` 10, 0 failed. Release also
passed 15 times in a row. Native WED Release builds; no file that it compiles was changed.

## Compared with native

- **The 48 shortcuts in the test are those of `WED_Menus.cpp`**, in the same order, and the nine submenu indices of
  `WED_MakeMenus` point at the right rows. A script outside the repository compared them for the Windows build flags; no
  shortcut occurs twice.
- **Windows:** window messages for 58 keys with 6 combinations of modifiers give the same command as an accelerator table
  made as in `GUI_Application::RebuildMenu`.
- **Mac, by reading:** the same modifiers, Command for `gui_ControlFlag`. Command+Q is both Quit and Orthogonalize natively and
  stays so: Qt gives Command+Q to its own Quit item, in the first menu.
- **Labels:** a new one counts also when the command is refused, an empty one changes nothing, as on both.
- **Different:** Ctrl with a digit or `/` on the keypad also works in Qt, not natively on Windows. "Duplicate" keeps its
  `&` from the table; natively Windows takes the title of the submenu.
- **Two shortcuts on one key**, as `[` and `5` on a French keyboard: the first one wins, as natively. Qt alone would run neither.

## Do the tests catch anything?

Broken on purpose in 30 ways, one at a time; at least one test failed for 29 of them. Not caught: leaving out the upper
case on Windows, where the key lookup already gives capitals. On the Mac and Linux `shortcutMapping` needs it.


## Deviations from the plan

- **`XQt_SetMenus` with an `XQtMenuHandler`** stands between `XWin` and Qt, so that menus can be built and tested without
  `XWin`. `XWin::SetMenuBarModel` will call it.
- **Shortcuts go by key on Windows** (above). The plan did not mention it. Without it, WED's `[`, `]` and `/` would change or stop
  working on German and similar keyboards. The menu shows the key that works, natively it shows the character.
- **Roles are set on every platform.** Only the Mac uses them, and so the test runs everywhere.
- **Only the first of two equal shortcuts is set** (above).
- **A refused arrow is passed on for picks too**, because on the Mac a shortcut arrives as a pick. In an open menu the item is
  disabled, so a real pick does not get there.

## For part B

- `XWin.h`, the popups, `GUI_Window`, `GUI_Application`, `WED_Application` and `WED_Menus.cpp` are untouched.
  `popupReturnsIndex` is not written.
- **No `MenuPicked` from a shortcut while a popup, `IsDragClick` or drag loop runs** (asked for after the Mac prototype). Picks and
  shortcuts come together in `RunCommand`, which asks `query` first. If the owner refuses there, and also drops
  `refused_arrow`, nothing gets through. It must refuse only in nested loops: during a plain mouse gesture WED holds the
  command back until the button is up, and refusing would lose it. A popup's own pick is its return value and does not
  come this way. For the menu bar's own menus `menuBarWithTheMouse` already checks it (Windows; Linux still to run).
- An open menu of the bar has to count as busy. `aboutToShow` and `aboutToHide` in `FillMenu` are the place; Qt closes the
  menu before it reports the pick. On Windows and Linux it is no nested loop in Qt, natively on Windows it is one.
- **The three functions must check themselves that the `XWin` still exists.** `XQtMenus` only sees whether the Qt window is gone,
  and after `~XWin` that lives on until `deleteLater` takes effect: `query` can still be called for the other items of the
  menu, and `picked` after a `query` that closed the window.
- **The refresh of an opening menu uses `query` too.** So the menu must count as busy only after that, or all items come up disabled.
- Targets that compile `XWin.qt.cpp` will also need `XQtMenus.qt.cpp`.

## For `decisions.md`

- **What is Ctrl+`[` on a keyboard without that key?** Options: Qt's character; the key, as native Windows. Choice: the key on
  Windows, Qt's way elsewhere. Reverse: `KeyForChar` in `XQtMenus.qt.cpp`.
- **Shortcuts from the keypad:** left as Qt does it. Reverse: ignore them in the action's shortcut event.
- **Dark menus and a taller menu bar** than native (seen in the prototype on Windows): not changed. Forcing the light scheme
  would be one call at start-up.

## Not verified

- **Linux and macOS:** nothing ran there. On Wayland `menuBarWithTheMouse` opens a real popup.
- macOS: role merging, shortcuts through the native menu bar (`[`, `]`, `/` with Shift; a refused Command+Up), and whether
  a menu opening always reports its closing.
- Real German or French keyboards: only characters that need Shift, and dead keys, on this one. No AltGr character was tried.
- AddressSanitizer: not run.

# Qt Widgets Part 5: Start Window, About and Preferences Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The start window, the About box and the preferences are ordinary Qt widgets, and nothing in them draws with OpenGL.

**Architecture:** About and Preferences become modeless `QDialog`s, made when asked for and deleted when closed. The start window stays an `XWin`, a `GUI_Commander` and a `GUI_Listener`, so that closing, quitting, menus and activation work as before. Its content becomes a plain Qt widget with a `QTreeView` of the packages. The window layer gets one function for that, `XWin::SetWidget`.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, the MCP test scripts.

**Spec:** part 5 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11"): "Simple dialogs. About, Settings, start window. *Accept:* the same prefs values are written, and packages open, are created and change folder as before." One thing was decided later: the X-Plane folder can't be changed while documents are open (Design 10).

## Global Constraints

The maintainer's words, binding:
- "one of the goals is to remove local UI logic, and move towards idiomatic qt code in the UI layers. This new tasks is an example of that, if there are more opportunities like it, take them!" (The example: a real `QTreeView` instead of a flat table with own arrow keys.)
- Qt's default behaviour over workarounds that mimic the old WED. Differences are logged, not avoided. Real bugs (crash, lost work, wrong output) are fixed.
- On blocking the change of the X-Plane folder while documents are open: "I also lean towards just fixing it".
- Good looks matter. Fusion stays on Linux. Palette roles, no fixed colours, no assumed text size.
- "you can keep going, no need to stop for my review in between": no stops for approval. Decide open choices and log them in `docs/superpowers/qt-widgets/decisions.md` with how to reverse them.

Rules for the code:
- Branch `feat/qt_widgets`. No push, no rebase, nothing to `master`. One commit per task, or more.
- WED builds and runs after each task, on Linux, macOS and Windows. Only Linux can be tried here.
- Only the Qt modules Core, Gui, Widgets, OpenGL, OpenGLWidgets. Qt headers only in `*.qt.h` and `*.qt.cpp`; other headers may forward-declare Qt classes.
- No `Q_OBJECT` in `src/`: the `WED` target has no AUTOMOC. Connect with lambdas.
- `glew.h` and Qt's OpenGL headers don't go into the same file.
- Names, sections and meaning of the prefs stay. So do commands, undo, documents and map tools.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`. Every dialog must be gone before `XQt_Shutdown()`.
- `src/GUI` and `src/UI` learn nothing about WED.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Put unrelated bugs into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages. The credits in the About box stay word for word.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`. A new file in `cmake/WED.cmake` makes the build configure itself again; that is fine.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest aboutDialog` runs one test. All of `WEDQtTest` takes about 6 minutes; the limit is `TIMEOUT` (600 seconds).
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only, no Gateway uploads. No `pkill` or `killall`.
- `W` below is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores: tools and reference results on the machine where this is run. `W/shots/1-start.png`, `2-about.png` and `4-preferences.png` show the old windows.
- `W/run-plan5/proto.cpp` is the throwaway program with which the layouts below were tried. Look at it for the widgets, not for the structure.
- Line numbers are from commit 8f5b60cf4 and may have moved. Go by the names.

## Review Focus

1. **Renaming a package while a row changes under the editor, or to a name that isn't possible, or clicking another package to end the edit, or making one in a read-only folder:** never the wrong package renamed, selected or opened, no crash, one alert, the list shows what is on the disk. `renamePackage`, `renameRefused`, `readOnlySceneryFolder` (Task 4).
2. **WED quits, or the document closes, with About or Preferences open:** no crash, and WED ends. `dialogGoesWithItsWindow` (Task 1), `closeByBoxShortcutAndQuit` (Task 2).
3. **A setting is changed and the dialog closed with Esc, or by closing its document, straight after typing:** the value is kept. `settingsApplyAtOnce` (Task 2).
4. **The X-Plane folder is missing, wrong or changed while WED runs:** the start window offers to choose one, and list, folder and version always belong together. With a document open the folder can't be changed, and the window says why. `startWithoutFolder`, `changeFolder`, `folderBlockedByDocuments` (Task 4).
5. **A menu command is picked on a Mac while the user types in Preferences:** it must not change the document behind it. `noCommandsUnderDialog` (Task 1).

## Design

### Which windows belong here

| Window | Class | Part |
|---|---|---|
| About | `WED_AboutBox` | **5** |
| Preferences | `WED_Settings` (in `WED_Application.{h,cpp}`) | **5** |
| Start window and its table | `WED_StartWindow`, `WED_PackageListAdapter` | **5** |
| Validation results | `WED_ValidateDialog` (`WED_ValidateList`) | 6 |
| apt.dat import, Gateway import | `WED_AptImportDialog`, `WED_GatewayImportDialog` | 6 |
| Gateway export, update metadata | `WED_GatewayExportDialog`, `WED_UpdateMetadataDialog` (`GUI_FormWindow`) | 6 |
| Hierarchy; properties with sign, line and road editors; map | panes of `WED_DocumentWindow` | 8; 9; 10 |
| 3D preview | `WED_MapPreviewWindow` | none: it is one OpenGL picture. Name it in part 10 |

Alerts, questions and file pickers are Qt already. ObjView and XGrinder don't change.

### Choices

**1. The start window stays an `XWin`.** The options were:
- a `QMainWindow` of its own: it would have to repeat how `XWinQtImpl` waits with close and quit while something is busy, reports activation, finds a dialog's parent and makes the menu bar.
- **chosen:** `XWin` with `SetWidget(QWidget *)`. Like the content of any `XWin`, but the widget handles its own input. MCP server, `WED_AppMain` and the tests keep their type and their calls.

It is no `GUI_Window` any more, so it has no panes and no OpenGL. That is safe: the shared context is an offscreen one, made in `XQt_Init`. The comment in `WED_AppMain` that the first window holds the textures is out of date and goes.

**2. The menus are made before the start window.** `WED_MakeMenus` needs only the application. The start window then sets its menu bar once, in its constructor. No menu of the bar changes after that: `RebuildMenu` is used only for popups. What `GUI_Window` does in `MenuQuery` and `MenuPicked` moves to `GUI_Application`, as both kinds of window need it.

**3. About and Preferences are modeless dialogs with a parent.** `show()`, not `exec()`: no nested event loop, so the MCP server can't hang in `execute_command gui_Prefs`, and the map stays usable. The parent is the window from which they were opened, so they stay in front of it and are deleted with it. That also makes them go before `XQt_Shutdown`. Opened again from another window, the dialog is made anew there; nothing is lost, as all settings apply at once.

**4. On a Mac the menu bar still works while a dialog is active,** and `Edit > Cut` would cut the document's objects while the user means the text in the dialog. So commands are refused while a `QDialog` is the active window, except About, Preferences and Quit. On Windows and Linux a click on the menu bar activates its window first, so nobody notices. Keys such as Cmd+V go to the text field first.

**5. Settings apply at once,** as before, with a Close button and no OK. What is new: every OpenGL widget is drawn again after a change, so units, coordinates and text size are right immediately. Before, that took until the next move of the mouse. One exception: the text below the library preview is a `QLabel` that is set for each selection, and parts of it get their unit when the file is read. It keeps the old unit; for some files until WED is started again. The tile URL is taken with each letter as before, but the map is drawn anew only when the dialog closes, as it would ask servers for half an address. `editingFinished` can't be used for the value: Qt doesn't send it when Esc closes the dialog (tried). The old field refused `\`; the new one takes it, as the prefs file can store it.

**6. The font size is that of WED's own drawing.** Qt's widgets follow the system. The label says so: "Font size of map and tables". The setting shrinks in meaning with each part.

**7. Packages: `QTreeView` with a `QStandardItemModel`,** columns Name, Contents, State. The order is still the package manager's: airports, others, libraries. Clicking a header doesn't sort. The selection is kept by name, so a change on the disk can't move it to another package.
- **Opening** follows `activated`: double-click or Return, and one click on a desktop where the user has chosen that (KDE has such a setting; Plasma 6 defaults to double-click). On a Mac Return renames, as in Finder, and Cmd+O opens.
- **Renaming** uses Qt's triggers: F2, or a second click on the selected row. The model's `buddy()` sends both to the name, whatever column was clicked; without it F2 did nothing after a click on Contents. An open package can't be renamed.
- **Refused names:** with `/` or `\`, and names that another package in the list has, as Linux and the Mac silently replace an empty folder. That folder could belong to an open document that was never saved. As for new packages, upper and lower case count as the same.
- **The rename runs from the event loop,** after the editor has closed. `RenameCustomPackage` can show an alert, and it refills the list, which must not happen inside Qt's commit. The model never shows the new name by itself; the refill does. The renamed package is selected again only if it still was the selected one: a click on another package also ends the edit, and that one must stay selected.

**8. Three pages in a `QStackedWidget`:** the messages at start-up; "choose your X-Plane folder" with one button; the packages. The old window showed two dead buttons in the second case.

**9. What the MCP server uses** of these windows: opening and listing documents, the start window as a commander for New, Open and Change Folder, and a picture of it (`capture_screenshot` with `window: "start"`), which needs a change (Task 4). Nothing uses About or Preferences. No window takes dropped files today (`WED_Application::OpenFiles` is empty), so there is nothing to port.

**10. The folder can't be changed while documents are open.** Until now that left each open document saving to the old X-Plane while library, textures and export used the new one. The maintainer decided to block it.
- **Where:** in the start window, which knows the open documents (`sDocs`). Not in `WED_PackageMgr::SetXPlaneFolder`, which WED also uses at start-up.
- **How:** the menu item and both buttons are off, without an alert. The button's tip says why; on the page without a folder, where the button is the only control, the sentence above it does. `HandleCommand` checks again, as `DispatchHandleCommand` doesn't ask `CanHandleCommand`.
- With a document's window active the menu item was grey already, and the MCP server refuses the command then.

### What was tried

A throwaway program with the same Qt, without a real screen (`QT_QPA_PLATFORM=offscreen`), Fusion, light at scale 1 and 2. For dark a palette set by hand was used, as that platform has no dark mode.
- All pages and both dialogs: the logo is readable on light and dark, nothing is cut off.
- A click on a selected row followed by a double-click opens and doesn't start an editor. By Qt's source `edit()` stops the timer of the first click.
- **With an editor open on one package and its name unchanged, a double-click on another opens the other one.** So the entry in the bug list ends here.
- With a changed name, the first click ends the edit and the rename refills the list. The double-click then only selects the other package, and doesn't open it. That is harmless, and stays.
- With a changed name, one click on another package: the old one is renamed and the clicked one stays selected. This needs the condition in `RenamePackage` below; without it the renamed package was selected again.
- `buddy()`: after a click on Contents or State, F2 edits the name; a second click there does too, a double-click there opens, and F2 on an open package does nothing.
- F2 directly after a click on a row that was selected already does nothing for the time of a double-click, then the editor opens. Qt waits for the second click. The tests must not click there first.
- If the list is refilled while a name is being edited, the editor closes and nothing is renamed.
- An alert in the rename, run from the event loop: one alert, the old name stays.
- After a rename the selection was lost, as the old name was gone. So `RenamePackage` below selects the new one, if the old one was selected.
- `QSpinBox` with 10 to 18: typing "14" sends one change, "99" none.
- Return in the URL field closes the dialog, as Close is the default button. That is Qt's default and stays.
- Tips appear on disabled buttons. A label on a page of a `QStackedWidget` that gets a text and is painted at once, without the event loop, is whole and in its final place.
- `activate-on-singleclick: 1` in a style sheet behaves like the desktop setting: one click opens.

**Nobody has tried yet, so do it early:**
1. (Task 4) The start-up messages on Wayland and X11. It worked without a real screen (above), but whether the system shows each picture in time can only be seen there (Task 4, Step 5).
2. (Task 3) `SetWidget` in a real `XWin`: size, activation, closing, the first focus.
3. (Task 4) `GUI_QtFocus` in a window without OpenGL area.
4. (Task 1) A dialog in front of a document window on Wayland and X11, and deleted with it.
5. (Task 4) The blocked folder change, the names that are refused, and version and folder beside each other: designed from the code, never run.
6. (Task 5) Dark from the desktop, and a change between light and dark with About open: do the links change colour?

### What goes

- `src/WEDWindows/WED_AboutBox.{h,cpp}`, `src/WEDWindows/WED_PackageListAdapter.{h,cpp}`; `WED_Settings`, `RadioButton`, `mAboutBox` and `mSettingsWin` in `WED_Application`.
- `btn_Web`, `btn_Radio` and `btn_Check` in `GUI_Button`. All other `GUI_*` classes of these windows still have users: `GUI_Button` (map, forms), `GUI_Label`, `GUI_TextField`, `GUI_Packer`, `GUI_ScrollerPane`, `GUI_Table`, `GUI_TextTable`. `GUI_SimpleScroller` had no user before either: leave it for part 11.
- `about.png`, `check_buttons.png`, `startup_btns.png`, `startup_bar.png`. `startup_bkgnd.png` stays for the logo, `gradient.png` and `push_buttons.png` for others.
- Two debug keys in the start window that only a Windows build with `DEV` had. One had `=` for `==` and took every key. This is code for one platform, so name it in the report.
- The `printf` of each letter of the tile URL.

### What users notice (for the report)

- The start window looks like the system's programs, light or dark, with the system's text size and sharp text on scaled screens. The columns have titles, the name comes first, and a new column says which packages are open.
- Arrow keys, Page Up, Home and typing a name move in the list; Return opens (Mac: Cmd+O). Tab reaches the buttons.
- Without an X-Plane folder there is one button, "Choose X-Plane Folder...".
- About: links can be clicked and text copied. A click no longer closes it; Esc, Return and Close do.
- Preferences: a change of units, coordinates or font size shows at once in all windows. A few sizes that a window takes from the font when it is made, such as its tabs, still need a new window, and the text below the library preview keeps its unit until another item is selected, or even until WED is started again. The tile URL may contain `\`. The box for moderator mode shows whether it is on; before it was always empty. Esc closes.
- Both dialogs belong to the window from which they were opened, and close with it. WED's shortcuts don't work while one is active.
- A name with `/` or `\` is refused. Before, it could move a package into another one. A name that another package has is refused too, also if that one is empty.
- The X-Plane folder can only be changed when all packages are closed. The button is grey then, and its tip says why.
- After typing a new name, a double-click on another package selects it and doesn't open it yet. The one with the new name is renamed.

---

### Task 1: About as a dialog

**Files:**
- Create: `src/WEDWindows/WED_DialogUtils.qt.h`, `src/WEDWindows/WED_DialogUtils.qt.cpp`, `src/WEDWindows/WED_AboutDialog.h`, `src/WEDWindows/WED_AboutDialog.qt.cpp`
- Delete: `src/WEDWindows/WED_AboutBox.{h,cpp}`
- Modify: `src/WEDCore/WED_Application.{h,cpp}`, `src/WEDCore/WED_AppMain.cpp` (include), `src/UI/XWin.{h,qt.cpp}`, `src/GUI/GUI_Window.cpp` (`MenuQuery`), `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp` (class `RunningWEDTests`)

**Interfaces (produced):**

```cpp
// WED_AboutDialog.h, no Qt headers
void		WED_ShowAbout(void);

// WED_DialogUtils.qt.h
// Shows the one dialog that `open` stands for, in front of the window that the user is in. If it is already open there, it only
// comes to the front. `make` gets the parent. The dialog is deleted when it closes, and with that window.
void		WED_ShowDialog(QPointer<QDialog>& open, const std::function<QDialog *(QWidget * parent)>& make);
QPixmap		WED_Logo(int height, qreal pixel_scale);		// the globe with the brush, height in logical pixels

// XWin.h
static	bool	IsDialogActive(void);		// a QDialog is the active window. Its texts, not the document, are what the user edits.
```

- [ ] **Step 1: Write the failing tests.** Add the includes that are missing (`QDialog`, `QLabel`, `WED_Version.h`). Helper next to `ImplOf`, and in `cleanup()` delete every visible `QDialog`:

```cpp
static QDialog *	ShownDialog(void)			// null if there is none, or more than one
{
	QDialog * found = nullptr;
	for (QWidget * w : QApplication::topLevelWidgets())
		if (QDialog * d = qobject_cast<QDialog *>(w); d && d->isVisible())
		{
			if (found) return nullptr;
			found = d;
		}
	return found;
}
```

```cpp
	void aboutDialog()
	{
		Doc doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_About);
		QPointer<QDialog> about = ShownDialog();
		QVERIFY(about && about->parentWidget() == ImplOf(doc.w));
		QTRY_COMPARE(QApplication::activeWindow(), about.data());
		gApplication->HandleCommand(gui_About);
		QCOMPARE(ShownDialog(), about.data());
		QLabel * text = about->findChild<QLabel *>("text");
		QVERIFY(text);
		for (const char * part : { WED_VERSION_STRING, WED_COPYRIGHT_STRING, QTCORE_VERSION_STR, "LGPL version 3", "openstreetmap.org/copyright", "esri.com" })
			QVERIFY2(text->text().contains(part), part);
		QTest::keyClick(about, Qt::Key_Escape);
		gApplication->HandleCommand(gui_About);				// before the event loop deletes the closed one
		QVERIFY(ShownDialog() && ShownDialog() != about.data());
		QTRY_VERIFY(!about);
		QVERIFY(ShownDialog());
	}

	void dialogGoesWithItsWindow()
	{
		Doc doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_About);
		QPointer<QDialog> about = ShownDialog();
		QVERIFY(about);
		doc.d->TryClose();
		QTRY_VERIFY(!doc.IsOpen() && !about);
		ImplOf(mStart)->activateWindow();
		QTRY_COMPARE(QApplication::activeWindow(), ImplOf(mStart));
		gApplication->HandleCommand(gui_About);
		QVERIFY(ShownDialog() && ShownDialog()->parentWidget() == ImplOf(mStart));
	}

	void noCommandsUnderDialog()				// on the Mac the menu bar works all the same
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		string name;
		int check = 0;
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
		gApplication->HandleCommand(gui_About);
		QTRY_VERIFY(XWin::IsDialogActive());
		QVERIFY(!doc.w->MenuQuery(gui_Clear, name, check));
		QVERIFY(doc.w->MenuQuery(gui_Quit, name, check));
		ShownDialog()->close();
		QTRY_VERIFY(!XWin::IsDialogActive());
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
	}
```

- [ ] **Step 2: Run** the three tests on `wayland`. Expected: the build fails without `IsDialogActive`. With an empty one that returns false, all three fail.
- [ ] **Step 3: `WED_DialogUtils`.**
  - The parent is `XWinQtImpl::DialogParent()`; while that has a `parentWidget()`, take the `window()` of it. So neither another dialog nor a floating panel is the parent.
  - `WED_ShowDialog`: visible and with the same parent: `show()`, `raise()`, `activateWindow()`. Else delete the old one, if there is one, and make a new one: with another parent, but also if it was just closed, as Qt deletes it only from the event loop. New ones get `Qt::WA_DeleteOnClose`.
  - `WED_Logo`: `startup_bkgnd.png` through `GUI_LoadResource` and `QPixmap::loadFromData`, as `XQt_SetIcon` does; cut to its left 178 x 206 pixels (the rest is empty), scaled with `Qt::SmoothTransformation` to `height * pixel_scale`, `setDevicePixelRatio`.
- [ ] **Step 4: `WED_ShowAbout`.** Title "About WED". Left the logo, 128 high, at the top. Right one `QLabel` named "text": rich text, word wrap, minimum width 60 average characters, `Qt::TextBrowserInteraction`, `setOpenExternalLinks(true)`. Below a `QDialogButtonBox` with Close. The layout has `QLayout::SetFixedSize`. The text, from `WED_AboutBox::Draw`, in this order: "WorldEditor <version>" as a heading; copyright; "Compiled on" with date and time and the note for `GATEWAY_IMPORT_MODE`; the four paragraphs about license, OSM, ESRI and Qt with their addresses as links; the credits word for word, with the comment above them. No colours in the HTML.
- [ ] **Step 5: `IsDialogActive`** in `XWin.qt.cpp`, and in `GUI_Window::MenuQuery`, after the application's commands: `if (XWin::IsDialogActive()) return false;`. `WED_Application::AboutBox` calls `WED_ShowAbout`. Remove `mAboutBox`, the old files and their includes, also the one in `WED_AppMain.cpp`. `about.png` stays until Task 2.
- [ ] **Step 6: Run** the three tests and `everyShortcutWithEmptySelection` on `wayland` and `x11`. Expected: all pass.
- [ ] **Step 7: Commit** `About box: a Qt dialog with links`.

---

### Task 2: Preferences as a dialog

**Files:**
- Create: `src/WEDWindows/WED_SettingsDialog.h`, `src/WEDWindows/WED_SettingsDialog.qt.cpp`
- Modify: `src/WEDCore/WED_Application.{h,cpp}`, `src/GUI/GUI_Button.{h,cpp}`, `cmake/WED.cmake`, `src/WEDResources/WED.rc`
- Delete: `about.png`, `check_buttons.png` in `src/WEDResources`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_ShowDialog`, `ShownDialog` (Task 1); the globals in `WED_Globals.h`; `XQt_MakeSharedCurrent`, `GUI_SetFontSizes`.
- Produces: `void WED_ShowSettings(void);`

The dialog, title "WED Preferences", a `QFormLayout`:

| Label | Widget (object name) | Global | Stored as `preferences/` |
|---|---|---|---|
| Length units: | `QRadioButton` "Meters" (`meters`), "Feet" (`feet`) | `gIsFeet` | `use_feet` |
| Info bar coordinates: | `QRadioButton` "DD.DDDDD" (`degrees`), "DD MM SS" (`dms`) | `gInfoDMS` | `InfoDMS` |
| Font size of map and tables: | `QSpinBox` 10 to 18, not stretched (`font_size`) | `gFontSize` | `FontSize` |
| Tile server custom URL: | `QLineEdit`, at least 50 average characters wide (`tile_url`) | `gCustomSlippyMap` | `CustomSlippyMap` |
| | `QCheckBox` "Export orthophotos as .dds" (`ortho_dds`) | `gOrthoExport` | `OrthoExport` |
| | `QCheckBox` "Moderator mode, until WED quits" (`moderator`) | `gModeratorMode` | not stored, as before |

The two pairs of radio buttons need a parent widget or `QButtonGroup` each, or all four exclude each other. `WED_Document::WriteGlobalPrefs` writes the values when WED ends; that stays.

- [ ] **Step 1: Write the failing tests.** Includes: `QCheckBox`, `QRadioButton`, `QSpinBox`.

```cpp
	void settingsApplyAtOnce()
	{
		struct Restore {
			int feet = gIsFeet, dms = gInfoDMS, size = gFontSize, ortho = gOrthoExport, moderator = gModeratorMode;
			string url = gCustomSlippyMap;
			~Restore() { gIsFeet = feet; gInfoDMS = dms; gFontSize = size; gOrthoExport = ortho; gModeratorMode = moderator; gCustomSlippyMap = url;
						 XQt_MakeSharedCurrent(); GUI_SetFontSizes(size); WED_Document::WriteGlobalPrefs(); }
		} restore;
		gIsFeet = gInfoDMS = gModeratorMode = 0; gOrthoExport = 1; gFontSize = 12; gCustomSlippyMap = "";
		Doc doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_Prefs);
		QPointer<QDialog> d = ShownDialog();
		QVERIFY(d);
		QTRY_COMPARE(QApplication::activeWindow(), d.data());
		QVERIFY(d->findChild<QRadioButton *>("meters")->isChecked() && d->findChild<QRadioButton *>("degrees")->isChecked());
		QVERIFY(d->findChild<QCheckBox *>("ortho_dds")->isChecked() && !d->findChild<QCheckBox *>("moderator")->isChecked());

		Paints draws;											// see previewIsDrawnForEachSelection
		ImplOf(doc.w)->content->installEventFilter(&draws);
		auto drawn = [&](std::function<void()> change) { QTest::qWait(300); draws.count = 0; change(); return QTest::qWaitFor([&] { return draws.count > 0; }); };
		QVERIFY(drawn([&] { d->findChild<QRadioButton *>("feet")->click(); }));
		QVERIFY(drawn([&] { d->findChild<QRadioButton *>("dms")->click(); }));
		QVERIFY(drawn([&] { d->findChild<QSpinBox *>("font_size")->setValue(16); }));
		QCOMPARE(GUI_GetFontSize(font_UI_Basic), 16.0f);
		d->findChild<QCheckBox *>("ortho_dds")->click();
		d->findChild<QCheckBox *>("moderator")->click();
		QLineEdit * url = d->findChild<QLineEdit *>("tile_url");
		url->setFocus();
		QTest::keyClicks(url, "http://a.b/${z} \\=");
		QTest::keyClick(d, Qt::Key_Escape);						// straight after typing
		QTRY_VERIFY(!d);

		WED_Document::WriteGlobalPrefs();
		auto stored = [](const char * key) { return string(GUI_GetPrefString("preferences", key, "?")); };
		QCOMPARE(stored("use_feet"), string("1"));
		QCOMPARE(stored("InfoDMS"), string("1"));
		QCOMPARE(stored("FontSize"), string("16"));
		QCOMPARE(stored("OrthoExport"), string("0"));
		QCOMPARE(stored("CustomSlippyMap"), string("http://a.b/${z} \\="));
		QCOMPARE(gModeratorMode, 1);

		gApplication->HandleCommand(gui_Prefs);
		d = ShownDialog();
		QVERIFY(d && d->findChild<QCheckBox *>("moderator")->isChecked() && d->findChild<QRadioButton *>("feet")->isChecked());
		url = d->findChild<QLineEdit *>("tile_url");
		url->setFocus();
		QTest::keyClicks(url, "x");
		doc.d->TryClose();										// the dialog goes with its document
		QTRY_VERIFY(!d);
		QCOMPARE(gCustomSlippyMap, string("http://a.b/${z} \\=x"));
	}
```

  Move the local struct `Paints` of `previewIsDrawnForEachSelection` out of that test. In `closeByBoxShortcutAndQuit`, right before the last `Quit()`: activate the start window and wait until it is active, then open About and Preferences, and check that both are visible with `ImplOf(mStart)` as parent. The documents go before WED's main loop ends, but dialogs of the start window live until `XQt_Shutdown`, and that is the order to test. `Quit()` clicks the close box, as Exit has no key. In `RunWED`, after `WED_Main`, also count it as a failure if the prefs file lacks one of `use_feet=`, `InfoDMS=`, `FontSize=`, `OrthoExport=`, `CustomSlippyMap=`.
- [ ] **Step 2: Run** `settingsApplyAtOnce`. Expected: fails at `ShownDialog()`, as Preferences is still an `XWin`.
- [ ] **Step 3: Write the dialog.** Each widget starts with the value of its global and sets it in its own signal: `toggled` of `feet` and `dms`, `valueChanged`, `textChanged`, `toggled`. For the address not `editingFinished`: Qt doesn't send it when Esc closes the dialog. After a change of units, coordinates or font size, and in `QDialog::finished`, call `update()` for every `QOpenGLWidget` in `QApplication::allWidgets()`. Before `GUI_SetFontSizes` call `XQt_MakeSharedCurrent()`: it deletes textures. A `QDialogButtonBox` with Close, as in `WED_AboutDialog.qt.cpp`, and shown with `WED_ShowDialog`.
- [ ] **Step 4: Remove** `WED_Settings`, `RadioButton`, `mSettingsWin` and the includes that nothing needs any more. `~WED_Application` has nothing left to do, but check that Qt still ends in `~GUI_Application`. Remove `btn_Radio` and `btn_Check` from `GUI_Button`. Search all of `src`, `test`, `cmake` and `scripts` for `check_buttons` and `about.png`; if only `WED.rc` and `WED.cmake` name them, remove the files and these lines.
- [ ] **Step 5: Run** `settingsApplyAtOnce`, `aboutDialog`, `closeByBoxShortcutAndQuit` on `wayland` and `x11`. Expected: all pass.
- [ ] **Step 6: The same prefs as the old program.** Give `W/baseline-WED` and the new WED a prefs file each with `[preferences]`, `use_feet=1`, `InfoDMS=1`, `FontSize=15`, `OrthoExport=0`, `CustomSlippyMap=http://a.b/c\ d\=e\\f` (the address `http://a.b/c d=e\f`, with a `\` before each special character as `enquote` in `GUI_Prefs.cpp` writes it). Start each with `--mcp` and a scratch `--xsystem`, end it with `execute_command gui_Quit`, and compare the files. Expected: the section `[preferences]` is identical.
- [ ] **Step 7: Commit** `Preferences: a Qt dialog, and changes show at once`.

---

### Task 3: A window whose content is a Qt widget

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWin.qt.h`, `src/UI/XWin.qt.cpp`, `src/GUI/GUI_Application.{h,cpp}`, `src/GUI/GUI_Window.cpp`
- Test: `test/qt/test_xwin.cpp`

**Interfaces (produced):**

```cpp
// XWin.h. For windows made of Qt widgets: replaces the content by widget, which gets all input itself, so none of the callbacks for mouse,
// keys, drags and drawing are called. Resized, Activate, Closed, Timer and the menus are as ever. The window owns widget.
		void	SetWidget(QWidget * widget);

// GUI_Application.h. For the MenuQuery and MenuPicked of a window
bool	MenuQuery(GUI_Commander * window, int cmd, string& ioName, int& ioCheck);
void	MenuPicked(GUI_Commander * window, int cmd);
```

- [ ] **Step 1: Write the failing test** `widgetWindow` in `test_xwin.cpp`: a class derived from `XWin` that overrides only `Closed`, `Activate`, `Resized`, `KeyPressed` and `ClickDown`, each with a line in a log. Its widget has a `QVBoxLayout` with a `QLineEdit` and a `QPushButton`. Check:
  - `GetClientSize` gives the size from the constructor, and `Resized` has reported it.
  - `QTest::keyClicks` to the window's `QWindow` with the focus in the field changes its text, a click on the button sends `clicked`, and the log has neither `KeyPressed` nor `ClickDown`.
  - `Resize(500, 400)` leads to `Resized(500, 400)`, and the widget is 500 x 400.
  - `UpdateNow()` directly after `setText` on a `QLabel` in it: the label gets a paint event before `UpdateNow` returns.
  - The close box leads to one `Closed`; with `false` the window stays.
- [ ] **Step 2: Run** `test/qt/headless.sh wayland build_Release/XWinQtTest widgetWindow`. Expected: doesn't build.
- [ ] **Step 3: Implement.** The callbacks in `XWin.h` get empty bodies instead of `= 0`: `Timer`, `Resized`, `Update`, `Activate`, `ClickDown` to `MouseWheel`, `DragEnter` to `ReceiveFiles`, `KeyPressed`, `HandleMenuCmd` (both return 0). `Closed` stays pure. `XWinQtImpl::SetWidget` sets `content` and the central widget and installs the event filter, but the filter looks only at `Resize` (split `ContentEvent`). No mouse tracking, focus policy, drops or input method for it. In `UpdateNow`, before `repaint()`: if the content has a layout, `activate()` it.
- [ ] **Step 4: Move** the bodies of `GUI_Window::MenuQuery` and `MenuPicked`, with `IsAppCommand` and its comments, to `GUI_Application`; `GUI_Window` calls them with `this`. The checks `IsBusy` for Quit and `IsDialogActive` move with them.
- [ ] **Step 5: Run** all of `XWinQtTest` and all of `WEDQtTest` on `wayland`, `widgetWindow` also on `x11`. Expected: 0 failed. Build `ObjView` and `XGrinder`.
- [ ] **Step 6: Commit** `Window layer: windows made of Qt widgets`.

---

### Task 4: The start window

**Files:**
- Rename: `src/WEDWindows/WED_StartWindow.cpp` to `WED_StartWindow.qt.cpp` (`git mv`, in the commit of this task)
- Modify: `src/WEDWindows/WED_StartWindow.h`, `src/WEDCore/WED_AppMain.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp`, `src/GUI/GUI_Button.{h,cpp}`, `cmake/WED.cmake`, `src/WEDResources/WED.rc`
- Delete: `src/WEDWindows/WED_PackageListAdapter.{h,cpp}`; `startup_btns.png`, `startup_bar.png`
- Docs, in the same commit: `docs/bug-punch-list.md`, `docs/knowledge/wed-core-services.md`, `docs/knowledge/index.md`, `docs/knowledge/log.md`
- Test: `test/qt/WEDQtTest.cpp`, `test/mcp/test_phase1.py`

**Interfaces:**
- Consumes: `SetWidget`, `GUI_Application::MenuQuery/MenuPicked` (Task 3), `WED_Logo` (Task 1), `GUI_QtFocus`.
- Produces: the public functions stay as they are: `ShowMessage`, `OpenPackage`, `CountOpenDocuments`, `GetNthOpenDocument`.

```cpp
class WED_StartWindow : public XWin, public GUI_Commander, public GUI_Listener {
public:
	// as before: constructor, destructor, ShowMessage, OpenPackage, CountOpenDocuments, GetNthOpenDocument
	// overrides, public too: Closed, Activate, MenuQuery, MenuPicked; ReceiveMessage; HandleCommand, CanHandleCommand
private:
	string	Selected(void) const;							// name of the package, "" if there is none
	bool	Select(const string& name);						// and scrolls to it. False if there is no such package.
	void	Fill(void);										// the list, from the package manager and sDocs. Keeps the selection.
	void	ShowPage(void);									// packages, or choose a folder; with folder, version and buttons. Not while a message is shown.
	void	RenamePackage(const string& from, const string& to);
};
```

The widgets, with the object names that the tests use:
- Page `starting`: logo 160 high beside "WorldEditor" in 2.2 times the normal text size, version and copyright; below, centred, the label `status`.
- Page `no_folder`: the same head; the label `why`: "To begin, choose the folder of your X-Plane installation.", or with documents open "The X-Plane folder can't be found. Close all scenery packages to choose another one."; button `choose_first`, "Choose X-Plane Folder...", enabled only without open documents.
- Page `package_page`: at the top the logo, 48 high, "Scenery packages" in 1.5 times the normal size, below it `folder`: "X-Plane <version>, <folder>", or only the folder if the version is "Unknown"; with the full text as its tip, its width ignored by the layout; right the button `choose_folder`, "Choose X-Plane Folder...", enabled only without open documents; else its tip is "Close all scenery packages to choose another folder.", otherwise it has none. Then the list `packages`. At the bottom `new_package`, "New Scenery Package", left, and `open_package`, "Open Scenery Package", right, only enabled with a selection.
- List: no root decoration, uniform row heights, alternating rows, one row selected at a time, edit triggers `SelectedClicked | EditKeyPressed`, its signal `activated` opens the package. Name stretches, the other two columns fit their contents. Contents: "WED Airport", "Airport", "Library" or empty, as in `WED_PackageListAdapter::GetCellContent`. State: "Open" if it is in `sDocs`, else "Disabled" or empty.

- [ ] **Step 1: Write the failing tests** in `WEDQtTest.cpp`.

`kHooks`' first function, for file pickers, counts its calls in a new `static int sFolderAsked`. If a new `static string sFolderAnswer` isn't empty, it copies that to the buffer and returns 1, else 0 as now. `init()` resets both.

Helpers. All names of packages are `string`:
- `NewPackage()`: makes a package with `gPackageMgr->CreateNewCustomPackage()` and returns its name.
- `struct Start`, made from `mStart`. It finds the widgets by object name and has them as members of the same name, and `packages` as `list`; so `choose_folder`, `choose_first`, `new_package`, `open_package`, `folder`, `why`. It sets the style sheet `activate-on-singleclick: 0` on the list, so that the desktop's setting doesn't matter, and calls `Front()`.

| Member of `Start` | Does |
|---|---|
| `Front()` | activates the window and waits until it is active |
| `Names()` | column 0 of all rows, a `QStringList` |
| `State(name)` | text in the column State, a `QString` |
| `Selected()` | name in the selected row, "" if there is none. From the list, as the window's own function is private |
| `Path(name)`, `IsFolder(name)` | its path in `Custom Scenery` of the present X-Plane folder as `QString`; is that a folder |
| `At(name, column)` | middle of the cell, in the list's viewport, after `scrollTo` |
| `Pick(name)` | `QTest::mouseClick` there, column 0 |
| `DoubleClick(name)` | `mouseClick`, `qWait(30)`, `mouseDClick`: the event loop runs between the clicks, as with a real mouse |
| `StartEdit(name)` | `Pick` only if it isn't selected yet, then F2, or Return on the Mac. A click on the selected row would hold F2 back |
| `Editor()` | the `QLineEdit` in the viewport, or null |
| `Rename(name, to)` | `StartEdit`, `setText`, Return in the editor |

`struct OtherFolder` for two tests: a `QTemporaryDir dir` with `Custom Scenery/Other one`, `Resources/default scenery` and in its root a `Log.txt` with the line `X-Plane 12.3.4 (build 1)`. Its `string home` is `gPackageMgr`'s folder at the start. The destructor closes all documents and sets that folder again, before the temporary one goes.

```cpp
	void doubleClickOpensPackage()
	{
		Doc doc = NewDoc();
		sSaveAnswers = { close_Save };
		doc.w->HandleCommand(gui_Close);
		QTRY_VERIFY(!doc.IsOpen());
		Start s(mStart);
		const QPoint cell = s.At(doc.name, 1);					// Contents
		QTest::mouseClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTest::mouseClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTest::qWait(50);
		QVERIFY(!doc.IsOpen());									// two clicks are no double-click
		QTest::mouseDClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTRY_VERIFY(doc.IsOpen());
		CloseAll();
#if !APL														// Return renames there
		s.Front();
		QCOMPARE(s.Selected(), doc.name);
		QTest::keyClick(s.list, Qt::Key_Return);
		QTRY_VERIFY(doc.IsOpen());
#endif
	}

	void newAndOpenButtons()
	{
		Start s(mStart);
		const QStringList before = s.Names();
		QTest::mouseClick(s.new_package, Qt::LeftButton);
		QCOMPARE(s.Names().size(), before.size() + 1);
		const string name = s.Selected();
		QVERIFY(name.find("Untitled ") == 0 && !before.contains(QString::fromStdString(name)) && s.open_package->isEnabled());
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(name), QString("Open"));
		s.Front();
		QTest::mouseClick(s.open_package, Qt::LeftButton);		// open already: its window comes to the front
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		CloseAll();
		QTRY_COMPARE(s.State(name), QString());
	}

	void renamePackage()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();		// CreateNewCustomPackage and its name
		s.Rename(a, "Renamed one");
		QTRY_VERIFY(s.IsFolder("Renamed one") && !s.IsFolder(a));
		QCOMPARE(s.Selected(), string("Renamed one"));

		s.StartEdit("Renamed one");								// not changed
		s.DoubleClick(b);
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(b), QString("Open"));
		QVERIFY(s.IsFolder("Renamed one") && s.IsFolder(b));
		CloseAll();
		s.Front();

		s.StartEdit("Renamed one");								// changed, and ended by a click on b
		s.Editor()->setText("Renamed two");
		s.Pick(b);
		QTRY_VERIFY(s.IsFolder("Renamed two"));
		QTest::qWait(50);
		QCOMPARE(s.Selected(), b);
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(s.State(b), QString("Open"));
		QCOMPARE(s.State("Renamed two"), QString());
		CloseAll();
		s.Front();
		s.Rename("Renamed two", "RENAMED one");
		QTRY_VERIFY(s.Names().contains("RENAMED one"));
		s.Rename("RENAMED one", "Renamed one");					// only upper and lower case: that isn't another package's name
		QTRY_VERIFY(s.Names().contains("Renamed one"));

		s.StartEdit("Renamed one");
		s.Editor()->setText("Half");
		QVERIFY(QDir().mkdir(s.Path("AAA")));
		gPackageMgr->Rescan();
		QTest::qWait(50);
		QVERIFY(!s.Editor() && s.Names().contains("AAA"));
		QVERIFY(s.IsFolder("Renamed one") && s.IsFolder("AAA") && !s.IsFolder("Half"));
		QCOMPARE(s.Selected(), string("Renamed one"));
		QCOMPARE(sAlerts.size(), 0);
	}

	void renameRefused()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		s.Rename(a, b);											// empty: Linux and the Mac would replace it
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(a) && s.IsFolder(b));
		QCOMPARE(s.Selected(), a);
		s.Rename(a, b + "/x");									// would move it into the other one
		QTRY_COMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(b + "/x"));
		s.Rename(a, "");
		QTest::qWait(50);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a));
		QVERIFY(mStart->OpenPackage(a));
		s.Front();
		s.StartEdit(a);
		QVERIFY(!s.Editor());
	}

	void readOnlySceneryFolder()
	{
#if !IBM														// a folder isn't read-only there
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		QFile folder(s.Path(""));
		const QFile::Permissions before = folder.permissions();
		QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
		QTest::mouseClick(s.new_package, Qt::LeftButton);
		const int after_new = sAlerts.size();
		s.Rename(a, "Not possible");
		QTest::qWait(200);
		QVERIFY(folder.setPermissions(before));					// before any check can end the test
		QCOMPARE(after_new, 1);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && s.Names().contains(QString::fromStdString(a)) && !s.Names().contains("Not possible"));
		QCOMPARE(s.Selected(), a);
#endif
	}

	void editMenuInRename()										// GUI_QtFocus gives the Edit menu to the editor
	{
		Start s(mStart);
		const string a = NewPackage();
		auto can = [](int cmd) { string name; int check = 0; return gApplication->DispatchCanHandleCommand(cmd, name, check) != 0; };
		s.StartEdit(a);
		QVERIFY(s.Editor());
		QVERIFY(can(gui_SelectAll) && can(gui_Paste));
		s.Editor()->deselect();
		gApplication->DispatchHandleCommand(gui_SelectAll);
		QCOMPARE(s.Editor()->selectedText().toStdString(), a);
		QTest::keyClick(s.Editor(), Qt::Key_Escape);
		QTRY_VERIFY(!s.Editor() && !can(gui_Paste));
		QVERIFY(s.IsFolder(a));
	}

	void changeFolder()
	{
		OtherFolder other;
		Start s(mStart);
		sFolderAnswer = other.dir.path().toStdString();
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains(other.dir.path()) && s.folder->toolTip().contains(other.dir.path()));
		QVERIFY(s.folder->text().contains("12.3.4"));			// at once: the package manager reads it after its message
		sFolderAnswer += "/Resources";							// not an X-Plane folder
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains("12.3.4"));
	}

	void folderBlockedByDocuments()
	{
		OtherFolder other;
		Start s(mStart);
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());
		Doc docs[2] = { NewDoc(), NewDoc() };
		const QStringList names = s.Names();
		sFolderAnswer = other.dir.path().toStdString();
		auto blocked = [&]
		{
			string name, root;
			int check = 0;
			const bool off = !mStart->CanHandleCommand(wed_ChangeSystem, name, check) && !s.choose_folder->isEnabled() && !s.choose_folder->toolTip().isEmpty();
			mStart->HandleCommand(wed_ChangeSystem);			// what a button sends
			gPackageMgr->GetXPlaneFolder(root);
			return off && sFolderAsked == 0 && root == other.home && s.Names() == names;
		};
		QVERIFY(blocked());
		docs[0].d->TryClose();
		QTRY_VERIFY(!docs[0].IsOpen());
		QVERIFY(blocked());
		docs[1].d->TryClose();
		QTRY_VERIFY(!docs[1].IsOpen());
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());		// at once
		s.Front();												// buttons send their command to the active window
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
	}

	void startWithoutFolder()									// the folder goes away while WED runs, for example with its disk
	{
		struct Away {											// moves it, and back at the end of each part
			string	home, away;
			bool	gone;
			Away()	{ gPackageMgr->GetXPlaneFolder(home); away = home + " away"; gone = QDir().rename(QString::fromStdString(home), QString::fromStdString(away)); }
			~Away()	{ if (gone) QDir().rename(QString::fromStdString(away), QString::fromStdString(home)); }
		};
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		gPackageMgr->Rescan();
		const QStringList names = s.Names();
		auto can = [&](int cmd) { string name; int check = 0; return mStart->CanHandleCommand(cmd, name, check) != 0; };
		{
			Away away;
			if (!away.gone) QSKIP("The system doesn't let the folder be moved");		// Windows
			mStart->Activate(1);
			QVERIFY(s.choose_first->isVisible() && s.choose_first->isEnabled() && !s.list->isVisible());
			QVERIFY(s.why->text().startsWith("To begin"));
			QVERIFY(!can(wed_NewPackage) && !can(wed_OpenPackage) && can(wed_ChangeSystem));
		}
		mStart->Activate(1);
		QVERIFY(s.list->isVisible() && !s.choose_first->isVisible());
		QCOMPARE(s.Names(), names);
		QCOMPARE(s.Selected(), a);

		Doc doc = NewDoc();
		{
			Away away;
			mStart->Activate(1);
			QVERIFY(s.choose_first->isVisible() && !s.choose_first->isEnabled() && !can(wed_ChangeSystem));
			QVERIFY(s.why->text().contains("Close all scenery packages"));
		}
		mStart->Activate(1);
		QVERIFY(s.list->isVisible());
	}
```

  In `test_phase1.py`:
  - Before `new_package`: `capture_screenshot` with `window="start"`, `max_width=0` and a `path` writes a PNG at least 700 wide; with `region="map"` it raises a `ToolError` with `invalid_argument`.
  - After `new_package`: `execute_command` with `wed_ChangeSystem` raises a `ToolError` with `disabled`. This passes today too; it guards against a later change.
- [ ] **Step 2: Run** `doubleClickOpensPackage` and `renamePackage`. Expected: they fail, as `Start` finds no list. Let `Start` give a clear failure instead of a crash if a widget is missing.
- [ ] **Step 3: `WED_AppMain`:** `WED_MakeMenus(&app)` before `new WED_StartWindow(&app)`, `start->SetVisible(true)` for `Show()`, and replace the long comment above `prefs_override` (that the about box or first window holds the textures) by one line: `XQt_Init` keeps the shared context.
- [ ] **Step 4: Write the window.**
  - Constructor: `XWin(0, "WED", xwin_style_centered | xwin_style_resizable, 0, 0, 700, 500)`, `SetWidget`, `SetMenuBarModel(gApplication->GetMenus(), true)`, listens to `gPackageMgr`, one `GUI_QtFocus` on the central widget (delete it first in the destructor), `FocusChain(1)`.
  - The model derives from `QStandardItemModel` and overrides `setData`: for `Qt::EditRole` it changes nothing itself. If the text is empty or unchanged it returns false; else it queues `RenamePackage(old, new)` with `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`, with an object as context that is deleted with the window, and returns true.
  - The model also overrides `buddy()`: the same row, column 0. So F2 and a second click edit the name from every column.
  - `RenamePackage(from, to)`, in this order:
    - Find the index `n` of `from`. If it isn't there or is open now, do nothing.
    - `/` or `\` in `to`: `DoUserAlert("The name of a package can't contain / or \\.")`, and stop.
    - A package other than `n` has the name `to`, compared with `strcasecmp` as in `CreateNewCustomPackage`: `DoUserAlert("There is already a package with this name.")`, and stop.
    - `const bool was = Selected() == from;`, `RenameCustomPackage(n, to)`, and then only `if (was)`: `Select(from) || Select(to)`. After a failure `from` still exists, after a success only `to` does. If the user has clicked another package in the meantime, that one stays selected. Don't use `n` any more: during an alert WED may read the folder again and sort the list.
  - `Fill` replaces all rows. Only the name is editable, and only if the package isn't open. Call it, and then `ShowPage()`, for both messages of the package manager and each time `sDocs` changes. The old code returns early for `msg_DocumentDestroyed` and leaves its buttons as they were: don't copy that.
  - Buttons and `activated` go through `DispatchHandleCommand`, as the old buttons did. `HandleCommand`, `CanHandleCommand`, `OpenPackage`, `ReceiveMessage` for documents and `ShowMessage` keep their logic, with `Selected()` in place of the adapter. The lock on a package is now "is in `sDocs`".
  - `Closed` as before. `Activate(1)`: `FocusChain(1)` unless it is in the chain, `Rescan()`, `ShowPage()`. The last because `Rescan` doesn't report a folder that is gone. `Activate(0)` does nothing; the old one rescanned there too.
  - `ShowPage` chooses the page and sets `folder` with its tip, `why`, the tip of `choose_folder` and which buttons are enabled. Call it also at the end of `wed_ChangeSystem`: `Rescan` sends its message before it reads the version, so what was set for the message still has the old version.
  - `wed_ChangeSystem`: `CanHandleCommand` returns `sDocs.empty()`. `HandleCommand` starts with `if (!sDocs.empty()) return 1;`, as buttons don't ask first. No alert, and the picker doesn't open.
  - `ShowPage` does nothing while a message is shown. The window becomes active, and the package manager reports, in the middle of the start-up; without this the window would jump between messages and list.
  - `wed_NewPackage`: `CreateNewCustomPackage` gives -1 after its alert. Then stop: `GetNthPackageName(-1)` reads outside of its list.
  - `ShowMessage(text)`: page `starting` with the text, `UpdateNow()`. `ShowMessage("")`: `ShowPage()`, then the recent package or `--package` as before; the focus goes to the list or to `choose_first`.
- [ ] **Step 5: Look at the start** before the other steps, on `wayland` and `x11`: each message appears, whole and at the same place, no other page shows up between them, and the change to the list doesn't flicker. `sleep` in a temporary copy of `ShowMessage` helps to see them; take a picture of the screen for each.
- [ ] **Step 6: MCP.** In `capture_screenshot` the window "start" is an `XWin` without `RequestCapture`. Region "map" gives `invalid_argument` as now; "window" and "full" are both the whole window, from `GrabWindow`. `GetVisible()` replaces `IsVisibleNow()` there. Change the tool's description, and leave the note about the mouse out of the answer.
- [ ] **Step 7: Remove** the adapter, `btn_Web` and the two pictures after a search through `src`, `test`, `cmake` and `scripts` for their names; their lines in `WED.rc` and `WED.cmake` go too. In the tests remove the include of the adapter; helpers that only the old test used go too.
- [ ] **Step 8: Run** all of `WEDQtTest` on both modes, the MCP phases 1 to 3 (`test/qt/headless.sh wayland python3 test/mcp/test_phase1.py build_Release/WED`), and parity: `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Expected: 0 failed, `0 failure(s)`, `0 difference(s)`.
- [ ] **Step 9: Commit** `Start window: a Qt widget with a real list of packages`. In the same commit:
  - `docs/bug-punch-list.md`: remove "Start window: a double-click can open the wrong package" and "Block changing the X-Plane folder while documents are open".
  - `docs/knowledge/wed-core-services.md`, "Changing the X-Plane folder with documents open leaves mixed state": it is blocked now, where, and how; keep the list of what would go wrong, as the reason. New heading: "The X-Plane folder can't be changed with documents open". Correct the entry and its link in `docs/knowledge/index.md`, and search `docs/` for the old anchor `changing-the-x-plane-folder-with-documents-open`. One line in `log.md`.

---

### Task 5: Checks by hand, and the documents

**Files:**
- Modify: `docs/knowledge/` `wed-core-services.md`, `wed-ui-panes.md`, `gui-framework.md`, `wed-mcp.md`, `utils-platform-and-files.md`, `index.md`, `log.md`; `docs/superpowers/qt-widgets/decisions.md`, `slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 5 only); `src/WEDDocs/index.markdown`

- [ ] **Step 1: By hand on the virtual display,** with real mouse and key events (`W/run-plan7/lib7.py`, `sess.sh`) and pictures that you look at, with `W/real-xp`. Dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11.
  - Start without a prefs file and without `--xsystem`; choose a wrong folder, then a right one.
  - Arrow keys, Home, End, a typed name, Tab to the buttons, F2, Esc, Return, double-click, a second slow click. Make the window as small as it gets, and maximise it.
  - Open a package, then another. The button for the folder is grey, its tip appears, and the menu item is grey. Close both. The start window is there, and the state column is right.
  - Preferences from the start window and from a document. Change the units with an object selected: map and properties change at once. The text below the library preview changes with the next selection, or for some files not before the next start: only note it. Each font size from 10 to 18 with the arrows of the box. A custom URL, then the menu for custom maps.
  - About: click a link, copy text, Esc. Change the desktop between light and dark (`W/merge-dbus/dark.sh`) with About, Preferences and the list open.
  - Close the start window's box with a changed document: it asks, Cancel keeps all, Save ends WED.
  - A desktop with single click (`SingleClick=true` in `[KDE]` of `kdeglobals`): one click opens. F2 after moving with the arrows renames.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 2: AddressSanitizer,** if an ASan build is at hand (`slice-report.md` says what a copy needs): the tests of Tasks 1, 2 and 4 and `closeByBoxShortcutAndQuit`. Expected: no report. If there is none, say so in the report.
- [ ] **Step 3: Knowledge articles.** Search `docs/knowledge` for `WED_Settings`, `WED_AboutBox`, `WED_StartWindow`, `PackageListAdapter`, "start window", "first GL window"; correct each hit that is out of date. Add:
  - gui-framework.md: `XWin::SetWidget` and what such a window must do itself (menu bar, `MenuQuery`, `FocusChain`, `GUI_QtFocus`); modeless dialogs: parent, deletion, `IsDialogActive`, why `editingFinished` isn't enough.
  - wed-ui-panes.md: the start window's pages; rename from the event loop, and why.
  - wed-core-services.md: start-up order, menus first; settings apply at once, are written when WED ends, and who is drawn again.
  - wed-mcp.md: the start window's picture. index.md: the new files' places. log.md: one line per article.
- [ ] **Step 4: Decisions,** from the next free number, in the form Question, Options, Choice, Reason, Reverse: start window stays an `XWin` (Design 1); dialogs modeless with a parent (3); commands refused under a dialog (4); drawing after a change, URL (5); font size label (6); opening by `activated`, renaming, order, refused names (7); no change of the folder with documents open (10).
- [ ] **Step 5: User manual** (`src/WEDDocs/index.markdown`): the start window's description around figures 1 and 2 (place of the buttons, the page without a folder, order of the columns, "Open", how to rename); where it says how to switch between several installations, and in the table of menu commands at "Change X-System Folder": close all packages first; and the preferences below figure 7 (changes show at once; the font size counts for map and tables). The pictures there are of the old windows; list them in the report.
- [ ] **Step 6: Report.** In `slice-report.md`: part 5 done, results of the test runs in its table's form, pictures of the start window in light and dark, "What users notice" from above, and the list below. In the main plan note at part 5 where the detailed plan is.
- [ ] **Step 7: Commit** `Docs: part 5, start window and simple dialogs`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts. `WED.rc` has four lines less: WED must link on Windows, and the logo must appear in the start window and in About.
2. Mac: Return on a package renames, Cmd+O opens, also with the start window as the only one.
3. Mac: About and Preferences in the app menu, from the start window, from a document and with the other dialog open. Quit from the app menu with a dialog active.
4. Mac: with the cursor in the tile URL, Cmd+X, C, V, A and Z change the text. `Edit > Cut` from the menu with the mouse is grey and leaves the document alone.
5. Mac: the menu bar with the start window active has all menus.
6. Windows: Alt and arrow keys in the start window's menu; Alt+F4 in both dialogs closes only the dialog.
7. Light and dark, also with the change while WED runs; 150 % and 200 %; moving the start window to a screen with another scale. The logo may be softer above 100 %, as its picture is only 206 pixels high.
8. The start-up messages appear, and the window doesn't jump.
9. Rename a package that Explorer or X-Plane has open on Windows: one alert, the old name stays.
10. A dialog stays in front of its window, and WED comes back to a window of its own after it closes.

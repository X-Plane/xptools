# Decision log of the Qt widgets

One entry per open choice, in this form:

    ## <number>. <title> (<date>, Task <n>)
    - **Question:**
    - **Options:**
    - **Choice:**
    - **Reason:**
    - **Reverse:**

## 1. `headless.sh` tests X11 on KWin's Xwayland (2026-12-24, Task 1)

- **Question:** which X server do the local X11 runs use?
- **Options:** Xvfb with openbox, as `build_qt.yml` does; Xwayland inside the virtual KWin.
- **Choice:** Xwayland. CI keeps Xvfb.
- **Reason:** one script and one set of programs for both modes. The two setups can give different results, so name the setup
  when a test passes in only one of them.
- **Reverse:** the `x11` branches in `test/qt/headless.sh`.

## 2. No reference pictures of the dialogs that use the network (2026-12-24, Task 1)

- **Question:** how are the Gateway import, Gateway export and metadata update dialogs recorded?
- **Options:** open them against the real servers; leave them out.
- **Choice:** left out, and listed in `baseline.md`.
- **Reason:** an automatic run should not contact the public Gateway.
- **Reverse:** take the pictures by hand from a build of the baseline commit.

## 3. WED reads the names of the panels in a stored layout itself (2026-12-24, Task 2)

- **Question:** how does `SetPanelLayout` see that a layout is for other panels? `QMainWindow::restoreState` takes any layout: it
  leaves a missing panel where it is, keeps room for an unknown one, and returns true for both.
- **Options:** read the names from Qt's data; store a list of names beside Qt's layout; restore first and undo it if it is wrong.
- **Choice:** read the names (`LayoutFits` in `XWinPanels.qt.cpp`).
- **Reason:** the layout stays the plain `saveState(1)` of the plan, and a wrong one never touches the window. The format is private to
  Qt, but Qt is linked statically and has to read old layouts, and tests notice a change. The worst case is a forgotten layout.
- **Reverse:** put the names in front of the text in `GetPanelLayout`, and compare those.

## 4. Ctrl+Z in a text field never reaches the document, but Undo from the menu can (2026-12-24, Task 3)

- **Question:** what do Undo and Redo do when the focused text field has nothing to undo or redo? The plan's rule passes the commands
  on to the document. It also says that Ctrl+Z while the user types in the search field never changes the scenery.
- **Options:** key and menu both go to the document; both do nothing; the key stays in the field and the menu command goes on.
- **Choice:** the last one. `QLineEdit` keeps these keys by itself; `GUI_QtFocus` passes on the command.
- **Reason:** holding Ctrl+Z in the search field can't undo work in the scenery, and it is Qt's default. Picking Undo in the menu is
  deliberate, and the item then shows the name of the document's change. On the Mac the menu bar might take the key first; not tried yet.
- **Reverse:** to keep the menu command in the field too, return 1 for `gui_Undo` and `gui_Redo` in `GUI_QtFocus::CanHandleCommand`.

## 5. `GUI_QtFocus` passes the unused keys of all widgets in a panel (2026-12-24, Task 3)

- **Question:** who calls `XQt_PassKeyToWindow`?
- **Options:** each widget, in its `keyPressEvent`; a filter on the panel, where Qt brings every key that a child ignored.
- **Choice:** the filter. A widget can still call the function itself for a key that it would otherwise use, such as a letter in a list.
- **Reason:** standard widgets such as combo boxes need no subclass. The panel itself should be a plain container: if it takes the
  focus, it has to pass its keys itself.
- **Reverse:** remove the `KeyPress` part of `GUI_QtFocus::eventFilter`.

## 6. The triangle and the indent of a table come from the Qt style (2026-12-24, Task 4)

- **Question:** how does `GUI_TableView` draw the triangle that opens a row, and how wide is one step of the indent?
- **Options:** `disclose.png`, 15 pixels wide, with 12 pixels per step, as in the old lists; the triangle and the step of the style's tree views.
- **Choice:** the style's. The triangle and one step have the same width, 20 pixels in most styles.
- **Reason:** native look, and it follows light and dark mode. A row without a triangle keeps no room for one, as before: a table can't
  know if any other row has one. So the text of a file starts below the text of its folder.
- **Reverse:** `IndentStep` and the `PE_IndicatorBranch` part of `CellDelegate::paint` in `GUI_TableView.qt.cpp`.

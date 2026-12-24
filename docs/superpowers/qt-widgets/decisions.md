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

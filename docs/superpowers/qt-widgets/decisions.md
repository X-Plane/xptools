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

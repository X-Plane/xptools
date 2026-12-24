# Task 14, Step 4: a clean Linux system (2026-12-24)

**The programs that CI builds have not been started.** Downloading the
artifact needs a GitHub login, which was not available. Building on Ubuntu 22.04 instead would mean compiling Qt there.
What was tested is a local build with the same lockfile. The package lists come from that build.

## What was used

| | |
|---|---|
| Programs | WED, ObjView and XGrinder, built on Fedora 45 (glibc 2.44) from 3a443b00c, Release |
| Fedora 45 | the programs unchanged |
| Ubuntu 22.04 (glibc 2.35), 26.04 (2.43) | **substitute:** these programs need glibc 2.44, so copies were pointed at Fedora's glibc and libstdc++. All other libraries were Ubuntu's own. ObjView and XGrinder also ran unchanged on 26.04, on X11 |
| CI run for the comparison | 51476376658, commit 1d28d297c, artifact `qt-ubuntu-22.04`. Only its public step results were read |
| Displays | Xvfb with openbox, and headless Weston, in a **separate** container, so that their packages could not hide a missing one. Software rendering, no network, no D-Bus. Wayland runs had no X server and X11 runs no Wayland |

## Results

"Desktop" is what the desktop's packages lack, from a simulated install (`ubuntu-desktop-minimal`, `kubuntu-desktop`, Fedora's
Workstation and KDE groups). No real desktop was installed.

| System | Program | Without packages | Packages to install on a desktop | X11 | Wayland |
|---|---|---|---|---|---|
| Ubuntu 22.04 | WED | `libGLU.so.1`, exit 127 | `libxcb-cursor0` | pass, package saved | pass, package saved |
| | ObjView | `libGLU.so.1`, exit 127 | same | pass | **no title bar** |
| | XGrinder | `libOpenGL.so.0`, exit 127 | same | pass | pass |
| Ubuntu 26.04 | WED | `libGLU.so.1`, exit 127 | `libglu1-mesa libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-xkb1` | pass, package saved | pass, package saved |
| | ObjView | `libGLU.so.1`, exit 127 | same | pass | **no title bar** |
| | XGrinder | `libOpenGL.so.0`, exit 127 | same, but `libopengl0` is enough instead of `libglu1-mesa` | pass | pass |
| Fedora 45 | WED | `libGLU.so.1`, exit 127 | none | pass, package saved | pass, package saved |
| | ObjView | `libGLU.so.1`, exit 127 | none | pass | **no title bar** |
| | XGrinder | `libOpenGL.so.0`, exit 127 | none | pass | pass |

- Kubuntu lacks nothing, on 22.04 and 26.04.
- The full lists for a system without a desktop are in `Building.md`.
- "Package saved" means: new package, create an airport, save, close, quit, through WED's MCP server; `earth.wed.xml` was there and
  WED ended with 0. The pictures were looked at.

## What a user sees

| Missing | Message | Exit code |
|---|---|---|
| a library | `WED: error while loading shared libraries: libGLU.so.1: cannot open shared object file: No such file or directory`. It names only the first one | 127 |
| a new enough glibc | `version 'GLIBC_2.44' not found (required by ...)` | 1 |
| a display | Qt: `could not connect to display`, then `This application failed to start because no Qt platform plugin could be initialized. Reinstalling the application may fix this problem.` | ObjView, XGrinder 134 (abort); **WED 0** |
| a GL driver (22.04 without `libgl1-mesa-dri`) | WED and ObjView: an alert, "OpenGL could not be started." XGrinder uses no OpenGL and works | 1 after OK |
| fonts | the program runs, but Qt's text (menus, alerts) is only squares, see finding 3. WED's own text is fine | - |
| keyboard data (`xkb-data`), Wayland | the window appears; `failed to create xkb context` in the terminal. Typing was not tried | - |

These messages go to the terminal. Someone who starts the program from a file manager sees nothing, except for the alert.

## Libraries

- **Linked, all from the system:** `libGLU` (not XGrinder), `libOpenGL`, `libEGL`, `libwayland-client`, `-cursor` and `-egl`, `libSM`, `libICE`,
  `libX11`, `libX11-xcb`, `libxcb` and its `cursor`, `icccm`, `image`, `keysyms`, `randr`, `render`, `render-util`, `shape`, `shm`, `sync`,
  `xfixes` and `xkb`, `libstdc++`, `libgcc_s`, `libm`, `libc`. No RPATH, no Qt, nothing from Conan.
- **Both sets are always needed:** without the xcb libraries the programs don't start on Wayland either, and the other way round.
- **glibc:** CI's own checks passed for 1d28d297c: nothing newer than 2.35, and Qt linked statically. The local build needs 2.44, so a program built on
  Fedora 45 is not for others.
- **Opened at run time (WED on Fedora, `LD_DEBUG=files`):** only `libEGL_mesa`, by `libEGL`, which brings Mesa's driver. Qt
  itself opened nothing.
- **fontconfig, xkbcommon** are inside the programs. They read `/etc/fonts` and `/usr/share/X11/xkb`.
- **D-Bus and the desktop portal are not used.** The programs contain no D-Bus code and no portal plugin, so file dialogs are always
  Qt's own. Without a portal, WED's folder dialog opened on Fedora and Ubuntu 22.04 (X11).

## Findings (nothing changed in the code)

1. **ObjView has no title bar on Wayland under Weston**, so it can't be moved or closed with the mouse. The window is 600x600, with a white
   edge of 3 pixels at the left and bottom: the picture is moved by the size of the frame, but the window did not grow by it, so the title
   bar and right edge are cut off. WED and XGrinder are fine. ObjView is the only one without a menu bar; whether that is
   the cause is not known. GNOME also leaves the title bar to the program, so it may look the same there: check it. KWin draws its own.
2. **WED ends with 0 after a crash.** `Initializer::_handle_signal` in `src/linuxinit/initializer.cpp` calls `exit(0)` for SIGSEGV and SIGABRT, and
   prints nothing. This is from 2010, so native WED has it too. Smallest fix: restore the default handler and `raise(signal)`
   for those two.
3. **Two messages don't help the user:**
   - Without fonts, the alert "OpenGL could not be started." is only squares. Seen on Ubuntu 22.04 without fonts and driver. Every
     desktop has fonts. Smallest fix: also print the text of the alert to the terminal.
   - Without a display, Qt says that `xcb-cursor0 or libxcb-cursor0 is needed`, although it is installed, and that reinstalling may
     help. It is Qt's text. Low priority.
4. **Fedora 45: 90 `Fontconfig warning` lines at every start.** The fontconfig inside the programs doesn't understand the system's newer
   configuration. The text looks right. A newer fontconfig in Conan would fix it.
5. **On X11 every start prints `Could not load the Qt platform plugin "wayland"`**, because the program tries Wayland first. Harmless.
6. **Only the first missing library is named.** `Building.md` gives the `ldd` command for all of them.
7. `Building.md` no longer said that WED doesn't link with Qt: e05b9814f had already corrected it. `task-17.md` still mentions it.

## Packages for building

- Ubuntu 22.04: the list in `Building.md` is what CI adds to GitHub's image, minus what Conan installs. That image already has
  many more tools than a clean Ubuntu.
- In clean containers of Ubuntu 22.04 and Fedora 45 with these tools, a compiler, CMake and Python (on Fedora also `perl`), Conan stopped at the first missing package and named it
  (`check`, the default), and installed them all with `mode=install`. It was stopped before it compiled anything, so **a full build on a clean system is unverified** for both.

## Unverified

- Starting the programs from CI, and that they link exactly the same libraries as the local build. To do: log in with `gh`, run
  `gh run download 51476376658 -n qt-ubuntu-22.04`, then `ldd` and a start in `ubuntu:22.04` with the packages above.
- Real desktops, GNOME, real GPUs and NVIDIA's driver. The lists use Mesa.
- File dialogs on Wayland.

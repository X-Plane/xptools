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

## Findings

1. **ObjView had no title bar on Wayland under Weston.** Fixed, see "GNOME" below. The tables above are from before the fix.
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

## GNOME (follow-up)

GNOME Shell ran headless in containers: Wayland, software rendering, no Xwayland, mouse events sent through the shell itself. WED, ObjView and XGrinder were the
local build with the fix below; on Ubuntu again with Fedora's glibc and libstdc++. Scales 1, 1.5 and 2.

| | GNOME 42 (Ubuntu 22.04) | 46 (24.04) | 50 (26.04) | 51 (Fedora 45) |
|---|---|---|---|---|
| Title bar with its buttons | yes | yes | yes | yes |
| Move, resize, maximise button and back, close | pass | pass | pass | pass |
| Double-click on the title bar | does nothing | does nothing | does nothing | does nothing |
| WED's menus and folder dialog | pass | pass | pass | pass |
| Size of a WED document window that opens maximised | **1024x768 instead of the full screen** | full | full | full |
| Clicks in the document window (border between two tool buttons, also after maximising and back) | exact | exact | exact | exact |

"Exact": the border was at the same place in every state, within one pixel.

**Why ObjView's title bar was missing.** It isn't ObjView's fault. Qt makes the EGL surface current and only then gives it its new size. Mesa has
taken the buffer for the frame by then, so the first frame after a change of size still has the old one. For a new window that is the
size without the title bar. The next frame is right, but ObjView draws only one if nothing activates its window. WED draws several,
and XGrinder uses no OpenGL.

**Fix:** a GL window on Wayland draws a second frame after it is shown (`src/UI/XWinGL.qt.cpp`). `test/qt/title_bar.py` reads the sizes
from libwayland's log: ObjView failed before the fix (picture 600x600, window 606x633) and passes now. CI runs it under Weston.

**It isn't only software rendering.** On an AMD GPU with Mesa under KWin, the first frame of WED's document window was late in the same way. KWin draws the title
bars itself, so the missing title bar was not seen on a GPU.

**Open: GNOME 42.** It cuts a window to the size of its first picture, and then asks the program for that size. The log shows it: GNOME asks for
1600x968, Qt's first picture is 1024x768, GNOME asks for 1024x768. So WED's document windows count as maximised but
are small, and ObjView's and WED's start window lose the height of the title bar. A second frame can't repair that. Pressing the maximise button twice does. A real fix
is in Qt: set the size before the surface is made current. But Qt does it in this order on purpose, for NVIDIA's driver. GNOME 46 and later are fine.

**Another decoration?** None in the package: it has only `bradient`. Qt 6.12.1 also has `adwaita`, which looks like GNOME's own title bars and
which Qt prefers on GNOME. It needs QtSvg and D-Bus, and both are switched off in our package. It was not tried. Bradient has no code for the double-click.

**Ubuntu 22.04 build:** not done. conan-center has two Linux packages of this Qt, both without Wayland and EGL, and the local one needs a newer glibc.
So it would mean compiling Qt.

## Unverified

- Starting the programs from CI, and that they link exactly the same libraries as the local build. To do: log in with `gh`, run
  `gh run download 51476376658 -n qt-ubuntu-22.04`, then `ldd` and a start in `ubuntu:22.04` with the packages above.
- Real desktop sessions, GNOME on a real GPU, and NVIDIA's driver. The lists use Mesa.
- File dialogs on Wayland, apart from WED's folder dialog.

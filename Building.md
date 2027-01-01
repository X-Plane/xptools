The X-Plane Scenery Tools are available as source code, as well as binaries. This article describes how to get, compile, and modify the scenery tools code. See also the [Scenery Tools Bug Database](http://developer.x-plane.com/scenery-tools-bug-database/ "Scenery Tools Bug Database").

## Contents

- [Setting Up Your Build Environment](#setting-up-your-build-environment)
    - [macOS](#macos)
    - [Windows](#windows)
    - [Linux](#linux)
- [Getting the Source Code](#getting-the-source-code)
- [Compiling the Program](#compiling-the-program)
    - [Generating projects](#generating-projects)
    - [Building from the command line](#building-from-the-command-line)
    - [Building WED with a modified Qt](#building-wed-with-a-modified-qt)
    - [At an update of Qt](#at-an-update-of-qt)
    - [Build configurations and DEV](#build-configurations-and-dev)
    - [Available tools](#available-tools)


## Setting Up Your Build Environment

The X-Plane scenery tools code (XPTools) can be compiled for Mac, Windows, or Linux. Before you can work on the tools, you may need to get/update your development environment.

You will need a command-line version of [CMake](http://www.cmake.org/) installed. On macOS, download it from the CMake website: [Homebrew](https://brew.sh)'s `cmake` is 4.x, see the note below.

*Note: CMake 4.0 removed backward compatibility with version older than 3.5. This causes issues with some third-party libraries we are using. Please install a CMake version prior 4.x. The exception is Visual Studio 2026, which needs CMake 4.2 or newer; `cmake.ps1` works around the compatibility issue there.*

### macOS

To build on macOS, you’ll need Xcode ([free in the Mac App Store](https://apps.apple.com/us/app/xcode/id497799835?mt=12)) with a compiler for C++20. You need the macOS 26 SDK or newer, because the Qt that Conan downloads is built with that; with an older one, linking stops with `_NSAccessibilityLanguageAttribute` undefined. CI uses Xcode 26.3 on macOS 15. The programs run on macOS 14.4 or later.

You also need Conan 2: `brew install conan`. It needs no profile of its own, `cmake.sh` uses ours. For `GENERATOR=Ninja`, also
`brew install ninja`. The CMake app from the website has its command-line version inside:
`export PATH=/Applications/CMake.app/Contents/bin:$PATH`.

### Windows

Building on Windows requires [Visual Studio](https://visualstudio.microsoft.com/vs/features/cplusplus/) 2022 or 2026 (the free Community edition is fine).

In addition to the standard installation of Microsoft Visual Studio Community, you’ll also need some kind of Git client; [Git GUI](http://msysgit.github.io/) is a simple choice, and the `git` commands listed here will work in the “GIT Bash” shell that comes with it. Run `cmake.ps1` in PowerShell.

You also need Python with Conan 2: `pip install conan`. It needs no profile of its own, `cmake.ps1` uses ours.

### Linux

You need a compiler for C++20 (CI uses GCC 11), CMake, Python with Conan 2, and:

* Ubuntu 22.04: `sudo apt install ninja-build pkg-config m4 autoconf automake libtool`, which is what CI adds to GitHub's image
* Fedora: the same tools (`pkgconf-pkg-config` instead of `pkg-config`); not tried on a clean system

Conan checks for the development files of X11, OpenGL and EGL, and stops at the first missing package. To let it install them,
add these lines to `~/.conan2/global.conf`:

    tools.system.package_manager:mode=install
    tools.system.package_manager:sudo=True

#### Running the programs

Qt is inside the programs; the other libraries come from the system. Most desktops have nearly all of them:

* Ubuntu 22.04: `sudo apt install libxcb-cursor0`
* Ubuntu 26.04: `sudo apt install libglu1-mesa libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-xkb1`
* Kubuntu, and Fedora 45 with GNOME or KDE: nothing to install

On a system without a desktop:

* Ubuntu: `sudo apt install libglu1-mesa libegl1 libgl1-mesa-dri libsm6 libwayland-cursor0 libwayland-egl1 libxcb-cursor0
  libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 libxcb-xkb1 fontconfig-config fonts-dejavu-core xkb-data`
* Fedora: `sudo dnf install mesa-libGLU libglvnd-egl libSM libwayland-cursor libwayland-egl xcb-util-cursor xcb-util-keysyms
  xcb-util-wm fontconfig dejavu-sans-fonts xkeyboard-config`

All are needed on both Wayland and X11. If a library is missing, the program names it in the terminal and stops; started from a
file manager it shows nothing. `ldd WED | grep "not found"` lists all that are missing. A program built on one system doesn't
start on one with an older glibc.

## Getting the Source Code

The source code now lives on [GitHub](https://github.com/X-Plane/xptools)! You can browse the code online, download it, or clone it using all of the standard GitHub techniques. Clone the complete repo like this:

    git clone https://github.com/X-Plane/xptools.git

If you don’t want a complete clone of the code, you can of course use GitHub to just download a ZIP of the most recent code, or download any major release; binary tools releases have matching tags in the repo.

## Compiling the Program

The scenery tools source code depends on a large number of third party libraries; to make cross-platform development easier, we are using Conan to install those for you.

### Generating projects

Go to the Scenery Tools root directory (same dir as these instructions) and run:

Linux / macOS:

    ./cmake.sh

Windows (PowerShell):

    ./cmake.ps1

`cmake.sh` runs `conan install` and CMake for three configurations, each in its own directory:
`build_Debug`, `build_RelWithDebInfo` and `build_Release`. The generator defaults to Xcode on
macOS and Ninja on Linux; override it with `GENERATOR=Ninja ./cmake.sh` (or pass it as the first
argument).

`cmake.ps1` installs Conan dependencies for all three configurations and generates a single
Visual Studio solution in `vs_build`: `xptools.sln`, or `xptools.slnx` with Visual Studio 2026. It uses Visual Studio 2022 when installed, otherwise 2026; when
switching from one to the other, pass `-Clean`. With 2026 you also need
the "MSVC v143" build tools component, as our Conan profile says `compiler.version=194`. Pass `-BuildType Debug` to configure a debug build
(the default is `Release`), `-Clean` to start over, and `-ConanProfile <name>` to use a non-default
Conan profile.

The programs use Qt, which is linked statically. On macOS and Windows Conan downloads it ready-made. Linux compiles it the first time,
which takes long, and so does Windows for Debug. `WEDQtTest`, WED's own tests, is not in the default build.
On Linux, `test/qt/run_wed_tests.py` runs all of them on X11 and Wayland, without touching your screen. It needs KWin 6, Xwayland, `bwrap` and `gdbus`.
On Windows, `python test/qt/run_wed_tests_here.py vs_build/Release/WEDQtTest.exe` runs them side by side on hidden desktops. It overwrites the clipboard.

On a Linux PC with 24 threads (Ubuntu 26.10, GCC 15.3, CMake 4.3.4) and an empty Conan cache, `BUILD_TYPES=Release ./cmake.sh` took 17 minutes, 5 of
them for Qt, and building all tools just over 1 minute. Conan builds the many small libraries one after the other, mostly on one core. Its
cache was 27 GB afterwards. `m4`, `autoconf`, `automake` and `libtool` were not installed there, and not needed.

**If you have build folders from before WED used Qt, delete them first** (on Windows, pass `-Clean`): they remember old settings, such
as the oldest macOS that the programs run on.

Both scripts read this environment variable:

* `BUILD_TYPES`: the configurations to install, for example `Release`. Default: all three. On Windows use `Release` unless you need
  a debug build, as otherwise Conan also compiles a Debug Qt. On macOS Conan never compiles Qt, but `Debug` and `RelWithDebInfo` each
  make it compile about 30 other libraries; `Release` only a few. In PowerShell: `$env:BUILD_TYPES = "Release"` before `./cmake.ps1`.
  With `./cmake.ps1 -BuildType Debug`, `Debug` is enough.

`cmake.sh` also reads `CONAN_PROFILE`, the name or path of the Conan profile to use. The default is the matching
file in `conan/profiles`.

### Building from the command line

    cmake --build build_Release --config Release --target WED       # macOS / Linux
    cmake --build vs_build --config Release --target WED            # Windows

Omit `--target` to build every tool. With Xcode `--clean-first` doesn't clean: it refuses, and still ends with 0. Delete the build folder and run `./cmake.sh` again instead. On macOS you can instead open the generated Xcode project in
`build_<Config>`; on Windows, open the solution in `vs_build`.

### Building WED with a modified Qt

Qt is linked statically. To use your own version, add your change as a patch to Conan's recipe for
Qt and put the changed recipe in `conan/qt.lock`. Our scripts need no changes.

* **Windows: tried** with Qt 6.12.1, Conan 2.35.0, Visual Studio 2026 with the v143 build tools, and a new, empty Conan
  cache in a folder with a short path. On a PC with 24 threads it took about 10 minutes, 8 of them for Qt and its 450 MB of source. It needs about 13 GB for Conan's
  cache and 1 GB next to it. Most of the cache is Qt's build folder, which `conan cache clean "qt/*" --build` removes (not tried).
* **macOS: only steps 1 and 3 to 5 tried,** with a small test patch and a Conan cache of its own. Conan then plans to compile the changed Qt, but
  that and step 6 were not tried. To compile, Qt 6.12.1 asks for Xcode 16 and the macOS 15 SDK, or newer. That is less than its ready-made
  package needs, see [macOS](#macos).
* **Linux: not tried.** The steps follow from `cmake.sh`, which uses the same lockfile.

Run everything from the Scenery Tools root directory. The first three steps make files next to it, not in it.

1. Get the recipe that the lockfile names, and copy its two parts into one folder.

   This uses an empty Conan cache of its own in `../qt-recipe-cache`. Windows (PowerShell):

       $qt = "qt/6.12.1#8eeb055e3890de492734a993527d2248"      # from conan/qt.lock, without the % and what follows
       $oldHome = $env:CONAN_HOME
       $env:CONAN_HOME = "$PWD/../qt-recipe-cache"
       conan download $qt -r conancenter --only-recipe
       $recipe = conan cache path $qt
       $patches = conan cache path $qt --folder export_source
       $env:CONAN_HOME = $oldHome
       if ($recipe -and $patches) {
           Copy-Item -Recurse $recipe ../qt-recipe
           Copy-Item -Recurse "$patches/*" ../qt-recipe
       } else { Write-Error "The recipe is not complete, nothing was copied. Delete ../qt-recipe-cache and try again." }

   macOS / Linux (tried on macOS):

       qt="qt/6.12.1#8eeb055e3890de492734a993527d2248"
       (
         export CONAN_HOME="$PWD/../qt-recipe-cache"
         conan download "$qt" -r conancenter --only-recipe &&
         recipe="$(conan cache path "$qt")" &&
         patches="$(conan cache path "$qt" --folder export_source)" &&
         cp -R "$recipe" ../qt-recipe &&
         cp -R "$patches/." ../qt-recipe
       )

   The cache has to be empty: if it has the recipe from an earlier build with Qt, `conan download` skips it, and the second part is missing.
   `conancenter` is the name Conan gives to its default server; `conan remote list` shows yours.

2. Get Qt's source, change it, and save the change as a patch. WED uses only the `qtbase` part of Qt.

       git clone --depth 1 --branch v6.12.1 https://github.com/qt/qtbase.git ../qtbase

   Edit the files in `../qtbase`, then:

       git -C ../qtbase diff --output=../qt-recipe/patches/my-change.patch

   Don't use `>` for this in Windows PowerShell: it changes the encoding of the file.

3. Name the patch in `../qt-recipe/conandata.yml`, below the one that is already there:

       patches:
         6.12.1:
         - base_path: qtbase
           patch_file: patches/6.12.1-entrypoint-sync-headers.patch
         - base_path: qtbase
           patch_file: patches/my-change.patch

4. Give the changed recipe to Conan. The last line it prints has the new revision, the part after `#`.

       conan export ../qt-recipe --version 6.12.1

5. Put that revision in the lockfile. The other libraries stay at their locked versions.

       conan lock update --requires="qt/6.12.1#<new revision>" --build-requires="qt/6.12.1#<new revision>" --lockfile=conan/qt.lock --lockfile-out=conan/qt.lock

   **Without this step you get the normal Qt, and no error or warning.** `conan lock add` is not enough: the old revision
   stays in the file and is still the one used.

6. Build as usual. Conan now compiles Qt.

   Windows (PowerShell):

       $env:BUILD_TYPES = "Release"
       ./cmake.ps1
       cmake --build vs_build --config Release --target WED

   macOS / Linux (not tried):

       BUILD_TYPES=Release ./cmake.sh
       cmake --build build_Release --config Release --target WED

   The output of the first command must have a line with `qt/6.12.1#<new revision>` that ends in `Build`.

After another change to the patch, repeat steps 4 to 6: the revision is new each time, and Qt is compiled again from the start.
To go back to the normal Qt, run `git checkout conan/qt.lock` and step 6.

### At an update of Qt

`conanfile.py` and `conan/qt.lock` name the version. No code checks it, so go through this list by hand.

**Private headers and names.** Qt may change them in any version, even without an error from the compiler. `cmake/Qt.cmake` adds their folders, and
`grep -rnE '<(private|qpa)/' src test` finds the headers:

* `src/UI/XQtApp.qt.cpp`: which window has the keyboard, and telling Qt about it
* `src/UI/XQtKeys.qt.cpp`: all keys that an event can stand for
* `src/Utils/PlatformUtils.qt.cpp`: ends a file dialog of the desktop portal. It also knows that Qt's names for requests to the portal begin with "qt"
* `src/WEDMap/WED_MapFrame.qt.cpp`, no header: finds the button ">>" of a toolbar by its name, `qt_toolbar_ext_button`
* the tests: `test/qt/ActiveWindow.h`, `test_menus.cpp`, `test_portal.cpp`, `test_xwin.cpp`, `WEDQtTest.h`

**Faults of Qt 6.12.1 that we work around.** Is each still there? If not, take our part out:

* X11: Qt gives EGL a wrong window id, and windows stay black with NVIDIA's driver. `eglGetProcAddress` in `src/UI/XQtPlugins.qt.cpp`, `--wrap` in `cmake/Qt.cmake`. Harmless if left in
* Linux: some palettes don't follow light and dark. `TakeColorsOfStyle` in `XQtApp.qt.cpp` knows them by copies of Qt's fixed colours (`qkdetheme.cpp`, `qt_fusionPalette`).
  **If Qt changes those colours, this stops working without a word:** compare them
* Wayland: the wrong window can keep the focus. `RepairFocus` in `XQtApp.qt.cpp`
* The portal: Qt waits 25 seconds for one that doesn't answer (`PortalAnswers` in `XQtApp.qt.cpp`), and can miss the answer to a file dialog (`ExecFileDialog` in `PlatformUtils.qt.cpp`)
* Dropped files are lost if the portal needs more than 10 ms: Qt is built without that part, see `conanfile.py`
* Stored panel layouts: a crash with a hidden window that is to be maximized, and with a drag soon after it is shown (decision 476). `XWinQtImpl::ForgetLayoutCopy` in `src/UI/XWinPanels.qt.cpp`, used by `RestoreLayout` and by the first press (`ForgetLayoutCopy` in
  `XWin.qt.cpp`). Look whether `QMainWindowLayout::restoredState` still points to what `restoreState`, `takeAt` and a drag delete (items and separator widgets), and whether `splitDockWidget` still calls `applyRestoredState`
* The second row of a toolbar: a crash when a widget in it is deleted, and widgets that stay hidden. `Widgets::Remove` and `OptionsBar` in `WED_MapFrame.qt.cpp`
* An OpenGL panel stays black after it was dragged. `mRedraw` in `src/UI/XWinGL.qt.cpp`
* Windows: a static Qt has the system's DLLs in an order that ends the process too early. `/DELAYLOAD:UIAutomationCore.dll` in `cmake/Qt.cmake`

**Variables that `XQt_Init` sets on Linux,** unless the user has: `QT_QPA_PLATFORM` (Wayland first), `QT_XCB_GL_INTEGRATION` (EGL, as GLEW is built for that), `QT_QPA_PLATFORMTHEME` (file dialogs of the portal)
and `FONTCONFIG_PATH` (Conan's fontconfig looks in the wrong folder). It takes the first three back after it has made the first OpenGL context, so that programs that WED starts don't get them. That is right as long as Qt reads
each only once and before that: see `qguiapplication.cpp` and `QXcbConnection::glIntegration`.

**The version by name:** `README.md`, `src/WEDCore/README.WorldEditor`, the licence texts (`scripts/write_license_notices.py`), and above in
[Building WED with a modified Qt](#building-wed-with-a-modified-qt). The oldest macOS follows from the ready-made Qt: `MIN_MACOS` in `CMakeLists.txt` and
`conan/profiles/qt-macos`.

Then run all tests on all three systems.

### Build configurations and DEV

`DEV=1` (debug checks and asserts) is set when the *configured* `CMAKE_BUILD_TYPE` is `Debug`;
every other configuration gets `DEV=0`. On macOS and Linux that means `build_Debug` is the DEV
build. On Windows `vs_build` is configured once with `-BuildType`, so choosing "Debug" inside
Visual Studio does not turn on `DEV` — re-run `./cmake.ps1 -BuildType Debug` for that.

### Available tools

* `WED`
* `DSFTool`
* `DDSTool`
* `ObjView`
* `XGrinder`
* the `OneOffs` utilities (see `cmake/OneOffs.cmake`)

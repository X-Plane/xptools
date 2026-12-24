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
    - [Build configurations and DEV](#build-configurations-and-dev)
    - [Available tools](#available-tools)


## Setting Up Your Build Environment

The X-Plane scenery tools code (XPTools) can be compiled for Mac, Windows, or Linux. Before you can work on the tools, you may need to get/update your development environment.

You will need a command-line version of [CMake](http://www.cmake.org/) installed. Beside downloading a binary from the cmake website, it can also be installed via [Homebrew](https://brew.sh): `$ brew install cmake` on macOS.

*Note: CMake 4.0 removed backward compatibility with version older than 3.5. This causes issues with some third-party libraries we are using. Please install a CMake version prior 4.x. The exception is Visual Studio 2026, which needs CMake 4.2 or newer; `cmake.ps1` works around the compatibility issue there.*

### macOS

To build on macOS, you’ll need at least macOS 10.11 (El Capitan) and Xcode 8.3 or higher ([free in the Mac App Store](https://apps.apple.com/us/app/xcode/id497799835?mt=12)).

### Windows

Building on Windows requires [Visual Studio](https://visualstudio.microsoft.com/vs/features/cplusplus/) 2017 or later (the free Community edition is fine).

In addition to the standard installation of Microsoft Visual Studio Community, you’ll also need some kind of Git client; [Git GUI](http://msysgit.github.io/) is a simple choice, and the command-line syntax listed here will work in the “GIT Bash” shell that comes with it.

### Linux

You will need the gcc compiler, version 5.4 or newer, which should be installed by default on pretty much any system. In addition you will need developer files for a few libraries installed:

* libc and make tools, package gcc-?-dev (the ? denotes the gcc version you want to use)

* X11 and openGL. When the binary AMD or Nvida video drivers are installed - these all come with a full set of developer bindings. When using MESA drivers, package libglu-mesa and its dependencies will provide all these.

* FTTK toolkit version 1.3, package libfltk1.3-dev
* cURL, package libcurl4-openssl-dev

For the Qt port (`WED_TOOLKIT=qt`, see [Generating projects](#generating-projects)) you need a C++ compiler, CMake, Python with
Conan 2, and:

* Ubuntu 22.04: `sudo apt install ninja-build pkg-config m4 autoconf automake libtool`, which is what CI adds to GitHub's image
* Fedora: the same tools (`pkgconf-pkg-config` instead of `pkg-config`); not tried on a clean system

Conan checks for the development files of X11, OpenGL and EGL, and stops at the first missing package. To let it install them,
add these lines to `~/.conan2/global.conf`:

    tools.system.package_manager:mode=install
    tools.system.package_manager:sudo=True

#### Running the Qt programs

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
Visual Studio solution in `vs_build`. It uses Visual Studio 2022 when installed, otherwise 2026; when
switching from one to the other, pass `-Clean`. With 2026, a Conan profile that says
`compiler.version=194` also needs the "MSVC v143" build tools component. Pass `-BuildType Debug` to configure a debug build
(the default is `Release`), `-Clean` to start over, and `-ConanProfile <name>` to use a non-default
Conan profile.

Both scripts read these environment variables:

* `WED_TOOLKIT`: `native` (default) or `qt`, the port to Qt that is in progress. Qt builds go to `build_qt` (on macOS and
  Linux that is Release; the other types go to `build_qt_<Config>`), so they do not disturb the native ones. Linux compiles
  Qt itself the first time, which takes long. `WEDQtTest`, WED's own tests, is not in the default build.
* `BUILD_TYPES`: the configurations to install, for example `Release`. Default: all three.

`cmake.sh` also reads `CONAN_PROFILE`, the name or path of the Conan profile to use. The defaults are `default` for native
and the matching file in `conan/profiles` for Qt.

### Building from the command line

    cmake --build build_Release --config Release --target WED       # macOS / Linux
    cmake --build vs_build --config Release --target WED            # Windows

Omit `--target` to build every tool. On macOS you can instead open the generated Xcode project in
`build_<Config>`; on Windows, open the solution in `vs_build`.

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

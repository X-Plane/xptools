# Decision log

One entry per open choice: question, options, choice, reason, how to reverse.

## 1. Which packages does Qt's lockfile cover? (2026-12-23, Task 1)

- **Options:** a lockfile for Qt builds only, or one for the native build as well.
- **Choice:** `conan/qt.lock` is used only with the `qt` toolkit. It covers Linux, macOS (arm64, x86_64) and Windows.
- **Reason:** the native build has never had one, and pinning it is not part of this work. The Qt build needs it: with
  the newest `sqlite3` (3.55) conan-center has no matching Qt package; with 3.54.0 it has.
- **To remake it** (after changing a version in `conanfile.py`): `conan lock add --requires=sqlite3/3.54.0
  --build-requires=sqlite3/3.54.0 --lockfile-out=conan/qt.lock`, then for `qt-macos`, `qt-macos -s:h arch=x86_64`,
  `qt-windows` and `qt-linux`: `conan lock create . -o "&:toolkit=qt" -pr:a conan/profiles/<name>
  --lockfile=conan/qt.lock --lockfile-partial --lockfile-out=conan/qt.lock`. Use a `CONAN_HOME` that has only the
  conancenter remote.
- **Reverse:** drop `--lockfile` from `cmake.sh` and `cmake.ps1`.

## 2. `os.version` in the Conan profiles (2026-12-23, Task 1)

- **Question:** the plan asks to override `os.version` for Qt, because a CMake Conan provider passes it for every package.
- **Choice:** no override. The committed profiles and scripts never set `os.version`.
- **Reason:** Conan cannot unset a setting for one package (`qt/*:os.version=` is refused as an invalid value), and with
  `os.version=14.4` for the whole graph no prebuilt package matches. The provider file is git-ignored and not used by
  the scripts. Whoever needs the setting can give it to this project alone, which keeps the prebuilt Qt:
  `-s:h "&:os.version=14.4"`. The prebuilt macOS Qt itself targets 14.4.
- **Instead**, `qt-macos` sets `MACOSX_DEPLOYMENT_TARGET=14.4` in the build environment. Without it, packages compiled
  on the spot target the machine's own macOS (found on the Mac: 27.2) and may not run on 14.4. It leaves package ids
  alone, so a machine that compiled them earlier must rebuild them once. `cmake.sh` gives WED the same target, and CI
  checks every library.
- **Reverse:** add `&:os.version=14.4` to `conan/profiles/qt-macos`, drop the `[buildenv]` section.

## 3. Linux compiler in the Qt profile (2026-12-23, Task 1)

- **Options:** name one gcc version, or detect the machine's own.
- **Choice:** detect. Linux builds Qt from source anyway, so there is no prebuilt package to match.
- **Also:** `compiler.cppstd` is `gnu20` here and not the planned `20`. With `-std=c++20` GCC hides its 128-bit integer
  type and Qt stops with an error. The native build already compiles as gnu++20.
- **Reverse:** write `compiler` and `compiler.version` into `conan/profiles/qt-linux`.

## 4. Build folders of the Qt toolkit (2026-12-23, Task 1)

- **Options:** reuse `build_<Type>`/`vs_build`, or separate folders.
- **Choice:** separate. macOS and Linux: `build_qt` for Release, `build_qt_Debug` and `build_qt_RelWithDebInfo` for the
  others. Windows: one multi-config `build_qt`.
- **Reason:** both toolkits are compared from one commit, so both must exist side by side. The plan's commands use
  `build_qt`. Qt builds also stay out of `CMakeUserPresets.json`, because two presets of the same name break it.
- **Reverse:** `build_dir` in `cmake.sh`, `$BuildDir` in `cmake.ps1`.

## 5. WED, ObjView and XGrinder in a Qt build folder (2026-12-23, Task 1)

- **Options:** leave them out until ported, or keep the targets.
- **Choice:** keep them. They link FLTK only if it is there, so configuring works. Until they are ported, build the
  targets you need by name; building everything in `build_qt` fails on Linux.
- **Reason:** the plan compiles WED's files in `build_qt` task by task, before the program links.
- **Reverse:** put the three `include()` lines in `CMakeLists.txt` behind the toolkit option.

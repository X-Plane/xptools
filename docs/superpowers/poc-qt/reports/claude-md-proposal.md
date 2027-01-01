# Proposed change to `CLAUDE.md`

`CLAUDE.md` still describes only the native build, so an agent won't run the Qt tests and may take one of the two toolkits for dead
code. Not applied: the maintainer decides.

```diff
@@ ## Build
 - CI (`.github/workflows/build_wed.yml`) builds Release on windows-2022, macos-15, and ubuntu-22.04 — a change must compile on all three.
+- `.github/workflows/build_qt.yml` builds both toolkits on the same systems and runs the Qt tests. A change to shared code must compile with both. It runs only for pushes to `poc/qt` and by hand, and its macOS job doesn't run `WEDQtTest`.
@@
-There is no unit-test target. `test/` holds fixture files (DSF, images, TIFFs) for manual
-round-trip checks.
+The native build has no unit tests; `test/` also holds fixture files (DSF, images, TIFFs) for manual round-trip checks. The Qt
+build has two test programs, sources in `test/qt/`:
+- `XWinQtTest`: the platform layer. `WEDQtTest`: WED itself, not in the default build, so name it as `--target`.
+- Both open windows, move the mouse pointer and overwrite the clipboard. On Linux run them on a display of their own, never in the
+  user's session; `build_qt.yml` shows how, with Xvfb and openbox or a virtual KWin.
+- `python3 -m unittest discover -s test/licenses` tests the licence scripts, without windows.
@@ ## Conditional Compilation — Not Dead Code
+- `TOOLKIT_QT` — 1 in WED, ObjView, XGrinder and the Qt tests when configured with `WED_TOOLKIT=qt`, else 0. Both branches are live; native is the default
@@
-- Platform-specific files use `.mac.mm` / `.win.cpp` / `.lin.cpp` suffixes; code inside `#if APL` / `IBM` / `LIN` is live
+- Platform-specific files use `.mac.mm` / `.win.cpp` / `.lin.cpp` suffixes, and `.qt.cpp` / `.qt.h` for Qt on all three; code inside `#if APL` / `IBM` / `LIN` is live
```

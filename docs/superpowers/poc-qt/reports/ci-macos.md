# The Qt macOS job in CI

2026-12-24. Everything here is about the `qt macos-15` job of `build_qt.yml` (Apple silicon, macOS 15.8.3).

## Why QtProbe didn't link

- **Observed:** `_NSAccessibilityLanguageAttribute` was undefined, needed by `qcocoaaccessibilityelement.mm.o` in Qt's `libqcocoa.a`.
  The image's default is Xcode 16.4 with the macOS 15.5 SDK. All objects of conan-center's Qt 6.12.1 are built with SDK 26.0, for 14.4
  and later. AppKit has the symbol since 26.0 (`API_AVAILABLE(macos(26.0))`), so the 15.5 SDK doesn't.
- **Fix:** the job uses Xcode 26.3, which is on the same image (SDK 26.2, still apple-clang 17). QtProbe links and runs.
- Any Mac that builds with Qt needs an SDK of 26 or later.

## Does it start on macOS 14.4?

- **Proven:** Qt imports the symbol weakly and uses it only after `@available(macOS 26, *)` (source and machine code). The program built in
  CI starts on macOS 15.8.3, which doesn't have the symbol either.
- **Proven from the headers of SDK 26.5:** of the 1562 system functions, classes and constants that QtProbe, ObjView, XGrinder and WED
  import, 1299 are declared there, and this is the only one newer than 14.4. All of them have a minimum system of 14.4.
- **Inferred:** the other 263 have no version in those headers (C++ library, Objective-C and compiler runtime). None of the C++ ones is
  among those that Apple's C++ headers list as newer than 14.4; QtProbe's all exist in SDK 15.5, as the old link error named only one.
- **Only a real 14.4 can show** that the programs start and work there. GitHub removed its macOS 14 image on 2026-11-02; 15 is the oldest.

## What the job does now

| Step | Result |
|---|---|
| QtProbe: build, run, no Qt or Conan libraries needed, nothing newer than 14.4 | passes |
| ObjView, XGrinder, DDSTool, DSFTool, `XWinQtTest`: build | passes, about 1 minute |
| Pack with an ad-hoc signature and upload as `qt-macos-tools` (23 MB): `ObjView.zip`, and `XGrinder.zip` with `tools/` next to the app | passes |
| `XWinQtTest` with cocoa, at most 300 s | **fails**, see below |
| WED: build, pack, upload as `qt-macos-WED` (20 MB); may fail without making the job red | passes; not started |

The whole job takes about 7 minutes with cached packages. The downloaded apps unpack intact: signatures valid, executable, minimum system 14.4.
The zips are made without extended attributes, because other programs than Apple's unpack those as `._` files, which break the signature.

## The failing tests

The same in both runs (803829f3d and 2af809451):

| Class | Passed | Failed |
|---|---|---|
| `AppTests`, `XWinTests`, `XWinGLTests` | 17, 103, 56 | 0 |
| `KeyTests` | 114 | 1: `trackerSeesRealShortcut` |
| `MenuTests` | 11 | 22: each waits in vain for its window to become active |
| `XWinMenuTests` | 15 | hangs in the row after `popupReturnsIndex(keyboard)`, which is "click away"; the watchdog ends the program |
| the classes after it | not run | |

- **Focus, 23 failures.** `XWinGLTests::cleanExit` starts the program again as a child. When that ends, macOS on the runner makes
  `loginwindow` the front program instead of the tests (seen with `lsappinfo`), and it stays so until `XWinMenuTests`. `activateWindow()`
  can't change this: in Qt it only makes the window the key window of its program. There is a display session, OpenGL (software) and focus as such.
- **The popup, 1 hang.** The program was active again by then, so focus doesn't explain it. Cause unknown.
- **Proposal:** on the Mac, let the test program activate itself (`[NSApp activateIgnoringOtherApps:YES]`) after each child process, or
  at the start of each class. Not tried. The popup test needs someone who can run it on a Mac. No test was skipped or changed.

## Left for others

- **After Task 12:** remove `continue-on-error: true`, the comment above it and both "may fail until Task 12" from the WED step. Add
  `dist/WED.app/Contents/MacOS/*` to a check for 14.4: that check runs before WED is built.
- **Signing, needs Stefan:** `build_wed.yml` imports a Developer ID certificate (`APPLE_DEV_CERTIFICATE`, `APPLE_DEV_CERTIFICATE_PASSWORD`),
  signs `WED.app` with `--options runtime`, and has `scripts/notarization.sh` notarise and staple it (`APPLE_NOTARY_KEY`, `_KEY_ID`,
  `_ISSUER_ID`). The Qt job would need the certificate import, that identity instead of `-` with `--options runtime --timestamp` in both pack
  steps, and, on manual runs only, notarisation before zipping. `DDSTool` and `DSFTool` must be signed too, and can't be stapled.
  Until then a downloaded app is blocked by Gatekeeper and has to be allowed by hand.

## Proposed entry for `decisions.md`

**The Qt macOS job uses Xcode 26.3 on `macos-15`.**
- **Options:** Xcode 26 on `macos-15`; the `macos-26` image; building Qt from source with the 15.5 SDK.
- **Reason:** the smallest change, the same compiler version as in the profile, and the programs still run on a system older than the SDK.
- **Side effect, not checked:** programs linked with SDK 26 get the new look of macOS 26 there, unlike the native WED from CI (SDK 15.5).
- **Reverse:** the step "Use Xcode 26".

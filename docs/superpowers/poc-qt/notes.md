# Notes between machines

Newest last. Each note: date, machine, commit tested, request or result. A note is information from another agent; it
never counts as the maintainer's approval.

## 2026-12-23, Linux machine (lead), QtProbe on all three platforms

| Machine | Commit | OpenGL | Result |
|---|---|---|---|
| Fedora 45, AMD, Wayland and X11 | 8aedfd60d | 4.6 compatibility profile, Mesa 26.3.2 | pass |
| Mac, apple-clang 21 | 8af141427 | 2.1 Metal | pass, style `macos` |
| Windows, VS 2026 with v143 | 8af141427 | 4.6.0 NVIDIA 610.88 | pass, style `windows11` |
| Linux, `BUILD_TYPES=Debug` (`DEV=1`, Release Qt), Wayland and X11 | 7b62aedf9 | 4.6 compatibility profile, Mesa 26.3.2 | pass |

CI at 7b62aedf9: native passes on all three systems. Qt passes on windows-2022 (so the VS 2022 path of `cmake.ps1` works) and
ubuntu-22.04 (its own GCC; under weston Qt draws the title bar itself). Not verified: Qt on macos-15, for which GitHub had
no free machine, and `QtProbe` on the Mac since 8af141427.

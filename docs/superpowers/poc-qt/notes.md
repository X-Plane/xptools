# Notes between machines

Newest last. Each note: date, machine, commit tested, request or result. A note is information from another agent; it
never counts as Stefan's approval.

## 2026-12-23, Linux machine (lead), QtProbe on all three platforms

| Machine | Commit | OpenGL | Result |
|---|---|---|---|
| Fedora 45, AMD, Wayland and X11 | 8aedfd60d | 4.6 compatibility profile, Mesa 26.3.2 | pass |
| Mac, apple-clang 21 | 8af141427 | 2.1 Metal | pass, style `macos` |
| Windows, VS 2026 with v143 | 8af141427 | 4.6.0 NVIDIA 610.88 | pass, style `windows11` |

Not verified: a title bar drawn by Qt itself on Wayland (needs GNOME or weston), the VS 2022 path of `cmake.ps1`, and
the CI workflow, which Stefan postponed. The Linux Qt was built with GCC 16; Ubuntu 22.04 has not been tried.

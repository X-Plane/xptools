# Working on tasks in parallel (2026-12-23)

The maintainer asked to spread the tasks over the machines, because the Linux one is slow. The Linux session coordinates and has every
task reviewed. These rules add to the plan and win where they differ.

## Who does what

| Machine | Tasks, in this order |
|---|---|
| Windows | 4 (start-up, shared GL context, test target), then the spike check (Task 2 Step 4), then 5 (keyboard) |
| Mac | 8 (high-DPI drawing), then the spike check (Task 2 Step 4), then 11 (file pickers and alerts), once Task 4's test target is there |
| Linux | 2 (prototype), 6 (XWin on Qt), reviews, checks on Wayland and X11 |

## How to do a task

- One fresh Opus subagent implements one task. It reads this file, the plan's header up to "File Structure", its own task in
  the plan, the parts of the spec that the task touches, `CLAUDE.md` and the knowledge articles for the code it changes.
- Tests first, as the plan says. The implementer never starts a reviewer: the Linux session does the review and sends back
  findings, which the same subagent fixes.
- Small commits, pushed to `poc/qt` only when the tests pass and **both** native and Qt still build on your machine. Merge
  `origin/poc/qt` first; never rebase or force-push. Stage files by name.
- Stay inside your task's files. If you need a change in a file that another machine is working on, keep it to a few lines and
  say so in your report.
- Write the report to `docs/superpowers/poc-qt/reports/task-<N>.md` and commit it: what was done per step, the commands and
  their output (failing first, then passing), deviations and why, what is unverified. The repository is public: no user names,
  machine paths or scenery.
- Put your own entries for `decisions.md` in the report. The Linux session copies them, to avoid merge conflicts.
- Tick the plan's checkboxes for steps that are really done.

## Tests

- To avoid conflicts, each task gets its own test class in its own file, instead of everything in `XWinQtTest.cpp`:
  `test/qt/test_app.cpp` (Task 4), `test_keys.cpp` (5), `test_xwin.cpp` (6), `test_xwingl.cpp` (7), `test_pixelscale.cpp` (8),
  `test_menus.cpp` (9), `test_services.cpp` (10), `test_dialogs.cpp` (11). `XWinQtTest.cpp` holds only the `main` that runs
  them all and returns non-zero if any fails. It stays one program, `XWinQtTest`. Task 4 creates this set-up.
- Tests marked [WED] go into `WEDQtTest` later. Write them down in the report until that target exists (Task 7).
- `#if LIN` code cannot be tested on Windows or the Mac: say so in the report, and the Linux session tests it.

- Run `XWinQtTest` with `XWINQT_EXPECT_PLATFORM` set to `wayland`, `xcb`, `windows` or `cocoa`.

## Builds

- Never change the copy of native WED that the parity baseline was made with.
- `WED_TOOLKIT=qt` builds go to `build_qt`; native ones to the usual folders.
- CI may be red for now (decision C5).

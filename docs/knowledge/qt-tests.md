# Qt Tests and Sanitizers (`test/qt`)

> Source: `test/qt/`, `.github/workflows/build_qt.yml`, `.github/scripts/`

Two programs: `XWinQtTest` tests the window layer ([qt-window-layer.md](qt-window-layer.md)), `WEDQtTest` WED itself, which isn't in the default build. Both open windows, move the mouse
pointer and use the clipboard. Many articles name the tests for what they say.
`XWinGL::SetPixelScaleForTest` gives a window a real framebuffer of another scale.

## Things That Will Bite You

### Writing a test

- **Tests that can hang use `WatchForHangs`** (`test/qt/XWinQtTest.h`), as a nested loop that never ends would stop all tests. It prints the windows, the focus and the stack, and runs the functions after it in a
  new process, on the Mac and Linux in place of the old one. The other rows of the function that hung are not run, and it says so. Give the timer `HANG_TIME`: a `QTRY_` that fails needs 15 s or more, and a shorter watchdog calls that a hang.
- **Don't wait a fixed time for `Resized` after a panel was closed or shown.** Qt lays out in one round of posted events, and `ContentResized` sends the size in the next. `QTest::qWait(50)` ends after the
  first round if that took 50 ms, as on a busy machine. If the panel is back by then, the XWin hears nothing, as its size is the one it knows. Wait for `sent_size` instead (`panelGoesWithTheWindow`).
- **On Windows the news of an activation can wait in Qt's queue** while all checks still see the state before it. `QTest::keyClick` on a window runs the event loop after the key, so what the key has opened may
  close again before the test looks. Call `processEvents()` before the checks (`Start::Front`). Nor ask for the focus if
  the window has it: on X11 KWin 6.8 then took it away for good, seen in `headless.sh`; why is not known.
- **On Wayland a test can't take the focus away for long** with `handleFocusWindowChanged`, neither to no window nor to one that doesn't have the keyboard: the window that has it gets it back an event later, by [`RepairFocus`](qt-window-layer.md#qt-opengl-windows-xwinglqtcpp) (`focusComesBackOnWayland`).
- **A test that answers a real message box must wait until the box has the keyboard,** as a user does. Else the window behind it keeps the focus for Qt and loses it for a moment only once the box is gone. That ends an
  edit which has just been opened (`renameAsks`, "Tab, real box").
- **For a dialog wait with `QTest::qWaitForWindowFocused`, not `qWaitForWindowActive`,** before looking at the focus. For Qt a dialog is active as soon as its parent is, so the latter returns at once.
  **Wait first for what blocks the main thread, then for the focus.** `qWaitForWindowFocused` gives up after 5 s by the clock. If the dialog reads something long in that time (the Gateway's list of airports, on a busy machine),
  the wait fails as the block ends, with the news of the focus still unread. See `ImportFromGateway` in `WEDQtTest`.
  On Wayland Qt never says that a window is minimized; `!windowHandle()->isExposed()` tells it a moment later, and can change back once while a frame is still under way. KWin 5.24 doesn't tell it at all.
  openbox minimizes a dialog and its window together, and brings them back together. A new dialog then only comes from a command that is given while the window is minimized, which only a test can do.
- QTest can start a real drag only on X11. On Wayland `test/qt/drag_real_input.py` is the mouse of
  `treeDragsWithARealMouse` in WEDQtTest, which needs KWin 6 (`headless.sh wayland`) and is skipped elsewhere, as in CI.
- **On Wayland Qt opens no popup or menu before the program has had real input**, and events from QTest don't count. A user can't
  notice, but a headless KWin 6 has no mouse: the tests need `test/qt/fake_pointer.c` there. KWin 5.24, as in CI, has one.
- **A test opens a menu with a click through the `QWindow`,** not the menu bar's widget. A `QMenu` closes at a press near the place where Qt last knew the mouse when it opened, and a click sent to a widget doesn't
  change that place.
- A condition with side effects must not stand in a `QTRY_`: it is evaluated once more after it was true. `(count = 0, qWait(50), !count)` was true in the loop on the Mac and false after it.

### Running `WEDQtTest`

- **`WEDQtTest` in CI** runs through `test/qt/run_wed_tests_here.py`, so one stuck test costs two minutes and not the tests after it. On the Mac the tests run only there. A test that blocks the main thread also stops its own watchdog, so the script looks from outside: it prints where the program was (only on the Mac: `sample`, or what the
  program itself has printed in a crash, as macOS does not write a report for every one) and starts it again with the other rows of that test and the tests after it. On Linux Wayland runs beside X11 (`.github/scripts/background.sh`), with its own copy of the program and its own folders for temporary files, settings and cache. A later step waits for it and shows its output.
  - At the end it prints `SUM    :` lines: the 25 tests that took longest with all their rows, over all starts and parts, and `NewDoc`, `Front` and `CloseAll`. The program tells it the times of these three in `SPENT  :` lines, which it doesn't print; those of a row that crashes are lost. `run_test.sh` shows the sums.
- **On the Mac,** in CI or not:
  - `GetApplicationPath` is the folder of the bundle, so a test that starts the program again uses `ThisProgram`.
  - An alert is AppKit's own: a timer that closes it must call `WakeLoops` too.
  - **WED never answers after a crash:** macOS then asks at its next start whether to open the windows again, before WED runs. `-ApplePersistenceIgnoreState YES` among WED's arguments prevents that. The scripts in `test/mcp/` don't give it.
  - **Nothing can close such an alert if it opens inside a call of `processEvents`:** Qt's timers and posted events then wait until that call ends (`QCocoaEventDispatcherPrivate::runLoopTimerCallback`), and `keyClick` and
    `qWait` are such calls. WED's own loops are those of `QEventLoop::exec`, where they do run. So such a test sets `Qt::AA_DontUseNativeDialogs` (`renameAsks`).
  - Each row of `RunningWEDTests` has an autorelease pool of its own on the Mac (`mPool`). AppKit drains one for each event, but all tests run in the same event: without it two system windows per document stayed to the end, and each row took longer than the one before. WED itself gives them back.
  - **`isFullScreen()` is true as soon as it is asked for,** but the Mac takes most of a second to get there, and a request in between can get lost. The `QWindow` gets a spontaneous `WindowStateChange` at the end (`panelsStayInTheSession`).
    `showNormal()` on a full screen that was maximized before only leaves the full screen: AppKit says for 2 ms that the window isn't zoomed, so Qt doesn't unzoom it (Qt 6.12.1, macOS 27).
    A window whose normal size fills the screen's room stays zoomed for AppKit: after `showNormal()` the widget says it isn't maximized, but nothing changes on the screen and no event comes. On a small screen
    a new document is such a window (`kDefaultDocSize`), so `panelsStayInTheSession` sets a smaller size, on all systems. Saved like that, it opens as large as before.
  - The screen in CI has room for only 1024 x 686, or 684 after a full screen. `NEED_SCREEN` skips a test that wants more.
  - **What is connected to a Mac decides where its scroll bars are:** beside the view with a mouse, over it with only a trackpad (`NSScroller.preferredScrollerStyle`). Those over it show after the view has scrolled, and take the clicks
    on the last row and at the right edge until they have faded. Then Qt hides them (`QScrollbarStyleAnimation`), and each cell can be clicked (`barsFadeFromLastRow`). Qt's empty widget round the bar (`qt_scrollarea_vcontainer`) goes only with the next posted events, so a test asks `childAt`, not the bar. If the pointer moves onto such a bar while it shows, the bar stays until the
    pointer leaves it. AppKit's own does that too. A test clicks right after `scrollTo`, so it aims at the part that is free (`Uncovered`).
    `WEDQTTEST_BARS=over` or `beside` gives `RunningWEDTests`, not `WEDTests`, either kind, whatever is connected and without a change to the settings. Run both after a change to a list. Elsewhere it does nothing, and says so.
  - Its line between two dock areas is one pixel wide, so Qt takes the mouse for it two pixels further on both sides (`QDockAreaLayoutInfo::updateSeparatorWidgets`). A click on the last two columns of a panel moves the line, for a user too.
  - One look of a `QTRY_` takes 32 ms there, so ours go by the clock and not, as Qt's do, by the number of looks. One that fails takes three times its limit.
  - **A repaint can come late there, but it ends** (probably a scroll bar that fades: it waits 450 ms and then draws its strip a few times). So a test that says "this was drawn" first waits with `WaitUntilStill` and checks its result, as a count from before says nothing. For a list, `Paints::all_of` counts only
    what draws a given row (`QRegion::contains(QRect)` is also true for a part of it). `stillWindowDrawsNothing` says who asks for the frames if something does draw for ever (`FrameTrace`).
  - **In `processEvents()`, so also in `qWaitFor`, Qt's Mac can lose its timers:** one that is due there is put off until that call handles timers, and a dialog that opens before that, from a posted event, runs without any (6.12). A test whose timer answers the dialog hangs. Wait in a `QEventLoop`, as `MCP::Ask` does. WED itself opens its dialogs from real loops.
  - A key in Qt's queue is never a shortcut there: Qt looks for shortcuts before it queues the key. End doesn't move the caret in a `QLineEdit`. A combo box closes its popup only after it has flashed the row.
- **`WEDQtTest` on Windows, in parts:** `python test/qt/run_wed_tests_here.py vs_build/Release/WEDQtTest.exe`, by hand as in CI. `JOBS` parts run at the same time (default: one for each core), `PARTS` in all (four times as many), "alone" last. What a part prints comes when it is over.
  - Each part has a desktop of its own (`CreateDesktop`, `test/qt/windows_desktop.py`), with its own focus, active window and mouse messages. Nobody sees it, and it takes nothing from the user but the clipboard.
  - **All desktops share one clipboard.** So `TakePart` gives the tests that use it to the first part: name such a test in `kUseClipboard`. One that changes the clipboard without that fails, one that only pastes isn't noticed.
    A window station of its own would have another clipboard, but windows on it never get a paint, and only administrators can make more than one.
  - A job object ends all that a part has started, also if the script itself is killed. With `SILENCE=3,6` a stuck test is found after 6 s, to try the script.
  - `std::this_thread::sleep_for` of some microseconds takes one or more milliseconds on Windows. A test that needs short delays has to spin (`fileIsFinishedWhileItIsRead`).
- **`WEDQtTest` in parts on Linux:** `test/qt/run_wed_tests.py` runs all of it on X11 and Wayland in four to five minutes, side by side, each part on a display of its own that draws in software. For the tests:
  - The longest test functions are dealt out to the parts first (`longest` in `TakePart`). A new one of more than about 20 seconds belongs in that list.
  - Tests that count reads of a folder need inotify, and all programs of a user share `fs.inotify.max_user_instances` (often 128). A desktop can hold 80, and each display of `headless.sh` takes more. So these tests run in the part "alone", and if there is none left they say so.
  - WED crashes on purpose in some tests. Those programs leave no core dump (`CrashWED`).
  - Each document opens with 800 x 500 (`SetDefaultWindow` in `init`), whatever the last test has saved. Without a graphics card the time goes with the size of the windows. A test that needs more room sets it before `NewDoc`.
  - Wait for a condition, not for a time. Fixed waits are only for "nothing happens afterwards". Where only the system could still do something, `SystemHasAnswered` tells when it is done, and `WaitUntilOpened` takes WED's first second off the clock instead of sitting it out.
  - A test must not depend on what ran before it: names on the command line run in the order given. Only `closeByBoxShortcutAndQuit` always runs last, as WED quits in it, and `init` refuses what comes after it. `menusAndCommands` must be the first one that makes menus; it says so if it isn't.
  - On Wayland each frame can cost a test 1/60 s: before Qt gives the system a picture of a window with OpenGL, it sleeps until KWin has taken the last one (`QWaylandWindow::waitForFrameSync`, called in `swapBuffers`). A new document draws
    three or four in a row, so most of the 46 ms of `Front` were this sleep, and none was KWin's answer to the request for the focus. Don't force a frame that the test doesn't need. A user loses at most a frame when a window becomes active.
  - A test that measures how long something takes can't run beside others: name it in `TakePart`. One that uses the clipboard goes into `kUseClipboard`.
  - `LIBGL_ALWAYS_SOFTWARE=1` doesn't keep KWin off the graphics card, only `SOFTWARE=1` of `headless.sh` does.
  - **KWin (seen with 6.8.4) draws in software only if it can open `/dev/udmabuf` for reading and writing.** Without it, and with the card hidden, it has no device at all: "Compositing is not active", and it logs nothing useful.
    udev gives the device to the group `kvm`, and logind to the user whose session is the *active* one on the seat. When a login screen or another user takes the screen, which also happened with an RDP connection, `SOFTWARE=1` stops working
    in the session behind it. Look with `getfacl /dev/udmabuf` and `loginctl show-seat seat0 -p ActiveSession`. Being in the group `kvm` makes it independent of the session.

### Sanitizers

On Linux both test programs, WED and the tools run with clang's sanitizers, in build folders of their own. Qt and the other libraries stay as Conan made them, without.

```
cmake -G Ninja -B build_asan -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/build_Release/build/Release/generators/conan_toolchain.cmake \
      -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_{C,CXX}_FLAGS_RELEASE="-O1 -g1 -DNDEBUG" \
      -DCMAKE_{C,CXX}_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
mkdir build_tsan && clang -O1 -g1 -fsanitize=thread -c test/qt/tsan_qt.c -o build_tsan/tsan_qt.o
cmake -G Ninja -B build_tsan ... the same with -fsanitize=thread, and
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread -Wl,--wrap=pthread_create,--wrap=longjmp $PWD/build_tsan/tsan_qt.o"

export ASAN_OPTIONS=detect_leaks=0:log_path=/some/folder/x UBSAN_OPTIONS=print_stacktrace=1:suppressions=$PWD/test/qt/ubsan.supp:log_path=/some/folder/x
test/qt/run_wed_tests.py --program build_asan/WEDQtTest --jobs 5 --timeout 1800
TSAN_OPTIONS=allocator_may_return_null=1:suppressions=$PWD/test/qt/tsan.supp:log_path=/some/folder/x SOFTWARE=1 test/qt/headless.sh x11 build_tsan/WEDQtTest nameOfTheTest
```

- **Clean means:** no file in that folder. A report doesn't make a test fail, except with ThreadSanitizer in a test that starts WED or itself: it exits with 66 then.
- Without `allocator_may_return_null` ThreadSanitizer ends the program in `elevationsWithoutMemory`, and the tests after it don't run.
- Set `TSAN_OPTIONS` without `UBSAN_OPTIONS`: ThreadSanitizer's runtime reads both.
- All of `WEDQtTest` takes half an hour with AddressSanitizer, and about 3 GB for each job. With ThreadSanitizer 40 minutes with 6 jobs; give it `--timeout 3000`. A few tests that measure time or wait for a fixed time can fail only because all is slower.
- **Qt and ThreadSanitizer.** It doesn't see the atomics and futexes of a library that isn't built with it, so each event from another thread looks like a race. All of Qt's own
  threads are started by `QThread::start`, and `test/qt/tsan_qt.c` has ThreadSanitizer ignore what they do. WED runs nothing in them.
  WED's threads, those of the downloads, of the MCP server and of `WriteBitmapToDDS_MT`, are checked in full.
  - It also stands in for `pthread_clockjoin_np`, which ThreadSanitizer doesn't know. Without that a program ends with exit code 66 at the second class of tests, and only the log says why ("CHECK failed").
  - And it leads `longjmp` past ThreadSanitizer, which ends the program there with a "CHECK failed" too (clang 23 with glibc of Fedora 45; a program of five lines shows it).
  - It finds these threads by the name `QThreadPrivate::start`. If the races inside Qt come back after an update of Qt, look there first.
  - New code of WED that runs in a `QThread` or `QThreadPool` would be ignored too. Then this needs another way: a Qt built with `-sanitize thread`.
- **Suppressions** (`test/qt/tsan.supp`, `ubsan.supp`) are only for the code of others and one helper of the tests (`FailingDisk`), each with its reason. A fault of WED is fixed.
- `dlopen` with `RTLD_DEEPBIND` ends a program that has AddressSanitizer, so `GUI_Resources.cpp` must not get that flag back.

## Connections to Other Systems

- [gui-framework.md](gui-framework.md), [qt-window-layer.md](qt-window-layer.md): the rules that these tests check.
- [wed-ui-panes.md](wed-ui-panes.md), [wed-map-and-tce.md](wed-map-and-tce.md): name the tests of `WEDQtTest` for each panel and tool.
- [wed-network-and-filecache.md](wed-network-and-filecache.md): run its tests with ThreadSanitizer after a change to the threads.
- [wed-mcp.md](wed-mcp.md): the other way to test WED, from outside (`test/mcp/`).

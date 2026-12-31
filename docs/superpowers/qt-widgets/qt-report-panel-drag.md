# QDockWidget on macOS: a drag that never ends, then a crash when the QMainWindow is deleted

Not sent to Qt yet.

Qt 6.12.1 (static, Release, arm64), macOS 27.3.1. Plain Qt program: QMainWindow, two docks at the left, two at the right, AllowNestedDocks. It is not in this repository.

## 1. The release is lost
Steps: 1. Float a dock whose window is about 640 high. 2. Drag it slowly by its (native) title to the lower end of the left column, so that its lower edge meets the edge of the screen. 3. Release.
Expected: it docks where the gap is shown. Actual: it stays floating and the gap stays, until the next click on its title.
Cause: from where the window's lower edge reaches the screen's, the window falls behind the pointer (observed; probably the system's resistance at edges), which is 24 to 130 points below the window's top at the release. NSEventTypeLeftMouseUp does reach -[QNSWindow sendEvent:], but
handleFrameStrutMouseEvent: is called only if that event lies in the frame strut (qnswindow.mm, mouseEventInFrameStrut). So no NonClientAreaMouseButtonRelease comes, and QDockWidgetPrivate::endDrag doesn't run.
The same if the pointer is above the window, in the menu bar. With setAllowedAreas(NoDockWidgetArea), so without a gap, the window lags in the same way.
Proposal: pass on the release if m_frameStrutButtons has that button, wherever the pointer is.

## 2. Crash when the main window goes during a drag (code for all systems, seen on macOS)
Steps: as above, or just hold the button over a dock area, and delete the QMainWindow (from a timer, a shortcut, a socket).
Actual: SIGSEGV in QDockAreaLayoutInfo::deleteAllLayoutItems, from ~QMainWindowLayout.
Cause: while a gap is shown, QMainWindowLayoutState has the same QLayoutItem twice, once with QDockAreaLayoutItem::GapItem and once for the floating dock (seen: one pointer, flags 1 and 2).
deleteAllLayoutItems deletes both. QMainWindowLayout::takeAt knows this case ("the item may be contained several times as a gap item"), the destructor doesn't.
QMainWindow::restoreState during a drag has the same fault, through savedState.deleteAllLayoutItems.
Workaround: send the floating docks a QCloseEvent first; QDockWidget::closeEvent calls endDrag(Abort).
Proposal: skip items with the GapItem flag in deleteAllLayoutItems, or call restore(ClearSavedState) in the destructor and before restoreState.

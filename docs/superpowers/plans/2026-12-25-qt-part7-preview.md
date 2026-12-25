# Qt Widgets Part 7: Library Preview Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The library preview becomes a dock panel of its own under the library, and the 200 pixel column beside the map tools goes away.

**Architecture:** The old pane `WED_LibraryPreviewPane` is split in two. `WED_LibraryPreview` is a plain class that draws and knows no window system. `WED_LibraryPreviewWidget` is a thin Qt widget around it, with a Qt button and a Qt label. There is no host for old panes. What every OpenGL widget of WED needs moves from `XWinQtGL` to a small base class, `XWinQtCanvas`.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), fixed-function OpenGL, QtTest, the MCP test scripts.

**Spec:** part 7 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11") and "Part 7" in `docs/superpowers/qt-widgets/slice-report.md`. The design section below replaces "Canvas host" there.

## Global Constraints

The maintainer's words, binding:
- "one of the goals is to remove local UI logic, and move towards idiomatic qt code in the UI layers. This new tasks is an example of that, if there are more opportunities like it, take them!" (The example: a real `QTreeView` instead of a flat table with own arrow keys.)
- Qt's default behaviour over workarounds that mimic the old WED. Differences are logged, not avoided. Real bugs (crash, lost work, wrong output) are fixed.
- Panels hidden and shown as in the JetBrains IDEs, with the strip that exists.
- "as long as the preview location gets fixed": the preview back under the library, no wasted room.
- Good looks matter. Fusion stays on Linux. Palette roles, no fixed colours, no assumed text size.
- "you can keep going, no need to stop for my review in between": no stops for approval.

Rules for the code:
- Branch `feat/qt_widgets`. No push, no rebase, nothing to `master`. One commit per task, or more.
- WED builds and runs after each task, on Linux, macOS and Windows. Only Linux can be tried here.
- Only the Qt modules Core, Gui, Widgets, OpenGL, OpenGLWidgets. Qt headers only in `*.qt.h` and `*.qt.cpp`; other headers may forward-declare Qt classes.
- No `Q_OBJECT` in `src/`: the `WED` target has no AUTOMOC. Connect with lambdas.
- `glew.h` and Qt's OpenGL headers don't go into the same file. So the drawing class includes no Qt.
- `earth.wed.xml` keeps its format. `window/*` values that the user didn't change stay as stored. Undo, commands and map tools stay as they are; one user action is one undo step.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`: an `XWinQtKeep` round Qt code that calls WED, and a check of `owner` after it.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Put unrelated bugs into `docs/bug-punch-list.md`.
- Public repo: no home paths, user, machine or people's names in files or commit messages.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest previewPanel` runs one test, `"name:row"` one row. `XWinQtTest` has many test classes and asks each for the name, so look only for the line of the right class. All of `WEDQtTest` takes about 6 minutes; the limit is `TIMEOUT` (600 seconds).
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only, no Gateway uploads. No `pkill` or `killall`.
- `W` below is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores: tools and reference results on the machine where this is run.
- **`W/run-plan7/prototype.patch` is a prototype of Tasks 2-4** against the code from before Task 1. It builds and its tests pass. Use it as a source, not as a rule: it lacks comments and license headers, and this plan decides where the two differ.

## Review Focus

1. **The document closes while the preview floats, has the focus or its mouse button is down:** no crash, and no call into the deleted document. `previewCloseInDrag` (Task 3).
2. **A folder or file that can't be shown** (no pictures in it, an `.agp` without tiles, a road file without roads): no crash, and a text says so. `previewWithoutResource` (Tasks 1 and 3).
3. **A name is being typed in the hierarchy and the user clicks the preview or its title:** the name is saved in one undo step. `clickInLibraryEndsEdit` (Task 3).
4. **A window of 700 x 400, or a stored layout from before:** library, preview and map can all be used, and Restore Frames gives the preview about 300 pixels again. `previewPanel` (Task 3).
5. **Library and preview share a place as tabs:** a click on the button of the one behind brings it to the front. `stripWithTabs` (Task 2).

## Design

**1. No host for old panes.** The options were:
- a `GUI_Window`-like root pane in a widget of its own, so that `WED_LibraryPreviewPane` stays as it is. The host must copy much of `GUI_Window`: frames, bounds, mouse, modifiers, tips, holding commands back during a drag (`BeginDefer`, also ended when the release is lost, as the last step, with a check that the window still exists), no MCP jobs in between.
- **chosen:** no `GUI_Pane` at all. A drawing class without a window system, and a Qt widget of about 100 lines.

Reason: the only other old pane that is left after parts 8-10 is the "Texture" tab (`src/WEDTCE`). It has tools, keys and an undo operation that stays open during a drag, all of which the preview lacks. If it needs a host, part 9 should design it for that. The drawing code stays as it is, line by line, so the risk to it is small.

**2. Commands during a drag are allowed.** Between press and release the preview keeps only angles and sizes: no undo operation, no pointers into the document. So it needs neither `BeginDefer` nor `XWin::IsBusy`.

**3. Smooth edges come from Qt:** `QSurfaceFormat::setSamples(4)` on the widget. Our own multisampled framebuffer, the copy from it, and the Retina exception go. By Qt's source, a system without multisampling gets a plain framebuffer.

**4. OpenGL.** All contexts share textures, and the preview owns no OpenGL objects, so nothing is lost when the panel floats or moves to another screen. The pixel scale is a global that each frame sets for itself.

**5. Qt parts.** The variant button is a `QPushButton`, the two lines of information a `QLabel` under the picture. Both use the palette. The picture keeps WED's dark background, like the map: white lines and light objects need it. Without a selection the label fills the panel: "Select an item in the library".

**6. Sizes.** `AddPanel` gets a height, as a size hint is not enough: 220 instead of 300 pixels in a 900 high window. The layout version rises to 2, so **stored panel layouts start new, once**. The content may get as small as 300 x 200 (was 500 x 200).

**7. Tabs.** Replaces decision 20: a click on the button of a panel behind another tab brings it to the front; a second click hides it.

**8. Independent panels.** Closing or floating the library leaves the preview alone. It shows the last selection.

**9. The MCP server** may also drag and right-click in the preview, as no event loop can start there. Everything else outside the canvas stays as it is (decision 28).

### What was tried (Linux, prototype)

- All of `WEDQtTest`: Wayland 185 passed, 0 failed, 4 skipped; X11 188, 0, 1. `XWinQtTest` on both: only `panelHeight` failed, by one pixel; with the tolerance below it passed. The second row of `previewPanel` was added later and passed on both.
- MCP phase 2 with the changes of Task 4 on Wayland and X11, phases 1 and 3 on Wayland: 0 failures.
- Parity on Wayland against the old program, with the panels open and closed: 0 differences, although the map is 200 wider. So the parity window can stay as it is.
- Real library, light and dark, scale 1 and 1.5, with real mouse events: objects, facades, lines, roads, forests, `.agp`, polygons; turning, sizes, variants, tiles and a click on one.
- Floating on Wayland, closing the document with it floating, and opening it again: the picture is there at once, without any mouse move.
- The prototype without the checks of Task 1: an `.agp` without tiles crashed it. The road file reads past the end of an empty map; that didn't crash in the one run. The old pane has the same code there, but wasn't run with these files.
- Not tried: tabs with a real mouse (only in tests), scale 2, a second screen, the preview by hand on X11, AddressSanitizer, Windows, Mac. The prototype still lists `ObjCUtils.mm`.
- `resizeDocks` for the new panel alone gives it 212 to 222 of the wanted 300 pixels. With both docks of the side and the height from before, it gives 298.

### What goes

`src/WEDLibrary/WED_LibraryPreviewPane.{h,cpp}`; `src/UI/ObjCUtils.{h,mm}`; in the pane's code the framebuffer part of `begin3d`/`end3d`, the check for MSAA in the constructor, the empty drag and drop functions, the unused texture lookup in `MouseDown`; `PREVIEW_WIDTH`; the broadcast of `WED_PRIVATE_MSG_BASE` between preview and library; `XWin::ClickPanel` (becomes `MousePanel`).

### What users notice (for the report)

- The preview is under the library and has a title, a button at the window's edge, and can float. The map is 200 pixels wider.
- The panel layout is forgotten once.
- Information is below the picture and wraps, instead of over it. The variant button is at the top right.
- The wheel zooms smoothly with a touchpad. A click with a tiny move still picks a tile.
- After a change between feet and metres, the text changes with the next selection or drag.

---

### Task 1: No crash on empty `.agp` and road files

**Files:**
- Modify: `src/WEDLibrary/WED_LibraryPreviewPane.cpp` (`DrawOneItem`: about lines 844 and 891)
- Test: `test/qt/WEDQtTest.cpp` (`previewWithoutResource`)

`WED_ResourceMgr::GetAGP` and `GetRoad` return true for a file that has a valid header and nothing else. The preview then uses `agp->tiles[0]` and the first entry of `rd->vroad_types`.

- [ ] **Step 1: Write the failing test.** In `previewWithoutResource` add to the library text `EXPORT test/c/empty.agp empty.agp\nEXPORT test/c/empty.net empty.net\n`, to the files

```cpp
			{ "empty.agp",		"A\n1000\nAG_POINT\n" },
			{ "empty.net",		"A\n800\nROADS\n" },
```

and to `previewWithoutResource_data`

```cpp
		QTest::newRow("agp without tiles") << "empty.agp" << false;
		QTest::newRow("network without roads") << "empty.net" << false;
```

- [ ] **Step 2: Run it.** `test/qt/headless.sh wayland build_Release/WEDQtTest "previewWithoutResource:agp without tiles"`. Expected: a stack trace and `WED ends with SIGSEGV`. The road row may pass, as it only reads memory that isn't its own; Task 3 gives it a real check.
- [ ] **Step 3: Fix it.** If `agp->tiles` is empty, set `agp` to `nullptr` before anything uses it; the same for `rd` with `vroad_types`. The text at the end of the function then skips them too. Don't change `WED_ResourceMgr`: other code relies on what it returns.
- [ ] **Step 4: Run** `previewWithoutResource` on `wayland` and `x11`. Expected: all rows pass.
- [ ] **Step 5: Commit** `Library preview: no crash on an .agp without tiles or a road file without roads`, with a line in `docs/knowledge/log.md`.

---

### Task 2: The window layer: panel height, tabs, base class for OpenGL widgets

**Files:**
- Create: `src/UI/XWinQtCanvas.qt.h` (the code goes into `src/UI/XWinGL.qt.cpp`)
- Modify: `src/UI/XWin.h`, `src/UI/XWin.qt.h`, `src/UI/XWinGL.qt.cpp`, `src/UI/XWinPanels.qt.cpp`, `src/UI/XWinPanelStrip.qt.cpp`, `src/GUI/GUI_GraphState.{h,cpp}`, `src/GUI/GUI_Window.cpp`, and the header next to `XWinGL.qt.cpp` in the source lists of `cmake/WED.cmake`, `ObjView.cmake` and `Qt.cmake` (XGrinder has no OpenGL)
- Test: `test/qt/test_xwin.cpp`

**Interfaces (produced):**

```cpp
// XWin.h. height: of a panel that goes below the one added before it; 0: as Qt likes
void	AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, int height = 0);
// XWinQtImpl in XWin.qt.h; replaces kLayoutVersion in XWinPanels.qt.cpp, with its comment
enum { layout_version = 1 };
// XWinQtCanvas.qt.h
class XWinQtCanvas : public QOpenGLWidget {
public:
					XWinQtCanvas(void);
protected:
	virtual void	Draw(void) = 0;				// its context and framebuffer are current
	void			paintGL(void) final;
	bool			event(QEvent * e) override;
private:
	bool			mRedraw = false;			// once more after the next frame
};
// GUI_GraphState.h: state, pixel scale, viewport and 2D projection for a frame of w x h logical pixels. Clears nothing.
void	BeginFrame(int w, int h, float scale);
```

- [ ] **Step 1: Write the failing tests** in `test_xwin.cpp`, after `stripWithTwoPanels`. Replace the numbers in `saveState(1)` by `XWinQtImpl::layout_version`, and in `saveState(2)` by `XWinQtImpl::layout_version + 1`.

```cpp
	void stripWithTabs()								// the button of the tab behind brings it to the front, only then it hides it
	{
		PanelWin w;
		w.AddPanel("second", "Second", xwin_panel_left, 200, new QWidget);
		QVERIFY(w.Open());
		QDockWidget * second = w.Dock("second");
		auto front = [&] { return second->isVisible() && !second->visibleRegion().isEmpty(); };
		w.mImpl->tabifyDockWidget(w.Dock(), second);
		w.Dock()->raise();
		QTRY_VERIFY(second->visibleRegion().isEmpty());
		w.ClickButton("second");
		QTRY_VERIFY(front());
		w.ClickButton("second");
		QVERIFY(!second->isVisible() && w.Dock()->isVisible());
		w.ClickButton("second");
		QTRY_VERIFY(front());
	}

	void panelHeight()									// of a widget that asks for none
	{
		PanelWin w;
		w.AddPanel("second", "Second", xwin_panel_left, 200, new QWidget, 120);
		QVERIFY(w.Open());
		for (int n = 0; n < 2; ++n)
		{
			QTRY_VERIFY(abs(w.Dock("second")->height() - 120) <= 4);		// Qt shares out the line between the two
			QVERIFY(w.Dock("second")->y() > w.Dock()->y());
			w.mImpl->resizeDocks({ w.Dock("second") }, { 200 }, Qt::Vertical);
			w.ShowAllPanels();
		}
	}
```

- [ ] **Step 2: Run them.** They don't compile (`AddPanel` with six arguments). Add the parameter without using it: `panelHeight` fails at its first check, `stripWithTabs` at the first `front()`.
- [ ] **Step 3: `AddPanel`.** Before the new dock is added, note the height of the dock that was added last. After the width is set, and before `first_layout` is stored: `resizeDocks({ above, dock }, { noted - height, height }, Qt::Vertical)`. With only the new dock in the list it gets too little.
- [ ] **Step 4: The strip**, in `nextCheckState` (`XWinPanelStrip.qt.cpp`). Call `QToolButton::nextCheckState()` only if the button is unchecked or `mDock->visibleRegion()` is not empty. If the button is checked afterwards, `mDock->raise()`: Qt shows a panel behind the other tab again.
- [ ] **Step 5: `XWinQtCanvas`.** Move from `XWinQtGL` what isn't about its `XWin`: the `frameSwapped` connection with the second frame, `event`, and in `paintGL` the two `glPixelStorei`, `StDrawing` and the alpha clear after the drawing. `initializeGL` goes, as `paintGL` sets the same. `XWinQtGL` derives from it; its `Draw` has the `XWinQtKeep`, the `owner`, `ready` and `in_resize` check, `GLDraw`, and the palette colour otherwise. `in_resize`, `resizeEvent`, `metric` and `test_scale` stay there.
- [ ] **Step 6: `BeginFrame`.** Move from `GUI_Window::GLDraw`, in this order: `BindTex(0, 0)`, `Init()`, `GUI_SetPixelScale`, `GUI_Viewport`, projection with `GUI_Ortho(w, h, -1000.0, 0.01)`, modelview, `GUI_LineWidth(1)`, `GUI_PointSize(1)`. `GLDraw` calls it and goes on with its clear, `mState.Reset()` and the scissor test.
- [ ] **Step 7: Run** both test programs on `wayland` and `x11`. Expected: 0 failed. ObjView and XGrinder still build.
- [ ] **Step 8: Commit** `Qt panels: a height, and the strip's button raises a panel behind another tab`.

---

### Task 3: The preview in its own panel

**Files:**
- Create: `src/WEDLibrary/WED_LibraryPreview.{h,cpp}`, `src/WEDLibrary/WED_LibraryPreviewWidget.qt.{h,cpp}`
- Delete: `src/WEDLibrary/WED_LibraryPreviewPane.{h,cpp}` (start `WED_LibraryPreview.cpp` with `git mv`), `src/UI/ObjCUtils.{h,mm}`
- Modify: `cmake/WED.cmake` (the library files, and **`src/UI/ObjCUtils.mm` in the `APPLE` list at the top: Linux doesn't notice if it stays**), `src/UI/XWin.qt.h` (`layout_version = 2`), `src/WEDLibrary/WED_LibraryPanel.h`, `src/WEDLibrary/WED_LibraryPanel.qt.cpp`, `src/WEDWindows/WED_DocumentWindow.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `XWin::AddPanel(..., int height)`, `XWinQtCanvas`, `GUI_GraphState::BeginFrame` from Task 2.
- Produces:

```cpp
// No Qt in here, and no window: sizes and places are in logical pixels, y from the bottom
class WED_LibraryPreview {
public:
	WED_LibraryPreview(WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr);
	void			SetResource(const string& path, int res_type, int variants);	// "", res_None: nothing
	const string&	GetResource(void) const;
	string			GetVariant(void) const;				// "1/2", or "2D" and "3D" for a forest; empty if there is only one
	void			NextVariant(void);
	string			GetInfo(void) const;				// up to two lines
	void			Draw(int w, int h, float scale);	// all of the current framebuffer
	void			Press(int x, int y, int w, int h);	// before Drag. In a .pol it chooses the part of the texture
	void			Drag(int dx, int dy, bool sizes);	// since Press. Turns the object, or changes its size
	void			Zoom(double notches);
	string			GetItemAt(int x, int y, int w, int h) const;	// in the picture of a folder, else empty
};
class WED_LibraryPreviewWidget : public XWinQtCanvas {
public:
	WED_LibraryPreviewWidget(WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr);
	void			SetResource(const string& path, int res_type, int variants);
	const string&	GetResource(void) const;
	void			Detach(void);						// from WED. The window deletes the widget, which can be later.
	std::function<void(const string&)>	on_pick;		// a picture of a folder was clicked
};
// WED_LibraryPanel
WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr, WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr);
void	SetMap(WED_MapPane * map);
```

  The panel's id is `"library_preview"`, its title `"Library Preview"` ("Preview Window" in the View menu is the 3D window).

- [ ] **Step 1: Adapt the tests' helpers.** Remove `ShownBy` and `ExposeShown`. Add, next to `struct Library`, a `struct Preview` made from a `Doc`: `dock` (`findChild<QDockWidget *>("library_preview")`), `view`, `variant` (the `QPushButton` in it), `info` (the `QLabel`), `Shows()` and `Drag(button, from, to)`. `Library::Place` places the preview the same way, but for `"floating"` it closes the preview: with two floating windows the wrong one can be active, and a docked preview would still take the room.
- [ ] **Step 2: Port the tests** that look for the old pane or for its 200 pixels:
  - `libraryPicksTool`, `libraryTellsMapAndPreview`, `libraryKeepsItsStateOverRebuild`, `previewClickMarksRow`: through `Preview`; variants with a click on `variant`.
  - `previewWithoutResource`: mouse and wheel (`QWheelEvent`) on `view`. New at the end: `if (item.startsWith("empty")) QVERIFY(preview.info->text().startsWith("No preview for this"));`
  - `previewIsDrawnForEachSelection`: count `QOpenGLWidget::aboutToCompose` of `view`.
  - `previewClickOnTile`: `view->setFixedSize(300, 220)`, which gives 5 x 4 tiles for the 17 pictures. Rows (x, y from the bottom, picked): empty tile 0.9, 0.1, none; first 0, 1, `a.obj`; last column 1, 1, `e.obj`; last 0.3, 0, `q.obj`. Clicks are limited to the last pixel; the rows for borders without a tile go, as there are none any more.
  - `storedPlaceStays`: the scale is `(double) w / ImplOf(doc.w)->size[0]` for `place[4] == "4000"`, the case for `w == 700` goes, and tables count wherever they are, not only right of the middle. `splittersComeBack`, row "docked and closed": the window gets 900 narrower instead of 700.
- [ ] **Step 3: Write the new tests.** In `clickInLibraryEndsEdit` two rows, `"preview"` (a click in the middle of `view`) and `"preview's title"` (`QPoint(dock->width() / 3, view->y() / 2)` in `dock`). And:

```cpp
	void previewPanel_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::newRow("new") << "";
		QTest::newRow("layout from before the preview had a panel") << "AAAA/wAAAAH9AAAAAQAAAAAAAAEsAAADhPwCAAAAAfsAAAAOAGwAaQBiAHIAYQByAHkIAAAAFwAAA4QAAACeAP///wAABrYAAAOEAAAABAAAAAQAAAAIAAAACPwAAAACAAAAAAAAAAEAAAAUAHMAdAByAGkAcABfAGwAZQBmAHQDAAAAAP////8AAAAAAAAAAAAAAAEAAAABAAAAFgBzAHQAcgBpAHAAXwByAGkAZwBoAHQCAAAAAP////8AAAAAAAAAAA==";
	}
	void previewPanel()										// under the library, and the map has all of the rest
	{
		QFETCH(QString, stored);
		GUI_SetPrefString("qt", "document_panels", stored.toUtf8());
		Doc doc = NewDoc();
		Library lib(doc);
		Preview preview(doc);
		QVERIFY(preview.view);
		XWinQtImpl * im = ImplOf(doc.w);
		QVERIFY(lib.dock->isVisible() && preview.dock->isVisible());
		for (QSize size : { QSize(1400, 900), QSize(700, 400), QSize(1400, 900) })
		{
			doc.w->Resize(size.width(), size.height());
			doc.w->ShowAllPanels();
			QTest::qWait(300);
			QCOMPARE(im->dockWidgetArea(preview.dock), Qt::LeftDockWidgetArea);
			QVERIFY(preview.dock->y() > lib.dock->geometry().bottom());
			QCOMPARE(preview.dock->width(), lib.dock->width());
			QVERIFY(preview.view->width() >= 100 && preview.view->height() >= 100 && lib.list->height() >= 40);
			int b[4];
			doc.w->GetMapPane()->GetBounds(b);
			QCOMPARE(b[0], 0);
			QVERIFY(b[2] >= 80);
		}
		QVERIFY(abs(preview.dock->height() - 300) <= 10);
	}

	void previewCloseInDrag_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void previewCloseInDrag()								// commands work while its button is down, as it changes no document
	{
		QFETCH(bool, floating);
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("three.fac");
		Preview preview(doc);
		preview.dock->setFloating(floating);
		QVERIFY(QTest::qWaitForWindowExposed(preview.view->window()->windowHandle()));
		QWindow * w = preview.view->window()->windowHandle();
		const QPoint at = preview.view->mapTo(preview.view->window(), preview.view->rect().center());
		QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, at);
		QTest::mouseMove(w, at + QPoint(20, 5));
		const string before = doc.Content();
		doc.w->DispatchHandleCommand(gui_Undo);
		QVERIFY(doc.Content() != before);
		QPointer<QWidget> view(preview.view);
		doc.w->DispatchHandleCommand(gui_Close);
		QVERIFY(!doc.IsOpen());
		if (view)											// the events that the system still sends
		{
			const QPoint c = view->rect().center();
			QMouseEvent move(QEvent::MouseMove, c, view->mapToGlobal(c), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(view, &move);
		}
		QTRY_VERIFY(!view);
	}
```

- [ ] **Step 4: Build `WEDQtTest`.** Expected: it doesn't compile, as `WED_LibraryPreviewWidget` is missing.
- [ ] **Step 5: The drawing class.** From the old pane; the code that draws objects, facades, polygons, lines, roads and so on stays as it is.
  - `Draw`: `BeginFrame`, then the background `gradient.png` over everything (the packer drew it before), then each item with `GUI_Scissor` set to its own tile. One place sets the scissor box; the `res_Polygon` case set it and left it, which would clip the tiles after it.
  - The includes of `glu.h` and `ObjCUtils.h` go with the code that used them. On the Mac nothing else brings `glu.h` in, so check that no `glu...` call is left.
  - `begin3d` keeps `GUI_Viewport` and the matrices, without framebuffers. The aspect ratio comes from logical sizes.
  - Tiles: one private function gives the box of tile `n` (columns and rows from `best_num_cols` and `best_num_rows`, edges as `w * x / num_x`). `Draw` and `GetItemAt` both use it.
  - `GetInfo` is the text part of `DrawOneItem`, for `mRes` only, without the font calls. New texts: `No preview for this object available` (`.agp` without tiles), `No preview for this road network available`, `No previews for this folder available` (a folder without pictures).
  - `Zoom`: factor `pow(1.2, -notches)`, limited to 0.1 to 3.0 as before.
- [ ] **Step 6: The widget.**
  - Constructor: 4 samples in the format, `Qt::ClickFocus` (an OpenGL widget takes no focus by default, and then a click on it or on the panel's title would end no open edit), minimum 100 x 100.
  - A `QVBoxLayout` without margins and with `QLayout::SetNoConstraint`: the `QPushButton` at the right (tooltip "Show the next variant", hidden if `GetVariant()` is empty), a stretch, the `QLabel`. The label: `autoFillBackground`, word wrap, margin 4, `Qt::WA_TransparentForMouseEvents`, and **`Qt::PlainText`**, as descriptions come from files.
  - One private function updates button, label and picture after each change. Without a resource the label is centred and has all of the room, with "Select an item in the library".
  - The mouse: a left drag turns, a right drag changes sizes. A left release closer to the press than `QApplication::startDragDistance()` is a click: `GetItemAt`, then `on_pick` with a copy of the path. The wheel: `angleDelta().y() / 120.0`. Convert y: `height() - 1 - y`.
  - `Detach` deletes the drawing class and clears `on_pick`. Every handler, `Draw` and the button's lambda must do nothing after it.
- [ ] **Step 7: The panel.** `WED_LibraryPanel` makes the widget (kept in a `QPointer`), adds it after the library with the same width and a height of 300, and gives it a `GUI_QtFocus` of its own. The destructor deletes both `GUI_QtFocus` and calls `Detach` before anything else: the managers are already gone when the window closes. `Select` calls `SetResource("", res_None, 1)` instead of `ClearResource`. What `ReceiveMessage` did for a clicked picture becomes a private `Picked(const string& vpath)`, with an `XWinQtKeep` and a return if `owner` is gone after `Select`. On `msg_LibraryChanged` the preview gets an `update()`.
- [ ] **Step 8: The window.** In `WED_DocumentWindow.cpp` remove the pane, `PREVIEW_WIDTH` and its two uses in `PlaceSplitters`. `MIN_CONTENT` is `300, 200` (`MIN_MAP_WIDTH` + `MIN_RIGHT_WIDTH`). Raise `layout_version` to 2.
- [ ] **Step 9: Run** all of `WEDQtTest` and `XWinQtTest` on `wayland` and `x11`. Expected: 0 failed.
- [ ] **Step 10: Look at it.** Start WED on the virtual display with `W/run-plan7/sess.sh` and `d6.py` as examples (they click through the real library and take pictures; `KDE=` chooses light or dark). Check: preview under the library, no column beside the tools, smooth edges, tiles with names, text readable in light and dark.
- [ ] **Step 11: Commit** `The library preview has its own panel under the library`.

---

### Task 4: The MCP server can drag in the preview; parity

**Files:**
- Modify: `src/UI/XWin.h`, `src/UI/XWinPanels.qt.cpp`, `src/WEDMCP/WED_MCPToolsMap.cpp` (`mouse` and its description), `docs/knowledge/wed-mcp.md`
- Test: `test/mcp/test_phase2.py` (`test_library_panel`), `test/qt/WEDQtTest.cpp` (callers of `ClickPanel`)

**Interfaces (produced, replaces `ClickPanel`):**

```cpp
// A click (1 point) or drag outside of the content, with gui_*Flag. button: 0 left, 1 right. Only an OpenGL widget in a panel takes
// drags and the right button. False if it isn't possible: a popup or dialog is open, or it could open one or start a drag and drop.
bool	MousePanel(const vector<pair<int, int> >& points, int button, int flags);
```

- [ ] **Step 1: Write the failing test** at the end of the part in `test_library_panel` where `find_facade` has chosen a facade:

```python
    y = bottom - 120                                                    # in the preview
    picture = lambda: [r[40 * 3:(left - 10) * 3] for r in pixels(scratch, "full")[0][y - 60:y + 60]]
    before = picture()
    drag = lambda *points: call("mouse", space="full", action="drag", points=[{"x": a, "y": b} for a, b in points])
    drag((left // 2, y), (left // 2 + 60, y + 20))
    check("a drag in the preview turns the object", picture() != before)
    check("a right click in the preview works", click(left // 2, y, button=1) != "not_possible")
```

  In `find_facade`, `x` starts at 40 instead of 20: at 20 it now hits the strip's second button and closes the preview.

  Replace the two checks of the strip at the end, from `before = width()`. With two panels at the left, the canvas gets wider only when both are hidden, and the old search passes only if it happens to click each button an odd number of times:

```python
    # The strip has a button for the library and one for the preview. The canvas gets the room when both panels are hidden.
    panels = lambda: [r[40 * 3:(left - 10) * 3] for r in pixels(scratch, "full")[0]]
    buttons, before, shown = [], width(), panels()
    for y in range(top + 5, top + 250, 24):
        click(9, y)
        if panels() != shown:
            buttons.append(y)
            click(9, y)
            shown = panels()                                            # the selection can look different without the focus
    both = lambda: buttons and [click(9, y) for y in (buttons[0], buttons[-1])]
    both()
    check("clicks on the strip hide both panels", width() > before + 100)
    both()
    check("and show them again", width() == before)
```

  The other checks stay: a right click on the library's list, and a drag from the canvas into a panel, are refused.
- [ ] **Step 2: Run it:** `test/qt/headless.sh wayland python3 test/mcp/test_phase2.py build_Release/WED`. Expected: a `ToolError` with `not_possible` at the drag.
- [ ] **Step 3: `MousePanel`.** As `ClickPanel`, with events for press, each further point and release, all to the window's `QWindow`. With more than one point or the right button, the widget at the first point must be a `QOpenGLWidget` other than the content, else return false before anything is sent. Check `windowHandle()` before each event.
- [ ] **Step 4: `mouse`.** If any point is outside `canvas_rect`, all points stay in window pixels and go to one `MousePanel` call. A drag that starts on the canvas and ends in a panel is still refused, also `move` and points with `lat`/`lon` in such a call. Answer as today, one server tick later; `events` is the number of points + 1. Change the tool's description and the error text: drags and the right button work in the library preview.
- [ ] **Step 5: Run** phase 2 on both modes, then `test_phase1.py` and `test_phase3.py`. Expected: `0 failure(s)`. Phase 2 takes about 70 seconds, as the script reads many pictures.
- [ ] **Step 6: Parity:** `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `headless.sh`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Then the same with both panels closed. `W/run-plan7/wed-closed.sh` starts a WED like that; make a copy that starts `build_Release/WED`. Its layout is in `closed.prefs` there. Expected: `0 difference(s)` in both. `map_rect` and `window_size` are listed for information only.
- [ ] **Step 7: Commit** `MCP: drags and right clicks in the library preview`. In `wed-mcp.md` replace the lines on `ClickPanel` and on what is refused.

---

### Task 5: Checks by hand, and the documents

**Files:**
- Modify: `docs/knowledge/` `wed-ui-panes.md`, `gui-framework.md`, `bitmap-texture-and-ddstool.md`, `wed-core-services.md`, `wed-map-and-tce.md`, `index.md`, `log.md`; `docs/superpowers/qt-widgets/decisions.md`, `docs/superpowers/qt-widgets/slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 7 only)

- [ ] **Step 1: By hand on the virtual display,** with real mouse events (`W/run-plan7/lib7.py`) and pictures that you look at. Dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11.
  - Drag the preview out, dock it right, make tabs of library and preview, use both strip buttons, View > Restore Frames.
  - Close and open the document with the preview floating, and hidden.
  - Select an object, a facade, a forest, a line, a polygon with parts, a road network, an `.agp`, a folder with many pictures and one without any. Turn, change sizes, zoom, next variant.
  - A click on the preview, then the letter "m": the map tool must not change (as in the library, decision 24). After a click on the map it does.
  - Open a file with a stored window of 700 x 400.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 2: AddressSanitizer,** if an ASan build is at hand (slice-report.md says which two lines a copy needs changed): `previewWithoutResource`, `previewCloseInDrag`, `previewClickOnTile`. Expected: no report. If there is none, say so in the report.
- [ ] **Step 3: Knowledge articles.** Search `docs/knowledge` for `WED_LibraryPreviewPane`, `PREVIEW_WIDTH`, `begin3d`, `get_retina_backing`, `kLayoutVersion`, `ClearResource`; every hit is out of date. Add:
  - gui-framework.md: `XWinQtCanvas` for each new OpenGL widget, and why (alerts while drawing, alpha on Wayland, the shared context); `AddPanel`'s height; the strip with tabs; smooth edges per widget with `setSamples`. Remove the notes on framebuffers and the scissor box in `begin3d`.
  - wed-ui-panes.md: the window without the column, `MIN_CONTENT`; the preview's two classes, who deletes what and when (`Detach`).
  - `log.md`: one line per article.
- [ ] **Step 4: Decisions,** from number 30, in the form Question, Options, Choice, Reason, Reverse: no host (Design 1); commands during a drag (2); Qt's multisampling (3); Qt label and button, dark picture (5); height and layout version (6); tabs (7); MCP drags (9). In 10, 20, 26 and 28 add one line that says which new entry changes them.
- [ ] **Step 5: Report.** In `slice-report.md`: mark part 7 as done, with the results of the test runs in its table's form, "What users notice" from above, and the list below. In the main plan change part 7's "Canvas host" text to what was built, and name the question of a host in part 9.
- [ ] **Step 6: Commit** `Docs: part 7, the library preview panel`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts, as in the list for the first slice. Heights of titles and strips differ, so `previewPanel` and `test_library_panel` may need other tolerances.
2. The preview shows a picture, and its edges are smooth. On a Retina Mac this is new: the old code switched smoothing off there.
3. Move the floating preview to a screen with another scale. The picture must stay sharp and fill the panel; the map must not change.
4. Float, dock, hide and show it with an object in it: never black or empty.
5. Right drag on a facade with a mouse, and on a Mac with a two-finger press and with Ctrl and a drag.
6. The variant button and the text in light and dark, also with the change while WED runs.
7. On a Mac: while a name is being edited, click the variant button. Buttons take no focus there, so the edit may stay open; the name must not be lost.
8. Windows with an old graphics driver, or a virtual machine: a picture without smooth edges is fine, none is not.

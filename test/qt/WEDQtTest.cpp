// Tests on Qt that need all of WED, as src/GUI can't be built without it.

#include "XQtApp.qt.h"
#include <QtTest>
#include <QMenu>
#include <QMenuBar>
#include "XWin.qt.h"
#include "GUI_Application.h"
#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Menus.h"
#include "GUI_PixelScale.h"
#include "GUI_Table.h"
#include "GUI_TextTable.h"
#include "GUI_Timer.h"
#include "GUI_Window.h"
#include "WED_CreateToolBase.h"
#include "WED_Map.h"
#include "WED_TCE.h"
#include "WED_ToolUtils.h"
#include <QMimeData>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qwindowsysteminterface.h>

FILE * gLogFile = stdout;		// for LOG_MSG

// Fills more than its own area, so that it shows whether it is clipped.
class ColorPane : public GUI_Pane {
public:
	ColorPane(GUI_Pane * parent, int l, int b, int r, int t, int red, int green, int blue) : rgb { red, green, blue }
	{
		SetBounds(l, b, r, t);
		SetParent(this->parent = parent);
		Show();
	}
	void	Draw(GUI_GraphState * g) override
	{
		if (on_draw) { on_draw(g); return; }
		g->SetState(false, 0, false, false, false, false, false);
		glColor3ub(rgb[0], rgb[1], rgb[2]);
		Quad(-10, -10, 2000, 2000);
	}
	int		MouseDown(int x, int y, int button) override	{ hits.push_back(QPoint(x, y)); return 1; }

	static void	Quad(int l, int b, int r, int t)			// clockwise: a front face for WED
	{
		glBegin(GL_QUADS);
		glTexCoord2f(0, 0); glVertex2i(l, b);
		glTexCoord2f(0, 1); glVertex2i(l, t);
		glTexCoord2f(1, 1); glVertex2i(r, t);
		glTexCoord2f(1, 0); glVertex2i(r, b);
		glEnd();
	}

	GUI_Pane *								parent = nullptr;
	int										rgb[3];
	std::function<void(GUI_GraphState *)>	on_draw;
	vector<QPoint>							hits;
};

struct Picture {
	int						w = 0, h = 0;
	vector<unsigned char>	rgba;
	bool operator==(const Picture& p) const { return w == p.w && h == p.h && rgba == p.rgba; }
	QColor at(int x, int y) const { const unsigned char * p = &rgba[(y * w + x) * 4]; return QColor(p[0], p[1], p[2]); }
};

static const int kBounds[4] = { 50, 50, 450, 350 };

class TestWindow : public GUI_Window {
public:
	TestWindow(const int bounds[4] = kBounds) : GUI_Window("WEDQtTest", xwin_style_resizable | xwin_style_visible, bounds, nullptr) { }

	using GUI_Window::KeyPressed;
	int		HandleKeyPress(uint32_t ch, int vk, GUI_KeyFlags flags) override	{ keys.push_back({ (int) ch, vk, flags }); return 1; }

	vector<vector<int> >	keys;

	Picture		Capture(void)			// empty if nothing was drawn
	{
		Picture p;
		bool done = false;
		RequestCapture([&](int w, int h, const vector<unsigned char>& rgba) { p.w = w; p.h = h; p.rgba = rgba; done = true; });
		if (!QTest::qWaitFor([&] { return done; })) RequestCapture(CaptureFunc());
		return p;
	}
};

enum { cmd_Sub = GUI_APP_MENUS, cmd_Children };

class TestApp : public GUI_Application {
public:
	TestApp(int& argc, char ** argv) : GUI_Application(argc, argv) { }		// never deleted: that would end Qt

	void	AboutBox(void) override						{ }
	void	Preferences(void) override					{ log << "prefs"; }
	bool	CanQuit(void) override						{ log << "can quit?"; return false; }
	void	OpenFiles(const vector<string>&) override	{ }

	QStringList	log;
};

class CommandWindow : public GUI_Window {
public:
	CommandWindow(int style = xwin_style_resizable) : GUI_Window("Commands", style | xwin_style_visible, kBounds, gApplication) { }

	int		HandleCommand(int cmd) override		{ log << QString("command %1").arg(cmd); return 1; }
	int		CanHandleCommand(int cmd, string& ioName, int& ioCheck) override
	{
		if (cmd == gui_Undo) ioName = "Undo it";
		ioCheck = cmd == cmd_Sub;
		return cmd == gui_Save || cmd == cmd_Sub;
	}
	void	Type(int key, Qt::KeyboardModifiers m = Qt::ControlModifier)
	{
		QTest::keyClick(mImpl->windowHandle(), Qt::Key(key), m);
	}
	QMenuBar *	Bar(void)	{ return qobject_cast<QMenuBar *>(mImpl->menuWidget()); }

	QStringList	log;
};

class DropPane : public ColorPane {
public:
	DropPane(GUI_Pane * parent, int l, int b, int r, int t) : ColorPane(parent, l, b, r, t, 0, 0, 0) { }

	QStringList			log;
	GUI_DragOperation	answer = gui_Drag_Move, drop_answer = gui_Drag_Move;
	std::function<void()>	on_down;

	int		MouseDown(int x, int y, int button) override	{ if (on_down) on_down(); return 1; }

	void	Log(const char * what, int x, int y, GUI_DragData * drag, GUI_DragOperation recommended)
	{
		bool sel = drag->CountItems() == 1 && drag->NthItemHasClipType(0, GUI_RegisterPrivateClipType("WED_Selection"));
		QString line = QString("%1 %2,%3 %4 %5").arg(what).arg(x).arg(y).arg(sel ? "selection" : "foreign").arg(recommended);
		if (log.isEmpty() || log.last() != line) log << line;
	}
	GUI_DragOperation	DragEnter(int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("enter", x, y, d, r); return answer; }
	GUI_DragOperation	DragOver (int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("over", x, y, d, r); return answer; }
	GUI_DragOperation	Drop     (int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("drop", x, y, d, r); return drop_answer; }
	void				DragLeave(void) override					{ log << "leave"; }
	void				DragScroll(int x, int y) override			{ ++scrolls; scroll_at = QPoint(x, y); }
	int					GetHelpTip(int x, int y, int b[4], string& tip) override
	{
		GetBounds(b);
		tip = "a tip";
		return 1;
	}
	int		scrolls = 0;
	QPoint	scroll_at;
};

class TestTool : public WED_CreateToolBase {
public:
	TestTool(WED_Map * map) : WED_CreateToolBase("test", map, map, nullptr, nullptr, 1, 99, 0, 0, 0, 0) { }
	int		paths = 0;
	void	AcceptPath(const vector<Point2>&, const vector<Point2>&, const vector<Point2>&, const vector<int>, const vector<int>, int) override { ++paths; }
	bool	CanCreateNow(void) override					{ return true; }
	const char *	GetStatusText(void) override		{ return nullptr; }
};

class TestCells : public GUI_TextTableProvider {
public:
	int		doubles = 0;
	int		DoubleClickCell(int, int) override			{ ++doubles; return 1; }

	void	GetCellContent(int, int, GUI_CellContent& c) override	{ c.content_type = gui_Cell_None; c.can_delete = c.can_disclose = c.can_select = c.can_drag = c.can_edit = 0; c.indent_level = 0; }
	void	GetEnumDictionary(int, int, GUI_EnumDictionary&) override { }
	void	AcceptEdit(int, int, const GUI_CellContent&, int) override { }
	void	ToggleDisclose(int, int) override { }
	void	DoDeleteCell(int, int) override { }
	void	DoDrag(GUI_Pane *, int, int, int, int[4]) override { }
	void	SelectionStart(int) override { }
	int		SelectGetExtent(int&, int&, int&, int&) override { return 0; }
	int		SelectGetLimits(int&, int&, int&, int&) override { return 0; }
	void	SelectRange(int, int, int, int, int) override { }
	void	SelectionEnd(void) override { }
	int		SelectDisclose(int, int) override { return 0; }
	int		TabAdvance(int&, int&, int, GUI_CellContent&) override { return 0; }
	void	GetLegalDropOperations(int&, int&, int&) override { }
	GUI_DragOperation	CanDropIntoCell(int, int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation, int&, int&) override { return gui_Drag_None; }
	GUI_DragOperation	CanDropBetweenColumns(int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation) override { return gui_Drag_None; }
	GUI_DragOperation	CanDropBetweenRows(int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation) override { return gui_Drag_None; }
	GUI_DragOperation	DoDropIntoCell(int, int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation) override { return gui_Drag_None; }
	GUI_DragOperation	DoDropBetweenColumns(int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation) override { return gui_Drag_None; }
	GUI_DragOperation	DoDropBetweenRows(int, GUI_DragData *, GUI_DragOperation, GUI_DragOperation) override { return gui_Drag_None; }
};

// Ten rows, of which one is selected
class RowCells : public TestCells {
public:
	int		row = 5;
	int		SelectGetExtent(int& x1, int& y1, int& x2, int& y2) override { x1 = x2 = 0; y1 = y2 = row; return 1; }
	int		SelectGetLimits(int& x1, int& y1, int& x2, int& y2) override { x1 = x2 = y1 = 0; y2 = 9; return 1; }
	void	SelectRange(int, int y1, int, int, int) override { row = y1; }
};

class WEDTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void cleanup()
	{
		GUI_SetPixelScale(1);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void stateResetEachFrame()
	{
		TestWindow w;
		ColorPane pane(&w, 0, 0, 400, 300, 0, 0, 0);
		GLuint tex = 0;
		pane.on_draw = [&](GUI_GraphState * g)
		{
			if (!tex)
			{
				const unsigned char dots[16] = { 255,0,0,255, 0,255,0,255, 0,0,255,255, 255,255,0,255 };
				glGenTextures(1, &tex);
				glBindTexture(GL_TEXTURE_2D, tex);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, dots);
			}
			glColor4f(1, 0, 0, 0.5);
			ColorPane::Quad(10, 10, 60, 60);
			ColorPane::Quad(120, 10, 70, 60);			// back face: not drawn
			glEnable(GL_BLEND);
			ColorPane::Quad(130, 10, 180, 60);
			glEnable(GL_TEXTURE_2D);
			g->BindTex(tex, 0);
			glColor4f(1, 1, 1, 1);
			ColorPane::Quad(190, 10, 240, 60);

			glCullFace(GL_FRONT);
			glFrontFace(GL_CCW);
			glBlendFunc(GL_ONE, GL_ONE);
			glAlphaFunc(GL_LESS, 0.5);
			glEnable(GL_ALPHA_TEST);
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_NEVER);
		};
		Picture first = w.Capture();
		QCOMPARE(first.w, 400);
		QCOMPARE(first.at(30, 30), QColor(255, 0, 0));
		QCOMPARE(first.at(95, 30), QColor(255, 255, 255));
		QCOMPARE(first.at(200, 20), QColor(255, 0, 0));
		QVERIFY(w.Capture() == first);
		QVERIFY(w.Capture() == first);
		w.SetGLContext();
		glDeleteTextures(1, &tex);
	}

	void keysArriveOnce()
	{
		TestWindow w;
		w.KeyPressed('a', GUI_VK_A, gui_DownFlag, 0);
		w.KeyPressed('a', GUI_VK_A, gui_UpFlag, 0);			// 16 is also VK_SHIFT on Windows
		QCOMPARE(w.keys, (vector<vector<int> >{ { 'a', GUI_VK_A, gui_DownFlag }, { 'a', GUI_VK_A, gui_UpFlag } }));
	}

	void captureIsLogicalSize()
	{
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		for (float s : { 0.0f, 1.25f, 1.5f, 2.0f })		// 0: the real one
		{
			w.SetPixelScaleForTest(s);
			Picture p = w.Capture();
			QCOMPARE(QSize(p.w, p.h), QSize(400, 300));
			QCOMPARE(p.at(0, 0), QColor(255, 0, 0));
			QCOMPARE(p.at(131, 299), QColor(255, 0, 0));
			QCOMPARE(p.at(135, 0), QColor(0, 0, 255));
			QCOMPARE(p.at(399, 299), QColor(0, 0, 255));
		}
	}

	void captureOfSmallerFramebuffer()		// Qt can round to one pixel less than GUI_ToDevice
	{
		const int bounds[4] = { 50, 50, 500, 400 };		// a Resize() could still be on its way when we capture
		TestWindow w(bounds);
		ColorPane pane(&w, 0, 0, 450, 350, 255, 0, 0);
		w.SetPixelScaleForTest(1.13f);
		int fb[2] = { 0, 0 };
		pane.on_draw = [&](GUI_GraphState * g)
		{
			QSize z = w.mImpl->content->size() * (double) w.GetPixelScale();
			fb[0] = z.width();
			fb[1] = z.height();
			g->SetState(false, 0, false, false, false, false, false);
			glColor3ub(255, 0, 0);
			ColorPane::Quad(-10, -10, 2000, 2000);
		};
		Picture p = w.Capture();
		QCOMPARE(QSize(p.w, p.h), QSize(450, 350));
		QCOMPARE(QSize(fb[0] + 1, fb[1] + 1), QSize(GUI_ToDevice(450), GUI_ToDevice(350)));
		QCOMPARE(p.at(449, 100), QColor(255, 0, 0));
		QCOMPARE(p.at(100, 349), QColor(255, 0, 0));
		QCOMPARE(p.at(449, 349), QColor(255, 0, 0));
	}

	void fontMetricsUnchanged()
	{
		const string text = "WorldEditor 123.45 \xC3\xBC";
		for (int font = 0; font < font_Max; ++font)
		{
			GUI_SetPixelScale(1);
			const float width = GUI_MeasureRange(font, text.data(), text.data() + text.size());
			const float height = GUI_GetLineHeight(font);
			QVERIFY(width > 0 && height > 0);
			for (float s : { 1.25f, 1.5f, 2.0f })
			{
				GUI_SetPixelScale(s);
				QCOMPARE(GUI_MeasureRange(font, text.data(), text.data() + text.size()), width);
				QCOMPARE(GUI_GetLineHeight(font), height);
			}
		}
	}

	void scaleChangeRealigns()
	{
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		Picture before;
		for (float s : { 1.0f, 2.0f, 1.0f })
		{
			w.SetPixelScaleForTest(s);
			Picture p = w.Capture();
			QCOMPARE(p.w, 400);
			if (before.w == 0) before = p;
			QVERIFY(p == before);					// at 2 as well: plain colours, and all edges on whole pixels

			left.hits.clear();
			right.hits.clear();
			for (int x : { 132, 133 })
			{
				QTest::mousePress(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, 10));
				QTest::mouseRelease(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, 10));
			}
			QCOMPARE(left.hits, vector<QPoint>{ QPoint(132, 290) });
			QCOMPARE(right.hits, vector<QPoint>{ QPoint(133, 290) });
		}
	}

	void menusAndCommands()
	{
		static const GUI_MenuItem_t edit_menu[] = {
			{ "&Undo",	'Z',	gui_ControlFlag,	0,	gui_Undo },
			{ "-",		0,		0,					0,	0 },
			{ "More",	0,		0,					0,	0 },
			{ "&Save",	'S',	gui_ControlFlag,	0,	gui_Save },
			{ NULL,		0,		0,					0,	0 } };
		static const GUI_MenuItem_t more_menu[] = {
			{ "Sub",	'U',	gui_ControlFlag,	0,	cmd_Sub },
			{ NULL,		0,		0,					0,	0 } };
		static const GUI_MenuItem_t other_menu[] = {
			{ "Sub",	'T',	gui_ControlFlag,	0,	cmd_Sub },
			{ NULL,		0,		0,					0,	0 } };

		// The start window exists before the menus do
		CommandWindow w;
		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QVERIFY(!w.Bar());
		GUI_Menu edit = gApplication->CreateMenu("&Edit", edit_menu, gApplication->GetMenuBar(), 0);
		GUI_Menu more = gApplication->CreateMenu("More", more_menu, edit, 2);
		QVERIFY(w.Bar());
		QTRY_COMPARE(w.mImpl->content->size(), QSize(400, 300));
		QMenu * menu = w.Bar()->actions()[0]->menu();
		QCOMPARE(menu->actions().size(), 4);
		QVERIFY(menu->actions()[2]->menu());

		emit menu->aboutToShow();
		QCOMPARE(menu->actions()[0]->text(), QString("Undo it"));
		QVERIFY(!menu->actions()[0]->isEnabled());
		QVERIFY(menu->actions()[3]->isEnabled());
		emit menu->actions()[2]->menu()->aboutToShow();
		QVERIFY(menu->actions()[2]->menu()->actions()[0]->isChecked());
		emit menu->actions()[2]->menu()->aboutToHide();
		emit menu->aboutToHide();

		w.Type('S');
		w.Type('U');
		w.Type('Z');
		QCOMPARE(w.log, (QStringList{ QString("command %1").arg(gui_Save), QString("command %1").arg(cmd_Sub) }));

		// GUI keeps a command until the button is up
		w.log.clear();
		{
			ColorPane pane(&w, 0, 0, 400, 300, 0, 0, 0);
			QTest::mousePress(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
			w.Type('S');
			QCOMPARE(w.log, QStringList());
			QTest::mouseRelease(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
			QCOMPARE(w.log, QStringList(QString("command %1").arg(gui_Save)));
		}

		// Popup menus don't touch the menu bar
		QPointer<QMenuBar> bar = w.Bar();
		for (int want : { 3, -1 })
		{
			QTimer t;
			connect(&t, &QTimer::timeout, &t, [&]
			{
				QMenu * popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
				if (!popup) return;
				t.stop();
				if (want < 0)	QTest::keyClick(popup, Qt::Key_Escape);
				else			popup->setActiveAction(popup->actions()[want]), QTest::keyClick(popup, Qt::Key_Return);
			});
			t.start(50);
			QCOMPARE(w.PopupMenuDynamic(edit_menu, 100, 200, 0, 0), want);
		}
		QCOMPARE(w.Bar(), bar.data());

		// Dialogs have no menu bar, except on the Mac, but the shortcuts work
		{
			CommandWindow dialog(xwin_style_modal);
			QVERIFY(QTest::qWaitForWindowActive(dialog.mImpl->windowHandle()));
			QTRY_COMPARE(QApplication::activeWindow(), dialog.mImpl);
			QCOMPARE(dialog.Bar() != nullptr, bool(APL));
			dialog.Type('S');
			QCOMPARE(dialog.log.size(), 1);
		}
		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QTRY_VERIFY(w.mImpl->isActiveWindow());				// or the window gets no shortcuts

		gApplication->RebuildMenu(more, other_menu);
		w.log.clear();
		w.Type('U');
		QCOMPARE(w.log, QStringList());
		w.Type('T');
		QCOMPARE(w.log.size(), 1);

		QEvent quit(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &quit);
		QCOMPARE(static_cast<TestApp *>(gApplication)->log, QStringList("can quit?"));
		QVERIFY(!quit.isAccepted());
	}

	// The user would go on with another object, and Delete it for example
	void refusedArrowKeepsTheSelection()
	{
		static const GUI_MenuItem_t select_menu[] = {
			{ "Children",	GUI_KEY_DOWN,	gui_ControlFlag,	0,	cmd_Children },
			{ NULL,			0,				0,					0,	0 } };
		gApplication->CreateMenu("Select", select_menu, gApplication->GetMenuBar(), 1);
		CommandWindow w;
		QTRY_COMPARE(QApplication::activeWindow(), w.mImpl);
		RowCells cells;
		GUI_TextTable table(&w, 10, 0);
		table.SetProvider(&cells);
		table.TakeFocus();
		w.Type(Qt::Key_Down, Qt::NoModifier);
		QCOMPARE(cells.row, 4);
		w.Type(Qt::Key_Down);
		QCOMPARE(cells.row, 4);
		QVERIFY(!XWin::IsKeyDown(GUI_VK_DOWN));
		w.Type(Qt::Key_Down, Qt::NoModifier);
		QCOMPARE(cells.row, 3);
		QCOMPARE(w.log, QStringList());
	}

	void doubleClickUsesWallClock_data()
	{
		QTest::addColumn<double>("apart");
		QTest::addColumn<int>("doubles");
		QTest::newRow("0.8 of the system's time") << 0.8 << 1;
		QTest::newRow("1.5 of the system's time") << 1.5 << 0;
	}
	void doubleClickUsesWallClock()
	{
		QFETCH(double, apart);
		QFETCH(int, doubles);
		struct StInterval {
			int old = QApplication::doubleClickInterval();
			StInterval()	{ QApplication::setDoubleClickInterval(1000); }
			~StInterval()	{ QApplication::setDoubleClickInterval(old); }
		} interval;

		TestWindow w;
		WED_Map map(nullptr, &w);
		map.SetBounds(0, 0, 400, 300);
		TestTool tool(&map);
		GUI_Table parent(0);
		TestCells cells;
		GUI_TextTable table(&w, 10, 0);
		table.SetProvider(&cells);
		table.SetParentTable(&parent);

		Point2 where = map.PixelToLL(Point2(200, 150));
		int lock;
		for (int click = 0; click < 2; ++click)
		{
			if (click) QTest::qWait(apart * 1000);
			int b[4] = { 0, 0, 100, 20 };
			tool.CreationDown(where);
			table.CellMouseDown(b, doubles, 1, 50, 10, 0, 0, lock);		// another cell per row: it remembers the last click
		}
		QCOMPARE(tool.paths, doubles);
		QCOMPARE(cells.doubles, doubles);
	}

	void zoomPanesIgnoreHorizontalWheel()
	{
		TestWindow w;
		WED_Map map(nullptr, &w);
		WED_TCE tce(nullptr);
		map.SetBounds(0, 0, 400, 300);
		tce.SetBounds(0, 0, 400, 300);
		auto test = [](GUI_Pane& pane, WED_MapZoomerNew& zoomer)
		{
			double before = zoomer.GetPPM();
			pane.ScrollWheel(100, 100, 1, 1);
			pane.ScrollWheel(100, 100, -3, 1);
			bool same = zoomer.GetPPM() == before;
			pane.ScrollWheel(100, 100, 1, 0);
			return same && zoomer.GetPPM() > before;
		};
		QVERIFY(test(map, map));
		QVERIFY(test(tce, tce));
	}

	void dragsReachPanes()
	{
		TestWindow w;
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle()));
		QVERIFY(QTest::qWaitFor([&] { return w.mImpl->ready; }));
		DropPane left(&w, 0, 0, 200, 300), right(&w, 200, 0, 400, 300);
		left.answer = gui_Drag_None;
		QMimeData data;
		data.setData("application/x-wed-wed_selection", "12345678");
		QWindow * win = w.mImpl->windowHandle();
		auto native = [&](QPoint p) { return QHighDpi::toNativeLocalPosition(w.mImpl->content->mapTo(w.mImpl, p), win); };	// below the menu bar, if any
		auto send = [&](const QMimeData * d, QPoint p, Qt::DropActions ops)
		{
			return QWindowSystemInterface::handleDrag(win, d, native(p), ops, Qt::LeftButton, Qt::NoModifier).isAccepted();
		};
		QVERIFY(!send(&data, QPoint(100, 50), Qt::MoveAction));
		QVERIFY(send(&data, QPoint(300, 50), Qt::MoveAction));
		QTRY_VERIFY(right.scrolls >= 3);					// the mouse is still
		QCOMPARE(right.scroll_at, QPoint(300, 250));
		QVERIFY(QWindowSystemInterface::handleDrop(win, &data, native(QPoint(310, 60)), Qt::MoveAction, Qt::NoButton,
												   Qt::NoModifier).isAccepted());
		QCOMPARE(left.log.join(" | "), QString("enter 100,250 foreign 1 | over 100,250 foreign 1 | leave"));
		QCOMPARE(right.log.join(" | "), QString("enter 300,250 foreign 1 | drop 310,240 foreign 1 | leave"));
		int n = right.scrolls;
		QTest::qWait(200);
		QCOMPARE(right.scrolls, n);

		right.log.clear();
		QMimeData text;
		text.setText("x");
		QVERIFY(!send(&text, QPoint(300, 50), Qt::CopyAction));		// only move is on offer from the pane
		send(nullptr, QPoint(), Qt::IgnoreAction);
		QCOMPARE(right.log.join(" | "), QString("enter 300,250 foreign 2 | over 300,250 foreign 2 | leave"));
	}

	void ownDragReachesPanes()
	{
		if (QGuiApplication::platformName() != "xcb") QSKIP("NOT TESTED: needs a real mouse here, see drag_real_input.py");
		TestWindow w;
		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QVERIFY(QTest::qWaitFor([&] { return w.mImpl->ready; }));
		DropPane from(&w, 0, 0, 200, 300), to(&w, 200, 0, 400, 300);
		to.drop_answer = gui_Drag_Copy;						// as the hierarchy, which has moved the objects by then
		QWindow * win = w.mImpl->windowHandle();
		int result = -1;
		from.on_down = [&]
		{
			QTimer::singleShot(100, [&]
			{
				QTest::mouseMove(win, QPoint(250, 50));
				QTest::mouseMove(win, QPoint(300, 50));
				QTest::qWait(50);
				QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, QPoint(300, 50));
			});
			int where[4] = { 0, 0, 10, 10 };
			result = WED_DoDragSelection(&from, 100, 250, 0, where);
		};
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, QPoint(100, 50));
		QCOMPARE(result, (int) gui_Drag_Move);
		QVERIFY2(to.log.contains("drop 300,250 selection 1"), qPrintable(to.log.join(" | ")));
	}

	void helpTipBoundsAreFlipped()
	{
		TestWindow w;
		DropPane pane(&w, 10, 20, 110, 60);
		int b[4];
		string tip;
		XWin * x = &w;
		QVERIFY(!x->CalcHelpTip(50, 50, b, tip));			// y down
		QVERIFY(x->CalcHelpTip(50, 260, b, tip));
		QCOMPARE(tip, string("a tip"));
		QCOMPARE(vector<int>(b, b + 4), (vector<int>{ 10, 240, 110, 280 }));
	}
};

int main(int argc, char ** argv)
{
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	XQt_Init(argc, argv);
	int failed;
	{
		new TestApp(argc, argv);
		WEDTests tests;
		failed = QTest::qExec(&tests, argc, argv);
	}
	XQt_Shutdown();
	return failed ? 1 : 0;
}

#include "WEDQtTest.moc"

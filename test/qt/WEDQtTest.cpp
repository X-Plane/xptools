// Tests on Qt that need all of WED, as src/GUI can't be built without it. WEDTests has windows of its own; RunningWEDTests
// runs inside WED itself, started by its own main. The program does the first, then starts itself with --wed for the second.

#include "XQtApp.qt.h"
#include <QHeaderView>
#include <QRegularExpression>
#include <QtTest>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QScrollBar>
#include <QStyleFactory>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include "XWin.qt.h"
#include "GUI_Application.h"
#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Menus.h"
#include "GUI_Messages.h"
#include "GUI_PixelScale.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_Table.h"
#include "GUI_TableModel.qt.h"
#include "GUI_TableView.qt.h"
#include "GUI_TextTable.h"
#include "GUI_Timer.h"
#include "GUI_Window.h"
#include "PlatformUtils.h"
#include "WED_Line_Selector.h"
#include "WED_MapToolNew.h"
#include "WED_PackageListAdapter.h"
#include "WED_Sign_Editor.h"
#include "WED_ToolInfoAdapter.h"
#include "WED_Map.h"
#include "WED_MapPreviewPane.h"
#include "WED_MapPreviewWindow.h"
#include "WED_TCE.h"
#include "WED_ToolUtils.h"
#include <QAbstractEventDispatcher>
#include <QMimeData>
#include <QProcess>
#include <csignal>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qwindowsysteminterface.h>

extern FILE * gLogFile;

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

	void	AboutBox(void) override						{ log << "about"; }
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

// On Wayland a popup needs the serial number of a real click or key. After a synthetic one Qt opens it all the same, but closes
// it right away. This keeps it open until Stop().
class KeepPopup : public QObject {
public:
	KeepPopup()			{ if (QGuiApplication::platformName().startsWith("wayland")) qApp->installEventFilter(this); }
	void	Stop(void)	{ qApp->removeEventFilter(this); }
	bool	eventFilter(QObject * o, QEvent * e) override
	{
		QWindow * w = e->type() == QEvent::Close ? qobject_cast<QWindow *>(o) : nullptr;
		return w && w->type() == Qt::Popup;
	}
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

class SquareCells : public GUI_TableGeometry {
public:
	int		GetColCount(void) override			{ return 4; }
	int		GetRowCount(void) override			{ return 3; }
	int		GetCellLeft(int n) override			{ return n * 100; }
	int		GetCellRight(int n) override		{ return n * 100 + 100; }
	int		GetCellWidth(int) override			{ return 100; }
	int		GetCellBottom(int n) override		{ return n * 100; }
	int		GetCellTop(int n) override			{ return n * 100 + 100; }
	int		GetCellHeight(int) override			{ return 100; }
	int		ColForX(int x) override				{ return x / 100; }
	int		RowForY(int y) override				{ return y / 100; }
	bool	CanSetCellWidth(void) const override	{ return false; }
	bool	CanSetCellHeight(void) const override	{ return false; }
	void	SetCellWidth(int, int) override		{ }
	void	SetCellHeight(int, int) override	{ }
};

// Ten rows, of which one is selected
class RowCells : public TestCells {
public:
	int		row = 5;
	int		SelectGetExtent(int& x1, int& y1, int& x2, int& y2) override { x1 = x2 = 0; y1 = y2 = row; return 1; }
	int		SelectGetLimits(int& x1, int& y1, int& x2, int& y2) override { x1 = x2 = y1 = 0; y2 = 9; return 1; }
	void	SelectRange(int, int y1, int, int, int) override { row = y1; }
};

// A list with one or two columns that notes the calls that change something. The selection works as in WED_PropertyTable.
class ListCells : public TestCells, public SquareCells, public GUI_Broadcaster {
public:
	explicit ListCells(int rows = 100, int cols = 1) : rows(rows), cols(cols) { }

	int						rows, cols;
	QStringList				log;
	std::set<int>			selected, before;
	std::set<int>			asked;				// rows
	int						contents = 0;
	int						bad = 0;			// calls for a cell that isn't there
	int						double_result = 0;
	int						disclose_result = 0;
	std::function<void(int x, int y, GUI_CellContent& c)>	on_content;
	std::function<void(const QString&)>						on_call;

	QStringList	Log(void)		{ QStringList l; l.swap(log); return l; }
	void		Resize(int n)	{ rows = n; BroadcastMessage(GUI_TABLE_CONTENT_RESIZED, 0); }

	int		GetColCount(void) override			{ return cols; }
	int		GetRowCount(void) override			{ return rows; }
	void	GetCellContent(int x, int y, GUI_CellContent& c) override
	{
		Check(x, y);
		asked.insert(y);
		++contents;
		TestCells::GetCellContent(x, y, c);
		c.content_type = gui_Cell_EditText;
		c.text_val = "row " + std::to_string(y);
		c.can_select = x == 0;
		c.is_selected = selected.count(y);
		c.is_disclosed = c.string_is_resource = 0;
		if (on_content) on_content(x, y, c);
	}
	int		DoubleClickCell(int x, int y) override		{ Check(x, y); int r = double_result; Call(QString("DoubleClickCell(%1,%2)").arg(x).arg(y)); return r; }
	void	ToggleDisclose(int x, int y) override		{ Check(x, y); Call(QString("ToggleDisclose(%1,%2)").arg(x).arg(y)); }
	int		SelectDisclose(int open, int all) override	{ int r = disclose_result; Call(QString("SelectDisclose(%1,%2)").arg(open).arg(all != 0)); return r; }
	void	SelectionStart(int clear) override
	{
		if (clear) selected.clear();
		before = selected;
		Call(QString("SelectionStart(%1)").arg(clear));
	}
	void	SelectRange(int x1, int y1, int x2, int y2, int toggle) override
	{
		Check(x1, y1);
		Check(x2, y2);
		selected = before;
		for (int y = y1; y <= y2; ++y)
			if (!toggle || !selected.erase(y)) selected.insert(y);
		Call(QString("SelectRange(%1,%2,%3,%4,%5)").arg(x1).arg(y1).arg(x2).arg(y2).arg(toggle));
	}
	void	SelectionEnd(void) override					{ Call("SelectionEnd"); }
	int		SelectGetExtent(int& x1, int& y1, int& x2, int& y2) override
	{
		if (selected.empty()) return 0;
		x1 = x2 = 0;
		y1 = *selected.begin();
		y2 = *selected.rbegin();
		return 1;
	}
	int		SelectGetLimits(int& x1, int& y1, int& x2, int& y2) override
	{
		x1 = y1 = 0;
		x2 = cols - 1;
		y2 = rows - 1;
		return rows > 0;
	}

private:
	void	Check(int x, int y)			{ if (x < 0 || x >= cols || y < 0 || y >= rows) ++bad; }
	void	Call(const QString& what)	{ log << what; if (auto f = on_call) f(what); }		// last: it can delete us
};

struct ListView : public GUI_TableView {
	GUI_TableModel *	cells;

	explicit ListView(ListCells * c) : GUI_TableView(nullptr), cells(new GUI_TableModel(c, c, c, this))
	{
		setModel(cells);
		setColumnWidth(0, 250);
		resize(400, 300);
		show();
	}
	QRect	Cell(int y, int x = 0)
	{
		const QModelIndex i = cells->index(cells->Flip(y), x);
		scrollTo(i);
		return visualRect(i);
	}
	QPoint	Triangle(int y, int indent)
	{
		const int step = style()->pixelMetric(QStyle::PM_TreeViewIndentation, nullptr, this);
		const QRect r = Cell(y);
		return QPoint(r.left() + indent * step + step / 2, r.center().y());
	}
	void	Click(const QPoint& p, Qt::KeyboardModifiers m = Qt::NoModifier, Qt::MouseButton b = Qt::LeftButton)
	{
		QTest::mouseClick(viewport(), b, m, p);
	}
	void	DoubleClick(const QPoint& first, const QPoint& second)		// as Qt sends it
	{
		Click(first);
		QTest::mouseDClick(viewport(), Qt::LeftButton, Qt::NoModifier, second);		// instead of the second press
		QTest::mouseRelease(viewport(), Qt::LeftButton, Qt::NoModifier, second);
	}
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

	void sizeToStoreWithPanel()
	{
		struct Win : public GUI_Window {				// like a document window with a stored size
			Win() : GUI_Window("Panel", xwin_style_resizable | xwin_style_visible | xwin_style_fullscreen, kBounds, gApplication)
			{
				menu.title = "File";
				SetMenuBarModel({ &menu }, true);	// GUI_Window does it itself once the application has menus
				AddPanel("lib", "Library", xwin_panel_left, 200, new QWidget);
				const int y = APL ? 700 : 150;		// the bottom edge on the Mac
				SetBoundsSafe(100, y, 900, y + 500);
			}
			XMenuModel		menu;
			QDockWidget *	Dock(void)	{ return mImpl->findChild<QDockWidget *>("lib"); }
			QString	Stored(void)
			{
				int xy[2], zw[2];
				bool same = GetBoundsToStore(xy, zw);
				return QString("%1x%2 %3").arg(zw[0]).arg(zw[1]).arg(same ? "as stored" : "new");
			}
			bool	PanesFit(bool docked)
			{
				int b[4];
				GUI_Pane::GetBounds(b);
				int strips = 0;
				for (QToolBar * strip : mImpl->findChildren<QToolBar *>())
					if (!strip->isHidden()) strips += strip->width();
				return QSize(b[2], b[3]) == mImpl->content->size() && b[3] == 500 && strips > 0 &&
					   (docked ? b[2] < 600 : b[2] == 800 - strips);
			}
		} w;
		QCOMPARE(w.Stored(), QString("800x500 as stored"));
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle(), 20000));
		{
			// On X11 the window can still become maximised for a moment. That is over once the system has shown a later window.
			TestWindow later;
			QVERIFY(QTest::qWaitForWindowExposed(later.mImpl->windowHandle(), 20000));
		}
		QTRY_COMPARE(w.Stored(), QString("800x500 as stored"));
		QTRY_VERIFY(w.PanesFit(true));

		// Not a menu bar that is new: it would make the window larger, and on Wayland that can get lost when the focus changes at
		// the same time, also without panels. See "Wayland: a new size can get lost" in docs/bug-punch-list.md.
		struct { std::function<void()> change; bool docked; } steps[] = {
			{ [&] { w.Dock()->close(); }, false }, { [&] { w.ShowAllPanels(); }, true }, { [&] { w.Dock()->setFloating(true); }, false },
			{ [&] { w.SetMenuBarModel({ &w.menu }, true); }, false }, { [&] { w.Dock()->setFloating(false); }, true } };
		for (int round = 0; round < 2; ++round)			// while it is opening, and later
		{
			for (auto& step : steps)
			{
				step.change();
				QTest::qWait(50);
				QCOMPARE(w.Stored(), QString("800x500 as stored"));		// at any time
				QTRY_VERIFY(w.PanesFit(step.docked));					// the panes hear it later
				QCOMPARE(w.Stored(), QString("800x500 as stored"));
			}
			QTest::qWait(1100);
		}
		// As if the user did it. Once more only for that known bug: on Wayland, the new size was there and the old one came back.
		for (int tries = 0; tries < 5; ++tries)
		{
			w.Resize(850, 520);
			QCOMPARE(w.Stored(), QString("850x520 new"));
			QTest::qWait(200);
			if (w.HasKnownPosition() || w.Stored() != "800x500 as stored") break;
		}
		QCOMPARE(w.Stored(), QString("850x520 new"));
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

	void endOpenEditsWhileTablesGo()
	{
		struct Cells : public TestCells {
			void	GetCellContent(int x, int y, GUI_CellContent& c) override
			{
				TestCells::GetCellContent(x, y, c);
				c.content_type = gui_Cell_EditText;
				c.is_selected = c.is_disclosed = c.string_is_resource = 0;
				c.can_edit = 1;
				c.text_val = "old";
			}
			void	AcceptEdit(int, int, const GUI_CellContent& c, int) override
			{
				log << QString::fromStdString(c.text_val);
				if (on_edit) on_edit();
			}
			QStringList				log;
			std::function<void()>	on_edit;
		} cells;
		TestWindow w;
		SquareCells squares;
		// The table with the edit has the lowest address, so it comes first and the others are gone by their turn
		vector<std::unique_ptr<GUI_TextTable> > others;
		for (int n = 0; n < 20; ++n) others.emplace_back(new GUI_TextTable(&w, 0, 0));
		std::sort(others.begin(), others.end(), [](auto& a, auto& b) { return std::less<GUI_TextTable *>()(b.get(), a.get()); });
		std::unique_ptr<GUI_TextTable> first = std::move(others.back());
		others.pop_back();
		GUI_TextTable& text = *first;
		GUI_Table * table = new GUI_Table(0);				// the window deletes it
		table->SetGeometry(&squares);
		table->SetContent(&text);
		text.SetProvider(&cells);
		text.SetGeometry(&squares);
		text.SetParentTable(table);
		table->SetBounds(0, 0, 400, 300);
		table->SetParent(&w);
		table->Show();
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle()));
		QTRY_VERIFY(w.mImpl->ready);
		QTest::mouseClick(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(50, 50));
		w.KeyPressed('n', GUI_VK_N, gui_DownFlag, 0);
		QCOMPARE(cells.log, QStringList());
		vector<vector<char> > junk;
		cells.on_edit = [&]
		{
			others.clear();
			for (int n = 0; n < 100; ++n) junk.emplace_back(sizeof(GUI_TextTable), 1);		// where they were, so that using one crashes
			GUI_TextTable::EndOpenEdits();					// as when an alert in here moves the focus
			for (int n = 0; n < 5; ++n) others.emplace_back(new GUI_TextTable(&w, 0, 0));
		};
		GUI_TextTable::EndOpenEdits();
		QCOMPARE(cells.log, QStringList("n"));
		GUI_TextTable::EndOpenEdits();
		QCOMPARE(cells.log, QStringList("n"));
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

		QTRY_VERIFY(w.mImpl->ready);						// or the menus don't ask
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
			KeepPopup keep;
			connect(&t, &QTimer::timeout, &t, [&]
			{
				QMenu * popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
				if (!popup) return;
				t.stop();
				keep.Stop();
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
			QTRY_VERIFY(dialog.mImpl->ready && dialog.mImpl->sent_active);	// or it gets no shortcuts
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
		QTRY_VERIFY(w.mImpl->ready && w.mImpl->sent_active);		// or it gets no keys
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

	// Qt decides, by the times of the events and the settings of the system. Tables also want both clicks in the same cell.
	void doubleClickInTable()
	{
		TestWindow w;
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle()));
		QTRY_VERIFY(w.mImpl->ready);
		SquareCells geometry;
		TestCells cells;
		GUI_TextTable text(&w, 10, 0);
		text.SetProvider(&cells);
		struct Table : GUI_Table {								// its pictures can't be loaded here
			Table() : GUI_Table(0) { }
			void Draw(GUI_GraphState *) override { }
		} table;
		table.SetGeometry(&geometry);
		table.SetContent(&text);
		text.SetParentTable(&table);
		table.SetParent(&w);
		table.SetBounds(0, 0, 400, 300);
		table.Show();

		QWindow * win = w.mImpl->windowHandle();
		auto click = [&](QPoint p, int delay) { QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p, delay); };
		auto doubles = [&] { int n = cells.doubles; cells.doubles = 0; return n; };
		const QPoint in(150, 150), slow_in(250, 150);			// the middle of a cell of 100 x 100

		click(in, 10); click(in, 10);
		QCOMPARE(doubles(), 1);
		click(slow_in, -1); click(slow_in, -1);					// quick here, but not by the times of the events
		QCOMPARE(doubles(), 0);
		click(in, 10); click(in, 10); click(in, 10);			// press, double, press
		QCOMPARE(doubles(), 1);
		click(slow_in, -1);
		const QPoint left(198, 150), right(201, 150);			// two cells, for Qt a double-click
		click(left, 10); click(right, 10);
		QCOMPARE(doubles(), 0);
		click(slow_in, -1);
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, in, 10);		// a drag that comes back
		QTest::mouseMove(win, in + QPoint(30, 0));
		QTest::mouseMove(win, in);
		QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, in, 10);
		click(in, 10);
		QCOMPARE(doubles(), 0);

		// The clicks of the MCP server don't pass through Qt
		auto synth = [&](int x, int y) { w.SynthMouse(GUI_Window::synth_down, x, y, 0); w.SynthMouse(GUI_Window::synth_up, x, y, 0); };
		synth(150, 150); synth(151, 151);
		QCOMPARE(doubles(), 1);
		synth(250, 150); QTest::qWait(QApplication::doubleClickInterval() + 50); synth(250, 150);
		QCOMPARE(doubles(), 0);
		synth(150, 150); synth(150, 160);
		QCOMPARE(doubles(), 0);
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

	void modelFlipsRows()
	{
		ListCells cells;
		GUI_TableModel model(&cells, &cells, &cells, nullptr);
		QCOMPARE(model.index(0, 0).data().toString(), QString("row 99"));
		QCOMPARE(model.index(99, 0).data().toString(), QString("row 0"));
		QCOMPARE(model.Flip(0), 99);
		QVERIFY(!model.index(100, 0).isValid());
		QCOMPARE(cells.bad, 0);
	}

	void modelFollowsProvider()
	{
		ListCells cells;
		GUI_TableModel model(&cells, &cells, &cells, nullptr);
		int resets = 0, changes = 0;
		connect(&model, &QAbstractItemModel::modelReset, &model, [&] { ++resets; });
		connect(&model, &QAbstractItemModel::dataChanged, &model, [&](const QModelIndex& from, const QModelIndex& to)
		{
			QCOMPARE(from, model.index(0, 0));
			QCOMPARE(to, model.index(model.rowCount() - 1, 0));
			++changes;
		});
		cells.Resize(50);
		QCOMPARE(model.rowCount(), 50);
		QCOMPARE(resets, 1);
		cells.BroadcastMessage(GUI_TABLE_CONTENT_CHANGED, 0);
		QCOMPARE(changes, 1);
		const QModelIndex old = model.index(49, 0);
		cells.Resize(0);
		cells.BroadcastMessage(GUI_TABLE_CONTENT_CHANGED, 0);
		QCOMPARE(changes, 1);
		QVERIFY(!model.data(old).isValid());
		cells.Resize(50);

		model.Detach();
		QCOMPARE(model.rowCount(), 0);
		QCOMPARE(model.columnCount(), 0);
		QVERIFY(!model.Provider());
		resets = cells.contents = 0;
		cells.BroadcastMessage(GUI_TABLE_CONTENT_CHANGED, 0);
		cells.BroadcastMessage(GUI_TABLE_CONTENT_RESIZED, 0);
		QCOMPARE(resets + changes, 1);
		QVERIFY(!model.data(old).isValid());
		QCOMPARE(cells.contents, 0);
		QCOMPARE(cells.bad, 0);
	}

	void modelOutlivesProvider()			// and the other way round
	{
		std::unique_ptr<ListCells> cells(new ListCells);
		std::unique_ptr<GUI_TableModel> model(new GUI_TableModel(cells.get(), cells.get(), cells.get(), nullptr));
		model->Detach();
		cells.reset();
		QCOMPARE(model->rowCount(), 0);
		model->Detach();
		model.reset();

		cells.reset(new ListCells);
		model.reset(new GUI_TableModel(cells.get(), cells.get(), cells.get(), nullptr));
		model.reset();
		cells->BroadcastMessage(GUI_TABLE_CONTENT_RESIZED, 0);
	}

	void viewSelects()
	{
		ListCells cells;
		ListView view(&cells);
		view.Click(view.Cell(40).center());
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,40,0,40,0)", "SelectionEnd" }));
		view.Click(view.Cell(42).center(), Qt::ControlModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(0)", "SelectRange(0,42,0,42,1)", "SelectionEnd" }));
		QCOMPARE(cells.selected, (std::set<int>{ 40, 42 }));
		QTest::keyClick(&view, Qt::Key_Down);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,39,0,39,0)", "SelectionEnd" }));
		QTest::keyClick(&view, Qt::Key_Up, Qt::ShiftModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,39,0,40,0)", "SelectionEnd" }));
		view.Click(view.Cell(45).center(), Qt::ShiftModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,39,0,45,0)", "SelectionEnd" }));
		view.Click(view.Cell(30).center(), Qt::ShiftModifier);			// from the far end
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,30,0,45,0)", "SelectionEnd" }));

		// The ends of the list
		cells.selected = { 0 };
		QTest::keyClick(&view, Qt::Key_Down);
		QCOMPARE(cells.Log()[1], QString("SelectRange(0,0,0,0,0)"));
		QVERIFY(view.viewport()->rect().contains(view.visualRect(view.cells->index(99, 0))));
		cells.selected.clear();
		QTest::keyClick(&view, Qt::Key_Up);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(0)", "SelectRange(0,99,0,99,0)", "SelectionEnd" }));
		QVERIFY(view.viewport()->rect().contains(view.visualRect(view.cells->index(0, 0))));
		cells.selected.clear();
		QTest::keyClick(&view, Qt::Key_Down);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(0)", "SelectRange(0,0,0,0,0)", "SelectionEnd" }));

		// These scroll only
		QScrollBar * bar = view.verticalScrollBar();
		QTest::keyClick(&view, Qt::Key_Home);
		QCOMPARE(bar->value(), 0);
		QTest::keyClick(&view, Qt::Key_PageDown);
		QCOMPARE(bar->value(), bar->pageStep());
		QTest::keyClick(&view, Qt::Key_PageUp);
		QCOMPARE(bar->value(), 0);
		QTest::keyClick(&view, Qt::Key_End);
		QCOMPARE(bar->value(), bar->maximum());

		QTest::keyClick(&view, Qt::Key_Home);
		cells.selected = { 0 };
		cells.Resize(200);								// Qt does its layout later
		QTest::keyClick(&view, Qt::Key_Down);
		QVERIFY(view.viewport()->rect().contains(view.visualRect(view.cells->index(199, 0))));
		cells.Log();

		cells.Resize(0);
		QTest::keyClick(&view, Qt::Key_Down);
		view.Click(QPoint(20, 20));
		QCOMPARE(cells.Log(), QStringList());
		QCOMPARE(cells.bad, 0);
	}

	void viewIgnoresOtherClicks()
	{
		ListCells cells(5, 2);				// the second column can't be selected
		ListView view(&cells);
		view.Click(view.Cell(2).center(), Qt::NoModifier, Qt::RightButton);
		view.Click(view.Cell(2, 1).center());
		view.Click(QPoint(view.Cell(0).center().x(), view.Cell(0).bottom() + 20));
		view.Click(QPoint(view.Cell(2, 1).right() + 10, view.Cell(2).center().y()));
		QCOMPARE(cells.Log(), QStringList());
		cells.selected = { 1, 2, 3 };
		view.Click(view.Cell(2).center());
		QCOMPARE(cells.Log(), QStringList());
		view.Click(view.Cell(2).center(), Qt::ControlModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(0)", "SelectRange(0,2,0,2,1)", "SelectionEnd" }));
		QCOMPARE(cells.selected, (std::set<int>{ 1, 3 }));
		QCOMPARE(cells.bad, 0);
	}

	void viewSelectsWhileDragging()
	{
		ListCells cells;
		ListView view(&cells);
		QWidget * vp = view.viewport();
		const QPoint at = view.Cell(40).center();
		const int height = view.rowHeight(0);
		auto move = [&](const QPoint& p)
		{
			QMouseEvent e(QEvent::MouseMove, p, vp->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(vp, &e);
		};
		QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, at);
		cells.Log();
		move(at + QPoint(5, 0));
		QCOMPARE(cells.Log(), QStringList());
		move(at - QPoint(0, 2 * height));
		QCOMPARE(cells.Log(), QStringList("SelectRange(0,40,0,42,0)"));
		QTest::keyClick(&view, Qt::Key_Down);				// not in the middle of a selection
		QCOMPARE(cells.Log(), QStringList());
		cells.BroadcastMessage(GUI_TABLE_CONTENT_RESIZED, 0);		// WED sends it for every change of the selection
		move(QPoint(at.x(), -50 * height));					// above the list
		QCOMPARE(cells.Log(), QStringList("SelectRange(0,40,0,99,0)"));
		QCOMPARE(view.verticalScrollBar()->value(), 0);
		QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, QPoint(at.x(), 500 * height));		// below it
		QCOMPARE(cells.Log(), QStringList({ "SelectRange(0,0,0,40,0)", "SelectionEnd" }));

		// The release went elsewhere
		cells.selected.clear();
		QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view.Cell(40).center());
		cells.Log();
		QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view.Cell(41).center());
		QCOMPARE(cells.Log(), QStringList({ "SelectionEnd", "SelectionStart(1)", "SelectRange(0,41,0,41,0)" }));
		QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, view.Cell(41).center());
		cells.selected.clear();
		QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, view.Cell(40).center());
		cells.Log();
		view.hide();
		QCOMPARE(cells.Log(), QStringList("SelectionEnd"));
		QCOMPARE(cells.bad, 0);
	}

	void viewDiscloses()
	{
		ListCells cells;
		cells.on_content = [](int, int y, GUI_CellContent& c) { c.indent_level = 2; c.can_disclose = y % 2 == 0; c.is_disclosed = y == 42; };
		ListView view(&cells);
		view.Click(view.Triangle(40, 2));
		QCOMPARE(cells.Log(), QStringList("ToggleDisclose(0,40)"));
		QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Triangle(40, 2));
		QCOMPARE(cells.Log(), QStringList());					// on release
		QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Cell(40).center());
		QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Triangle(40, 2));
		QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Triangle(42, 2));
		QCOMPARE(cells.Log(), QStringList());
		view.Click(view.Triangle(40, 2), Qt::ControlModifier);
		view.Click(view.Triangle(42, 2), Qt::AltModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectDisclose(1,0)", "SelectDisclose(0,0)" }));
		view.Click(view.Triangle(41, 2));						// has none
		view.Click(view.Triangle(40, 1));						// left of it
		QCOMPARE(cells.Log().filter("SelectRange"), QStringList({ "SelectRange(0,41,0,41,0)", "SelectRange(0,40,0,40,0)" }));

		QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Triangle(98, 2));
		cells.Resize(50);										// that row is gone
		QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.Triangle(48, 2));
		QCOMPARE(cells.Log(), QStringList());

		cells.disclose_result = 1;
		QTest::keyClick(&view, Qt::Key_Right);
		QTest::keyClick(&view, Qt::Key_Left, Qt::AltModifier);
		QCOMPARE(cells.Log(), QStringList({ "SelectDisclose(1,0)", "SelectDisclose(0,1)" }));
		cells.disclose_result = 0;
		cells.selected = { 40 };
		QTest::keyClick(&view, Qt::Key_Right);
		QCOMPARE(cells.Log(), QStringList({ "SelectDisclose(1,0)", "SelectionStart(1)", "SelectRange(0,40,0,40,0)", "SelectionEnd" }));
		QCOMPARE(cells.bad, 0);
	}

	void viewTakesDoubleClicks()
	{
		ListCells cells;
		cells.on_content = [](int, int, GUI_CellContent& c) { c.can_disclose = 1; };
		ListView view(&cells);
		// The provider doesn't want it: a click like any other
		view.DoubleClick(view.Triangle(40, 0), view.Triangle(40, 0));
		QCOMPARE(cells.Log(), QStringList({ "ToggleDisclose(0,40)", "DoubleClickCell(0,40)", "ToggleDisclose(0,40)" }));
		cells.double_result = 1;
		view.DoubleClick(view.Cell(40).center(), view.Cell(40).center());
		QCOMPARE(cells.Log(), QStringList({ "SelectionStart(1)", "SelectRange(0,40,0,40,0)", "SelectionEnd", "DoubleClickCell(0,40)" }));
		view.DoubleClick(view.Cell(41).center(), view.Cell(42).center());		// for Qt they can be near enough
		QCOMPARE(cells.Log().filter("SelectRange"), QStringList({ "SelectRange(0,41,0,41,0)", "SelectRange(0,42,0,42,0)" }));
		QCOMPARE(cells.bad, 0);
	}

	void viewSurvivesItsProvider_data()
	{
		QTest::addColumn<QString>("call");
		for (const char * c : { "DoubleClickCell", "SelectionStart", "SelectRange", "SelectionEnd", "ToggleDisclose", "SelectDisclose" })
			QTest::newRow(c) << c;
	}
	void viewSurvivesItsProvider()				// which can change, or go, in every call
	{
		QFETCH(QString, call);
		enum { shrink, empty, detach, detach_and_delete, delete_model, how_many };
		for (int how = 0; how < how_many; ++how)
		{
			std::unique_ptr<ListCells> cells(new ListCells);
			cells->on_content = [](int, int, GUI_CellContent& c) { c.can_disclose = 1; };
			ListView view(cells.get());
			const QPoint text = view.Cell(90).center(), triangle = view.Triangle(90, 0);
			int bad = 0;
			bool gone = false;
			cells->on_call = [&](const QString& what)
			{
				if (!what.startsWith(call) || gone) return;
				gone = true;
				switch(how) {
				case shrink:			cells->Resize(5);	break;
				case empty:				cells->Resize(0);	break;
				case detach:			view.cells->Detach();	break;
				case detach_and_delete:	view.cells->Detach();	bad = cells->bad;	cells.reset();	break;
				case delete_model:		delete view.cells;	break;
				}
			};
			view.DoubleClick(text, text);
			view.Click(triangle);
			QTest::keyClick(&view, Qt::Key_Right);
			QTest::keyClick(&view, Qt::Key_Down);
			view.grab();
			QCoreApplication::processEvents();
			QVERIFY(gone);
			if (cells) bad = cells->bad;
			QCOMPARE(bad, 0);
			if (how == detach || how == delete_model) QVERIFY(cells->log.last().startsWith(call));		// and none after it
		}
	}

	void viewClosesItsWindow()					// which deletes the view, once nothing of it runs any more
	{
		for (const char * call : { "DoubleClickCell", "SelectionStart", "SelectRange", "SelectionEnd", "ToggleDisclose", "SelectDisclose" })
		{
			TestWindow * w = new TestWindow;
			std::unique_ptr<ListCells> cells(new ListCells);
			cells->on_content = [](int, int, GUI_CellContent& c) { c.can_disclose = 1; };
			QPointer<ListView> view(new ListView(cells.get()));
			QWidget * box = new QWidget;
			(new QVBoxLayout(box))->addWidget(view);
			w->AddPanel("list", "List", xwin_panel_left, 250, box);
			std::unique_ptr<GUI_QtFocus> focus(new GUI_QtFocus(w, box));
			QPointer<XWinQtImpl> im(w->mImpl);
			QTRY_VERIFY(im->ready);
			cells->on_call = [&](const QString& what)
			{
				if (!what.startsWith(call)) return;
				view->cells->Detach();
				focus.reset();
				cells.reset();
				delete w;
				w = nullptr;
				QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);		// as a nested loop would
				QVERIFY(view);
			};
			// The triangle first, as a click on the text can already be the end
			const QPoint text = view->Cell(90).center(), triangle = view->Triangle(90, 0);
			if (!strcmp(call, "ToggleDisclose"))		view->Click(triangle);
			else if (!strcmp(call, "SelectDisclose"))	QTest::keyClick(view, Qt::Key_Right);
			else if (!strcmp(call, "DoubleClickCell"))	view->DoubleClick(text, text);
			else										view->Click(text);
			QVERIFY2(!w && !cells, call);
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QVERIFY2(!view && !im, call);
		}
	}

	void viewKeepsScroll_data()					// the style decides which
	{
		QTest::addColumn<int>("mode");
		QTest::newRow("by row") << int(QAbstractItemView::ScrollPerItem);
		QTest::newRow("by pixel") << int(QAbstractItemView::ScrollPerPixel);
	}
	void viewKeepsScroll()
	{
		QFETCH(int, mode);
		ListCells cells;
		ListView view(&cells);
		view.setVerticalScrollMode(QAbstractItemView::ScrollMode(mode));
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		QScrollBar * bar = view.verticalScrollBar();
		const int middle = bar->maximum() / 2, unit = mode == QAbstractItemView::ScrollPerPixel ? view.rowHeight(0) : 1;
		QVERIFY(middle > 10);
		bar->setValue(middle);
		for (int rows : { 100, 150, 90 })
		{
			cells.Resize(rows);
			QCOMPARE(bar->value(), middle);
			QTRY_VERIFY(bar->maximum() == rows * unit - bar->pageStep());		// the layout is done later
			QCOMPARE(bar->value(), middle);
		}
		cells.Resize(10);
		cells.Resize(100);							// before Qt looks again
		QCoreApplication::processEvents();
		QCOMPARE(bar->value(), middle);
	}

	void viewAsksOnlyWhatItShows()
	{
		ListCells cells(100000);
		ListView view(&cells);
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		for (bool reset : { false, true })
		{
			cells.asked.clear();
			cells.contents = 0;
			if (reset) cells.Resize(100000);
			view.viewport()->repaint();
			QVERIFY(!cells.asked.empty());
			QVERIFY2(cells.asked.size() < 200, qPrintable(QString::number(cells.asked.size())));
			QVERIFY2(cells.contents <= 2 * cells.asked.size(), qPrintable(QString::number(cells.contents)));		// not once for each role
		}
		QCOMPARE(cells.bad, 0);
	}

	void viewPassesKeys()
	{
		TestWindow w;
		ListCells cells;
		QWidget * box = new QWidget;
		QVBoxLayout * column = new QVBoxLayout(box);
		ListView * view = new ListView(&cells);
		QLineEdit * field = new QLineEdit;
		column->addWidget(view);
		column->addWidget(field);
		w.AddPanel("list", "List", xwin_panel_left, 200, box);
		GUI_QtFocus focus(&w, box);
		QTRY_VERIFY(w.mImpl->ready && w.mImpl->isActiveWindow());
		view->setFocus();
		QTRY_VERIFY(view->hasFocus());
		cells.Log();
		auto key = [&](Qt::Key k) { w.keys.clear(); QTest::keyClick(w.mImpl->windowHandle(), k); return w.keys; };
		QCOMPARE(key(Qt::Key_R), (vector<vector<int> >{ { 'r', GUI_VK_R, gui_DownFlag } }));		// the rows begin with it
		QCOMPARE(key(Qt::Key_Escape).size(), size_t(1));
		QCOMPARE(key(Qt::Key_Delete).size(), size_t(1));
		QCOMPARE(key(Qt::Key_Space).size(), size_t(1));
		QCOMPARE(cells.Log(), QStringList());
		QCOMPARE(key(Qt::Key_Down).size(), size_t(0));
		QCOMPARE(cells.Log().size(), 3);
		QCOMPARE(key(Qt::Key_Tab).size(), size_t(0));
		QVERIFY(field->hasFocus());
		QCOMPARE(cells.Log(), QStringList());
		view->setFocus();
		view->cells->Detach();
		QCOMPARE(key(Qt::Key_Down).size(), size_t(1));
	}

	void viewShowsTips()
	{
		ListCells cells;
		ListView view(&cells);
		vector<pair<int, int> > asked;
		view.on_tip = [&](int x, int y, string& tip) { asked.push_back({ x, y }); tip = "a tip"; return false; };
		auto help = [&](const QPoint& p)
		{
			QHelpEvent e(QEvent::ToolTip, p, view.viewport()->mapToGlobal(p));
			QCoreApplication::sendEvent(view.viewport(), &e);
		};
		help(view.Cell(40).center());
		QCOMPARE(asked, (vector<pair<int, int> >{ { 0, 40 } }));
		help(QPoint(390, 20));					// right of the cells
		cells.Resize(1);
		help(QPoint(20, 200));					// below them
		QCOMPARE(asked.size(), size_t(1));
	}

	void viewPaints_data()
	{
		QTest::addColumn<bool>("dark");
		QTest::addColumn<double>("scale");
		QTest::newRow("light") << false << 1.0;
		QTest::newRow("dark") << true << 1.0;
		QTest::newRow("light 1.5") << false << 1.5;
		QTest::newRow("dark 2") << true << 2.0;
	}
	void viewPaints()
	{
		QFETCH(bool, dark);
		QFETCH(double, scale);
		std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));
		QVERIFY(fusion != nullptr);
		QPalette colors(dark ? QColor(40, 40, 40) : QColor(240, 240, 240));
		colors.setColor(QPalette::Base, dark ? QColor(20, 20, 20) : QColor(255, 255, 255));
		colors.setColor(QPalette::Highlight, QColor(0, 0, 200));

		ListCells cells(5, 2);
		cells.on_content = [](int x, int y, GUI_CellContent& c)
		{
			if (x == 0)		{ c.can_disclose = y == 3; c.indent_level = 2; return; }
			c.string_is_resource = y != 0;
			c.text_val = y == 0 ? "" : y == 1 ? "no such.png" : "seasons.png,customized.png";
		};
		cells.selected = { 2 };
		ListView view(&cells);
		view.setStyle(fusion.get());
		view.setPalette(colors);
		view.setShowGrid(false);
		QImage image(view.viewport()->size() * scale, QImage::Format_RGB32);
		image.setDevicePixelRatio(scale);
		image.fill(Qt::magenta);
		view.viewport()->render(&image);

		auto at = [&](const QPoint& p) { return image.pixelColor(int((p.x() + 0.5) * scale), int((p.y() + 0.5) * scale)); };
		const QColor base = colors.color(QPalette::Base), marked = colors.color(QPalette::Highlight);
		auto drawn = [&](const QRect& r, const QColor& background)		// the part that has something else, from its left top
		{
			QRect all;
			for (int y = r.top(); y <= r.bottom(); ++y)
			for (int x = r.left(); x <= r.right(); ++x)
				if (at(QPoint(x, y)) != background) all |= QRect(x - r.left(), y - r.top(), 1, 1);
			return all;
		};
		const int step = view.style()->pixelMetric(QStyle::PM_TreeViewIndentation, nullptr, &view);
		QRect cell = view.Cell(2);
		QCOMPARE(at(cell.topLeft() + QPoint(2, 2)), marked);				// also left of the indent
		QCOMPARE(at(cell.bottomRight() - QPoint(2, 2)), marked);
		QCOMPARE(at(view.Cell(2, 1).bottomRight() - QPoint(2, 2)), marked);
		const QRect text = drawn(cell, marked);
		QVERIFY(text.left() >= 2 * step && text.left() < 2 * step + 12);
		QVERIFY(drawn(view.Cell(4), base).left() >= 2 * step);

		cell = view.Cell(3);
		const QRect triangle(cell.left() + 2 * step, cell.top(), step, cell.height());
		QVERIFY(!drawn(triangle, base).isEmpty());
		QVERIFY(drawn(cell, base).left() >= 2 * step);
		QVERIFY(drawn(cell.adjusted(3 * step, 0, 0, 0), base).width() > 10);

		QCOMPARE(drawn(view.Cell(0, 1), base), QRect());
		QCOMPARE(drawn(view.Cell(1, 1), base), QRect());
		const QRect icons = drawn(view.Cell(4, 1), base);
		QVERIFY2(icons.width() > 22 && icons.width() <= 34 && icons.height() <= 16,			// 22 x 15 and, 20 to the right, 10 x 15
			qPrintable(QString("%1 x %2").arg(icons.width()).arg(icons.height())));
		view.setStyle(nullptr);
	}

	void dragsReachPanes()
	{
		TestWindow w;
		QVERIFY(QTest::qWaitForWindowExposed(w.mImpl->windowHandle()));
		QVERIFY(QTest::qWaitFor([&] { return w.mImpl->ready; }));
		QTest::qWait(300);			// the system may first send the size from before the menu bar was added
		const int height = w.mImpl->content->height();
		if (height != 300)
			qWarning("the content is %d high instead of 300, the menu bar %d", height, w.mImpl->content->y());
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
		QCOMPARE(right.scroll_at, QPoint(300, height - 50));
		QVERIFY(QWindowSystemInterface::handleDrop(win, &data, native(QPoint(310, 60)), Qt::MoveAction, Qt::NoButton,
												   Qt::NoModifier).isAccepted());
		QCOMPARE(left.log.join(" | "), QString("enter 100,%1 foreign 1 | over 100,%1 foreign 1 | leave").arg(height - 50));
		QCOMPARE(right.log.join(" | "), QString("enter 300,%1 foreign 1 | drop 310,%2 foreign 1 | leave").arg(height - 50).arg(height - 60));
		int n = right.scrolls;
		QTest::qWait(200);
		QCOMPARE(right.scrolls, n);

		right.log.clear();
		QMimeData text;
		text.setText("x");
		QVERIFY(!send(&text, QPoint(300, 50), Qt::CopyAction));		// only move is on offer from the pane
		send(nullptr, QPoint(), Qt::IgnoreAction);
		QCOMPARE(right.log.join(" | "), QString("enter 300,%1 foreign 2 | over 300,%1 foreign 2 | leave").arg(height - 50));
	}

	void ownDragReachesPanes()
	{
		if (QGuiApplication::platformName() != "xcb") QSKIP("NOT TESTED: needs a real mouse here, see drag_real_input.py");
		TestWindow w;
		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QVERIFY(QTest::qWaitFor([&] { return w.mImpl->ready; }));
		QTest::qWait(300);			// for the size, see dragsReachPanes
		DropPane from(&w, 0, 0, 200, 300), to(&w, 200, 0, 400, 300);
		to.drop_answer = gui_Drag_Copy;						// as the hierarchy, which has moved the objects by then
		QWindow * win = w.mImpl->windowHandle();
		auto at = [&](int x, int y) { return w.mImpl->content->mapTo(w.mImpl, QPoint(x, y)); };		// below the menu bar, if any
		int result = -1;
		from.on_down = [&]
		{
			QTimer::singleShot(100, [&]
			{
				QTest::mouseMove(win, at(250, 50));
				QTest::mouseMove(win, at(300, 50));
				QTest::qWait(50);
				QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, at(300, 50));
			});
			int where[4] = { 0, 0, 10, 10 };
			result = WED_DoDragSelection(&from, 100, 250, 0, where);
		};
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, at(100, 50));
		QCOMPARE(result, (int) gui_Drag_Move);
		QVERIFY2(to.log.contains("drop 300,250 selection 1"), qPrintable(to.log.join(" | ")));
	}

	void crashIsReported_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<int>("signal");
		QTest::newRow("segfault") << "segfault" << SIGSEGV;
		QTest::newRow("abort") << "abort" << SIGABRT;
		QTest::newRow("terminated") << "terminate" << SIGTERM;
		QTest::newRow("no display") << "no display" << SIGABRT;
	}
	void crashIsReported()						// WED's own signal handler used to end it with exit code 0
	{
		if (!LIN) QSKIP("only Linux has the signal handler");
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
		QSKIP("AddressSanitizer has its own signal handler");
#endif
#endif
		QFETCH(QString, how);
		QFETCH(int, signal);
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("XDG_CACHE_HOME", dir.filePath("cache"));
		if (how == "no display")				// not just unset: Wayland then tries wayland-0
		{
			env.insert("DISPLAY", ":no-such-display");
			env.insert("WAYLAND_DISPLAY", "no-such-display");
			env.insert("QT_QPA_PLATFORM", QGuiApplication::platformName());
		}
		QProcess wed;
		wed.setProcessEnvironment(env);
		wed.start(QString::fromStdString(GetApplicationPath()), { "--crash", how, "--prefs=" + dir.filePath("wed.prefs"), "--xsystem=" + dir.filePath("xp") });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QByteArray said = wed.readAllStandardError();
		QVERIFY2(wed.exitStatus() == QProcess::CrashExit, qPrintable(QString("exit code %1, %2").arg(wed.exitCode()).arg(QString::fromLocal8Bit(said.right(200)))));
		QCOMPARE(wed.exitCode(), signal);			// how Qt reports it
		QVERIFY2(said.contains(QByteArray("WED ends with SIG") + (signal == SIGSEGV ? "SEGV" : signal == SIGABRT ? "ABRT" : "TERM")), said);
		QVERIFY(!dir.exists("wed.prefs"));
	}

	// On the Mac all windows share the items for these, so they can come from any of them. Like the 3D preview, this window has no
	// way to the application, not even through its commander.
	void appCommandsReachTheApplication_data()
	{
		QTest::addColumn<bool>("hidden");
		QTest::newRow("active") << false;
		QTest::newRow("hidden") << true;
	}
	void appCommandsReachTheApplication()
	{
		QFETCH(bool, hidden);
		TestWindow w;
		if (hidden)	w.SetVisible(false);
		else		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QStringList& log = static_cast<TestApp *>(gApplication)->log;
		log.clear();
		for (int cmd : { gui_About, gui_Prefs, gui_Quit })
		{
			string name;
			int check = 0;
			QVERIFY2(w.MenuQuery(cmd, name, check), QTest::toString(cmd));
			w.MenuPicked(cmd);
		}
		QCOMPARE(log, (QStringList{ "about", "prefs", "can quit?" }));
		string name;
		int check = 0;
		QVERIFY(!w.MenuQuery(gui_Save, name, check));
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

// ---------------------------------------------------------------------------------------------------------------------
// The running WED

#define main WED_Main
#include "../../src/WEDCore/WED_AppMain.cpp"
#undef main

#include <json/json.h>
#include "GUI_Commander.h"
#include "GUI_FormWindow.h"
#include "GUI_Prefs.h"
#include "GUI_Splitter.h"
#include "IGIS.h"
#include "WED_Airport.h"
#include "WED_DocumentWindow.h"
#include "WED_GatewayExport.h"
#include "WED_LibraryPreviewPane.h"
#include "WED_GatewayImport.h"
#include "WED_MetadataUpdate.h"
#include "WED_Globals.h"
#include "WED_MCPDocJson.h"
#include "WED_Menus.h"
#include "WED_MapPane.h"
#include "WED_PropertyTable.h"
#include "WED_Thing.h"
#include "WED_ToolUtils.h"
#include "WED_UndoMgr.h"

// The table of a property pane is private, but it is the only way to know what is in which cell.
GUI_TableGeometry *	GeometryOf(GUI_Table& table);
template<GUI_TableGeometry * GUI_Table::* M> struct Expose {
	friend GUI_TableGeometry *	GeometryOf(GUI_Table& table)	{ return table.*M; }
};
template struct Expose<&GUI_Table::mGeometry>;

// Answers to dialogs. The save prompts take theirs from the list, then "discard".
static int			sSavePrompts = 0;
static vector<int>	sSaveAnswers;
static QStringList	sAlerts;

static const PlatformModalHooks kHooks = {
	[](int, const char *, const char *, char *, int, const char *)	{ return 0; },
	[](const char *, const char *, const char *) -> char *			{ return nullptr; },
	[](const char * msg)											{ sAlerts << msg; },
	[](const char *, const char *, const char *, const char *)		{ return 0; },
	[](const char *, const char *) -> int
	{
		++sSavePrompts;
		if (sSaveAnswers.empty()) return close_Discard;
		int a = sSaveAnswers.front();
		sSaveAnswers.erase(sSaveAnswers.begin());
		return a;
	}
};

static bool			sQuitTested = false;	// a test has made WED quit
static string		sPrefsFile;
static bool			sFinished = false;		// not so if something calls exit()
static int			sFailed = 0;

static vector<XWinQtImpl *>	Windows(void)
{
	vector<XWinQtImpl *> all;
	for (QWidget * w : QApplication::topLevelWidgets())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(w))
			if (im->owner)
				all.push_back(im);
	return all;
}

template<class T> static T *	FindWindow_(void)
{
	for (XWinQtImpl * im : Windows())
		if (T * w = dynamic_cast<T *>(im->owner))
			return w;
	return nullptr;
}

static XWinQtImpl *	ImplOf(XWin * w)
{
	for (XWinQtImpl * im : Windows())
		if (im->owner == w) return im;
	return nullptr;
}

static void	CloseBox(XWin * w)
{
	QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(ImplOf(w)->windowHandle());
}

// From GUI coordinates to those of the QWindow, which has the menu bar too
static QPoint	FromGUI(XWin * w, int x, int y)
{
	XWinQtImpl * im = ImplOf(w);
	return im->content->mapTo(im, QPoint(x, im->size[1] - 1 - y));
}

// The functions of QTest call processEvents() without an XWinQtBusy. If a loop was told to end just before, that takes its wake-up.
static void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }

static void	Later(int ms, std::function<void()> f)		{ QTimer::singleShot(ms, qApp, [f] { f(); WakeLoops(); }); }

struct Doc {
	string					name;
	WED_Document *			d = nullptr;
	WED_DocumentWindow *	w = nullptr;

	QWindow *	Window(void) const	{ return ImplOf(w)->windowHandle(); }
	string		File(void) const	{ return d->GetFilePath(); }
	bool		IsOpen(void) const
	{
		for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
		{
			WED_Document * doc; WED_DocumentWindow * win; string package;
			WED_StartWindow::GetNthOpenDocument(n, doc, win, package);
			if (package == name) return true;
		}
		return false;
	}
	string		Content(void) const
	{
		map<int, Json::Value> names;
		return WED_MCP_DumpTree(d->GetRoot(), WED_MCPDumpOptions(), names).toStyledString();
	}
	WED_Thing *	Find(const string& what, WED_Thing * in = nullptr) const
	{
		if (!in) in = d->GetRoot();
		string n;
		in->GetName(n);
		if (n == what) return in;
		for (int i = 0; i < in->CountChildren(); ++i)
			if (WED_Thing * t = Find(what, in->GetNthChild(i))) return t;
		return nullptr;
	}
	void		Select(const string& what) const
	{
		WED_Thing * t = Find(what);
		ISelection * sel = WED_GetSelect(d);
		t->StartOperation("Select");
		sel->Select(t);
		t->CommitOperation();
	}
	void		Key(int key, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::keyClick(Window(), Qt::Key(key), m); }
	void		Type(const char * text) const
	{
		for (; *text; ++text) QTest::keyClick(Window(), *text);
	}
	QPoint		At(int x, int y) const			{ return FromGUI(w, x, y); }
};

static void	Collect(GUI_Pane * in, vector<GUI_Table *>& tables)
{
	if (!in->IsVisible()) return;
	if (GUI_Table * t = dynamic_cast<GUI_Table *>(in)) tables.push_back(t);
	for (int n = 0; n < in->CountChildren(); ++n) Collect(in->GetNthChild(n), tables);
}

// The middle of the first matching cell. Null if there is none.
static QPoint	FindCell(const Doc& doc, bool hierarchy, std::function<bool(const GUI_CellContent& c, const string& row_title)> match)
{
	vector<GUI_Table *> tables;
	Collect(doc.w, tables);
	for (GUI_Table * t : tables)
	{
		WED_PropertyTable * p = dynamic_cast<WED_PropertyTable *>(GeometryOf(*t));
		if (!p) continue;
		GUI_HeaderContent head;
		p->GetHeaderContent(0, head);
		if (hierarchy != (head.title == "Locked")) continue;
		for (int y = 0; y < p->GetRowCount(); ++y)
		for (int x = 0; x < p->GetColCount(); ++x)
		{
			GUI_CellContent title, c;
			p->GetCellContent(0, y, title);
			p->GetCellContent(x, y, c);
			if (!match(c, title.text_val)) continue;
			t->RevealCell(x, y);
			int b[4];
			t->CalcCellBounds(x, y, b);
			return doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		}
	}
	return QPoint();
}

class TestForm : public GUI_FormWindow {
public:
	TestForm() : GUI_FormWindow(gApplication, "Form", 400, 200)
	{
		Reset("", "OK", "Cancel", true);
		AddField(1, "Field", "");
		Show();
	}
	void	Submit(void) override	{ }
	void	Cancel(void) override	{ AsyncDestroy(); }
};

static Qt::KeyboardModifiers	Modifiers(int flags)
{
	Qt::KeyboardModifiers m;
	if (flags & gui_ShiftFlag)		m |= Qt::ShiftModifier;
	if (flags & gui_ControlFlag)	m |= Qt::ControlModifier;
	if (flags & gui_OptionAltFlag)	m |= Qt::AltModifier;
	return m;
}

static void	ForEachKey(const vector<XMenuModel *>& menus, std::function<void(const XMenuEntry&)> f)
{
	for (XMenuModel * m : menus)
		for (const XMenuEntry e : m->items)		// a copy: the command may change the menus
		{
			if (e.submenu)			ForEachKey({ e.submenu }, f);
			if (e.key && e.cmd)		f(e);
		}
}

#define FILL(doc)	do { Fill(doc); if (QTest::currentTestFailed()) return; } while (0)

// A Qt panel in a document's window, with a text field and a widget that uses no keys
struct TestPanel {
	WED_DocumentWindow *			w;
	QPointer<QWidget>				box;
	QLineEdit *						field;
	QWidget *						plain;
	std::unique_ptr<GUI_QtFocus>	focus;

	TestPanel(const Doc& doc, const char * id = "test") : w(doc.w), box(new QWidget), field(new QLineEdit), plain(new QWidget)
	{
		plain->setFocusPolicy(Qt::StrongFocus);
		plain->setMinimumSize(100, 100);
		QVBoxLayout * column = new QVBoxLayout(box);
		column->addWidget(field);
		column->addWidget(plain);
		w->AddPanel(id, "Test", xwin_panel_left, 200, box);
		focus.reset(new GUI_QtFocus(w, box));
		QTest::qWait(100);
	}
	// Through the window, as a real one: Qt moves its focus before it sends the press
	void	Click(QWidget * widget) const
	{
		QWidget * window = widget->window();
		QTest::mouseClick(window->windowHandle(), Qt::LeftButton, Qt::NoModifier, widget->mapTo(window, widget->rect().center()));
	}
	void	ClickMap(void) const
	{
		int b[4];
		w->GetMapPane()->GetMap()->GetBounds(b);
		QTest::mouseClick(ImplOf(w)->windowHandle(), Qt::LeftButton, Qt::NoModifier, FromGUI(w, (b[0] + b[2]) / 2, (b[1] + b[3]) / 2));
	}
};

template<class T> static T *	FindPane(GUI_Pane * in)
{
	if (T * p = dynamic_cast<T *>(in)) return p;
	for (int n = 0; n < in->CountChildren(); ++n)
		if (T * p = FindPane<T>(in->GetNthChild(n))) return p;
	return nullptr;
}

// The library panel of a document
struct Library {
	QDockWidget *	dock;
	QLineEdit *		field = nullptr;
	QComboBox *		packs = nullptr;
	QTableView *	list = nullptr;

	explicit Library(const Doc& doc) : dock(ImplOf(doc.w)->findChild<QDockWidget *>("library"))
	{
		if (!dock) return;
		field = dock->findChild<QLineEdit *>();
		packs = dock->findChild<QComboBox *>();
		list = dock->findChild<QTableView *>();
	}
	bool		IsThere(void) const		{ return field && packs && list; }
	QStringList	Rows(void) const
	{
		QStringList rows;
		for (int n = 0; n < list->model()->rowCount(); ++n) rows << list->model()->index(n, 0).data().toString();
		return rows;
	}
	bool		IsSelected(const char * name) const	{ return Index(name).data(GUI_TableModel::SelectedRole).toBool(); }
	QModelIndex	Index(const char * name) const		{ return list->model()->index(Rows().indexOf(name), 0); }
	QRect		Cell(const char * name) const
	{
		list->scrollTo(Index(name));
		return list->visualRect(Index(name));
	}
	// Through the window, as a real one: Qt moves its focus before it sends the press
	static void	Click(QWidget * widget, const QPoint& p, Qt::KeyboardModifiers m = Qt::NoModifier)
	{
		QTest::mouseClick(widget->window()->windowHandle(), Qt::LeftButton, m, widget->mapTo(widget->window(), p));
	}
	void		Pick(const char * name, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ Click(list->viewport(), Cell(name).center(), m); }
	void		Toggle(const char * name, Qt::KeyboardModifiers m = Qt::NoModifier) const		// its triangle
	{
		const QRect r = Cell(name);
		const int step = list->style()->pixelMetric(QStyle::PM_TreeViewIndentation, nullptr, list);
		Click(list->viewport(), QPoint(r.left() + Index(name).data(GUI_TableModel::IndentRole).toInt() * step + step / 2, r.center().y()), m);
	}
	bool		ClickStrip(void) const				// the button at the edge of the window
	{
		for (QToolBar * strip : dock->parentWidget()->findChildren<QToolBar *>())
			for (QToolButton * b : strip->findChildren<QToolButton *>())
				if (b->text() == "Library")
				{
					Click(b, b->rect().center());
					return true;
				}
		return false;
	}
	Qt::DockWidgetArea	Side(void) const	{ return static_cast<QMainWindow *>(dock->parentWidget())->dockWidgetArea(dock); }
	void		Place(const QString& where) const
	{
		if (where == "right")		static_cast<QMainWindow *>(dock->parentWidget())->addDockWidget(Qt::RightDockWidgetArea, dock);
		if (where == "bottom")		static_cast<QMainWindow *>(dock->parentWidget())->addDockWidget(Qt::BottomDockWidgetArea, dock);
		if (where == "closed")		dock->close();
		if (where == "floating")	dock->setFloating(true);
	}
};

template<class T> static T *	FindEditor(const Doc& doc)		// an open one, in the pane that covers the whole window
{
	for (int n = 0; n < doc.w->CountChildren(); ++n)
		for (int m = 0; m < doc.w->GetNthChild(n)->CountChildren(); ++m)
			if (T * e = dynamic_cast<T *>(doc.w->GetNthChild(n)->GetNthChild(m))) return e;
	return nullptr;
}

class RunningWEDTests : public QObject {
	Q_OBJECT

	QTimer			mWatchdog;
	WED_StartWindow *	mStart = nullptr;

	Doc		NewDoc(void)
	{
		Doc doc;
		gPackageMgr->Rescan();
		gPackageMgr->GetNthPackageName(gPackageMgr->CreateNewCustomPackage(), doc.name);
		gPackageMgr->Rescan();
		Open(doc);
		return doc;
	}

	void	Open(Doc& doc)
	{
		mStart->OpenPackage(doc.name);
		for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
		{
			WED_Document * d; WED_DocumentWindow * w; string package;
			WED_StartWindow::GetNthOpenDocument(n, d, w, package);
			if (package == doc.name) { doc.d = d; doc.w = w; }
		}
		if (doc.w) Front(doc);
	}

	void	Front(const Doc& doc)
	{
		XWinQtImpl * im = ImplOf(doc.w);
		if (!im->isActiveWindow()) { im->raise(); im->activateWindow(); }
		QVERIFY(QTest::qWaitForWindowActive(im->windowHandle()));
		QTRY_VERIFY(im->ready && (im->sent_active || (im->activateWindow(), false)));		// a floating panel can become active after it
		QTest::qWait(50);						// the first frame
	}

	// An airport with a bit of everything that the tests need
	void	Fill(const Doc& doc)
	{
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		auto shape = [](const char * name, const char * cls, const char * ring, const char * node, double lat, double lon)
		{
			Json::Value v, r;
			v["class"] = cls;
			v["props"]["hierarchy.name"] = name;
			r["class"] = ring;
			if (string(ring) == "WED_AirportChain") r["extra"]["closed"] = true;
			for (int n = 0; n < 4; ++n)
			{
				Json::Value p;
				p["class"] = node;
				p["props"]["point.latitude"] = lat + (n / 2) * 0.001;
				p["props"]["point.longitude"] = lon + (n == 1 || n == 2) * 0.001;
				r["children"].append(p);
			}
			v["children"].append(r);
			return v;
		};
		Json::Value all, tower;
		all.append(shape("Taxi", "WED_Taxiway", "WED_AirportChain", "WED_AirportNode", 42.0, -71.0));
		all.append(shape("Hangar", "WED_FacadePlacement", "WED_FacadeRing", "WED_FacadeNode", 42.002, -71.0));
		tower["class"] = "WED_TowerViewpoint";
		tower["props"]["hierarchy.name"] = "Tower";
		tower["props"]["point.latitude"] = 42.004;
		tower["props"]["point.longitude"] = -71.0;
		all.append(tower);

		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		apt->StartCommand("Fill");
		bool ok = WED_MCP_InjectObjects(apt, 0, all, refs, ids, err);
		if (ok) apt->CommitCommand(); else apt->AbortCommand();
		QVERIFY2(ok, (err.code + ": " + err.message).c_str());
		QTest::qWait(50);
	}

	static void	CloseExtraWindows(const vector<XWinQtImpl *>& keep)
	{
		if (QWidget * p = QApplication::activePopupWidget()) p->close();
		for (XWinQtImpl * im : Windows())
			if (std::find(keep.begin(), keep.end(), im) == keep.end() && im->owner)
			{
				if (GUI_Destroyable * d = dynamic_cast<GUI_Destroyable *>(im->owner)) d->AsyncDestroy();
				else if (!dynamic_cast<WED_DocumentWindow *>(im->owner)) im->hide();
			}
	}

	void	CloseAll(void)
	{
		sSaveAnswers.clear();
		WED_Document::TryCloseAll();
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 0);
	}

	void	EveryShortcut(const Doc& doc)
	{
		int count = 0;
		ForEachKey(gApplication->GetMenus(), [&](const XMenuEntry& e)
		{
			if (QTest::currentTestFailed()) return;
			string name;
			int check = 0;
			bool allowed = doc.w->MenuQuery(e.cmd, name, check);
			if (e.cmd == gui_Quit || e.cmd == gui_Close || e.cmd == gui_Save || e.cmd == wed_ExportToGateway ||
				e.cmd == wed_ImportGateway || e.cmd == wed_UpdateMetadata || e.cmd == wed_ExportGateway)
				return;
			vector<XWinQtImpl *> before_windows = Windows();
			vector<bool> visible;
			for (XWinQtImpl * im : before_windows) visible.push_back(im->isVisible());
			string before = doc.Content();
			int dirty = doc.d->GetArchive()->IsDirty();

			int key = e.key == GUI_KEY_UP ? Qt::Key_Up : e.key == GUI_KEY_DOWN ? Qt::Key_Down : e.key;
			doc.Key(key, Modifiers(e.flags));
			QTest::qWait(20);
			++count;

			QVERIFY2(doc.IsOpen(), e.label.c_str());
			bool changed = doc.Content() != before || doc.d->GetArchive()->IsDirty() != dirty;
			QVERIFY2(!changed || allowed, ("changes the document without being allowed: " + e.label).c_str());
			QVERIFY2(!gApplication->IsDeferring(), e.label.c_str());

			CloseExtraWindows(before_windows);
			for (size_t n = 0; n < before_windows.size(); ++n)
				if (ImplOf(before_windows[n]->owner) == before_windows[n] && before_windows[n]->isVisible() && !visible[n])
					before_windows[n]->hide();
			if (WED_StartWindow::CountOpenDocuments() > 1)		// Open Package
				for (int n = WED_StartWindow::CountOpenDocuments() - 1; n >= 0; --n)
				{
					WED_Document * d; WED_DocumentWindow * w; string package;
					WED_StartWindow::GetNthOpenDocument(n, d, w, package);
					if (d != doc.d) d->TryClose();
				}
			QTest::qWait(20);
			WED_UndoMgr * um = doc.d->GetUndoMgr();
			while (doc.d->GetArchive()->IsDirty() > dirty && um->HasUndo()) um->Undo();
			while (doc.d->GetArchive()->IsDirty() < dirty && um->HasRedo()) um->Redo();
			QVERIFY2(doc.Content() == before, ("can't be undone: " + e.label).c_str());
			Front(doc);
		});
		QVERIFY(count > 30);
	}

	// If this starts a drag, Qt on Windows waits in GetMessage for a WM_MOUSEMOVE of this window, and until then no Qt timer runs. Where
	// nobody moves a real mouse, as in CI, that is forever. This one has no button, so the drag ends at once.
	static void	Move(QWindow * win, QPoint to)
	{
		QTest::mouseMove(win, to);
#if IBM
		QPoint p = QHighDpi::toNativeLocalPosition(to, win);
		PostMessageW((HWND) win->winId(), WM_MOUSEMOVE, 0, MAKELPARAM(p.x(), p.y()));
#endif
	}

	// Press, move and release, or only press and release. Everything after the press comes from timers, as it may start a nested
	// event loop. A popup that is left over gets closed.
	void	Gesture(const Doc& doc, QPoint from, QPoint to, bool escape, int delay = -1)		// delay: for Qt's clock, as in QTest
	{
		QPointer<QWindow> win = doc.Window();
		QTest::mouseMove(win, from);
		QTest::qWait(20);
		// One step every 30 ms, once the press has arrived. Each plans the next one first, as it may start a nested loop itself.
		struct Steps {
			std::function<void()>	next;
			int						n = 0;
			bool					over = false;
			std::weak_ptr<Steps>	self;
		};
		auto steps = std::make_shared<Steps>();
		steps->self = steps;
		const int moves = from != to ? 4 : 0, last = moves + 2;
		steps->next = [=, st = steps.get()]
		{
			std::shared_ptr<Steps> keep = st->self.lock();
			if (!keep || st->over || !win) return;
			Later(30, [keep] { keep->next(); });
			if (st->n == 0 && !XWin::IsBusy()) return;
			int n = ++st->n;
			if (n <= moves)						Move(win, from + (to - from) * n / 4);
			else if (n == moves + 1 && escape)	QTest::keyClick(win, Qt::Key_Escape);
			else if (n == last)					QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, to, delay);
			else if (n > last)
				if (QWidget * p = QApplication::activePopupWidget()) QTest::keyClick(p, Qt::Key_Escape);
		};
		steps->next();
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, from, delay);
		bool done = QTest::qWaitFor([=] { return steps->n > last + 2; });
		steps->over = true;
		QVERIFY(done);
		QVERIFY(!gApplication->IsDeferring());
		QVERIFY(!XWin::IsBusy());
	}
	void	Click(const Doc& doc, QPoint p, int delay = -1)		{ Gesture(doc, p, p, false, delay); }

	// Opens the name in the hierarchy, with all of the text selected
	void	EditName(const Doc& doc, const char * what)
	{
		QPoint name = FindCell(doc, true, [=](const GUI_CellContent& c, const string&) { return c.text_val == what; });
		QVERIFY(!name.isNull());
		Click(doc, name);
		Click(doc, name);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
	}

	static bool	SyntheticDrags(void)			// the others want a real mouse button
	{
		return QGuiApplication::platformName() == "xcb";
	}

	static string	ReadFile(const string& path)
	{
		QFile f(QString::fromStdString(path));
		return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : string();
	}
	static string	Attribute(const string& xml, const string& pref)
	{
		size_t p = xml.find("<pref name=\"" + pref + "\" value=\"");
		if (p == string::npos) return "none";
		p = xml.find("value=\"", p) + 7;
		return xml.substr(p, xml.find('"', p) - p);
	}
	// Changes prefs in the file of a closed document
	static void	SetPrefs(const string& path, const map<string, string>& prefs)
	{
		string xml = ReadFile(path);
		for (auto& p : prefs)
		{
			string old = Attribute(xml, p.first);
			if (old != "none")
			{
				string line = "<pref name=\"" + p.first + "\" value=\"" + old + "\"/>";
				xml.erase(xml.find(line), line.size());
			}
			xml.insert(xml.find("<prefs>") + 7, "\n    <pref name=\"" + p.first + "\" value=\"" + p.second + "\"/>");
		}
		QFile f(QString::fromStdString(path));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(xml.data(), xml.size());
	}
	void	Quit(void)
	{
		bool sent = false;
		ForEachKey(gApplication->GetMenus(), [&](const XMenuEntry& e)
		{
			if (e.cmd != gui_Quit || sent) return;
			sent = true;
			QTest::keyClick(QGuiApplication::focusWindow(), Qt::Key(e.key), Modifiers(e.flags));
		});
		if (!sent) CloseBox(mStart);			// the same command
	}

private Q_SLOTS:

	void initTestCase()
	{
		connect(&mWatchdog, &QTimer::timeout, []
		{
			fprintf(stderr, "FAIL!  : RunningWEDTests::%s() hangs in a nested event loop\n", QTest::currentTestFunction());
			fflush(nullptr);
			_Exit(1);
		});
		mStart = FindWindow_<WED_StartWindow>();
		QVERIFY(mStart);
	}
	void init()
	{
		mWatchdog.start(120000);
		sSavePrompts = 0;
		sSaveAnswers.clear();
		sAlerts.clear();
	}
	void cleanup()
	{
		if (sQuitTested) return;
		vector<XWinQtImpl *> keep;
		for (XWinQtImpl * im : Windows())
			if (im->owner == mStart || dynamic_cast<WED_DocumentWindow *>(im->owner)) keep.push_back(im);
		CloseExtraWindows(keep);
		CloseAll();
		GUI_SetPrefString("qt", "document_panels", "");
		QTest::qWait(50);
	}

	void everyShortcutWithEmptySelection()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Key(Qt::Key_D, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 0);
		EveryShortcut(doc);
	}

	void everyShortcutWithWrongSelection()
	{
		Doc doc = NewDoc();
		FILL(doc);
		for (const char * what : { "Taxi", "Hangar" })
		{
			doc.Select(what);
			QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 1);
			string before = doc.Content();
			int dirty = doc.d->GetArchive()->IsDirty();
			doc.Key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
			QTest::qWait(20);
			QVERIFY(doc.Content() == before);
			QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
			EveryShortcut(doc);
		}
	}

	// Ctrl+Down is Select Children: dropped in the document's window if refused, but the preview moves with it
	void refusedArrowsInWED()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Click(doc, FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; }));
		ISelection * sel = WED_GetSelect(doc.d);
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(doc.Find("Hangar")));
		doc.Key(Qt::Key_Down, Qt::ControlModifier);
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(doc.Find("Hangar")));
		doc.Key(Qt::Key_Down);
		QVERIFY(!sel->IsSelected(doc.Find("Hangar")));

		doc.w->DispatchHandleCommand(wed_TogglePreviewWindow);
		WED_MapPreviewWindow * preview = FindWindow_<WED_MapPreviewWindow>();
		QVERIFY(preview);
		QTRY_COMPARE(QApplication::activeWindow(), ImplOf(preview));
		auto height = [&]
		{
			preview->MapPreviewPane()->ToPrefs(doc.d);
			return doc.d->ReadDoublePref("map_preview_window/camera_agl", 0, IDocPrefs::pref_type_doc);
		};
		const double before = height();
		QTest::keyPress(ImplOf(preview)->windowHandle(), Qt::Key_Up, Qt::ControlModifier);
		QTRY_VERIFY(height() > before);
		QTest::keyRelease(ImplOf(preview)->windowHandle(), Qt::Key_Up, Qt::ControlModifier);
		QTest::qWait(1000);									// it slows down first
		const double after = height();
		QTest::qWait(200);
		QCOMPARE(height(), after);
		preview->Hide();
	}

	void previewTakesItsOwnCommands()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_MapPreviewWindow * preview = FindWindow_<WED_MapPreviewWindow>();
		QVERIFY(preview);
		string name;
		int check = 0;
		QVERIFY(doc.w->DispatchCanHandleCommand(gui_Save, name, check));		// refused below, though the document would take it
		for (bool visible : { false, true })
		{
			if (visible) preview->Show(); else preview->Hide();
			vector<int> taken;
			for (int cmd = gui_About; cmd <= wed_ESRIUses; ++cmd)
			{
				check = 0;
				if (preview->DispatchCanHandleCommand(cmd, name, check)) taken.push_back(cmd);
				QCOMPARE(check, int(visible && cmd == wed_TogglePreviewWindow));		// the answer of the document's window
			}
			QCOMPARE(taken, (vector<int>{ wed_TogglePreviewWindow, wed_ShowMapAreaInPreviewWindow, wed_CenterMapOnPreviewCamera }));
			for (int cmd : { gui_About, gui_Prefs, gui_Quit })
				QVERIFY2(preview->MenuQuery(cmd, name, check), QTest::toString(cmd));
		}
		preview->Hide();
	}

	void gestureLeavesNothingBehind()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Hangar");
		QTest::qWait(50);
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		QPoint map = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		QPoint row = FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; });
		QPoint above = FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Taxi"; });
		QPoint name = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; });
		QVERIFY(!row.isNull() && !above.isNull() && !name.isNull());

		for (bool escape : { false, true })
		{
			Click(doc, map);
			Gesture(doc, map, map + QPoint(60, 40), escape);
			Click(doc, row);
			if (SyntheticDrags())
			{
				Gesture(doc, row, row + QPoint(30, 0), escape);
				Click(doc, row);
			}
			Click(doc, name);
			Gesture(doc, name, name + QPoint(20, 0), escape);
			doc.Key(Qt::Key_Escape);
			doc.Select("Hangar");
			QTest::qWait(50);
		}

		// All cells of the property table, also those with popups
		for (int type : { gui_Cell_Enum, gui_Cell_CheckBox, gui_Cell_Double })
		{
			QPoint cell = FindCell(doc, false, [=](const GUI_CellContent& c, const string&) { return c.content_type == type && c.can_edit; });
			if (cell.isNull()) continue;
			Click(doc, cell);
			Gesture(doc, cell, cell + QPoint(20, 0), true);
			doc.Key(Qt::Key_Escape);
		}
	}

	void dropInHierarchy()
	{
		if (!SyntheticDrags()) QSKIP("this system wants a real mouse button for a drag");
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		QTest::qWait(50);
		QPoint from = FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
		QPoint to = FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Taxi"; });
		QVERIFY(!from.isNull() && !to.isNull());
		QCOMPARE(doc.Find("Tower")->GetMyPosition(), 2);
		Gesture(doc, from, to - QPoint(0, 7), false);			// between it and the row above
		QCOMPARE(doc.Find("Tower")->GetMyPosition(), 0);
	}

	void doubleClickFinishesShape()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		WED_MapPane * pane = doc.w->GetMapPane();
		pane->ZoomShowSel(2.0);
		int tool = -1;
		for (int n = 0; n < pane->CountTools(); ++n)
			if (pane->GetNthTool(n) && string(pane->GetNthTool(n)->GetToolName()) == "Taxiway") tool = n;
		QVERIFY(tool >= 0);
		pane->SetCurrentTool(tool);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		set<WED_Thing *> old;
		for (int n = 0; n < apt->CountChildren(); ++n) old.insert(apt->GetNthChild(n));
		auto points = [&]										// of the new shape, 0 if there is none
		{
			for (int n = 0; n < apt->CountChildren(); ++n)
				if (!old.count(apt->GetNthChild(n))) return apt->GetNthChild(n)->GetNthChild(0)->CountChildren();
			return 0;
		};
		auto undo = [&] { doc.w->HandleCommand(gui_Undo); };
		int b[4];
		pane->GetMap()->GetBounds(b);
		QWindow * win = doc.Window();
		QPoint c = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		for (QPoint p : { c, c + QPoint(80, 0), c + QPoint(80, 60), c + QPoint(80, 60) })		// twice there, but too slowly
			QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p);
		QCOMPARE(points(), 0);
		QPoint d = c + QPoint(40, 90);
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, d, 10);		// a drag makes a curve
		QTest::mouseMove(win, d + QPoint(20, 0));
		QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, d + QPoint(20, 0), 10);
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, d);			// quick, but not a double-click
		QCOMPARE(points(), 0);

		struct Presses : QObject {
			int	doubles = 0;
			bool eventFilter(QObject * o, QEvent * e) override
			{
				doubles += o->isWindowType() && e->type() == QEvent::MouseButtonDblClick;
				return false;
			}
		} presses;

		// A press that only closes a popup counts for Qt, but the tool didn't get it. This popup is drawn by WED.
		qApp->installEventFilter(&presses);
		QPoint cell;
		vector<GUI_Table *> tables;
		Collect(doc.w, tables);
		for (GUI_Table * t : tables)
			if (WED_ToolInfoAdapter * p = dynamic_cast<WED_ToolInfoAdapter *>(GeometryOf(*t)))
				for (int x = 1; x < p->GetColCount(); x += 2)		// the others are titles
				{
					GUI_CellContent content;
					p->GetCellContent(x, 0, content);
					if (content.content_type != gui_Cell_LineEnumSet || p->GetCellWidth(x) < 20) continue;		// some are hidden
					int r[4];
					t->CalcCellBounds(x, 0, r);
					cell = doc.At((r[0] + r[2]) / 2, (r[1] + r[3]) / 2);
					break;
				}
		QVERIFY(!cell.isNull());
		auto popup = [&]
		{
			for (int n = 0; n < doc.w->CountChildren(); ++n)		// the pane behind it, over the whole window
				for (int m = 0; m < doc.w->GetNthChild(n)->CountChildren(); ++m)
					if (dynamic_cast<WED_Line_Selector *>(doc.w->GetNthChild(n)->GetNthChild(m))) return true;
			return false;
		};
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, cell);
		QVERIFY(popup());
		presses.doubles = 0;
		QPoint s = c + QPoint(-40, 90);
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, s, 10);
		QVERIFY(!popup());
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, s, 10);
		QCOMPARE(presses.doubles, 1);
		QCOMPARE(points(), 0);

		// The same with a popup of the system
		QPoint q = c + QPoint(0, 90);
		int before = 0;
		{
			KeepPopup keep;
			bool pressed = false;
			QTimer t;
			connect(&t, &QTimer::timeout, [&]
			{
				if (!QApplication::activePopupWidget()) return;
				if (pressed) { QTest::keyClick(QApplication::activePopupWidget(), Qt::Key_Escape); return; }
				pressed = true;
				keep.Stop();
				QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, q, 10);
			});
			connect(&t, &QTimer::timeout, WakeLoops);
			t.start(50);
			GUI_MenuItem_t items[] = { { "One", 0, 0, 0, 0 }, { NULL, 0, 0, 0, 0 } };
			presses.doubles = 0;
			before = XWin::CountPresses();
			doc.w->PopupMenuDynamic(items, 100, 100, 0, 0);
			QVERIFY(pressed);
			QCoreApplication::processEvents();
		}
		// On Windows Qt passes on the press that closed the popup. Here it always comes while the popup's loop still runs, so WED must
		// refuse it. By hand it can come after the loop and is then taken, see decisions.md, 21. This test doesn't cover that.
		QVERIFY(XWin::CountPresses() == before);
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, q, 10);
		QCOMPARE(presses.doubles, 1);							// for Qt it was one
		QCOMPARE(points(), 0);
		QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, c + QPoint(0, 60), 10);
		QCOMPARE(points(), 9);

		// A double-click on the first point closes the shape, and its second press doesn't begin a new one
		undo();
		QCOMPARE(points(), 0);
		for (QPoint p : { c, c + QPoint(80, 0), c + QPoint(80, 60) })
			QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p);
		QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, c, 10);
		QCOMPARE(points(), 3);
		undo();
		QCOMPARE(points(), 0);
		doc.Key(Qt::Key_Return);
		for (QPoint p : { c, c + QPoint(80, 0) })
			QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p);
		QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, c + QPoint(80, 60), 10);
		QCOMPARE(points(), 3);									// none left over from before
	}

	// Not a test of double-click detection, which cells don't use: the second of any two clicks opens them.
	void twoQuickClicksOpenCell()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QPoint name = FindCell(doc, true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; });
		QVERIFY(!name.isNull());
		Click(doc, name, 10);
		Click(doc, name, 10);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Shed"));
	}

	void panelFocusEndsOldEdit()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);

		doc.Select("Taxi");
		QTest::qWait(50);
		string before = doc.Content();
		EditName(doc, "Taxi");
		doc.Type("X");
		QVERIFY(doc.Content() == before);
		p.Click(p.plain);
		QVERIFY(p.focus->IsFocused());
		QVERIFY(doc.Find("X") && !doc.Find("Taxi"));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);

		// A line: what the arrow keys marked is not taken
		doc.Select("Taxi");
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		node->StartOperation("Select");
		WED_GetSelect(doc.d)->Clear();
		WED_GetSelect(doc.d)->Select(node);
		node->CommitOperation();
		QTest::qWait(50);
		before = doc.Content();
		QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_LineEnumSet; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		QVERIFY(FindEditor<WED_Line_Selector>(doc));
		doc.Key(Qt::Key_Down);
		p.Click(p.field);
		QVERIFY(!FindEditor<WED_Line_Selector>(doc));
		QVERIFY(p.focus->IsFocused());
		QVERIFY(doc.Content() == before);

		// A sign is saved
		Json::Value sign, all;
		sign["class"] = "WED_AirportSign";
		sign["props"]["hierarchy.name"] = "{@L}A";
		sign["props"]["point.latitude"] = 42.001;
		sign["props"]["point.longitude"] = -71.001;
		all.append(sign);
		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		apt->StartCommand("Sign");
		QVERIFY(WED_MCP_InjectObjects(apt, 0, all, refs, ids, err));
		apt->CommitCommand();
		doc.Select("{@L}A");
		QTest::qWait(50);
		before = doc.Content();
		cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_TaxiText; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		QVERIFY(FindEditor<WED_Sign_Editor>(doc));
		doc.Type("B");
		p.Click(p.plain);
		QVERIFY(!FindEditor<WED_Sign_Editor>(doc));
		QVERIFY(doc.Content() != before && !doc.Find("{@L}A"));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);
	}

	void textFieldKeepsItsKeys()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);					// so that an undo in the document would show
		QVERIFY(!doc.Find("Hangar"));
		WED_MapPane * pane = doc.w->GetMapPane();
		const int tool = pane->GetCurrentTool();
		const string before = doc.Content();
		const int dirty = doc.d->GetArchive()->IsDirty();
		p.Click(p.field);
		QVERIFY(p.field->hasFocus());
		// Also with nothing to undo
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::ControlModifier), Qt::ControlModifier | Qt::ShiftModifier })
		{
			doc.Key(Qt::Key_Z, m);
			QVERIFY(doc.Content() == before);
		}
		doc.Type("ab");
		QCOMPARE(p.field->text(), QString("ab"));
		doc.Key(Qt::Key_Backspace);
		QCOMPARE(p.field->text(), QString("a"));
		doc.Key(Qt::Key_Delete);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QCOMPARE(p.field->text(), QString("ab"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QCOMPARE(p.field->text(), QString("a"));
		doc.Type("v");
		QCOMPARE(p.field->text(), QString("av"));
		QVERIFY(doc.Content() == before);
		QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
		QCOMPARE(pane->GetCurrentTool(), tool);

		// Return, which the field has no use for: Qt offers it to the widgets around it, and in the map it finishes a shape
		for (int n = 0; n < pane->CountTools(); ++n)
			if (pane->GetNthTool(n) && string(pane->GetNthTool(n)->GetToolName()) == "Taxiway") pane->SetCurrentTool(n);
		int b[4];
		pane->GetMap()->GetBounds(b);
		const QPoint c = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		for (QPoint at : { c, c + QPoint(80, 0), c + QPoint(80, 60) })
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		p.Click(p.field);
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Content() == before);
		p.Click(p.plain);
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Content() != before);
	}

	void textFieldGetsEditCommands()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Taxi");
		const string before = doc.Content();
		string name;
		int check = 0;
		p.Click(p.field);
		doc.Type("ab");
		p.field->selectAll();
		GUI_SetTextToClipboard("old");
		QVERIFY(doc.w->MenuQuery(gui_Copy, name, check));
		doc.w->MenuPicked(gui_Copy);
		string text;
		QVERIFY(GUI_GetTextFromClipboard(text));
		QCOMPARE(text, string("ab"));
		doc.w->MenuPicked(gui_Clear);
		QCOMPARE(p.field->text(), QString());
		QVERIFY(doc.Find("Taxi"));

		// Also when there is nothing to do for the field
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
		doc.w->MenuPicked(gui_Clear);
		doc.Type("cd");
		doc.Key(Qt::Key_Home);
		doc.w->MenuPicked(gui_Clear);
		QCOMPARE(p.field->text(), QString("cd"));
		doc.w->MenuPicked(gui_SelectAll);
		QCOMPARE(p.field->selectedText(), QString("cd"));
		doc.w->MenuPicked(gui_Cut);
		doc.w->MenuPicked(gui_Paste);
		doc.w->MenuPicked(gui_Paste);
		QCOMPARE(p.field->text(), QString("cdcd"));
		QVERIFY(doc.Content() == before);

		// The menu bar takes Qt's focus when it is used with the keyboard
		QMenuBar * bar = qobject_cast<QMenuBar *>(ImplOf(doc.w)->menuWidget());
		if (bar && !APL)
		{
			bar->setFocus(Qt::MenuBarFocusReason);
			doc.w->MenuPicked(gui_SelectAll);
			QCOMPARE(p.field->selectedText(), QString("cdcd"));
			p.field->setFocus(Qt::MenuBarFocusReason);
		}
		// Other commands are for the document
		QVERIFY(doc.w->MenuQuery(gui_SelectNone, name, check));
		doc.w->MenuPicked(gui_SelectNone);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 0);
	}

	void undoFromMenuGoesToFieldFirst()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		QVERIFY(!doc.Find("Hangar"));
		p.Click(p.field);
		doc.Type("a");
		string name;
		int check = 0;
		QVERIFY(doc.w->MenuQuery(gui_Undo, name, check));
		QCOMPARE(name, string("&Undo"));				// not that of the document
		doc.w->MenuPicked(gui_Undo);
		QCOMPARE(p.field->text(), QString());
		QVERIFY(!doc.Find("Hangar"));
		doc.w->MenuPicked(gui_Redo);
		QCOMPARE(p.field->text(), QString("a"));
		doc.w->MenuPicked(gui_Undo);
		doc.w->MenuPicked(gui_Undo);
		QVERIFY(doc.Find("Hangar"));
		p.field->setText("");							// forgets its undo and redo
		doc.w->MenuPicked(gui_Redo);
		QVERIFY(!doc.Find("Hangar"));
	}

	void plainPanelPassesKeys()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.Type("v");
		const int vertex = pane->GetCurrentTool();
		doc.Type("t");
		const int other = pane->GetCurrentTool();
		QVERIFY(vertex != other);
		for (bool floating : { false, true })
		{
			if (floating)
			{
				ImplOf(doc.w)->findChild<QDockWidget *>("test")->setFloating(true);
				QVERIFY(QTest::qWaitForWindowExposed(p.box->window()->windowHandle()));
				p.box->window()->activateWindow();			// a real click does it
				QVERIFY(QTest::qWaitForWindowActive(p.box->window()));
			}
			doc.Select("Taxi");
			const string before = doc.Content();
			p.Click(p.plain);
			QTRY_VERIFY(p.plain->hasFocus());
			QVERIFY(p.focus->IsFocused());
			auto key = [&](int k) { QTest::keyClick(p.plain->window()->windowHandle(), Qt::Key(k)); };
			key(Qt::Key_V);
			QCOMPARE(pane->GetCurrentTool(), vertex);
			key(Qt::Key_T);
			QCOMPARE(pane->GetCurrentTool(), other);
			QVERIFY(doc.Content() == before);
			key(Qt::Key_Delete);
			QVERIFY(!doc.Find("Taxi"));
			QVERIFY(doc.Find("Hangar"));
			doc.d->GetUndoMgr()->Undo();					// one step
			QVERIFY(doc.Content() == before);
		}
	}

	void focusReturnsToMap()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		const int count = WED_GetSelect(doc.d)->GetSelectionCount();
		QVERIFY(count > 0);
		TestPanel p(doc);
		p.Click(p.field);
		doc.Type("ab");
		QVERIFY(p.focus->IsFocused());
		p.ClickMap();
		QVERIFY(!p.focus->IsFocused());
		QVERIFY(doc.w->IsFocused());
		doc.Key(Qt::Key_D, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 0);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), count);

		// Closing the panel
		p.Click(p.field);
		QVERIFY(p.focus->IsFocused());
		ImplOf(doc.w)->findChild<QDockWidget *>("test")->close();
		QVERIFY(!p.focus->IsFocused());
		QVERIFY(ImplOf(doc.w)->content->hasFocus());
	}

	void clickInOldAreaKeepsItsEdit()			// one click moves Qt's focus there and opens the cell
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Tower");
		QTest::qWait(50);
		QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
		QVERIFY(!cell.isNull());
		p.Click(p.field);
		QVERIFY(p.focus->IsFocused());
		Click(doc, cell);
		QVERIFY(ImplOf(doc.w)->content->hasFocus());
		doc.Type("X");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("X"));
		QCOMPARE(p.field->text(), QString());

		// The press can also come before Qt moves its focus
		p.Click(p.plain);
		cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.text_val == "X"; });
		QWidget * content = ImplOf(doc.w)->content;
		const QPointF at = content->mapFrom(ImplOf(doc.w), cell);
		auto send = [=](QEvent::Type type, Qt::MouseButtons buttons)
		{
			QMouseEvent e(type, at, content->mapToGlobal(at), Qt::LeftButton, buttons, Qt::NoModifier);
			QCoreApplication::sendEvent(content, &e);
		};
		Later(50, [=] { send(QEvent::MouseButtonRelease, Qt::NoButton); });		// the press can wait for it
		send(QEvent::MouseButtonPress, Qt::LeftButton);
		QTRY_VERIFY(!XWin::IsBusy());
		QVERIFY(p.plain->hasFocus());
		QVERIFY(!p.focus->IsFocused());
		content->setFocus();
		doc.Type("Y");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Y"));
	}

	void otherFocusChangesLeaveEditOpen()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		string before = doc.Content();
		EditName(doc, "Taxi");
		doc.Type("X");
		{												// a dialog, and with it the program's focus going to nothing
			QDialog dialog;
			QLineEdit field(&dialog);
			dialog.show();
			QVERIFY(QTest::qWaitForWindowActive(&dialog));
			field.setFocus();
			QTRY_VERIFY(field.hasFocus());
		}
		Front(doc);
		QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());
		QVERIFY(!doc.Find("X"));
		doc.Type("Y");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("XY"));

		// The same for a panel: it still has WED's focus after the dialog
		p.Click(p.field);
		{
			QDialog dialog;
			dialog.show();
			QVERIFY(QTest::qWaitForWindowActive(&dialog));
			QTRY_VERIFY(!p.field->hasFocus());
			QVERIFY(p.focus->IsFocused());
		}
		Front(doc);
		QTRY_VERIFY(p.field->hasFocus());
		QVERIFY(p.focus->IsFocused());
	}

	void panelsOfTwoDocuments()
	{
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		TestPanel a(docs[0]), b(docs[1]);
		Front(docs[0]);
		a.Click(a.field);
		QVERIFY(a.focus->IsFocused());
		Front(docs[1]);
		b.Click(b.field);
		QVERIFY(b.focus->IsFocused() && !a.focus->IsFocused());
		b.ClickMap();
		QVERIFY(docs[1].w->IsFocused());
		Front(docs[0]);
		QTRY_VERIFY(a.field->hasFocus());
		QVERIFY(a.focus->IsFocused());

		// The keys of a panel that lost its document go nowhere
		b.focus.reset();
		Front(docs[1]);
		docs[1].Select("Taxi");
		string before = docs[1].Content();
		b.Click(b.plain);
		QTRY_VERIFY(b.plain->hasFocus());
		QTest::keyClick(b.plain->window()->windowHandle(), Qt::Key_Delete);
		QVERIFY(docs[1].Content() == before);
	}

	// A floating panel gets active itself, and its document's window does not
	void floatingPanelEndsEditOfItsDocument()
	{
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		TestPanel p(docs[0]);
		ImplOf(docs[0].w)->findChild<QDockWidget *>("test")->setFloating(true);
		QWidget * panel = p.box->window();
		QVERIFY(QTest::qWaitForWindowExposed(panel->windowHandle()));
		for (Doc& d : docs)
		{
			Front(d);
			d.Select("Taxi");
			QTest::qWait(50);
			EditName(d, "Taxi");
			d.Type("X");
			QVERIFY(d.Find("Taxi"));
		}
		panel->activateWindow();							// a real click does it
		QVERIFY(QTest::qWaitForWindowActive(panel));
		p.Click(p.plain);
		QTRY_VERIFY(p.focus->IsFocused());
		QVERIFY(docs[0].Find("X") && !docs[0].Find("Taxi"));

		// The other edit stays open, as with a click in the first document's window, and goes on when the user comes back
		QVERIFY(docs[1].Find("Taxi"));
		Front(docs[1]);
		docs[1].Type("Y");
		docs[1].Key(Qt::Key_Return);
		QVERIFY(docs[1].Find("XY"));

		// The table of the first document still works
		Front(docs[0]);
		QPoint name = FindCell(docs[0], true, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; });
		QVERIFY(!name.isNull());
		Click(docs[0], name);
		QVERIFY(WED_GetSelect(docs[0].d)->IsSelected(docs[0].Find("Hangar")));
	}

	void closeFromPanel()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		p.Click(p.plain);
		QVERIFY(p.focus->IsFocused());
		QPointer<QWidget> box = p.box;
		doc.Key(Qt::Key_W, Qt::ControlModifier);
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!box);
		QVERIFY(!p.focus->GetCmdParent());
	}

	void doubleClickOpensPackage()
	{
		Doc doc = NewDoc();
		const string name = doc.name;
		sSaveAnswers = { close_Save };
		doc.w->HandleCommand(gui_Close);
		QTRY_VERIFY(!doc.IsOpen());
		QVERIFY(ImplOf(mStart)->isVisible());
		vector<GUI_Table *> tables;
		Collect(mStart, tables);
		QPoint cell;
		for (GUI_Table * t : tables)
			if (WED_PackageListAdapter * p = dynamic_cast<WED_PackageListAdapter *>(GeometryOf(*t)))
				for (int y = 0; y < p->GetRowCount(); ++y)
				for (int x = 0; x < p->GetColCount(); ++x)
				{
					GUI_CellContent c;
					p->GetCellContent(x, y, c);
					if (c.text_val != name) continue;
					t->RevealCell(x, y);
					int b[4];
					t->CalcCellBounds(1, y, b);					// its kind: a second click on the name starts to edit it
					cell = FromGUI(mStart, (b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
				}
		QVERIFY(!cell.isNull());
		QWindow * win = ImplOf(mStart)->windowHandle();
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, cell);
		QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, cell);
		QTest::qWait(50);
		QVERIFY(!doc.IsOpen());
		QTest::mouseDClick(win, Qt::LeftButton, Qt::NoModifier, cell, 10);
		QTRY_VERIFY(doc.IsOpen());
	}

	void closeDuringPopup()
	{
		for (int way = 0; way < 1 + IBM; ++way)
		{
			sSavePrompts = 0;
			Doc doc = NewDoc();
			FILL(doc);
			doc.Select("Taxi");
			QTest::qWait(50);
			QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_Enum && c.can_edit; });
			QVERIFY(!cell.isNull());
			QPointer<QWindow> win = doc.Window();
			bool popup = false, open = false;
			KeepPopup keep;
			QTimer steps;								// counts only while the popup is open, however late that is
			int step = 0;
			connect(&steps, &QTimer::timeout, [&, win, way]
			{
				QWidget * p = QApplication::activePopupWidget();
				if (!p && step == 0 && win) QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, cell);		// this opens it
				if (!p) return;
				++step;
				if (step == 4)
				{
					popup = true;
					if (way == 0) QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(win);
#if IBM
					else PostMessageW((HWND) win->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
				}
				if (step == 8)
				{
					open = doc.IsOpen();
					keep.Stop();
				}
				if (step >= 8) QTest::keyClick(p, Qt::Key_Escape);
			});
			connect(&steps, &QTimer::timeout, WakeLoops);
			steps.start(50);
			QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, cell);
			QTRY_VERIFY(step >= 8);
			QVERIFY(popup);
			QVERIFY(open);								// not while the popup's caller waits for it
			QTRY_VERIFY(!doc.IsOpen());
			QCOMPARE(sSavePrompts, 1);
			QTRY_VERIFY(!win);
			QVERIFY(!gApplication->IsDeferring());
		}
	}

	void closeDuringCellEdit()
	{
		// First that this does open the cell: Return accepts the text
		auto edit = [this](const Doc& doc)
		{
			doc.Select("Tower");
			QTest::qWait(50);
			QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
			QVERIFY(!cell.isNull());
			Click(doc, cell);
			doc.Key(Qt::Key_End);
			doc.Type("x");
		};
		Doc doc = NewDoc();
		FILL(doc);
		edit(doc);
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Towerx"));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Find("Tower"));

		// Windows closes without looking at the open cell, so its text isn't in the file
		edit(doc);
		QVERIFY(doc.Find("Tower"));
		sSaveAnswers = { close_Save };
		string file = doc.File();
		CloseBox(doc.w);
		QTRY_VERIFY(!doc.IsOpen());
		QCOMPARE(sSavePrompts, 1);
		string xml = ReadFile(file);
		QVERIFY(xml.find("name=\"Tower\"") != string::npos);
		QVERIFY(xml.find("Towerx") == string::npos);
	}

	void gatewayAndValidateWindowsClose_data()
	{
		QTest::addColumn<QString>("what");
		QTest::newRow("validate") << "validate";
#if HAS_GATEWAY
		QTest::newRow("gateway import") << "gateway";
		QTest::newRow("gateway export") << "export";
		QTest::newRow("metadata") << "metadata";
#endif
		QTest::newRow("form") << "form";				// Gateway export and metadata
	}

	void gatewayAndValidateWindowsClose()
	{
		QFETCH(QString, what);
		Doc doc = NewDoc();
		FILL(doc);
		vector<XWinQtImpl *> before = Windows();
		if (what == "validate")
			doc.Key(Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
#if HAS_GATEWAY
		else if (what == "gateway")
			WED_DoImportFromGateway(doc.d, doc.w->GetMapPane(), nullptr);
		else if (what == "export" || what == "metadata")
		{
			WED_Airport * apt = WED_GetCurrentAirport(doc.d);
			apt->StartOperation("Select");
			WED_GetSelect(doc.d)->Select(apt);
			apt->CommitOperation();
			if (what == "export")	WED_DoExportToGateway(doc.d);
			else					WED_DoUpdateMetadata(doc.d);
		}
#endif
		else
			new TestForm;
		QPointer<XWinQtImpl> im;
		for (XWinQtImpl * w : Windows())
			if (std::find(before.begin(), before.end(), w) == before.end()) im = w;
		QVERIFY(im);
		if (GUI_Timer * t = dynamic_cast<GUI_Timer *>(im->owner)) t->Stop();		// before it asks for the download
		QVERIFY(QTest::qWaitForWindowExposed(im->windowHandle()));
		QVERIFY(im->windowFlags() & Qt::WindowCloseButtonHint);
		CloseBox(im->owner);
		QTRY_VERIFY(!im);
		QVERIFY(doc.IsOpen());
	}

	void dialogEndsWithItsDocument_data()
	{
		QTest::addColumn<QString>("what");
#if HAS_GATEWAY
		QTest::newRow("gateway export") << "export";
		QTest::newRow("metadata") << "metadata";
#endif
	}
	void dialogEndsWithItsDocument()				// they keep a pointer to the airport
	{
		QFETCH(QString, what);
		Doc doc = NewDoc();
		FILL(doc);
#if HAS_GATEWAY
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
		vector<XWinQtImpl *> before = Windows();
		if (what == "export")	WED_DoExportToGateway(doc.d);
		else					WED_DoUpdateMetadata(doc.d);
		QPointer<XWinQtImpl> im;
		for (XWinQtImpl * w : Windows())
			if (std::find(before.begin(), before.end(), w) == before.end()) im = w;
		QVERIFY(im);
		dynamic_cast<GUI_Timer *>(im->owner)->Stop();		// before it asks for the download
		QVERIFY(QTest::qWaitForWindowExposed(im->windowHandle()));
		doc.d->Save();										// its messages leave the dialog alone
		QTest::qWait(100);
		QVERIFY(im);
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!im);
#endif
	}

	void copyPasteInModalDialog()
	{
		TestForm * form = new TestForm;
		QWindow * win = ImplOf(form)->windowHandle();
		QVERIFY(QTest::qWaitForWindowActive(win));
		QTRY_VERIFY(ImplOf(form)->ready && ImplOf(form)->sent_active);
		QTest::keyClick(win, Qt::Key_Tab);
		for (char c : { 'a', 'b', 'c' }) QTest::keyClick(win, c);
		QCOMPARE(form->GetField(1), string("abc"));
		QTest::keyClick(win, Qt::Key_Home);
		QTest::keyClick(win, 'x');
		QTest::keyClick(win, Qt::Key_End);
		QTest::keyClick(win, 'y');
		QCOMPARE(form->GetField(1), string("xabcy"));
		QTest::keyClick(win, Qt::Key_A, Qt::ControlModifier);
		QTest::keyClick(win, Qt::Key_C, Qt::ControlModifier);
		QTest::keyClick(win, Qt::Key_End);
		QTest::keyClick(win, Qt::Key_V, Qt::ControlModifier);
		QCOMPARE(form->GetField(1), string("xabcyxabcy"));
		form->AsyncDestroy();
	}

	void libraryPicksTool()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		QCOMPARE(lib.packs->currentText(), QString("Laminar Library"));
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));
		lib.Toggle("Library");
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));		// TestLib isn't Laminar's
		lib.packs->setCurrentText("All Libraries");
		lib.Toggle("Library");
		lib.Toggle("test");
		lib.Toggle("a");
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library", "test", "a", "one.obj", "two.obj", "b" }));

		WED_MapPane * pane = doc.w->GetMapPane();
		const string before = doc.Content();
		const int dirty = doc.d->GetArchive()->IsDirty();
		QVERIFY(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()) != "Objects");
		lib.Pick("one.obj");
		QVERIFY(lib.IsSelected("one.obj") && !lib.IsSelected("a"));
		WED_MapToolNew * tool = pane->GetNthTool(pane->GetCurrentTool());
		QCOMPARE(string(tool->GetToolName()), string("Objects"));
		PropertyVal_t v;
		tool->GetNthProperty(tool->FindProperty("Object"), v);
		QCOMPARE(v.string_val, string("test/a/one.obj"));
		QVERIFY(doc.Content() == before);
		QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);

		// The next letter is for the map
		doc.Type("v");
		QCOMPARE(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()), string("Vertex"));
	}

	void libraryOpensAndClosesFolders()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.Toggle("Library");
		lib.Toggle("test");
		const QStringList closed({ "Local", "Library", "test", "a", "b" }), open({ "Local", "Library", "test", "a", "one.obj", "two.obj", "b" });
		QCOMPARE(lib.Rows(), closed);
		lib.Pick("a");
		for (Qt::KeyboardModifiers m : { Qt::NoModifier, Qt::AltModifier })
		{
			QTest::keyClick(lib.list, Qt::Key_Left, m);				// closed already
			QCOMPARE(lib.Rows(), closed);
			for (int n = 0; n < 2; ++n)
			{
				QTest::keyClick(lib.list, Qt::Key_Right, m);
				QCOMPARE(lib.Rows(), open);
			}
			QTest::keyClick(lib.list, Qt::Key_Left, m);
			QCOMPARE(lib.Rows(), closed);
			QVERIFY(lib.IsSelected("a"));
		}
		lib.Toggle("a", Qt::AltModifier);
		QCOMPARE(lib.Rows(), open);
		lib.Toggle("a", Qt::AltModifier);
		QCOMPARE(lib.Rows(), closed);

		lib.Toggle("a");
		lib.Pick("one.obj");
		QTest::keyClick(lib.list, Qt::Key_Left);
		QCOMPARE(lib.Rows(), open);
		QVERIFY(lib.IsSelected("one.obj"));
	}

	void libraryFilter()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		Library::Click(lib.field, lib.field->rect().center());
		QTRY_VERIFY(lib.field->hasFocus());
		doc.Type("three");
		QCOMPARE(lib.field->text(), QString("three"));
		QCOMPARE(lib.Rows(), QStringList({ "Library", "test", "b", "three.fac" }));		// as in the old list
		lib.packs->setCurrentText("Laminar Library");
		QCOMPARE(lib.Rows(), QStringList());
		lib.packs->setCurrentText("TestLib");
		QCOMPARE(lib.Rows().size(), 4);
		for (int n = 0; n < 5; ++n) doc.Key(Qt::Key_Backspace);
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));
	}

	void libraryShowsTips()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.field->setText("one");
		auto tip = [&](const char * name)
		{
			const QPoint p = lib.Cell(name).center();
			QHelpEvent e(QEvent::ToolTip, p, lib.list->viewport()->mapToGlobal(p));
			QCoreApplication::sendEvent(lib.list->viewport(), &e);
		};
		tip("one.obj");
		QTRY_VERIFY(QToolTip::isVisible());
		QCOMPARE(QToolTip::text().replace('\\', '/'), QString("TestLib/one.obj"));
		tip("a");
		QTRY_VERIFY(!QToolTip::isVisible());
	}

	void libraryFitsColumnToIcons()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.field->setText("one");
		QVERIFY(lib.list->columnWidth(1) <= 1);
		lib.field->setText("three");
		QVERIFY(lib.list->model()->index(lib.Rows().indexOf("three.fac"), 1).data(Qt::DecorationRole).toString() == "variants.png");
		const int width = lib.list->columnWidth(1);
		QVERIFY(width >= 13 && width < 30);						// the picture is 10 wide
		lib.Pick("three.fac");
		QCOMPARE(lib.list->columnWidth(1), width);
		lib.field->clear();
		QVERIFY(lib.list->columnWidth(1) <= 1);
		lib.Toggle("Library");
		lib.Toggle("test");
		QVERIFY(lib.list->columnWidth(1) <= 1);
		lib.Toggle("b");
		QCOMPARE(lib.list->columnWidth(1), width);
	}

	void previewClickMarksRow()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.Toggle("Library");
		lib.Toggle("test");
		lib.Toggle("a");
		lib.Pick("a");
		WED_LibraryPreviewPane * preview = FindPane<WED_LibraryPreviewPane>(doc.w);
		QVERIFY(preview);
		int b[4];
		preview->GetBounds(b);
		QCOMPARE(b[2] - b[0], 200);
		bool told = false;
		auto listening = connect(lib.list->model(), &QAbstractItemModel::dataChanged, [&] { told |= lib.IsSelected("one.obj"); });
		auto picture = [&](const char * name) { return lib.list->viewport()->grab(lib.Cell(name)).toImage(); };
		const QImage one = picture("one.obj"), two = picture("two.obj");
		QTest::qWait(50);
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At((b[0] + b[2]) / 2, b[1] + (b[3] - b[1]) * 3 / 4));		// the upper one
		QVERIFY(told);
		QVERIFY(lib.IsSelected("one.obj"));
		QVERIFY(picture("one.obj") != one);
		QVERIFY(picture("two.obj") == two);
		disconnect(listening);
	}

	// Wherever in the panel: a name is saved in one step, a line choice is cancelled
	void clickInLibraryEndsEdit_data()
	{
		QTest::addColumn<QString>("where");
		for (const char * w : { "row", "below the rows", "scroll bar", "search", "libraries", "margin", "title", "strip", "strip, floating" })
			QTest::newRow(w) << w;
	}
	void clickInLibraryEndsEdit()
	{
		QFETCH(QString, where);
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		if (where == "scroll bar")
		{
			lib.packs->setCurrentText("All Libraries");
			lib.dock->setFixedHeight(180);					// so that it needs one
			lib.field->setText(".");
			lib.field->window()->repaint();
			QTRY_VERIFY(lib.list->verticalScrollBar()->isVisible());
		}
		auto click = [&]
		{
			QWidget * box = lib.dock->widget();
			if (where == "row")						lib.Pick("Library");
			else if (where == "below the rows")		Library::Click(lib.list->viewport(), lib.list->viewport()->rect().center());
			else if (where == "scroll bar")			Library::Click(lib.list->verticalScrollBar(), lib.list->verticalScrollBar()->rect().center());
			else if (where == "search")				Library::Click(lib.field, lib.field->rect().center());
			else if (where == "libraries")
			{
				KeepPopup keep;
				Library::Click(lib.packs, lib.packs->rect().center());
				keep.Stop();
				lib.packs->hidePopup();
			}
			else if (where == "margin")				Library::Click(box, QPoint(1, 1));
			else if (where.startsWith("strip"))
			{
				const bool shown = lib.dock->isVisible();
				QVERIFY(lib.ClickStrip());
				QCOMPARE(lib.dock->isVisible(), !shown);
			}
			else									Library::Click(lib.dock, QPoint(lib.dock->width() / 3, box->y() / 2));
		};
		if (where == "margin") QVERIFY(!lib.dock->widget()->childAt(1, 1));
		if (where == "strip, floating")							// no pane gets another size
		{
			lib.Place("floating");
			QVERIFY(QTest::qWaitForWindowExposed(lib.dock->windowHandle()));
			Front(doc);
		}

		doc.Select("Taxi");
		QTest::qWait(50);
		string before = doc.Content();
		EditName(doc, "Taxi");
		doc.Type("X");
		QVERIFY(doc.Content() == before);
		click();
		QVERIFY(doc.Find("X") && !doc.Find("Taxi"));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);

		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		node->StartOperation("Select");
		WED_GetSelect(doc.d)->Clear();
		WED_GetSelect(doc.d)->Select(node);
		node->CommitOperation();
		QTest::qWait(50);
		before = doc.Content();
		QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_LineEnumSet; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		QVERIFY(FindEditor<WED_Line_Selector>(doc));
		doc.Key(Qt::Key_Down);
		click();
		QVERIFY(!FindEditor<WED_Line_Selector>(doc));
		QVERIFY(doc.Content() == before);
	}

	void stripLeavesKeysToMap_data()
	{
		QTest::addColumn<QString>("place");
		QTest::addColumn<QString>("focus");
		for (const char * place : { "left", "right", "floating" })
			for (const char * focus : { "map", "list", "search" })
				QTest::addRow("%s, %s", place, focus) << place << focus;
	}
	void stripLeavesKeysToMap()
	{
		QFETCH(QString, place);
		QFETCH(QString, focus);
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.Place(place);
		if (place == "floating") QVERIFY(QTest::qWaitForWindowExposed(lib.dock->windowHandle()));
		if (focus != "map")
		{
			if (place == "floating")
			{
				lib.dock->activateWindow();
				QVERIFY(QTest::qWaitForWindowActive(lib.dock));
			}
			QWidget * w = focus == "list" ? (QWidget *) lib.list : lib.field;
			w->setFocus();
			QTRY_VERIFY(w->hasFocus());
			QVERIFY(!doc.w->IsFocused());
		}
		auto tool = [&] { WED_MapPane * m = doc.w->GetMapPane(); return string(m->GetNthTool(m->GetCurrentTool())->GetToolName()); };
		for (bool shown : { false, true, false })
		{
			if (place == "floating") Front(doc);					// as a real click does
			QVERIFY(lib.ClickStrip());
			QCOMPARE(lib.dock->isVisible(), shown);
			if (place == "floating" && shown)						// the system decides who has the focus now
			{
				QVERIFY(QTest::qWaitForWindowExposed(lib.dock->windowHandle()));
				continue;
			}
			QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());
			QVERIFY(doc.w->IsFocused());
			doc.Type("v");
			QCOMPARE(tool(), string("Vertex"));
			doc.Type("m");
			QCOMPARE(tool(), string("Marquee"));
		}
		QCOMPARE(lib.field->text(), QString());
	}

	void libraryKeepsKeysFromScenery()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);						// so that an undo would show
		doc.Select("Taxi");
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.Type("m");
		const int tool = pane->GetCurrentTool();
		QCOMPARE(string(pane->GetNthTool(tool)->GetToolName()), string("Marquee"));
		const string before = doc.Content();
		Library::Click(lib.field, lib.field->rect().center());
		doc.Type("ov");
		doc.Key(Qt::Key_Delete);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(doc.Content() == before);
		QCOMPARE(pane->GetCurrentTool(), tool);

		// While the list of libraries is open, nothing gets to the document
		KeepPopup keep;
		Library::Click(lib.packs, lib.packs->rect().center());
		QTRY_VERIFY(QApplication::activePopupWidget());
		QWidget * popup = QApplication::activePopupWidget();
		QTest::keyClick(popup->windowHandle(), Qt::Key_Z, Qt::ControlModifier);
		QTest::keyClick(popup->windowHandle(), Qt::Key_V);
		QTest::keyClick(popup->windowHandle(), Qt::Key_Delete);
		QVERIFY(doc.Content() == before);
		QCOMPARE(pane->GetCurrentTool(), tool);
		keep.Stop();
		QTest::keyClick(popup->windowHandle(), Qt::Key_Home);
		QTest::keyClick(popup->windowHandle(), Qt::Key_Down);
		QTest::keyClick(popup->windowHandle(), Qt::Key_Down);
		QTest::keyClick(popup->windowHandle(), Qt::Key_Return);
		QTRY_VERIFY(!QApplication::activePopupWidget());
		QCOMPARE(lib.packs->currentText(), QString("All Libraries"));

		// After it, they do: the box doesn't keep the focus, or a letter would choose another library
		QTest::qWait(QApplication::keyboardInputInterval() + 100);			// else Qt adds the letter to those typed in the popup
		doc.Type("t");
		QCOMPARE(lib.packs->currentText(), QString("All Libraries"));
		doc.Type("v");
		QCOMPARE(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()), string("Vertex"));
		doc.Key(Qt::Key_Delete);
		QVERIFY(!doc.Find("Taxi"));
	}

	void floatingLibraryPassesKeys()				// it can become active just after a document has opened
	{
		Doc doc = NewDoc();
		FILL(doc);
		Library(doc).Place("floating");
		CloseAll();
		doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		Library lib(doc);
		QVERIFY(lib.dock->isFloating());
		lib.dock->activateWindow();
		QVERIFY(QTest::qWaitForWindowActive(lib.dock));
		WED_MapPane * pane = doc.w->GetMapPane();
		QTest::keyClick(lib.dock->windowHandle(), Qt::Key_M);
		QCOMPARE(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()), string("Marquee"));
		QTest::keyClick(lib.dock->windowHandle(), Qt::Key_Delete);
		QVERIFY(!doc.Find("Taxi"));
		QTest::keyClick(lib.dock->windowHandle(), Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(doc.Find("Taxi"));
	}

	void closeWithPanelFocused_data()
	{
		QTest::addColumn<QString>("focus");
		QTest::addColumn<QString>("place");
		QTest::addColumn<QString>("how");
		QTest::newRow("search, close box") << "search" << "left" << "box";
		QTest::newRow("search, shortcut") << "search" << "left" << "shortcut";
		QTest::newRow("list, shortcut") << "list" << "left" << "shortcut";
		QTest::newRow("libraries, shortcut") << "libraries" << "left" << "shortcut";
		QTest::newRow("list, mouse button down") << "list" << "left" << "pressed";
		QTest::newRow("floating, search") << "search" << "floating" << "document";
		QTest::newRow("floating, list, mouse button down") << "list" << "floating" << "pressed";
		QTest::newRow("closed") << "none" << "closed" << "box";
	}
	void closeWithPanelFocused()
	{
		QFETCH(QString, focus);
		QFETCH(QString, place);
		QFETCH(QString, how);
		Doc other = NewDoc(), doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.Toggle("Library");
		lib.Place(place);
		if (place == "floating")
		{
			QVERIFY(QTest::qWaitForWindowExposed(lib.dock->windowHandle()));
			lib.dock->activateWindow();
			QVERIFY(QTest::qWaitForWindowActive(lib.dock));
		}
		QWidget * w = focus == "search" ? (QWidget *) lib.field : focus == "list" ? (QWidget *) lib.list : focus == "libraries" ? lib.packs : nullptr;
		if (w)
		{
			w->setFocus(Qt::TabFocusReason);
			QTRY_VERIFY(w->hasFocus());
		}
		if (how == "pressed") QTest::mousePress(lib.list->viewport(), Qt::LeftButton, Qt::NoModifier, lib.Cell("Library").center());
		QPointer<QWidget> dock(lib.dock);
		QPointer<GUI_TableModel> model(dynamic_cast<GUI_TableModel *>(lib.list->model()));
		QVERIFY(model && model->Provider());
		if (how == "box")				CloseBox(doc.w);
		else if (how == "shortcut")		doc.Key(Qt::Key_W, Qt::ControlModifier);
		else
		{
			doc.d->TryClose();
			QVERIFY(!model || !model->Provider());				// the widgets are still there, the list's data isn't
		}
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!dock);
		gPackageMgr->Rescan(true);							// msg_LibraryChanged
		QTest::qWait(50);

		// The other document has its own list
		QVERIFY(other.IsOpen());
		Front(other);
		Library left(other);
		left.packs->setCurrentText("All Libraries");
		left.Toggle("Library");
		QCOMPARE(left.Rows(), QStringList({ "Local", "Library", "test" }));
	}

	void libraryFollowsPackages_data()
	{
		QTest::addColumn<QString>("place");
		QTest::newRow("shown") << "left";
		QTest::newRow("closed") << "closed";
	}
	void libraryFollowsPackages()							// their numbers change with every new one
	{
		QFETCH(QString, place);
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.Place(place);
		lib.packs->setCurrentText("TestLib");
		lib.field->setText("obj");
		const QStringList rows({ "Library", "test", "a", "one.obj", "two.obj" });
		QCOMPARE(lib.Rows(), rows);
		QDir dir(QString::fromStdString(gPackageMgr->ComputePath("TestLib", "")));
		QVERIFY(dir.cdUp());
		QVERIFY(dir.mkpath("AAA") && QFile::copy(dir.filePath("TestLib/library.txt"), dir.filePath("AAA/library.txt")));
		gPackageMgr->Rescan(true);
		QVERIFY(lib.packs->findText("AAA") >= 0);
		QCOMPARE(lib.packs->currentText(), QString("TestLib"));
		QCOMPARE(lib.Rows(), rows);
		lib.packs->setCurrentText("AAA");
		QVERIFY(QDir(dir.filePath("AAA")).removeRecursively());
		gPackageMgr->Rescan(true);
		QCOMPARE(lib.packs->findText("AAA"), -1);
		QCOMPARE(lib.packs->currentText(), QString("Laminar Library"));
		QCOMPARE(lib.Rows(), QStringList());
		QCOMPARE(lib.field->text(), QString("obj"));
	}

	void libraryLayoutIsPerUser()
	{
		Doc doc = NewDoc();
		Library first(doc);
		QVERIFY(first.IsThere());
		QCOMPARE(first.Side(), Qt::LeftDockWidgetArea);
		first.Place("right");
		CloseAll();
		const string layout = GUI_GetPrefString("qt", "document_panels", "");
		QVERIFY(!layout.empty());

		// The file of the prefs. The end of a layout can have any of these.
		QTemporaryDir scratch;
		const string file = scratch.filePath("test.prefs").toStdString();
		GUI_SetPrefString("qt", "test", "a+b/c==");
		GUI_Prefs_SetFileOverride(file.c_str());
		GUI_Prefs_Write("WED");
		GUI_SetPrefString("qt", "document_panels", "");
		GUI_SetPrefString("qt", "test", "");
		GUI_Prefs_Read("WED");
		QCOMPARE(string(GUI_GetPrefString("qt", "document_panels", "")), layout);
		QCOMPARE(string(GUI_GetPrefString("qt", "test", "")), string("a+b/c=="));
		GUI_Prefs_SetFileOverride(sPrefsFile.c_str());

		doc = NewDoc();
		Library second(doc);
		QCOMPARE(second.Side(), Qt::RightDockWidgetArea);
		QVERIFY(second.dock->isVisible());
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QCOMPARE(second.Side(), Qt::LeftDockWidgetArea);

		// The position of the property panes stays with the panel closed or floating, and restoring brings everything back
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		auto right_side = [&] { return ImplOf(doc.w)->size[0] - split->GetSplitPoint(); };
		const int restored = right_side(), left = second.dock->width();
		int client[2];
		doc.w->GetClientSize(client, client + 1);
		QVERIFY(abs(restored - client[0] / 3) <= 1);
		for (const char * where : { "closed", "floating", "right" })
		{
			second.Place(where);
			QTRY_VERIFY(abs(right_side() - restored) <= 1);
			doc.w->DispatchHandleCommand(wed_RestorePanes);
			QVERIFY(second.dock->isVisible() && !second.dock->isFloating());
			QCOMPARE(second.Side(), Qt::LeftDockWidgetArea);
			QCOMPARE(second.dock->width(), left);
			QCOMPARE(right_side(), restored);
		}

		// One that can't be read
		CloseAll();
		GUI_SetPrefString("qt", "document_panels", "no layout");
		doc = NewDoc();
		Library third(doc);
		QCOMPARE(third.Side(), Qt::LeftDockWidgetArea);
		QVERIFY(third.dock->isVisible());
	}

	// Else a slow window manager still gives it other sizes after that, and a wide panel ends up narrow
	void documentAppearsAtItsSize()
	{
		Doc doc = NewDoc();
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/width", "1500" }, { "window/height", "800" }, { "window/main_split", "300" }, { "window/main_split2", "1000" } });
		struct Shows : QObject {
			QStringList	log;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				XWinQtImpl * im = e->type() == QEvent::Show ? dynamic_cast<XWinQtImpl *>(o) : nullptr;
				if (im) log << QString("%1%2").arg(im->width()).arg(im->isMaximized() ? ", maximized" : "");
				return false;
			}
		} shows;
		qApp->installEventFilter(&shows);
		Open(doc);
		QCOMPARE(shows.log, QStringList("1500"));
		const int width = doc.d->ReadIntPref("window/width", 0, IDocPrefs::pref_type_global);
		doc.d->WriteIntPref("window/width", 0, IDocPrefs::pref_type_global);		// as in a new WED
		shows.log.clear();
		Doc fresh = NewDoc();
		fresh.d->WriteIntPref("window/width", width, IDocPrefs::pref_type_global);
		QCOMPARE(shows.log.size(), 1);
		QVERIFY(shows.log[0].endsWith("maximized"));
		QTRY_VERIFY(ImplOf(fresh.w)->isMaximized() && ImplOf(fresh.w)->width() >= ImplOf(fresh.w)->screen()->availableGeometry().width() - 2);
	}

	void libraryLayoutOfLargerWindow()
	{
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/width", "1500" }, { "window/height", "800" }, { "window/main_split", "300" }, { "window/main_split2", "1000" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		Library wide(doc);
		QVERIFY(wide.IsThere());
		ImplOf(doc.w)->resizeDocks({ wide.dock }, { 900 }, Qt::Horizontal);
		QTRY_COMPARE(wide.dock->width(), 900);
		CloseAll();
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTRY_COMPARE(Library(doc).dock->width(), 900);		// though a window starts smaller
		CloseAll();
		SetPrefs(file, { { "window/width", "700" }, { "window/height", "400" }, { "window/main_split", "150" }, { "window/main_split2", "450" },
						 { "window/x_loc", "100" }, { "window/y_loc", APL ? "600" : "100" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(300);
		int client[2], b[4];
		doc.w->GetClientSize(client, client + 1);
		QCOMPARE(client[0], 700);
		doc.w->GetMapPane()->GetBounds(b);
		QVERIFY2(b[2] - b[0] >= 100, qPrintable(QString("the map is %1 wide").arg(b[2] - b[0])));
	}

	void oldWindowPrefsStay_data()
	{
		QTest::addColumn<QString>("panel");
		QTest::addColumn<QStringList>("stored");			// x, y, width, height, and the splitters
		const QStringList usual({ "200", APL ? "700" : "150", "700", "400", "150", "450", "200", "133" }),
			large({ "40", APL ? "700" : "30", "9000", "5000", "4000", "5000", "2500", "1666" }), wide({ "40", APL ? "900" : "30", "1300", "800", "260", "867", "400", "266" });
		for (const char * p : { "left", "right", "bottom", "closed", "floating" })
		{
			QTest::addRow("%s", p) << p << usual;
			QTest::addRow("%s, wide", p) << p << wide;
			QTest::addRow("%s, larger than the screen", p) << p << large;
			QTest::addRow("%s, hardly any map and list", p) << p << QStringList({ "40", APL ? "900" : "30", "1310", "800", "860", "867", "400", "795" });
		}
	}
	void oldWindowPrefsStay()
	{
		QFETCH(QString, panel);
		QFETCH(QStringList, stored);
		const char * keys[] = { "window/x_loc", "window/y_loc", "window/width", "window/height",
								"window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
		Doc doc = NewDoc();
		FILL(doc);
		QVERIFY(Library(doc).IsThere());
		const string file = doc.File();
		Library(doc).Place(panel);
		doc.d->Save();
		CloseAll();
		map<string, string> prefs;
		for (int n = 0; n < 8; ++n) prefs[keys[n]] = stored[n].toStdString();
		SetPrefs(file, prefs);
		auto saved = [&]
		{
			doc.d->Save();
			QStringList now;
			string xml = ReadFile(file);
			for (const char * k : keys) now << QString::fromStdString(Attribute(xml, k));
			return now;
		};
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		Library lib(doc);
		QCOMPARE(lib.dock->isVisible(), panel != "closed");
		QCOMPARE(lib.dock->isFloating(), panel == "floating");
		QCOMPARE(saved(), stored);							// at once
		QTest::qWait(300);									// a late answer of the system
		QCOMPARE(saved(), stored);

		// The panel moves the splitters, but not for the file
		QTest::qWait(1200);									// earlier the window still opens
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		doc.w->ShowAllPanels();
		const int before = split->GetSplitPoint();
		for (const char * where : { "closed", "back", "floating", "back", "right", "bottom", "back" })
		{
			if (!strcmp(where, "back"))	doc.w->ShowAllPanels();
			else						lib.Place(where);
			QTest::qWait(30);
			QCOMPARE(saved(), stored);
		}
		QCOMPARE(split->GetSplitPoint(), before);
		if (stored[2] != "1300") return;

		// The same once the user has resized the window: the property panes keep their width
		ImplOf(doc.w)->resize(1200, ImplOf(doc.w)->height() - 40);
		QTRY_COMPARE(ImplOf(doc.w)->width(), 1200);
		QTest::qWait(300);
		const int right = ImplOf(doc.w)->size[0] - split->GetSplitPoint();
		for (int n = 0; n < 2; ++n)
			for (const char * where : { "closed", "back", "floating", "back", "right", "back" })
			{
				if (!strcmp(where, "back"))	doc.w->ShowAllPanels();
				else						lib.Place(where);
				QTRY_COMPARE(ImplOf(doc.w)->size[0] - split->GetSplitPoint(), right);
				QStringList now = saved();
				QCOMPARE(now[2], QString("1200"));
				QCOMPARE(now[5].toInt(), 1200 - right);
				QCOMPARE(now[4], stored[4]);
				QCOMPARE(now[7], stored[7]);
			}
	}

	void splittersFitAfterResize_data()
	{
		QTest::addColumn<QStringList>("stored");			// width, height, and the splitters
		QTest::addColumn<QSize>("resized");					// invalid: stays
		QTest::addColumn<int>("drag");						// of the splitter beside the properties, to the left
		QTest::addColumn<QStringList>("expected");			// the splitters of older versions. Empty: as stored
		QTest::newRow("narrower") << QStringList({ "1800", "900", "600", "1200", "450", "300" }) << QSize(1000, 900) << 0 << QStringList();
		QTest::newRow("much smaller") << QStringList({ "1800", "900", "800", "1400", "450", "700" }) << QSize(900, 500) << 0 << QStringList();
		QTest::newRow("lower") << QStringList({ "1300", "900", "260", "867", "450", "850" }) << QSize(1300, 500) << 0 << QStringList({ "260", "-50" });			// from the top
		QTest::newRow("still fits") << QStringList({ "1800", "900", "300", "1200", "450", "300" }) << QSize(1500, 800) << 0 << QStringList({ "300", "300" });
		QTest::newRow("dragged") << QStringList({ "1800", "900", "900", "1200", "450", "300" }) << QSize() << 400 << QStringList();
		QTest::newRow("contradictory") << QStringList({ "1000", "900", "600", "550", "450", "300" }) << QSize() << 0 << QStringList({ "450", "300" });
	}
	void splittersFitAfterResize()
	{
		QFETCH(QStringList, stored);
		QFETCH(QSize, resized);
		QFETCH(int, drag);
		QFETCH(QStringList, expected);
		const char * keys[] = { "window/width", "window/height", "window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		GUI_SetPrefString("qt", "document_panels", "");
		map<string, string> prefs = { { "window/x_loc", "40" }, { "window/y_loc", APL ? "950" : "30" } };
		for (int n = 0; n < 6; ++n) prefs[keys[n]] = stored[n].toStdString();
		SetPrefs(file, prefs);
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(1500);									// earlier it would count as the system's doing
		auto right = [&] { return ImplOf(doc.w)->size[0] - FindPane<GUI_Splitter>(doc.w)->GetSplitPoint(); };
		if (resized.isValid())
		{
			ImplOf(doc.w)->resize(resized);
			QTRY_COMPARE(ImplOf(doc.w)->width(), resized.width());
			QTest::qWait(300);
		}
		if (drag)
		{
			const int x = ImplOf(doc.w)->size[0] - right() + 4, y = ImplOf(doc.w)->size[1] / 4;
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x, y));
			for (int d = 20; d <= drag; d += 20) QTest::mouseMove(doc.Window(), doc.At(x - d, y));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x - drag, y));
		}
		const int shown = right();
		int b[4];
		doc.w->GetMapPane()->GetBounds(b);
		QVERIFY2(b[2] - b[0] >= 80, qPrintable(QString("the map is %1 wide").arg(b[2] - b[0])));
		int now[6];
		auto save = [&]
		{
			doc.d->Save();
			const string xml = ReadFile(file);
			for (int n = 0; n < 6; ++n) now[n] = atoi(Attribute(xml, keys[n]).c_str());
		};
		for (int n = 0; n < 2; ++n)
		{
			save();
			QVERIFY(now[2] >= 0 && now[3] - now[2] >= 100 && now[3] < now[0]);
			QVERIFY(now[5] >= 0 && now[5] < now[1]);
			if (!expected.isEmpty())
			{
				QCOMPARE(now[2], expected[0].toInt());
				const int prev = expected[1].toInt();
				QCOMPARE(now[5], prev < 0 ? now[1] + prev : prev);		// the menu bar takes part of the height
			}
			CloseAll();
			Open(doc);
			QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
			QTest::qWait(300);
			QVERIFY2(abs(right() - shown) <= 1, qPrintable(QString("%1 instead of %2").arg(right()).arg(shown)));
		}
		save();
		if (!resized.isValid() && !drag) QCOMPARE(now[3], stored[3].toInt());
	}

	void splittersComeBack_data()
	{
		QTest::addColumn<QString>("panel");
		QTest::addColumn<QStringList>("stored");			// width, height, and the splitters
		QTest::addColumn<QSize>("by");						// how much smaller the window gets
		QTest::addColumn<QString>("then");					// what happens while it is small
		QTest::addColumn<int>("drag");						// of the splitter beside the properties, to the left
		const QStringList usual({ "1800", "900", "300", "1200", "450", "300" }), large({ "9000", "5000", "4000", "5000", "2500", "1666" }),
			strip({ "1800", "900", "300", "1750", "450", "300" });
		for (const char * p : { "closed", "left", "floating" })
		{
			for (int w : { 1300, 1100, 850 }) QTest::addRow("%s, %d", p, w) << p << usual << QSize(1800 - w, 0) << "" << 0;
			QTest::addRow("%s, lower", p) << p << usual << QSize(0, 400) << "" << 0;
			QTest::addRow("%s, larger than the screen", p) << p << large << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, wider than the screen", p) << p << QStringList({ "9000", "900", "300", "600", "450", "300" }) << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, half as wide", p) << p << QStringList({ "4000", "900", "100", "150", "450", "300" }) << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, 850, dragged", p) << p << usual << QSize(950, 0) << "" << -40;
		}
		QTest::newRow("left, 850, dragged wider") << "left" << usual << QSize(950, 0) << "" << 20;
		QTest::newRow("closed, 1100, dragged") << "closed" << usual << QSize(700, 0) << "" << 60;
		QTest::newRow("larger than the screen, dragged") << "closed" << large << QSize(100, 100) << "" << 300;
		QTest::newRow("docked and closed") << "closed" << usual << QSize(700, 0) << "dock" << 0;
		QTest::newRow("opened by the mouse") << "closed" << strip << QSize(300, 0) << "hover" << 0;
	}
	void splittersComeBack()								// with the size of the window, except for one the user has dragged
	{
		QFETCH(QString, panel);
		QFETCH(QStringList, stored);
		QFETCH(QSize, by);
		QFETCH(QString, then);
		QFETCH(int, drag);
		const char * keys[] = { "window/x_loc", "window/y_loc", "window/width", "window/height",
								"window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
		stored = QStringList({ "40", APL ? "950" : "30" }) + stored;
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		FILL(doc);
		QVERIFY(Library(doc).IsThere());
		const string file = doc.File();
		Library(doc).Place(panel);
		doc.d->Save();
		CloseAll();
		map<string, string> prefs;
		for (int n = 0; n < 8; ++n) prefs[keys[n]] = stored[n].toStdString();
		SetPrefs(file, prefs);
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		Library lib(doc);
		QTest::qWait(1500);									// earlier it would count as the system's doing
		XWinQtImpl * im = ImplOf(doc.w);
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		auto right = [&] { return im->size[0] - split->GetSplitPoint(); };
		auto resize = [&](QSize to)
		{
			im->resize(to);
			QTRY_COMPARE(im->QWidget::size(), to);
			QTRY_COMPARE(QSize(im->size[0], im->size[1]), im->content->size());
			QTest::qWait(300);
		};
		auto saved = [&]
		{
			doc.d->Save();
			QStringList now;
			const string xml = ReadFile(file);
			for (const char * k : keys) now << QString::fromStdString(Attribute(xml, k));
			return now;
		};
		const QSize opened = im->QWidget::size();
		const int right_before = right();
		QCOMPARE(saved(), stored);

		if (then == "hover") doc.w->DispatchHandleCommand(wed_autoOpenPropPane);
		if (then == "hover") QVERIFY(right() > right_before + 100);
		if (then == "hover") QCOMPARE(saved(), stored);
		resize(opened - by);
		const int right_small = right();
		int b[4];
		doc.w->GetMapPane()->GetBounds(b);
		QVERIFY2(b[2] - b[0] >= 80, qPrintable(QString("the map is %1 wide").arg(b[2] - b[0])));
		QVERIFY(right_small <= right_before && right_small >= min(right_before, 200));
		if (stored[5] == "5000") QCOMPARE(right_small, right_before);
		if (then == "dock")
			for (int n = 0; n < 2; ++n)
			{
				const QStringList closed = saved();
				doc.w->ShowAllPanels();
				QTRY_VERIFY(right() < right_small);			// makes room for the map
				QCOMPARE(saved(), closed);
				lib.Place("closed");
				QTRY_COMPARE(right(), right_small);
			}
		int dragged = right_before;
		if (drag)
		{
			const int x = im->size[0] - right_small + 4, y = im->size[1] / 4;
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x, y));
			for (int d = 1; d <= 4; ++d) QTest::mouseMove(doc.Window(), doc.At(x - drag * d / 4, y));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x - drag, y));
			dragged = right();
			QVERIFY(abs(dragged - right_small - drag) <= 2);
			if (drag > 0 && right_small < right_before)		// there was no room for the width he wanted, and he wants more
				dragged = lround((double) dragged * right_before / right_small);
		}

		resize(opened);
		if (then == "hover") doc.w->DispatchHandleCommand(wed_autoClosePane);
		QCOMPARE(right(), dragged);
		QStringList now = saved();
		if (drag)
		{
			if (stored[2] == "1800") QCOMPARE(now[5].toInt(), 1800 - dragged);
			QVERIFY(now[5].toInt() < stored[5].toInt() == (dragged > right_before));
			now[4] = stored[4];
			now[5] = stored[5];
		}
		QCOMPARE(now, stored);
		if (drag)											// the next window shows the same
		{
			CloseAll();
			Open(doc);
			QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
			QTest::qWait(300);
			QCOMPARE(ImplOf(doc.w)->size[0] - FindPane<GUI_Splitter>(doc.w)->GetSplitPoint(), dragged);
		}
	}

	void hierarchySplitterStays()							// where the user has dragged it to
	{
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "40" }, { "window/y_loc", APL ? "950" : "30" }, { "window/width", "1300" }, { "window/height", "900" },
						 { "window/main_split", "260" }, { "window/main_split2", "867" }, { "window/prop_split", "450" }, { "window/prev_split", "300" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(1500);									// earlier it would count as the system's doing
		XWinQtImpl * im = ImplOf(doc.w);
		auto top = [&]										// of the hierarchy, the lower pane
		{
			int b[4];
			FindPane<GUI_Splitter>(FindPane<GUI_Splitter>(doc.w)->GetNthChild(1))->GetNthChild(0)->GetBounds(b);
			return b[3];
		};
		auto stored = [&] { doc.d->Save(); return atoi(Attribute(ReadFile(file), "window/prop_split").c_str()); };
		const int before = top();
		QCOMPARE(stored(), 450);
		const int x = im->size[0] - 100;
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x, before + 4));
		for (int d = 20; d <= 80; d += 20) QTest::mouseMove(doc.Window(), doc.At(x, before + 4 - d));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x, before - 76));
		const int dragged = top();
		QVERIFY(abs(before - 80 - dragged) <= 2);

		im->resize(im->width() - 100, im->height());
		QTRY_COMPARE(im->size[0], im->content->width());
		QTest::qWait(300);
		QCOMPARE(top(), dragged);
		Library(doc).Place("closed");
		QTest::qWait(100);
		QCOMPARE(top(), dragged);
		const int height = im->size[1];
		im->resize(im->width(), im->height() - 200);
		QTRY_COMPARE(im->content->height(), height - 200);
		QTest::qWait(300);
		im->resize(im->width(), im->height() + 200);
		QTRY_COMPARE(im->content->height(), height);
		QTest::qWait(300);
		QCOMPARE(top(), dragged);
		for (int n = 0; n < 2; ++n)
		{
			QVERIFY(abs(stored() - dragged) <= 1);
			CloseAll();
			Open(doc);
			im = ImplOf(doc.w);
			QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
			QTest::qWait(300);
			QVERIFY(abs(top() - dragged) <= 1);
		}
	}

	void offscreenPositionIsReachable()
	{
		Doc doc = NewDoc();
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "99999" }, { "window/y_loc", "99999" }, { "window/width", "900" }, { "window/height", "600" },
						 { "window/main_split", "150" }, { "window/main_split2", "550" } });
		Open(doc);
		QVERIFY(doc.w);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(200);
		if (!doc.w->HasKnownPosition()) QSKIP("the system places the window");
		XWinQtImpl * im = ImplOf(doc.w);
		QRect frame = im->frameGeometry();
		// The middle of the title bar: on Windows the edge of a maximized window is outside the screen
		QPoint title(frame.left() + 50, (frame.top() + im->geometry().top()) / 2);
		bool reachable = false;
		for (QScreen * s : QGuiApplication::screens())
		{
			QRect r = s->availableGeometry() & frame;
			if (r.width() >= 100 && r.height() >= 100 && s->availableGeometry().contains(title)) reachable = true;
		}
		QVERIFY2(reachable, qPrintable(QString("frame %1,%2 %3x%4, inside from y %5, maximized %6").arg(frame.x()).arg(frame.y())
									   .arg(frame.width()).arg(frame.height()).arg(im->geometry().top()).arg(im->isMaximized())));
	}

	void savedSizeStays()						// however often it is opened and saved
	{
		Doc doc = NewDoc();
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/width", "700" }, { "window/height", "400" }, { "window/main_split", "150" }, { "window/main_split2", "450" } });
		string before = ReadFile(file);
		Open(doc);
		QTest::qWait(300);
		QVERIFY(!doc.d->IsDirty());
		CloseAll();
		QVERIFY(ReadFile(file) == before);

		if (APL) SetPrefs(file, { { "window/x_loc", "100" }, { "window/y_loc", "500" } });		// y is that of the bottom edge
		for (int n = 0; n < 2; ++n)
		{
			Open(doc);
			doc.Select("Taxi");
			QTest::qWait(300);						// a late answer of the system
			doc.d->Save();
			CloseAll();
			string xml = ReadFile(file);
			QCOMPARE(Attribute(xml, "window/width"), string("700"));
			QCOMPARE(Attribute(xml, "window/height"), string("400"));
		}
	}

	void storedPlaceStays_data()
	{
		QTest::addColumn<QStringList>("place");			// x, y, width, height, splitters if not the usual ones
		QTest::newRow("on the screen") << QStringList { "200", APL ? "700" : "150", "700", "400" };
		QTest::newRow("at 0,0") << QStringList { "0", "0", "700", "400" };
		QTest::newRow("larger than the screen") << QStringList { "40", APL ? "700" : "30", "9000", "5000" };
		QTest::newRow("larger, with wide panes at the sides") << QStringList { "40", APL ? "700" : "30", "9000", "5000", "4000", "5000", "2500", "1666" };
		QTest::newRow("splitters of a wider window") << QStringList { "200", APL ? "700" : "150", "700", "400", "204", "1620", "585", "133" };
		QTest::newRow("half off the screen") << QStringList { "-300", APL ? "700" : "150", "700", "400" };
		QTest::newRow("off the screen") << QStringList { "99999", "99999", "700", "400" };
	}
	void storedPlaceStays()						// until the user moves or resizes the window
	{
		QFETCH(QStringList, place);
		const char * keys[] = { "window/x_loc", "window/y_loc", "window/width", "window/height",
								"window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
		// The hierarchy and the properties 250 wide. The first and the last splitter are those of older versions.
		int w = place[2].toInt(), h = place[3].toInt();
		if (place.size() == 4)
			place << "150" << QString::number(w - 250) << QString::number(h / 2) << QString::number(h / 3);
		Doc doc = NewDoc();
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		GUI_SetPrefString("qt", "document_panels", "");		// this window can have the size of the last test, with a narrower panel
		map<string, string> prefs;
		for (int n = 0; n < 8; ++n) prefs[keys[n]] = place[n].toStdString();
		SetPrefs(file, prefs);

		auto stored = [&]
		{
			QStringList now;
			string xml = ReadFile(file);
			for (const char * k : keys) now << QString::fromStdString(Attribute(xml, k));
			return now;
		};
		if (place[5].toInt() > w)					// of no use, so replaced
		{
			place[4] = QString::number(w / 5);
			place[5] = QString::number(w * 2 / 3);
			place[6] = QString::number(h / 2);
		}
		string before;
		int right_x = 0;							// where hierarchy and properties begin
		for (int n = 0; n < 4; ++n)
		{
			Open(doc);
			XWinQtImpl * im = ImplOf(doc.w);
			if (n == 1)								// X11 can report an older size first
			{
				int now[2] = { im->size[0], im->size[1] };
				doc.w->GLReshaped(500, 300);
				doc.w->GLReshaped(now[0], now[1]);
			}
			QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
			QTest::qWait(300);						// a late answer of the system
			QRect inside(im->geometry());
			QRect screen = QGuiApplication::primaryScreen()->virtualGeometry();
			QVERIFY2(inside.width() <= screen.width() && inside.height() <= screen.height(), QTest::toString(inside));
			if (doc.w->HasKnownPosition())
				QVERIFY2(screen.contains(inside), QTest::toString(inside));
			if (doc.w->HasKnownPosition() && !APL && place[0] == "200")
				QCOMPARE(im->pos(), QPoint(200, 150));
			vector<GUI_Table *> tables;
			Collect(doc.w, tables);
			int right = 0;
			right_x = im->size[0];
			for (GUI_Table * t : tables)
			{
				int b[4];
				t->GetBounds(b);
				QVERIFY2(b[2] - b[0] >= 60 && b[3] - b[1] >= 15, qPrintable(QString("a table is %1x%2 at %3,%4").arg(b[2] - b[0]).arg(b[3] - b[1]).arg(b[0]).arg(b[1])));
				if (b[0] < im->size[0] / 2 || b[3] - b[1] < 50) continue;
				++right;
				right_x = min(right_x, b[0]);
			}
			QVERIFY(right >= 2);					// hierarchy, properties and their headers
			doc.Select("Taxi");
			doc.d->Save();
			CloseAll();
			QCOMPARE(stored(), place);
			if (n)									// the order of the objects changes, and the visible area grows (with the 3D camera), both in native too
			{
				QStringList was = QString::fromStdString(before).split('\n'), is = QString::fromStdString(ReadFile(file)).split('\n');
				for (QStringList * l : { &is, &was })
				{
					l->erase(std::remove_if(l->begin(), l->end(), [](const QString& x)
						{ return x.contains(QRegularExpression("\"map/(west|south|east|north)\"|/camera_")); }), l->end());
					l->sort();
				}
				QCOMPARE(is, was);
			}
			before = ReadFile(file);
		}

		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(1500);							// earlier it would count as the system's doing
		int x = right_x - 5, y = ImplOf(doc.w)->size[1] / 4;		// the splitter left of the properties
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x, y));
		for (int d = 10; d <= 60; d += 10)
			QTest::mouseMove(doc.Window(), doc.At(x - d, y));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At(x - 60, y));
		doc.Select("Hangar");
		doc.d->Save();
		QStringList dragged = stored();
		int moved = place[5].toInt() - dragged[5].toInt();
		double scale = 1;							// if there isn't enough room beside the library, all is shown smaller
		if (place[4] == "4000")	scale = (double) w / (ImplOf(doc.w)->size[0] - 200);
		else if (w == 700)		scale = (w - place[5].toInt()) / 200.0;
		QVERIFY2(fabs(moved - 60 * scale) <= 1 + scale, qPrintable(QString("moved by %1").arg(moved)));		// rounded at scale 1.5
		dragged[5] = place[5];
		QCOMPARE(dragged, place);

		if (ImplOf(doc.w)->isMaximized())			// KWin does that on X11 to a window that fills the screen when it appears
		{
			ImplOf(doc.w)->showNormal();
			QTest::qWait(300);
		}
		ImplOf(doc.w)->resize(ImplOf(doc.w)->geometry().size() - QSize(50, 40));
		QTest::qWait(300);
		doc.Select("Taxi");
		doc.d->Save();
		QStringList now = stored();
		int client[2];
		doc.w->GetClientSize(client, client + 1);
		QCOMPARE(now[2].toInt(), client[0]);
		QCOMPARE(now[3].toInt(), client[1]);
		QVERIFY(now[2] != place[2] && now[3] != place[3]);
		if (!doc.w->HasKnownPosition()) return;
		ImplOf(doc.w)->move(130, 120);
		QTest::qWait(300);
		doc.Select("Taxi");
		doc.d->Save();
		int xy[2];
		doc.w->GetWindowLoc(xy, xy + 1);
		now = stored();
		QCOMPARE(now[0].toInt(), xy[0]);
		QCOMPARE(now[1].toInt(), xy[1]);
	}

	void maximizedAtOnceIsStored()
	{
		Doc doc = NewDoc();
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "200" }, { "window/y_loc", APL ? "700" : "150" }, { "window/width", "700" }, { "window/height", "400" },
						 { "window/main_split", "150" }, { "window/main_split2", "450" }, { "window/prop_split", "200" }, { "window/prev_split", "133" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		ImplOf(doc.w)->showMaximized();
		QTRY_VERIFY(ImplOf(doc.w)->size[0] > 700);
		QTest::qWait(1500);
		doc.Select("Taxi");
		doc.d->Save();
		string xml = ReadFile(file);
		int client[2];
		doc.w->GetClientSize(client, client + 1);
		QCOMPARE(atoi(Attribute(xml, "window/width").c_str()), client[0]);
		QCOMPARE(atoi(Attribute(xml, "window/height").c_str()), client[1]);
	}

	void missingPositionIsStoredAsShown()		// not as another document left it
	{
		Doc doc = NewDoc();
		if (!doc.w->HasKnownPosition()) QSKIP("the system places the window");
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		const char * keys[] = { "window/x_loc", "window/y_loc", "map_preview_window/x_loc", "map_preview_window/y_loc" };
		map<string, string> prefs = { { "window/width", "700" }, { "window/height", "400" }, { "window/main_split", "150" },
									  { "window/main_split2", "450" }, { "window/prop_split", "200" }, { "window/prev_split", "133" } };
		for (const char * k : keys) prefs[k] = "99999";
		SetPrefs(file, prefs);
		Open(doc);
		doc.Select("Taxi");
		doc.d->Save();								// now these are the program's, too
		CloseAll();
		string xml = ReadFile(file);
		for (const char * k : keys)
		{
			string line = string("<pref name=\"") + k + "\" value=\"99999\"/>";
			QVERIFY(xml.find(line) != string::npos);
			xml.erase(xml.find(line), line.size());
		}
		QFile f(QString::fromStdString(file));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(xml.data(), xml.size());
		f.close();
		Open(doc);
		QTest::qWait(300);
		doc.Select("Hangar");
		doc.d->Save();
		int xy[2];
		doc.w->GetWindowLoc(xy, xy + 1);
		xml = ReadFile(file);
		QCOMPARE(atoi(Attribute(xml, keys[0]).c_str()), xy[0]);
		QCOMPARE(atoi(Attribute(xml, keys[1]).c_str()), xy[1]);
		QVERIFY(Attribute(xml, keys[2]) != "99999" && Attribute(xml, keys[3]) != "99999");
	}

	void unknownPositionKeepsStoredValue()
	{
		Doc doc = NewDoc();
		if (doc.w->HasKnownPosition()) QSKIP("this system tells where a window is");
		FILL(doc);
		string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "123" }, { "window/y_loc", "77" }, { "map_preview_window/x_loc", "45" }, { "map_preview_window/y_loc", "67" } });
		Open(doc);
		doc.Select("Taxi");
		doc.Key(Qt::Key_S, Qt::ControlModifier);
		QVERIFY(!doc.d->IsDirty());
		string xml = ReadFile(file);
		QCOMPARE(Attribute(xml, "window/x_loc"), string("123"));
		QCOMPARE(Attribute(xml, "window/y_loc"), string("77"));
		QCOMPARE(Attribute(xml, "map_preview_window/x_loc"), string("45"));
		QCOMPARE(Attribute(xml, "map_preview_window/y_loc"), string("67"));
	}

	void commaDecimalLocale()
	{
		if (QLocale::system().decimalPoint() != ",") QSKIP("de_DE.UTF-8 isn't installed");
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		QTest::qWait(50);
		QPoint cell = FindCell(doc, false, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_Double && fabs(c.double_val - 42.004) < 1e-6; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.Type("42.5");
		doc.Key(Qt::Key_Return);
		doc.Key(Qt::Key_S, Qt::ControlModifier);
		QVERIFY(!doc.d->IsDirty());
		string xml = ReadFile(doc.File());
		QVERIFY(xml.find("<point latitude=\"42.500000000\" longitude=\"-71.000000000\"") != string::npos);
		string file = doc.File();
		CloseAll();
		Open(doc);
		double lat = 0;
		Point2 p;
		dynamic_cast<IGISPoint *>(doc.Find("Tower"))->GetLocation(gis_Geo, p);
		lat = p.y();
		QCOMPARE(lat, 42.5);
	}

	void quitCancelled()
	{
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		sSaveAnswers = { close_Discard, close_Cancel };
		Quit();
		QTest::qWait(200);
		QCOMPARE(sSavePrompts, 2);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		const Doc& left = docs[0].IsOpen() ? docs[0] : docs[1];
		QVERIFY(left.d->IsDirty());
		Front(left);
		left.Select("Taxi");
		left.Key(Qt::Key_D, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(left.d)->GetSelectionCount(), 0);
	}

	void closeByBoxShortcutAndQuit()			// the last one, as WED quits
	{
		for (int way = 0; way < 3; ++way)
		{
			sSavePrompts = 0;
			Doc docs[2] = { NewDoc(), NewDoc() };
			for (Doc& d : docs) { Front(d); FILL(d); QVERIFY(d.d->IsDirty()); }
			if (way < 2)
				for (Doc& d : docs)
				{
					Front(d);
					if (way == 0)	CloseBox(d.w);
					else			d.Key(Qt::Key_W, Qt::ControlModifier);
					QTRY_VERIFY(!d.IsOpen());
				}
			else
			{
				sQuitTested = true;
				Quit();
			}
			QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 0);
			QCOMPARE(sSavePrompts, 2);
		}
	}
};

static QString	sScratch;
static QStringList	sTestArgs;

static void	RunInWED(void)
{
	QTimer * t = new QTimer(qApp);
	QObject::connect(t, &QTimer::timeout, t, [t]
	{
		if (QThread::currentThread()->loopLevel() < 1 || XWin::IsBusy()) return;
		t->stop();
		RunningWEDTests tests;
		sFailed = QTest::qExec(&tests, sTestArgs);
		if (!sQuitTested) gApplication->HandleCommand(gui_Quit);		// only some of the tests
		QTimer::singleShot(20000, qApp, []
		{
			fprintf(stderr, "FAIL!  : WED doesn't quit\n");
			fflush(nullptr);
			_Exit(1);
		});
	});
	t->start(20);
}

static void	WriteTestLibrary(const QDir& dir)
{
	const pair<const char *, const char *> files[] = {
		{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/a/one.obj one.obj\nEXPORT test/a/two.obj two.obj\nEXPORT test/b/three.fac three.fac\nEXPORT test/b/three.fac four.fac\n" },		// so with the icon for variants
		{ "one.obj",		"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT 0 0 0 0 0 1 0 0\nVT 9 0 0 0 0 1 1 0\nVT 0 9 0 0 0 1 0 1\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n" },
		{ "two.obj",		"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT 0 0 0 0 0 1 0 0\nVT 5 0 0 0 0 1 1 0\nVT 0 9 0 0 0 1 0 1\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n" },
		{ "four.fac",		"A\n800\nFACADE\n\nWALL 0 10000\nSCALE 20 10\nBOTTOM 0 0.5\nTOP 0.5 1\nLEFT 0 0.5\nRIGHT 0.5 1\n" },
		{ "three.fac",		"A\n800\nFACADE\n\nWALL 0 10000\nSCALE 10 10\nBOTTOM 0 0.5\nTOP 0.5 1\nLEFT 0 0.5\nRIGHT 0.5 1\n" } };
	dir.mkpath("xp/Custom Scenery/TestLib");
	for (auto& f : files)
	{
		QFile file(dir.filePath(QString("xp/Custom Scenery/TestLib/") + f.first));
		if (file.open(QIODevice::WriteOnly)) file.write(f.second);
	}
}

static int	RunWED(int argc, char ** argv)
{
	for (int n = 0; n < argc; ++n)
		if (strcmp(argv[n], "--wed")) sTestArgs << QString::fromLocal8Bit(argv[n]);
	QTemporaryDir scratch;
	QDir dir(scratch.path());
	dir.mkpath("xp/Custom Scenery");
	dir.mkpath("xp/Resources/default scenery");
	WriteTestLibrary(dir);
	dir.mkpath("cache");
	qputenv("XDG_CACHE_HOME", dir.filePath("cache").toUtf8());
	qputenv("LC_ALL", "de_DE.UTF-8");
	gPlatformModalHooks = &kHooks;
	atexit([]
	{
		if (sFinished) return;
		fprintf(stderr, "FAIL!  : WED called exit()\n");
		fflush(nullptr);
		_Exit(1);
	});
	qAddPreRoutine(RunInWED);

	QByteArray prefs = "--prefs=" + dir.filePath("wed.prefs").toLocal8Bit(), xp = "--xsystem=" + dir.filePath("xp").toLocal8Bit();
	char * args[] = { argv[0], prefs.data(), xp.data(), nullptr };
	int count = 3;
	sPrefsFile = dir.filePath("wed.prefs").toStdString();
	int result = WED_Main(count, args);
	bool ok = result == 0 && QFile::exists(dir.filePath("wed.prefs"));
	if (!ok) fprintf(stderr, "FAIL!  : WED returned %d, prefs file %s\n", result, QFile::exists(dir.filePath("wed.prefs")) ? "written" : "missing");
	sFinished = true;
	return ok && !sFailed ? 0 : 1;
}

// For crashIsReported: WED --crash <how> ..., which crashes while it runs
static int	CrashWED(int argc, char ** argv)
{
	static string how;
	how = argv[2];
	qAddPreRoutine([]
	{
		QTimer * t = new QTimer(qApp);
		QObject::connect(t, &QTimer::timeout, t, []
		{
			if (QThread::currentThread()->loopLevel() < 1) return;
			if (how == "segfault")	*(volatile int *) nullptr = 0;
			if (how == "abort")		abort();
			if (how == "terminate")	raise(SIGTERM);
			fprintf(stderr, "WED found a display\n");
			_Exit(3);
		});
		t->start(300);
	});
	argv[2] = argv[0];
	return WED_Main(argc - 2, argv + 2);
}

// The command line for one of the classes: without the functions of the other. False if only the other was asked for.
static bool	ArgsFor(const QMetaObject& tests, QStringList& args)
{
	bool named = false, wanted = false;
	QStringList kept(args.mid(0, 1));
	for (int n = 1; n < args.size(); ++n)
	{
		bool is_name = args[n][0] != '-' && (n == 1 || args[n - 1][0] != '-');
		bool here = is_name && tests.indexOfSlot((args[n].section(':', 0, 0) + "()").toLatin1()) >= 0;
		named |= is_name;
		wanted |= here;
		if (!is_name || here) kept << args[n];
	}
	args = kept;
	return wanted || !named;
}

int main(int argc, char ** argv)
{
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	for (int n = 1; n < argc; ++n)
		if (!strcmp(argv[n], "--wed"))
			return RunWED(argc, argv);
	if (argc > 2 && !strcmp(argv[1], "--crash"))
		return CrashWED(argc, argv);

	gLogFile = stdout;
	QStringList args;
	for (int n = 0; n < argc; ++n) args << QString::fromLocal8Bit(argv[n]);
	QStringList wed_args = args;
	bool run_wed = ArgsFor(RunningWEDTests::staticMetaObject, wed_args);
	int failed = 0;
	if (ArgsFor(WEDTests::staticMetaObject, args))
	{
		XQt_Init(argc, argv);
		{
			new TestApp(argc, argv);
			WEDTests tests;
			failed = QTest::qExec(&tests, args);
		}
		XQt_Shutdown();
	}
	fflush(nullptr);
	if (run_wed)
	{
		wed_args[0] = "--wed";
		failed += QProcess::execute(QString::fromStdString(GetApplicationPath()), wed_args) != 0;
	}
	return failed ? 1 : 0;
}

#include "WEDQtTest.moc"

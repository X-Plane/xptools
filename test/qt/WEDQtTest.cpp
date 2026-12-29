// Tests on Qt that need all of WED, as src/GUI can't be built without it. WEDTests has windows of its own; RunningWEDTests
// runs inside WED itself, started by its own main. The program does the first, then starts itself with --wed for the second.
// With WEDQTTEST_TIMES=1 bigHierarchy also prints how long the whole window takes for 50000 objects.
// With --list it prints the names of all tests, for run_wed_tests_here.py, which goes on after one that hangs or crashes.
// With WEDQTTEST_PART=2/3 it runs the second of three parts, see TakePart. run_wed_tests.py runs all parts, side by side.
// A test that measures how long something takes can't run beside others: name it in TakePart.

// HAS_GATEWAY comes from XDefs.h, which moc doesn't read: with #if round a whole test, moc leaves it out and it never runs. Put it inside.
#if HAS_GATEWAY
#include "FakeGateway.h"
#include <curl/curl.h>
#include "curl_http.h"
#endif
#include "NeedPopups.h"
#include "XQtApp.qt.h"
#include <climits>
#include <cmath>
#include <limits>
#include <QRegularExpression>
#include <QtTest>
#include <QAbstractItemModelTester>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QAccessible>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QDockWidget>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QOpenGLWidget>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QShortcut>
#include <QSpinBox>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTabBar>
#include <QTableView>
#include <QTextDocumentFragment>
#include <QTreeView>
#include <QVBoxLayout>
#include <QInputMethodEvent>
#include <QWheelEvent>
#if !IBM
#include <cxxabi.h>
#include <execinfo.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if LIN
#include <sys/inotify.h>
#endif
#if defined(__SANITIZE_ADDRESS__)		// GCC and MSVC
#define WITH_ASAN 1
#elif defined(__has_feature)			// clang
#define WITH_ASAN __has_feature(address_sanitizer)
#endif
#include "XQtKeys.qt.h"
#include "XWin.qt.h"
#include "GUI_Application.h"
#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Listener.h"
#include "GUI_Menus.h"
#include "GUI_Messages.h"
#include "GUI_PixelScale.h"
#include "GUI_QtFocus.qt.h"
#include "GUI_Table.h"
#include "GUI_TextTable.h"
#include "GUI_Window.h"
#include "PlatformUtils.h"
#include "WED_AptIE.h"
#include "WED_DSFExport.h"
#include "WED_FileCache.h"
#include "WED_Line_Selector.h"
#include "WED_GatewayExport.h"
#include "WED_HierarchyModel.qt.h"
#include "WED_HierarchyPanel.h"
#include "WED_MapToolNew.h"
#include "WED_Messages.h"
#include "WED_Sign_Editor.h"
#include "WED_SignWidget.qt.h"
#include "WED_ToolInfoAdapter.h"
#include "WED_Map.h"
#include "WED_MapPreviewPane.h"
#include "WED_MapPreviewWindow.h"
#include "WED_PropertyDelegate.qt.h"
#include "WED_PropertyModel.qt.h"
#include "WED_SceneryImport.h"
#include "WED_SceneryPackExport.h"
#include "WED_SearchTable.qt.h"
#include "WED_TCE.h"
#include "WED_AirportChain.h"
#include "WED_AirportNode.h"
#include "WED_AirportSign.h"
#include "WED_EnumSystem.h"
#include "WED_Taxiway.h"
#include "WED_ToolUtils.h"
#include "WED_Url.h"
#include "WED_Validate.h"
#include "WED_ValidateList.h"
#include <QAbstractEventDispatcher>
#include <QDeadlineTimer>
#include <QLoggingCategory>
#include <QMetaEnum>
#include <QMimeData>
#include <QPaintEvent>
#include <QProcess>
#include <QScopeGuard>
#include <atomic>
#include <csignal>
#include <ctime>
#include <filesystem>
#include <memory>
#include <optional>
#include <thread>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>

extern FILE * gLogFile;

// Qt's own looks every 50 ms, and nearly every test waits like this several times. The time limits stay, but by the clock: Qt counts its looks,
// and on the Mac one of 5 ms takes 32, so two waits that fail would reach the watchdog.
#undef QTRY_IMPL
#define QTRY_UNTIL(expr, limit) \
	for (QDeadlineTimer qtry_until(limit); !qtry_until.hasExpired() && !QTest::currentTestResolved() && !(expr); ) QTest::qWait(5);
#define QTRY_IMPL(expr, limit) \
	const std::chrono::milliseconds qtry_limit { limit }; \
	if (!(expr)) QTest::qWait(0); \
	QTRY_UNTIL(expr, qtry_limit) \
	if (!QTest::currentTestResolved() && !(expr)) \
	{ \
		QTRY_UNTIL(expr, 2 * qtry_limit) \
		if (expr) QFAIL("it took longer than the time limit: " #expr); \
	}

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
	GUI_DragOperation	answer = gui_Drag_Move;

	void	Log(const char * what, int x, int y, GUI_DragData * drag, GUI_DragOperation recommended)
	{
		bool sel = drag->CountItems() == 1 && drag->NthItemHasClipType(0, GUI_RegisterPrivateClipType("WED_Selection"));
		QString line = QString("%1 %2,%3 %4 %5").arg(what).arg(x).arg(y).arg(sel ? "selection" : "foreign").arg(recommended);
		if (log.isEmpty() || log.last() != line) log << line;
	}
	GUI_DragOperation	DragEnter(int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("enter", x, y, d, r); return answer; }
	GUI_DragOperation	DragOver (int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("over", x, y, d, r); return answer; }
	GUI_DragOperation	Drop     (int x, int y, GUI_DragData * d, GUI_DragOperation, GUI_DragOperation r) override { Log("drop", x, y, d, r); return gui_Drag_Move; }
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

// In a dialog with a WED_SearchTable
static void	Search(QWidget * dialog, const QString& text)		{ dialog->findChild<QLineEdit *>("search")->setText(text); }

static QModelIndex	Row(QWidget * dialog, const QString& text, int column = 0)	// the row in the view that has this text there
{
	const QAbstractItemModel * rows = dialog->findChild<QTreeView *>("list")->model();
	for (int row = 0; row < rows->rowCount(); ++row)
		if (rows->index(row, column).data().toString() == text) return rows->index(row, column);
	return QModelIndex();
}

static void	ClickRow(QWidget * dialog, const QString& text, Qt::KeyboardModifiers m = Qt::NoModifier, int column = 0)
{
	QTreeView * list = dialog->findChild<QTreeView *>("list");
	const QModelIndex at = Row(dialog, text, column);
	QVERIFY2(at.isValid(), qPrintable(text));
	list->scrollTo(at);
	QTest::mouseClick(list->viewport(), Qt::LeftButton, m, list->visualRect(at).center());
}

static void	DoubleClickRow(QWidget * dialog, const QString& text, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers m = Qt::NoModifier)	// with both presses
{
	QTreeView * list = dialog->findChild<QTreeView *>("list");
	const QModelIndex at = Row(dialog, text);
	QVERIFY2(at.isValid(), qPrintable(text));
	list->scrollTo(at);
	const QPoint pos = list->visualRect(at).center();
	QTest::mouseClick(list->viewport(), button, m, pos);
	QTest::mouseDClick(list->viewport(), button, m, pos);
}

static QPushButton *	Button(QWidget * dialog, const QString& text)
{
	for (QPushButton * b : dialog->findChildren<QPushButton *>()) if (b->text() == text) return b;
	return nullptr;
}

// QTest says which test begins, but not which row. For run_wed_tests_here.py.
static void		SayRow(void)
{
	static const bool say = qEnvironmentVariableIsSet("WEDQTTEST_SAY_ROWS");
	const char * row = QTest::currentDataTag();
	if (say) fprintf(stderr, "ROW    : %s\n", row ? row : "");
}

static QString	ThisProgram(void)		// also without a QApplication. On the Mac GetApplicationPath is the folder of the bundle.
{
	return QString::fromStdString(GetApplicationPath()) + (APL ? "/Contents/MacOS/WEDQtTest" : "");
}

// What WED logs while this is there
class LogCatcher {
	QTemporaryFile	mFile;
	FILE *			mBefore = gLogFile;
public:
	LogCatcher(void)
	{
		if (!mFile.open()) qFatal("no file for the log");
		gLogFile = fopen(mFile.fileName().toUtf8().constData(), "w");
	}
	~LogCatcher()			{ fclose(std::exchange(gLogFile, mBefore)); }
	QByteArray	Text(void)	{ fflush(gLogFile); return mFile.readAll(); }
};

class WEDTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void init()	{ SayRow(); }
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

	static QString	Colors(const Picture& p)			// where they change, along the bottom, the top and the left edge
	{
		QString all;
		for (int edge = 0; edge < 3; ++edge)
		{
			all += QStringList({ "bottom", " top", " left" })[edge];
			QColor last;
			for (int n = 0; n < (edge < 2 ? p.w : p.h); ++n)
			{
				const QColor c = edge == 0 ? p.at(n, 0) : edge == 1 ? p.at(n, p.h - 1) : p.at(0, n);
				if (c != last && all.size() < 600) all += QString(" %1:%2").arg(n).arg(c.name());
				last = c;
			}
		}
		return all;
	}
	void captureIsLogicalSize()
	{
		QString bad;							// all scales, to compare them
		TestWindow w;
		float green[4] = { 0, 1, 0, 1 };		// what is seen where a pane isn't drawn
		w.SetClearSpecs(true, false, green);
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		for (float s : { 0.0f, 1.25f, 1.5f, 2.0f })		// 0: the real one
		{
			w.SetPixelScaleForTest(s);
			auto good = [](const Picture& p)
			{
				const std::pair<QPoint, QColor> dots[] = { { { 0, 0 }, Qt::red }, { { 131, 299 }, Qt::red }, { { 135, 0 }, Qt::blue }, { { 399, 299 }, Qt::blue } };
				return p.w == 400 && p.h == 300 && std::all_of(std::begin(dots), std::end(dots), [&](const auto& d) { return p.at(d.first.x(), d.first.y()) == d.second; });
			};
			Picture p = w.Capture();
			// macOS without a graphics card, as in CI: in a new window the clear arrives, but what is drawn after it is missing in the first picture
			// or the first two, without an error. No user has that renderer. On all others the first picture must be right, and there at the later scales.
			w.SetGLContext();
			const bool drops = !strcmp((const char *) glGetString(GL_RENDERER), "Apple Software Renderer");
			int more = 0;
			for (; drops && s == 0 && more < 3 && !good(p); ++more) p = w.Capture();
			if (more) fprintf(stderr, "DROPS  : %d more pictures until one was %s\n", more, good(p) ? "right" : "given up");
			QCOMPARE(QSize(p.w, p.h), QSize(400, 300));
			if (!good(p)) bad += QString("scale %1: %2; again: %3\n   ").arg(s).arg(Colors(p), Colors(w.Capture()));
		}
		QVERIFY2(bad.isEmpty(), qPrintable(bad));
	}

	void hiddenWindowKeepsItsPlace()			// such as the 3D preview: the system's window is there, and speaks up before the first show()
	{
		if (!APL) QSKIP("only there QMenuBar makes the system's window of a hidden one");
		const int bounds[4] = { 0, 0, 1024, 768 };
		GUI_Window w("Hidden", xwin_style_resizable | xwin_style_centered | xwin_style_popup, bounds, nullptr);
		XWinQtImpl * im = w.mImpl;
		im->winId();
		w.SetBoundsSafe(100, 500, 500, 800);
		const QRect place = im->geometry();
		QCOMPARE(place, QRect(100, 200, 400, 300));
		QWindow * window = im->windowHandle();
		QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(window, window->handle()->geometry());
		QCOMPARE(im->geometry(), place);
		QCOMPARE(QSize(im->size[0], im->size[1]), place.size());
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
		for (int tries = 0; tries < 2; ++tries)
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
			QTRY_VERIFY(dialog.mImpl->ready && QApplication::activeWindow() == dialog.mImpl);	// or it gets no shortcuts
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
		QTRY_VERIFY(w.mImpl->ready);		// or it gets no keys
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
#if WITH_ASAN
		QSKIP("AddressSanitizer has its own signal handler");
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
		wed.start(ThisProgram(), { "--crash", how, "--prefs=" + dir.filePath("wed.prefs"), "--xsystem=" + dir.filePath("xp"),
			"--cache=" + dir.filePath("cache"), "--gateway_api_url=http://127.0.0.1:1/" });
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

	void searchTable()
	{
		WED_SearchTable table({ "ID", "Name", "Size" }, 2);
		vector<QVariantList> rows = { { "B", "beta one", 10 }, { "a", "alpha", 9 }, { "", "gamma", 100 }, { "D", "Beta two", 2 } };
		table.SetRows(rows);
		table.show();
		int by_user = 0, by_search = 0;
		table.changed = [&](bool s) { ++(s ? by_search : by_user); };
		auto shown = [&] { QStringList l; auto * m = table.List()->model(); for (int r = 0; r < m->rowCount(); ++r) l << m->index(r, 1).data().toString(); return l; };
		table.List()->sortByColumn(0, Qt::AscendingOrder);
		QCOMPARE(shown(), QStringList({ "alpha", "beta one", "Beta two", "gamma" }));		// empty last
		table.List()->sortByColumn(0, Qt::DescendingOrder);
		QCOMPARE(shown(), QStringList({ "Beta two", "beta one", "alpha", "gamma" }));
		table.List()->sortByColumn(2, Qt::AscendingOrder);
		QCOMPARE(shown(), QStringList({ "Beta two", "alpha", "beta one", "gamma" }));		// 2, 9, 10, 100
		table.Select({ 0, 1 });
		QCOMPARE(table.Selected(), vector<int>({ 0, 1 }));
		QVERIFY(by_user > 0 && by_search == 0);
		by_user = 0;
		QLineEdit * search = table.findChild<QLineEdit *>("search");
		search->setText("BETA gamma");						// any word
		QCOMPARE(shown().size(), 3);
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("3 found, 1 of 4 selected"));
		QCOMPARE(table.Selected(), vector<int>({ 0 }));
		QVERIFY(by_user == 0 && by_search > 0);
		search->setText("100");								// not a searchable column
		QCOMPARE(shown().size(), 0);
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("0 found, 0 of 4 selected"));
		search->setText(" ");								// finds all, so it's no search
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("0 of 4 selected"));
		table.Select({ 3 });
		QVERIFY(search->text().isEmpty());
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("1 of 4 selected"));

		table.Select({ 3, 2 });								// the first and the last one on the screen
		QCOMPARE(table.Selected(), vector<int>({ 2, 3 }));
		QCOMPARE(table.List()->selectionModel()->selectedRows(1).size(), 2);
		QVERIFY(table.List()->selectionModel()->isRowSelected(0) && table.List()->selectionModel()->isRowSelected(3));
		ClickRow(&table, "D");
		QCOMPARE(table.Selected(), vector<int>({ 3 }));

		// New rows. The order stays as the user has chosen it, the search and the selection don't.
		search->setText("beta");
		by_user = by_search = 0;
		table.SetRows({ { "1", QString::fromUtf8("\xC3\x98rland"), 88034 }, { "2", " two\n  <b>lines</b> ", 5 }, { "3", QVariant(), QVariant() } });
		QVERIFY(search->text().isEmpty() && table.Selected().empty());
		QVERIFY(by_user == 1 && by_search == 0);			// a button has to know
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("0 of 3 selected"));
		QCOMPARE(shown(), QStringList({ "two <b>lines</b>", QString::fromUtf8("\xC3\x98rland"), "" }));
		QCOMPARE(table.List()->header()->sortIndicatorSection(), 2);
		QCOMPARE(table.List()->model()->index(1, 2).data().toString(), QString("88034"));		// an ID, so no "88,034"
		QCOMPARE(table.List()->model()->index(0, 1).data(Qt::ToolTipRole).toString(), QString("<p style='white-space:pre-wrap'> two\n  &lt;b&gt;lines&lt;/b&gt; </p>"));
		QVERIFY(!table.List()->model()->index(2, 1).data(Qt::ToolTipRole).isValid());
		search->setText(QString::fromUtf8("\xC3\xB8RL"));	// upper and lower case, not only of English letters
		QCOMPARE(shown().size(), 1);
	}

	void searchTableDoubleClick()							// only one that can't mean anything else
	{
		WED_SearchTable table({ "ID" }, 1);
		table.SetRows({ { "A" }, { "B" }, { "C" } });
		table.show();
		vector<vector<int>> chosen;
		table.chosen = [&] { chosen.push_back(table.Selected()); };
		ClickRow(&table, "A");
		ClickRow(&table, "B", Qt::ControlModifier);
		QCOMPARE(table.Selected(), vector<int>({ 0, 1 }));
		DoubleClickRow(&table, "B", Qt::LeftButton, Qt::ControlModifier);		// B isn't selected any more, or again
		DoubleClickRow(&table, "C", Qt::LeftButton, Qt::ShiftModifier);
		DoubleClickRow(&table, "C", Qt::RightButton);
		DoubleClickRow(&table, "A", Qt::MiddleButton);
		QTest::mouseDClick(table.List()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, table.List()->viewport()->height() - 5));	// no row
		QVERIFY(chosen.empty());
		DoubleClickRow(&table, "C");
		QVERIFY(chosen == vector<vector<int>>({ { 2 } }));
	}

	void searchTableKeys()
	{
		WED_SearchTable table({ "Name" }, 1);
		table.SetRows({ { "Apron" }, { "Beacon" }, { "Runway" } });
		table.show();
		QVERIFY(QTest::qWaitForWindowActive(&table));
		QLineEdit * search = table.findChild<QLineEdit *>("search");
		table.List()->setFocus();
		int calls = 0;
		table.changed = [&](bool) { ++calls; };
		QTest::keyClick(table.List(), Qt::Key_B);					// Qt would select the row that begins with it
		QCOMPARE(search->text(), QString("b"));
		QVERIFY(search->hasFocus() && calls == 0);
		QTest::keyClicks(search, "ea");
		QCOMPARE(search->text(), QString("bea"));
		QTest::keyClick(&table, Qt::Key_Tab);
		QTRY_VERIFY(table.List()->hasFocus());
		QTest::keyClick(table.List(), Qt::Key_Space);				// selects, and is no search
		QVERIFY(table.Selected() == vector<int>({ 1 }) && search->text() == "bea");
		QTest::keyClick(table.List(), Qt::Key_F, Qt::ControlModifier);
		QVERIFY(search->hasFocus() && search->selectedText() == "bea");
	}

	void searchTableWithAllSelected()						// Qt alone needs minutes for it
	{
		WED_SearchTable table({ "ID" }, 1);
		vector<QVariantList> rows;
		for (int n = 0; n < 40000; ++n) rows.push_back({ QString::number(n) + (n % 2 ? " odd" : " even") });
		table.SetRows(rows);
		table.show();
		table.List()->selectAll();
		int calls = 0;
		table.changed = [&](bool by_search) { QVERIFY(by_search); ++calls; };
		QElapsedTimer time;
		time.start();
		Search(&table, "odd");
		QCOMPARE(table.Selected().size(), 20000);
		Search(&table, "");
		const qint64 ms = time.elapsed();
		QCOMPARE(table.Selected().size(), 20000);
		QCOMPARE(table.Selected()[1], 3);
		QCOMPARE(calls, 1);									// clearing the search hides nothing
		QCOMPARE(table.findChild<QLabel *>("count")->text(), QString("20000 of 40000 selected"));
		QVERIFY2(ms < 20000, qPrintable(QString::number(ms)));

		table.changed = nullptr;
		table.Select({ 39998, 20001 });						// what is left of the selection stays in view, also if the current row was hidden
		Search(&table, "odd");
		Search(&table, "");
		QCOMPARE(table.Selected(), vector<int>({ 20001 }));
		QVERIFY(table.List()->viewport()->rect().contains(table.List()->visualRect(Row(&table, "20001 odd")).center()));
	}

	void uploadOnlyToThisComputerInTests()
	{
#if HAS_GATEWAY
		auto args = [](std::vector<const char *> a) { a.insert(a.begin(), "WED"); return CmdLine(int(a.size()), a.data()); };
		const string real = WED_URL_GATEWAY "apiv1/";
		QCOMPARE(WED_GatewayUrlFor(args({})), real);
		for (const char * empty : { "--gateway_api_url", "--gateway_api_url=" })
			QCOMPARE(WED_GatewayUrlFor(args({ empty })), string("http://127.0.0.1:1/"));
		QCOMPARE(WED_GatewayUrlFor(args({ "--gateway_api_url=http://localhost" })), string("http://localhost/"));	// not http://localhostscenery
		QVERIFY(WED_UploadRefusal(args({})).empty());					// a user's WED
		QVERIFY(WED_UploadRefusal(args({ "--package=x" })).empty());
		for (const char * test : { "--mcp", "--mcp_port=8088", "--prefs=p", "--xsystem=x" })
		{
			QVERIFY(WED_UploadRefusal(args({ test })).find(real) != string::npos);
			for (const char * here : { "http://127.0.0.1:8000/", "http://localhost/", "https://127.0.0.1/apiv1/", "http://127.0.0.1:80", "" })
				QVERIFY2(WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + here).c_str() })).empty(), here);
			for (const char * away : { "http://127.0.0.1.example.com/", "http://127.0.0.1@example.com/", "http://127.0.0.1:80@example.com/",
					"http://localhost.example.com/", "http://example.com/127.0.0.1/", "ftp://127.0.0.1/", "http://127.0.0.1?@example.com/" })
				QVERIFY2(!WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + away).c_str() })).empty(), away);
		}
#endif
	}

	// The address is refused, and is still this computer, in case the guard is broken
	void sendingAsksTheGuard()
	{
#if HAS_GATEWAY
		const char * refused[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.2:1/" };
		const char * allowed[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.1:1/" };
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(CmdLine(3, refused), "x", &answer, error));
		QVERIFY(!put);
		QVERIFY2(error.find("http://127.0.0.2:1/") != string::npos, error.c_str());
		put.reset(WED_SendToGateway(CmdLine(3, allowed), "x", &answer, error));
		QVERIFY(put && error.empty());
#endif
	}

	void deletesFolderButNotWhatIsLinked()
	{
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath(name)); return file.open(QIODevice::WriteOnly) && file.write("x") == 1; };
		auto native = [&](const QString& name) { return QDir::toNativeSeparators(dir.filePath(name)).toStdString(); };
		QVERIFY(dir.mkpath("folder/sub/\u00e4\u6f22") && dir.mkpath("folder/empty") && dir.mkpath("mine/sub"));
		for (const char * name : { "folder/a", "folder/.hidden", "folder/sub/b", "folder/sub/\u00e4\u6f22/c", "mine/d", "mine/sub/e" }) QVERIFY(write(QString::fromUtf8(name)));
		QStringList mine { "d", "sub", "e" };
		auto still = [&]
		{
			QStringList found = QDir(dir.filePath("mine")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
			return found + QDir(dir.filePath("mine/sub")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
		};
#if !IBM		// making links needs a permission there
		QVERIFY(QFile::link(dir.filePath("mine"), dir.filePath("folder/link")) && QFile::link(dir.filePath("mine/d"), dir.filePath("folder/sub/file link")));
		QVERIFY(QFile::link(dir.filePath("nowhere"), dir.filePath("folder/broken link")) && QFile::link(dir.filePath("mine"), dir.filePath("link")));
#endif
		QCOMPARE(FILE_delete_dir_recursive(native("folder") + DIR_STR), 0);
		QVERIFY(!dir.exists("folder"));
		QCOMPARE(still(), mine);
		QVERIFY(FILE_delete_dir_recursive(native("folder") + DIR_STR) != 0);		// it is gone
		QVERIFY(FILE_delete_dir_recursive(native("mine/d")) != 0);					// no folder
		QCOMPARE(still(), mine);
		QVERIFY(dir.mkpath("cache/a/b") && dir.mkpath("cache/ab") && write("cache/ab/f"));
		QCOMPARE(FILE_delete_dir_recursive(native("cache/a/b")), 0);				// no slash at the end
		QVERIFY(dir.exists("cache/a") && !dir.exists("cache/a/b") && dir.exists("cache/ab/f"));
		QVERIFY(QDir(dir.filePath("cache")).removeRecursively());
#if !IBM
		QCOMPARE(FILE_delete_dir_recursive(native("link") + DIR_STR), 0);			// itself a link
		QCOMPARE(still(), mine);
		QCOMPARE(dir.entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot), QStringList("mine"));
#endif
	}

	void cacheCleanUpStaysInItsFolder()			// it deletes what it doesn't know, but not behind a link
	{
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath(name)); return file.open(QIODevice::WriteOnly) && file.write("x") == 1; };
		QVERIFY(dir.mkpath("mine/empty") && dir.mkpath("cache/wed_file_cache/old/empty") && dir.mkpath("cache/wed_file_cache/\u00e4\u6f22"));
		QVERIFY(write("mine/a") && write("cache/wed_file_cache/unknown") && write("cache/wed_file_cache/\u00e4\u6f22/unknown"));
#if !IBM		// making links needs a permission there
		QVERIFY(dir.mkpath("cache/wed_file_cache/links"));
		QVERIFY(QFile::link(dir.filePath("mine"), dir.filePath("cache/wed_file_cache/links/folder")));
		QVERIFY(QFile::link(dir.filePath("mine/a"), dir.filePath("cache/wed_file_cache/file")));
#endif
		WED_FileCache cache;
		cache.init(QDir::toNativeSeparators(dir.filePath("cache")).toStdString());
		QCOMPARE(QDir(dir.filePath("mine")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList({ "a", "empty" }));
		QStringList left = QDir(dir.filePath("cache/wed_file_cache")).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
#if !IBM
		QCOMPARE(left.takeLast(), QString("links"));
#endif
		QVERIFY2(left.isEmpty(), qPrintable(left.join('|')));
	}

	void cacheKeepsFilesIfItCantListThem()		// all of them: one without its partner in half a list isn't alone
	{
#if IBM
		QSKIP("Needs a limit for the open files");
#else
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath("cache/wed_file_cache/" + name)); return file.open(QIODevice::WriteOnly) && file.write("{}") == 2; };
		auto files = [&] { return QDir(dir.filePath("cache/wed_file_cache")).entryList(QDir::Files); };
		QVERIFY(dir.mkpath("cache/wed_file_cache"));
		for (int n = 0; n < 20; ++n) QVERIFY(write(QString("good%1").arg(n)));		// a folder is listed in the order of making, or the other way round, or by chance
		QVERIFY(dir.mkpath("cache/wed_file_cache/folder"));
		for (int n = 0; n < 20; ++n) QVERIFY(write(QString("good%1.cache_object_info").arg(n)));
		const QStringList before = files();
		WED_FileCache cache;
		rlimit limit, less;
		getrlimit(RLIMIT_NOFILE, &limit);
		less = limit;
		LogCatcher log;											// has files too, so before the next free number is known
		const int next = dup(0);
		::close(next);
		less.rlim_cur = next + 1;								// enough for the first folder, but not for the one in it
		setrlimit(RLIMIT_NOFILE, &less);
		cache.init(dir.filePath("cache").toStdString());
		setrlimit(RLIMIT_NOFILE, &limit);
		QCOMPARE(files(), before);
		QVERIFY(log.Text().contains("wed_file_cache"));
#endif
	}

	void lostDisplayIsAnError()					// on X11, where Qt then ends the event loop with 1
	{
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", "exit", "--prefs=" + dir.filePath("wed.prefs"), "--xsystem=" + dir.filePath("xp"),
			"--cache=" + dir.filePath("cache"), "--gateway_api_url=http://127.0.0.1:1/" });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 1);
		QVERIFY(dir.exists("wed.prefs"));		// all else is as after Quit
	}

	void quitDuringDownload()					// it writes to WED's log until it has ended
	{
#if HAS_GATEWAY
		FakeGateway gateway;
		gateway.hold = true;
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", QString::fromStdString(gateway.Url()) + "file", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--cache=" + dir.filePath("cache"), "--gateway_api_url=" + QString::fromStdString(gateway.Url()) });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 0);
		QFile file(QFileInfo(QString::fromStdString(GetApplicationPath())).dir().filePath("WED_Log.txt"));
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QByteArray log = file.readAll();
		const qsizetype begun = log.indexOf("I/CURL setting up"), ended = log.indexOf("I/CURL perform() done"), closed = log.indexOf("WED has shut down");
		QVERIFY2(begun >= 0 && begun < ended && ended < closed, log.right(1000));
#endif
	}

	void lostDisplayDuringUpload()				// what the document's dialog sends ends only with the document, so after the event loop
	{
#if HAS_GATEWAY
		FakeGateway gateway;
		gateway.hold = true;
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", "upload " + QString::fromStdString(gateway.Url()) + "scenery", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--cache=" + dir.filePath("cache"), "--gateway_api_url=" + QString::fromStdString(gateway.Url()) });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 1);
		QFile file(QFileInfo(QString::fromStdString(GetApplicationPath())).dir().filePath("WED_Log.txt"));
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QByteArray log = file.readAll();
		const qsizetype begun = log.indexOf("I/CURL setting up"), ended = log.indexOf("I/CURL perform() done"), closed = log.indexOf("WED has shut down");
		QVERIFY2(begun >= 0 && begun < ended && ended < closed, log.right(1000));
#endif
	}

	void emptyCacheOptionIsRefused_data()
	{
		QTest::addColumn<QStringList>("options");
		QTest::addColumn<int>("exit_code");
		QTest::newRow("no value") << QStringList { "--cache" } << 1;
		QTest::newRow("empty") << QStringList { "--cache=" } << 1;
		QTest::newRow("empty, mcp") << QStringList { "--cache=", "--mcp", "--mcp_port=18087" } << 2;		// no alert: nobody would answer it
	}
	void emptyCacheOptionIsRefused()			// it would be the user's own cache
	{
		QFETCH(QStringList, options);
		QFETCH(int, exit_code);
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("XDG_CACHE_HOME", dir.filePath("cache"));
		QProcess wed;
		wed.setProcessEnvironment(env);
		wed.start(ThisProgram(), QStringList { "--crash", "not", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--gateway_api_url=http://127.0.0.1:1/" } + options);
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		const QByteArray said = wed.readAllStandardError();
		QCOMPARE(wed.exitCode(), exit_code);
		QVERIFY2(said.contains("--cache=<folder>"), said);
		QVERIFY(!dir.exists("wed.prefs") && !dir.exists("cache/wed_file_cache"));
	}
};

// ---------------------------------------------------------------------------------------------------------------------
// The running WED

#define main WED_Main
#include "../../src/WEDCore/WED_AppMain.cpp"
#undef main

#include <json/json.h>
#include "GUI_Commander.h"
#include "GUI_Prefs.h"
#include "GUI_Splitter.h"
#include "GUI_TabPane.h"
#include "IGIS.h"
#include "WED_Airport.h"
#include "WED_DocumentWindow.h"
#include "DSF2Text.h"
#include "DSFLib.h"
#include "WED_DSFImport.h"
#include "WED_DrapedOrthophoto.h"
#include "WED_ExclusionZone.h"
#include "WED_FacadeNode.h"
#include "WED_FacadePlacement.h"
#include "WED_ForestPlacement.h"
#include "WED_TextureBezierNode.h"
#include "WED_TextureNode.h"
#include "WED_RoadEdge.h"
#include "WED_GatewayExport.h"
#include "WED_LibraryPreviewWidget.qt.h"
#include "WED_GatewayImport.h"
#include "WED_MetadataUpdate.h"
#include "WED_Runway.h"
#include "WED_Download.qt.h"
#include "WED_Globals.h"
#include "WED_Group.h"
#include "WED_GroupCommands.h"
#include "WED_MCPDocJson.h"
#include "WED_MetaDataDefaults.h"
#include "WED_Menus.h"
#include "WED_MapPane.h"
#include "WED_ObjPlacement.h"
#include "WED_RampPosition.h"
#include "WED_TowerViewpoint.h"
#include "WED_ResourceMgr.h"
#include "WED_OrthoExport.h"
#include "WED_PropertyEdit.h"
#include "WED_PropertyTable.h"
#include "WED_Thing.h"
#include "WED_ToolUtils.h"
#include "WED_UndoMgr.h"
#include "WED_Version.h"
#include "WED_XMLWriter.h"
#include "WED_HierarchyUtils.h"
#include "unzip.h"

// The table of a property pane is private, but it is the only way to know what is in which cell.
GUI_TableGeometry *	GeometryOf(GUI_Table& table);
template<GUI_TableGeometry * GUI_Table::* M> struct Expose {
	friend GUI_TableGeometry *	GeometryOf(GUI_Table& table)	{ return table.*M; }
};
template struct Expose<&GUI_Table::mGeometry>;

// When a window has drawn its first frame
std::chrono::steady_clock::time_point	DrawnAt(const GUI_Window& window);
template<std::chrono::steady_clock::time_point GUI_Window::* M> struct ExposeDrawnAt {
	friend std::chrono::steady_clock::time_point	DrawnAt(const GUI_Window& window)	{ return window.*M; }
};
template struct ExposeDrawnAt<&GUI_Window::mDrawnAt>;

// Answers to dialogs. The save prompts take theirs from the list, then "discard".
static int			sSavePrompts = 0;
static vector<int>	sSaveAnswers;
static QStringList	sAlerts;
static QStringList	sQuestions;				// each with two buttons
static vector<int>	sAnswers;				// to them, then sConfirmAnswer
static int			sConfirmAnswer = 0;		// "no"
static QStringList&	sConfirms = sQuestions;
static QStringList	sAlertsInCommand;		// those that came while a document had a command open
static vector<bool>	sConfirmInCommand;		// for each of them: whether a document had a command open
static QString		sOption;				// the third button of the last one
static std::function<void()>	sWhileAsked;	// called for each question
static std::function<void()>	sWhileTold;		// and for each alert
static int			sFolderAsked = 0;			// file pickers
static string		sFolderAnswer;				// "" = cancelled
static QStringList	sFilesAnswer;				// to the picker for several files; empty = cancelled

#if HAS_GATEWAY
static FakeGateway *	sGateway = nullptr;		// null in tests without a running WED
#endif

static bool	IsCommandOpen(void)				// in any document
{
	for (int n = 0; n < WED_StartWindow::CountOpenDocuments(); ++n)
	{
		WED_Document * d; WED_DocumentWindow * w; string package;
		WED_StartWindow::GetNthOpenDocument(n, d, w, package);
		if (d->GetUndoMgr()->IsCommandOpen()) return true;
	}
	return false;
}

static const PlatformModalHooks kHooks = {
	[](int, const char *, const char *, char * path, int size, const char *)
	{
		++sFolderAsked;
		if (sFolderAnswer.empty()) return 0;
		snprintf(path, size, "%s", sFolderAnswer.c_str());
		return 1;
	},
	[](const char *, const char *, const char *) -> char *			// each path ends with a 0, and one more is at the end
	{
		if (sFilesAnswer.isEmpty()) return nullptr;
		const QByteArray all = sFilesAnswer.join(QChar(0)).toUtf8() + QByteArray(2, 0);
		return (char *) memcpy(malloc(all.size()), all.constData(), all.size());
	},
	[](const char * msg)
	{
		sAlerts << msg;
		if (IsCommandOpen()) sAlertsInCommand << msg;
		if (sWhileTold) sWhileTold();
	},
	[](const char * msg, const char *, const char *, const char * option) -> int
	{
		sQuestions << msg;
		sOption = option;
		sConfirmInCommand.push_back(IsCommandOpen());
		if (sWhileAsked) sWhileAsked();
		if (sAnswers.empty()) return sConfirmAnswer;
		return std::exchange(sAnswers, vector<int>(sAnswers.begin() + 1, sAnswers.end())).front();
	},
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
static QString		sScratch;
static const bool	sKeep = !QStringList({ "", "0" }).contains(qEnvironmentVariable("KEEP"));	// the scratch folder stays, with the packages of failed tests in "failed"
static bool			sFinished = false;		// not so if something calls exit()
static int			sFailed = 1;			// also if WED ends before the tests have run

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

static QDialog *	AnyDialog(void)				// that is shown
{
	for (QWidget * w : QApplication::topLevelWidgets())
		if (QDialog * d = qobject_cast<QDialog *>(w); d && d->isVisible()) return d;
	return nullptr;
}

static QDialog *	ShownDialog(void)			// null if there is none, or more than one
{
	QDialog * found = nullptr;
	for (QWidget * w : QApplication::topLevelWidgets())
		if (QDialog * d = qobject_cast<QDialog *>(w); d && d->isVisible())
		{
			if (found) return nullptr;
			found = d;
		}
	return found;
}

static void	CloseBox(QWidget * window)
{
	QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(window->windowHandle());
}
static void	CloseBox(XWin * w)		{ CloseBox(ImplOf(w)); }

#if HAS_GATEWAY
static WED_file_cache_request	TestRequest(const string& path)
{
	return WED_file_cache_request(cache_domain_airports_json, "test", sGateway->Url() + path);
}
#endif
static WED_file_cache_response	Loading(float progress)
{
	return WED_file_cache_response(progress, "", cache_error_type_none, "", cache_status_downloading);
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

#if LIN
extern "C" int wl_display_roundtrip(struct wl_display *);
#endif
static void	WaitForCompositor(void)							// Wayland only: until it has handled what WED has sent, and Qt has what it sent before that
{
#if LIN
	wl_display_roundtrip(qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->display());
#endif
}

// For a popup that has just been asked for: true if it opens and stays. On Wayland the compositor may give it the keyboard some time later, and if that comes when
// the popup is closed again, it looks like a change of window. KWin 5.24 often doesn't do it at all, so this waits only until the compositor has answered.
[[nodiscard]] static bool	PopupStays(std::function<bool(void)> is_open)
{
	const bool wayland = QGuiApplication::platformName() == "wayland";
	const auto popup = [&] { return is_open() ? QApplication::activePopupWidget() : nullptr; };
	if (!QTest::qWaitFor([&] { return popup() && (!wayland || popup()->windowHandle()->isExposed()); })) return false;
	for (int n = 0; wayland && n < 2; ++n)						// for its picture, and for what Qt asks back when it gets the keyboard
	{
		QCoreApplication::processEvents();
		WaitForCompositor();
	}
	QTest::qWait(50);
	return popup();												// not isExposed() again: that is false for a moment when it draws itself anew with the keyboard
}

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

// The middle of the first matching cell of the properties. Null if there is none.
static QPoint	FindCell(const Doc& doc, std::function<bool(const GUI_CellContent& c, const string& row_title)> match)
{
	vector<GUI_Table *> tables;
	Collect(doc.w, tables);
	for (GUI_Table * t : tables)
	{
		WED_PropertyTable * p = dynamic_cast<WED_PropertyTable *>(GeometryOf(*t));
		if (!p) continue;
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

// One command
static void	WED_SetProperty(WED_Thing * thing, const char * name, int value)
{
	PropertyVal_t val;
	val.prop_kind = prop_Bool;
	val.int_val = value;
	thing->StartCommand("Set property");
	thing->SetNthProperty(thing->FindProperty(name), val);
	thing->CommitCommand();
}

#define FILL(doc)	do { Fill(doc); if (QTest::currentTestFailed()) return; } while (0)

struct ButtonLayout : QProxyStyle {
	int layout;														// -1: that of the style below
	ButtonLayout(int l, QStyle * base = nullptr) : QProxyStyle(base), layout(l) { }
	int	styleHint(StyleHint h, const QStyleOption * o, const QWidget * w, QStyleHintReturn * r) const override { return h == SH_DialogButtonLayout && layout >= 0 ? layout : QProxyStyle::styleHint(h, o, w, r); }
};
struct AllButtonLayouts {											// also of dialogs that open while this lives: a later change would arrange their buttons again
	static inline ButtonLayout * sStyle = nullptr;					// stays: the style below can't go back to a life without it
	AllButtonLayouts(int layout)
	{
		if (!sStyle) qApp->setStyle(sStyle = new ButtonLayout(-1, qApp->style()));
		sStyle->layout = layout;
	}
	~AllButtonLayouts()		{ sStyle->layout = -1; }
};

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

static QToolButton *	StripButtonOf(QDockWidget * dock)		// at the edge of the window
{
	for (QToolBar * strip : dock->parentWidget()->findChildren<QToolBar *>())
		for (QToolButton * b : strip->findChildren<QToolButton *>())
			if (b->text() == dock->windowTitle()) return b;
	return nullptr;
}

static void	ToFront(QDockWidget * dock)					// if another tab covers it
{
	if (!dock || dock->isHidden() || dock->widget()->isVisible()) return;
	dock->raise();
	QTRY_VERIFY(dock->widget()->isVisible());
}

// The library panel of a document. Brings it to the front.
struct Library {
	QDockWidget *	dock;
	QLineEdit *		field = nullptr;
	QComboBox *		packs = nullptr;
	QTreeView *		list = nullptr;

	explicit Library(const Doc& doc) : dock(ImplOf(doc.w)->findChild<QDockWidget *>("library"))
	{
		if (!dock) return;
		ToFront(dock);
		field = dock->findChild<QLineEdit *>();
		packs = dock->findChild<QComboBox *>();
		list = dock->findChild<QTreeView *>();
	}
	bool		IsThere(void) const		{ return field && packs && list; }
	QStringList	Rows(void) const					// that aren't in a closed folder
	{
		QStringList rows;
		for (QModelIndex i = list->model()->index(0, 0); i.isValid(); i = list->indexBelow(i)) rows << i.data().toString();
		return rows;
	}
	bool		IsSelected(const char * name) const	{ return list->selectionModel()->isSelected(Index(name)); }
	QModelIndex	Index(const char * name) const		// the first of them, if it isn't in a closed folder
	{
		QModelIndex i = list->model()->index(0, 0);
		while (i.isValid() && i.data().toString() != name) i = list->indexBelow(i);
		return i;
	}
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
	void		Toggle(const char * name) const		// its triangle
	{
		const QRect r = Cell(name);
		Click(list->viewport(), QPoint(r.left() - list->indentation() / 2, r.center().y()));
	}
	QToolButton *	StripButton(void) const		{ return StripButtonOf(dock); }
	bool		ClickStrip(void) const
	{
		QToolButton * b = StripButton();
		if (b) Click(b, b->rect().center());
		return b;
	}
	Qt::DockWidgetArea	Side(void) const	{ return static_cast<QMainWindow *>(dock->parentWidget())->dockWidgetArea(dock); }
	// With the preview, which else still takes the room, and the hierarchy, a tab behind the library. If the library floats, both are closed: of two floating windows the wrong one can be active.
	void		Place(const QString& where) const
	{
		QMainWindow * w = static_cast<QMainWindow *>(dock->parentWidget());
		QDockWidget * preview = w->findChild<QDockWidget *>("library_preview"), * hierarchy = w->findChild<QDockWidget *>("hierarchy");
		if (where == "floating")
		{
			hierarchy->close();
			preview->close();
			dock->setFloating(true);
			return;
		}
		for (QDockWidget * d : { dock, preview })
		{
			if (where == "right")	w->addDockWidget(Qt::RightDockWidgetArea, d);
			if (where == "bottom")	w->addDockWidget(Qt::BottomDockWidgetArea, d);
			if (where == "closed")	d->close();
		}
		if (where == "closed") hierarchy->close();
		if (where == "right" || where == "bottom")
		{
			w->tabifyDockWidget(dock, hierarchy);
			dock->raise();
		}
	}
};

// The names of the undo steps that this makes, the oldest first. Also of one that changes nothing. Only for documents with less than 100 steps.
static QStringList	NewSteps(const Doc& doc, std::function<void(void)> what)
{
	vector<string> before, after;
	doc.d->GetUndoMgr()->GetUndoNames(before);
	what();
	QTest::qWait(50);
	doc.d->GetUndoMgr()->GetUndoNames(after);
	QStringList names;
	for (size_t n = before.size(); n < after.size(); ++n) names.prepend(QString::fromStdString(after[n - before.size()]));
	return names;
}

struct Heard : public GUI_Listener {					// what the archive tells, and what the document is then
	const Doc&				doc;
	int						changed = 0;
	vector<string>			ephemeral;
	bool					open = false;				// a command, at the last one
	explicit Heard(const Doc& d) : doc(d)				{ doc.d->GetArchive()->AddListener(this); }
	void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override
	{
		changed += msg == msg_ArchiveChanged;
		if (msg != msg_ArchiveChangedEphemerally) return;
		ephemeral.push_back(doc.Content());
		open = doc.d->GetUndoMgr()->IsCommandOpen();
	}
};

// The tree of a document. Brings it to the front.
struct Hierarchy {
	Doc						doc;
	QDockWidget *			dock;
	QLineEdit *				search = nullptr;
	QTreeView *				list = nullptr;
	WED_HierarchyModel *	model = nullptr;

	explicit Hierarchy(const Doc& d) : doc(d), dock(ImplOf(d.w)->findChild<QDockWidget *>("hierarchy"))
	{
		if (!dock) return;
		ToFront(dock);
		search = dock->findChild<QLineEdit *>();
		list = dock->findChild<QTreeView *>();
		model = static_cast<WED_HierarchyModel *>(list->model());
	}
	QModelIndex	Row(const string& name, int column = 0) const	{ return model->Find(doc.Find(name)->GetID(), column); }
	QStringList	Rows(void) const					// that aren't in a closed folder
	{
		QStringList rows;
		for (QModelIndex i = model->index(0, 0); i.isValid(); i = list->indexBelow(i)) rows << i.data().toString();
		return rows;
	}
	QPoint		At(const string& name, int column = 0) const		// in the window
	{
		list->scrollTo(Row(name, column));
		return list->viewport()->mapTo(ImplOf(doc.w), list->visualRect(Row(name, column)).center());
	}
	void		Click(const string& name, int column = 0, Qt::KeyboardModifiers m = Qt::NoModifier, Qt::MouseButton button = Qt::LeftButton) const
	{
		QTest::mouseClick(doc.Window(), button, m, At(name, column));
	}
	QPoint		BelowRows(int x) const				// in the empty area, in the window. x in the view.
	{
		QModelIndex last = model->index(0, 0);
		while (list->indexBelow(last).isValid()) last = list->indexBelow(last);
		return list->viewport()->mapTo(ImplOf(doc.w), QPoint(x, list->visualRect(last).bottom() + 20));
	}
	QLineEdit *	Editor(void) const					// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : list->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	void		Edit(const string& name) const		{ Edit(doc.Find(name)->GetID()); }
	void		Edit(int id) const					// selects it too
	{
		list->scrollTo(model->Find(id));
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, list->viewport()->mapTo(ImplOf(doc.w), list->visualRect(model->Find(id)).center()));
		QTest::keyClick(doc.Window(), APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(Editor());
	}
	bool		IsInView(const string& name) const	// not in a closed folder
	{
		const QRect row = list->visualRect(Row(name));
		return !row.isEmpty() && list->viewport()->rect().contains(row.center());
	}
	static set<string>	Names(const Doc& doc, const set<int>& ids)
	{
		set<string> names;
		for (int id : ids)
		{
			string name;
			dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id))->GetName(name);
			names.insert(name + " " + to_string(id));
		}
		return names;
	}
	set<string>	Selected(void) const				// in the document, with their IDs
	{
		vector<ISelectable *> all;
		WED_GetSelect(doc.d)->GetSelectionVector(all);
		set<int> ids;
		for (ISelectable * s : all) ids.insert(s->GetSelectionID());
		return Names(doc, ids);
	}
	set<string>	Marked(void) const	{ return Names(doc, model->GetIDs(list->selectionModel()->selection())); }		// in the tree
	bool		IsOnly(const string& name) const	{ return Marked() == Names(doc, { doc.Find(name)->GetID() }) && Selected() == Marked(); }
};

// The table of properties in a window of its own, with a field beside it for the focus
struct PropertyTable {
	Doc						doc;
	QWidget					window;
	QLineEdit *				away;
	WED_PropertyModel *		model;
	WED_PropertyView *		table;

	PropertyTable(const Doc& d, const QSize& size) : doc(d), away(new QLineEdit), model(new WED_PropertyModel(d.d->GetArchive(), d.d, &window)), table(new WED_PropertyView(model))
	{
		QVBoxLayout * column = new QVBoxLayout(&window);
		column->addWidget(away);
		column->addWidget(table);
		window.resize(size);
		model->Fill();
	}
	QModelIndex	Find(const string& name, int column = 0) const	{ return model->Find(model->GetID(column), name); }
	QPoint		At(const string& name, int column = 0) const		// in the window. For a check box the box, else the middle.
	{
		const QModelIndex at = Find(name, column);
		table->scrollTo(at);
		QStyleOptionViewItem cell;
		cell.initFrom(table);
		cell.widget = table;
		cell.rect = table->visualRect(at);
		if (!at.data(Qt::CheckStateRole).isValid()) return table->viewport()->mapTo(&window, cell.rect.center());
		cell.features |= QStyleOptionViewItem::HasCheckIndicator;
		return table->viewport()->mapTo(&window, table->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &cell, table).center());
	}
	void		Cell(const string& name, int column = 0, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::mouseClick(window.windowHandle(), Qt::LeftButton, m, At(name, column)); }
	// As a real mouse: what the window gets first goes to a popup as soon as one is open, and as a plain press. QTest::mouseDClick sends all to the window.
	void		Button(QEvent::Type type, const QPoint& at, ulong time) const
	{
		QWindow * to = (List() ? List() : &window)->windowHandle();
		const QPoint global = window.mapToGlobal(at);
		qt_handleMouseEvent(to, to->mapFromGlobal(global), global, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::LeftButton, type, Qt::NoModifier, int(time));
		QTest::lastMouseTimestamp = max(QTest::lastMouseTimestamp, int(time));
	}
	void		Click(const QPoint& at, ulong time) const
	{
		Button(QEvent::MouseButtonPress, at, time);
		Button(QEvent::MouseButtonRelease, at, time);
	}
	static ulong	NextTime(void)			{ return QTest::lastMouseTimestamp + 2 * QApplication::doubleClickInterval(); }		// no double click with the one before
	void		DoubleClick(const string& name, int column = 0) const
	{
		const QPoint at = At(name, column);
		const ulong time = NextTime();
		Click(at, time);
		Click(at, time + 50);
		QTest::lastMouseTimestamp = int(NextTime());
	}
	void		Key(int key, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::keyClick(window.windowHandle(), Qt::Key(key), m); }
	void		Type(const char * text) const	{ for (; *text; ++text) QTest::keyClick(window.windowHandle(), *text); }
	void		Leave(void) const		{ QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, away->geometry().center()); }
	QLineEdit *	Editor(void) const											// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : table->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	string		Current(void) const		{ return table->currentIndex().isValid() ? model->GetName(table->currentIndex().row()) : string(); }

	// The box of a choice, and its list, which is a popup
	QComboBox *	Box(void) const			{ return qobject_cast<QComboBox *>(WED_GetCellEditor(table)); }
	static QWidget *	List(void)		{ return QApplication::activePopupWidget(); }
	void		ListKey(int key, Qt::KeyboardModifiers m = Qt::NoModifier) const	// keyClick would go on with a window that is gone by then
	{
		if (!List()) return;
		qt_handleKeyEvent(List()->windowHandle(), QEvent::KeyPress, key, m);
		qt_handleKeyEvent(window.windowHandle(), QEvent::KeyRelease, key, m);
	}
	[[nodiscard]] bool	Lists(std::function<void(void)> open) const			// true if this opens the list
	{
		KeepPopup keep;
		open();
		if (!PopupStays([&] { return Box() && Box()->view()->window() == List(); })) return false;
		Box()->view()->setCurrentIndex(Box()->model()->index(Box()->currentIndex(), 0));		// the system can say that its mouse is over another one
		return true;
	}
	// The editor in a popup, and the list with check boxes in it
	WED_PopupEditor *	Popup(void) const		{ return dynamic_cast<WED_PopupEditor *>(WED_GetCellEditor(table)); }
	QListWidget *		Ticks(void) const		{ return Popup() ? qobject_cast<QListWidget *>(Popup()->Content()) : nullptr; }
	[[nodiscard]] bool	Pops(std::function<void(void)> open) const			// true if this opens the popup
	{
		KeepPopup keep;
		open();
		return PopupStays([&] { return Popup() && Popup()->Content()->window() == List(); });
	}
	WED_SignWidget *	Sign(void) const	{ return Popup() ? dynamic_cast<WED_SignWidget *>(Popup()->Content()) : nullptr; }
	void		TypeSign(const char * text) const		// into the popup
	{
		for (; *text && List(); ++text) QTest::keyClick(List()->windowHandle(), *text);
	}
	QStringList	Ticked(void) const
	{
		QStringList all;
		for (int n = 0; Ticks() && n < Ticks()->count(); ++n)
			if (Ticks()->item(n)->checkState() == Qt::Checked) all << Ticks()->item(n)->text();
		return all;
	}
	QListWidgetItem *	TickItem(const char * name) const	{ return Ticks()->findItems(name, Qt::MatchExactly).value(0); }
	QPoint		TickAt(const char * name, bool box) const			// in the popup: on the check box, or on the text
	{
		QListWidget * list = Ticks();
		list->scrollToItem(TickItem(name));
		const QRect row = list->visualItemRect(TickItem(name));
		return list->viewport()->mapTo(List(), QPoint(box ? row.left() + 10 : row.right() - 5, row.center().y()));
	}
	void		Tick(const char * name, bool box = false, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::mouseClick(List()->windowHandle(), Qt::LeftButton, m, TickAt(name, box)); }
	void		HeldKey(int key, Qt::KeyboardModifiers m = Qt::NoModifier, const char * text = "") const		// repeats, to whatever has the keyboard
	{
		for (int n = 0; n < 5; ++n)									// an odd number, as two ticks are none
		{
			QWindow * to = List() ? List()->windowHandle() : window.windowHandle();
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(to, QEvent::KeyPress, key, m, text, true);
			QTest::qWait(10);
		}
	}
	static void	ClickNow(QWindow * w, const QPoint& at, Qt::KeyboardModifiers m = Qt::NoModifier)		// and nothing from the event loop yet
	{
		for (bool down : { true, false })
			QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(w, at, w->mapToGlobal(at), down ? Qt::LeftButton : Qt::NoButton, Qt::LeftButton, down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease, m);
	}
	// On Wayland the window has the keyboard back only some time after a list is closed
	[[nodiscard]] bool	HasFocus(void) const	{ return QTest::qWaitFor([&] { return table->hasFocus() && QGuiApplication::focusWindow() == window.windowHandle(); }); }
	[[nodiscard]] bool	IsClosed(void) const	// and the window has the keyboard again
	{
		return QTest::qWaitFor([&] { return !List() && !WED_GetCellEditor(table) && QGuiApplication::focusWindow() == window.windowHandle(); });
	}
	void		Compose(const char * begun, const char * done) const	// what an input method sends, as for a dead key
	{
		QInputMethodEvent e(begun, {});
		e.setCommitString(done);
		QCoreApplication::sendEvent(table, &e);
	}
	void		Pick(int row, Qt::KeyboardModifiers m = Qt::NoModifier) const	// with the mouse. It has to come from somewhere else, as Qt takes a click right after the opening one for a double click.
	{
		QAbstractItemView * view = Box()->view();
		const QModelIndex at = view->model()->index(row, 0);
		view->scrollTo(at);
		QWindow * list = List()->windowHandle();
		const QPoint to = view->viewport()->mapTo(List(), view->visualRect(at).center());
		QTest::mouseMove(list, to + QPoint(40, 0));
		QTest::mouseMove(list, to);
		auto button = [&](QEvent::Type type, Qt::MouseButtons down)			// and nothing from the event loop yet
		{
			QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(list, to, list->mapToGlobal(to), down, Qt::LeftButton, type, m);
		};
		button(QEvent::MouseButtonPress, Qt::LeftButton);
		button(QEvent::MouseButtonRelease, Qt::NoButton);
	}
};

// Without a real drag, so on all systems. Qt refuses events without a source in InternalMove. Its rule that nothing can be dropped on what is dragged
// needs a source, so only a real drag shows that.
struct FakeDrag {
	const Hierarchy&			tree;
	std::unique_ptr<QMimeData>	data;

	explicit FakeDrag(const Hierarchy& t) : tree(t), data(t.model->mimeData({}))
	{
		tree.list->setDragDropMode(QAbstractItemView::DragDrop);
		QDragEnterEvent e(QPoint(5, 5), Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
	}
	~FakeDrag()
	{
		QDragLeaveEvent e;
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		tree.list->setDragDropMode(QAbstractItemView::InternalMove);
	}
	bool	Move(QPoint at) const							// true if it could be dropped there
	{
		QDragMoveEvent e(at, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		return e.isAccepted();
	}
	bool	Drop(QPoint at) const
	{
		QDropEvent e(at, Qt::MoveAction, data.get(), Qt::NoButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		return e.isAccepted();
	}
};

// The library's preview, a panel of its own
struct Preview {
	QDockWidget *		dock;
	QOpenGLWidget *		view = nullptr;
	QPushButton *		variant = nullptr;
	QLabel *			info = nullptr;
	QLabel *			hint = nullptr;

	explicit Preview(const Doc& doc) : dock(ImplOf(doc.w)->findChild<QDockWidget *>("library_preview"))
	{
		if (!dock) return;
		view = dock->widget()->findChild<QOpenGLWidget *>();
		variant = dock->widget()->findChild<QPushButton *>();
		info = dock->widget()->findChild<QLabel *>("info");
		hint = dock->widget()->findChild<QLabel *>("hint");
	}
	string	Shows(void) const	{ return static_cast<WED_LibraryPreviewWidget *>(dock->widget())->GetResource(); }
	void	Drag(Qt::MouseButton button, const QPoint& from, const QPoint& to) const
	{
		QWidget * window = view->window();
		QTest::mousePress(window->windowHandle(), button, Qt::NoModifier, view->mapTo(window, from));
		QTest::mouseMove(window->windowHandle(), view->mapTo(window, to));
		QTest::mouseRelease(window->windowHandle(), button, Qt::NoModifier, view->mapTo(window, to));
	}
};

struct KeepSettings {								// puts the preferences back at its end
	int		feet = gIsFeet, dms = gInfoDMS, size = gFontSize, ortho = gOrthoExport, moderator = gModeratorMode;
	string	url = gCustomSlippyMap;
	~KeepSettings()
	{
		gIsFeet = feet; gInfoDMS = dms; gFontSize = size; gOrthoExport = ortho; gModeratorMode = moderator; gCustomSlippyMap = url;
		XQt_MakeSharedCurrent();
		GUI_SetFontSizes(size);
		WED_Document::WriteGlobalPrefs();
	}
};

// How long actions take, in times that of a fixed piece of work of the same kind, only with Qt. So it doesn't matter how fast the machine is just now.
// An action may take 1.6 times as long as "usual". Other compilers get twice that, as their code may differ.
// Accessibility is off meanwhile. On Windows any program that looks at our windows turns it on, and a tree of Qt then makes a list of all that is selected,
// at each change of that: 27 ms for 50000 rows.
struct Timing {
	std::function<double(void)>	measure;			// does that work. ms
	std::function<void(void)>	draw;				// what still belongs to each action
	string						title;
	double						unit;
	map<string, double>			best, limit;
	bool						accessible = false;	// it was on

	Timing(std::function<double(void)> m, const string& t, std::function<void(void)> d = [] { }) : measure(m), draw(d), title(t)
	{
		NotAccessible();
		unit = measure();
	}
	~Timing()		{ if (accessible) QAccessible::setActive(true); }
	void		NotAccessible(void)
	{
		if (!QAccessible::isActive()) return;
		accessible = true;
		QAccessible::setActive(false);
	}
	void		Time(const string& what, double usual, std::function<void(void)> f)
	{
		NotAccessible();								// each time, as it can come back
		QElapsedTimer clock;
		clock.start();
		f();
		const double work = clock.nsecsElapsed() / 1e6;
		draw();
		const double all = clock.nsecsElapsed() / 1e6, before = unit;
		unit = measure();
		const double times = all / min(before, unit);
		fprintf(stderr, "TIME   : %6.1f ms, %.1f of them to draw, %.2f times the measure (%.1f ms): %s, %s\n", all, all - work, times, min(before, unit), what.c_str(), title.c_str());
		best[what] = best.count(what) ? min(best[what], times) : times;
		limit[what] = max(usual, 1.0) * 1.6 * (qEnvironmentVariableIsSet("CI") ? 2 : 1);
	}
	QStringList	Slow(void) const
	{
		QStringList all;
		for (auto& [what, times] : best) if (times > limit.at(what)) all << QString("%1: %2 times the measure, not %3").arg(QString::fromStdString(what)).arg(times).arg(limit.at(what));
		return all;
	}
	// Again if something was slow: it can be the machine. A laptop's processor ran at 1 GHz instead of 4 for 0.2 to 0.5 s now and then, and the
	// measures before and after such an action know nothing of it. Three times in a row that hit the same action, so each round starts later.
	bool		Again(int round) const
	{
		if (round && (round == 8 || Slow().isEmpty())) return false;
		QThread::msleep(200 * round);
		return true;
	}
};

struct Paints : public QObject {					// Qt sends them to an OpenGL widget only if its own picture is out of date
	int		count = 0;
	QRect	all_of;									// if set, only those that draw all of this. A scroll bar that fades draws its own strip.
	bool	eventFilter(QObject *, QEvent * e) override
	{
		if (e->type() == QEvent::Paint && (all_of.isNull() || QRegion(all_of).subtracted(static_cast<QPaintEvent *>(e)->region()).isEmpty())) ++count;
		return false;
	}
};

// Who asks for the frames of widgets that should be still: what happens between two of them, and from where each widget is marked as dirty
class FrameTrace : public QObject {
public:
	FrameTrace(const QWidgetList& watched) : mWatched(watched)
	{
		sTrace = this;
		QLoggingCategory::setFilterRules("qt.widgets.painting.info=true");		// "Marking ... dirty", straight from QWidget::update
		mBefore = qInstallMessageHandler(Message);
		qApp->installEventFilter(this);
	}
	~FrameTrace()
	{
		qInstallMessageHandler(mBefore);
		QLoggingCategory::setFilterRules(QString());
		sTrace = nullptr;
	}
	QString	Text(void) const			// a line each, as CI shows only three more
	{
		return QString("%1 frames, the last of %2; before it: %3").arg(mFrames).arg(mRegion, mEvents.join(", ")).left(1100) + "\n   " + mStacks.join("\n   ");
	}

private:

	bool	eventFilter(QObject * o, QEvent * e) override
	{
		if (e->type() == QEvent::Paint && mWatched.contains(o))
		{
			++mFrames;
			mRegion = QString("%1 with ").arg(o->metaObject()->className()) + QTest::toString(static_cast<QPaintEvent *>(e)->region().boundingRect());
			mEvents.swap(mSince);
			mSince.clear();
		}
		const QString what = QString("%1 of %2 %3").arg(QMetaEnum::fromType<QEvent::Type>().valueToKey(e->type()), o->metaObject()->className(), o->objectName());
		if (mSince.size() < 40 && !mSince.contains(what)) mSince << what;
		return false;
	}
	static void	Message(QtMsgType type, const QMessageLogContext& at, const QString& text)
	{
		if (!sTrace || !at.category || strcmp(at.category, "qt.widgets.painting"))
		{
			if (sTrace) sTrace->mBefore(type, at, text);
			return;
		}
		if (!text.startsWith("Marking") || !text.contains("dirty") || sTrace->mStacks.size() == 3) return;
		QString line = text.left(300) + ": ";
#if !IBM
		void * frames[40];
		const int count = backtrace(frames, 40);
		char ** names = backtrace_symbols(frames, count);
		for (int n = 2; n < count; ++n)
		{
			const QStringList words = QString(names[n]).replace('(', ' ').replace('+', " + ").simplified().split(' ');
			const int plus = words.indexOf("+");
			const QByteArray name = plus > 0 ? words[plus - 1].toLatin1() : QByteArray();
			char * plain = abi::__cxa_demangle(name.data(), nullptr, nullptr, nullptr);
			line += QString(plain ? plain : name.data()).section('(', 0, 0).left(60) + " < ";
			free(plain);
		}
		free(names);
#endif
		line = line.left(1100);
		if (!sTrace->mStacks.contains(line)) sTrace->mStacks << line;
	}

	static inline FrameTrace *	sTrace = nullptr;
	QWidgetList			mWatched;
	QtMessageHandler	mBefore;
	int					mFrames = 0;
	QString				mRegion;
	QStringList			mEvents, mSince, mStacks;
};

#if LIN
// How often something has read the list of files in a folder: that is how WED looks for a file in other upper and lower case
struct FolderReads {
	int				fd = inotify_init1(IN_NONBLOCK);

	explicit FolderReads(const QString& folder)		{ inotify_add_watch(fd, qPrintable(folder), IN_OPEN | IN_CLOSE_NOWRITE | IN_ONLYDIR); }	// closing too: of several equal events in a row Linux keeps one
	~FolderReads()		{ close(fd); }
	int				Count(void)						// since the last call
	{
		alignas(inotify_event) char events[65536];
		int count = 0;
		for (ssize_t size; (size = read(fd, events, sizeof(events))) > 0; )
			for (const char * at = events; at < events + size; at += sizeof(inotify_event) + ((const inotify_event *) at)->len)
			{
				const inotify_event * e = (const inotify_event *) at;
				count += (e->mask & IN_OPEN) && (e->mask & IN_ISDIR) && !e->len;
			}
		return count;
	}
};
#endif

// Another scenery pack with a library, as long as this exists
struct ExtraLibrary {
	QDir			dir;

	ExtraLibrary(std::initializer_list<pair<const char *, QByteArray> > files, const char * folder = "Custom Scenery/ExtraLib") :
		dir(sScratch + "/xp/" + folder)
	{
		dir.mkpath(".");
		for (auto& f : files)
		{
			QFile file(dir.filePath(f.first));
			if (file.open(QIODevice::WriteOnly)) file.write(f.second);
		}
		gPackageMgr->Rescan(true);
	}
	~ExtraLibrary()		{ dir.removeRecursively(); gPackageMgr->Rescan(true); }
};

template<class T> static T *	FindEditor(const Doc& doc)		// an open one, in the pane that covers the whole window
{
	for (int n = 0; n < doc.w->CountChildren(); ++n)
		for (int m = 0; m < doc.w->GetNthChild(n)->CountChildren(); ++m)
			if (T * e = dynamic_cast<T *>(doc.w->GetNthChild(n)->GetNthChild(m))) return e;
	return nullptr;
}

static string	NewPackage(void)
{
	string name;
	gPackageMgr->GetNthPackageName(gPackageMgr->CreateNewCustomPackage(), name);
	return name;
}

// The start window
struct Start {
	XWinQtImpl *		im;
	QPushButton *		choose_first = Find<QPushButton>("choose_first");
	QPushButton *		choose_folder = Find<QPushButton>("choose_folder");
	QPushButton *		new_package = Find<QPushButton>("new_package");
	QPushButton *		open_package = Find<QPushButton>("open_package");
	QLabel *			folder = Find<QLabel>("folder");
	QLabel *			text = Find<QLabel>("text");
	QTreeView *			list = Find<QTreeView>("packages");

	explicit Start(XWin * w) : im(ImplOf(w))
	{
		list->setStyleSheet("activate-on-singleclick: 0");		// whatever the desktop is set to
		Front();
	}
	template<class T> T *	Find(const char * name) const
	{
		T * found = im->findChild<T *>(name);
		if (!found) qFatal("the start window has no %s", name);
		return found;
	}
	void		Front(void) const
	{
		QCoreApplication::processEvents();		// Windows may have said more than Qt has read yet. If a document has just closed, all this still shows the state before it opened.
		if (QGuiApplication::focusWindow() != im->windowHandle())		// else KWin can take the focus away from it on X11
		{
			im->raise();
			im->activateWindow();
		}
		QVERIFY(QTest::qWaitForWindowActive(im->windowHandle()));
		QTRY_COMPARE(QApplication::activeWindow(), im);
	}
	int			Row(const string& name) const
	{
		for (int row = 0; row < list->model()->rowCount(); ++row)
			if (list->model()->index(row, 0).data().toString().toStdString() == name) return row;
		return -1;
	}
	QStringList	Names(void) const
	{
		QStringList names;
		for (int row = 0; row < list->model()->rowCount(); ++row) names << list->model()->index(row, 0).data().toString();
		return names;
	}
	QString		State(const string& name) const		{ return list->model()->index(Row(name), 2).data().toString(); }
	string		Selected(void) const
	{
		const QModelIndexList rows = list->selectionModel()->selectedRows();
		return rows.isEmpty() ? string() : rows[0].data().toString().toStdString();
	}
	QString		Path(const string& name) const		{ return QString::fromStdString(gPackageMgr->ComputePath(name, "")); }
	bool		IsFolder(const string& name) const	{ return QFileInfo(Path(name)).isDir(); }
	QPoint		At(const string& name, int column = 0) const
	{
		const QModelIndex at = list->model()->index(Row(name), column);
		list->scrollTo(at);
		return list->visualRect(at).center();
	}
	void		Pick(const string& name) const		{ QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, At(name)); }
	void		DoubleClick(const string& name) const	// the event loop runs between the clicks, as with a real mouse
	{
		const QPoint at = At(name);
		QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTest::qWait(30);
		QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	}
	void		StartEdit(const string& name) const		// a click on the selected row would hold F2 back
	{
		if (Selected() != name) Pick(name);
		QTest::keyClick(list, APL ? Qt::Key_Return : Qt::Key_F2);
	}
	QLineEdit *	Editor(void) const					// a closed one is hidden, and deleted later
	{
		for (QLineEdit * e : list->viewport()->findChildren<QLineEdit *>()) if (!e->isHidden()) return e;
		return nullptr;
	}
	void		Rename(const string& name, const string& to) const
	{
		StartEdit(name);
		QVERIFY(Editor());
		Editor()->setText(QString::fromStdString(to));
		QTest::keyClick(Editor(), Qt::Key_Return);
	}
};

// Another X-Plane folder. The one from before comes back at its end.
struct OtherFolder {
	QTemporaryDir	dir;
	string			home;

	OtherFolder()
	{
		gPackageMgr->GetXPlaneFolder(home);
		const QDir root(dir.path());
		root.mkpath("Custom Scenery/Other one");
		root.mkpath("Resources/default scenery");
		QFile log(root.filePath("Log.txt"));
		if (log.open(QIODevice::WriteOnly)) log.write("X-Plane 12.3.4 (build 1)\n");
	}
	~OtherFolder()
	{
		WED_Document::TryCloseAll();
		gPackageMgr->SetXPlaneFolder(home);
	}
};

// A window with a text field, alone or in another widget
struct FieldWindow : public XWin, public GUI_Commander {
	QLineEdit *		field = new QLineEdit("text");
	GUI_QtFocus *	focus;

	explicit FieldWindow(bool alone) : XWin(0, "Field", xwin_style_visible | xwin_style_resizable, 50, 50, 400, 300), GUI_Commander(gApplication)
	{
		QWidget * all = field;
		if (!alone) (new QVBoxLayout(all = new QWidget))->addWidget(field);
		SetWidget(all);
		focus = new GUI_QtFocus(this, all);
		FocusChain(1);
	}
	~FieldWindow()						{ delete focus; }
	bool	Closed(void) override		{ return false; }
	void	Activate(void) override	{ FocusChain(1); }
	int		AcceptTakeFocus(void) override	{ return 1; }
	XWinQtImpl *	Impl(void) const	{ return mImpl; }
};

#if !IBM
static int			sDiskFull = 0;				// how often a write has failed
static bool			sFullForAMoment = false;
static std::function<void()>	sWhileSaving;	// called when the first write fails, so in the middle of saving. May read files, not write any.

// Saving fails while this exists. Only call WED meanwhile, no event loop: the limits are for the whole program.
struct FailingDisk {
	bool			root = false;				// this user can write everywhere
	rlimit			size, open;
	FILE *			log = gLogFile;
	std::map<QString, QFile::Permissions>	before;

	FailingDisk(const QString& how, const QStringList& folders)
	{
		getrlimit(RLIMIT_FSIZE, &size);
		getrlimit(RLIMIT_NOFILE, &open);
		gLogFile = nullptr;						// the limit is for this file too
		sDiskFull = 0;
		rlimit less = size;
		less.rlim_cur = how == "full" ? 0 : 2000;
		sFullForAMoment = how == "full for a moment";
		signal(SIGXFSZ, [](int)					// comes from inside of write()
		{
			if (++sDiskFull == 1 && sWhileSaving) sWhileSaving();
			if (!sFullForAMoment) return;
			rlimit l;
			getrlimit(RLIMIT_FSIZE, &l);
			l.rlim_cur = l.rlim_max;
			setrlimit(RLIMIT_FSIZE, &l);
		});
		if (how.startsWith("full"))			setrlimit(RLIMIT_FSIZE, &less);
		if (how == "can't open")
		{
			less = open;
			less.rlim_cur = dup(0);				// the next free number
			::close(less.rlim_cur);
			setrlimit(RLIMIT_NOFILE, &less);
		}
		if (how.contains("read-only"))
			for (const QString& folder : folders)
			{
				if (how == "read-only") for (const QFileInfo& f : QDir(folder).entryInfoList(QDir::Files)) Protect(f.filePath(), QFile::ReadOwner);
				Protect(folder, QFile::ReadOwner | QFile::ExeOwner);
				root = root || QFileInfo(folder).isWritable();
			}
	}
	void	Protect(const QString& path, QFile::Permissions p)
	{
		before[path] = QFile::permissions(path);
		QFile::setPermissions(path, p);
	}
	~FailingDisk()
	{
		setrlimit(RLIMIT_FSIZE, &size);
		setrlimit(RLIMIT_NOFILE, &open);
		signal(SIGXFSZ, SIG_DFL);
		sWhileSaving = nullptr;
		gLogFile = log;
		for (auto& b : before) QFile::setPermissions(b.first, b.second);		// the folder comes first
	}
};
#endif

#if IBM
// As long as this exists, no other handle can read or write the bytes from there on. WED's reads and writes fail then, though it can open the file.
struct LockedBytes {
	HANDLE		file;
	OVERLAPPED	from = { };
	bool		locked;

	LockedBytes(const QString& path, DWORD first) :
		file(CreateFileW((const wchar_t *) path.utf16(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr))
	{
		from.Offset = first;
		locked = LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1 << 30, 0, &from);
	}
	~LockedBytes()		{ CloseHandle(file); }
};

// Another program that uses the file, and lets others only do what's in share
struct HeldFile {
	HANDLE		file;

	HeldFile(const QString& path, DWORD share) : file(CreateFileW((const wchar_t *) path.utf16(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr)) { }
	~HeldFile()			{ Release(); }
	bool	Works(void) const	{ return file != INVALID_HANDLE_VALUE; }
	void	Release(void)
	{
		if (Works()) CloseHandle(file);
		file = INVALID_HANDLE_VALUE;
	}
};
#endif

static const char * const	kNewFile = "earth.wed.new", * const kOldFile = "earth.wed.old";		// only there while WED saves

static bool	RunIcacls(const QStringList& args, QString * said = nullptr)		// permissions on Windows
{
	QProcess icacls;
	icacls.start("icacls", args);
	const bool ok = icacls.waitForFinished(10000) && icacls.exitStatus() == QProcess::NormalExit && icacls.exitCode() == 0;
	if (said) *said = QString::fromLocal8Bit(icacls.readAllStandardOutput());
	return ok;
}

// No new files in a folder while this exists, but those that are there can be changed
struct NoNewFiles {
	QString		folder;

	explicit NoNewFiles(const QString& f) : folder(f)
	{
#if IBM
		RunIcacls({ QDir::toNativeSeparators(folder), "/deny", "*S-1-1-0:(WD)" });
#else
		QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);
#endif
	}
	~NoNewFiles()
	{
#if IBM
		RunIcacls({ QDir::toNativeSeparators(folder), "/remove:d", "*S-1-1-0" });
#else
		QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
#endif
	}
	bool	Works(void) const
	{
		QFile f(folder + "/try.txt");
		if (!f.open(QIODevice::WriteOnly)) return true;
		f.remove();
		return false;
	}
};

// earth.wed.xml can't be replaced, moved or deleted while this exists, but it can be written to. New files can be made.
struct NoReplacing {
	QString		folder, main;

	NoReplacing(const QString& f, bool new_ones) : folder(QDir::toNativeSeparators(f)), main(QDir::toNativeSeparators(f + "/earth.wed.xml"))
	{
#if IBM
		RunIcacls({ folder, "/deny", "*S-1-1-0:(DC)" });
		if (new_ones)	RunIcacls({ folder, "/deny", "*S-1-1-0:(OI)(IO)(DE)" });		// the same for each new file
		else			RunIcacls({ main, "/deny", "*S-1-1-0:(DE)" });
#else
		gFileStepHook = [](const char * what, const char * path)
			{ return (!strcmp(what, "replace") || !strcmp(what, "rename")) && QString(path).endsWith("earth.wed.xml") ? EPERM : 0; };
#endif
	}
	~NoReplacing()
	{
#if IBM
		RunIcacls({ folder, "/remove:d", "*S-1-1-0" });
		RunIcacls({ main, "/remove:d", "*S-1-1-0" });
#else
		gFileStepHook = nullptr;
#endif
	}
	bool	Works(void) const
	{
#if IBM
		if (MoveFileW((const wchar_t *) main.utf16(), (const wchar_t *) (main + "x").utf16()))
		{
			MoveFileW((const wchar_t *) (main + "x").utf16(), (const wchar_t *) main.utf16());
			return false;
		}
#endif
		return true;
	}
};

static std::function<void()>	sWhileWriting;		// called by a SaveHook, so in the middle of saving

// An object that takes part in the saving. In the file it's a group.
struct SaveHook : public WED_Group {
	SaveHook(WED_Archive * a) : WED_Group(a, a->NewID()) { }
	void	AddExtraXML(WED_XMLElement * e) override
	{
		WED_Group::AddExtraXML(e);
		if (sWhileWriting) sWhileWriting();
	}
	static void	AddTo(WED_Document * d)
	{
		WED_Thing * world = WED_GetWorld(d);
		world->StartCommand("Add a hook");
		SaveHook * hook = new SaveHook(world->GetArchive());
		hook->PostCtor();
		hook->SetName("Hook");
		hook->SetParent(world, world->CountChildren());
		world->CommitCommand();
	}
};

#define NEED_SCREEN(w, h) \
	do { const QSize has = QGuiApplication::primaryScreen()->availableGeometry().size(); \
		 if (has.width() < w || has.height() < h) \
			QSKIP(qPrintable(QString("NOT TESTED: the screen has room for %1 x %2, this needs %3 x %4").arg(has.width()).arg(has.height()).arg(w).arg(h))); } while (0)

class RunningWEDTests : public QObject {
	Q_OBJECT

	typedef std::filesystem::path	Path;

	QTimer			mWatchdog;
	WED_StartWindow *	mStart = nullptr;
	set<Path>		mScenery;				// what is in Custom Scenery at the start
	int				mFailed = 0;

	// The one that RunWED made, wherever WED's own is now: tests change that. Empty if a link would lead out of it.
	static Path	CustomScenery(void)
	{
		std::error_code err;
		const Path scratch = std::filesystem::canonical(sScratch.toStdU16String(), err);
		if (err) return Path();
		const Path folder = std::filesystem::canonical(scratch / "xp" / "Custom Scenery", err);
		return !err && folder == scratch / "xp" / "Custom Scenery" ? folder : Path();
	}
	static set<Path>	InCustomScenery(void)
	{
		set<Path> all;
		std::error_code err;
		for (const auto& f : std::filesystem::directory_iterator(CustomScenery(), err)) all.insert(f.path().filename());
		return all;
	}
	// Each scan reads the whole folder for every file that a package doesn't have. With hundreds of packages that more than doubled the time of a run.
	void	DeleteNewScenery(void)
	{
		const Path folder = CustomScenery();
		QVERIFY(!folder.empty());
		const Path failed = folder.parent_path().parent_path() / "failed" / (to_string(mFailed) + " " + QTest::currentTestFunction());
		const bool keep = sKeep && QTest::currentTestFailed();
		mFailed += keep;
		std::error_code err;
		if (keep) std::filesystem::create_directories(failed, err);
		bool changed = false;
		for (const Path& name : InCustomScenery())
		{
			if (mScenery.count(name)) continue;
			if (keep)	std::filesystem::rename(folder / name, failed / name, err);
			else		std::filesystem::remove_all(folder / name, err);		// of a link only the link
			if (err) qWarning("can't remove a package: %s", err.message().c_str());	// Windows, if something still reads it. The next cleanup tries again.
			changed = true;
		}
		if (changed) gPackageMgr->Rescan();
	}

	// For documents without a place of their own. Else they take that of the last one saved, so of another test, and it often fills the
	// screen: slow to draw without a graphics card. 0: as if WED has never saved one.
	static void	SetDefaultWindow(int w, int h)
	{
		const pair<const char *, int> prefs[] = { { "x_loc", 100 }, { "y_loc", 100 }, { "width", w }, { "height", h }, { "maximized", 0 },
			{ "main_split", w / 5 }, { "main_split2", w * 2 / 3 }, { "prop_split", h / 2 }, { "prev_split", h / 3 } };
		for (auto& p : prefs) GUI_SetPrefString("doc_prefs", (string("window/") + p.first).c_str(), to_string(p.second).c_str());
		XQt_MakeSharedCurrent();				// it makes the fonts anew
		WED_Document::ReadGlobalPrefs();
	}

	Doc		NewDoc(void)
	{
		Doc doc;
		gPackageMgr->Rescan();
		doc.name = NewPackage();
		gPackageMgr->Rescan();
		Open(doc);
		// It takes the last saved view, which can be so wide that points 60 pixels apart are the same one
		if (doc.w) doc.w->GetMapPane()->GetMap()->ZoomShowArea(-10, -10, 10, 10);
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

	// Only makes sure that the document has the keyboard, and asks for it if need be. So it doesn't show that WED itself has activated the window.
	void	Front(const Doc& doc)
	{
		XWinQtImpl * im = ImplOf(doc.w);
		if (im->isMinimized()) im->setWindowState(im->windowState() & ~Qt::WindowMinimized);		// some window managers do that to it with its dialog
		if (!HasFocus(im)) im->raise();
		if (QGuiApplication::platformName() == "wayland") WaitForCompositor();	// under load KWin can say nothing for 13 s when the first windows open
		QTRY_VERIFY2(HasFocus(im) || AskForFocus(im), qPrintable(WhoHasFocus()));
		QTRY_VERIFY(im->ready && (QApplication::activeWindow() == im || AskForFocus(im)));		// a floating panel can become active after it
		WaitForFrame(doc);
		QTRY_VERIFY(QApplication::activeWindow() == im || AskForFocus(im));		// on X11 KWin can carry out late what Qt has asked for a dialog that opened just before
		QVERIFY(doc.w->IsFocusedChain());								// WED's own focus, which the keys follow
	}

	// For Qt a floating panel is also active while its window is, and on Wayland and Windows the other way round
	static bool	HasFocus(QWidget * window) { return QGuiApplication::focusWindow() == window->windowHandle(); }

	static QString	WhatIsOpen(void)				// for whoever can't look at the screen
	{
		auto name = [](const QWidget * w) { return w ? QString("%1 \"%2\"").arg(w->metaObject()->className(), w->objectName()) : QString("none"); };
		return QString("%1; widget with the focus: %2, popup: %3, modal: %4").arg(WhoHasFocus(), name(QApplication::focusWidget()), name(QApplication::activePopupWidget()),
			name(QApplication::activeModalWidget()));
	}
	static QString	WhoHasFocus(void)
	{
		QString all = "focus: " + (QGuiApplication::focusWindow() ? QGuiApplication::focusWindow()->title() : QString("no window")) + "; there are";
		for (QWindow * w : QGuiApplication::topLevelWindows())
			if (w->isVisible()) all += QString(" \"%1\" (%2%3)").arg(w->title(), w->isExposed() ? "" : "not exposed ", QDebug::toString(w->windowStates()));
		return all;
	}

	// For use in QTRY_VERIFY. Not each time it looks: a new request makes the last one void on Wayland, so if they come faster than KWin answers,
	// it carries out none.
	static bool	AskForFocus(QWidget * window)
	{
		static QElapsedTimer last;
		static QPointer<QWidget> asked;
		if (asked == window && last.isValid() && !last.hasExpired(250)) return false;
		window->activateWindow();
		asked = window;
		last.start();
		return false;
	}

	// Most systems activate a new window, but some time after it is there. If that comes only once the test has hidden or deleted it again, none is
	// active. On Wayland it can stay so for Qt although KWin has given the focus back.
	static void	WaitForSystem(QWidget * window)
	{
		(void) QTest::qWaitFor([&] { return HasFocus(window); }, 1000);			// not all systems do
	}

	// Until nothing has drawn for so many ms. False if that never comes: then the counts say nothing about what the test does next.
	[[nodiscard]] static bool	WaitUntilStill(std::initializer_list<Paints *> all, int quiet = 100)
	{
		return QTest::qWaitFor([&]
		{
			for (Paints * p : all) p->count = 0;
			QTest::qWait(quiet);
			return std::none_of(all.begin(), all.end(), [](Paints * p) { return p->count; });
		});
	}

	static void	WaitForFrame(const Doc& doc)		// that shows what is there now
	{
		Paints paints;
		QWidget * content = ImplOf(doc.w)->content;
		content->installEventFilter(&paints);
		content->update();
		QVERIFY(QTest::qWaitFor([&] { return paints.count > 0; }));
	}

	// Before that a new size counts as the system's doing: see GUI_Window::GLReshaped
	void	WaitUntilOpened(const Doc& doc)
	{
		const std::chrono::steady_clock::time_point never;
		QTRY_VERIFY(DrawnAt(*doc.w) != never && std::chrono::steady_clock::now() - DrawnAt(*doc.w) > std::chrono::seconds(1));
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
		WaitForFrame(doc);
	}

	// Gives the airport this ID and no codes of its own, and selects it
	void	SelectAirport(const Doc& doc, const string& id)
	{
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		for (int key : { wed_AddMetaDataICAO, wed_AddMetaDataFAA, wed_AddMetaDataLocal }) QVERIFY(!apt->ContainsMetaDataKey(key));
		apt->StartOperation("Select");
		apt->SetICAO(id);
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
	}
#define SELECT_AIRPORT(doc, id)	do { SelectAirport(doc, id); if (QTest::currentTestFailed()) return; } while (0)

	static void	CloseExtraWindows(const vector<XWinQtImpl *>& keep)
	{
		if (QWidget * p = QApplication::activePopupWidget()) p->close();
		for (XWinQtImpl * im : Windows())
			if (std::find(keep.begin(), keep.end(), im) == keep.end() && im->owner)
			{
				if (GUI_Destroyable * d = dynamic_cast<GUI_Destroyable *>(im->owner)) d->AsyncDestroy();
				else if (!dynamic_cast<WED_DocumentWindow *>(im->owner)) im->hide();
			}
		while (QDialog * d = AnyDialog()) delete d;
	}

	static QString	Backup(string file)			{ return QString::fromStdString(file.insert(file.size() - 4, ".bak")); }
	static QByteArray	ReadAll(const string& path)
	{
		QFile f(QString::fromStdString(path));
		return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
	}
	static void	CutFile(const string& path)		// in the middle, as after a full disk
	{
		QFile f(QString::fromStdString(path));
		QVERIFY(f.size() > 100 && f.resize(f.size() / 2));
	}
	static map<QString, QByteArray>	Files(const QString& folder)
	{
		map<QString, QByteArray> all;
		for (const QString& f : QDir(folder).entryList(QDir::Files | QDir::Hidden)) all[f] = ReadAll((folder + "/" + f).toStdString());
		return all;
	}
	static int	CountUndos(const Doc& doc)
	{
		vector<string> names;
		doc.d->GetUndoMgr()->GetUndoNames(names);
		return names.size();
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
			QVERIFY2(e.flags & (gui_ControlFlag | gui_OptionAltFlag), ("a plain key would also do this from a panel: " + e.label).c_str());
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

			QWidgetList shown;
			for (QWidget * w : QApplication::topLevelWidgets()) if (w->isVisible()) shown << w;
			int key = e.key == GUI_KEY_UP ? Qt::Key_Up : e.key == GUI_KEY_DOWN ? Qt::Key_Down : e.key;
			doc.Key(key, Modifiers(e.flags));
			QTest::qWait(20);
			++count;

			QVERIFY2(doc.IsOpen(), e.label.c_str());
			bool changed = doc.Content() != before || doc.d->GetArchive()->IsDirty() != dirty;
			QVERIFY2(!changed || allowed, ("changes the document without being allowed: " + e.label).c_str());
			QVERIFY2(!gApplication->IsDeferring(), e.label.c_str());

			QList<QPointer<QWidget>> now;		// the waiting can delete some
			for (QWidget * w : QApplication::topLevelWidgets()) now << w;
			for (const QPointer<QWidget>& w : now)
				if (w && w->isVisible() && w->windowType() != Qt::Popup && !shown.contains(w.data())) WaitForSystem(w);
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
			if (QTest::currentTestFailed()) fprintf(stderr, "after %s\n", e.label.c_str());
		});
		QVERIFY(QTest::currentTestFailed() || count > 30);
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

	// Opens the name in the Selection tab, with all of the text selected
	void	EditName(const Doc& doc, const char * what)
	{
		doc.Select(what);
		QTest::qWait(50);
		const QPoint name = FindCell(doc, [=](const GUI_CellContent& c, const string&) { return c.text_val == what; });
		QVERIFY(!name.isNull());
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
		connect(&mWatchdog, &QTimer::timeout, [this]				// it runs in a loop, maybe one that never ends, or the test is only slow
		{
			fprintf(stderr, "FAIL!  : RunningWEDTests::%s(%s) takes longer than %d s\n", QTest::currentTestFunction(), QTest::currentDataTag() ? QTest::currentDataTag() : "", mWatchdog.interval() / 1000);
			fprintf(stderr, "STATE  : %s\n", qPrintable(WhatIsOpen()));
			fflush(nullptr);
			_Exit(1);
		});
		mStart = FindWindow_<WED_StartWindow>();
		QVERIFY(mStart);
		mScenery = InCustomScenery();
		QCOMPARE(mScenery, set<Path>{ "TestLib" });
		const QSize screen = QGuiApplication::primaryScreen()->availableGeometry().size();
		fprintf(stderr, "SCREEN : room for %d x %d, scale %g\n", screen.width(), screen.height(), QGuiApplication::primaryScreen()->devicePixelRatio());
		XQt_MakeSharedCurrent();
		fprintf(stderr, "OPENGL : %s\n", (const char *) glGetString(GL_RENDERER));		// WED's own log has it too, but that isn't shown
	}
	void init()
	{
		SayRow();
		mWatchdog.start(120000);
		SetDefaultWindow(800, 500);
		sSavePrompts = 0;
		sSaveAnswers.clear();
		sAlerts.clear();
		sQuestions.clear();
		sAnswers.clear();
		sConfirmAnswer = 0;
		sConfirmInCommand.clear();
		sAlertsInCommand.clear();
		sOption.clear();
		sWhileAsked = nullptr;
		sWhileTold = nullptr;
		sFolderAsked = 0;
		sFolderAnswer.clear();
		sFilesAnswer.clear();
#if HAS_GATEWAY
		sGateway->hold = false;					// a test that failed may have left them
		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
#endif
		WED_Download::sAsk = nullptr;
	}
	void cleanup()
	{
		gFileStepHook = nullptr;
		sWhileWriting = nullptr;
		// CI shows the longest ones
		if (const int ms = mWatchdog.interval() - mWatchdog.remainingTime(); ms > 3000)
			fprintf(stderr, "TIME   : %6d ms %s(%s)\n", ms, QTest::currentTestFunction(), QTest::currentDataTag() ? QTest::currentDataTag() : "");
		static QByteArray shown;		// once for each function, or a test with many rows would leave no room in CI's list of failures
		if (QTest::currentTestFailed() && shown != QTest::currentTestFunction())
		{
			shown = QTest::currentTestFunction();
			fprintf(stderr, "STATE  : %s\n", qPrintable(WhatIsOpen()));
		}
		if (sQuitTested) return;
		// A popup or a button that a failed test has left would take the clicks and hold back the commands of all that follow
		for (int n = 0; n < 10 && QApplication::activePopupWidget(); ++n) QApplication::activePopupWidget()->close();
		for (Qt::MouseButton b : { Qt::LeftButton, Qt::RightButton, Qt::MiddleButton })
			if ((QTestPrivate::qtestMouseButtons | QGuiApplication::mouseButtons()) & b) QTest::mouseRelease(ImplOf(mStart)->windowHandle(), b);
		XWinQtImpl::LoseAnyGrab();
		vector<XWinQtImpl *> keep;
		for (XWinQtImpl * im : Windows())
			if (im->owner == mStart || dynamic_cast<WED_DocumentWindow *>(im->owner)) keep.push_back(im);
		CloseExtraWindows(keep);
		CloseAll();
		DeleteNewScenery();
		GUI_SetPrefString("qt", "document_panels", "");
		QTRY_COMPARE(Windows(), vector<XWinQtImpl *>{ ImplOf(mStart) });
	}

	void nothingIsOpenAfterTheTest_data()						// each one looks at what cleanup has left of the one before
	{
		QTest::addColumn<QString>("leave");
		for (const char * l : { "popups", "button", "button past QTest", "nothing" }) QTest::newRow(l) << l;
	}
	void nothingIsOpenAfterTheTest()
	{
		QFETCH(QString, leave);
		if (leave == "popups") NEED_POPUPS();
		QVERIFY(!QApplication::activePopupWidget());
		QVERIFY(!XWin::IsBusy() && !gApplication->IsDeferring());
		QCOMPARE(QGuiApplication::mouseButtons(), Qt::MouseButtons(Qt::NoButton));
		Doc doc = NewDoc();
		FILL(doc);													// with a command that would wait for the button
		if (leave.startsWith("button"))
		{
			int b[4];
			doc.w->GetMapPane()->GetMap()->GetBounds(b);
			const QPoint at = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
			if (leave == "button")	QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			else					qt_handleMouseEvent(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress, Qt::NoModifier, ++QTest::lastMouseTimestamp);
			QVERIFY(XWin::IsBusy());
		}
		if (leave != "popups") return;
		for (int n = 0; n < 2; ++n)
		{
			QWidget * popup = new QWidget(ImplOf(mStart), Qt::Popup);			// not of the document, or it would go with that
			popup->setAttribute(Qt::WA_DeleteOnClose);
			popup->show();
		}
	}

	void packagesAreGoneAfterTheTest_data()						// the second one looks at what cleanup has left of the first
	{
		QTest::addColumn<bool>("after");
		QTest::newRow("test") << false;
		QTest::newRow("after it") << true;
	}
	void packagesAreGoneAfterTheTest()
	{
		QFETCH(bool, after);
		const Path other = CustomScenery().parent_path().parent_path() / "other";	// only linked to, so it stays
		const QString file = QString::fromStdU16String((other / "mine.txt").u16string());
		if (after)
		{
			QCOMPARE(InCustomScenery(), mScenery);
			QCOMPARE(gPackageMgr->CountCustomPackages(), 1);
			QVERIFY(QFile::exists(file));
			return;
		}
		std::filesystem::create_directories(other);					// it is there already if this test runs twice
		QFile mine(file);
		QVERIFY(mine.open(QIODevice::WriteOnly));
		mine.close();
		SetDefaultWindow(0, 0);
		NewDoc().d->Save();
		const string folder = gPackageMgr->ComputePath(NewPackage(), "");
#if !IBM
		std::filesystem::create_directory_symlink(other, folder + "inside");
		std::filesystem::create_directory_symlink(other, CustomScenery() / "link");
		QCOMPARE(mkdir((CustomScenery() / (LIN ? "K\xF6ln" : "Koeln")).c_str(), 0755), 0);		// not UTF-8
#endif
		QVERIFY(InCustomScenery().size() > mScenery.size());
	}

	void nothingLeavesThisComputer()
	{
#if HAS_GATEWAY
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		vector<char> answer;
		for (const char * url : { "https://gateway.invalid/none", "http://gateway.invalid/" })		// never a real name: the guard may be broken
		{
			curl_http_get_file get(url, &answer);
			QTRY_VERIFY(get.is_done());
			QVERIFY(!get.is_ok());
			QCOMPARE(get.get_error(), int(CURLE_COULDNT_CONNECT));			// to the proxy. Without it: COULDNT_RESOLVE_HOST
		}
#endif
	}

	// These two have fixed addresses, so WED must find them in the cache
	void metadataComesFromTheCache()
	{
#if HAS_GATEWAY
		for (const char * url : { WED_URL_AIRPORT_METADATA_CSV, WED_URL_CIFP_RUNWAYS })
		{
			WED_file_cache_response res = gFileCache.request_file(WED_file_cache_request(cache_domain_metadata_csv, "scenery_packs", url));
			QCOMPARE(int(res.out_status), int(cache_status_available));
			QVERIFY(QString::fromStdString(res.out_path).startsWith(sScratch));
		}
		QVERIFY(QFile::exists(sScratch + "/downloads/mine.txt"));		// the cache deletes what it doesn't know, but not there
#endif
	}

	// Such as http_proxy, which curl uses for this computer too: the password would go there
	void uploadToThisComputerTakesNoProxy()
	{
#if HAS_GATEWAY
		const string url = "--gateway_api_url=" + QString::fromStdString(sGateway->Url()).replace("127.0.0.1", "localhost").toStdString();	// not in no_proxy
		const char * args[] = { "WED", "--prefs=p", url.c_str() };
		const size_t before = sGateway->Uploads().size();
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(CmdLine(3, args), "through no proxy", &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QVERIFY2(put->is_ok(), QTest::toString(put->get_error()));
		QCOMPARE(sGateway->Uploads().size(), before + 1);
		QCOMPARE(sGateway->Uploads().back(), string("through no proxy"));
#endif
	}

	void uploadIsNotRedirected_data()
	{
		QTest::addColumn<int>("status");
		QTest::addColumn<int>("size");
		for (int status : { 301, 302, 303, 307, 308 })
			for (int size : { 1000, 2000000 }) QTest::addRow("%d, %d bytes", status, size) << status << size;
	}
	void uploadIsNotRedirected()
	{
#if HAS_GATEWAY
		QFETCH(int, status);
		QFETCH(int, size);
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		FakeGateway other;
		sGateway->upload_status = status;
		sGateway->SetUploadAnswer("moved", other.Url() + "scenery");
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(string(size, 'x'), &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QCOMPARE(other.Uploads().size(), size_t(0));
		QCOMPARE(other.Requests().size(), size_t(0));
		QVERIFY(!put->is_ok());
		QCOMPARE(put->get_error(), status);
#endif
	}

	void uploadTimeouts_data()
	{
		QTest::addColumn<QString>("path");
		QTest::addColumn<int>("size");
		QTest::addColumn<int>("answer_after");					// seconds; -1: never
		QTest::newRow("late answer") << "scenery" << 1000 << 4;
		QTest::newRow("no answer") << "scenery" << 1000 << -1;
		QTest::newRow("slow connection") << "slow" << 8000000 << 0;
		QTest::newRow("download") << "file" << 0 << -1;			// has only the shorter time
	}
	void uploadTimeouts()
	{
#if HAS_GATEWAY
		QFETCH(QString, path);
		QFETCH(int, size);
		QFETCH(int, answer_after);
		QVERIFY(sGateway->Url().find("http://127.0.0.1:") == 0);
		auto timeouts = qScopeGuard([] { curl_http_get_file::set_timeouts(30, 180); });
		curl_http_get_file::set_timeouts(2, 6);					// its clock has whole seconds
		sGateway->hold = answer_after != 0;
		const string body(size, 'x');
		vector<char> answer;
		QElapsedTimer clock;
		clock.start();
		curl_http_get_file put(sGateway->Url() + path.toStdString(), nullptr, size ? &body : nullptr, &answer, true);
		if (answer_after > 0)
		{
			QTest::qWait(answer_after * 1000);
			sGateway->hold = false;
		}
		QTRY_VERIFY_WITH_TIMEOUT(put.is_done(), 20000);
		if (answer_after < 0)
		{
			QVERIFY(!put.is_ok());
			QCOMPARE(put.get_error(), int(CURLE_OPERATION_TIMEDOUT));
			bool uncertain = false;
			if (size) QVERIFY(WED_UploadErrorText(put, uncertain).find("may have arrived") != string::npos && uncertain);
			const int limit = size ? 6000 : 2000;
			QVERIFY2(clock.elapsed() > limit - 1000 && clock.elapsed() < limit + 3000, QTest::toString(clock.elapsed()));
		}
		else
		{
			QVERIFY2(put.is_ok(), QTest::toString(put.get_error()));
			QCOMPARE(string(answer.begin(), answer.end()), size > 1000 ? to_string(size) : string("{\"sceneryId\": 4711}"));
		}
#endif
	}

	void uploadThatCannotConnect_data()
	{
		QTest::addColumn<bool>("upload");
		QTest::newRow("upload") << true;
		QTest::newRow("download") << false;
	}
	void uploadThatCannotConnect()
	{
#if HAS_GATEWAY && LIN		// how many connections wait in the queue differs between systems
		QFETCH(bool, upload);
		const int server = socket(AF_INET, SOCK_STREAM, 0);
		vector<int> waiting;
		sockaddr_in at = {};
		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		socklen_t size = sizeof(at);
		QVERIFY(bind(server, (sockaddr *) &at, size) == 0 && listen(server, 0) == 0 && getsockname(server, (sockaddr *) &at, &size) == 0);
		for (int n = 0; n < 4; ++n)								// nobody accepts them, so the next one gets no answer
		{
			waiting.push_back(socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0));
			::connect(waiting.back(), (sockaddr *) &at, size);
		}
		auto timeouts = qScopeGuard([] { curl_http_get_file::set_timeouts(30, 180); });
		if (upload)	curl_http_get_file::set_timeouts(2, 60);
		else		curl_http_get_file::set_timeouts(60, 60, 2);
		const string body(1000, 'x');
		vector<char> answer;
		std::unique_ptr<curl_http_get_file> put(new curl_http_get_file("http://127.0.0.1:" + to_string(ntohs(at.sin_port)) + "/", nullptr, upload ? &body : nullptr, &answer, true));
		const bool done = QTest::qWaitFor([&] { return put->is_done(); }, 10000);
		close(server);											// before put goes, as that waits for its thread
		for (int s : waiting) close(s);
		QVERIFY(done);
		QCOMPARE(put->get_error(), int(CURLE_OPERATION_TIMEDOUT));
		bool uncertain = true;
		if (upload) QCOMPARE(WED_UploadErrorText(*put, uncertain), string("Upload failed: the Gateway could not be reached. (28)\n(Please check your internet connectivity.)"));
		QCOMPARE(uncertain, !upload);
#endif
	}

	void fakeGateway()
	{
#if HAS_GATEWAY
		auto get = [](const char * path, string& answer) -> int			// 0 or an error
		{
			vector<char> data;
			curl_http_get_file get(sGateway->Url() + path, &data);
			if (!QTest::qWaitFor([&] { return get.is_done(); }, 20000)) return -1;
			const int error = get.is_ok() ? 0 : get.get_error();
			if (error) get.get_error_data(data);
			answer.assign(data.begin(), data.end());
			return error;
		};
		string answer;
		QCOMPARE(get("file", answer), 0);
		QCOMPARE(answer.size(), size_t(1000));
		QCOMPARE(get("status/503", answer), 503);
		QCOMPARE(answer, string("test"));
		QCOMPARE(get("airport/NONE", answer), 404);
		QCOMPARE(answer, string("No scenery found"));
		QCOMPARE(get("airports", answer), 0);
		Json::Value root;
		QVERIFY(Json::Reader().parse(answer, root));
		QCOMPARE(root["airports"].size(), Json::ArrayIndex(41016));
		QCOMPARE(root["airports"][7]["AirportCode"].asString(), string("X00007"));
		QCOMPARE(sGateway->Requests().back(), string("GET /airports"));

		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		const string request(300000, 'u');								// large enough for more than one piece
		vector<char> data;
		string error;
		const size_t before = sGateway->Uploads().size();
		sGateway->hold = true;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(request, &data, error));
		QVERIFY(put && error.empty());
		QTRY_COMPARE(sGateway->Uploads().size(), before + 1);
		QTest::qWait(100);
		QVERIFY(!put->is_done());
		sGateway->hold = false;
		QTRY_VERIFY(put->is_done());
		QVERIFY(put->is_ok());
		QCOMPARE(string(data.begin(), data.end()), string("{\"sceneryId\": 4711}"));
		QVERIFY(sGateway->Uploads().back() == request);
		QCOMPARE(sGateway->Requests().back(), string("PUT /scenery"));
		sGateway->upload_status = 500;
		put.reset(WED_SendToGateway(request, &data, error));
		QTRY_VERIFY(put->is_done());
		QVERIFY(!put->is_ok());
		QCOMPARE(put->get_error(), 500);
#endif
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

	// Ctrl+Down is Select Children: if refused, Qt gives it to the tree, where it selects nothing. But the preview moves with it.
	void refusedArrowsInWED()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Hangar");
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
		Hierarchy tree(doc);
		QPoint name = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "Hangar"; });
		QVERIFY(!name.isNull());

		for (bool escape : { false, true })
		{
			Click(doc, map);
			Gesture(doc, map, map + QPoint(60, 40), escape);
			tree.Click("Hangar");
			QVERIFY(!gApplication->IsDeferring() && !XWin::IsBusy());
			if (SyntheticDrags())
			{
				const QPoint row = tree.At("Hangar");
				DragRow(doc.Window(), row, row + QPoint(30, 0), Qt::NoModifier, escape);
				if (QTest::currentTestFailed()) return;
				QVERIFY(!gApplication->IsDeferring());
				tree.Click("Hangar");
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
			QPoint cell = FindCell(doc, [=](const GUI_CellContent& c, const string&) { return c.content_type == type && c.can_edit; });
			if (cell.isNull()) continue;
			Click(doc, cell);
			Gesture(doc, cell, cell + QPoint(20, 0), true);
			doc.Key(Qt::Key_Escape);
		}
	}

	void doubleClickFinishesShape()
	{
		SetDefaultWindow(1000, 640);						// room for the map beside the panels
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

	void dragFromTheProperties()							// does nothing, and the next click edits as always
	{
		Doc doc = NewDoc();
		FILL(doc);
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		const int place = split->GetSplitPoint();
		const vector<pair<int, const char *> > types = { { gui_Cell_EditText, "text" }, { gui_Cell_CheckBox, "checkbox" }, { gui_Cell_Enum, "popup" }, { gui_Cell_EnumSet, "popup of a set" },
			{ gui_Cell_Double, "number" }, { gui_Cell_None, "empty" } };
		QStringList tried, moved;
		for (const char * what : { "Taxi", "Tower" })
		{
			doc.Select(what);
			QTest::qWait(50);
			const string before = doc.Content();
			for (const auto& type : types)
			{
				const QPoint cell = FindCell(doc, [&](const GUI_CellContent& c, const string&) { return c.content_type == type.first; });
				if (cell.isNull()) continue;
				tried << type.second;
				for (QPoint by : { QPoint(20, 40), QPoint(-60, 0) })
				{
					QCOMPARE(NewSteps(doc, [&] { Gesture(doc, cell, cell + by, false); }), QStringList());
					QVERIFY(!XWin::IsBusy() && !gApplication->IsDeferring() && !QApplication::activePopupWidget());
					QVERIFY(doc.Content() == before);
					if (split->GetSplitPoint() != place) moved << QString("%1, %2: %3 to %4").arg(what, type.second).arg(place).arg(split->GetSplitPoint());
				}
			}
		}
		QVERIFY2(moved.isEmpty(), qPrintable("the splitter went along: " + moved.join("; ")));
		for (const char * type : { "text", "checkbox", "popup", "number" }) QVERIFY2(tried.contains(type), type);
		QCOMPARE(NewSteps(doc, [&] { EditName(doc, "Tower"); doc.Type("Mast"); doc.Key(Qt::Key_Return); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Mast") && !doc.Find("Tower"));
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
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_LineEnumSet; });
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
		cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_TaxiText; });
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

	void oldSignEditor()									// goes with it in part 10
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}A", "point.latitude": 42.001, "point.longitude": -71.001}}])"), string());
		doc.Select("{@L}A");
		QTest::qWait(50);
		const QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_TaxiText; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		WED_Sign_Editor * editor = FindEditor<WED_Sign_Editor>(doc);
		QVERIFY(editor);
		GUI_CellContent c;
		auto code = [&] { editor->GetData(c); return c.text_val; };
		int bounds[4];
		editor->GetBounds(bounds);
		const int left = bounds[0] + 16, top = bounds[3];

		c.text_val = "no {sign";
		QVERIFY(!editor->SetData(c));
		QCOMPARE(code(), string("{@L}A"));
		c.text_val = "{@L}A{@Y}BC{@@,@R}18";
		QVERIFY(editor->SetData(c));

		editor->MouseDown(left + 2 + 32 + 28, top - 20, 0);		// behind the B
		doc.Type("d");
		QCOMPARE(code(), string("{@L}A{@Y}BDC{@@,@R}18"));
		doc.Key(Qt::Key_Left, Qt::ShiftModifier);
		doc.Key(Qt::Key_Left, Qt::ShiftModifier);
		doc.Key(Qt::Key_Backspace);
		QCOMPARE(code(), string("{@L}A{@Y}C{@@,@R}18"));
		doc.Key(Qt::Key_Backspace);								// the A, then nothing is before it
		doc.Key(Qt::Key_Backspace);
		QCOMPARE(code(), string("{@Y}C{@@,@R}18"));
		doc.Key(Qt::Key_Delete);
		doc.Key(Qt::Key_Delete);
		QCOMPARE(code(), string("{@@,@R}18"));
		doc.Key(Qt::Key_R, Qt::AltModifier);					// the color, and the letter too
		doc.Type("3 ,");
		doc.Key(Qt::Key_Left, Qt::AltModifier);
		doc.Key(Qt::Key_9, Qt::KeypadModifier);
		QCOMPARE(code(), string("{@R}R3_,{^l,^ru,@@}18"));
		doc.Key(Qt::Key_Down);
		doc.Type("|");											// not at the end
		doc.Key(Qt::Key_Left);
		doc.Type("|");
		QCOMPARE(code(), string("{@R}R3_,{^l,^ru,@@}1|8"));
		doc.Key(Qt::Key_L, Qt::AltModifier);
		doc.Type("-Z");											// there is no such hyphen
		QCOMPARE(code(), string("{@R}R3_,{^l,^ru,@@}1|{@L}LZ{@R}8"));
		editor->MouseDown(left + 2, top - 62, 0);
		editor->MouseDrag(left + 40, top - 62, 0);
		editor->MouseDown(left + 1, top - 126 + 1, 0);			// the first of the palette: a yellow 0
		QCOMPARE(code(), string("{@R}R3_,{^l,^ru,@@,@Y}0{@R}|{@L}LZ{@R}8"));
		doc.Key(Qt::Key_Escape);
		QVERIFY(doc.Find("{@L}A"));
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
		for (QWidget * w : { (QWidget *) p.field, p.plain })
		{
			p.Click(w);
			doc.Key(Qt::Key_Return);
			QVERIFY(doc.Content() == before);
		}
		ImplOf(doc.w)->content->setFocus();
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
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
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
		cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "X"; });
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
			QVERIFY(QTest::qWaitForWindowFocused(&dialog));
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
			QVERIFY(QTest::qWaitForWindowFocused(&dialog));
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

		// The tree of the first document still works
		Front(docs[0]);
		Hierarchy(docs[0]).Click("Hangar");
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
		sSaveAnswers = { close_Save };
		doc.w->HandleCommand(gui_Close);
		QTRY_VERIFY(!doc.IsOpen());
		Start s(mStart);
		const QPoint cell = s.At(doc.name, 1);					// Contents
		QTest::mouseClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTest::mouseClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTest::qWait(50);
		QVERIFY(!doc.IsOpen());									// two clicks are no double-click
		QTest::mouseDClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
		QTRY_VERIFY(doc.IsOpen());
		CloseAll();
#if !APL														// Return renames there
		s.Front();
		QCOMPARE(s.Selected(), doc.name);
		QTest::keyClick(s.list, Qt::Key_Return);
		QTRY_VERIFY(doc.IsOpen());
#endif
	}

	// Once the last document has closed, the system activates the start window. If a new document is open by the time that Qt hears of it, the
	// system already calls that one active, so isActiveWindow() is true for it on Wayland and Windows, though Qt has no active window yet.
	void startActivatedAfterNextDocument()
	{
		Doc doc = NewDoc();
		QWindow * win = ImplOf(doc.w)->windowHandle();
		for (QWindow * now : { (QWindow *) nullptr, ImplOf(mStart)->windowHandle(), win })
			QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(now);
		QVERIFY(HasFocus(ImplOf(doc.w)));
		QVERIFY(doc.w->IsFocusedChain() && !mStart->IsFocusedChain());		// else keys go to the start window
	}

	void newAndOpenButtons()
	{
		Start s(mStart);
		const QStringList before = s.Names();
		QTest::mouseClick(s.new_package, Qt::LeftButton);
		QCOMPARE(s.Names().size(), before.size() + 1);
		const string name = s.Selected();
		QVERIFY(name.find("Untitled ") == 0 && !before.contains(QString::fromStdString(name)) && s.open_package->isEnabled());
		QTest::keyClick(s.im->windowHandle(), APL ? Qt::Key_Return : Qt::Key_F2);		// the first step of the manual's tutorial
		QVERIFY(s.Editor());
		QTest::keyClick(s.im->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!s.Editor());
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(name), QString("Open"));
		s.Front();
		QTest::mouseClick(s.open_package, Qt::LeftButton);		// open already: its window comes to the front
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		CloseAll();
		QTRY_COMPARE(s.State(name), QString());
	}

	void renamePackage()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();		// CreateNewCustomPackage and its name
		s.Rename(a, "Renamed one");
		QTRY_VERIFY(s.IsFolder("Renamed one") && !s.IsFolder(a));
		QCOMPARE(s.Selected(), string("Renamed one"));

		s.StartEdit("Renamed one");								// not changed
		s.DoubleClick(b);
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(b), QString("Open"));
		QVERIFY(s.IsFolder("Renamed one") && s.IsFolder(b));
		CloseAll();
		s.Front();

		s.StartEdit("Renamed one");								// changed, and ended by a click on b
		s.Editor()->setText("Renamed two");
		s.Pick(b);
		QTRY_VERIFY(s.IsFolder("Renamed two"));
		QTest::qWait(50);
		QCOMPARE(s.Selected(), b);
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(s.State(b), QString("Open"));
		QCOMPARE(s.State("Renamed two"), QString());
		CloseAll();
		s.Front();
		s.Rename("Renamed two", "RENAMED one");
		QTRY_VERIFY(s.Names().contains("RENAMED one"));
		s.Rename("RENAMED one", "Renamed one");					// only upper and lower case: that isn't another package's name
		QTRY_VERIFY(s.Names().contains("Renamed one"));

		s.StartEdit("Renamed one");
		s.Editor()->setText("Half");
		QVERIFY(QDir().mkdir(s.Path("AAA")));
		gPackageMgr->Rescan();
		QTest::qWait(50);
		QVERIFY(!s.Editor() && s.Names().contains("AAA"));
		QVERIFY(s.IsFolder("Renamed one") && s.IsFolder("AAA") && !s.IsFolder("Half"));
		QCOMPARE(s.Selected(), string("Renamed one"));
		QCOMPARE(sAlerts.size(), 0);
	}

	void doubleClickEndsRename()								// the list gets the new name between the two clicks
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		s.StartEdit(a);
		QVERIFY(s.Editor());
		s.Editor()->setText("Renamed by a double-click");
		const QPoint at = s.At(b);
		QTest::mousePress(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTRY_VERIFY(s.IsFolder("Renamed by a double-click"));
		QTest::mouseRelease(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QCOMPARE(s.Selected(), b);
		QTest::mouseDClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(b), QString("Open"));
		QVERIFY(!s.Editor() && !s.IsFolder(a) && s.Row(a) == -1);
	}

	void doubleClickAfterRename_data()						// a scan comes between its two clicks, as when the window becomes the active one
	{
		QTest::addColumn<bool>("rename");
		QTest::newRow("renamed") << true;
		QTest::newRow("new") << false;
	}
	void doubleClickAfterRename()
	{
		QFETCH(bool, rename);
		Start s(mStart);
		gPackageMgr->Rescan(true);
		string a = NewPackage(), b = NewPackage();
		if (rename)
		{
			gPackageMgr->Rescan(true);
			s.Rename(a, "ZZZ last");							// its place in the order is another one
			QTRY_VERIFY(s.IsFolder("ZZZ last"));
			QTest::qWait(50);
		}
		const QStringList before = s.Names();
		const QPoint at = s.At(b);
		QTest::mouseClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		gPackageMgr->Rescan();									// as Activate does
		QCOMPARE(s.Names(), before);
		QTest::mouseDClick(s.list->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(b), QString("Open"));
		CloseAll();

		QVERIFY(QDir().mkdir(s.Path(rename ? "MMM 1" : "MMM 2")));	// a real change sorts
		gPackageMgr->Rescan();
		if (rename) QVERIFY(s.Row("ZZZ last") > s.Row("MMM 1"));
		else		QVERIFY(s.Row("MMM 2") < s.Row(b));
	}

	void newFileInPackage_data()								// a scan sees what kind of package it is now
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<QString>("contents");
		QTest::newRow("saved") << "earth.wed.xml" << "WED Airport";
		QTest::newRow("exported") << "Earth nav data/apt.dat" << "Airport";
		QTest::newRow("library") << "library.txt" << "Library";
	}
	void newFileInPackage()
	{
		QFETCH(QString, file);
		QFETCH(QString, contents);
		Start s(mStart);
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\n" } });
		string name = "AA lib";								// becoming a library, it stays above the others
		if (contents == "Library")	QVERIFY(QDir().mkdir(s.Path(name)));
		else						name = NewPackage();		// below the library, and airports belong above it
		auto shown = [&] { return s.list->model()->index(s.Row(name), 1).data().toString(); };
		gPackageMgr->Rescan();
		QCOMPARE(shown(), QString());
		QFile f(s.Path(name) + "/" + file);
		QVERIFY(QFileInfo(f).dir().mkpath("."));
		QVERIFY(f.open(QIODevice::WriteOnly) && f.write("x") == 1);
		f.close();
		gPackageMgr->Rescan();
		QCOMPARE(shown(), contents);
		if (contents != "Library") QVERIFY(s.Row(name) < s.Row("ExtraLib"));
		QVERIFY(f.remove());
		gPackageMgr->Rescan();
		QCOMPARE(shown(), QString());
		if (contents == "Library") QVERIFY(QDir().rmdir(s.Path(name)));
	}

	void openEndsRename_data()
	{
		QTest::addColumn<bool>("import");
		QTest::addColumn<bool>("commands");						// while the question is shown
		QTest::newRow("empty") << false << false;
		QTest::newRow("import") << true << false;
		QTest::newRow("commands") << false << true;
	}

	void openEndsRename()									// Ctrl+O while a name is typed. The question takes the focus, and its event loop runs.
	{
		QFETCH(bool, import);
		QFETCH(bool, commands);
		Start s(mStart);
		const string a = NewPackage(), to = string("Opened with ") + QTest::currentDataTag();
		QVERIFY(QDir().mkpath(s.Path(a) + "/Earth nav data"));
		QFile apt(s.Path(a) + "/Earth nav data/apt.dat");
		QVERIFY(apt.open(QIODevice::WriteOnly));
		apt.write("I\n1100 Version\n\n1 10 0 0 XTST Test\n14 42.0 -71.0 10 0 Tower\n99\n");
		apt.close();
		gPackageMgr->Rescan(true);

		bool asked = false, renamed = false, edit = true, quit = false;
		int packages = 0;
		QStringList more;									// other questions and alerts
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box) return;
			if (asked)
			{
				if (box->isVisible()) more << box->text();
				box->close();
				return;
			}
			asked = true;
			watch.stop();									// the loops in here would bring us back
			QTest::qWait(300);
			renamed = s.IsFolder(to) && !s.IsFolder(a);
			edit = s.Editor() != nullptr;
			if (commands)
			{
				const int before = gPackageMgr->CountCustomPackages();
				s.list->model()->setData(s.list->model()->index(max(s.Row(to), 0), 0), "In between");
				mStart->HandleCommand(wed_NewPackage);
				mStart->HandleCommand(wed_OpenPackage);
				QTest::qWait(100);
				packages = gPackageMgr->CountCustomPackages() - before;
				quit = gApplication->CanQuit();
			}
			watch.start();
			box->buttons().at(box->buttons().indexOf(import ? box->defaultButton() : box->escapeButton()))->click();
		});
		connect(&watch, &QTimer::timeout, WakeLoops);		// the Mac's own box waits for an event
		watch.start(50);
		s.StartEdit(a);
		QVERIFY(s.Editor());
		s.Editor()->setText(QString::fromStdString(to));
		gPlatformModalHooks = nullptr;						// they answer without an event loop
		QTest::keyClick(s.Editor(), Qt::Key_O, Qt::ControlModifier);
		gPlatformModalHooks = &kHooks;
		QCOMPARE(more, QStringList());
		QVERIFY(asked && renamed && !edit);
		QVERIFY(packages == 0 && !quit);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QVERIFY(!s.IsFolder("In between"));
		WED_Document * d; WED_DocumentWindow * w; string name;
		WED_StartWindow::GetNthOpenDocument(0, d, w, name);
		QCOMPARE(name, to);
		QCOMPARE(WED_GetWorld(d)->CountChildren(), import ? 1 : 0);
		d->Save();
		QCOMPARE(sAlerts.size(), 0);
		QVERIFY(QFile::exists(s.Path(to) + "/earth.wed.xml"));
	}

	void commandsEndRename()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		auto type = [&](const string& name, const string& to)
		{
			s.Front();
			s.StartEdit(name);
			QVERIFY(s.Editor());
			s.Editor()->setText(QString::fromStdString(to));
		};
		const int count = gPackageMgr->CountCustomPackages();
		string label;
		int check = 0;

		type(a, b);												// refused: nothing else happens
		mStart->MenuPicked(wed_OpenPackage);
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 0);
		type(a, b);
		mStart->MenuPicked(wed_NewPackage);
		QCOMPARE(sAlerts.size(), 2);
		QCOMPARE(gPackageMgr->CountCustomPackages(), count);
		type(a, b);
		mStart->MenuPicked(wed_ChangeSystem);
		QCOMPARE(sAlerts.size(), 3);
		QCOMPARE(sFolderAsked, 0);
		type(a, b);
		mStart->MenuPicked(gui_About);
		QCOMPARE(sAlerts.size(), 4);
		QVERIFY(!ShownDialog());
		type(a, b);
		QVERIFY(!gApplication->CanQuit());
		QCOMPARE(sAlerts.size(), 5);
		QVERIFY(s.IsFolder(a) && s.IsFolder(b) && !s.Editor());

		type(a, "Typed 1");										// applied, before the command
		mStart->MenuPicked(wed_NewPackage);
		QVERIFY(s.IsFolder("Typed 1"));
		QCOMPARE(s.Selected(), a);								// the new one, as that name was free again
		QCOMPARE(gPackageMgr->CountCustomPackages(), count + 1);
		type("Typed 1", "Typed 2");
		mStart->MenuPicked(wed_ChangeSystem);
		QVERIFY(s.IsFolder("Typed 2"));
		QCOMPARE(sFolderAsked, 1);
		type("Typed 2", "Typed 3");
		mStart->MenuPicked(gui_About);
		QVERIFY(s.IsFolder("Typed 3") && ShownDialog());
		delete ShownDialog();
		type("Typed 3", "Typed 4");
		QVERIFY(gApplication->CanQuit());
		QVERIFY(s.IsFolder("Typed 4"));
		type("Typed 4", "Typed 5");
		QVERIFY(mStart->MenuQuery(gui_SelectAll, label, check));
		mStart->MenuPicked(gui_SelectAll);						// this one is for the text
		QVERIFY(s.Editor() && s.Editor()->selectedText() == "Typed 5");
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(s.State("Typed 5"), QString("Open"));
		QCOMPARE(sAlerts.size(), 5);
	}

	// After "Open backup" the file is still damaged, so the document isn't saved yet
	void	SavedAsBackupOnly(const Doc& doc)
	{
		string label;
		int check = 0;
		QVERIFY(doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
		QVERIFY(doc.w->MenuQuery(gui_Save, label, check));
		const string content = doc.Content();
		const int asked = sQuestions.size();
		sSavePrompts = 0;
		sSaveAnswers = { close_Save };
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
		QTRY_VERIFY(!doc.IsOpen());
		Doc again;
		again.name = doc.name;
		Open(again);											// asks nothing now
		QCOMPARE(sQuestions.size(), asked);
		QVERIFY(again.d && again.Content() == content && !again.d->IsDirty());
	}

	void failedOpening_data()
	{
		QTest::addColumn<bool>("backup");
		QTest::addColumn<int>("answer");						// to "Open backup"
		QTest::newRow("no backup") << false << 0;
		QTest::newRow("backup, Cancel") << true << 0;
		QTest::newRow("backup, Open") << true << 1;
	}
	void failedOpening()										// the package can be renamed and opened again after it
	{
		QFETCH(bool, backup);
		QFETCH(int, answer);
		Start s(mStart);
		Doc bad = NewDoc();
		FILL(bad);
		bad.d->Save();
		bad.d->Revert();										// the file has fewer decimals
		const string content = bad.Content(), file = bad.File(), a = bad.name;
		CloseAll();
		if (backup) QVERIFY(QFile::copy(QString::fromStdString(file), Backup(file)));
		CutFile(file);
		const QByteArray cut = ReadAll(file);

		Doc other = NewDoc();									// with unsaved work
		FILL(other);
		const string work = other.Content();
		s.Front();
		sAnswers = { answer };
		QCOMPARE(mStart->OpenPackage(a), answer == 1);
		QCOMPARE(sQuestions.size(), backup ? 1 : 0);
		QCOMPARE(sAlerts.size(), backup ? 0 : 1);				// none after Cancel: the user knows
		QVERIFY(other.IsOpen() && other.d->IsDirty() && other.Content() == work);
		QVERIFY(ReadAll(file) == cut);
		if (answer)
		{
			Open(bad);
			QVERIFY(bad.d && bad.Content() == content);
			SavedAsBackupOnly(bad);
			return;
		}
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(a), QString());
		QVERIFY(gApplication->CanQuit());
		QVERIFY(QFile::remove(QString::fromStdString(file)));
		s.Front();
		const string to = string("Repaired ") + QTest::currentDataTag();
		s.Rename(a, to);
		QTRY_VERIFY(s.IsFolder(to));
		sAnswers = { 1 };										// if there is a backup it's offered again
		QVERIFY(mStart->OpenPackage(to));
		QCOMPARE(sQuestions.size(), backup ? 2 : 0);
	}

	void revertDamagedFile_data()
	{
		QTest::addColumn<QString>("backup");
		QTest::addColumn<int>("answer");						// to "Open backup"
		QTest::addColumn<bool>("changed");						// there is unsaved work
		QTest::newRow("Cancel") << "own" << 0 << true;
		QTest::newRow("Cancel, nothing changed") << "own" << 0 << false;
		QTest::newRow("Open backup") << "own" << 1 << true;
		QTest::newRow("backup of another package, Cancel") << "other" << 0 << true;		// other objects with the same numbers
		QTest::newRow("backup of another package, Open") << "other" << 1 << true;
		QTest::newRow("no backup") << "" << 0 << true;
		QTest::newRow("no file") << "gone" << 0 << true;
	}
	void revertDamagedFile()									// the document stays as it was, unless the user takes the backup
	{
		QFETCH(QString, backup);
		QFETCH(int, answer);
		QFETCH(bool, changed);
		Doc other = NewDoc();
		other.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);		// one airport more, so all after it have other numbers
		FILL(other);
		other.Select("Hangar");
		other.w->MenuPicked(gui_Clear);
		other.d->Save();
		other.d->Revert();										// the file has fewer decimals
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();
		const string saved = doc.Content(), file = doc.File();
		const bool gone = backup == "gone", has_backup = !gone && !backup.isEmpty();
		if (has_backup) QVERIFY(QFile::copy(QString::fromStdString(backup == "own" ? file : other.File()), Backup(file)));
		if (gone)	QVERIFY(QFile::remove(QString::fromStdString(file)));
		else		CutFile(file);
		const QByteArray cut = ReadAll(file);
		if (changed)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			doc.d->WriteStringPref("test/key", "unsaved", IDocPrefs::pref_type_doc);
			doc.d->WriteIntSetPref("test/set", { 3, 5 });
		}
		else QVERIFY(!doc.d->IsDirty());
		const string before = doc.Content();
		const int undos = CountUndos(doc);
		Hierarchy tree(doc);
		auto in_hierarchy = [&](const char * what) { return tree.Rows().contains(what); };
		QVERIFY(in_hierarchy("Tower"));

		bool intact = true;										// while a question is shown
		sWhileAsked = [&]
		{
			doc.w->UpdateNow();									// the event loop of a real one draws the window
			intact = intact && in_hierarchy("Tower") && doc.Content() == before;
		};
		if (changed) sAnswers = { 1 };							// "Are you sure ..."
		sAnswers.push_back(answer);
		doc.w->MenuPicked(gui_Revert);
		sWhileAsked = nullptr;
		QCOMPARE(sQuestions.size(), int(changed) + has_backup);
		QCOMPARE(sAlerts.size(), has_backup ? 0 : 1);
		QVERIFY(intact);
		QVERIFY(ReadAll(file) == cut);
		doc.w->UpdateNow();
		if (answer)
		{
			QVERIFY(doc.Content() == (backup == "own" ? saved : other.Content()));
			QVERIFY(in_hierarchy("Hangar") == (backup == "own"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier);
			QVERIFY(doc.Content() == before);
			doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
			SavedAsBackupOnly(doc);
			return;
		}
		QVERIFY(doc.Content() == before);
		QVERIFY(in_hierarchy("Tower") && in_hierarchy("Hangar") == !changed);
		QCOMPARE(CountUndos(doc), undos);
		QVERIFY(doc.d->IsDirty());								// what is on the disk is damaged, so closing has to ask in any case
		if (changed)
		{
			set<int> numbers;
			doc.d->ReadIntSetPref("test/set", numbers);
			QVERIFY(numbers == set<int>({ 3, 5 }));
			QCOMPARE(doc.d->ReadStringPref("test/key", "", IDocPrefs::pref_type_doc), string("unsaved"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier);			// its undo steps still work
			QVERIFY(in_hierarchy("Hangar"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
			QVERIFY(doc.Content() == before);
		}

		sSaveAnswers = { close_Save };
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
		QTRY_VERIFY(!doc.IsOpen());
		Doc again;
		again.name = doc.name;
		Open(again);
		QVERIFY(again.d && again.Content() == before);
	}

	void repeatedNumber_data()
	{
		QTest::addColumn<bool>("revert");						// or open the package
		QTest::addColumn<bool>("backup");
		QTest::addColumn<QByteArray>("other_class");			// of the second object with the number
		QTest::newRow("Open") << false << false << QByteArray();
		QTest::newRow("Open, backup") << false << true << QByteArray();
		QTest::newRow("Open, other class") << false << false << QByteArray("WED_Group");
		QTest::newRow("Revert") << true << false << QByteArray();
		QTest::newRow("Revert, backup") << true << true << QByteArray();
		QTest::newRow("Revert, other class") << true << true << QByteArray("WED_Group");
	}
	void repeatedNumber()										// a file with two objects of the same number is damaged
	{
		QFETCH(bool, revert);
		QFETCH(bool, backup);
		QFETCH(QByteArray, other_class);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string saved = doc.Content(), file = doc.File();
		if (backup) QVERIFY(QFile::copy(QString::fromStdString(file), Backup(file)));
		QByteArray xml = ReadAll(file);
		const int from = xml.indexOf("<object class=\"WED_TowerViewpoint\""), to = xml.indexOf("</object>", from) + 9;
		QVERIFY(from > 0 && to > from);
		QByteArray twice = xml.mid(from, to - from);
		if (!other_class.isEmpty()) twice.replace("WED_TowerViewpoint", other_class);
		xml.insert(xml.indexOf("</objects>"), twice);
		QFile f(QString::fromStdString(file));
		QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size());
		f.close();

		if (revert)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			const string before = doc.Content();
			sWhileAsked = [&] { doc.w->UpdateNow(); };
			sAnswers = { 1, 0 };								// Revert, and no backup
			doc.w->MenuPicked(gui_Revert);
			sWhileAsked = nullptr;
			QCOMPARE(sQuestions.size(), 1 + backup);
			QVERIFY(doc.Content() == before && doc.d->IsDirty());
			if (backup)
			{
				sAnswers = { 1, 1 };
				doc.w->MenuPicked(gui_Revert);
				QVERIFY(doc.Content() == saved);
			}
		}
		else
		{
			CloseAll();
			sAnswers = { 1 };
			Doc again;
			again.name = doc.name;
			Open(again);
			QCOMPARE(sQuestions.size(), int(backup));
			QCOMPARE(again.d != nullptr, backup);
			if (backup) QVERIFY(again.Content() == saved);
		}
		QCOMPARE(sAlerts.size(), int(!backup));
		if (!backup) QVERIFY2(sAlerts[0].contains("same ID"), qPrintable(sAlerts[0]));
		QVERIFY(ReadAll(file) == xml);
	}

	// "G(A M(B))" is a group with an object and another group in it. New groups get their name from a counter, so it's left out.
	static string	Tree(WED_Thing * t)
	{
		string s, n;
		for (int i = 0; i < t->CountChildren(); ++i)
		{
			WED_Thing * c = t->GetNthChild(i);
			c->GetName(n);
			if (n.compare(0, 6, "Group ") == 0) n = "new";
			s += (i ? " " : "") + n;
			if (c->CountChildren()) s += "(" + Tree(c) + ")";
		}
		return s;
	}
	static string	Selected(const Doc& doc)
	{
		vector<ISelectable *> sel;
		WED_GetSelect(doc.d)->GetSelectionVector(sel);
		set<string> names;
		for (ISelectable * i : sel)
		{
			WED_Thing * t = dynamic_cast<WED_Thing *>(i);
			string n = "nothing";
			if (t) t->GetName(n);
			names.insert(n.compare(0, 6, "Group ") == 0 ? "new" : n);
		}
		string s;
		for (const string& n : names) s += (s.empty() ? "" : " ") + n;
		return s;
	}
	static void	SelectAll(const Doc& doc, const string& names)
	{
		ISelection * sel = WED_GetSelect(doc.d);
		doc.d->GetArchive()->StartCommand("Select");
		sel->Clear();
		for (const QString& n : QString::fromStdString(names).split(' ')) sel->Insert(doc.Find(n.toStdString()));
		doc.d->GetArchive()->CommitCommand();
	}

	void groupNestedSelection_data()
	{
		QTest::addColumn<QString>("select");
		QTest::addColumn<bool>("group");						// or ungroup
		QTest::addColumn<QString>("tree");
		QTest::addColumn<QString>("selected");
		QTest::addColumn<bool>("inner_first");					// the inner objects have the smaller numbers
		auto row = [](const char * name, const char * select, bool group, const char * tree, const char * selected = "new")
		{
			for (bool inner_first : { false, true })
				QTest::addRow("%s, %s numbers inside", name, inner_first ? "small" : "large") << select << group << tree << selected << inner_first;
		};
		row("group with its object",	"G A",		true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("group with one deeper",	"G B",		true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("all three levels",			"G M B",	true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("and one beside it",		"G A C",	true, "new(G(A M(B)) C) K(1 2 3 4 5)");
		row("in another group",			"M B",		true, "G(A new(M(B))) K(1 2 3 4 5) C");
		row("from two groups",			"M B 2",	true, "new(M(B) 2) G(A) K(1 3 4 5) C");
		row("from the end of a group",	"5 C",		true, "G(A M(B)) new(5 C) K(1 2 3 4)");
		row("nothing nested",			"A M",		true, "G(new(A M(B))) K(1 2 3 4 5) C");
		row("ungroup both",				"G M",		false, "A B K(1 2 3 4 5) C", "A B");
		row("ungroup one",				"G",		false, "A M(B) K(1 2 3 4 5) C", "A M");
	}
	void groupNestedSelection()									// what is in a selected group stays there
	{
		QFETCH(QString, select);
		QFETCH(bool, group);
		QFETCH(QString, tree);
		QFETCH(QString, selected);
		QFETCH(bool, inner_first);
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		map<string, WED_Thing *> t;
		vector<string> names = { "G", "M", "K", "A", "B", "C", "1", "2", "3", "4", "5" };
		if (inner_first) std::reverse(names.begin(), names.end());
		world->StartCommand("Make");
		for (const string& n : names)
		{
			if (n == "G" || n == "M" || n == "K")	t[n] = WED_Group::CreateTyped(world->GetArchive());
			else									t[n] = WED_ObjPlacement::CreateTyped(world->GetArchive());
			t[n]->SetName(n);
		}
		auto put = [&](const char * what, WED_Thing * in) { t[what]->SetParent(in, in->CountChildren()); };
		put("G", world); put("K", world); put("C", world);
		put("A", t["G"]); put("M", t["G"]); put("B", t["M"]);
		for (const char * n : { "1", "2", "3", "4", "5" }) put(n, t["K"]);
		world->CommitCommand();
		QCOMPARE(Tree(world), string("G(A M(B)) K(1 2 3 4 5) C"));
		SelectAll(doc, select.toStdString());
		const string before = doc.Content();

		string label;
		int check = 0;
		const int cmd = group ? wed_Group : wed_Ungroup;
		QVERIFY(doc.w->MenuQuery(cmd, label, check));
		doc.w->MenuPicked(cmd);
		QCOMPARE(Tree(world), tree.toStdString());
		QCOMPARE(Selected(doc), selected.toStdString());
		const string after = doc.Content();
		doc.w->UpdateNow();
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);
		doc.d->GetUndoMgr()->Redo();
		QVERIFY(doc.Content() == after);
	}

	void groupAirportWithItsParts()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = doc.Find("Taxi")->GetParent();
		string label, name;
		int check = 0;
		apt->GetName(name);
		SelectAll(doc, "Taxi");
		QVERIFY(doc.w->MenuQuery(wed_Group, label, check));		// stays in the airport

		apt->StartCommand("Select");
		WED_GetSelect(doc.d)->Insert(apt);
		apt->CommitCommand();
		const int parts = apt->CountChildren();
		QVERIFY(doc.w->MenuQuery(wed_Group, label, check));
		doc.w->MenuPicked(wed_Group);
		QCOMPARE(Selected(doc), string("new"));
		QCOMPARE(apt->GetParent()->GetParent(), WED_GetWorld(doc.d));
		QCOMPARE(apt->CountChildren(), parts);
		QCOMPARE(doc.Find("Taxi")->GetParent(), apt);

		// Without its airport it can't go into a group of the world
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Make");
		WED_ObjPlacement * beside = WED_ObjPlacement::CreateTyped(world->GetArchive());
		beside->SetName("Beside");
		beside->SetParent(world, 0);
		world->CommitCommand();
		SelectAll(doc, "Taxi Beside");
		QVERIFY(!doc.w->MenuQuery(wed_Group, label, check));
	}

	void changedState_data()
	{
		QTest::addColumn<QString>("steps");
		QTest::addColumn<QString>("changed");					// after each step
		// e: edit, n: a command that does nothing, a: aborted command, u: undo, r: redo, s: save, R: Revert
		// m: edits that are taken back with UndoToMark, as the Gateway export does, p: no redo steps any more, E: more edits than undo steps, U: undo all
		auto row = [](const char * steps, const char * changed) { QTest::newRow(steps) << steps << changed; };
		row("s e u r u",		"0 1 0 1 0");
		row("s e s u r",		"0 1 0 1 0");					// back to what was saved
		row("s e s u e",		"0 1 0 1 1");					// what was saved is gone for good
		row("s e s u e u r u",	"0 1 0 1 1 1 1 1");
		row("s e s u e s u r",	"0 1 0 1 1 0 1 0");
		row("s e e s u u e e",	"0 1 1 0 1 1 1 1");
		row("s e s u p e",		"0 1 0 1 1 1");
		row("s e R u e",		"0 1 0 1 1");
		row("s e R u r",		"0 1 0 1 0");
		row("s e e R u u e e e","0 1 1 0 1 1 1 1 1");
		row("s a",				"0 0");
		row("s e s u a r",		"0 1 0 1 1 0");
		row("s e s u n",		"0 1 0 1 1");
		row("s e s n u",		"0 1 0 1 1");
		row("s n s",			"0 1 0");						// not all edits are known to undo, so an empty command counts as one
		row("s m",				"0 0");
		row("s e s u m e",		"0 1 0 1 1 1");
		row("s E U",			"0 1 1");
	}
	void changedState()											// if this is wrong, WED closes without asking and the work is gone
	{
		QFETCH(QString, steps);
		QFETCH(QString, changed);
		Doc doc = NewDoc();
		WED_Archive * arch = doc.d->GetArchive();
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		int count = 0;
		arch->StartCommand("Make");
		WED_Thing * t = WED_Group::CreateTyped(arch);
		t->SetParent(WED_GetWorld(doc.d), 0);
		const int id = t->GetID();
		arch->CommitCommand();
		auto rename = [&] { static_cast<WED_Group *>(arch->Fetch(id))->SetName("Name " + to_string(++count)); };
		auto edit = [&] { arch->StartCommand("Edit"); rename(); arch->CommitCommand(); };
		const QStringList want = changed.split(' ');
		int n = 0;
		string kept;											// what was last saved or loaded
		for (const QString& step : steps.split(' '))
		{
			switch (step[0].toLatin1()) {
			case 'e':	edit();	break;
			case 'E':	for (int i = 0; i < 110; ++i) edit();	break;
			case 'n':	arch->StartCommand("Nothing"); arch->CommitCommand();	break;
			case 'a':	arch->StartCommand("Aborted"); rename(); arch->AbortCommand();	break;
			case 'u':	um->Undo();	break;
			case 'U':	while (um->HasUndo()) um->Undo();	break;
			case 'r':	um->Redo();	break;
			case 'p':	um->PurgeRedo();	break;
			case 'm':	um->MarkUndo(); edit(); edit(); QVERIFY(!um->UndoToMark());	break;
			case 's':	doc.d->Save(); break;
			case 'R':	sAnswers = { 1 }; doc.d->Revert();	break;
			}
			if (step == "s" || step == "R") kept = doc.Content();
			const QByteArray where = "after step " + QByteArray::number(n + 1) + ", " + step.toLatin1();
			QVERIFY2(doc.d->IsDirty() == (want[n] == "1"), where);
			QVERIFY2(doc.d->IsDirty() || doc.Content() == kept, where);
			++n;
		}
		QCOMPARE(n, want.size());
		QVERIFY(sAlerts.isEmpty());

		string label;
		int check = 0;
		QCOMPARE(doc.w->MenuQuery(gui_Save, label, check), want.last() == "1");
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, int(want.last() == "1"));
	}

	void failedSave_data()
	{
		QTest::addColumn<QString>("fault");
		QTest::addColumn<QString>("way");						// to save
		QTest::addColumn<QString>("disk");						// what is on it before
		auto row = [](const char * fault, const char * way, const char * disk)
		{
			QTest::addRow("%s, %s, %s", fault, way, disk) << fault << way << disk;
		};
		for (const char * fault : { "full", "full in the middle", "full for a moment", "can't open", "read-only" })
		{
			for (const char * way : { "Save", "Close", "Quit" }) row(fault, way, "file and backup");
			for (const char * disk : { "file", "nothing", "damaged file and backup" }) row(fault, "Save", disk);
		}
	}
	void failedSave()											// the files are those of before, and the document stays open and changed
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(QString, fault);
		QFETCH(QString, way);
		QFETCH(QString, disk);
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& doc : docs)
		{
			Front(doc);
			FILL(doc);
			if (disk == "nothing") continue;
			doc.d->Save();
			doc.d->Revert();									// the file has fewer decimals
			if (disk == "file") continue;
			doc.Select("Tower");
			doc.d->Save();
			if (disk == "file and backup") continue;
			doc.Select("Hangar");
			CutFile(doc.File());
			sAnswers = { 1, 1 };
			doc.w->MenuPicked(gui_Revert);						// "Open backup"
			QCOMPARE(sQuestions.size(), 2);
			sQuestions.clear();
		}
		vector<string> content;
		vector<map<QString, QByteArray> > files;
		QStringList folders;
		for (Doc& doc : docs)
		{
			if (disk != "nothing") doc.Select("Taxi");
			QVERIFY(doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
			content.push_back(doc.Content());
			folders << QFileInfo(QString::fromStdString(doc.File())).path();
			files.push_back(Files(folders.back()));
			QCOMPARE(int(files.back().size()), disk == "nothing" ? 0 : disk == "file" ? 1 : 2);
		}
		QVERIFY(sAlerts.isEmpty());

		bool closed = false;
		{
			FailingDisk failing(fault, folders);
			if (failing.root) QSKIP("This user can write to read-only folders");
			sSaveAnswers = { close_Save, close_Save };
			if (way == "Save")			docs[0].w->MenuPicked(gui_Save);
			else if (way == "Close")	closed = docs[0].d->TryClose();
			else						closed = gApplication->CanQuit();
		}
		QTest::qWait(50);
		QVERIFY(!closed && docs[0].IsOpen() && docs[1].IsOpen());
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(sSavePrompts, int(way != "Save"));
		if (fault == "full for a moment") QCOMPARE(sDiskFull, 1);
		for (int n = 0; n < 2; ++n)
		{
			QCOMPARE(Files(folders[n]).size(), files[n].size());
			QVERIFY(Files(folders[n]) == files[n]);
			QVERIFY(docs[n].Content() == content[n]);
			QVERIFY(docs[n].d->IsDirty());
			QVERIFY(ImplOf(docs[n].w)->isWindowModified());
		}

		docs[0].w->MenuPicked(gui_Save);						// there is room again
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(!docs[0].d->IsDirty() && !ImplOf(docs[0].w)->isWindowModified());
		const auto now = Files(folders[0]);
		QCOMPARE(int(now.size()), disk == "nothing" ? 1 : disk == "damaged file and backup" ? 3 : 2);
		if (disk == "damaged file and backup") QVERIFY(now.at("earth.wed.damaged.xml") == files[0].at("earth.wed.xml"));
		if (disk == "damaged file and backup")	QVERIFY(now.at("earth.wed.bak.xml") == files[0].at("earth.wed.bak.xml"));
		else if (disk != "nothing")				QVERIFY(now.at("earth.wed.bak.xml") == files[0].at("earth.wed.xml"));
		sSavePrompts = 0;
		QVERIFY(docs[0].d->TryClose());
		QTRY_VERIFY(!docs[0].IsOpen());
		QCOMPARE(sSavePrompts, 0);
		Doc again;
		again.name = docs[0].name;
		Open(again);
		QVERIFY(again.d && again.Find("Tower"));
		if (disk != "nothing") QVERIFY(again.Content() == content[0]);
#endif
	}

	void backupStaysGood_data()
	{
		QTest::addColumn<QString>("disk");
		for (const char * disk : { "good file", "opened the backup", "reverted to the backup", "reverted, but not to the backup", "file missing", "repaired by hand" })
			QTest::newRow(disk) << disk;
	}
	void backupStaysGood()										// at any moment of a save, whatever has failed before, the backup is the last good file
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(QString, disk);
		const bool repaired = disk == "repaired by hand", good_file = disk == "good file" || repaired, missing = disk == "file missing";
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string first = doc.Content();
		doc.Select("Tower");
		doc.d->Save();
		string second = doc.Content();
		const string file = doc.File();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(file)).path();
		if (missing)						QVERIFY(QFile::remove(QString::fromStdString(file)));
		else if (disk != "good file")		CutFile(file);
		if (disk == "opened the backup" || missing || repaired)
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
			sAnswers = { 1 };
			Open(doc);
			QCOMPARE(sQuestions.size(), 1);
			QCOMPARE(sQuestions[0].contains("earth.wed.damaged.xml"), !missing);
			if (repaired)										// as in the manual, but with WED still open
			{
				QVERIFY(QFile::remove(QString::fromStdString(file)) && QFile::rename(Backup(file), QString::fromStdString(file)));
				second = first;
			}
		}
		else if (!good_file)
		{
			doc.w->MenuPicked(gui_Clear);						// Revert needs a change
			sAnswers = { 1, disk == "reverted to the backup" };
			doc.w->MenuPicked(gui_Revert);
			QCOMPARE(sQuestions.size(), 2);
		}
		QVERIFY(doc.d);
		sQuestions.clear();
		doc.Select("Taxi");
		const string content = doc.Content();
		const auto before = Files(folder);
		const QByteArray last_good = before.at(good_file ? main : bak), bad = good_file || missing ? QByteArray() : before.at(main);
		auto bad_is_kept = [&](const map<QString, QByteArray>& files)
		{
			return bad.isEmpty() ? !files.count("earth.wed.damaged.xml") : files.count("earth.wed.damaged.xml") && files.at("earth.wed.damaged.xml") == bad;
		};

		map<QString, QByteArray> during;
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { during = Files(folder); };
			QVERIFY(!doc.d->Save());
		}
		const QString saving = kNewFile;
		QVERIFY(during.count(saving));
		during.erase(saving);
		QVERIFY(during == before);								// nothing else has been touched yet
		QVERIFY(Files(folder) == before);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(!sAlerts[0].contains(bak));

		// WED dies there: what is on the disk goes into another package, and that is opened
		{
			Doc dead;
			dead.name = NewPackage();
			const string path = gPackageMgr->ComputePath(dead.name, "earth.wed.xml");
			for (auto& f : during)
			{
				QFile out(QFileInfo(QString::fromStdString(path)).path() + "/" + f.first);
				QVERIFY(out.open(QIODevice::WriteOnly) && out.write(f.second) == f.second.size());
			}
			sAnswers = { 1 };
			Open(dead);
			QCOMPARE(sQuestions.size(), int(!good_file));
			sAnswers.clear();
			QVERIFY(dead.d && dead.Content() == (good_file ? second : first));
			QVERIFY(dead.d->Save());
			const auto now = Files(QFileInfo(QString::fromStdString(path)).path());
			QVERIFY(now.at(bak) == last_good && bad_is_kept(now));
		}

		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { failing.Protect(folder, QFile::ReadOwner | QFile::ExeOwner); };		// so the new file can't be deleted
			QVERIFY(!doc.d->Save());
			if (QFileInfo(folder).isWritable()) QSKIP("This user can write to read-only folders");
		}
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(sAlerts[1].contains("still open"));
		QVERIFY(QFile::remove(folder + "/" + saving));
		QVERIFY(Files(folder) == before);
		QVERIFY(doc.d->IsDirty() && doc.Content() == content);

		during.clear();
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { during = Files(folder); };
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(during.count(saving));
		during.erase(saving);
		QVERIFY(during == before && Files(folder) == before);

		QVERIFY(doc.d->Save());
		const auto now = Files(folder);
		QCOMPARE(int(now.size()), bad.isEmpty() ? 2 : 3);
		QVERIFY(now.at(bak) == last_good && bad_is_kept(now) && !doc.d->IsDirty());
		const QByteArray saved = now.at(main);
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());									// from here on it goes as usual
		QVERIFY(Files(folder).size() == now.size() && Files(folder).at(bak) == saved && bad_is_kept(Files(folder)));
#endif
	}

	void diskGoesAwayWhileSaving()								// so WED can't even delete the new file
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		doc.d->Save();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(doc.File())).path();
		const QByteArray last_good = Files(folder).at(main), older = Files(folder).at(bak);
		doc.Select("Taxi");
		for (int n = 0; n < 3; ++n)
		{
			{
				FailingDisk failing("full in the middle", { folder });
				sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
				QVERIFY(!doc.d->Save());
				if (QFileInfo(QString::fromStdString(doc.File())).exists()) QSKIP("This user can look into every folder");
			}
			QVERIFY(Files(folder).at(main) == last_good && Files(folder).at(bak) == older);
		}
		QVERIFY(doc.d->Save());
		QVERIFY(Files(folder).at(bak) == last_good);

		// The same once more, and then the user puts the backup in its place, with WED still open
		doc.Select("Hangar");
		const QByteArray saved = Files(folder).at(main);
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(Files(folder).at(main) == saved && Files(folder).at(bak) == last_good);
		QVERIFY(QFile::remove(folder + "/" + main) && QFile::rename(folder + "/" + bak, folder + "/" + main));
		{
			FailingDisk failing("full in the middle", { folder });
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(Files(folder).at(main) == last_good && !Files(folder).count(bak));
		QVERIFY(doc.d->Save() && Files(folder).at(bak) == last_good);
#endif
	}

	void failuresInARow_data()
	{
		QTest::addColumn<bool>("unread");						// the document is from the backup, WED couldn't read earth.wed.xml
		QTest::addColumn<QString>("steps");
		// away: the disk goes away while saving, so the new file stays there. full: write error. locked: the folder is read-only, and the user cancels.
		// other: another program changes the file that WED can't read, and it's still bad. revert: Revert while the disk is away. save: works
		auto row = [](bool unread, const char * steps) { QTest::addRow("%s%s", unread ? "opened the backup, " : "", steps) << unread << steps; };
		row(false, "away full save");
		row(false, "away full away away save");
		row(false, "away locked save");
		row(false, "away locked full locked away save");
		row(false, "away revert save");
		row(false, "away revert full save");
		row(true, "full away full save");
		row(true, "other full save");
		row(true, "revert save");
	}
	void failuresInARow()										// and the last good file is still there. The rows are what a search over the real Save and Revert found
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(bool, unread);
		QFETCH(QString, steps);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		doc.d->Save();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(doc.File())).path();
		QByteArray bad;
		if (unread)
		{
			CutFile(doc.File());
			doc.w->MenuPicked(gui_Clear);						// Revert needs a change
			sAnswers = { 1, 1 };
			doc.w->MenuPicked(gui_Revert);
			bad = Files(folder).at(main);
		}
		const QByteArray last_good = Files(folder).at(unread ? bak : main);
		doc.Select("Taxi");
		const string content = doc.Content();
		for (const QString& step : steps.split(' '))
		{
			const bool save = step == "save";
			if (step == "other")
			{
				QFile f(folder + "/" + main);
				QVERIFY(f.open(QIODevice::Append) && f.write("<other/>") == 8);
				f.close();
				bad = Files(folder).at(main);
			}
			else if (save)
				QVERIFY(doc.d->Save());
			else
			{
				FailingDisk failing(step == "locked" ? "read-only folder" : step == "revert" ? "" : "full in the middle", { folder });
				if (failing.root) QSKIP("This user can write to read-only folders");
				if (step == "away") sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
				if (step == "revert")
				{
					failing.Protect(folder, QFile::Permissions());
					sAnswers = { 1 };
					doc.w->MenuPicked(gui_Revert);
				}
				else
					QVERIFY(!doc.d->Save());
				if ((step == "away" || step == "revert") && QFileInfo(folder + "/" + main).exists()) QSKIP("This user can look into every folder");
			}
			const auto now = Files(folder);
			const QByteArray where = "after " + step.toLatin1();
			QVERIFY2((now.count(bak) && now.at(bak) == last_good) || (!save && now.count(main) && now.at(main) == last_good), where);
			bool kept = bad.isEmpty();
			for (auto& f : now) kept = kept || f.second == bad;
			QVERIFY2(kept, where);
			QVERIFY2(doc.Content() == content && doc.d->IsDirty() == !save, where);
		}
#endif
	}

	void readErrorWhileOpening_data()
	{
		QTest::addColumn<int>("first");							// byte that can't be read
		QTest::addColumn<bool>("revert");						// or open the package
		for (bool revert : { true, false })
		{
			QTest::addRow("%s, at once", revert ? "Revert" : "Open") << 0 << revert;
			if (IBM) QTest::addRow("%s, in the middle", revert ? "Revert" : "Open") << 6000 << revert;
		}
	}
	void readErrorWhileOpening()								// the file opens, but reading fails: "can't be read", and never half of a document
	{
		QFETCH(int, first);
		QFETCH(bool, revert);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		const QString name = QString::fromStdString(doc.File());
		const QByteArray saved = ReadAll(doc.File());
		QVERIFY(saved.size() > first + 100);
		if (revert) doc.Select("Tower");						// Revert needs a change
		else
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
		}
		const string before = revert ? doc.Content() : "";
		sAnswers = { 1 };
		{
#if IBM
			LockedBytes lock(name, first);
			QVERIFY(lock.locked);
#else
			QVERIFY(QFile::remove(name) && QDir().mkdir(name));	// a folder can be opened there, and not read
#endif
			if (revert)	doc.w->MenuPicked(gui_Revert);
			else		Open(doc);
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains("read"), qPrintable(sAlerts[0]));
			QCOMPARE(doc.d != nullptr, revert);
			if (revert) QVERIFY(doc.Content() == before && doc.d->IsDirty());
		}
		if (IBM) QVERIFY(ReadAll(name.toStdString()) == saved);
		if (!revert) return;
		QVERIFY(doc.d->Save());
		QVERIFY(QFileInfo(name).isFile());
		const QString kept = QFileInfo(name).path() + "/earth.wed.damaged.xml";
		QVERIFY(IBM ? ReadAll(kept.toStdString()) == saved : QFileInfo(kept).isDir());
	}

	// ---- Saving puts a complete new file in the place of the old one. These run on every system, without limits for the process.

	static QString	Folder(const Doc& doc)		{ return QFileInfo(QString::fromStdString(doc.File())).path(); }
	static void	Change(const Doc& doc)			// what is saved then is in none of the last two files
	{
		static int n = 0;
		const char * names[3] = { "Tower", "Taxi", "Hangar" };
		doc.Select(names[++n % 3]);
	}
	static bool	IsComplete(const QByteArray& xml)	{ return xml.startsWith("<?xml") && xml.trimmed().endsWith("</doc>"); }
	static bool	Write(const QString& path, const QByteArray& what)
	{
		QFile f(path);
		return f.open(QIODevice::WriteOnly) && f.write(what) == what.size();
	}
	static void	SetReadOnly(const QString& path, bool on)
	{
		QFile::setPermissions(path, on ? QFile::Permissions(QFile::ReadOwner) : QFile::ReadOwner | QFile::WriteOwner);
	}
	static QStringList	NewFiles(const QString& folder)	{ return QDir(folder).entryList({ kNewFile + QString("*"), kOldFile + QString("*") }, QDir::AllEntries | QDir::Hidden | QDir::System); }

	void SaveTwice(Doc& doc)						// so there is a backup
	{
		doc = NewDoc();
		FILL(doc);
		QVERIFY(doc.d->Save());
		Change(doc);
		QVERIFY(doc.d->Save());
	}
#define SAVE_TWICE(doc)	do { SaveTwice(doc); if (QTest::currentTestFailed()) return; } while (0)

	void savingLeavesCompleteFiles_data()
	{
		QTest::addColumn<QString>("fault");
		for (const char * f : { "none", "exception", "write error" }) QTest::newRow(f) << f;
	}
	void savingLeavesCompleteFiles()						// in the middle of it, where WED or the computer can die
	{
		QFETCH(QString, fault);
#if !IBM
		if (fault == "write error") QSKIP("only Windows can lock a file so");
#endif
		Doc doc;
		SAVE_TWICE(doc);
		SaveHook::AddTo(doc.d);
		const QString folder = Folder(doc);
		const auto before = Files(folder);
		const string content = doc.Content();
		map<QString, QByteArray> during;
		bool saved = false, threw = false;
		{
#if IBM
			std::optional<LockedBytes> lock;
#endif
			sWhileWriting = [&]
			{
				during = Files(folder);
#if IBM
				if (fault == "write error")
				{
					const QStringList saving = NewFiles(folder);
					lock.emplace(folder + "/" + (saving.isEmpty() ? QString("earth.wed.xml") : saving[0]), 0);
				}
#endif
				if (fault == "exception") throw std::runtime_error("from a test");
			};
			try { saved = doc.d->Save(); } catch (...) { threw = true; }
			sWhileWriting = nullptr;
		}
		QVERIFY2(!during.empty() && during["earth.wed.xml"] == before.at("earth.wed.xml"), "earth.wed.xml isn't complete while WED saves");
		QVERIFY2(during["earth.wed.bak.xml"] == before.at("earth.wed.bak.xml"), "the backup isn't there while WED saves");
		QVERIFY(!threw);
		QCOMPARE(saved, fault == "none");
		QCOMPARE(sAlerts.size(), int(!saved));
		if (!saved)
		{
			QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
			QVERIFY(Files(folder) == before && doc.d->IsDirty() && doc.Content() == content);
			QVERIFY(doc.d->Save());
		}
		const auto now = Files(folder);
		QCOMPARE(int(now.size()), 2);
		QVERIFY(IsComplete(now.at("earth.wed.xml")) && now.at("earth.wed.bak.xml") == before.at("earth.wed.xml") && !doc.d->IsDirty());
	}

	void everyStepOfSaving_data()
	{
		QTest::addColumn<QString>("state");						// of the files before
		QTest::addColumn<bool>("links");						// what the disk can do
		QTest::addColumn<bool>("replace");
		for (const char * state : { "good", "read-only", "damaged", "missing", "no backup" })
			for (int can = 0; can < 4; ++can)
				QTest::addRow("%s%s%s", state, can & 1 ? "" : ", no links", can & 2 ? "" : ", no replacing") << state << bool(can & 1) << bool(can & 2);
	}
	void everyStepOfSaving()									// WED can die before each one, and each one can fail
	{
		QFETCH(QString, state);
		QFETCH(bool, links);
		QFETCH(bool, replace);
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml";
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		vector<map<QString, QByteArray> > seen;					// at the steps, if none fails
		map<QString, QByteArray> seen_first;
		QByteArray seen_bad;
		string seen_old, seen_new;
		auto at = [](const map<QString, QByteArray>& files, const QString& name) { return files.count(name) ? files.at(name) : QByteArray(); };
		int steps = 0;
		bool failed = true;
		for (int fail = -1; failed; ++fail)						// -1: none
		{
			// The files as they shall be
			const QByteArray when = "step " + QByteArray::number(fail);
			SetReadOnly(folder + "/" + main, false);
			for (const QString& f : QDir(folder).entryList({ "*.damaged*" }, QDir::Files)) QVERIFY(QFile::remove(folder + "/" + f));
			QVERIFY2(doc.d->Save(), when);
			doc.d->Revert();									// the file has fewer decimals
			const string older = doc.Content();
			Change(doc);
			QVERIFY2(doc.d->Save(), when);
			string old = doc.Content();
			QByteArray bad;
			if (state == "damaged")
			{
				CutFile(doc.File());
				bad = ReadAll(doc.File());
				doc.d->SetDirty();
				sAnswers = { 1, 1 };
				doc.d->Revert();								// "Open backup"
				old = older;
			}
			if (state == "missing")
			{
				QVERIFY(QFile::remove(folder + "/" + main));
				old = older;
			}
			if (state == "no backup") QVERIFY(QFile::remove(folder + "/" + bak));
			if (state == "read-only") SetReadOnly(folder + "/" + main, true);
			Change(doc);
			const string content = doc.Content();
			const auto before = Files(folder);
			const QByteArray last_good = before.at(state == "damaged" || state == "missing" ? bak : main);
			sAlerts.clear();

			int step = 0;
			failed = false;
			vector<map<QString, QByteArray> > during;
			gFileStepHook = [&](const char * what, const char *) -> int
			{
				if (!strcmp(what, "look")) return 0;
				during.push_back(Files(folder));
				if (step++ == fail)
				{
					failed = true;
					return EIO;
				}
				if (!links && !strcmp(what, "link")) return 1;
				if (!replace && !strcmp(what, "replace")) return IBM ? 50 : EEXIST;		// 50: ERROR_NOT_SUPPORTED
				return 0;
			};
			const bool saved = doc.d->Save();
			gFileStepHook = nullptr;
			const auto now = Files(folder);
			during.push_back(now);
			if (fail < 0)
			{
				steps = step;
				QVERIFY(steps >= (state == "missing" ? 2 : 3) && saved && sAlerts.isEmpty());
				seen = during;
				seen_first = before;
				seen_bad = bad;
				seen_old = old;
				seen_new = content;
				failed = true;
			}
			for (const auto& f : during)
			{
				if (f.count(main) && f.at(main) != bad)
					QVERIFY2(IsComplete(f.at(main)) && (f.at(main) == last_good || !before.count(main) || f.at(main) == at(now, main)), when);
				else
					QVERIFY2(f.count(bak) && f.at(bak) == last_good, when);
				if (f.count(bak)) QVERIFY2(IsComplete(f.at(bak)), when);
				if (before.count(bak) && replace) QVERIFY2(f.count(bak), when);
				bool kept = bad.isEmpty();
				for (auto& one : f) kept = kept || one.second == bad;
				QVERIFY2(kept, when);
			}
			QVERIFY2(NewFiles(folder).isEmpty(), when);
			QVERIFY2(!QFile::exists(folder + "/earth.wed.bak.bak.xml"), when);
			QVERIFY2(doc.Content() == content && doc.d->IsDirty() == !saved, when);
#if IBM
			if (state == "read-only") QVERIFY2(!QFileInfo(folder + "/" + main).isWritable(), when);
#endif
			if (saved)
			{
				QVERIFY2(now.at(main) != last_good, when);
				const bool renewed = at(now, bak) == last_good;
				QVERIFY2(renewed || !sAlerts.isEmpty(), when);
				QVERIFY2(sAlerts.isEmpty() || sAlerts[0].startsWith("Saved."), qPrintable(sAlerts.join('|')));
			}
			else
			{
				QCOMPARE(sAlerts.size(), 1);
				QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
				if (replace || bad.size()) QVERIFY2(now == before, when);
				else QVERIFY2(now.count(main) == before.count(main) && (!before.count(main) || now.at(main) == last_good), when);
			}
		}

		// WED dies at each of the steps: the files go into other packages, and those are opened
		if (links != replace) return;							// nothing new there
		set<std::tuple<QByteArray, QByteArray, bool> > opened;
		for (size_t n = 0; n < seen.size(); ++n)
		{
			if (!opened.insert({ at(seen[n], main), at(seen[n], bak), seen[n].count(kNewFile) }).second) continue;
			const QByteArray when = "dead at step " + QByteArray::number(int(n));
			const bool by_itself = seen[n].count(main) && at(seen[n], main) != seen_bad;
			Doc dead;
			dead.name = NewPackage();
			const QString place = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(dead.name, "earth.wed.xml"))).path();
			for (auto& f : seen[n]) QVERIFY(Write(place + "/" + f.first, f.second));
			sQuestions.clear();
			sAnswers = { 1 };
			Open(dead);
			QVERIFY2(dead.d && sQuestions.size() == int(!by_itself), when);
			QVERIFY2(dead.Content() == (by_itself && (!seen_first.count(main) || at(seen[n], main) != at(seen_first, main)) ? seen_new : seen_old), when);
			for (int again = 0; again < 2; ++again)
			{
				Change(dead);
				QVERIFY2(dead.d->Save(), when);
				const auto now = Files(place);
				for (auto& f : seen[n])
					if (f.first == kNewFile || f.first.startsWith(kOldFile) || (f.first == main && !by_itself))
					{
						bool kept = false;
						for (auto& one : now) kept = kept || one.second == f.second;
						QVERIFY2(kept, when);
					}
			}
			CloseAll();
		}
	}

	void backupIsRenewed_data()
	{
		QTest::addColumn<QString>("state");
		for (const char * state : { "read-only file", "read-only backup", "read-only .bak.bak", ".bak.bak is a folder", "one file with two names" }) QTest::newRow(state) << state;
		if (IBM) QTest::newRow(".bak.bak held") << ".bak.bak held";
	}
	void backupIsRenewed()										// by each save, whatever is in the way
	{
		QFETCH(QString, state);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml", bakbak = folder + "/earth.wed.bak.bak.xml";
		if (state == "read-only file")		SetReadOnly(main, true);
		if (state == "read-only backup")	SetReadOnly(bak, true);
		if (state.contains(".bak.bak"))		QVERIFY(state.endsWith("folder") ? QDir().mkdir(bakbak) : Write(bakbak, "<doc"));
		if (state == "read-only .bak.bak")	SetReadOnly(bakbak, true);
		if (state.startsWith("one file"))
		{
			std::error_code err;
			QVERIFY(QFile::remove(bak));
			std::filesystem::create_hard_link(main.toStdU16String(), bak.toStdU16String(), err);
			if (err) QSKIP("no hard links on this disk");
		}
#if IBM
		std::optional<HeldFile> held;
		if (state == ".bak.bak held") QVERIFY(held.emplace(bakbak, 0).Works());
#endif
		for (int n = 0; n < 4; ++n)
		{
			const QByteArray before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save());
			const QByteArray now = ReadAll(main.toStdString());
			QVERIFY2(IsComplete(now) && now != before, QByteArray::number(n));
			QVERIFY2(ReadAll(bak.toStdString()) == before, "the backup isn't the version before, save " + QByteArray::number(n + 1));
			QVERIFY(sAlerts.isEmpty() && NewFiles(folder).isEmpty());
			if (state == "read-only file") QVERIFY(QFileInfo(main).permission(QFile::ReadUser) && !(QFile::permissions(main) & QFile::WriteOwner));
			QVERIFY(QFile::permissions(bak) & QFile::WriteOwner || !IBM);		// or an older WED can't replace it
		}
		if (state.contains(".bak.bak")) SetReadOnly(bakbak, false);
	}

	void backupIsHeld_data()
	{
		QTest::addColumn<bool>("read_only");					// earth.wed.xml
		QTest::addColumn<bool>("folder");						// in the place of the backup
		if (IBM) QTest::newRow("held") << false << false;
		if (IBM) QTest::newRow("held, read-only file") << true << false;
		QTest::newRow("a folder") << false << true;
	}
	void backupIsHeld()											// so it can't be renewed. The user hears that once, until one works again.
	{
		QFETCH(bool, read_only);
		QFETCH(bool, folder);
		Doc doc;
		SAVE_TWICE(doc);
		const QString main = Folder(doc) + "/earth.wed.xml", bak = Folder(doc) + "/earth.wed.bak.xml";
		SetReadOnly(main, read_only);
		for (int round = 0; round < 2; ++round)
		{
			const QByteArray older = ReadAll(bak.toStdString());
			QByteArray before;
			{
#if IBM
				HeldFile held(folder ? main + "x" : bak, 0);
				QVERIFY(held.Works() == !folder);
#endif
				if (folder) QVERIFY(QFile::remove(bak) && QDir().mkpath(bak + "/inside"));
				for (int n = 0; n < 3; ++n)
				{
					before = ReadAll(main.toStdString());
					Change(doc);
					QVERIFY(doc.d->Save() && !doc.d->IsDirty());
					QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != before);
					QCOMPARE(sAlerts.size(), round + 1);
					QVERIFY2(sAlerts.back().startsWith("Saved.") && sAlerts.back().contains("earth.wed.bak.xml"), qPrintable(sAlerts.back()));
					QVERIFY(NewFiles(Folder(doc)).isEmpty());
				}
			}
			if (folder)	QVERIFY(QDir(bak).removeRecursively());
			else		QVERIFY(ReadAll(bak.toStdString()) == older);
			before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save());
			QVERIFY(ReadAll(bak.toStdString()) == before);
			QCOMPARE(sAlerts.size(), round + 1);
		}
	}

	void fileIsHeld_data()
	{
		QTest::addColumn<int>("share");							// what the other program lets WED do
		QTest::addColumn<bool>("read_only");
		QTest::newRow("nothing") << 0 << false;
		QTest::newRow("read") << 1 << false;
		QTest::newRow("read and write") << 3 << false;
		QTest::newRow("delete") << 7 << false;
		QTest::newRow("read, read-only file") << 1 << true;
	}
	void fileIsHeld()											// earth.wed.xml: nothing is saved, and nothing is lost however often that fails
	{
#if !IBM
		QSKIP("only on Windows can a program do that");
#else
		QFETCH(int, share);
		QFETCH(bool, read_only);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		SetReadOnly(main, read_only);
		const auto before = Files(folder);
		Change(doc);
		const string content = doc.Content();
		for (int n = 1; n <= 3; ++n)
		{
			{
				HeldFile held(main, share);
				QVERIFY(held.Works() && !doc.d->Save());
			}
			QCOMPARE(sAlerts.size(), n);
			QVERIFY2(sAlerts.back().contains("still open") && sAlerts.back().contains("earth.wed.xml") && sAlerts.back().contains("other programs"), qPrintable(sAlerts.back()));
			QVERIFY(Files(folder) == before && doc.d->IsDirty() && doc.Content() == content);
			QVERIFY(QFileInfo(main).isWritable() == !read_only);
		}
		std::unique_ptr<HeldFile> held(new HeldFile(main, share));		// only for a moment, as a virus scanner does
		QVERIFY(held->Works());
		std::thread other([&] { Sleep(300); held->Release(); });
		const bool saved = doc.d->Save();
		other.join();
		QVERIFY(saved && !doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), 3);
		QVERIFY(Files(folder).size() == 2 && Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.xml"));
#endif
	}

	void newFilesOfDeadSave()									// they aren't in the way, are never opened, and go when they are old
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		const QByteArray other = ReadAll(doc.File()).replace("Tower", "Other");
		auto put = [&](const char * name, int days)
		{
			QFile f(folder + "/" + name);
			return Write(f.fileName(), other) && f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime);
		};
		QVERIFY(put("earth.wed.new", 0) && put("earth.wed.new2", 2) && put("earth.wed.new3", 0) && put("earth.wed.new40", 3));
		QVERIFY(put("earth.wed.news", 3) && put("earth.wed.new2.txt", 3) && put("earth.wed.damaged.xml", 3) && QDir().mkdir(folder + "/earth.wed.new5"));
		SetReadOnly(folder + "/earth.wed.new3", true);
		// An old earth.wed.xml on its way to the backup has the time when it was saved. Another WED can need it now.
		std::error_code err;
		QVERIFY(put("earth.wed.damaged7.xml", 3));
		std::filesystem::create_hard_link((folder + "/earth.wed.damaged7.xml").toStdU16String(), (folder + "/" + kOldFile).toStdU16String(), err);
		if (err) QVERIFY(put(kOldFile, 3));
		const QStringList stay { "earth.wed.new", "earth.wed.new3", "earth.wed.new5" , "earth.wed.news", "earth.wed.new2.txt", kOldFile };
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(doc.File());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before && IsComplete(ReadAll(doc.File())) && ReadAll(doc.File()) != other);
			const QStringList left = NewFiles(folder);
			QVERIFY2(QSet<QString>(left.begin(), left.end()) == QSet<QString>(stay.begin(), stay.end()), qPrintable(left.join(' ')));
			QVERIFY(ReadAll((folder + "/earth.wed.new").toStdString()) == other && QFile::exists(folder + "/earth.wed.damaged.xml"));
			QVERIFY(ReadAll((folder + "/" + kOldFile).toStdString()) == other);
		}
		SetReadOnly(folder + "/earth.wed.new3", false);

		const QString main = QString::fromStdString(doc.File()), bak = Backup(doc.File());
		CloseAll();
		QVERIFY(QFile::remove(main) && QFile::remove(bak));
		doc.d = nullptr;
		doc.w = nullptr;
		Open(doc);
		QVERIFY(doc.d && sQuestions.isEmpty() && !doc.Find("Other") && !doc.Find("Taxi"));
	}

	void twoDocumentsSave()										// two WEDs with one package. One saves all of it while the other is in the middle.
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		double bounds[4] = { -180, -90, 180, 90 };
		WED_Document other(doc.name, bounds);
		{
			QFile f(main);
			QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-3), QFileDevice::FileModificationTime));
		}
		const QByteArray before = ReadAll(main.toStdString());
		Change(doc);
		bool other_saved = false;
		gFileStepHook = [&](const char * what, const char *) -> int
		{
			if (strcmp(what, "replace")) return 0;
			gFileStepHook = nullptr;
			other_saved = other.Save();
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(saved && other_saved);
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QVERIFY(ReadAll(bak.toStdString()) == before && IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != before);
		QVERIFY(NewFiles(folder).isEmpty());
	}

	void stepIsDoneButFails_data()
	{
		QTest::addColumn<QString>("step");
		QTest::addColumn<QString>("onto");
		QTest::addColumn<bool>("damaged");
		QTest::addColumn<bool>("known");						// whether the file is known to be the same one afterwards. Not so on FAT.
		QTest::newRow("replace") << "replace" << "earth.wed.xml" << false << true;
		QTest::newRow("replace, damaged") << "replace" << "earth.wed.xml" << true << true;
		QTest::newRow("replace, other number") << "replace" << "earth.wed.xml" << false << false;
		QTest::newRow("replace, damaged, other number") << "replace" << "earth.wed.xml" << true << false;
		QTest::newRow("backup") << "replace" << "earth.wed.bak.xml" << false << true;
		QTest::newRow("missing") << "rename" << "earth.wed.xml" << false << true;
		QTest::newRow("link") << "link" << kOldFile << false << true;
		QTest::newRow("link, damaged") << "link" << "earth.wed.damaged.xml" << true << true;
		if (!IBM) QTest::newRow("unlink") << "unlink" << kNewFile << false << true;		// second half of a rename
	}
	void stepIsDoneButFails()									// the answer of a network folder got lost. The file that a step protects must stay.
	{
		QFETCH(QString, step);
		QFETCH(QString, onto);
		QFETCH(bool, damaged);
		QFETCH(bool, known);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		if (damaged)
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
		}
		const QByteArray before = ReadAll(main.toStdString()), older = ReadAll(bak.toStdString());
		const bool missing = step == "rename" || step == "unlink";
		if (missing) QVERIFY(QFile::remove(main));
		Change(doc);
		int count = 0;
		std::error_code err;
		gFileStepHook = [&](const char * what, const char * path) -> int
		{
			if (step != what || QFileInfo(QString::fromUtf8(path)).fileName() != onto || count) return 0;
			++count;
			const QString to = QString::fromUtf8(path), from = folder + "/" + (step == "link" ? "earth.wed.xml" : onto == "earth.wed.xml" ? kNewFile : kOldFile);
			if (step == "link")			std::filesystem::create_hard_link(from.toStdU16String(), to.toStdU16String(), err);
			else if (step == "unlink")	QFile::remove(to);
			else if (known)				std::filesystem::rename(from.toStdU16String(), to.toStdU16String(), err);
			else
			{
				const QByteArray all = ReadAll(from.toStdString());
				if (!QFile::remove(to) || !Write(to, all) || !QFile::remove(from)) count = 100;
			}
			return step == "unlink" ? ENOENT : EIO;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		if (err) QSKIP("no hard links on this disk");
		QCOMPARE(count, 1);
		QCOMPARE(saved, known);
		QCOMPARE(doc.d->IsDirty(), !known);
		QCOMPARE(sAlerts.size(), int(!known));
		const QByteArray now = ReadAll(main.toStdString());
		QVERIFY(IsComplete(now) && now != before && now != older);
		const auto files = Files(folder);
		QVERIFY(ReadAll(bak.toStdString()) == (damaged || missing || !known ? older : before));
		if (known) QVERIFY2(NewFiles(folder).isEmpty(), qPrintable(NewFiles(folder).join(' ')));
		bool kept = missing;
		for (auto& f : files) kept = kept || f.second == before;
		QVERIFY2(kept, "the file of before is gone");
		if (damaged) QVERIFY(files.count("earth.wed.damaged.xml") && files.at("earth.wed.damaged.xml") == before);
		Change(doc);
		QVERIFY(doc.d->Save() && !doc.d->IsDirty());
	}

	void fileCantBePutBack_data()
	{
		QTest::addColumn<bool>("damaged");
		QTest::addColumn<bool>("moved");						// it was moved away, but that reported an error
		QTest::newRow("good file") << false << false;
		QTest::newRow("damaged file") << true << false;
		QTest::newRow("good file, lost answer") << false << true;
	}
	void fileCantBePutBack()									// on a disk that can't replace, so earth.wed.xml is missing after the save has failed
	{
		QFETCH(bool, damaged);
		QFETCH(bool, moved);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		if (damaged)
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();
			QVERIFY(doc.d->Save());								// so there is a saved state to go back to
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();
			QVERIFY(QFile::remove(folder + "/earth.wed.damaged.xml"));
		}
		const QByteArray before = ReadAll(main.toStdString()), last_good = damaged ? ReadAll(bak.toStdString()) : before;
		Change(doc);
		gFileStepHook = [&](const char * what, const char * path) -> int
		{
			if (!strcmp(what, "replace"))	return IBM ? 50 : EEXIST;
			if (moved && !strcmp(what, "rename") && QString::fromUtf8(path).endsWith(kOldFile))
			{
				Write(QString::fromUtf8(path), before);			// another number, as on FAT
				QFile::remove(main);
				return EIO;
			}
			if (!strcmp(what, "rename"))	return QString::fromUtf8(path).endsWith("/earth.wed.xml") || QString::fromUtf8(path).endsWith("\\earth.wed.xml") ? EIO : 0;
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(!saved && !QFile::exists(main) && ReadAll(bak.toStdString()) == last_good);
		QCOMPARE(sAlerts.size(), 1);
		if (!moved) QVERIFY2(sAlerts[0].contains(damaged ? "earth.wed.damaged.xml" : "earth.wed.bak.xml"), qPrintable(sAlerts[0]));
		if (damaged) QVERIFY(ReadAll((folder + "/earth.wed.damaged.xml").toStdString()) == before);
		doc.w->MenuPicked(gui_Undo);							// to what was in the file. It's missing now.
		QVERIFY(doc.d->IsDirty());
		doc.w->MenuPicked(gui_Redo);
		QVERIFY(doc.d->Save() && !doc.d->IsDirty() && IsComplete(ReadAll(main.toStdString())) && ReadAll(bak.toStdString()) == last_good);
	}

	void cantLookAtFiles()										// WED can't tell whether a file is there: it takes it for there, and doesn't look for a free name for ever
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		int count = 0;
		gFileStepHook = [&](const char * what, const char *) { return strcmp(what, "look") ? 0 : (++count, EIO); };
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QVERIFY(ReadAll(bak.toStdString()) == before && ReadAll(main.toStdString()) != before && NewFiles(folder).isEmpty());
		}
		QVERIFY(count > 0 && count < 50);
		const QByteArray older = ReadAll(bak.toStdString());
		QVERIFY(Write(folder + "/" + kOldFile, "mine") && Write(folder + "/" + kNewFile, "mine"));		// names that are taken
		Change(doc);
		QVERIFY(doc.d->Save());
		QVERIFY(ReadAll((folder + "/" + kOldFile).toStdString()) == "mine" && ReadAll((folder + "/" + kNewFile).toStdString()) == "mine");
		QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(bak.toStdString()) == older);
		QCOMPARE(sAlerts.size(), 1);							// no new backup
	}

	void diskCantSync_data()
	{
		QTest::addColumn<int>("error");
		QTest::addColumn<bool>("saves");
#if IBM
		for (int e : { 1, 50, 120 })	QTest::addRow("can't: %d", e) << e << true;
		for (int e : { 112, 1117 })		QTest::addRow("lost: %d", e) << e << false;
#else
		for (int e : { EINVAL, ENOSYS, ENOTSUP })	QTest::addRow("can't: %d", e) << e << true;
		for (int e : { EIO, ENOSPC })				QTest::addRow("lost: %d", e) << e << false;
#endif
	}
	void diskCantSync()											// that is no reason not to save, but a real error is
	{
		QFETCH(int, error);
		QFETCH(bool, saves);
		Doc doc;
		SAVE_TWICE(doc);
		const auto before = Files(Folder(doc));
		Change(doc);
		gFileStepHook = [&](const char * what, const char *) { return strcmp(what, "sync") ? 0 : error; };
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QCOMPARE(saved, saves);
		QCOMPARE(sAlerts.size(), int(!saves));
		if (!saves) QVERIFY2(Files(Folder(doc)) == before && sAlerts[0].contains(QString::number(error)), qPrintable(sAlerts[0]));
	}

	void longPath_data()
	{
		QTest::addColumn<int>("length");
		for (int n : { 239, 241, 242, 245 }) QTest::addRow("%d", n) << n;		// earth.wed.bak.xml fits up to 241, earth.wed.xml up to 245
	}
	void longPath()												// of the package. WED can save wherever earth.wed.xml itself fits.
	{
#if !IBM
		QSKIP("only Windows has such a short limit");
#else
		QFETCH(int, length);
		Doc doc;
		doc.name = NewPackage();
		const int rest = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "earth.wed.xml"))).path().size() - int(doc.name.size());
		if (length - rest < 1 || length - rest > 200) QSKIP("the folder of the tests is too long or too short");
		const string name(length - rest, 'x');
		int package = -1;
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string one;
			gPackageMgr->GetNthPackageName(n, one);
			if (one == doc.name) package = n;
		}
		QVERIFY(package >= 0 && gPackageMgr->RenameCustomPackage(package, name));
		doc.name = name;
		Open(doc);
		QVERIFY(doc.d);
		FILL(doc);
		QVERIFY(doc.d->Save());
		QByteArray before;
		for (int n = 0; n < 3; ++n)
		{
			before = ReadAll(doc.File());
			Change(doc);
			QVERIFY2(doc.d->Save(), qPrintable(sAlerts.join('|')));
			QVERIFY(ReadAll(doc.File()) != before && IsComplete(ReadAll(doc.File())) && NewFiles(Folder(doc)).isEmpty());
			if (length <= 241) QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before);
		}
		QCOMPARE(sAlerts.size(), int(length > 241));				// no backup is possible there, and never was
		QVERIFY(sQuestions.isEmpty());
		{														// the first name for the new file is taken
			QVERIFY(Write(Folder(doc) + "/" + kNewFile, "mine"));
			sAnswers = { 1 };
			Change(doc);
			QVERIFY2(doc.d->Save(), qPrintable(sAlerts.join('|')));
			QCOMPARE(sQuestions.size(), int(length == 245));
			QVERIFY(ReadAll((Folder(doc) + "/" + kNewFile).toStdString()) == "mine");
		}
#endif
	}

	void noRightToReplace_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "Cancel", "write over", "damaged file", "missing file" }) QTest::newRow(how) << how;
	}
	void noRightToReplace()									// WED may make files and write over earth.wed.xml, but not delete, move or replace it
	{
		QFETCH(QString, how);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		if (how == "damaged file")
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
			sQuestions.clear();
		}
		if (how == "missing file") QVERIFY(QFile::remove(main));
		const auto before = Files(folder);
		{
			NoReplacing protect(folder, how == "missing file");
			if (how != "missing file" && !protect.Works()) QSKIP("This user can replace protected files");
			sConfirmAnswer = how != "Cancel";
			for (int n = 1; n <= 3; ++n)
			{
				Change(doc);
				const QByteArray old = QFile::exists(main) ? ReadAll(main.toStdString()) : QByteArray();
				const bool saved = doc.d->Save();
				QCOMPARE(saved, how == "write over" || how == "missing file");
				QCOMPARE(doc.d->IsDirty(), !saved);
				QCOMPARE(sQuestions.size(), how == "damaged file" ? 0 : how == "missing file" ? n - 1 : n);
				if (!sQuestions.isEmpty()) QVERIFY2(sQuestions.back().contains("earth.wed.xml") && sQuestions.back().contains("without a backup") && !sQuestions.back().contains("other programs"), qPrintable(sQuestions.back()));
				QCOMPARE(sAlerts.size(), how == "damaged file" ? n : 0);
				if (saved)	QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != old);
				else		QVERIFY(Files(folder) == before);
				QVERIFY(Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
				if (how != "missing file") QVERIFY2(NewFiles(folder).isEmpty(), qPrintable(NewFiles(folder).join(' ')));
				else QVERIFY(NewFiles(folder).size() <= 1);		// WED may not delete what it has made
			}
		}
		const QByteArray last = ReadAll(main.toStdString());
		sConfirmAnswer = 0;
		sQuestions.clear();
		Change(doc);
		QVERIFY(doc.d->Save() && sQuestions.isEmpty());				// with all rights again
		QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == (how == "damaged file" ? before.at("earth.wed.bak.xml") : last));
	}

	void fileIsLink_data()
	{
		QTest::addColumn<bool>("to_nothing");
		QTest::newRow("to a file") << false;
		QTest::newRow("to nothing") << true;
	}
	void fileIsLink()											// what it points to stays as it is, and the backup is a real file
	{
		QFETCH(bool, to_nothing);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", target = folder + "/mine.xml";
		QVERIFY(QFile::rename(main, target));
		std::error_code err;
		std::filesystem::create_symlink(target.toStdU16String(), main.toStdU16String(), err);
		if (err) QSKIP("This user can't make links");			// on Windows most can't
		const QByteArray before = ReadAll(target.toStdString()), older = ReadAll(Backup(doc.File()).toStdString());
		if (to_nothing) QVERIFY(QFile::remove(target));
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QVERIFY(!QFileInfo(main).isSymLink() && IsComplete(ReadAll(doc.File())) && NewFiles(folder).isEmpty());
		const QFileInfo bak(Backup(doc.File()));
		QVERIFY(!bak.isSymLink() && ReadAll(bak.filePath().toStdString()) == (to_nothing ? older : before));
		QCOMPARE(QFileInfo(folder + "/earth.wed.damaged.xml").isSymLink(), to_nothing);
		if (!to_nothing) QVERIFY(ReadAll(target.toStdString()) == before);
	}

	void otherUpperAndLowerCase()								// a file Earth.wed.xml, which WED also finds on Linux
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), other = folder + "/Earth.wed.xml";
		if (QFile::exists(other)) QSKIP("the same name on this disk");
		QVERIFY(QFile::rename(folder + "/earth.wed.xml", other));
		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(other.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			const auto now = Files(folder);
			QCOMPARE(int(now.size()), 2);
			QVERIFY(now.count("Earth.wed.xml") && now.at("Earth.wed.xml") != before && now.at("earth.wed.bak.xml") == before);
		}
		CutFile(other.toStdString());							// a damaged one must not become the backup, even if the backup has gone
		const QByteArray bad = ReadAll(other.toStdString());
		doc.d->SetDirty();
		sAnswers = { 1, 1 };
		doc.d->Revert();
		QVERIFY(QFile::remove(folder + "/earth.wed.bak.xml"));
		Change(doc);
		QVERIFY(doc.d->Save());
		const auto now = Files(folder);
		QVERIFY(now.count("earth.wed.damaged.xml") && now.at("earth.wed.damaged.xml") == bad && !now.count("earth.wed.bak.xml"));
	}

	void newFileIsReplaced()									// by another program, while WED writes it: that one must not become earth.wed.xml
	{
#if IBM
		QSKIP("an open file can't be replaced on Windows");
#else
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		const auto before = Files(folder);
		Change(doc);
		gFileStepHook = [&](const char * what, const char *) -> int
		{
			const QString name = folder + "/" + kNewFile;
			if (!strcmp(what, "sync") && QFile::remove(name)) Write(name, "<doc");
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(!saved && doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(Files(folder).at("earth.wed.xml") == before.at("earth.wed.xml") && Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
		QVERIFY(doc.d->Save());
#endif
	}

	void permissionsAreKept_data()
	{
		QTest::addColumn<int>("mode");
		if (IBM) QTest::newRow("access list") << 0;
		else for (int mode : { 0600, 0640, 0444, 0666 }) QTest::addRow("%o", mode) << mode;
	}
	void permissionsAreKept()									// of earth.wed.xml, over several saves
	{
		QFETCH(int, mode);
		Doc doc;
		SAVE_TWICE(doc);
		const QString main = QString::fromStdString(doc.File());
#if IBM
		const QString path = QDir::toNativeSeparators(main);
		QString said, plain;
		QVERIFY(RunIcacls({ path }, &plain));
		QVERIFY(RunIcacls({ path, "/grant", "*S-1-1-0:(RX)" }) && RunIcacls({ path }, &said) && said != plain);
#else
		QCOMPARE(chmod(doc.File().c_str(), mode), 0);
#endif
		for (int n = 0; n < 3; ++n)
		{
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
#if IBM
			QString now;
			QVERIFY(RunIcacls({ path }, &now));
			QCOMPARE(now, said);
#else
			struct stat s;
			QCOMPARE(stat(doc.File().c_str(), &s), 0);
			QCOMPARE(int(s.st_mode & 0777), mode);
#endif
		}
	}

	void noNewFilesInFolder_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "Cancel", "write over", "error before", "error while writing", "read-only file", "damaged file" }) QTest::newRow(how) << how;
	}
	void noNewFilesInFolder()									// then WED can only write over the file, and only if the user says so
	{
		QFETCH(QString, how);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		if (how == "damaged file")
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
			sQuestions.clear();
		}
		SaveHook::AddTo(doc.d);
		const auto before = Files(folder);
		Change(doc);
		const string content = doc.Content();
		const bool asks = !how.endsWith(" file"), fails = how.startsWith("error");
		if (how == "read-only file") SetReadOnly(main, true);
		bool saved, dirty = true;
		QByteArray over;
		{
			NoNewFiles protect(folder);
			if (!protect.Works()) QSKIP("This user can write to protected folders");
			sConfirmAnswer = how != "Cancel";
			if (how == "error before")			sWhileWriting = [] { throw std::runtime_error("from a test"); };
			if (how == "error while writing")	gFileStepHook = [](const char * what, const char *) { return strcmp(what, "write over") ? 0 : EIO; };
			saved = doc.d->Save();
			sWhileWriting = nullptr;
			gFileStepHook = nullptr;
			dirty = doc.d->IsDirty();
			over = Files(folder).at("earth.wed.xml");
			if (how == "error while writing")
			{
				doc.w->MenuPicked(gui_Undo);					// to what was in the file. That is damaged now.
				QVERIFY(doc.d->IsDirty());
				doc.w->MenuPicked(gui_Redo);
			}
		}
		if (how == "read-only file") SetReadOnly(main, false);
		QCOMPARE(saved, how == "write over");
		QCOMPARE(dirty, !saved);
		QVERIFY(doc.Content() == content);
		QCOMPARE(sQuestions.size(), int(asks));
		if (asks) QVERIFY2(sQuestions[0].contains("earth.wed.xml") && sQuestions[0].contains("without a backup") && sQuestions[0].contains("crash"), qPrintable(sQuestions[0]));
		QCOMPARE(sAlerts.size(), int(fails || !asks));				// Cancel needs none
		if (fails || !asks) QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
		QVERIFY(Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
		if (how == "error while writing")	QVERIFY(over != before.at("earth.wed.xml") && sAlerts[0].contains("damaged"));
		else if (!saved)					QVERIFY(Files(folder) == before);

		doc.d->SetDirty();
		QVERIFY(doc.d->Save());									// the folder can be written to again
		if (saved) QVERIFY(ReadAll(doc.File()) == over);			// byte for byte the same
		const QByteArray backup = Files(folder).at("earth.wed.bak.xml");
		if (how == "error while writing" || how == "damaged file")	QVERIFY(backup == before.at("earth.wed.bak.xml"));
		else if (saved)		QVERIFY(backup == over);
		else				QVERIFY(backup == before.at("earth.wed.xml"));
		QVERIFY(NewFiles(folder).isEmpty());
	}

	void crashFileIsComplete()									// it replaces an older one only if it's complete, and shows nothing: a command is open then
	{
		Doc doc;
		SAVE_TWICE(doc);
		SaveHook::AddTo(doc.d);
		const QString folder = Folder(doc), name = folder + "/earth.wed.crash.xml";
		const auto before = Files(folder);
		WED_GetWorld(doc.d)->StartCommand("Open");
		doc.d->Panic();
		const QByteArray first = ReadAll(name.toStdString());
		QVERIFY(IsComplete(first));
		bool threw = false;
		sWhileWriting = [] { throw std::runtime_error("from a test"); };
		try { doc.d->Panic(); } catch (...) { threw = true; }
		sWhileWriting = nullptr;
		WED_GetWorld(doc.d)->AbortCommand();
		QVERIFY(!threw && ReadAll(name.toStdString()) == first);
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty() && NewFiles(folder).isEmpty());
		doc.d->Panic();
		QVERIFY(IsComplete(ReadAll(name.toStdString())));
		QVERIFY(Files(folder).at("earth.wed.xml") == before.at("earth.wed.xml"));

		// If it can't be replaced, the new one gets a name that no later save deletes
		const QByteArray old = ReadAll(name.toStdString());
		Change(doc);
		gFileStepHook = [](const char * what, const char *) { return strcmp(what, "replace") ? 0 : IBM ? 5 : EACCES; };
		doc.d->Panic();
		gFileStepHook = nullptr;
		const QByteArray second = ReadAll((folder + "/earth.wed.crash2.xml").toStdString());
		QVERIFY(IsComplete(second) && second != old && ReadAll(name.toStdString()) == old && NewFiles(folder).isEmpty());
	}

	void savingWithForeignName()								// of the package
	{
		Doc doc;
		doc.name = NewPackage();
		const string name = "Fl\xC3\xBCgplatz \xE6\x9D\xB1\xE4\xBA\xAC";
		int package = -1;
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string one;
			gPackageMgr->GetNthPackageName(n, one);
			if (one == doc.name) package = n;
		}
		QVERIFY(package >= 0 && gPackageMgr->RenameCustomPackage(package, name));
		doc.name = name;
		Open(doc);
		QVERIFY(doc.d);
		FILL(doc);
		QVERIFY(doc.d->Save());
		SetReadOnly(QString::fromStdString(doc.File()), true);
		const QByteArray before = ReadAll(doc.File());
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before && Files(Folder(doc)).size() == 2);
		SetReadOnly(QString::fromStdString(doc.File()), false);
	}
#undef SAVE_TWICE

	void unknownChoiceIsLeftOut()								// a value of a newer WED. No name of ours can be written for it, and -1 made Save crash.
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		const QByteArray good = ReadAll(doc.File());
		const string name = doc.File();
		auto put = [&](const QByteArray& xml)
		{
			QFile f(QString::fromStdString(name));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size());
		};
		auto surface_of = [](const WED_Taxiway * t)
		{
			PropertyVal_t val;
			t->GetNthProperty(t->FindProperty("Surface"), val);
			return val.int_val;
		};
		const QRegularExpression surface(" surface=\"[^\"]*\"");
		QString newer = QString::fromUtf8(good);
		QCOMPARE(newer.count(surface), 1);
		const QString without = QString(newer).remove(surface);
		put(newer.replace(surface, " surface=\"Moon dust\"").toUtf8());
		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		WED_Taxiway * taxi = dynamic_cast<WED_Taxiway *>(doc.Find("Taxi"));
		QVERIFY(taxi && sAlerts.isEmpty());
		QCOMPARE(surface_of(taxi), -1);
		doc.Select("Taxi");										// so its properties are shown
		WaitForFrame(doc);

		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("'Taxi': Surface"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		auto lines = [](const QString& xml)						// of the objects without what changes with the selection. Their order isn't fixed.
		{
			QStringList all = xml.split('\n').filter(QRegularExpression("taxiway|runway|facade|point|hierarchy|marking"));
			all.sort();
			return all;
		};
		QCOMPARE(lines(QString::fromUtf8(ReadAll(name))), lines(without));
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);							// the user knows

		// A member of a set, which only an import could bring in
		WED_AirportNode * node = dynamic_cast<WED_AirportNode *>(doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0));
		QVERIFY(node);
		node->StartCommand("Lines");
		node->SetAttributes({ -1, line_SolidYellow });
		node->CommitCommand();
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("Attributes") && sAlerts[1].contains("'Taxi': Surface"), qPrintable(sAlerts[1]));
		QVERIFY(!ReadAll(name).contains("<marking/>"));

		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		taxi = dynamic_cast<WED_Taxiway *>(doc.Find("Taxi"));
		QVERIFY(taxi && ENUM_Domain(surface_of(taxi)) == Surface_Type);
		node = dynamic_cast<WED_AirportNode *>(taxi->GetNthChild(0)->GetNthChild(0));
		set<int> lines_now;
		node->GetAttributes(lines_now);
		QVERIFY(lines_now == set<int>{ line_SolidYellow });
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 2);
	}

	void unknownMembersAreTold()								// of a set in a file of a newer WED. They went without a word.
	{
		Doc doc = NewDoc();
		const string error = AddTo(WED_GetWorld(doc.d), R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects", "Facades"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.0}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp", "ramp_start.traffic": ["Props"], "point.latitude": 42.005, "point.longitude": -71.0}}])");
		QVERIFY2(error.empty(), error.c_str());
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		const QByteArray good = ReadAll(doc.File());
		QByteArray newer = good;
		QVERIFY(newer.count("value=\"Facades\"") == 1 && newer.count(" traffic=\"8\"") == 1);
		newer.replace("value=\"Facades\"", "value=\"Newer kind\"").replace(" traffic=\"8\"", " traffic=\"72\"");
		auto put = [&](const QByteArray& xml)
		{
			QFile f(QString::fromStdString(doc.File()));
			return f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size();
		};
		auto reopen = [&] { CloseAll(); Open(doc); };
		QVERIFY(put(newer));
		reopen();
		QVERIFY(doc.d && !doc.d->IsDirty() && sAlerts.isEmpty());
		QCOMPARE(ReadAll(doc.File()), newer);							// opening alone loses nothing
		QVERIFY(doc.d->Save() && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);									// once
		QVERIFY2(sAlerts[0].contains("'Zone': Exclusions\n") && sAlerts[0].contains("'Ramp': Equipment Type\n"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		const QByteArray saved = ReadAll(doc.File());
		QVERIFY(saved.contains("value=\"Objects\"") && !saved.contains("Newer kind") && saved.contains(" traffic=\"8\""));
		reopen();
		QVERIFY(doc.d && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);

		// Not told: what is gone with its object, and what a file had that wasn't taken
		QVERIFY(put(newer));
		reopen();
		QVERIFY(doc.d);
		for (const char * name : { "Zone", "Ramp" })
		{
			WED_Thing * t = doc.Find(name);
			QVERIFY(t);
			t->StartCommand("Delete");
			while (t->CountChildren()) { WED_Thing * c = t->GetNthChild(0); c->SetParent(NULL, 0); c->Delete(); }
			t->SetParent(NULL, 0);
			t->Delete();
			t->CommitCommand();
		}
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(put(good));
		reopen();
		QVERIFY(put(newer.left(newer.size() - 10)));					// a member is read before the error comes
		doc.d->SetDirty();
		sAnswers = { 1, 0 };											// "Revert", and not the backup
		try { doc.d->Revert(); } catch (...) { }
		const int alerts = sAlerts.size();
		QVERIFY(doc.d->Save());
		QVERIFY2(sAlerts.mid(alerts).filter("Zone").isEmpty(), qPrintable(sAlerts.join("\n")));
	}

	static QString	Attributes(std::function<void(WED_XMLElement&)> add)	// as they are in the file
	{
		const QTemporaryDir dir;
		const string path = dir.filePath("x.xml").toStdString();
		if (FILE * f = fopen(path.c_str(), "w"))
		{
			{ WED_XMLElement e("x", 0, f); add(e); }
			fclose(f);
		}
		return QString::fromUtf8(ReadAll(path)).trimmed();
	}
	void wholeNumbersInTheFile_data()
	{
		QTest::addColumn<int>("number");
		for (int n : { 0, 1, -1, 9, 10, 99, -100, 81920, 1073741819, 1073741829, 1999999999, 2147483639, INT_MAX, -INT_MAX, INT_MIN }) QTest::addRow("%d", n) << n;		// INT_MIN never ended
	}
	void wholeNumbersInTheFile()
	{
		QFETCH(int, number);
		QCOMPARE(Attributes([&](WED_XMLElement& e) { e.add_attr_int("n", number); }), QString("<x n=\"%1\"/>").arg(number));
	}

	// What WED wrote before 2026-12-28, for less than 81920
	static string	OldDecimals(double value, int dec)
	{
		if (value == 0.0) return "0.0";
		string whole, part;
		const bool negative = value < 0;
		if (negative) value = -value;
		double add(0.5);
		for (int i = 0; i < dec; ++i) add *= 0.1;
		value += dec == 9 ? 0.0000000005 : add;
		int ivalue = value;
		value -= ivalue;
		whole = std::to_string(ivalue);
		while (dec--)
		{
			value *= 10.0;
			const int digit = value;
			value -= digit;
			part += '0' + digit;
		}
		return (negative ? "-" : "") + whole + (part.empty() ? "" : "." + part);
	}
	void decimalsAreAsBefore()									// byte for byte
	{
		vector<double> values = { 0.0, 1e-12, -1e-12, 0.05, 0.5, 0.999999, 9.9999999999, 81919.0, 81919.4, 81919.499999, -81919.4 };
		for (int n = 0; n < 82000; ++n) values.push_back(n * 0.99899 * (n & 1 ? 1 : -1));
		for (int n = 0; n < 40000; ++n) values.push_back((n - 20000) * 0.0090000123);		// degrees
		QStringList wrong;
		QString expect = "<x";
		const QString found = Attributes([&](WED_XMLElement& e)
		{
			for (int dec = 0; dec < 10; ++dec)
				for (double v : values)
				{
					e.add_attr_double("n", v, dec);
					expect += " n=\"" + QString::fromStdString(OldDecimals(v, dec)) + "\"";
				}
		});
		const QStringList a = found.split(' '), b = (expect + "/>").split(' ');
		QCOMPARE(a.size(), b.size());
		for (int n = 0; n < a.size(); ++n) if (a[n] != b[n]) wrong << a[n] + " " + b[n];
		QVERIFY2(wrong.isEmpty(), qPrintable(wrong.mid(0, 5).join(", ")));
	}
	void largeDecimals_data()
	{
		QTest::addColumn<double>("number");
		QTest::addColumn<int>("decimals");
		QTest::addColumn<QString>("text");						// empty: any that reads back as the same
		QTest::newRow("last of the old way") << 81919.75 << 2 << "81919.75";
		QTest::newRow("rounded up") << 81919.9999 << 2 << "81920.00";
		QTest::newRow("first of the new way") << 81920.0 << 9 << "81920.000000000";
		QTest::newRow("no decimals") << -100000.4 << 0 << "-100000";
		QTest::newRow("100000") << 100000.0 << 3 << "100000.000";
		QTest::newRow("5000000") << 5000000.0 << 2 << "5000000.00";
		QTest::newRow("more than an int holds") << -4294967297.25 << 2 << "-4294967297.25";
		QTest::newRow("1e300") << 1e300 << 9 << "";
		QTest::newRow("-1e300") << -1e300 << 2 << "";
	}
	void largeDecimals()
	{
		QFETCH(double, number);
		QFETCH(int, decimals);
		QFETCH(QString, text);
		const QString found = Attributes([&](WED_XMLElement& e) { e.add_attr_double("n", number, decimals); }).section('"', 1, 1);
		if (!text.isEmpty()) QCOMPARE(found, text);
		QVERIFY(QRegularExpression("^-?[0-9]+(\\.[0-9]+)?$").match(found).hasMatch());
		QVERIFY2(fabs(found.toDouble() / number - 1) < 1e-4, qPrintable(found));
	}

	void oddNumbersAreSaved()									// 100000 became 18080, 5000000 something that no XML reader takes
	{
		Doc doc = NewDoc();
		QVERIFY(ImportLines(doc, "OBJECT_MSL 0 -70.9 41.1 5 90"));
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(WED_GetWorld(doc.d), back_inserter(objects));
		QCOMPARE(int(objects.size()), 2);
		auto set = [&](double msl, double heading)
		{
			objects[0]->StartOperation("Numbers");
			objects[0]->SetName("Odd");
			objects[0]->SetCustomMSL(msl, false);
			objects[0]->SetHeading(heading);
			objects[0]->CommitOperation();
		};
		for (double msl : { 100000.0, -5000000.0, 1e300 })
		{
			set(msl, 90);
			QVERIFY(doc.d->Save() && doc.d->Save());
			QVERIFY(sAlerts.isEmpty());
			CloseAll();
			Open(doc);
			QVERIFY(doc.d && sAlerts.isEmpty());
			objects = { dynamic_cast<WED_ObjPlacement *>(doc.Find("Odd")) };
			QVERIFY(objects[0]);
			QVERIFY2(fabs(objects[0]->GetCustomMSL() / msl - 1) < 1e-9, qPrintable(QString::number(objects[0]->GetCustomMSL())));
		}
		// No text can stand for these. They are left out, and the user hears of it once.
		set(std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity());
		QVERIFY(doc.d->Save() && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("'Odd': Elevation") && sAlerts[0].contains("'Odd': heading"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		CloseAll();
		Open(doc);
		QVERIFY(doc.d);
		QCOMPARE(sAlerts.size(), 1);
		objects = { dynamic_cast<WED_ObjPlacement *>(doc.Find("Odd")) };
		QVERIFY(objects[0]);
		QCOMPARE(objects[0]->WED_GISPoint_Heading::GetHeading(), 0.0);
		QCOMPARE(objects[0]->GetCustomMSL(), 0.0);
	}

	void openingWhileTheDiskIsAway()							// that isn't a new package: WED would write an empty one over it
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string content = doc.Content();
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		CloseAll();
		Doc again;
		again.name = doc.name;
		QVERIFY(QDir().rename(folder, folder + " away"));
		Open(again);
		QVERIFY(QDir().rename(folder + " away", folder));
		QVERIFY(!again.d);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sQuestions.isEmpty());
		Open(again);
		QVERIFY(again.d && again.Content() == content);
	}

	void missingFile_data()
	{
		QTest::addColumn<QString>("backup");
		QTest::addColumn<bool>("revert");						// or open the package
		QTest::addColumn<int>("answer");						// 1: "Open backup", 2: "Start empty"
		QTest::newRow("Open, Cancel") << "good" << false << 0;
		QTest::newRow("Open, Open backup") << "good" << false << 1;
		QTest::newRow("Open, Start empty") << "good" << false << 2;
		QTest::newRow("Open, damaged backup, Cancel") << "cut" << false << 0;
		QTest::newRow("Open, damaged backup, Start empty") << "cut" << false << 2;
		QTest::newRow("Open, no backup") << "" << false << 0;
		QTest::newRow("Open, file can't be read") << "unreadable" << false << 0;
		QTest::newRow("Revert, Cancel") << "good" << true << 0;
		QTest::newRow("Revert, Open backup") << "good" << true << 1;
		QTest::newRow("Revert, damaged backup") << "cut" << true << 0;
	}
	void missingFile()											// only without a backup it's a new package
	{
		QFETCH(QString, backup);
		QFETCH(bool, revert);
		QFETCH(int, answer);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string content = doc.Content(), file = doc.File();
		const QString name = QString::fromStdString(file);
		const bool good = backup == "good", cut = backup == "cut", unreadable = backup == "unreadable";
		if (unreadable)
		{
			QVERIFY(QFile::setPermissions(name, QFile::WriteOwner));
			if (QFile(name).open(QIODevice::ReadOnly)) QSKIP("This user can read every file");
		}
		else if (backup.isEmpty())	QVERIFY(QFile::remove(name));
		else						QVERIFY(QFile::rename(name, Backup(file)));
		if (cut) CutFile(Backup(file).toStdString());
		gPackageMgr->Rescan();
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string package;
			gPackageMgr->GetNthPackageName(n, package);
			if (package == doc.name) QCOMPARE(gPackageMgr->HasXML(n), !backup.isEmpty());
		}
		const QByteArray kept = good || cut ? ReadAll(Backup(file).toStdString()) : QByteArray();
		if (revert)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			const string before = doc.Content();
			sAnswers = { 1, answer };
			doc.w->MenuPicked(gui_Revert);
			QCOMPARE(sQuestions.size(), 1 + good);
			QCOMPARE(sOption, QString());						// it's no way out of a document with content
			QVERIFY(doc.Content() == (answer ? content : before) && doc.d->IsDirty());
		}
		else
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
			sAnswers = { cut && answer ? 1 : answer };			// there it's the first button
			Open(doc);
			QCOMPARE(sQuestions.size(), int(good || cut));
			if (good || cut) QVERIFY(sQuestions[0].contains("earth.wed.xml is missing"));
			QCOMPARE(sOption, QString(good ? "Start empty" : ""));
			const bool empty = answer == 2 || backup.isEmpty();
			QCOMPARE(doc.d != nullptr, answer || empty);
			if (answer == 1) QVERIFY(doc.Content() == content && doc.d->IsDirty() && doc.d->IsOnDisk());
			if (empty) QVERIFY(!doc.Find("Tower") && !doc.d->IsDirty() && !doc.d->IsOnDisk());
		}
		QCOMPARE(sAlerts.size(), int((cut && revert) || unreadable));
		if (unreadable) QVERIFY(QFile::setPermissions(name, QFile::ReadOwner | QFile::WriteOwner));
		if (kept.isEmpty()) return;
		QCOMPARE(QFile::exists(name), false);
		QVERIFY(ReadAll(Backup(file).toStdString()) == kept);
		if (!doc.d) return;
		QVERIFY(doc.d->Save());
		QVERIFY(ReadAll(Backup(file).toStdString()) == kept);
		if (answer != 2) return;
		FILL(doc);
		QVERIFY(doc.d->Save());									// the backup is replaced now
		QVERIFY(ReadAll(Backup(file).toStdString()) != kept);
		doc.d->Revert();
		QVERIFY(doc.Find("Tower") && doc.Find("Hangar") && !doc.d->IsDirty());
	}

	void startEmptyAndImport()									// the backup doesn't get in the way of exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const QString folder = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		QVERIFY(QDir().mkpath(folder + "/Earth nav data"));
		QFile f(folder + "/Earth nav data/apt.dat"), b(folder + "/earth.wed.bak.xml");
		QVERIFY(f.open(QIODevice::WriteOnly) && b.open(QIODevice::WriteOnly));
		f.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n"
				"100 30.00 1 0 0.25 0 0 0 09 42.0 -71.0 0 0 1 0 0 0 27 42.0 -70.98 0 0 1 0 0 0\n99\n");
		b.write("<doc");
		f.close();
		b.close();
		gPackageMgr->Rescan();
		sAnswers = { 1, 1 };									// "Start empty", "Yes"
		Open(doc);
		QCOMPARE(sQuestions.size(), 2);
		QVERIFY(!sQuestions[1].contains("does not include the WED design files"));
		QVERIFY(doc.d && doc.Find("Test") && doc.d->IsDirty());
	}

	void unreadFileIsKept_data()
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<bool>("backup");
		for (const char * file : { "newer WED", "no permission", "cut" })
			for (bool backup : { true, false })
				QTest::addRow("%s%s", file, backup ? "" : ", no backup") << file << backup;
	}
	void unreadFileIsKept()										// it can be the newest work. Whatever is saved after it, it stays on the disk.
	{
		QFETCH(QString, file);
		QFETCH(bool, backup);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();
		const QString name = QString::fromStdString(doc.File()), folder = QFileInfo(name).path();
		if (backup) QVERIFY(QFile::copy(name, Backup(doc.File())));
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		for (int round = 0; round < 2; ++round)					// the second time there is an older one already
		{
			QByteArray newest = ReadAll(doc.File());
			if (file == "newer WED")	newest.replace("class=\"WED_TowerViewpoint\"", "class=\"WED_FromTheFuture\"").append(QByteArray(round, '\n'));
			if (file == "cut")			newest.truncate(newest.size() / 2 + round);
			QFile f(name);
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(newest) == newest.size());
			f.close();
			if (file == "no permission")
			{
				QVERIFY(f.setPermissions(QFile::WriteOwner));
				if (f.open(QIODevice::ReadOnly)) QSKIP("This user can read every file");
			}
			sAnswers = { 1, 0 };								// Revert, and no backup: the document stays as it is
			doc.w->MenuPicked(gui_Revert);
			QVERIFY(doc.d->IsDirty());
			for (int n = 0; n < 3; ++n)
			{
				doc.Select(n % 2 ? "Tower" : "Taxi");
				QVERIFY(doc.d->Save());
				const QString kept = folder + (round ? "/earth.wed.damaged2.xml" : "/earth.wed.damaged.xml");
				QVERIFY(QFile::exists(kept));
				if (file == "no permission") QVERIFY(QFile::setPermissions(kept, QFile::ReadOwner | QFile::WriteOwner));
				QVERIFY(ReadAll(kept.toStdString()) == newest);
			}
			doc.d->SetDirty();
		}
		QVERIFY(QFile::exists(folder + "/earth.wed.damaged.xml"));
	}

	void unreadFileInReadOnlyFolder()							// it can't be moved, and must not be written over
	{
#if !IBM
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		CutFile(doc.File());
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		const auto before = Files(folder);
		sAnswers = { 1 };
		doc.w->MenuPicked(gui_Revert);
		sAlerts.clear();
		{
			FailingDisk failing("read-only folder", { folder });
			if (failing.root) QSKIP("This user can write to read-only folders");
			QVERIFY(!doc.d->Save());
		}
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sAlerts[0].contains("your work is still open"));
		QVERIFY(Files(folder) == before && doc.d->IsDirty());
		QVERIFY(doc.d->Save());
#endif
	}

	void failedSaveWithoutBackup()								// the folder is read-only, so WED writes over the file if the user wants that
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		{
			FailingDisk failing("read-only folder", { folder });
			if (failing.root) QSKIP("This user can write to read-only folders");
			sAnswers = { 1 };
			QVERIFY(doc.d->Save());								// has always worked
		}
		QCOMPARE(sQuestions.size(), 1);
		const auto files = Files(folder);
		doc.Select("Taxi");
		const string content = doc.Content();
		{
			FailingDisk failing("full, read-only folder", { folder });
			sSaveAnswers = { close_Save };
			sAnswers = { 1 };
			QVERIFY(!doc.d->TryClose());
		}
		QCOMPARE(sQuestions.size(), 2);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(Files(folder) == files);						// the disk was full before WED came to the file
		QVERIFY(doc.Content() == content && doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
		doc.w->MenuPicked(gui_Undo);							// to what is in the file
		QVERIFY(!doc.d->IsDirty() && !ImplOf(doc.w)->isWindowModified());
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());
		QVERIFY(!doc.d->IsDirty() && !ImplOf(doc.w)->isWindowModified());
#endif
	}
	void importAtOpeningIsChanged()								// from a package that has only exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const string folder = gPackageMgr->ComputePath(doc.name, "Earth nav data");
		QVERIFY(QDir().mkpath(QString::fromStdString(folder)));
		QFile f(QString::fromStdString(folder + "/apt.dat"));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n"
				"100 30.00 1 0 0.25 0 0 0 09 42.0 -71.0 0 0 1 0 0 0 27 42.0 -70.98 0 0 1 0 0 0\n99\n");
		f.close();
		gPackageMgr->Rescan();
		sAnswers = { 1 };
		Open(doc);
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(doc.d && doc.Find("Test"));
		QVERIFY(!doc.d->IsOnDisk() && doc.d->IsDirty());
		QVERIFY(ImplOf(doc.w)->isWindowModified());
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
	}

	void renameToTakenFolder()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		QVERIFY(mStart->OpenPackage(a));
		QVERIFY(QDir().rename(s.Path(a), s.Path("Moved away")));
		gPackageMgr->Rescan();
		QCOMPARE(s.Row(a), -1);
		s.Front();
		s.Rename(b, a);											// the open document would save into it
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(b) && !s.IsFolder(a));
		QVERIFY(QDir().rename(s.Path("Moved away"), s.Path(a)));
		CloseAll();
		s.Front();

		QVERIFY(QDir().mkdir(s.Path("Not in the list yet")));
		s.Rename(b, "Not in the list yet");
		QTRY_COMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(b) && s.IsFolder("Not in the list yet"));

		s.Rename(b, "\xC3\x89t\xC3\xA9");						// the case of the own name, not only ASCII
		QTRY_VERIFY(s.IsFolder("\xC3\x89t\xC3\xA9"));
		s.Rename("\xC3\x89t\xC3\xA9", "\xC3\xA9t\xC3\xA9");
		QTRY_VERIFY(s.Names().contains(QString::fromUtf8("\xC3\xA9t\xC3\xA9")));
		QCOMPARE(sAlerts.size(), 2);
	}

	void renameRefused()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		s.Rename(a, b);											// empty: Linux and the Mac would replace it
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(a) && s.IsFolder(b));
		QCOMPARE(s.Selected(), a);
		s.Rename(a, b + "/x");									// would move it into the other one
		QTRY_COMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(b + "/x"));
		s.Rename(a, ".hidden");									// would be gone from the list
		QTRY_COMPARE(sAlerts.size(), 3);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(".hidden"));
		s.Rename(a, a + " ");									// Windows drops both from the name of the folder
		QTRY_COMPARE(sAlerts.size(), 4);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(a + " "));
		s.Rename(a, "Dot at the end.");
		QTRY_COMPARE(sAlerts.size(), 5);
		QVERIFY(s.IsFolder(a) && !s.IsFolder("Dot at the end."));
		s.Rename(a, "");
		QTest::qWait(50);
		QCOMPARE(sAlerts.size(), 5);
		QVERIFY(s.IsFolder(a));
		QVERIFY(mStart->OpenPackage(a));
		s.Front();
		s.StartEdit(a);
		QVERIFY(!s.Editor());
	}

	void readOnlySceneryFolder()
	{
#if !IBM														// a folder isn't read-only there
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		QFile folder(s.Path(""));
		const QFile::Permissions before = folder.permissions();
		QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
		if (QFileInfo(folder).isWritable())
		{
			folder.setPermissions(before);
			QSKIP("This user can write to read-only folders");		// root, for example in a container
		}
		QTest::mouseClick(s.new_package, Qt::LeftButton);
		const int after_new = sAlerts.size();
		s.Rename(a, "Not possible");
		QTest::qWait(200);
		QVERIFY(folder.setPermissions(before));					// before any check can end the test
		QCOMPARE(after_new, 1);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && s.Names().contains(QString::fromStdString(a)) && !s.Names().contains("Not possible"));
		QCOMPARE(s.Selected(), a);
#endif
	}

	void editMenuInRename()										// GUI_QtFocus gives the Edit menu to the editor
	{
		Start s(mStart);
		const string a = NewPackage();
		auto can = [](int cmd) { string name; int check = 0; return gApplication->DispatchCanHandleCommand(cmd, name, check) != 0; };
		s.StartEdit(a);
		QVERIFY(s.Editor());
		QVERIFY(can(gui_SelectAll) && can(gui_Paste));
		s.Editor()->deselect();
		gApplication->DispatchHandleCommand(gui_SelectAll);
		QCOMPARE(s.Editor()->selectedText().toStdString(), a);
		QTest::keyClick(s.Editor(), Qt::Key_Escape);
		QTRY_VERIFY(!s.Editor() && !can(gui_Paste));
		QVERIFY(s.IsFolder(a));
	}

	void editMenuInWidgetWindow_data()
	{
		QTest::addColumn<bool>("alone");
		QTest::addColumn<bool>("before");					// the field has the focus before there is a GUI_QtFocus
		QTest::newRow("in a widget") << false << false;
		QTest::newRow("alone") << true << false;
		QTest::newRow("in a widget, focus first") << false << true;
		QTest::newRow("alone, focus first") << true << true;
	}
	void editMenuInWidgetWindow()								// also if the widget of the window takes the focus itself
	{
		QFETCH(bool, alone);
		QFETCH(bool, before);
		FieldWindow w(alone);
		QVERIFY(QTest::qWaitForWindowActive(w.Impl()->windowHandle()));
		w.field->setFocus();
		QTRY_VERIFY(w.field->hasFocus());
		if (before)											// on the Mac so already in the constructor
		{
			delete w.focus;
			w.focus = new GUI_QtFocus(&w, w.Impl()->content);
		}
		w.field->deselect();
		string name;
		int check = 0;
		QTRY_VERIFY(gApplication->DispatchCanHandleCommand(gui_SelectAll, name, check));
		gApplication->DispatchHandleCommand(gui_SelectAll);
		QCOMPARE(w.field->selectedText(), QString("text"));
	}

	void changeFolder()
	{
		OtherFolder other;
		Start s(mStart);
		sFolderAnswer = other.dir.path().toStdString();
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains(other.dir.path()) && s.folder->toolTip().contains(other.dir.path()));
		QVERIFY(s.folder->text().contains("12.3.4"));			// at once: the package manager reads it after its message
		sFolderAnswer += "/Resources";							// not an X-Plane folder
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains("12.3.4"));
	}

	void folderBlockedByDocuments()
	{
		OtherFolder other;
		Start s(mStart);
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());
		Doc docs[2] = { NewDoc(), NewDoc() };
		const QStringList names = s.Names();
		sFolderAnswer = other.dir.path().toStdString();
		auto blocked = [&]
		{
			string name, root;
			int check = 0;
			const bool off = !mStart->CanHandleCommand(wed_ChangeSystem, name, check) && !s.choose_folder->isEnabled() && !s.choose_folder->toolTip().isEmpty();
			mStart->HandleCommand(wed_ChangeSystem);			// what a button sends
			gPackageMgr->GetXPlaneFolder(root);
			return off && sFolderAsked == 0 && root == other.home && s.Names() == names;
		};
		QVERIFY(blocked());
		docs[0].d->TryClose();
		QTRY_VERIFY(!docs[0].IsOpen());
		QVERIFY(blocked());
		docs[1].d->TryClose();
		QTRY_VERIFY(!docs[1].IsOpen());
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());		// at once
		s.Front();												// buttons send their command to the active window
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
	}

	void startWithoutFolder()									// the folder goes away while WED runs, for example with its disk
	{
		struct Away {											// moves it, and back at the end of each part
			string	home, away;
			bool	gone;
			Away()	{ gPackageMgr->GetXPlaneFolder(home); away = home + " away"; gone = QDir().rename(QString::fromStdString(home), QString::fromStdString(away)); }
			~Away()	{ if (gone) QDir().rename(QString::fromStdString(away), QString::fromStdString(home)); }
		};
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		gPackageMgr->Rescan();
		const QStringList names = s.Names();
		auto can = [&](int cmd) { string name; int check = 0; return mStart->CanHandleCommand(cmd, name, check) != 0; };
		{
			Away away;
			if (!away.gone) QSKIP("The system doesn't let the folder be moved");		// Windows
			mStart->Activate();
			QVERIFY(s.choose_first->isVisible() && s.choose_first->isEnabled() && !s.list->isVisible());
			QVERIFY(s.text->text().startsWith("To begin"));
			QVERIFY(!can(wed_NewPackage) && !can(wed_OpenPackage) && can(wed_ChangeSystem));
		}
		mStart->Activate();
		QVERIFY(s.list->isVisible() && !s.choose_first->isVisible());
		QCOMPARE(s.Names(), names);
		QCOMPARE(s.Selected(), a);

		Doc doc = NewDoc();
		{
			Away away;
			mStart->Activate();
			QVERIFY(s.choose_first->isVisible() && !s.choose_first->isEnabled() && !can(wed_ChangeSystem));
			QVERIFY(s.text->text().contains("Close all scenery packages"));
		}
		mStart->Activate();
		QVERIFY(s.list->isVisible());
	}

	void oddNames()
	{
		Start s(mStart);
		const string a = NewPackage();
		s.Rename(a, ".hidden");									// it would be gone from the list
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(".hidden"));
		const string umlaut = "K\xC3\xB6ln \xE6\x9D\xB1\xE4\xBA\xAC";
		s.Rename(a, umlaut);
		QTRY_VERIFY(s.IsFolder(umlaut));
		QCOMPARE(s.Selected(), umlaut);
#if LIN															// from a zip of an old Windows, say: not UTF-8
		const string old = "K\xF6ln";
		string path = gPackageMgr->ComputePath(old, "");
		QCOMPARE(mkdir(path.c_str(), 0755), 0);
		gPackageMgr->Rescan();
		QVERIFY(mStart->OpenPackage(old));
		s.Front();
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);		// still the same one
		CloseAll();
		s.Front();
		QTest::keyClick(s.list, Qt::Key_F2);
		QVERIFY(s.Editor());
		s.Editor()->setText("Bonn");
		QTest::keyClick(s.Editor(), Qt::Key_Return);
		QTRY_VERIFY(s.IsFolder("Bonn"));
		QVERIFY(access(path.c_str(), F_OK) != 0);
#endif
	}

	void keysInPackageList()
	{
		Start s(mStart);
		const string a = NewPackage();
		s.list->setCurrentIndex(s.list->model()->index(s.Row(a), 1));		// as after a click on Contents
		s.StartEdit(a);
		QVERIFY(s.Editor());
		QCOMPARE(s.Editor()->text().toStdString(), a);
		QTest::keyClick(s.Editor(), Qt::Key_Escape);
		QTRY_VERIFY(!s.Editor());
#if !APL														// Return renames there
		s.list->clearSelection();								// Qt also gives the list a current row when it gets the focus, without selecting it
		QVERIFY(!s.open_package->isEnabled());
		QTest::keyClick(s.list, Qt::Key_Return);
		QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(a), QString("Open"));
#endif
	}

	void listStaysWhereItIs()									// it is filled again when a document opens or closes
	{
		Start s(mStart);
		vector<string> names;
		for (int n = 0; n < 40; ++n) names.push_back(NewPackage());
		gPackageMgr->Rescan(true);								// sorts them
		s.Pick(names[2]);
		QTest::keyClick(s.list, Qt::Key_End);
		QTest::keyClick(s.list, Qt::Key_Home);
		QTest::keyClick(s.list, Qt::Key_Down);					// arrow keys select
		QCOMPARE(s.Selected(), s.Names()[1].toStdString());
		s.list->verticalScrollBar()->setValue(10);
		const int before = s.list->verticalScrollBar()->value();
		QVERIFY(before > 0);
		QVERIFY(QDir().mkdir(s.Path("ZZZ")));
		gPackageMgr->Rescan();
		QCOMPARE(s.list->verticalScrollBar()->value(), before);
		QCOMPARE(s.Selected(), s.Names()[1].toStdString());
		for (const string& name : names) QVERIFY(QDir().rmdir(s.Path(name)));
		gPackageMgr->Rescan();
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
			QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_Enum && c.can_edit; });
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
			QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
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

	void downloadStates()
	{
#if HAS_GATEWAY
		WED_Download box;
		box.show();
		QLabel * text = box.findChild<QLabel *>("text");
		QProgressBar * bar = box.findChild<QProgressBar *>("bar");
		QVERIFY(text && bar);
		int done = 0, failed = 0;
		box.failed = [&] { ++failed; };
		auto start = [&](const string& path) { box.Start(TestRequest(path), "test", [&](const string&) { ++done; }); };
		start("file");										// through the real cache and server
		QCOMPARE(done, 0);									// not from inside Start
		QTRY_COMPARE(done, 1);
		start("status/500");
		QTRY_COMPARE(failed, 1);
		QTRY_VERIFY(text->text().contains("500") && text->text().contains("wait"));		// the reason stays, with the countdown

		vector<WED_file_cache_response> script;				// the cache's answers, the last one again and again
		size_t asked = 0;
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return script[std::min(asked++, script.size() - 1)]; };
		auto play = [&](vector<WED_file_cache_response> s) { script = s; asked = 0; done = failed = 0; start("x"); };
		const WED_file_cache_response loading = Loading(40), ok(-1, "", cache_error_type_none, "/x", cache_status_available),
			error(0, "broken", cache_error_type_server_side, "", cache_status_error), cooling(-1, "please wait: 5", cache_error_type_none, "", cache_status_cooling),
			unsaved(100, "could not be saved", cache_error_type_disk_write, "/x", cache_status_available);
		play({ loading, error, cooling, cooling, loading, ok });			// the next try by itself
		QTRY_COMPARE(done, 1);
		QCOMPARE(failed, 1);
		play({ unsaved });									// "available", but there is no whole file
		QTRY_COMPARE(failed, 1);
		QTest::qWait(300);
		QVERIFY(done == 0 && asked == 1);					// this one doesn't try again
		QVERIFY(text->text().contains("could not be saved"));
		play({ WED_file_cache_response(100, string(300, 'x') + " could not be saved, check it", cache_error_type_disk_write, "/x", cache_status_available) });
		QTRY_COMPARE(failed, 1);
		QVERIFY(text->text().endsWith("check it"));			// only a server's text is cut
		play({ WED_file_cache_response(0, string(300, 'x') + " end", cache_error_type_server_side, "", cache_status_error) });
		QTRY_COMPARE(failed, 1);
		QVERIFY(!text->text().contains("end"));

		QTemporaryFile log;									// what is wrong is in the log, without a password that is in the address
		QVERIFY(log.open());
		FILE * wed_log = std::exchange(gLogFile, fopen(log.fileName().toUtf8().constData(), "w"));
		script = { error, cooling };
		asked = done = failed = 0;
		box.Start(WED_file_cache_request(cache_domain_airports_json, "test", "http://tester:not-a-password@127.0.0.1/list?key=1"), "test", [](const string&) { });
		const bool twice = QTest::qWaitFor([&] { return asked > 2; });
		fclose(std::exchange(gLogFile, wed_log));
		QVERIFY(twice);
		QCOMPARE(log.readAll().replace("\r\n", "\n"), QByteArray("E/DL http://127.0.0.1/list: broken\n"));

		play({ loading });
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 100 && bar->value() == 40);
		play({ Loading(-1234) });							// the size isn't known
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 0 && text->text().contains("1234 kB"));
		play({ Loading(-1) });								// nothing has arrived yet
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 0);
		QCOMPARE(text->text(), QString("Downloading test..."));
		box.ShowText("<b>that's all</b>");
		const size_t before = asked;
		QTest::qWait(300);
		QCOMPARE(asked, before);
		QVERIFY(!bar->isVisible() && text->text() == "<b>that's all</b>" && text->textFormat() == Qt::PlainText);

		play({ loading });
		QTest::qWait(150);
		box.hide();
		script = { ok };
		QTest::qWait(300);
		QCOMPARE(done, 0);
#endif
	}

	// They may do what they like with the widget, and what was started before must be forgotten then
	void downloadCallbacks()
	{
#if HAS_GATEWAY
		const WED_file_cache_response ok(-1, "", cache_error_type_none, "/x", cache_status_available),
			error(0, "broken", cache_error_type_server_side, "", cache_status_error);
		QStringList log;
		string asked;
		bool fails = false;
		WED_Download::sAsk = [&](const WED_file_cache_request& r) { asked = r.in_url; return fails ? error : ok; };
		auto note = [&](const char * what) { return [&log, what](const string&) { log << what; }; };
		QPointer<WED_Download> box = new WED_Download;
		box->show();

		box->Start(TestRequest("one"), "one", [&](const string&) { log << "one"; box->Start(TestRequest("two"), "two", note("two")); });
		QTRY_COMPARE(log, (QStringList { "one", "two" }));
		QCOMPARE(asked, sGateway->Url() + "two");

		log.clear();
		box->Start(TestRequest("old"), "old", note("old"));		// a second one before the first question
		box->Start(TestRequest("new"), "new", note("new"));
		QTest::qWait(300);
		QCOMPARE(log, QStringList("new"));

		log.clear();
		asked.clear();
		box->Start(TestRequest("one"), "one", note("one"));
		box->Stop();
		QTest::qWait(300);
		QVERIFY(log.isEmpty() && asked.empty());

		fails = true;
		box->failed = [&] { log << "failed"; fails = false; box->Start(TestRequest("next"), "next", note("next")); };
		box->Start(TestRequest("one"), "one", note("one"));
		QTRY_COMPARE(log, (QStringList { "failed", "next" }));

		log.clear();
		fails = true;
		box->failed = [&, why = QString("deleted")] { delete box; log << why; };		// why is gone if the function went with the widget
		box->Start(TestRequest("one"), "one", note("one"));
		QTRY_COMPARE(log, QStringList("deleted"));
		QVERIFY(!box);

		log.clear();
		fails = false;
		box = new WED_Download;
		box->show();
		box->Start(TestRequest("one"), "one", [&, why = QString("deleted")](const string&) { delete box; log << why; });
		QTRY_COMPARE(log, QStringList("deleted"));
		QTest::qWait(300);
		QVERIFY(!box && log.size() == 1);
#endif
	}

	void updateMetadata()
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		auto apt = [&] { return WED_GetCurrentAirport(doc.d); };	// not kept across the undo
		const int undos = CountUndos(doc);
		WED_DoUpdateMetadata(doc.d);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && dialog->isModal());
		QTRY_VERIFY(dialog->findChild<QLabel *>("text")->text().contains("updated"));
		QCOMPARE(apt()->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
		QCOMPARE(CountUndos(doc), undos + 1);
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataCity));
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));

		SELECT_AIRPORT(doc, "XNONE");						// not in the CSV
		const int before = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		WED_DoUpdateMetadata(doc.d);
		dialog = ShownDialog();
		QVERIFY(dialog);
		QTRY_COMPARE(dialog->findChild<QLabel *>("text")->text(), QString("There is no metadata for XNONE. Check the Airport ID and the ICAO and FAA codes."));
		QCOMPARE(CountUndos(doc), before);
		QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));
		QTest::keyClick(dialog, Qt::Key_Return);			// the one button
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void updateMetadataTwice()										// the second time nothing is missing, so nothing changes and Redo stays
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		auto update = [&](const QString& says)
		{
			WED_DoUpdateMetadata(doc.d);
			QPointer<QDialog> dialog = ShownDialog();
			QVERIFY(dialog);
			QLabel * text = dialog->findChild<QLabel *>("text");
			QTRY_VERIFY2(text->text().contains(says), qPrintable(text->text()));
			delete dialog;
		};
		update("was updated");
		if (QTest::currentTestFailed()) return;
		doc.Select("Tower");
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.d->GetUndoMgr()->HasRedo());
		const string before = doc.Content();
		const int undos = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		update("Nothing was missing");
		QVERIFY(doc.Content() == before && CountUndos(doc) == undos && doc.d->GetArchive()->IsDirty() == dirty);
		QVERIFY(doc.d->GetUndoMgr()->HasRedo());
#endif
	}

	void updateMetadataFails_data()
	{
		QTest::addColumn<QString>("what");
		QTest::addColumn<QString>("says");
		QTest::newRow("no network") << "network" << "broken";
		QTest::newRow("long answer") << "long" << "Error Code 500: xxx";
		QTest::newRow("not a CSV") << "html" << "can't be read";
		QTest::newRow("not a CSV, one line each") << "html lines" << "can't be read";
		QTest::newRow("no Airport ID") << "no ID" << "no metadata for this airport.";
		QTest::newRow("empty") << "empty" << "can't be read";
		QTest::newRow("no file") << "none" << "can't be read";
		QTest::newRow("airport deleted") << "deleted" << "The airport is gone.";
	}
	void updateMetadataFails()										// the document stays as it is
	{
#if HAS_GATEWAY
		QFETCH(QString, what);
		QFETCH(QString, says);
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, what == "no ID" ? "" : "XTST");
		QTemporaryDir dir;
		const string path = dir.filePath("answer.csv").toStdString();
		QFile file(QString::fromStdString(path));
		if (what != "none")
		{
			QVERIFY(file.open(QIODevice::WriteOnly));
			if (what == "html") file.write("<html>\r\n<body>Log in to this network</body>\r\n</html>\r\n");
			if (what == "html lines") file.write("<html>\n<body>XTST</body>\n</html>\n");
			if (what == "deleted" || what == "no ID") file.write("airport_id,city\nXTST,Testville\n");
			file.close();
		}
		bool wait = true;
		WED_Download::sAsk = [&](const WED_file_cache_request&)
		{
			if (wait) return Loading(10);
			if (what == "long") return WED_file_cache_response(0, "Error Code 500: " + string(5000, 'x'), cache_error_type_server_side, "", cache_status_error);
			if (what == "network") return WED_file_cache_response(0, "broken", cache_error_type_client_side, "", cache_status_error);
			return WED_file_cache_response(-1, "", cache_error_type_none, path, cache_status_available);
		};
		WED_DoUpdateMetadata(doc.d);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		if (what == "deleted")
		{
			WED_DoClear(doc.d);
			QVERIFY(!doc.Find("Tower"));
		}
		const string before = doc.Content();
		const int undos = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		wait = false;
		QTRY_VERIFY2(dialog->findChild<QLabel *>("text")->text().contains(says), qPrintable(dialog->findChild<QLabel *>("text")->text()));
		QVERIFY(doc.Content() == before && CountUndos(doc) == undos && doc.d->GetArchive()->IsDirty() == dirty);
		QTest::qWait(300);											// on Wayland the system can still take a new size back
		QLabel * text = dialog->findChild<QLabel *>("text");
		QCOMPARE(dialog->findChild<QPushButton *>()->text(), QString("Close"));
		QVERIFY(text->height() >= text->heightForWidth(text->width()));		// nothing is cut
		QVERIFY(text->width() >= text->minimumSizeHint().width());			// not the longest word either
		if (says == "can't be read") QVERIFY(!file.exists());				// so the next try gets a new one
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void updateMetadataKeepsTypedText()								// the new rows of the table would throw it away
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		string name;
		WED_GetCurrentAirport(doc.d)->GetName(name);
		EditName(doc, name.c_str());
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		gApplication->MenuPicked(doc.w, wed_UpdateMetadata);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		QTRY_VERIFY(dialog->findChild<QLabel *>("text")->text().contains("updated"));
		WED_GetCurrentAirport(doc.d)->GetName(name);
		QCOMPARE(name, string("Typed"));
#endif
	}

	void updateMetadataOfAnotherAirport()							// only MCP can do this while the dialog is open
	{
#if HAS_GATEWAY
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		SELECT_AIRPORT(docs[0], "XTST");
		SELECT_AIRPORT(docs[1], "XGWA");
		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		WED_DoUpdateMetadata(docs[0].d);
		QPointer<QDialog> first = ShownDialog();
		QVERIFY(first);
		WED_Download::sAsk = nullptr;
		WED_DoUpdateMetadata(docs[1].d);
		QVERIFY(!first && ShownDialog());
		QTRY_VERIFY(ShownDialog()->findChild<QLabel *>("text")->text().contains("XGWA was updated"));
		QCOMPARE(WED_GetCurrentAirport(docs[1].d)->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(!WED_GetCurrentAirport(docs[0].d)->ContainsMetaDataKey(wed_AddMetaDataCity));
#endif
	}

	// Zulu, Mike and Alpha, so sorted by ID, by name and as in the file are three orders
	QString	AptFile(const QTemporaryDir& dir)
	{
		QByteArray text = "I\n1100 Version\n\n";
		int n = 0;
		for (const char * apt : { "XCCC Zulu", "XAAA Mike", "XBBB Alpha" })
			text += QByteArray("1 100 0 0 ") + apt + "\n100 45.00 1 0 0.25 0 2 0 09 4" + QByteArray::number(++n) + ".00000000 -071.00000000 0 0 1 0 0 0 27 4" +
				QByteArray::number(n) + ".00000000 -070.98000000 0 0 1 0 0 0\n\n";
		QFile file(dir.filePath("apt.dat"));
		if (file.open(QIODevice::WriteOnly)) file.write(text + "99\n");
		return file.fileName();
	}
	static QStringList	Airports(const Doc& doc, bool only_selected = false)		// their IDs, as in the document
	{
		QStringList ids;
		WED_Thing * world = WED_GetWorld(doc.d);
		for (int n = 0; n < world->CountChildren(); ++n)
			if (WED_Airport * apt = dynamic_cast<WED_Airport *>(world->GetNthChild(n)); apt && (!only_selected || WED_GetSelect(doc.d)->IsSelected(apt)))
			{
				string id;
				apt->GetICAO(id);
				ids << QString::fromStdString(id);
			}
		return ids;
	}
	QDialog *	ImportApt(const Doc& doc)
	{
		gApplication->MenuPicked(doc.w, wed_ImportApt);
		QDialog * dialog = ShownDialog();
		if (dialog)
		{
			dialog->findChild<QTreeView *>("list")->setStyleSheet("activate-on-singleclick: 1");		// as KDE can be set. A click only selects all the same.
			if (!QTest::qWaitForWindowFocused(dialog)) return nullptr;
		}
		return dialog;
	}
	void aptImport()
	{
		QTemporaryDir dir;
		sFilesAnswer << AptFile(dir);
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportApt(doc);
		QVERIFY(dialog && dialog->isModal());
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		QPushButton * import = Button(dialog, "Import");
		QVERIFY(import && !import->isEnabled() && import->isDefault());
		QTRY_COMPARE(QApplication::focusWidget(), dialog->findChild<QLineEdit *>("search"));
		QCOMPARE(list->model()->index(0, 1).data().toString(), QString("Alpha"));		// by name

		list->sortByColumn(0, Qt::DescendingOrder);
		ClickRow(dialog, "XAAA");
		ClickRow(dialog, "XCCC", Qt::ControlModifier);
		QVERIFY(dialog && import->isEnabled());
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC", "XAAA" }));		// as in the file, whatever the order in the list
		QCOMPARE(Airports(doc, true), Airports(doc));
		const Bbox2 seen = doc.w->GetMapPane()->GetMapVisibleBounds();
		doc.w->GetMapPane()->ZoomShowSel();
		QVERIFY(doc.w->GetMapPane()->GetMapVisibleBounds() == seen);
		QCOMPARE(CountUndos(doc), 1);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(Airports(doc).isEmpty());

		const string before = doc.Content();
		dialog = ImportApt(doc);
		QVERIFY(dialog);
		ClickRow(dialog, "XBBB");
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Content() == before && CountUndos(doc) == 0);

		dialog = ImportApt(doc);										// sorted by name, so not as in the file
		QVERIFY(dialog);
		ClickRow(dialog, "XCCC");
		list = dialog->findChild<QTreeView *>("list");
		QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualRect(Row(dialog, "XCCC")).center());
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC" }));
		QCOMPARE(CountUndos(doc), 1);

		dialog = ImportApt(doc);										// these double-clicks mean something else
		QVERIFY(dialog);
		ClickRow(dialog, "XAAA");
		ClickRow(dialog, "XBBB", Qt::ControlModifier);
		DoubleClickRow(dialog, "XBBB", Qt::LeftButton, Qt::ControlModifier);
		DoubleClickRow(dialog, "XBBB", Qt::RightButton);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible() && CountUndos(doc) == 1);
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		dialog = ImportApt(doc);										// Return in the list
		QVERIFY(dialog);
		Search(dialog, "mike");
		list = dialog->findChild<QTreeView *>("list");
		list->setFocus();
		QTest::keyClick(list, Qt::Key_Return);							// nothing is selected
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible() && CountUndos(doc) == 1);
		QTest::keyClick(list, Qt::Key_Space);
		QTest::keyClick(list, Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC", "XAAA" }));
		QCOMPARE(CountUndos(doc), 2);									// not twice, though Qt has two ways for the key
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty());
	}

	void aptImportKeepsTypedText()										// the new selection makes new rows in the table of properties
	{
		QTemporaryDir dir;
		sFilesAnswer << AptFile(dir);
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		QTest::qWait(50);
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.Type("Typed");
		QPointer<QDialog> dialog = ImportApt(doc);
		QVERIFY(dialog);
		ClickRow(dialog, "XBBB");
		QTest::mouseClick(Button(dialog, "Import"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
	}

	void gatewayAnswers()
	{
#if HAS_GATEWAY
		auto get = [](const string& path, string& answer)
		{
			vector<char> data;
			curl_http_get_file get(sGateway->Url() + path, &data);
			QTRY_VERIFY_WITH_TIMEOUT(get.is_done(), 20000);
			answer.assign(data.begin(), data.end());
		};
		string answer, error;
		vector<GatewayAirport> airports;
		get("airports", answer);
		QVERIFY2(WED_ReadGatewayAirports(answer, airports, error), error.c_str());
		QCOMPARE(airports.size(), size_t(41016));
		auto airport = [&](const char * id)
		{
			for (const GatewayAirport& a : airports) if (a.icao == id) return a;
			return GatewayAirport();
		};
		QCOMPARE(airports[7].icao, string("X00007"));
		QCOMPARE(airports[7].name, string("Test Field 7"));
		QCOMPARE(airports[7].scenery_id, 100007);
		QVERIFY(airports[7].codes.empty() && airports[7].date.empty() && airports[7].artist.empty() && !airports[7].has_accepted);
		QCOMPARE(airport("XGWA").codes, string("XGWA,GWA"));
		QCOMPARE(airport("XGWA").date, string("2030-01-01"));
		QCOMPARE(airport("XGWA").artist, string("Tester 7"));
		QCOMPARE(airport("XGWN").icao, string("XGWN"));
		QCOMPARE(airport("XGWN").scenery_id, 0);				// null
		QCOMPARE(airport("XGWD").icao, string("XGWD"));
		QCOMPARE(airport("XGWD").scenery_id, 0);				// deprecated
		QCOMPARE(airport("XGWD").date, string("Indefinitely"));
		QCOMPARE(airport("XGWC").scenery_id, 95100);
		QVERIFY(airport("XGWC").has_accepted && !airport("XGWB").has_accepted);
		{
			gModeratorMode = 1;
			auto back = qScopeGuard([] { gModeratorMode = 0; });
			QVERIFY(WED_ReadGatewayAirports(answer, airports, error));
		}
		QVERIFY(airport("XGWA").date.empty() && airport("XGWA").artist.empty());
		QCOMPARE(airport("XGWD").scenery_id, 95200);
		QCOMPARE(airport("XGWC").scenery_id, 0);				// the dialog looks for the accepted one

		vector<GatewayVersion> versions;
		get("airport/XGWA", answer);
		QVERIFY2(WED_ReadGatewayVersions(answer, versions, error), error.c_str());
		QCOMPARE(versions.size(), size_t(2));					// 94999 was only uploaded
		QCOMPARE(versions[0].scenery_id, 95000);
		QCOMPARE(versions[0].parent_id, 0);
		QCOMPARE(versions[0].status, string("Declined"));
		QCOMPARE(versions[0].accepted, string("2019-05-07"));
		QVERIFY(versions[0].artist_comments.empty() && versions[0].moderator_comments == "Runway is missing");
		QCOMPARE(versions[1].scenery_id, 95001);
		QCOMPARE(versions[1].parent_id, 95000);
		QCOMPARE(versions[1].user, string("Tester 1"));
		QCOMPARE(versions[1].status, string("Recommended"));
		QCOMPARE(versions[1].uploaded, string("2021-11-25 05:19"));
		QCOMPARE(versions[1].artist_comments, string("First line\nsecond <b>line</b>"));

		get("airport/XGWF", answer);
		QVERIFY2(WED_ReadGatewayVersions(answer, versions, error), error.c_str());
		QCOMPARE(versions.size(), size_t(2));
		QCOMPARE(versions[0].scenery_id, 95301);				// accepted, but without a date
		QCOMPARE(versions[0].status, string("Accepted"));
		QVERIFY(versions[0].accepted.empty());

		GatewayPack pack;
		get("scenery/95001", answer);
		QVERIFY2(WED_ReadGatewayPack(answer, pack, error), error.c_str());
		QCOMPARE(pack.icao, string("XGWA"));
		QCOMPARE(pack.scenery_id, 95001);
		QCOMPARE(string(pack.zip.data(), 2), string("PK"));
		QVERIFY(QByteArray(pack.zip.data(), pack.zip.size()).toBase64().toStdString() == answer.substr(answer.find("UEsD"), answer.rfind("\"}}") - answer.find("UEsD")));

		QVERIFY(WED_ReadGatewayVersions("{\"airport\": {\"scenery\": [{\"sceneryId\": 5, \"dateAccepted\": \"soon\", \"dateUploaded\": \"2021\"}]}}", versions, error));	// short dates
		QCOMPARE(versions[0].uploaded, string("2021"));
		QVERIFY(WED_ReadGatewayAirports("{\"airports\": []}", airports, error) && airports.empty());
		QVERIFY(WED_ReadGatewayVersions("{\"airport\": {\"scenery\": []}}", versions, error) && versions.empty());

		QVERIFY(WED_ReadGatewayAirports("{\"airports\": [{\"AirportCode\": \"A-1\"}, {\"AirportCode\": \"../../X\"}, {\"AirportCode\": \"..\"}, {\"AirportCode\": \".\"}, {\"AirportCode\": \"a\\\\b\"}, "
			"{\"AirportCode\": \"C:\"}, {\"AirportCode\": \"\"}, {\"AirportCode\": null}, {\"AirportCode\": \"X\\nY\"}, {\"AirportCode\": \"B2\"}]}", airports, error));
		QCOMPARE(airports.size(), size_t(2));					// the others would become a bad name of a folder or a file
		QVERIFY(airports[0].icao == "A-1" && airports[1].icao == "B2");

		const string deep(100000, '[');
		QStringList bad { "", " ", "[]", "{}", "null", "5", "\"text\"", "No scenery found", "<html>", QString::fromStdString(deep), QString::fromStdString(answer.substr(0, 200)) };
		const QStringList airports_bad { "{\"airports\": null}", "{\"airports\": {}}", "{\"airports\": [5]}", "{\"airports\": [null]}", "{\"airports\": [[]]}",
			"{\"airports\": [{\"AcceptedSceneryCount\": \"many\"}]}", "{\"airports\": [{\"AirportCode\": {}}]}", "{\"airports\": [{\"RecommendedSceneryId\": []}]}",
			"{\"airports\": [{\"RecommendedSceneryId\": 1e30}]}", "{\"airports\": [{\"metadata\": 5}]}", "{\"airports\": [{\"metadata\": {\"icao_code\": []}}]}" };
		const QStringList versions_bad { "{\"airport\": null}", "{\"airport\": []}", "{\"airport\": {}}", "{\"airport\": {\"scenery\": null}}", "{\"airport\": {\"scenery\": 5}}",
			"{\"airport\": {\"scenery\": [5]}}", "{\"airport\": {\"scenery\": [{\"sceneryId\": \"x\", \"dateAccepted\": \"2020\"}]}}",
			"{\"airport\": {\"scenery\": [{\"dateAccepted\": {}}]}}" };
		const QStringList pack_bad { "{\"scenery\": null}", "{\"scenery\": []}", "{\"scenery\": {}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": null}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": \"\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": \"...\"}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": []}}",
			"{\"scenery\": {\"sceneryId\": {}, \"icao\": \"X\", \"masterZipBlob\": \"UEsD\"}}", "{\"scenery\": {\"sceneryId\": null, \"icao\": \"X\", \"masterZipBlob\": \"UEsD\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": [], \"masterZipBlob\": \"UEsD\"}}" };
		auto refused = [&](const QStringList& texts, std::function<bool(const string&)> read)
		{
			for (const QString& text : texts)
			{
				error.clear();
				QVERIFY2(!read(text.toStdString()) && !error.empty(), qPrintable(text.left(100)));
			}
		};
		refused(bad + airports_bad, [&](const string& text) { return WED_ReadGatewayAirports(text, airports, error); });
		refused(bad + versions_bad, [&](const string& text) { return WED_ReadGatewayVersions(text, versions, error); });
		refused(bad + pack_bad,		[&](const string& text) { return WED_ReadGatewayPack(text, pack, error); });
#endif
	}

#if HAS_GATEWAY
	static GatewayPack	MakePack(const string& icao, int id, const QByteArray& zip)
	{
		return { icao, id, vector<char>(zip.begin(), zip.end()) };
	}
	static CSVParser::CSVTable	Metadata(void)						// that of the fake Gateway
	{
		CSVParser::CSVTable table({ }, { });
		if (!WED_ReadMetadataCSV(gFileCache.url_to_cache_path(WED_MetadataCSVRequest()), table)) qFatal("no metadata");
		return table;
	}
	static QStringList	Files(const Doc& doc)						// in its package
	{
		return QDir(QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""))).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
	}
	static map<QString, QByteArray>	Contents(const Doc& doc)		// of the files in its package; folders have none
	{
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		map<QString, QByteArray> all;
		for (const QString& name : Files(doc))
		{
			QFile file(package.filePath(name));
			if (file.open(QIODevice::ReadOnly)) all[name] = file.readAll();
			else								all[name];
		}
		return all;
	}
	struct TempFolder {												// WED's temporary files go here while this lives
		QTemporaryDir	dir;
		const QByteArray name = IBM ? "TMP" : "TMPDIR", before = qgetenv(name);
		const bool		was_set = qEnvironmentVariableIsSet(name);
		TempFolder(const QString& in = ".")		{ qputenv(name, QDir::toNativeSeparators(QDir::cleanPath(dir.filePath(in))).toLocal8Bit()); }
		~TempFolder()							{ if (was_set) qputenv(name, before); else qunsetenv(name); }
		QStringList	Left(void) const			// also files that are deleted but still open: Windows doesn't delete those
		{
			QStringList left = QDir(dir.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
			for (const QFileInfo& open : QDir("/proc/self/fd").entryInfoList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot))		// Linux only
				if (open.symLinkTarget().startsWith(dir.path() + "/")) left << "open: " + open.symLinkTarget();
			return left;
		}
	};
	static bool	ImportPacks(const Doc& doc, const vector<GatewayPack>& packs, bool drop, string& error, int * bad_pack = nullptr)
	{
		set<int> groups;
		return WED_ImportGatewayPacks(doc.d, packs, drop, Metadata(), groups, error, bad_pack);
	}
	template<class T> static T *	FindKind(WED_Thing * in)			// the first one
	{
		if (T * t = dynamic_cast<T *>(in)) return t;
		for (int n = 0; n < in->CountChildren(); ++n)
			if (T * t = FindKind<T>(in->GetNthChild(n))) return t;
		return nullptr;
	}

	// An airport that the Gateway would take: warnings, no errors. It needs an ExtraLibrary with the object, as only X-Plane's own are allowed.
	#define X_PLANES_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/test/shed.obj shed.obj\nEXPORT lib/test/hangar.fac hangar.fac\nEXPORT lib/test/trees.for trees.for\n" }, \
								  { "shed.obj", "A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n" }, { "hangar.fac", "A\n800\nFACADE\n\nRING 1\n" }, \
								  { "trees.for", "A\n800\nFOREST\n\nTEXTURE trees.png\nSCALE_X 100\nSCALE_Y 100\nSPACING 10 10\nRANDOM 1 1\nTREE 0 0 50 50 25 100 5 10 0\n" } }, "Resources/default scenery/TestDefault"
	void	GatewayReady(const Doc& doc)
	{
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		SELECT_AIRPORT(doc, "XTST");
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		Json::Value all;
		QVERIFY(Json::Reader().parse(R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -70.99}}]},
			{"class": "WED_AirportBoundary", "props": {"hierarchy.name": "Boundary"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 41.998, "point.longitude": -71.0125}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 41.998, "point.longitude": -70.9875}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.002, "point.longitude": -70.9875}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.002, "point.longitude": -71.0125}}]}]},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj",
				"point.latitude": 42.001, "point.longitude": -71.0}}])", all));
		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		apt->StartCommand("Fill");
		const bool ok = WED_MCP_InjectObjects(apt, 0, all, refs, ids, err);
		if (ok)
		{
			apt->SetName("Test Airport");							// the word "Airport" is a warning
			apt->SetSceneryID(7);
			apt->CommitCommand();
		}
		else apt->AbortCommand();
		QVERIFY2(ok, (err.code + ": " + err.message).c_str());

		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		gExportTarget = wet_gateway;
		validation_error_vector problems;
		const validation_result_t result = WED_ValidateApt(doc.d, nullptr, apt, true, validate_only, &problems);
		for (auto& p : problems) QVERIFY2(p.err_code > warnings_start_here, p.msg.c_str());
		QCOMPARE(int(result), int(validation_warnings_only));
	}
#define GATEWAY_READY(doc)	do { GatewayReady(doc); if (QTest::currentTestFailed()) return; } while (0)

	// Empty, or what is wrong
	static string	AddTo(WED_Thing * in, const char * json, int at = 0)
	{
		Json::Value all;
		if (!Json::Reader().parse(json, all)) return "no JSON";
		map<string, int> refs;
		vector<int> ids;
		WED_MCPError err;
		in->StartCommand("Add");
		if (WED_MCP_InjectObjects(in, at, all, refs, ids, err))
		{
			in->CommitCommand();
			return string();
		}
		in->AbortCommand();
		return err.code + ": " + err.message;
	}
	// A facade that is in tile +42-072, while the handle of its curve is 0.261 degrees outside. The curve itself isn't, so the Gateway's validation finds no fault:
	// the airport isn't too large, and its boundary goes round the curve.
	static constexpr const char * kFacadeOutOfTile = R"([{"class": "WED_FacadePlacement", "props": {"hierarchy.name": "Long wall", "facade_placement.resource": "lib/test/hangar.fac"}, "children": [
		{"class": "WED_FacadeRing", "children": [
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.003, "point.longitude": -71.001, "point.split": true, "point.ctrl_longitude_hi": 0.262, "point.ctrl_latitude_hi": 0.0005}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.004, "point.longitude": -71.001, "point.split": true, "point.ctrl_longitude_lo": -0.262, "point.ctrl_latitude_lo": -0.0005}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.004, "point.longitude": -71.0775}},
			{"class": "WED_FacadeNode", "props": {"point.latitude": 42.003, "point.longitude": -71.0775}}]}]},
		{"class": "WED_AirportBoundary", "props": {"hierarchy.name": "More boundary"}, "children": [
			{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0025, "point.longitude": -71.0775}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0025, "point.longitude": -70.925}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0045, "point.longitude": -70.925}},
				{"class": "WED_AirportNode", "props": {"point.latitude": 42.0045, "point.longitude": -71.0775}}]}]}])";
	static constexpr const char * kPhoto = R"([{"class": "WED_DrapedOrthophoto", "props": {"hierarchy.name": "photo", "draped_orthophoto.resource": "photo.png"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02, "texture_node.s": 0, "texture_node.t": 0}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01, "texture_node.s": 1, "texture_node.t": 0}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01, "texture_node.s": 1, "texture_node.t": 1}},
					{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.02, "texture_node.s": 0, "texture_node.t": 1}}]}]}])";
	static constexpr const char * SIGNS = R"([
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@Y}C", "point.latitude": 42.011, "point.longitude": -71.001}},
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R,no-entry}ILS", "point.latitude": 42.012, "point.longitude": -71.001}},
		{"class": "WED_AirportSign", "props": {"hierarchy.name": "not a sign", "point.latitude": 42.013, "point.longitude": -71.001}}])";
	static constexpr const char * kTerrain = R"([{"class": "WED_TerPlacement", "props": {"hierarchy.name": "Hill", "ter_placement.Resource": "hill.tif"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.02, "point.longitude": -71.02}}]}]}])";

	// What an upload leaves alone
	struct State {
		string						content;
		vector<string>				undos;
		vector<ISelectable *>		selection;
		map<QString, QByteArray>	files;							// of the package, without the report of the validation
		int							target = gExportTarget;
		bool						changed;						// since it was saved

		explicit State(const Doc& doc) : content(doc.Content()), changed(doc.d->IsDirty())
		{
			doc.d->GetUndoMgr()->GetUndoNames(undos);
			WED_GetSelect(doc.d)->GetSelectionVector(selection);
			const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
			QDirIterator all(package.path(), QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
			while (all.hasNext())
			{
				const QString path = all.next();
				files[package.relativeFilePath(path)] = ReadAll(path.toStdString());
			}
			files.erase("validation_report.txt");
		}
	};
	static map<string, QByteArray>	Unzip(const QByteArray& zip)
	{
		map<string, QByteArray> all;
		QTemporaryDir dir;
		QFile file(dir.filePath("pack.zip"));
		if (!file.open(QIODevice::WriteOnly) || file.write(zip) != zip.size()) qFatal("no zip");
		file.close();
		unzFile z = unzOpen(file.fileName().toUtf8().constData());
		for (int r = z ? unzGoToFirstFile(z) : UNZ_ERRNO; r == UNZ_OK; r = unzGoToNextFile(z))
		{
			char name[1000];
			unz_file_info info;
			unzGetCurrentFileInfo(z, &info, name, sizeof(name), nullptr, 0, nullptr, 0);
			QByteArray data(info.uncompressed_size, 0);
			if (unzOpenCurrentFile(z) != UNZ_OK || unzReadCurrentFile(z, data.data(), data.size()) != data.size() || unzCloseCurrentFile(z) != UNZ_OK) data = "damaged";
			all[name] = data;
		}
		if (z) unzClose(z);
		return all;
	}
	static QStringList	Names(const map<string, QByteArray>& files)
	{
		QStringList names;
		for (auto& f : files) names << QString::fromStdString(f.first);
		return names;
	}
#endif

	void gatewayUploadRequest()
	{
#if HAS_GATEWAY
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1100;							// after it, as opening a document sets it from the prefs
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		const QString other = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")) + "Earth nav data/+50+000/";
		QVERIFY(QDir().mkpath(other));
		QFile dsf(other + "+51+000.dsf");							// from an export of the whole package
		QVERIFY(dsf.open(QIODevice::WriteOnly) && dsf.write("exported before") > 0);
		dsf.close();
		doc.d->WriteStringPref("export/last", "+50+000/+51+000.dsf", IDocPrefs::pref_type_doc);
		doc.d->Save();
		const State before(doc);
		QVERIFY(!before.changed);

		FILE * log = std::exchange(gLogFile, tmpfile());			// WED's log from here on
		auto log_back = qScopeGuard([&] { fclose(gLogFile); gLogFile = log; });
		GatewayUpload upload = { "tester", "not-a-password", "First line\nZ\303\274rich, caf\303\251" };
		string error;
		sConfirmAnswer = 1;
		QVERIFY2(WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error) == upload_ready, error.c_str());
		QVERIFY(error.empty() && sAlerts.isEmpty() && upload.problem_ids.empty());
		QCOMPARE(sConfirms.size(), 1);
		QVERIFY(!sConfirmInCommand[0]);

		const State after(doc);
		QCOMPARE(after.target, before.target);
		QVERIFY(after.selection == before.selection);
		QVERIFY(after.files == before.files);						// so no temporary folder, no zip, and the DSF is still there
		QCOMPARE(after.undos.size(), before.undos.size() + 1);
		QVERIFY(after.changed);
		QCOMPARE(apt->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));

		Json::Value root;
		QVERIFY(Json::Reader().parse(upload.request, root));
		const Json::Value& scenery = root["scenery"];
		QCOMPARE(scenery["icao"].asString(), string("XTST"));
		QCOMPARE(scenery["aptName"].asString(), string("Test Airport"));
		QCOMPARE(scenery["parentId"].asString(), string("7"));
		QCOMPARE(scenery["userId"].asString(), string("tester"));
		QCOMPARE(scenery["password"].asString(), string("not-a-password"));
		QCOMPARE(scenery["artistComments"].asString(), upload.comment);
		QCOMPARE(scenery["type"].asString(), string("3D"));
		QCOMPARE(scenery["features"].asString(), string());
		QCOMPARE(scenery["clientVersion"].asInt(), WED_VERSION_NUMERIC);
		QCOMPARE(scenery["additionalMetadata"]["city"].asString(), string("Testville"));
		QVERIFY(fabs(scenery["latitude"].asDouble() - 42.0) < 0.001 && fabs(scenery["longitude"].asDouble() + 71.0) < 0.001);

		const map<string, QByteArray> files = Unzip(QByteArray::fromBase64(QByteArray::fromStdString(scenery["masterZipBlob"].asString())));
		QCOMPARE(Names(files), QStringList({ "XTST.dat", "XTST.txt", "XTST_Scenery_Pack.zip" }));
		QVERIFY(files.at("XTST.dat").contains("1302 city Testville"));
		QVERIFY(files.at("XTST.txt").contains("OBJECT_DEF lib/test/shed.obj"));
		const map<string, QByteArray> pack = Unzip(files.at("XTST_Scenery_Pack.zip"));
		QCOMPARE(Names(pack), QStringList({ "XTST_Scenery_Pack/COPYING", "XTST_Scenery_Pack/Earth nav data/+40-080/+42-071.dsf",
			"XTST_Scenery_Pack/Earth nav data/+40-080/+42-072.dsf", "XTST_Scenery_Pack/Earth nav data/apt.dat", "XTST_Scenery_Pack/README.txt" }));
		QVERIFY(pack.at("XTST_Scenery_Pack/COPYING").contains("GNU GENERAL PUBLIC LICENSE"));
		QVERIFY(QByteArray(pack.at("XTST_Scenery_Pack/README.txt")).replace("\r\n", "\n").contains(QByteArray::fromStdString("Authors Comments:\n\n" + upload.comment + "\n")));
		QVERIFY(pack.at("XTST_Scenery_Pack/Earth nav data/apt.dat").contains("1302 city Testville"));

		const size_t uploads = sGateway->Uploads().size();
		vector<char> answer;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(upload.request, &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QVERIFY(put->is_ok());
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QVERIFY(sGateway->Uploads().back() == upload.request);
		QCOMPARE(WED_ReadUploadAnswer(answer, error), 4711);
		put.reset();												// its thread writes to the log
		string logged(ftell(gLogFile), 0);
		rewind(gLogFile);
		QCOMPARE(fread(&logged[0], 1, logged.size(), gLogFile), logged.size());
		QVERIFY(logged.find("Testville") != string::npos && logged.find("PUT /scenery") != string::npos);
		QVERIFY(logged.find("not-a-password") == string::npos);

		QVERIFY(WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error) == upload_ready);		// now no metadata is missing
		QVERIFY(State(doc).undos == after.undos);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!apt->ContainsMetaDataKey(wed_AddMetaDataCity));
		QVERIFY(doc.Content() == before.content && !doc.d->IsDirty());
#endif
	}

	void metadataRowLongerThanTheHeader()						// a comma too many in the list
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartOperation("Metadata");
		const bool found = fill_in_airport_metadata_defaults(*apt, CSVParser::CSVTable({ "airport_id", "city" }, { { "XTST", "Testville", "more", string(100, 'x'), "and more" } }));
		apt->CommitOperation();
		QVERIFY(found);
		QCOMPARE(apt->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
#endif
	}

	void gatewayUploadStops_data()
	{
		QTest::addColumn<int>("result");
		QTest::addColumn<QString>("says");							// the alert after a cancelled one, else the error
#if HAS_GATEWAY
		QTest::newRow("warning") << int(upload_cancelled) << "";
		QTest::newRow("error") << int(upload_cancelled) << "due to validation errors";
		QTest::newRow("hidden") << int(upload_failed) << "Unhide it";
		QTest::newRow("not allowed") << int(upload_failed) << "http://127.0.0.2:1/";
#if !IBM
		QTest::newRow("no folder") << int(upload_failed) << "Could not create a folder";
		QTest::newRow("disk full") << int(upload_failed) << "XTST.txt";
#endif
		QTest::newRow("no zip") << int(upload_failed) << "XTST_gateway_upload.zip";
		QTest::newRow("facade out of its tile") << int(upload_failed) << "Long wall";
#endif
	}
	void gatewayUploadStops()
	{
#if HAS_GATEWAY
		QFETCH(int, result);
		QFETCH(QString, says);
		const string how = QTest::currentDataTag();
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1100;
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		if (how == "error")
		{
			apt->StartOperation("Name");
			apt->SetName("");
			apt->CommitOperation();
		}
		if (how == "facade out of its tile") QCOMPARE(AddTo(apt, kFacadeOutOfTile), string());
		if (how == "hidden")
		{
			apt->StartOperation("Hide");
			SetHidden(apt);
			apt->CommitOperation();
		}
		if (how == "no zip") QVERIFY(QDir(package).mkdir("XTST_gateway_upload.zip"));		// so there can't be a file with this name
		const bool refused = how == "not allowed" || how == "hidden";		// before anything else
		sConfirmAnswer = how != "warning";
		doc.d->Save();
		const State before(doc);
		QVERIFY(!before.changed);
		const size_t uploads = sGateway->Uploads().size();

		GatewayUpload upload = { "tester", "not-a-password", "" };
		upload.request = "old";
		string error;
		int got = -1;
		auto make = [&] { got = WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error); };
		if (how == "not allowed")
		{
			CmdLine * args = const_cast<CmdLine *>(&gApplication->args);
			const CmdLine own(*args);
			const char * others[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.2:1/" };		// closed, and still this computer
			std::destroy_at(args);
			std::construct_at(args, 3, others);
			make();
			std::destroy_at(args);
			std::construct_at(args, own);
		}
#if !IBM
		else if (how == "no folder" || how == "disk full")
		{
			FailingDisk failing(how == "disk full" ? "full" : "read-only folder", { package });
			if (failing.root) QSKIP("This user can write to read-only folders");
			make();
		}
#endif
		else make();

		QCOMPARE(got, result);
		const QString said = got == upload_cancelled ? sAlerts.join('|') : QString::fromStdString(error);
		QVERIFY2(says.isEmpty() ? said.isEmpty() : said.contains(says), qPrintable(said));
		QVERIFY(upload.request.empty() && upload.problem_ids.empty());
		QCOMPARE(sAlerts.size(), int(how == "error"));
		QCOMPARE(sConfirms.size(), int(how != "error" && !refused));
		for (bool in_command : sConfirmInCommand) QVERIFY(!in_command);
		QCOMPARE(sGateway->Uploads().size(), uploads);

		const State after(doc);
		QCOMPARE(after.target, result == upload_cancelled ? int(wet_gateway) : before.target);
		QVERIFY(after.selection == before.selection);
		QVERIFY(after.files == before.files);
		const bool filled = !refused;								// the metadata is a step of its own, and stays
		QCOMPARE(after.undos.size(), before.undos.size() + filled);
		QCOMPARE(apt->ContainsMetaDataKey(wed_AddMetaDataCity), filled);
		QCOMPARE(after.changed, filled);
		if (filled) doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before.content && !doc.d->IsDirty());
#endif
	}

	static void	SetHidden(WED_Entity * e)						// in a command
	{
		PropertyVal_t on;
		on.prop_kind = prop_Bool;
		on.int_val = 1;
		e->SetNthProperty(e->FindProperty("Hidden"), on);
	}
	void hiddenAirport()											// the validation skips it, and the exports leave it out
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartOperation("Hide");
		SetHidden(apt);
		apt->SetName("");											// an error
		apt->CommitOperation();
		validation_error_vector problems;
		for (int on : { wet_xplane_1200, wet_gateway })
		{
			gExportTarget = WED_Export_Target(on);
			QCOMPARE(int(WED_ValidateApt(doc.d, nullptr, apt, true, validate_only, &problems)), int(validation_errors));
			QCOMPARE(problems.size(), size_t(1));
			QVERIFY2(problems[0].msg.find("hidden") != string::npos && problems[0].airport == apt, problems[0].msg.c_str());
		}
		gExportTarget = wet_xplane_1200;
		QCOMPARE(int(WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems)), int(validation_clean));		// of the whole document
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY(sAlerts.isEmpty());
		QVERIFY(!FILE_exists(gPackageMgr->ComputePath(doc.name, "Earth nav data/apt.dat").c_str()));
#endif
	}

	void exportThatGivesUp_data()
	{
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("all_tiles");						// it stops only after the last one
		QTest::newRow("facade out of its tile") << "'Long wall'" << true;
		QTest::newRow("facade out of its tile, Gateway") << "'Long wall'" << true;
		QTest::newRow("orthophoto") << "'photo'" << false;
		QTest::newRow("terrain") << "'Hill'" << false;
#if !IBM
		QTest::newRow("disk full") << "+42-072.dsf" << false;
		QTest::newRow("no apt.dat") << "apt.dat" << true;
#endif
	}
	void exportThatGivesUp()
	{
#if HAS_GATEWAY
		QFETCH(QString, says);
		QFETCH(bool, all_tiles);
		const QString how = QTest::currentDataTag();
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = how.contains("Gateway") ? wet_gateway : wet_xplane_1200;
		WED_Thing * world = WED_GetWorld(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")), nav = package + "Earth nav data/";
		auto write = [](const QString& path, const char * text)
		{
			QFile file(path);
			return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.write(text) > 0;
		};
		string added;
		const char * bad = nullptr;
		if (how.startsWith("facade"))
		{
			added = AddTo(WED_GetCurrentAirport(doc.d), kFacadeOutOfTile);
			bad = "Long wall";
		}
		if (how == "orthophoto")									// a file that is no picture; the validation only looks if it exists
		{
			bad = "photo";
			QVERIFY(write(package + "photo.png", "no picture"));
			added = AddTo(world, kPhoto);
		}
		if (how == "terrain")										// without an orthophoto that it could wear
		{
			bad = "Hill";
			QVERIFY(write(package + "hill.tif", "no elevations"));
			added = AddTo(world, kTerrain);
		}
		QCOMPARE(added, string());
		// Exported before: one with nothing in it now, one that the next export writes again
		const QString stale = "+50+000/+51+000.dsf", next = "+40-080/+42-071.dsf";
		QVERIFY(write(nav + stale, "exported before") && write(nav + next, "exported before") && write(nav + "apt.dat", "exported before"));
		auto last = [&] { return QString::fromStdString(doc.d->ReadStringPref("export/last", "", IDocPrefs::pref_type_doc)).split(' ', Qt::SkipEmptyParts); };
		doc.d->WriteStringPref("export/last", (stale + " " + next).toStdString(), IDocPrefs::pref_type_doc);

		const string content = doc.Content();
		vector<string> undos, undos_after;
		doc.d->GetUndoMgr()->GetUndoNames(undos);
		bool exported;
		{
#if !IBM
			std::optional<FailingDisk> failing;
			if (how == "disk full") failing.emplace("full", QStringList());
			if (how == "no apt.dat")
			{
				QVERIFY(QFile::remove(nav + "apt.dat") && QDir(nav).mkdir("apt.dat"));		// so there can't be a file with this name
				QVERIFY(QDir(nav + "apt.dat").mkdir("full"));
			}
#endif
			if (how == "disk full") QVERIFY(!WED_AptExport(world, (package + "other.dat").toStdString().c_str()));
			exported = WED_DoExportPack(doc.d, doc.w->GetMapPane(), true);
		}
		QVERIFY2(!exported, qPrintable("it says that it worked. Alerts: " + sAlerts.join(" | ")));
		QVERIFY2(sAlerts.size() == 1, qPrintable(sAlerts.join('|')));
		QVERIFY(sAlertsInCommand.isEmpty());
		QVERIFY2(sAlerts[0].contains(says) && !sAlerts[0].contains("X-Plane 9"), qPrintable(sAlerts[0]));
		if (how != "no apt.dat") QCOMPARE(ReadAll((nav + "apt.dat").toStdString()), QByteArray("exported before"));
		if (bad) QCOMPARE(Selected(doc), string(bad));
		doc.d->GetUndoMgr()->GetUndoNames(undos_after);
		QCOMPARE(undos_after.size(), undos.size() + (bad != nullptr));		// the selection
		if (gExportTarget != wet_gateway) QVERIFY(doc.Content() == content);		// there undo doesn't take back the added country (punch list)

		QCOMPARE(QFile::exists(nav + stale), !all_tiles);
		QCOMPARE(last().contains(stale), !all_tiles);
		QVERIFY(QFile::exists(nav + next) && last().contains(next));
		QCOMPARE(ReadAll((nav + next).toStdString()) == "exported before", !all_tiles);

		// The next one that works tidies up
		if (bad)
		{
			doc.w->MenuPicked(gui_Clear);
			sAlerts.clear();
			QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
			QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
			QVERIFY(!QFile::exists(nav + stale));
			QCOMPARE(last(), QStringList({ "+40-080/+42-072.dsf", next }));
			QVERIFY(ReadAll((nav + "apt.dat").toStdString()).contains("XTST"));
		}
#endif
	}

	// 101 x 101 points from 42 N, 71.05 W, 0.001 degrees apart, all 100 m high. The rows come last, so a file that breaks off still opens.
	static QByteArray	ElevationTiff(quint32 format = 1)
	{
		const int size = 101, ifd = 8, tags = 14, data = ifd + 2 + tags * 12 + 4, row = size * 2;
		QByteArray all("II*\0\x08\0\0\0", 8), more;
		auto put = [](QByteArray& to, auto value) { to.append((const char *) &value, sizeof(value)); };		// WED only runs on little-endian computers
		auto tag = [&](int id, int type, int count, quint32 value) { put(all, quint16(id)); put(all, quint16(type)); put(all, quint32(count)); put(all, value); };
		const int offsets = data, counts = offsets + size * 4, scale = counts + size * 4, tie = scale + 24, keys = tie + 48, rows = keys + 32;
		put(all, quint16(tags));
		tag(256, 4, 1, size);			// width
		tag(257, 4, 1, size);			// height
		tag(258, 3, 1, 16);				// bits
		tag(259, 3, 1, 1);				// not compressed
		tag(262, 3, 1, 1);				// black is 0
		tag(273, 4, size, offsets);		// one strip for each row
		tag(277, 3, 1, 1);				// samples
		tag(278, 4, 1, 1);				// rows in a strip
		tag(279, 4, size, counts);
		tag(284, 3, 1, 1);
		tag(339, 3, 1, format);			// 1 is unsigned
		tag(33550, 12, 3, scale);
		tag(33922, 12, 6, tie);
		tag(34735, 3, 16, keys);
		put(all, quint32(0));
		for (int n = 0; n < size; ++n) put(all, quint32(rows + n * row));
		for (int n = 0; n < size; ++n) put(all, quint32(row));
		for (double d : { 0.001, 0.001, 0.0 }) put(all, d);
		for (double d : { 0.0, 0.0, 0.0, -71.0505, 42.1005, 0.0 }) put(all, d);
		for (int k : { 1, 1, 0, 3, 1024, 0, 1, 2, 1025, 0, 1, 1, 2048, 0, 1, 4326 }) put(all, quint16(k));		// geographic, area, WGS 84
		for (int n = 0; n < size * size; ++n) put(all, quint16(100));
		return all;
	}

	void brokenElevations_data()
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<QString>("before");						// who reads the file before the terrain is exported
		for (const char * file : { "no TIFF", "breaks off" })
			for (const char * who : { "nobody", "map", "forest" }) QTest::addRow("%s, %s", file, who) << file << who;
		QTest::newRow("complex numbers") << "complex" << "nobody";
	}
	void brokenElevations()
	{
#if HAS_GATEWAY
		QFETCH(QString, file);
		QFETCH(QString, before);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		WED_Thing * world = WED_GetWorld(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		const QByteArray good = ElevationTiff();
		auto elevations = [&](const QByteArray& data)
		{
			QFile tif(package + "hill.tif");
			return tif.open(QIODevice::WriteOnly) && tif.write(data) == data.size();
		};
		QVERIFY(elevations(file == "breaks off" ? good.left(good.size() - 5000) :		// the last 25 rows are missing, and the terrain is in them
			file == "complex" ? ElevationTiff(5) : QByteArray("no elevations")));
		QImage picture(64, 64, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		QVERIFY(picture.save(package + "photo.png"));
		QCOMPARE(AddTo(world, kPhoto), string());
		if (before == "forest")
			QCOMPARE(AddTo(world, R"([{"class": "WED_ForestPlacement", "props": {"hierarchy.name": "Trees", "forest_placement.resource": "lib/test/trees.for", "forest_placement.closed": "Points"}, "children": [
				{"class": "WED_ForestRing", "children": [
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.012, "point.longitude": -71.018}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.012, "point.longitude": -71.012}},
					{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.018, "point.longitude": -71.012}}]}]}])"), string());
		QCOMPARE(AddTo(world, kTerrain), string());
		if (before == "map")
		{
			doc.Select("Hill");
			doc.w->MenuPicked(wed_ZoomSelection);
			QTest::qWait(300);
		}
		const string obj = (package + "photo_Hill.obj").toStdString();
		const std::filesystem::path tif = std::filesystem::u8path((package + "hill.tif").toStdString());
		const auto time = std::filesystem::last_write_time(tif);
		for (int n = 0; n < 2; ++n)
		{
			sAlerts.clear();
			const bool exported = WED_DoExportPack(doc.d, doc.w->GetMapPane(), true);
			QVERIFY2(!exported, qPrintable(QString("export %1 says that it worked. The object has %2 points. ").arg(n + 1).arg(ReadAll(obj).count("\nVT")) + sAlerts.join('|')));
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains("'Hill'") && sAlerts[0].contains("hill.tif"), qPrintable(sAlerts[0]));
			QVERIFY(!FILE_exists(obj.c_str()));
			QTest::qWait(100);										// it is selected now, so the map draws it
		}
		QVERIFY(elevations(good));									// repaired while WED runs, by a copy that keeps the time
		std::filesystem::last_write_time(tif, time);
		sAlerts.clear();
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QVERIFY(ReadAll(obj).count("\nVT") > 50);
		QVERIFY(sAlertsInCommand.isEmpty());
#endif
	}

	void brokenElevationsAreReadOnce()								// the map asks for them at each redraw
	{
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const std::filesystem::path path = std::filesystem::u8path(gPackageMgr->ComputePath(doc.name, "hill.tif"));
		const QByteArray good = ElevationTiff(), bad = ElevationTiff(5);				// complex numbers
		QCOMPARE(bad.size(), good.size());
		auto write = [&](const QByteArray& data, std::filesystem::file_time_type time)
		{
			QFile tif(path);
			if (!tif.open(QIODevice::WriteOnly) || tif.write(data) != data.size()) return false;
			tif.close();
			std::filesystem::last_write_time(path, time);
			return true;
		};
		const auto now = std::filesystem::file_time_type::clock::now();
		const dem_info_t * dem;
		QVERIFY(!rmgr->GetDem("hill.tif", dem));								// not there yet
		QVERIFY(write(bad, now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));
		QVERIFY2(!rmgr->GetDem("hill.tif", dem), "it was read again");			// looks like the same file
		QVERIFY(write(good, now + std::chrono::milliseconds(10)));
		QVERIFY(rmgr->GetDem("hill.tif", dem));
		QCOMPARE(dem->mWidth, 101);

		rmgr->Purge();
		QVERIFY(write(bad, now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));
		rmgr->Purge();
		QVERIFY(rmgr->GetDem("hill.tif", dem));
		rmgr->Purge();
		QVERIFY(write(bad + "more", now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));												// another size at the same time
		QVERIFY(rmgr->GetDem("hill.tif", dem));
	}

	void brokenElevationsAreLoggedOnce()							// not at each redraw
	{
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const QString path = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "hill.tif"));
		auto time = std::filesystem::file_time_type::clock::now();
		auto write = [&](const QByteArray& data)							// each at another time, as two writes can be in the same tick of the system's clock
		{
			QFile tif(path);
			if (!tif.open(QIODevice::WriteOnly) || tif.write(data) != data.size()) return false;
			tif.close();
			std::filesystem::last_write_time(std::filesystem::u8path(path.toStdString()), time += std::chrono::seconds(1));
			return true;
		};
		const dem_info_t * dem;
		auto lines = [&](int calls)
		{
			LogCatcher log;
			for (int n = 0; n < calls; ++n) if (rmgr->GetDem("hill.tif", dem)) return -1;
			return int(log.Text().count("hill.tif"));
		};
		QCOMPARE(lines(3), 1);												// not there
		QVERIFY(write("This is no TIFF"));
		QCOMPARE(lines(3), 1);
		QVERIFY(write(QByteArray("II*\0\x08\0\0\0\0\0\0\0\0\0", 14)));		// one without any tags, so without a place too
		QCOMPARE(lines(3), 1);
		rmgr->ForgetBadFiles();												// as an export does
		QCOMPARE(lines(3), 1);
		QVERIFY(write(ElevationTiff(5)));									// complex numbers
		QCOMPARE(lines(3), 1);
		QVERIFY(write(ElevationTiff()));
		QVERIFY(rmgr->GetDem("hill.tif", dem));
	}

	void brokenObjectsAreReadOnce_data()
	{
		QTest::addColumn<QByteArray>("good");
		QTest::newRow("shed.obj") << QByteArray("A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n");
		QTest::newRow("shed.agp") << QByteArray("A\n1000\nAG_POINT\n\nTEXTURE x.png\nTILE 0 0 1 1\n");
	}
	void brokenObjectsAreReadOnce()									// or looked for, if they are missing: the map asks at each redraw
	{
		QFETCH(QByteArray, good);
		const QByteArray name = QTest::currentDataTag(), exports = "A\n800\nLIBRARY\nEXPORT lib/test/" + name + " " + name + "\n";
		ExtraLibrary lib({ { "library.txt", exports } });
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const QString path = lib.dir.filePath(name);
		const string vpath = "lib/test/" + name.toStdString();
		QByteArray bad = good;
		bad.replace(name.endsWith("obj") ? "OBJ" : "AG_POINT", name.endsWith("obj") ? "XXX" : "XX_POINT");
		auto write = [&](const QByteArray& data, std::filesystem::file_time_type time)
		{
			QFile f(path);
			if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) return false;
			f.close();
			std::filesystem::last_write_time(std::filesystem::u8path(path.toStdString()), time);
			return true;
		};
		auto reads = [&]										// as the map does it
		{
			const XObj8 * o;
			const agp_t * a;
			return rmgr->GetObj(vpath, o) || rmgr->GetAGP(vpath, a);
		};
		const auto now = std::filesystem::file_time_type::clock::now();
		QVERIFY(!reads());
		QVERIFY(write(good, now));
		QVERIFY(reads());										// it was only missing
		rmgr->Purge();
		QVERIFY(write(bad, now));
		{
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QVERIFY(!reads());
			QCOMPARE(log.Text().count(name), name.endsWith("obj") ? 2 : 1);		// an .obj is also tried as an .agp
		}
		QVERIFY(write(good, now));
		QVERIFY2(!reads(), "it was read again");				// looks like the same file
		QVERIFY(write(good, now + std::chrono::milliseconds(10)));
		QVERIFY(reads());

		rmgr->Purge();
		QVERIFY(write(bad, now));
		QVERIFY(!reads());
		QVERIFY(write(good, now));
		rmgr->ForgetBadFiles();									// as an export does
		QVERIFY(reads());
	}

	// Asks for it as the map does: each .obj as an .agp too
	static bool	Reads(const Doc& doc, const string& path)
	{
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const XObj8 * o;
		const agp_t * a;
		const dem_info_t * d;
		return path.ends_with(".tif") ? rmgr->GetDem(path, d) : rmgr->GetObj(path, o) || rmgr->GetAGP(path, a);
	}
// 8 and 800 m wide
#define SMALL_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT -4 0 0 0 1 0 0 0\nVT 4 0 0 0 1 0 0 0\nVT 0 0 3 0 1 0 0 0\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n"
#define LARGE_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT -400 0 0 0 1 0 0 0\nVT 400 0 0 0 1 0 0 0\nVT 0 0 300 0 1 0 0 0\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n"
#define GOOD_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n"
#define GOOD_AGP	"A\n1000\nAG_POINT\n\nTEXTURE x.png\nTILE 0 0 1 1\n"

	void missingFileIsAdded_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QByteArray>("good");
		QTest::addColumn<QString>("added");
		for (const char * added : { "same", "upper case", "after a broken one", "broken and repaired" })
		{
			QTest::addRow("obj, %s", added) << "shed.obj" << QByteArray(GOOD_OBJ) << added;
			QTest::addRow("agp, %s", added) << "shed.agp" << QByteArray(GOOD_AGP) << added;
			QTest::addRow("tif, %s", added) << "hill.tif" << ElevationTiff() << added;
		}
	}
	void missingFileIsAdded()								// while the document is open. WED also finds it if it is written in other upper and lower case.
	{
		QFETCH(QString, name);
		QFETCH(QByteArray, good);
		QFETCH(QString, added);
		const bool tif = name.endsWith("tif");
		ExtraLibrary lib({ { "library.txt", ("A\n800\nLIBRARY\nEXPORT lib/test/" + name + " " + name + "\n").toUtf8() } });
		Doc doc = NewDoc();
		const QDir dir(tif ? QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")) : lib.dir.path());
		const string path = (tif ? name : "lib/test/" + name).toStdString();
		auto time = std::filesystem::file_time_type::clock::now();
		auto write = [&](const QString& as, const QByteArray& data)
		{
			QFile f(dir.filePath(as));
			if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) return false;
			f.close();
			std::filesystem::last_write_time(std::filesystem::u8path(f.fileName().toStdString()), time += std::chrono::seconds(1));
			return true;
		};
		QVERIFY(!Reads(doc, path) && !Reads(doc, path));
		const QByteArray broken = tif ? ElevationTiff(5) : QByteArray("A\n800\nNONE\n");
		if (added.contains("broken"))
		{
			QVERIFY(write(name.toUpper(), broken));
			QTest::qWait(1500);
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QVERIFY(!Reads(doc, path));
			const int lines = QString::fromUtf8(log.Text()).count(QRegularExpression(name, QRegularExpression::CaseInsensitiveOption));
			QCOMPARE(lines, name.endsWith("obj") ? 2 : 1);								// read once
		}
		QVERIFY(write(added == "same" || added == "after a broken one" ? name : name.toUpper(), good));
		QTRY_VERIFY(Reads(doc, path));
	}

	void fileIsFinishedWhileItIsRead()						// the map asks at any moment of it
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/shed.obj shed.obj\n" } });
		Doc doc = NewDoc();
		const QString path = lib.dir.filePath("shed.obj");
		QElapsedTimer clock;
		clock.start();
		for (int n = 0; n < 3000 && clock.elapsed() < 20000; ++n)
		{
			WED_GetResourceMgr(doc.d)->Purge();
			while (QFile::exists(path) && !QFile::remove(path)) { }
			std::atomic<bool> done { false };
			std::thread writer([&]
			{
				std::this_thread::sleep_for(std::chrono::microseconds(200 + n % 97));
				QFile f(path);
				while (!f.open(QIODevice::WriteOnly)) { }		// Windows: it is being read
				f.write(GOOD_OBJ);
				f.close();
				done = true;
			});
			while (!done && !Reads(doc, "lib/test/shed.obj")) { }
			writer.join();
			QVERIFY2(Reads(doc, "lib/test/shed.obj"), qPrintable(QString("lost in round %1").arg(n)));
		}
	}

	void fileOpensOnlyWhileItIsRead()						// a virus scanner or a copy program has held it until then, and it keeps its size and time
	{
#if IBM
		QSKIP("Needs the permissions of Unix");
#else
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/shed.obj shed.obj\n" }, { "shed.obj", GOOD_OBJ } });
		Doc doc = NewDoc();
		const string path = lib.dir.filePath("shed.obj").toStdString();
		QCOMPARE(chmod(path.c_str(), 0), 0);
		if (access(path.c_str(), R_OK) == 0) QSKIP("This user can read everything");
		QElapsedTimer clock;
		clock.start();
		for (int n = 0; n < 5000 && clock.elapsed() < 10000; ++n)
		{
			WED_GetResourceMgr(doc.d)->Purge();
			chmod(path.c_str(), 0);
			std::atomic<bool> done { false };
			std::thread other([&]
			{
				std::this_thread::sleep_for(std::chrono::microseconds(n % 97));
				chmod(path.c_str(), 0600);
				done = true;
			});
			while (!done && !Reads(doc, "lib/test/shed.obj")) { }
			other.join();
			QVERIFY2(Reads(doc, "lib/test/shed.obj"), qPrintable(QString("lost in round %1").arg(n)));
		}
#endif
	}

	void agpWithMissingObject_data()
	{
		QTest::addColumn<QByteArray>("lines");
		QTest::addColumn<int>("found");
		QTest::newRow("first") << QByteArray("OBJECT gone.obj\nOBJECT here.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n") << 1;
		QTest::newRow("last") << QByteArray("OBJECT here.obj\nOBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n") << 1;
		QTest::newRow("only one") << QByteArray("OBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n") << 0;
		QTest::newRow("two are missing") << QByteArray("OBJECT gone.obj\nOBJECT here.obj\nOBJECT never.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\nOBJ_DRAPED 1 1 0 2 0 0\n") << 1;
		QTest::newRow("from the library") << QByteArray("OBJECT lib/test/gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n") << 0;
	}
	void agpWithMissingObject()								// it is named in the log, and appears when its file is added
	{
		QFETCH(QByteArray, lines);
		QFETCH(int, found);
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/gone.obj gone.obj\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\n" + lines }, { "here.obj", GOOD_OBJ } });
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		auto count = [&]
		{
			const agp_t * agp;
			return rmgr->GetAGP("lib/test/yard.agp", agp) && agp->tiles.size() == 1 ? int(agp->tiles[0].objs.size()) : -1;
		};
		{
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QCOMPARE(count(), found);
			const QByteArray text = log.Text();
			QCOMPARE(text.count("can not load object"), lines.count("never.obj") + 1);		// so the .agp is read only once
			QVERIFY2(text.contains("gone.obj in lib/test/yard.agp"), text.constData());
		}
		QFile gone(lib.dir.filePath("gone.obj"));
		QVERIFY(gone.open(QIODevice::WriteOnly) && gone.write(GOOD_OBJ) > 0);
		gone.close();
		QTRY_COMPARE(count(), found + 1);
	}

	void sizeOfObjectThatComesLater_data()
	{
		QTest::addColumn<string>("name");
		QTest::newRow("object") << string("lib/test/gone.obj");
		QTest::newRow("part of an .agp") << string("lib/test/yard.agp");
	}
	void sizeOfObjectThatComesLater()						// the map leaves out what is too small or beside the picture
	{
		QFETCH(string, name);
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/gone.obj gone.obj\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nOBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n" } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, name.c_str());
		auto degrees = [&] { o->GetVisibleMeters(); return o->GetVisibleDeg(); };	// as when it is drawn
		QVERIFY(degrees() < 0.001 || degrees() >= 0.1);
		QFile gone(lib.dir.filePath("gone.obj"));
		QVERIFY(gone.open(QIODevice::WriteOnly) && gone.write(LARGE_OBJ) > 0);
		gone.close();
		QTRY_VERIFY(degrees() > 0.004 && degrees() < 0.1);
		QVERIFY(o->GetVisibleMeters() > 390 && o->GetVisibleMeters() < 2000);
	}


	static WED_ObjPlacement *	AddObject(const Doc& doc, const char * resource)		// the last one in the world
	{
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Test");
		WED_ObjPlacement * o = WED_ObjPlacement::CreateTyped(world->GetArchive());
		o->SetResource(resource);
		o->SetParent(world, world->CountChildren());
		world->CommitCommand();
		return o;
	}
	static WED_ObjPlacement *	LastObject(const Doc& doc)
	{
		WED_Thing * world = WED_GetWorld(doc.d);
		return static_cast<WED_ObjPlacement *>(world->GetNthChild(world->CountChildren() - 1));
	}

	void sizeFollowsResource()								// also if that is changed in the Selection tab, and by undo
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/small.obj small.obj\nEXPORT lib/test/large.obj large.obj\n" },
			{ "small.obj", SMALL_OBJ }, { "large.obj", LARGE_OBJ } });
		Doc doc = NewDoc();
		WED_ObjPlacement * o = AddObject(doc, "lib/test/small.obj");
		auto is_large = [&] { const double deg = LastObject(doc)->GetVisibleDeg(), m = LastObject(doc)->GetVisibleMeters(); return deg > 0.004 && m > 390 ? 1 : deg < 0.001 && m < 6 ? 0 : -1; };
		QCOMPARE(is_large(), 0);
		PropertyVal_t val;
		val.prop_kind = prop_String;
		val.string_val = "lib/test/large.obj";
		o->StartCommand("Change Resource");
		o->SetNthProperty(o->FindProperty("Resource"), val);
		o->CommitCommand();
		QCOMPARE(is_large(), 1);
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(is_large(), 0);
		doc.w->HandleCommand(gui_Redo);
		QCOMPARE(is_large(), 1);
	}

	void missingObjectsCostNothingToMeasure()				// the map asks at each redraw how large they are, also for those that are too small to be drawn
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/gone.obj gone.obj\n" } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, "lib/test/gone.obj");
		const std::filesystem::path file(lib.dir.filePath("gone.obj").toStdU16String());
		o->GetVisibleMeters();
		double asks = 1e9, looks = 1e9;
		for (int round = 0; round < 5; ++round)				// the best of them, as the machine can be busy
		{
			QElapsedTimer clock;
			clock.start();
			for (int n = 0; n < 2000; ++n) o->GetVisibleMeters();
			asks = min(asks, clock.nsecsElapsed() / 1e6);
			clock.start();
			std::error_code error;
			for (int n = 0; n < 2000; ++n) (void) std::filesystem::exists(file, error);
			looks = min(looks, clock.nsecsElapsed() / 1e6);
		}
		QVERIFY2(asks < looks, qPrintable(QString("%1 ms, and as many looks at the disk take %2 ms").arg(asks).arg(looks)));
	}

	void sizeOfObjectThatALibraryGets()						// while the document is open
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\n" }, { "large.obj", LARGE_OBJ } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, "lib/test/large.obj");
		QVERIFY(o->GetVisibleMeters() < 390);
		QFile list(lib.dir.filePath("library.txt"));
		QVERIFY(list.open(QIODevice::WriteOnly) && list.write("A\n800\nLIBRARY\nEXPORT lib/test/large.obj large.obj\n") > 0);
		list.close();
		gPackageMgr->Rescan(true);
		QVERIFY(o->GetVisibleMeters() > 390);
	}

	void agpWithMissingFacades()								// the log says which
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nFACADE lib/one.fac\nFACADE lib/two.fac\nTILE 0 0 1 1\nFAC 0 3 0 0 1 0 1 1\nFAC 1 3 0 0 1 0 1 1\n" } });
		Doc doc = NewDoc();
		const agp_t * agp;
		LogCatcher log;
		QVERIFY(WED_GetResourceMgr(doc.d)->GetAGP("lib/test/yard.agp", agp));
		QCOMPARE(int(agp->tiles[0].facs.size()), 0);
		const QByteArray text = log.Text();
		QVERIFY2(text.count("facade lib/one.fac") == 1 && text.count("facade lib/two.fac") == 1, text.constData());
	}

	void manyMissingFilesAreAdded()							// WED spreads the looks for them, but leaves none out
	{
		const int count = 1000;
		QByteArray exports = "A\n800\nLIBRARY\n";
		for (int n = 0; n < count; ++n) exports += QString("EXPORT lib/test/o%1.obj o%1.obj\n").arg(n).toUtf8();
		ExtraLibrary lib({ { "library.txt", exports } });
		Doc doc = NewDoc();
		auto found = [&]
		{
			int all = 0;
			for (int n = 0; n < count; ++n) all += Reads(doc, "lib/test/o" + to_string(n) + ".obj");
			return all;
		};
		QCOMPARE(found(), 0);
#if LIN
		QTest::qWait(1500);
		FolderReads reads(lib.dir.path());
		QCOMPARE(found(), 0);
		const int looks = reads.Count();
		QVERIFY2(looks > 0 && looks < count, qPrintable(QString::number(looks)));
#endif
		for (int n = 0; n < count; ++n)
		{
			QFile f(lib.dir.filePath(QString("O%1.obj").arg(n)));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(GOOD_OBJ) > 0);
		}
		QTRY_COMPARE_WITH_TIMEOUT(found(), count, 60000);
	}

	void elevationsWithoutPermission()								// that goes away without a new time
	{
#if IBM
		QSKIP("Needs the permissions of Unix");
#else
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const string path = gPackageMgr->ComputePath(doc.name, "hill.tif");
		QFile tif(QString::fromStdString(path));
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		QCOMPARE(chmod(path.c_str(), 0), 0);
		if (access(path.c_str(), R_OK) == 0) QSKIP("This user can read everything");
		const dem_info_t * dem;
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QCOMPARE(chmod(path.c_str(), 0600), 0);
		QVERIFY(rmgr->GetDem("hill.tif", dem));
#endif
	}

	void elevationsWithoutMemory()									// were an empty grid, and counted as read
	{
#if !LIN
		QSKIP("Needs a limit for the memory");
#elif WITH_ASAN
		QSKIP("AddressSanitizer ends the program when there is no memory");
#else
		QTemporaryDir dir;
		const string path = dir.filePath("large.tif").toStdString();
		const quint32 size = 20000;												// 1.6 GB as numbers. All rows are the same 40 KB
		QByteArray all = ElevationTiff();
		auto patch = [&](int tag, int field, quint32 value) { memcpy(all.data() + 10 + tag * 12 + field, &value, 4); };
		QByteArray offsets, counts;
		const quint32 row = all.size(), row_size = size * 2;
		all += QByteArray(row_size, '\1');
		for (quint32 n = 0; n < size; ++n) { offsets.append((const char *) &row, 4); counts.append((const char *) &row_size, 4); }
		patch(0, 8, size); patch(1, 8, size);
		patch(5, 4, size); patch(5, 8, all.size());
		patch(8, 4, size); patch(8, 8, all.size() + offsets.size());
		all += offsets + counts;
		QFile tif(QString::fromStdString(path));
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(all) == all.size());
		tif.close();

		QFile pages("/proc/self/statm");
		QVERIFY(pages.open(QIODevice::ReadOnly));
		rlimit before, less;
		getrlimit(RLIMIT_AS, &before);
		less = before;
		less.rlim_cur = pages.readAll().split(' ')[0].toULongLong() * sysconf(_SC_PAGESIZE) + 500000000;
		dem_info_t dem;
		setrlimit(RLIMIT_AS, &less);
		const bool read = WED_ExtractGeoTiff(dem, path.c_str(), 0);
		setrlimit(RLIMIT_AS, &before);
		QVERIFY(!read);
#endif
	}

	void terrainWithPictureFromElsewhere_data()
	{
		QTest::addColumn<int>("terrains");
		QTest::newRow("one") << 1;
		QTest::newRow("two") << 2;
		QTest::newRow("many") << 12;
	}
	void terrainWithPictureFromElsewhere()							// a warning: the pack is complete, but the object has no picture
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		auto write = [&](const char * name, const QByteArray& data)
		{
			QFile file(package + name);
			return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
		};
		QVERIFY(write("hill.tif", ElevationTiff()) && write("photo.pol", "A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP ../elsewhere.png\nSCALE 800 800\n"));
		gPackageMgr->Rescan(true);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").constData()), string());
		QFETCH(int, terrains);
		for (int n = 0; n < terrains; ++n)
			QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kTerrain).replace("Hill", n ? "Hill " + QByteArray::number(n) : QByteArray("Hill")).constData()), string());
		set<WED_Thing *> problems;
		string error;
		const bool exported = WED_ExportPackToPath(WED_GetWorld(doc.d), doc.d, package.toStdString(), problems, error);
		QVERIFY2(sAlerts.isEmpty(), qPrintable("the export itself shows: " + sAlerts.join('|')));
		QVERIFY2(exported && error.find("'Hill") != string::npos && error.find("elsewhere") != string::npos, error.c_str());
		QVERIFY2(QString::fromStdString(error).count("Hill") == 1 && (terrains == 1 ? error.find("more terrain") == string::npos :
			error.ends_with(terrains == 2 ? " 1 more terrain." : " 11 more terrains.")), error.c_str());
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QCOMPARE(sAlerts, QStringList(QString::fromStdString(error)));
		QVERIFY(sAlertsInCommand.isEmpty());
#endif
	}

	void overlayThatFails()											// it says why. The validation for the Gateway stops this one, so the upload doesn't get here.
	{
#if HAS_GATEWAY
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const string package = gPackageMgr->ComputePath(doc.name, "");
		QFile picture(QString::fromStdString(package) + "photo.png");
		QVERIFY(picture.open(QIODevice::WriteOnly) && picture.write("no picture") > 0);
		picture.close();
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, kPhoto), string());
		set<WED_Thing *> problems;
		string error;
		QCOMPARE(DSF_ExportAirportOverlay(doc.d, apt, package, problems, error), 0);
		QVERIFY2(error.find("'photo'") != string::npos, error.c_str());
		error.clear();
		QCOMPARE(DSF_ExportAirportOverlay(doc.d, apt, package + "nowhere" DIR_STR, problems, error), 0);
		QVERIFY2(error.find("XTST.txt") != string::npos, error.c_str());
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void zipOnFullDisk()											// the file still fits, but not the list at the end, which is written when the zip is closed
	{
#if IBM
		QSKIP("Needs a limit for the size of files");
#else
		QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkdir("in"));
		QFile file(dir.filePath("in/noise"));
		QByteArray noise;											// can't be compressed
		for (int n = 0; n < 60; ++n) noise += QCryptographicHash::hash(QByteArray::number(n), QCryptographicHash::Sha256);
		noise.truncate(1900);
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(noise) == noise.size());
		file.close();
		int result;
		{
			FailingDisk failing("full in the middle", { });			// after 2000 bytes
			result = FILE_compress_dir(dir.filePath("in/").toStdString(), dir.filePath("bad.zip").toStdString(), "");
		}
		QVERIFY(result != 0);
		QCOMPARE(QFileInfo(dir.filePath("bad.zip")).size(), 2000);
		QCOMPARE(FILE_compress_dir(dir.filePath("in/").toStdString(), dir.filePath("good.zip").toStdString(), ""), 0);
#endif
	}

	void gatewayUploadAnswers()
	{
#if HAS_GATEWAY
		auto read = [](const string& text, string& error) { return WED_ReadUploadAnswer(vector<char>(text.begin(), text.end()), error); };
		string error;
		QCOMPARE(read("{\"sceneryId\": 9}", error), 9);
		QVERIFY(error.empty());
		const string deep(100000, '[');
		for (const string& bad : { string(), string("<html>Sorry</html>"), string("[]"), string("5"), string("null"), string("{}"), string("{\"scenery\": 9}"), string("{\"sceneryId\": null}"),
			string("{\"sceneryId\": \"many\"}"), string("{\"sceneryId\": []}"), string("{\"sceneryId\": 0}"), string("{\"sceneryId\": 1e30}"), deep })
		{
			error.clear();
			QVERIFY2(read(bad, error) == -1, bad.substr(0, 100).c_str());
			QVERIFY2(error.find("may have arrived") != string::npos, bad.substr(0, 100).c_str());
		}
#endif
	}

	void gatewayUploadErrors_data()									// uploadTimeouts and uploadThatCannotConnect have the other ones
	{
		QTest::addColumn<QString>("url");							// if it isn't the fake one
		QTest::addColumn<int>("status");
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("uncertain");
		QTest::newRow("400") << "" << 400 << "error 400.\nThe password is wrong" << false;
		QTest::newRow("499") << "" << 499 << "error 499." << false;
		QTest::newRow("500") << "" << 500 << "error 500.\nThe password is wrong" << true;
		QTest::newRow("503") << "" << 503 << "error 503." << true;
		QTest::newRow("301") << "" << 301 << "error 301." << true;
		QTest::newRow("303, then 404") << "" << 303 << "error 404." << true;		// follows it; the body has arrived by then
		QTest::newRow("nobody there") << "http://127.0.0.1:1/" << 0 << "(7)\n(Please check your internet connectivity.)" << false;
		QTest::newRow("no certificate") << "https" << 0 << "(35)" << false;
	}
	void gatewayUploadErrors()
	{
#if HAS_GATEWAY
		QFETCH(QString, url);
		QFETCH(int, status);
		QFETCH(QString, says);
		QFETCH(bool, uncertain);
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		if (status) sGateway->upload_status = status;
		const bool follows = QString(QTest::currentDataTag()).contains("then");		// as with the real Gateway; WED doesn't for this computer
		std::optional<FakeGateway> other;
		if (follows) other.emplace();
		sGateway->SetUploadAnswer("The password is wrong", follows ? other->Url() + "nothing" : string());
		const size_t uploads = sGateway->Uploads().size();
		const string to = url.isEmpty() ? sGateway->Url() : url == "https" ? "https" + sGateway->Url().substr(4) : url.toStdString();
		QVERIFY(to.find("://127.0.0.1:") != string::npos);
		const string body(1000, 'x');
		vector<char> answer;
		curl_http_get_file put(to + "scenery", nullptr, &body, &answer, !follows);
		QTRY_VERIFY(put.is_done());
		QVERIFY(!put.is_ok());
		if (follows)
		{
			QCOMPARE(sGateway->Uploads().size(), uploads + 1);
			QCOMPARE(other->Requests(), vector<string>({ "GET /nothing" }));
		}
		bool may_have_arrived = !uncertain;
		const QString text = QString::fromStdString(WED_UploadErrorText(put, may_have_arrived));
		QVERIFY2(text.contains(says), qPrintable(text));
		QCOMPARE(may_have_arrived, uncertain);
		QCOMPARE(text.contains("may have arrived"), uncertain);
#endif
	}

	void gatewayExportKeepsOtherDSFs_data()
	{
		QTest::addColumn<QString>("to");						// after the package's folder; "link" is a link to it
		QTest::addColumn<bool>("own");
		QTest::newRow("temporary folder") << "tempAbCdEf/XTST_Scenery_Pack/" << false;		// as the upload does it
		QTest::newRow("the package") << "" << true;
		// These lead to the package too, but nobody exports it by such a path. In doubt the files stay.
		QTest::newRow("another spelling") << "./" << false;
#if !IBM
		QTest::newRow("a link") << "link" << false;
#endif
	}
	void gatewayExportKeepsOtherDSFs()
	{
		QFETCH(QString, to);
		QFETCH(bool, own);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		gExportTarget = wet_latest_xplane;						// as the upload sets it
		string package;
		doc.d->LookupPath(package);
		const QString nav = QString::fromStdString(package) + "Earth nav data/";
		const QStringList others { "+40+000/+41+002.dsf", "+50+000/+51+000.dsf" };
		for (const QString& f : others)
		{
			QVERIFY(QDir().mkpath(QFileInfo(nav + f).path()));
			QFile file(nav + f);
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write("exported before") > 0);
		}
		doc.d->WriteStringPref("export/last", others.join(' ').toStdString(), IDocPrefs::pref_type_doc);

		QTemporaryDir dir;
		string path = package + QDir::toNativeSeparators(to).toStdString();
		if (to == "link")
		{
			QVERIFY(QFile::link(QString::fromStdString(package), dir.filePath("link")));
			path = dir.filePath("link").toStdString() + DIR_STR;
		}
		set<WED_Thing *> problems;
		string error;
		QVERIFY(WED_ExportPackToPath(WED_GetCurrentAirport(doc.d), doc.d, path, problems, error));
		QVERIFY(sAlerts.isEmpty() && problems.empty());
		const QString tile = "+40-080/+42-071.dsf";
		QVERIFY(QFile::exists(QString::fromStdString(path) + "Earth nav data/" + tile));
		for (const QString& f : others) QCOMPARE(QFile::exists(nav + f), !own);			// the package's own export removes what is out of date
		QCOMPARE(QString::fromStdString(doc.d->ReadStringPref("export/last", "", IDocPrefs::pref_type_doc)), own ? tile : others.join(' '));
	}

	void gatewayPackImport_data()
	{
		QTest::addColumn<bool>("drop");
		QTest::newRow("without the zones of X-Plane 11") << true;
		QTest::newRow("with them") << false;
	}
	void gatewayPackImport()
	{
#if HAS_GATEWAY
		QFETCH(bool, drop);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;							// after it, as opening a document sets it from the prefs
		const string before = doc.Content();
		const vector<GatewayPack> packs { MakePack("XGWA", 95001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41))), MakePack("XGWB", 88001, FakeGateway::Zip(FakeGateway::PackFiles("XGWB", 42, true))) };
		string error;
		QVERIFY2(ImportPacks(doc, packs, drop, error), error.c_str());
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));
		QCOMPARE(Airports(doc, true), QStringList("XGWB"));
		vector<WED_Airport *> apts;
		for (int n = 0; n < 2; ++n) apts.push_back(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(n)));
		QCOMPARE(WED_GetCurrentAirport(doc.d), apts[1]);
		QCOMPARE(apts[0]->GetSceneryID(), 95001);
		QCOMPARE(apts[1]->GetSceneryID(), 88001);
		QVERIFY(FindKind<WED_ObjPlacement>(apts[0]) && FindKind<WED_ObjPlacement>(apts[1]));
		QCOMPARE(apts[0]->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(FindKind<WED_ExclusionZone>(apts[0]));
		QCOMPARE(FindKind<WED_ExclusionZone>(apts[1]) == nullptr, drop);
		AptInfo_t info;
		apts[1]->Export(info);
		QCOMPARE(std::count(info.meta_data.begin(), info.meta_data.end(), make_pair(string("flatten"), string("1"))), drop ? 0 : 1);
		QCOMPARE(int(gExportTarget), int(wet_gateway));
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty());
		QCOMPARE(CountUndos(doc), 1);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);

		// Two versions of one airport
		set<int> groups, wanted;
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWA", 95000, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 43))) }, drop, Metadata(), groups, error));
		for (int n = 0; n < 2; ++n)
			for (int m = 0; m < WED_GetWorld(doc.d)->GetNthChild(n)->CountChildren(); ++m) wanted.insert(WED_GetWorld(doc.d)->GetNthChild(n)->GetNthChild(m)->GetID());
		QVERIFY(!groups.empty() && groups == wanted);
		doc.d->GetUndoMgr()->Undo();

		// Only what is there afterwards: the zones of the old pack can be gone
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[1] }, drop, Metadata(), groups, error));
		wanted.clear();
		for (int m = 0; m < WED_GetWorld(doc.d)->GetNthChild(0)->CountChildren(); ++m) wanted.insert(WED_GetWorld(doc.d)->GetNthChild(0)->GetNthChild(m)->GetID());
		QCOMPARE(groups, wanted);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWB", 95600, "no zip") }, drop, Metadata(), groups, error));
		QVERIFY(groups.empty());
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWA", 95000, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 43))) }, drop, Metadata(), groups, error));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWA" }));
		for (int n = 0; n < 2; ++n)									// each has what is in its own pack
		{
			WED_Airport * apt = dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(n));
			QCOMPARE(apt->GetSceneryID(), n ? 95000 : 95001);
			Bbox2 bounds;
			FindKind<WED_ObjPlacement>(apt)->GetBounds(gis_Geo, bounds);
			QCOMPARE(int(bounds.ymin()), n ? 43 : 41);
			QVERIFY(FindKind<WED_Runway>(apt) && FindKind<WED_ExclusionZone>(apt));
		}
#endif
	}

	void gatewayPackImportFails_data()
	{
		QTest::addColumn<int>("none");
		for (const char * how : { "no airport", "no apt.dat", "no zip", "gzip", "empty zip", "../evil.txt", "a/b.txt", "a\\b.txt", "C:evil.txt", "../X", "no ID", "line break in the ID", "NUL in a name", "long name", "no .dat",
				"damaged", "cut off", "too large", "bad DSF", "no temporary folder", "full disk" }) QTest::newRow(how);
	}
	void gatewayPackImportFails()
	{
#if HAS_GATEWAY
		const string how = QTest::currentDataTag();
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;							// after it, as opening a document sets it from the prefs
		const GatewayPack good = MakePack("XGWA", 95001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41)));
		string error, icao = "XGWA", expect = "damaged";
		map<string, string> files = FakeGateway::PackFiles(icao, 42);
		QFile old(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "XGWA.dat")));		// from an import of before
		QVERIFY(old.open(QIODevice::WriteOnly) && old.write(files["XGWA.dat"].c_str()) > 0);
		old.close();
		QByteArray zip = FakeGateway::Zip(files);
		const qsizetype listed = zip.indexOf("PK\x01\x02");			// of the first file, in the list at the end
		QVERIFY(listed > 0);
		if (how == "no airport" || how == "no apt.dat")
		{
			icao = how == "no airport" ? "XGWZ" : "XGWK";
			zip = FakeGateway::Zip({ { icao + ".dat", how == "no airport" ? "I\n1100 Version\n\n99\n" : "Dear reader,\nthis is no apt.dat.\n" } });
			expect = "no airport";
		}
		if (how == "no zip")		zip = "This is no zip.";
		if (how == "gzip")			zip = QByteArray::fromHex("1f8b0800000000000003");
		if (how == "empty zip")		zip = QByteArray("PK\x05\x06") + QByteArray(18, 0);
		if (how == "../evil.txt" || how == "a/b.txt" || how == "a\\b.txt" || how == "C:evil.txt")		// with a good file before and after it
		{
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { "XGWA.txt", files["XGWA.txt"] }, { string(how.size(), 'z'), "evil" } });
			zip.replace(QByteArray(how.size(), 'z'), QByteArray::fromStdString(how));
			expect = "bad name";
			QVERIFY(zip.contains(QByteArray::fromStdString(how)));
		}
		if (how == "NUL in a name")			// XGWA.txt with something behind it
		{
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { string(13, 'z'), files["XGWA.txt"] } });
			zip.replace(QByteArray(13, 'z'), QByteArray("XGWA.txt\0../z", 13));
			expect = "bad name";
			QVERIFY(zip.contains(QByteArray("XGWA.txt\0../z", 13)));
		}
		if (how == "no temporary folder")	expect = "Could not create a temporary folder";
		if (how == "full disk")				// see below
		{
			if (IBM) QSKIP("there is no limit for the size of files");
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] + string(3000000, '\n') } });
			QVERIFY(zip.size() < 1000000);
			expect = "Could not create file";
		}
		if (how == "long name")				zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] } }, string(300, 'x')), expect = "bad name";
		if (how == "../X")					icao = "../X", expect = "bad name";
		if (how == "no ID")					icao = "", expect = "bad name";
		if (how == "line break in the ID")	icao = "XG\nWA", expect = "bad name";
		if (how == "no .dat")				zip = FakeGateway::Zip({ { "XGWA.txt", files["XGWA.txt"] } }), expect = "no airport";		// not the one that is there from before
		if (how == "damaged")				zip[zip.indexOf("XGWA.dat") + 40] = ~zip[zip.indexOf("XGWA.dat") + 40];
		if (how == "cut off")				zip.truncate(listed);
		if (how == "too large")				for (qsizetype at = listed; at > 0; at = zip.indexOf("PK\x01\x02", at + 1)) zip.replace(at + 24, 4, QByteArray::fromHex("ffffff7f")), expect = "too large";
		if (how == "bad DSF")				zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { "XGWA.txt", "PROPERTY sim/west 500\nPROPERTY sim/overlay 1\n" } });

		const string before = doc.Content();
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		auto outside = [&] { return QDir(package.filePath("..")).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot); };
		const QStringList there = outside();
		const auto own = Contents(doc);
		const TempFolder temp(how == "no temporary folder" ? "missing" : ".");
		error.clear();
		int bad = -1;
		bool imported = true;
		{
#if !IBM
			rlimit limit;
			getrlimit(RLIMIT_FSIZE, &limit);
			auto back = qScopeGuard([limit, handler = signal(SIGXFSZ, SIG_IGN)] { setrlimit(RLIMIT_FSIZE, &limit); signal(SIGXFSZ, handler); });
			const rlimit low { 2000000, limit.rlim_max };
			if (how == "full disk") setrlimit(RLIMIT_FSIZE, &low);
#endif
			imported = ImportPacks(doc, { good, MakePack(icao, 95600, zip) }, true, error, &bad);
		}
		QVERIFY(!imported);
		QCOMPARE(bad, how == "no temporary folder" || how == "full disk" ? -1 : 1);		// that isn't the pack's fault
		QVERIFY2(error.find(expect) != string::npos, error.c_str());
		QVERIFY(doc.Content() == before && !doc.d->IsDirty());
		QCOMPARE(CountUndos(doc), 0);
		QVERIFY(!IsCommandOpen());
		QCOMPARE(int(gExportTarget), int(wet_xplane_1200));
		QCOMPARE(outside(), there);
		QVERIFY(Contents(doc) == own);
		QCOMPARE(temp.Left(), QStringList());
		QCOMPARE(sAlerts.size(), how == "no apt.dat" ? 1 : 0);			// from WED_ImportOneAptFile
		if (how != "no temporary folder") QVERIFY(ImportPacks(doc, { good }, false, error));
#endif
	}

	void gatewayPackFailureKeepsUndo()									// and the selection
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Hangar");
		doc.Select("Tower");
		const vector<ISelectable *> selected = [&] { vector<ISelectable *> s; WED_GetSelect(doc.d)->GetSelectionVector(s); return s; }();
		QVERIFY(selected.size() == 1 && selected[0] == doc.Find("Tower"));
		const string before = doc.Content();
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		vector<string> undos, now;
		doc.d->GetUndoMgr()->GetUndoNames(undos);
		QVERIFY(undos.size() > 2);
		map<string, string> bad = FakeGateway::PackFiles("XGWB", 42);
		bad["XGWB.txt"] = "PROPERTY sim/west 500\nPROPERTY sim/overlay 1\n";
		string error;
		QVERIFY(!ImportPacks(doc, { MakePack("XGWA", 88001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41, true))), MakePack("XGWB", 95600, FakeGateway::Zip(bad)) }, true, error));
		QVERIFY(doc.Content() == before);
		vector<ISelectable *> still;
		WED_GetSelect(doc.d)->GetSelectionVector(still);
		QVERIFY(still == selected);
		QCOMPARE(WED_GetCurrentAirport(doc.d), apt);
		doc.d->GetUndoMgr()->GetUndoNames(now);
		QVERIFY(now == undos);
		doc.d->GetUndoMgr()->Undo();								// and it works
		still.clear();
		WED_GetSelect(doc.d)->GetSelectionVector(still);
		QVERIFY(still.size() == 1 && still[0] == doc.Find("Hangar"));
		while (doc.d->GetUndoMgr()->HasUndo()) doc.d->GetUndoMgr()->Undo();
		while (doc.d->GetUndoMgr()->HasRedo()) doc.d->GetUndoMgr()->Redo();
		QVERIFY(doc.Content() == before);
#endif
	}

	void gatewayPackOddNumbers_data()									// that no definition in its .txt has
	{
		QTest::addColumn<QString>("line");
		QTest::newRow("object") << "OBJECT 999999 -70.99 41.002 90";
		QTest::newRow("one more than there are objects") << "OBJECT 1 -70.99 41.002 90";
		QTest::newRow("object MSL") << "OBJECT_MSL -9999999 -70.99 41.002 5 90";
		QTest::newRow("polygon") << "BEGIN_POLYGON 999999 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON";
		QTest::newRow("one more than there are polygons") << "BEGIN_POLYGON 1 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON";
		QTest::newRow("one more than there are roads") << "BEGIN_SEGMENT 1 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0";
		QTest::newRow("road") << "BEGIN_SEGMENT 999999 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0";
		QTest::newRow("level of objects") << "PROPERTY sim/require_object -99999999/0";
		QTest::newRow("level of facades") << "PROPERTY sim/require_facade -99999999/0";
		QTest::newRow("level of agps") << "PROPERTY sim/require_agpoint -99999999/0";
	}
	void gatewayPackOddNumbers()
	{
#if HAS_GATEWAY
		QFETCH(QString, line);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		map<string, string> files = FakeGateway::PackFiles("XGWA", 41);
		string& txt = files["XGWA.txt"];
		const string good = "OBJECT 0";
		QVERIFY(txt.find(good) != string::npos);
		txt.insert(txt.find(good), "POLYGON_DEF test/b/three.fac\nNETWORK_DEF test/roads.net\n");
		txt += "BEGIN_POLYGON 0 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0\n";
		string error;
		QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
		auto kinds = [&]												// of all things, without the IDs
		{
			vector<string> found;
			std::function<void(WED_Thing *)> add = [&](WED_Thing * t) { found.push_back(t->GetClass()); for (int n = 0; n < t->CountChildren(); ++n) add(t->GetNthChild(n)); };
			add(WED_GetWorld(doc.d));
			return found;
		};
		const vector<string> plain = kinds();
		for (const char * kind : { "WED_ObjPlacement", "WED_FacadePlacement", "WED_RoadEdge" }) QCOMPARE(std::count(plain.begin(), plain.end(), kind), 1);
		doc.d->GetUndoMgr()->Undo();
		txt.insert(txt.find(good), line.toStdString() + "\n");			// the good ones come after it
		QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
		QVERIFY(kinds() == plain);										// it is left out, the rest is there
#endif
	}

	// Imports these lines, with an object behind them that must still come in. Null after a failure.
	WED_Thing *	ImportLines(const Doc& doc, const string& lines, bool binary = false, DSF_LeftOut * left_out = nullptr)
	{
		const QTemporaryDir dir;
		const string txt = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("in.dsf").toStdString();
		const string all = "PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\n"
			"OBJECT_DEF test/a/one.obj\nNETWORK_DEF test/roads.net\n"
			"POLYGON_DEF test/a.fac\nPOLYGON_DEF test/a.for\nPOLYGON_DEF test/a.pol\nPOLYGON_DEF test/a.ags\nPOLYGON_DEF test/a.lin\nPOLYGON_DEF test/a.str\nPOLYGON_DEF test/a.agb\n" +
			lines + "\nOBJECT 0 -70.995 41.002 90\n";
		QFile file(QString::fromStdString(txt));
		if (!file.open(QIODevice::WriteOnly) || file.write(all.c_str()) != qint64(all.size())) return nullptr;
		file.close();
		if (binary && !Text2DSF(txt.c_str(), dsf.c_str())) return nullptr;
		WED_Thing * wrl = WED_GetWorld(doc.d);
		wrl->StartOperation("Import DSF");
		WED_Group * group = WED_Group::CreateTyped(wrl->GetArchive());
		group->SetName("import");
		group->SetParent(wrl, wrl->CountChildren());
		const int result = binary ? DSF_Import(dsf.c_str(), group, left_out) : WED_ImportText(txt.c_str(), group, left_out);
		wrl->CommitOperation();
		return result == dsf_ErrOK ? group : nullptr;
	}
	// All things in them, with their places, walls and so on; empty after a failure
	vector<string>	ThingsInLines(const string& lines, bool binary = false)
	{
		Doc doc = NewDoc();
		vector<string> found;
		if (WED_Thing * group = ImportLines(doc, lines, binary)) AddThings(group, found);
		doc.Content();
		return found;
	}
	static void	AddThings(WED_Thing * t, vector<string>& found)
	{
		{
			string name;
			t->GetName(name);
			QString all = QString("%1 '%2'").arg(t->GetClass()).arg(QString::fromStdString(name));
			auto add = [&](const char * what, const Point2& p) { all += QString::asprintf(" %s %.3f %.3f", what, p.x(), p.y()); };
			Point2 p;
			if (IGISPoint * point = dynamic_cast<IGISPoint *>(t))
			{
				point->GetLocation(gis_Geo, p);
				add("at", p);
				if (t->GetClass() == WED_TextureNode::sClass || t->GetClass() == WED_TextureBezierNode::sClass) point->GetLocation(gis_UV, p), add("uv", p);
			}
			if (IGISPoint_Bezier * bezier = dynamic_cast<IGISPoint_Bezier *>(t))
			{
				if (bezier->GetControlHandleLo(gis_Geo, p)) add("lo", p);
				if (bezier->GetControlHandleHi(gis_Geo, p)) add("hi", p);
			}
			if (WED_FacadeNode * node = dynamic_cast<WED_FacadeNode *>(t)) all += QString(" wall %1").arg(node->GetWallType());
			if (WED_FacadePlacement * facade = dynamic_cast<WED_FacadePlacement *>(t)) all += QString(" height %1%2").arg(facade->GetHeight()).arg(facade->HasCustomWalls() ? " walls" : "");
			if (WED_RoadEdge * road = dynamic_cast<WED_RoadEdge *>(t))
			{
				all += QString(" type %1 levels %2 %3").arg(road->GetSubtype()).arg(road->GetStartLayer()).arg(road->GetEndLayer());
				Bezier2 side;
				for (int n : { 0, road->GetNumSides() - 1 })
					if (road->GetSide(gis_Geo, n, side)) add(n ? "end" : "start", n ? side.c2 : side.c1);
			}
			if (WED_ForestPlacement * forest = dynamic_cast<WED_ForestPlacement *>(t)) all += QString(" fill %1 density %2").arg(forest->GetFillMode()).arg(forest->GetDensity(), 0, 'f', 2);
			found.push_back(all.toStdString());
		}
		Bbox2 box;
		if (IGISEntity * e = dynamic_cast<IGISEntity *>(t)) e->GetBounds(gis_Geo, box);		// it crashes for a polygon without a ring
		for (int n = 0; n < t->CountChildren(); ++n) AddThings(t->GetNthChild(n), found);
	}

	void dsfTextWrongOrder_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("same");								// a text in order that gives the same
		const QString road = "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0\n", points = "POLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\n",
			ring = "BEGIN_WINDING\n" + points + "END_WINDING\n";
		QTest::newRow("end of a road") << "END_SEGMENT 2 -70.98 41.1 0" << "";
		QTest::newRow("shape point, end of a road") << "SHAPE_POINT -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0" << "";
		QTest::newRow("road with two ends") << road + "END_SEGMENT 3 -70.97 41.1 0" << road;
		QTest::newRow("shape point after a road") << road + "SHAPE_POINT -70.97 41.1 0\n" + road << road + road;
		QTest::newRow("road without an end") << "BEGIN_SEGMENT 0 0 5 -70.95 41.1 0\n" + road << road;
		QTest::newRow("ring") << ring << "";
		QTest::newRow("points") << points << "";
		QTest::newRow("end of a ring") << "END_WINDING" << "";
		QTest::newRow("end of a polygon") << "END_POLYGON" << "";
		QTest::newRow("no numbers per point") << "BEGIN_POLYGON 0 0 0\n" + ring + "END_POLYGON" << "";
		QTest::newRow("too few numbers for a texture") << "BEGIN_POLYGON 2 65535 2\n" + ring + "END_POLYGON" << "";
		const char * names[] = { "facade", "forest", "polygon", "autogen", "line", "string", "autogen block" };
		for (int type = 0; type < 7; ++type)
		{
			const QString begin = QString("BEGIN_POLYGON %1 1 2\n").arg(type), curved = QString("BEGIN_POLYGON %1 1 4\n").arg(type), good = begin + ring + "END_POLYGON\n";
			QTest::addRow("%s without a ring", names[type]) << begin + "END_POLYGON" << "";
			QTest::addRow("%s with an empty ring", names[type]) << begin + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s with an empty ring of curves", names[type]) << curved + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s with an empty second ring", names[type]) << begin + ring + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << good;
			const QString one = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\n", at = "POLYGON_POINT -70.99 41.1 -70.99 41.1\n";
			QTest::addRow("%s with one point", names[type]) << begin + one + "END_POLYGON" << "";
			QTest::addRow("%s with a second ring of one point", names[type]) << begin + ring + one + "END_POLYGON" << good;
			QTest::addRow("%s with a first ring of one point", names[type]) << begin + one + ring + "END_POLYGON" << good;
			if (type != 1 && type != 3 && type != 6)					// these have no curves
				QTest::addRow("%s of curves with all points at one place", names[type]) << curved + "BEGIN_WINDING\n" + at + at + at + "END_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s, then ends", names[type]) << good + "END_WINDING\nEND_POLYGON" << good;
			QTest::addRow("%s, then a ring", names[type]) << good + ring << good;
			QTest::addRow("%s, then points", names[type]) << good + points + "END_WINDING" << good;
			QTest::addRow("%s without its end", names[type]) << begin + ring + good << good + good;
			QTest::addRow("%s without any end", names[type]) << begin + "BEGIN_WINDING\n" + points << good;
		}
	}
	void dsfTextWrongOrder()
	{
		QFETCH(QString, lines);
		QFETCH(QString, same);
		const vector<string> found = ThingsInLines(lines.toStdString()), expect = ThingsInLines(same.toStdString());
		QVERIFY(!expect.empty());
		QCOMPARE(found, expect);
	}
	// Older versions of WED have imported such rings, and saved them. WED_Repair takes them out when the document is opened.
	void ringsWithoutPoints_data()
	{
		QTest::addColumn<QString>("begin");
		QTest::addColumn<int>("points");
		const char * names[] = { "facade", "forest", "polygon", "autogen", "line", "string", "autogen block" };
		for (int points : { 0, 1 })
		{
			for (int type = 0; type < 7; ++type) QTest::addRow("%s, %d", names[type], points) << QString("%1 1 2").arg(type) << points;
			QTest::addRow("facade with walls, %d", points) << "0 1 3" << points;
			QTest::addRow("forest of lines, %d", points) << "1 256 2" << points;
			QTest::addRow("forest of points, %d", points) << "1 512 2" << points;
			QTest::addRow("orthophoto, %d", points) << "2 65535 4" << points;
		}
	}
	void ringsWithoutPoints()											// validated, saved, opened, drawn, validated, saved
	{
		QFETCH(QString, begin);
		QFETCH(int, points);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		const int depth = begin.right(1).toInt();
		const QString more = QString(" 0").repeated(depth - 2) + "\n";
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, ("BEGIN_POLYGON " + begin + "\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1" + more + "POLYGON_POINT -70.98 41.1" + more + "POLYGON_POINT -70.98 41.2" + more + "END_WINDING\nEND_POLYGON").toStdString());
		QVERIFY(in);
		auto ring_in = [](WED_Thing * t) { return dynamic_cast<WED_Thing *>(FindKind<WED_GISChain>(t)); };
		WED_Thing * ring = ring_in(in);
		QVERIFY(ring && ring->CountChildren() == 3);
		ring->StartOperation("Delete points");
		while (ring->CountChildren() > points)
		{
			WED_Thing * node = ring->GetNthChild(ring->CountChildren() - 1);
			node->SetParent(nullptr, 0);
			node->Delete();
		}
		ring->CommitOperation();
		for (int on : { wet_xplane_1200, wet_gateway })
		{
			gExportTarget = WED_Export_Target(on);
			validation_error_vector problems;
			WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems);
			QVERIFY(std::any_of(problems.begin(), problems.end(), [&](const validation_error_t& p) { return p.err_code == err_gis_poly_linear_feature_at_least_two_points && p.bad_objects == vector<WED_Thing *>{ ring }; }));
		}
		QVERIFY(doc.d->Save());
		CloseAll();
		sAlerts.clear();
		Open(doc);
		QVERIFY(doc.d && doc.Find("import"));
		QVERIFY(!FindKind<WED_GISChain>(WED_GetWorld(doc.d)) && !FindKind<WED_GISPolygon>(WED_GetWorld(doc.d)) && FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)));
		QVERIFY(sAlerts.size() == 1 && sAlerts[0].contains("corrupt contents"));
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-71, 41, -70.9, 41.3);
		doc.w->UpdateNow();
		WED_ValidateApt(doc.d, nullptr, nullptr, true);
		QVERIFY(doc.d->Save());
	}

	void dsfTextInOrder_data()
	{
		QTest::addColumn<bool>("binary");
		QTest::newRow("text") << false;
		QTest::newRow("binary") << true;
	}
	void dsfTextInOrder()												// a good file comes in as it did before 2026-12-28
	{
		QFETCH(bool, binary);
		const string lines =
			"BEGIN_POLYGON 0 12 2\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT -70.8 41.1\nPOLYGON_POINT -70.8 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 0 13 3\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1 5\nPOLYGON_POINT -70.8 41.1 0\nPOLYGON_POINT -70.8 41.2 39\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 0 14 5\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 255 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nPOLYGON_POINT -70.6 41.2\nEND_WINDING\n"
				"BEGIN_WINDING\nPOLYGON_POINT -70.63 41.12\nPOLYGON_POINT -70.62 41.13\nPOLYGON_POINT -70.62 41.12\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 256 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 639 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 90 4\nBEGIN_WINDING\nPOLYGON_POINT -70.5 41.1 -70.5 41.1\nPOLYGON_POINT -70.4 41.1 -70.4 41.15\nPOLYGON_POINT -70.4 41.2 -70.4 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 65535 4\nBEGIN_WINDING\nPOLYGON_POINT -70.5 41.1 0 0\nPOLYGON_POINT -70.4 41.1 1 0\nPOLYGON_POINT -70.4 41.2 1 1\nPOLYGON_POINT -70.5 41.2 0 1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 3 1025 2\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.1\nPOLYGON_POINT -70.2 41.1\nEND_WINDING\nBEGIN_WINDING\nPOLYGON_POINT -70.2 41.1\nPOLYGON_POINT -70.2 41.2\nPOLYGON_POINT -70.3 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 4 1 2\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.3\nPOLYGON_POINT -70.2 41.3\nPOLYGON_POINT -70.2 41.4\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 5 7 4\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.5 -70.3 41.5\nPOLYGON_POINT -70.2 41.5 -70.2 41.55\nPOLYGON_POINT -70.2 41.6 -70.2 41.6\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_SEGMENT 0 1 1 -70.9 41.5 0\nSHAPE_POINT -70.8 41.5 0\nSHAPE_POINT -70.7 41.55 1\nEND_SEGMENT 2 -70.6 41.5 0\nBEGIN_SEGMENT 0 1 2 -70.6 41.5 0\nEND_SEGMENT 3 -70.5 41.5 1\n";
		const vector<string> expect = {
			"WED_Group 'import'",
			"WED_Group 'Facades'",
			"WED_FacadePlacement 'a.fac' height 12",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 0",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 wall 0",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 0",
			"WED_FacadePlacement 'a.fac' height 13 walls",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 5",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 wall 0",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 39",
			"WED_FacadePlacement 'a.fac' height 14 walls",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 1",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 lo -70.800 41.050 hi -70.800 41.150 wall 2",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 3",
			"WED_Group 'Forests'",
			"WED_ForestPlacement 'a.for' fill 0 density 1.00",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.600 41.200",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.630 41.120",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.620 41.130",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.620 41.120",
			"WED_ForestPlacement 'a.for' fill 1 density 0.00",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_ForestPlacement 'a.for' fill 2 density 0.50",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_Group 'Lines'",
			"WED_LinePlacement 'a.lin'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.300 41.300",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.200 41.300",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.200 41.400",
			"WED_Group 'Strings'",
			"WED_StringPlacement 'a.str'",
			"WED_SimpleBezierBoundaryNode 'Point 0/0' at -70.300 41.500",
			"WED_SimpleBezierBoundaryNode 'Point 0/1' at -70.200 41.500 lo -70.200 41.450 hi -70.200 41.550",
			"WED_SimpleBezierBoundaryNode 'Point 0/2' at -70.200 41.600",
			"WED_Group 'Autogen'",
			"WED_AutogenPlacement 'a.ags'",
			"WED_Ring 'Ring'",
			"WED_AutogenNode 'Point 0/0' at -70.300 41.100",
			"WED_AutogenNode 'Point 0/0' at -70.200 41.100",
			"WED_AutogenNode 'Point 0/1' at -70.200 41.200",
			"WED_Group 'Orthophotos'",
			"WED_DrapedOrthophoto 'a.pol'",
			"WED_Ring 'Ring'",
			"WED_TextureNode 'Point 0/0' at -70.500 41.100 uv 0.000 0.000",
			"WED_TextureNode 'Point 0/1' at -70.400 41.100 uv 1.000 0.000",
			"WED_TextureNode 'Point 0/2' at -70.400 41.200 uv 1.000 1.000",
			"WED_TextureNode 'Point 0/3' at -70.500 41.200 uv 0.000 1.000",
			"WED_Group 'Draped Polygons'",
			"WED_PolygonPlacement 'a.pol'",
			"WED_Ring 'Ring'",
			"WED_SimpleBezierBoundaryNode 'Point 0/0' at -70.500 41.100",
			"WED_SimpleBezierBoundaryNode 'Point 0/1' at -70.400 41.100 lo -70.400 41.050 hi -70.400 41.150",
			"WED_SimpleBezierBoundaryNode 'Point 0/2' at -70.400 41.200",
			"WED_Group 'Roads'",
			"WED_RoadNode '1' at -70.900 41.500",
			"WED_RoadNode '2' at -70.600 41.500",
			"WED_RoadEdge 'unnamed entity' type 1 levels 0 0 end -70.667 41.533",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.800 41.500 hi -70.733 41.533",
			"WED_RoadNode '3' at -70.500 41.500",
			"WED_RoadEdge 'unnamed entity' type 1 levels 0 1",
			"WED_Group 'Objects'",
			"WED_ObjPlacement 'one.obj' at -70.995 41.002",
		};
		vector<string> found = ThingsInLines(lines, binary), sorted = expect;
		if (binary)														// it has another order
		{
			std::sort(found.begin(), found.end());
			std::sort(sorted.begin(), sorted.end());
		}
		if (found != sorted) for (auto& thing : found) printf("\t\t\t\"%s\",\n", thing.c_str());
		QCOMPARE(found, sorted);
	}

	void dsfUnknownNumbers_data()										// they had no name in the file, and Save crashed. Known ones stay.
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<int>("number");
		const QString points = "POLYGON_POINT -70.99 41.1%1\nPOLYGON_POINT -70.98 41.1%1\nPOLYGON_POINT -70.98 41.2%1\nEND_WINDING\nEND_POLYGON";
		for (auto& [param, fill] : { pair(255, 0), pair(511, 1), pair(767, 2), pair(768, 0), pair(1000, 0), pair(65535, 0) })
			QTest::addRow("forest %d", param) << QString("BEGIN_POLYGON 1 %1 2\nBEGIN_WINDING\n").arg(param) + points.arg("") << fill;
		for (auto& [text, wall] : { pair("0", 0), pair("39", 39), pair("39.9", 39), pair("-0.5", 0), pair("40", 0), pair("-1", 0), pair("-5", 0), pair("2000000000", 0), pair("1e300", 0), pair("-1e300", 0), pair("nan", 0) })
		{
			QTest::addRow("wall %s", text) << "BEGIN_POLYGON 0 10 3\nBEGIN_WINDING\n" + points.arg(QString(" ") + text) << wall;
			QTest::addRow("wall %s, curves", text) << "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n" + points.arg(QString(" ") + text + " -70.95 41.15") << wall;
		}
	}
	void dsfUnknownNumbers()
	{
		QFETCH(QString, lines);
		QFETCH(int, number);
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, lines.toStdString());
		QVERIFY(in);
		WED_ForestPlacement * forest = FindKind<WED_ForestPlacement>(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(!forest != !facade);
		if (forest) QCOMPARE(forest->GetFillMode(), number);
		if (facade)
		{
			QVERIFY(facade->HasCustomWalls());
			QCOMPARE(facade->GetNthChild(0)->CountChildren(), 3);
			for (int n = 0; n < 3; ++n) QCOMPARE(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType(), number);
		}
		QVERIFY(doc.d->Save());
		QFile file(QString::fromStdString(doc.File()));
		QVERIFY(file.open(QIODevice::ReadOnly));
		QVERIFY(file.readAll().trimmed().endsWith("</doc>"));
	}

	void dsfBadNumbers_data()											// the item is left out and counted once, the rest comes in
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("same");								// a text that gives the same
		QTest::addColumn<QString>("told");
		const QString ring = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\n";
		struct { const char * name; QString lines; const char * good; const char * told; } kinds[] = {
			{ "object, longitude", "OBJECT 0 %1 41.1 90", "-70.99", "1 object" },
			{ "object, latitude", "OBJECT 0 -70.99 %1 90", "41.1", "1 object" },
			{ "object, heading", "OBJECT 0 -70.99 41.1 %1", "90", "1 object" },
			{ "object, MSL", "OBJECT_MSL 0 -70.99 41.1 %1 90", "5", "1 object" },
			{ "object, AGL", "OBJECT_AGL 0 -70.99 41.1 %1 90", "5", "1 object" },
			{ "forest, longitude", "BEGIN_POLYGON 1 255 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT %1 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON", "-70.99", "1 polygon" },
			{ "facade, latitude", "BEGIN_POLYGON 0 10 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 %1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON", "41.1", "1 polygon" },
			{ "facade, handle", "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 1 -70.99 41.1\nPOLYGON_POINT -70.98 41.1 1 %1 41.12\nPOLYGON_POINT -70.98 41.2 1 -70.98 41.2\nEND_WINDING\nEND_POLYGON", "-70.97", "1 polygon" },
			{ "line, last point", "BEGIN_POLYGON 4 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 %1\nEND_WINDING\nEND_POLYGON", "41.2", "1 polygon" },
			{ "string, handle", "BEGIN_POLYGON 5 5 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 %1\nPOLYGON_POINT -70.98 41.1 -70.98 41.1\nEND_WINDING\nEND_POLYGON", "41.12", "1 polygon" },
			{ "autogen, second piece", "BEGIN_POLYGON 3 768 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.98 41.2\nPOLYGON_POINT %1 41.1\nEND_WINDING\nEND_POLYGON", "-70.99", "1 polygon" },
			{ "polygon, handle", "BEGIN_POLYGON 2 90 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 41.1\nPOLYGON_POINT -70.98 41.1 -70.97 %1\nPOLYGON_POINT -70.98 41.2 -70.98 41.2\nEND_WINDING\nEND_POLYGON", "41.12", "1 polygon" },
			{ "texture", "BEGIN_POLYGON 2 65535 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 0 0\nPOLYGON_POINT -70.98 41.1 %1 0\nPOLYGON_POINT -70.98 41.2 1 1\nPOLYGON_POINT -70.99 41.2 0 1\nEND_WINDING\nEND_POLYGON", "1", "1 polygon" },
			{ "texture, handle", "BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 41.1 0 0 0 0\nPOLYGON_POINT -70.98 41.1 -70.98 41.1 1 0 1 %1\nPOLYGON_POINT -70.98 41.2 -70.98 41.2 1 1 1 1\nPOLYGON_POINT -70.99 41.2 -70.99 41.2 0 1 0 1\nEND_WINDING\nEND_POLYGON", "0", "1 polygon" },
			{ "road, longitude", "BEGIN_SEGMENT 0 0 1 %1 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0", "-70.99", "1 road" },
			{ "road, shape point", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nSHAPE_POINT -70.985 %1 0\nEND_SEGMENT 2 -70.98 41.1 0", "41.1", "1 road" },
			{ "road, shape point's level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nSHAPE_POINT -70.985 41.11 %1\nEND_SEGMENT 2 -70.98 41.1 0", "0", "1 road" },
			{ "road, end", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 %1 0", "41.1", "1 road" },
			{ "road, first level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 %1\nEND_SEGMENT 2 -70.98 41.1 0", "3", "1 road" },
			{ "road, last level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 %1", "-2", "1 road" },
			{ "road, first node", "BEGIN_SEGMENT 0 0 %1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0", "4294967295", "1 road" },
			{ "road, last node", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT %1 -70.98 41.1 0", "2", "1 road" },
			{ "exclusion zone", "PROPERTY sim/exclude_obj -70.99/%1/-70.98/41.2", "41.1", "1 exclusion zone" },
			{ "exclusion polygon", "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2/-70.99/41.1/%1/41.1/-70.98/41.2", "-70.98", "1 exclusion zone" },
		};
		for (auto& k : kinds)
		{
			QTest::addRow("%s, good", k.name) << k.lines.arg(k.good) << k.lines.arg(k.good) + "\n" << "";
			for (const char * bad : { "nan", "inf", "1e10", "-1e300", "abc" }) QTest::addRow("%s %s", k.name, bad) << k.lines.arg(bad) << "" << k.told;
		}
		const QString begin = "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\n", end = "END_SEGMENT 2 -70.98 41.1 0\n", type = "BEGIN_SEGMENT 0 %1 1 -70.99 41.1 0\n" + end;
		QTest::newRow("subtype 0") << type.arg(0) << type.arg(0) << "";
		QTest::newRow("subtype 255") << type.arg(255) << type.arg(255) << "";
		QTest::newRow("subtype 256") << type.arg(256) << "" << "1 road";						// the export to a DSF hit an assert
		QTest::newRow("subtype -2^31") << type.arg("-2147483648") << "" << "1 road";			// Save never ended
		QTest::newRow("subtype -1") << type.arg(-1) << "" << "1 road";
		QTest::newRow("height 5000000") << "OBJECT_MSL 0 -70.9 41.1 5000000 0" << "" << "1 object";		// Save wrote 289&.00
		QTest::newRow("on the edge") << "OBJECT 0 180 -90 360\nOBJECT 0 -180 90 -360\nOBJECT_MSL 0 -70.9 41.1 -430.5 0" << "OBJECT 0 180 -90 360\nOBJECT 0 -180 90 -360\nOBJECT_MSL 0 -70.9 41.1 -430.5 0" << "";
		QTest::newRow("over the edge") << "OBJECT 0 180.1 0 0\nOBJECT 0 0 -90.1 0\nOBJECT 0 0 0 1000001" << "" << "3 objects";
		// Lines with too few or too many numbers
		QTest::newRow("no numbers") << "OBJECT\nOBJECT_MSL\nOBJECT_AGL" << "" << "3 objects";
		QTest::newRow("no heading") << "OBJECT 0 -70.99 41.1" << "" << "1 object";
		QTest::newRow("no type") << "OBJECT_MSL x -70.99 41.1 5 90" << "" << "1 object";
		QTest::newRow("begin of a polygon") << "BEGIN_POLYGON 1 x 2\n" + ring + "END_POLYGON" << "" << "1 polygon";
		QTest::newRow("only the begin of a polygon") << "BEGIN_POLYGON" << "" << "1 polygon";
		QTest::newRow("point with one number") << "BEGIN_POLYGON 1 255 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.99\nEND_WINDING\nEND_POLYGON" << "" << "1 polygon";
		QTest::newRow("points with too many numbers") << "BEGIN_POLYGON 0 9 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 3\nPOLYGON_POINT -70.98 41.1 3\nPOLYGON_POINT -70.98 41.2 3\nEND_WINDING\nEND_POLYGON" << "" << "1 polygon";
		QTest::newRow("points outside") << "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON\nPOLYGON_POINT x\nSHAPE_POINT" << "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON" << "2 points";
		QTest::newRow("begin of a road") << "BEGIN_SEGMENT 0 0 1 -70.99 41.1\n" + end << "" << "1 road";
		QTest::newRow("end of a road") << begin + "END_SEGMENT 2" << "" << "1 road";
		QTest::newRow("end of a road, then another") << begin + "END_SEGMENT\n" + begin + end << begin + end << "1 road";
		QTest::newRow("shape point") << begin + "SHAPE_POINT -70.985\n" + end << "" << "1 road";
		QTest::newRow("three faults in a road") << "BEGIN_SEGMENT 0 0 nan nan 41.1 0\nSHAPE_POINT -70.985\nEND_SEGMENT" << "" << "1 road";
		QTest::newRow("end of a curved road") << "BEGIN_SEGMENT_CURVED 0 0 1 -70.99 41.1 0 -70.99 41.1 0\nEND_SEGMENT_CURVED 2 -70.98 41.1 0 -70.98 41.1 0" << "" << "1 road";		// nothing writes them
		QTest::newRow("exclusion zone with three numbers") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98" << "" << "1 exclusion zone";
		QTest::newRow("exclusion polygon with two points") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2/-70.99/41.1/-70.98/41.2" << "" << "1 exclusion zone";
		const QString zone = "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2", area = zone + "/-70.99/41.1/-70.98/41.1/-70.98/41.2";
		for (const char * behind : { " x", " comment", "x", "comment", "/", " 5 6" })
		{
			QTest::addRow("exclusion zone, then '%s'", behind) << zone + behind << zone << "";
			QTest::addRow("exclusion polygon, then '%s'", behind) << area + behind << area << "";
		}
		QTest::newRow("exclusion zone, then blanks") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2        # here" << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2" << "";
		// Not our business
		QTest::newRow("other lines") << "# OBJECT\nHELLO 1\nOBJECTS\nFILTER\nPATCH_VERTEX 1\nBEGIN_PATCH\nBEGIN_PRIMITIVE\nRASTER_DATA\nDIVISIONS\n\nPROPERTY" << "" << "";
	}
	void dsfBadNumbers()												// what comes in can be saved and opened again
	{
		QFETCH(QString, lines);
		QFETCH(QString, same);
		QFETCH(QString, told);
		const vector<string> expect = ThingsInLines(same.toStdString());
		QVERIFY(!expect.empty());
		Doc doc = NewDoc();
		DSF_LeftOut left_out;
		WED_Thing * in = ImportLines(doc, lines.toStdString(), false, &left_out);
		QVERIFY(in);
		vector<string> found, again;
		AddThings(in, found);
		QVERIFY(doc.d->Save() && doc.d->Save());						// twice, so the backup has it too
		QVERIFY(sAlerts.isEmpty());
		CloseAll();
		Open(doc);
		QVERIFY(doc.d && sAlerts.isEmpty());
		QVERIFY(in = doc.Find("import"));
		AddThings(in, again);
		QCOMPARE(again, found);
		QCOMPARE(found, expect);
		QCOMPARE(left_out.Text(), told.isEmpty() ? string() : "Some items could not be imported: " + told.toStdString() + ".\nWED_Log.txt has the details.");
	}

	void dsfHeadings_data()
	{
		QTest::addColumn<QString>("in");
		QTest::addColumn<double>("out");
		for (auto [in, out] : { std::pair("0", 0.0), { "90.5", 90.5 }, { "360", 360.0 }, { "360.5", 0.5 }, { "-90", 270.0 }, { "-360", 0.0 }, { "725", 5.0 }, { "-1000000", 80.0 } }) QTest::newRow(in) << in << out;
	}
	void dsfHeadings()
	{
		QFETCH(QString, in);
		QFETCH(double, out);
		Doc doc = NewDoc();
		DSF_LeftOut left_out;
		WED_Thing * group = ImportLines(doc, "OBJECT 0 -70.99 41.1 " + in.toStdString(), false, &left_out);
		QVERIFY(group);
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(group, back_inserter(objects));
		QCOMPARE(int(objects.size()), 2);
		QCOMPARE(objects[0]->WED_GISPoint_Heading::GetHeading(), out);
		QCOMPARE(left_out.Text(), string());
	}

	void dsfLogHasThePlace_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("line");
		const QString ring = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON";
		const QString begin = "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\n", end = "END_SEGMENT 2 -70.98 41.1 0";
		// The first of these lines is number 15
		QTest::newRow("object") << "OBJECT 7 -70.99 41.1 0" << "Object of undefined type 7 skipped at -70.990000 41.100000, line 15";
		QTest::newRow("object, no place") << "OBJECT 7 nan 41.1 0" << "Object of undefined type 7 skipped, line 15";
		QTest::newRow("polygon") << "BEGIN_POLYGON 77 0 2\n" + ring << "Polygon of undefined type 77 skipped at -70.990000 41.100000, line 15";
		QTest::newRow("polygon, no place") << "BEGIN_POLYGON 77 0 2\nBEGIN_WINDING\nPOLYGON_POINT nan nan" << "Polygon of undefined type 77 skipped, line 15";
		QTest::newRow("polygon without points") << "BEGIN_POLYGON 77 0 2\nEND_POLYGON" << "Polygon of undefined type 77 skipped, line 15, it has no points";
		QTest::newRow("polygon without a ring") << "BEGIN_POLYGON 1 255 2\nEND_POLYGON" << "Polygon a.for skipped, line 15, it has no ring of two points or more";
		QTest::newRow("textured polygon") << "BEGIN_POLYGON 2 65535 2\n" + ring << "Textured polygon without texture coordinates skipped at -70.990000 41.100000, line 15";
		QTest::newRow("polygon, bad number") << "BEGIN_POLYGON 1 255 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT nan 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON" << "Polygon a.for with a bad number skipped, line 18";
		QTest::newRow("polygon, bad texture") << "BEGIN_POLYGON 2 65535 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 1e9 0\nEND_WINDING\nEND_POLYGON" << "Polygon a.pol with a bad number skipped at -70.990000 41.100000, line 17";
		QTest::newRow("polygon, bad line") << "BEGIN_POLYGON 1 255 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99\nEND_WINDING\nEND_POLYGON" << "Polygon a.for with a bad number skipped, line 17";
		QTest::newRow("ring of one point") << "BEGIN_POLYGON 1 255 2\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1\nEND_WINDING\n" + ring << "Ring with only one point skipped at -70.900000 41.100000, polygon a.for, line 15";
		QTest::newRow("points outside of a ring") << "BEGIN_POLYGON 1 255 2\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT -70.9 41.2\n" + ring << "2 points outside of a ring skipped, the first at -70.900000 41.100000, line 16";
		QTest::newRow("points outside of a polygon") << "BEGIN_POLYGON 1 255 2\n" + ring + "\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT nan 41.2" << "2 points outside of a polygon skipped, the first at -70.900000 41.100000, line 22";
		QTest::newRow("points outside of a road") << begin + end + "\nSHAPE_POINT -70.9 41.1 0\nSHAPE_POINT -70.9 41.2 0" << "2 points outside of a road skipped, the first at -70.900000 41.100000, line 17";
		QTest::newRow("unknown fill") << "BEGIN_POLYGON 1 1023 2\n" + ring << "Forest a.for with unknown fill mode 3 at -70.990000 41.100000, line 15, becomes an area";
		QTest::newRow("unknown wall") << "BEGIN_POLYGON 0 9 3\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 99\nPOLYGON_POINT -70.98 41.1 0\nPOLYGON_POINT -70.98 41.2 0\nEND_WINDING\nEND_POLYGON" << "Facade a.fac with an unknown wall at -70.990000 41.100000, line 15, gets the first one there";
		QTest::newRow("road") << "BEGIN_SEGMENT 7 0 1 -70.99 41.1 0\n" + end << "Road of undefined type 7 skipped at -70.990000 41.100000, line 15";
		QTest::newRow("road, bad start") << "BEGIN_SEGMENT 0 0 1 nan 41.1 0\n" + end << "Road test/roads.net with a bad number skipped, line 15";
		QTest::newRow("road, bad shape point") << begin + "SHAPE_POINT -70.985 nan 0\nSHAPE_POINT nan 41.1 0\n" + end << "Road test/roads.net with a bad number skipped at -70.990000 41.100000, line 16";
		QTest::newRow("road, bad end") << begin + "END_SEGMENT 2 -70.98 41.1 1e9" << "Road test/roads.net with a bad number skipped at -70.990000 41.100000, line 16";
		QTest::newRow("road without an end") << "BEGIN_SEGMENT 0 0 1 nan 41.1 0" << "Road test/roads.net without an end skipped, line 15";
		QTest::newRow("road without its start") << "END_SEGMENT 2 nan 41.1 0" << "Road without its start skipped, line 15";
		QTest::newRow("exclusion zone") << "\nPROPERTY sim/exclude_fac -70.99/nan/-70.98/41.2" << "Exclusion zone for Facades that can't be right skipped, line 16: -70.99/nan/-70.98/41.2";
		QTest::newRow("bad number") << "OBJECT 0 -70.99 41.1 1e9" << "Object one.obj with a bad number skipped at -70.990000 41.100000, line 15";
		QTest::newRow("bad place") << "OBJECT 0 nan nan 0" << "Object one.obj with a bad number skipped, line 15";
		QTest::newRow("bad line") << "OBJECT 0 -70.99 41.1" << "Line 15 can't be read: OBJECT 0 -70.99 41.1";
	}
	void dsfLogHasThePlace()
	{
		QFETCH(QString, lines);
		QFETCH(QString, line);
		const QTemporaryDir dir;
		const string path = dir.filePath("log.txt").toStdString();
		Doc doc = NewDoc();
		{
			FILE * log = fopen(path.c_str(), "w");
			QVERIFY(log);
			auto back = qScopeGuard([before = gLogFile, log] { gLogFile = before; fclose(log); });
			gLogFile = log;
			QVERIFY(ImportLines(doc, lines.toStdString()));
		}
		const QString log = QString::fromUtf8(ReadAll(path)).remove('\r');
		QVERIFY2(log.contains("E/DSFi " + line + "\n") && log.count("E/DSFi") <= 2, qPrintable(log));
		static const QRegularExpression no_place("(at|near|first) \\S*nan");
		QVERIFY2(!log.contains(no_place), qPrintable(log));
	}

	void dsfRoadWithCurves()											// before its last side. The end was read before it was there.
	{
		const vector<string> found = ThingsInLines("BEGIN_SEGMENT 0 3 1 -70.9 41.5 1\nSHAPE_POINT -70.85 41.55 1\nSHAPE_POINT -70.8 41.5 0\nSHAPE_POINT -70.77 41.45 1\nSHAPE_POINT -70.73 41.45 1\nSHAPE_POINT -70.7 41.5 0\nEND_SEGMENT 2 -70.6 41.5 2");
		QCOMPARE(found, vector<string>({
			"WED_Group 'import'",
			"WED_Group 'Roads'",
			"WED_RoadNode '1' at -70.900 41.500",
			"WED_RoadNode '2' at -70.600 41.500",
			"WED_RoadEdge 'unnamed entity' type 3 levels 1 2 start -70.867 41.533",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.800 41.500 lo -70.833 41.533 hi -70.770 41.450",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.700 41.500 lo -70.730 41.450",
			"WED_Group 'Objects'",
			"WED_ObjPlacement 'one.obj' at -70.995 41.002",
		}));
	}

	void dsfShortNames()												// GetObj looks at the third character from the end
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "OBJECT_DEF o\nOBJECT_DEF ob\nOBJECT 1 -70.99 41.1 0\nOBJECT 2 -70.98 41.1 0");
		QVERIFY(in);
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(in, back_inserter(objects));
		QCOMPARE(int(objects.size()), 3);
		const XObj8 * obj = nullptr;
		for (const char * name : { "", "o", "ob", "obj" }) QVERIFY(!WED_GetResourceMgr(doc.d)->GetObj(name, obj));
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-71, 41, -70.9, 41.3);
		doc.w->UpdateNow();
		QVERIFY(doc.d->Save());
	}

	void dsfDoubledPointsTakeTheFirst()									// if points at the same place have different walls or texture coordinates
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.9 41.1 4 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.75 41.1\nPOLYGON_POINT -70.8 41.1 5 -70.8 41.1\nPOLYGON_POINT -70.8 41.1 6 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\n"
			"END_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.7 41.1 -70.7 41.1 0 0 0 0\nPOLYGON_POINT -70.6 41.1 -70.6 41.1 1 0 1 0\nPOLYGON_POINT -70.6 41.1 -70.6 41.1 2 0 1 0\nPOLYGON_POINT -70.6 41.2 -70.6 41.2 1 1 1 1\nPOLYGON_POINT -70.7 41.2 -70.7 41.2 0 1 0 1\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(facade && facade->GetNthChild(0)->CountChildren() == 3);
		vector<int> walls;
		for (int n = 0; n < 3; ++n) walls.push_back(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType());
		QCOMPARE(walls, vector<int>({ 1, 2, 3 }));
		WED_DrapedOrthophoto * ortho = FindKind<WED_DrapedOrthophoto>(in);
		QVERIFY(ortho && ortho->GetNthChild(0)->CountChildren() == 4);
		Bbox2 used;														// of the texture. Its corners get their coordinates from this.
		ortho->GetSubTexture(used);
		QCOMPARE(QString("%1 %2 %3 %4").arg(used.xmin()).arg(used.ymin()).arg(used.xmax()).arg(used.ymax()), QString("0 0 1 1"));
	}

	// Two points of a polygon with curves can be at the same place, and different ones can have the same wall or texture coordinates.
	// Walls and texture coordinates stay with their points. Until 2026-12-28 they went by their own values, see "Before".
	void dsfTextDoubledWalls()
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.75 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(facade && facade->GetNthChild(0)->CountChildren() == 3);
		vector<int> walls;
		for (int n = 0; n < 3; ++n) walls.push_back(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType());
		QCOMPARE(walls, vector<int>({ 1, 2, 3 }));						// Before: 1, 1, 2
		const auto split = dynamic_cast<IGISPoint_Bezier *>(facade->GetNthChild(0)->GetNthChild(1));	// it had three lines
		Point2 lo, hi;
		QVERIFY(split->IsSplit() && split->GetControlHandleLo(gis_Geo, lo) && split->GetControlHandleHi(gis_Geo, hi));
		QVERIFY(fabs(lo.x() + 70.85) < 1e-9 && fabs(lo.y() - 41.1) < 1e-9 && fabs(hi.x() + 70.8) < 1e-9 && fabs(hi.y() - 41.15) < 1e-9);
	}

	void dsfTextDoubledTextures()
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 -70.9 41.1 0 0 0 0\nPOLYGON_POINT -70.8 41.1 -70.8 41.1 1 0 1 0\nPOLYGON_POINT -70.8 41.2 -70.8 41.2 1 0 1 0\nPOLYGON_POINT -70.9 41.2 -70.9 41.2 0 1 0 1\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_DrapedOrthophoto * ortho = FindKind<WED_DrapedOrthophoto>(in);
		QVERIFY(ortho && ortho->GetNthChild(0)->CountChildren() == 4);
		QStringList at;
		for (int n = 0; n < 4; ++n)
		{
			Point2 p;
			dynamic_cast<IGISPoint *>(ortho->GetNthChild(0)->GetNthChild(n))->GetLocation(gis_UV, p);
			at << QString("%1 %2").arg(p.x(), 0, 'g', 17).arg(p.y(), 0, 'g', 17);
		}
		Bbox2 used;														// of the texture
		ortho->GetSubTexture(used);
		at << QString("%1 %2 %3 %4").arg(used.xmin(), 0, 'g', 17).arg(used.ymin(), 0, 'g', 17).arg(used.xmax(), 0, 'g', 17).arg(used.ymax(), 0, 'g', 17);
		// WED_DrapedOrthophoto::Redrape spreads what all of them cover over the four corners
		QCOMPARE(at.join(", "), QString("0 0, 1 0, 1 1, 0 1, 0 0 1 1"));
	}

	void dsfRoadFromShapePoint()										// in a binary DSF: its first point has no number of a node
	{
		const QTemporaryDir dir;
		const string txt = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("in.dsf").toStdString();
		QFile file(QString::fromStdString(txt));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nNETWORK_DEF test/roads.net\n"
			"BEGIN_SEGMENT 0 0 0 -70.9 41.1 0\nEND_SEGMENT 2 -70.8 41.1 0\n");
		file.close();
		QVERIFY(Text2DSF(txt.c_str(), dsf.c_str()));
		Doc doc = NewDoc();
		WED_Thing * wrl = WED_GetWorld(doc.d);
		wrl->StartOperation("Import DSF");
		const int result = DSF_Import(dsf.c_str(), wrl);
		wrl->CommitOperation();
		QCOMPARE(result, int(dsf_ErrOK));
		QVERIFY(!FindKind<WED_RoadEdge>(wrl));
	}

	void dsfLeftOutIsTold_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("told");								// empty: nothing
		const QString points = "POLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\n", ring = "BEGIN_WINDING\n" + points + "END_WINDING\n",
			good = "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nSHAPE_POINT -70.985 41 0\nEND_SEGMENT 2 -70.98 41 0\n";
		auto left_out = [](const char * what) { return QString("Some items could not be imported: %1.\n").arg(what); };
		const QString one_forest = "1 forest has an unknown fill. It was imported as an area.\n", one_facade = "1 facade has unknown walls. They were set to Wall 1.\n",
			forest = "BEGIN_POLYGON 1 1000 2\n" + ring + "END_POLYGON\n", one = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 40\nEND_WINDING\n",
			facade = "BEGIN_POLYGON 0 9 3\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 40\nPOLYGON_POINT -70.98 41.1 3\nPOLYGON_POINT -70.98 41.2 -1\nEND_WINDING\nEND_POLYGON\n";
		QTest::newRow("nothing") << good << "";
		QTest::newRow("raster") << good + "RASTER_DEF elevation\nRASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 nowhere.raw" << "";
		QTest::newRow("object") << good + "OBJECT 7 -70.99 41.1 0" << left_out("1 object");
		QTest::newRow("roads") << good + "END_SEGMENT 2 -70.98 41 0\nBEGIN_SEGMENT 5 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nBEGIN_SEGMENT 0 0 1 -70.99 41 0" << left_out("4 roads");
		QTest::newRow("polygons") << "BEGIN_POLYGON 77 0 2\n" + ring + "END_POLYGON\nBEGIN_POLYGON 1 0 2\nEND_POLYGON\nBEGIN_POLYGON 2 65535 2\n" + ring + "END_POLYGON\n" + good << left_out("3 polygons");
		QTest::newRow("points") << good + points + "SHAPE_POINT -70.98 41 0" << left_out("4 points");
		QTest::newRow("points between rings") << "BEGIN_POLYGON 1 255 2\n" + ring + "POLYGON_POINT -70.98 41.2\nEND_POLYGON" << left_out("1 point");
		QTest::newRow("a polygon without its end stays") << "BEGIN_POLYGON 1 255 2\n" + ring + good << "";
		QTest::newRow("one fault: the start of a road") << good + "SHAPE_POINT -70.99 41 0\nSHAPE_POINT -70.985 41 0\nEND_SEGMENT 2 -70.98 41 0" << left_out("1 road");
		QTest::newRow("shape points, then a road") << "SHAPE_POINT -70.98 41 0\n" + good + "END_SEGMENT 2 -70.98 41 0" << left_out("1 road, 1 point");
		QTest::newRow("one fault: the start of a ring") << "BEGIN_POLYGON 1 255 2\n" + points + "END_WINDING\nEND_POLYGON\n" + good << left_out("1 polygon");
		QTest::newRow("rings of one point") << "BEGIN_POLYGON 0 9 3\n" + one + "END_POLYGON\nBEGIN_POLYGON 1 1000 2\n" + QString("BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\nEND_POLYGON\n") << left_out("2 polygons");
		QTest::newRow("holes of one point") << "BEGIN_POLYGON 2 0 2\n" + ring + QString("BEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\n").repeated(2) + "END_POLYGON" << left_out("2 rings");
		QTest::newRow("autogen in pieces, one of one point") << "BEGIN_POLYGON 3 768 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\n" + ring + "END_POLYGON" << "";	// some real files have it
		QTest::newRow("autogen, one point elsewhere") << "BEGIN_POLYGON 3 768 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 ring");
		QTest::newRow("autogen of one point") << "BEGIN_POLYGON 3 768 2\nBEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 polygon");
		QTest::newRow("one tree") << "BEGIN_POLYGON 1 767 2\nBEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 polygon");		// WED_Repair would take it out later
		QTest::newRow("forest") << forest << one_forest;
		QTest::newRow("forests") << forest + forest << "2 forests have an unknown fill. They were imported as areas.\n";
		QTest::newRow("walls") << facade << one_facade;
		QTest::newRow("facades") << facade + facade + facade << "3 facades have unknown walls. They were set to Wall 1.\n";
		QTest::newRow("walls, a forest and an object") << facade + forest + "OBJECT 7 -70.99 41.1 0" << left_out("1 object") + one_forest + one_facade;
	}
	void dsfLeftOutIsTold()												// once for all files, after the command
	{
		QFETCH(QString, lines);
		QFETCH(QString, told);
		const QTemporaryDir dir;
		auto files = qScopeGuard([] { sFilesAnswer.clear(); });
		for (const char * name : { "a.txt", "b.txt" })
		{
			QFile file(dir.filePath(name));
			QVERIFY(file.open(QIODevice::WriteOnly));
			file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nOBJECT_DEF test/a/one.obj\nNETWORK_DEF test/roads.net\n"
				"POLYGON_DEF test/a.fac\nPOLYGON_DEF test/a.for\nPOLYGON_DEF test/a.pol\nPOLYGON_DEF test/a.agb\n");
			if (*name == 'a') file.write(lines.toUtf8() + "\n");
			sFilesAnswer << file.fileName();
		}
		Doc doc = NewDoc();
		QCOMPARE(NewSteps(doc, [&] { WED_DoImportDSF(doc.d); }), QStringList("Import DSF"));
		QCOMPARE(sAlerts, told.isEmpty() ? QStringList() : QStringList(told + "WED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void sceneryLeftOutIsToldOnce()										// each DSF is read once for each airport and once more
	{
		const QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkpath("Earth nav data/+40-080"));
		QFile apt(dir.filePath("Earth nav data/apt.dat")), txt(dir.filePath("in.txt"));
		QVERIFY(apt.open(QIODevice::WriteOnly) && txt.open(QIODevice::WriteOnly));
		const char * ends[] = { "100 45.00 1 0 0.25 0 2 0 09 41.10000000 -070.90000000 0 0 1 0 0 0 27 41.10000000 -070.88000000 0 0 1 0 0 0\n\n",
			"100 45.00 1 0 0.25 0 2 0 09 41.50000000 -070.50000000 0 0 1 0 0 0 27 41.50000000 -070.48000000 0 0 1 0 0 0\n\n" };
		apt.write(QByteArray("I\n1100 Version\n\n1 100 0 0 XTSA A Field\n") + ends[0] + "1 100 0 0 XTSB B Field\n" + ends[1] + "99\n");
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nPROPERTY sim/filter/aptid XTSA\nPROPERTY sim/filter/aptid XTSB\nPROPERTY sim/exclude_obj -70.99/nan/-70.98/41.2\nPOLYGON_DEF test/a.for\n");
		for (int filter : { 0, 1, -1 })
			txt.write("FILTER " + QByteArray::number(filter) + "\nBEGIN_POLYGON 0 1000 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON\n");
		apt.close();
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), dir.filePath("Earth nav data/+40-080/+41-071.dsf").toUtf8()));
		Doc doc = NewDoc();
		auto folder = qScopeGuard([] { sFolderAnswer.clear(); });
		sFolderAnswer = dir.path().toStdString() + "/";
		WED_DoImportScenery(doc.d);
		QCOMPARE(Airports(doc), QStringList({ "XTSA", "XTSB" }));
		QCOMPARE(sAlerts, QStringList("Some items could not be imported: 1 exclusion zone.\n3 forests have an unknown fill. They were imported as areas.\nWED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void importAtOpeningLeftOut()										// a package that has only exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const QDir folder(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "Earth nav data")));
		QVERIFY(folder.mkpath("+40-080"));
		QFile apt(folder.filePath("apt.dat")), txt(folder.filePath("in.txt"));
		QVERIFY(apt.open(QIODevice::WriteOnly) && txt.open(QIODevice::WriteOnly));
		apt.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n100 30.00 1 0 0.25 0 0 0 09 41.1 -71.0 0 0 1 0 0 0 27 41.1 -70.98 0 0 1 0 0 0\n99\n");
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nPOLYGON_DEF test/a.for\n"
			"BEGIN_POLYGON 0 1000 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON\n");
		apt.close();
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), folder.filePath("+40-080/+41-071.dsf").toUtf8()));
		gPackageMgr->Rescan();
		sAnswers = { 1 };
		Open(doc);
		QVERIFY(doc.d && FindKind<WED_ForestPlacement>(WED_GetWorld(doc.d)));
		QCOMPARE(sAlerts, QStringList("1 forest has an unknown fill. It was imported as an area.\nWED_Log.txt has the details."));
	}

	void importRoadsLeftOut_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("told");
		const QString good = "BEGIN_SEGMENT 0 0 1 -70.9 41.1 0\nEND_SEGMENT 2 -70.8 41.1 0\n", bad = "BEGIN_SEGMENT 7 0 1 %1 41.1 0\nEND_SEGMENT 2 %2 41.1 0\n", stray = "BEGIN_SEGMENT 0 0 0 %1 41.1 0\nEND_SEGMENT 2 %2 41.1 0\n";
		QTest::newRow("nothing") << good << "";
		QTest::newRow("undefined type") << good + bad.arg("-70.9", "-70.8") << "Some items could not be imported: 1 road.\nWED_Log.txt has the details.";
		QTest::newRow("undefined type, not in the zone") << good + bad.arg("-70.3", "-70.2") << "";
		QTest::newRow("no start") << good + stray.arg("-70.9", "-70.8") << "Some items could not be imported: 1 road.\nWED_Log.txt has the details.";		// see dsfRoadFromShapePoint
		QTest::newRow("no start, not in the zone") << good + stray.arg("-70.3", "-70.2") << "";
		QTest::newRow("polygon of undefined type") << good + "BEGIN_POLYGON 7 1 2\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT -70.8 41.1\nEND_WINDING\nEND_POLYGON\n" << "";
	}
	void importRoadsLeftOut()											// from the X-Plane folder, in the selected exclusion zone
	{
		QFETCH(QString, lines);
		QFETCH(QString, told);
		OtherFolder other;
		const QDir folder(other.dir.filePath("Global Scenery/X-Plane 12 Global Scenery/Earth nav data"));
		QVERIFY(folder.mkpath("+40-080"));
		QFile txt(folder.filePath("in.txt"));
		QVERIFY(txt.open(QIODevice::WriteOnly));
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nNETWORK_DEF test/roads.net\n" + lines.toUtf8());
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), folder.filePath("+40-080/+41-071.dsf").toUtf8()));
		QVERIFY(gPackageMgr->SetXPlaneFolder(other.dir.path().toStdString()));
		Doc doc = NewDoc();
		QVERIFY(ImportLines(doc, "PROPERTY sim/exclude_net -70.95/41.05/-70.75/41.15"));
		WED_ExclusionZone * zone = FindKind<WED_ExclusionZone>(WED_GetWorld(doc.d));
		QVERIFY(zone);
		string name;
		zone->GetName(name);
		doc.Select(name);
		QVERIFY(WED_CanImportRoads(doc.d));
		QCOMPARE(NewSteps(doc, [&] { WED_DoImportRoads(doc.d); }), QStringList("Import Roads"));
		QVERIFY(FindKind<WED_RoadEdge>(WED_GetWorld(doc.d)));
		QCOMPARE(sAlerts, told.isEmpty() ? QStringList() : QStringList(told));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void gatewayPackLeftOut()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		map<string, string> a = FakeGateway::PackFiles("XGWA", 41), b = FakeGateway::PackFiles("XGWB", 42);
		a["XGWA.txt"] += "OBJECT 9 -70.99 41 0\n";
		b["XGWB.txt"] += "OBJECT 9 -70.99 42 0\nEND_SEGMENT 2 -70.98 42 0\n";
		set<int> groups;
		string error;
		DSF_LeftOut left_out;
		QVERIFY(WED_ImportGatewayPacks(doc.d, { MakePack("XGWA", 95001, FakeGateway::Zip(a)), MakePack("XGWB", 95002, FakeGateway::Zip(b)) }, false, Metadata(), groups, error, nullptr, &left_out));
		QCOMPARE(left_out.Text(), string("Some items could not be imported: 2 objects, 1 road.\nWED_Log.txt has the details."));
		QVERIFY(sAlerts.isEmpty());										// the dialog shows it
#endif
	}

	void dsfTextRasterNotOpened_data()									// WED has no use for the file that the text names
	{
		QTest::addColumn<QString>("line");
		QTest::newRow("no such file") << "RASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("a lot of memory") << "RASTER_DATA version=1 bpp=1 flags=1 width=46340 height=46340 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("more than an int holds") << "RASTER_DATA version=1 bpp=255 flags=1 width=4294967295 height=4294967295 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("a pipe") << "RASTER_DATA version=1 bpp=1 flags=1 width=2 height=2 scale=1.0 offset=0.0 %1";
	}
	void dsfTextRasterNotOpened()
	{
		QFETCH(QString, line);
		const vector<string> expect = ThingsInLines("");
		QVERIFY(!expect.empty());
		// A pipe notices who opens it (Windows) or reads from it
#if IBM
		const QString path = QString("\\\\.\\pipe\\wed_test_%1").arg(QCoreApplication::applicationPid());
		HANDLE pipe = CreateNamedPipeW((const wchar_t *) path.utf16(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 0, 0, 0, nullptr);
		QVERIFY(pipe != INVALID_HANDLE_VALUE);
		std::atomic<bool> opened = false;
		std::thread waits([&] { ConnectNamedPipe(pipe, nullptr); opened = true; DisconnectNamedPipe(pipe); });		// the reader gets an error then
		const vector<string> found = ThingsInLines("RASTER_DEF elevation\n" + (line.contains("%1") ? line.arg(path) : line).toStdString());
		const bool was_opened = opened;
		if (!was_opened) if (FILE * file = fopen(path.toUtf8(), "rb")) fclose(file);		// so that the thread ends
		waits.join();
		CloseHandle(pipe);
		QVERIFY(opened);
#else
		const QTemporaryDir dir;
		const QString path = dir.filePath("pipe");
		QCOMPARE(mkfifo(path.toUtf8(), 0600), 0);
		const int pipe = open(path.toUtf8(), O_RDWR | O_NONBLOCK);
		QVERIFY(pipe >= 0 && write(pipe, "12345678", 8) == 8);
		const vector<string> found = ThingsInLines("RASTER_DEF elevation\n" + (line.contains("%1") ? line.arg(path) : line).toStdString());
		char left[16];
		const bool was_opened = read(pipe, left, sizeof(left)) != 8;
		close(pipe);
#endif
		QVERIFY(!was_opened);
		QCOMPARE(found, expect);
	}

	void gatewayPackWithRaster()										// its file isn't in the pack, and nobody misses it
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		map<string, string> files = FakeGateway::PackFiles("XGWA", 41);
		vector<string> found[2];
		for (auto& things : found)
		{
			Doc doc = NewDoc();
			string error;
			QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
			AddThings(WED_GetWorld(doc.d), things);
			string& txt = files["XGWA.txt"];
			txt.insert(txt.find("OBJECT 0"), "RASTER_DEF elevation\nRASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 XGWA.txt.elevation.raw\n");
		}
		QVERIFY(std::any_of(found[0].begin(), found[0].end(), [](const string& thing) { return thing.find("WED_ObjPlacement") == 0; }));
		QCOMPARE(found[1], found[0]);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void dsfToolRaster_data()											// DSFTool does, wherever it is
	{
		QTest::addColumn<QString>("size");
		QTest::addColumn<int>("bytes");									// in the file, -1 without one
		QTest::addColumn<bool>("works");
		const QString normal = "bpp=2 flags=1 width=30 height=20";
		QTest::newRow("fits") << normal << 1200 << true;
		QTest::newRow("longer file") << normal << 1300 << true;
		QTest::newRow("shorter file") << normal << 1199 << false;
		QTest::newRow("no file") << normal << -1 << false;
		QTest::newRow("2^32 bytes") << "bpp=1 flags=1 width=65536 height=65536" << 1200 << false;		// 0 as an int
		QTest::newRow("2^32 + 1200 bytes") << "bpp=4 flags=1 width=4 height=268435531" << 1200 << false;
		QTest::newRow("2^64 bytes") << "bpp=4 flags=1 width=2147483648 height=2147483648" << 1200 << false;
	}
	void dsfToolRaster()
	{
		QFETCH(QString, size);
		QFETCH(int, bytes);
		QFETCH(bool, works);
		const QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkpath("sub/folder"));
		QByteArray data;
		for (int n = 0; n < bytes; ++n) data += char(n * 7 + n / 256);
		QFile raw(dir.filePath("sub/folder/a b.raw")), file(dir.filePath("in.txt"));
		if (bytes >= 0) QVERIFY(raw.open(QIODevice::WriteOnly) && raw.write(data) == bytes);
		raw.close();
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nRASTER_DEF elevation\nRASTER_DATA version=1 " + size.toUtf8() +
			" scale=1.0 offset=0.0 " + raw.fileName().toUtf8() + "\n");
		file.close();
		string dsf = dir.filePath("out.dsf").toStdString();
		QCOMPARE(Text2DSF(file.fileName().toUtf8(), dsf.c_str()), works);
		if (!works) return;
		char * in[] = { dsf.data() };
		const QString back = dir.filePath("sub/back.txt");
		QVERIFY(DSF2Text(in, 1, back.toUtf8()));
		QFile again(back + ".elevation.raw");
		QVERIFY(again.open(QIODevice::ReadOnly));
		QVERIFY(again.readAll() == data.left(1200));
	}

	void gatewayPackLeavesPackageAlone_data()							// whatever the names in the pack and those of the user's files are
	{
		QTest::addColumn<string>("own");
		QTest::addColumn<string>("icao");
		QTest::addColumn<bool>("fails");
		for (bool fails : { false, true })
			for (auto& [own, icao] : { pair("XGWA", "XGWA"), pair("xgwa", "XGWA"), pair("library", "library"), pair("library", "Library") })
				QTest::addRow("%s, %s, %s", own, icao, fails ? "fails" : "works") << string(own) << string(icao) << fails;
	}
	void gatewayPackLeavesPackageAlone()
	{
#if HAS_GATEWAY
		QFETCH(string, own);
		QFETCH(string, icao);
		QFETCH(bool, fails);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		for (const char * end : { ".zip", ".dat", ".txt", ".dat.old" })
		{
			QFile file(package.filePath(QString::fromStdString(own + end)));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(QByteArray("mine") + end) > 0);
		}
		map<string, string> files = FakeGateway::PackFiles(icao, 41);
		files.emplace("library.txt", "theirs");							// a pack can have files with other names of the user's too
		files["earth.wed.xml"] = "theirs";
		const GatewayPack with_txt = MakePack(icao, 95001, FakeGateway::Zip(files)), without = MakePack(icao, 95002, FakeGateway::Zip({ { icao + ".dat", files[icao + ".dat"] } }));
		vector<GatewayPack> packs { without, with_txt };
		if (fails) packs.push_back(MakePack(icao, 95003, "This is no zip."));
		const TempFolder temp;
		const auto before = Contents(doc);
		QVERIFY(before.size() >= 4);
		string error;
		for (int n = 0; n < 2; ++n)										// also over an import of before
		{
			QVERIFY2(ImportPacks(doc, packs, false, error) == !fails, error.c_str());
			QCOMPARE(Contents(doc), before);
			QCOMPARE(temp.Left(), QStringList());
		}
		QCOMPARE(Airports(doc).size(), fails ? 0 : 4);
		if (!fails) QVERIFY(!FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)->GetNthChild(0)) && FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)->GetNthChild(1)));
#endif
	}

#if HAS_GATEWAY
	static QWidget *	Page(QDialog * dialog)			{ return dialog->findChild<QStackedWidget *>("pages")->currentWidget(); }		// for Search, Row and so on
	static QString		Shown(QDialog * dialog)			{ return Page(dialog)->objectName(); }
	static QString		Text(QDialog * dialog)			{ return dialog ? dialog->findChild<QLabel *>("text")->text() : "the dialog is gone"; }
	static int			CountRequests(const string& what)
	{
		const vector<string> all = sGateway->Requests();
		return std::count(all.begin(), all.end(), what);
	}
	static void	AllowSingleClicks(QDialog * dialog)		// see ImportApt
	{
		for (QTreeView * list : dialog->findChildren<QTreeView *>("list")) list->setStyleSheet("activate-on-singleclick: 1");
	}
	QDialog *	ImportFromGateway(const Doc& doc)		// waits for the airports
	{
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		if (!dialog || !dialog->isModal() || !QTest::qWaitForWindowFocused(dialog)) return nullptr;		// "Active" is true while its parent is
		AllowSingleClicks(dialog);
		return QTest::qWaitFor([&] { return dialog && Shown(dialog) == "airports"; }, 30000) ? dialog.data() : nullptr;
	}
	static void	Choose(QDialog * dialog, const QStringList& ids)		// with a search for all of them
	{
		Search(Page(dialog), ids.join(' '));
		for (const QString& id : ids) ClickRow(Page(dialog), id, id == ids[0] ? Qt::NoModifier : Qt::ControlModifier);
	}
#endif

	void gatewayImportOne()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		const string before = doc.Content();
		const Bbox2 seen = doc.w->GetMapPane()->GetMapVisibleBounds();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back"), * with_file = Button(dialog, "Select with File...");
		QVERIFY(next && back && with_file);
		QVERIFY(!next->isEnabled() && next->isDefault() && !back->isEnabled() && with_file->isEnabled());
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));
		QTreeView * list = Page(dialog)->findChild<QTreeView *>("list");
		QVERIFY(list->model()->rowCount() > 41000);
		QCOMPARE(list->model()->index(0, 1).data().toString(), QString("Field of XGWA"));		// by name
		Search(Page(dialog), "gwa");										// in the ID and in the codes
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(2).data().toString(), QString("XGWA,GWA"));
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(3).data().toString(), QString("2030-01-01"));
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(4).data().toString(), QString("Tester 7"));
		ClickRow(Page(dialog), "XGWA");
		QVERIFY(next->isEnabled());
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		list = Page(dialog)->findChild<QTreeView *>("list");
		auto cell = [&](int row, int column) { return list->model()->index(row, column); };
		QCOMPARE(list->model()->rowCount(), 2);
		QCOMPARE(cell(0, 0).data().toString(), QString("95001"));
		QCOMPARE(cell(0, 1).data().toString(), QString("95000"));
		QCOMPARE(cell(0, 2).data().toString(), QString("Tester 1"));
		QCOMPARE(cell(0, 3).data().toString(), QString("Recommended"));
		QCOMPARE(cell(0, 4).data().toString(), QString("2021-11-25 05:19"));
		QCOMPARE(cell(0, 5).data().toString(), QString("First line second <b>line</b>"));
		QVERIFY(cell(0, 5).data(Qt::ToolTipRole).toString().contains("&lt;b&gt;"));
		QCOMPARE(cell(1, 0).data().toString(), QString("95000"));
		QCOMPARE(cell(1, 1).data().toString(), QString());					// no parent
		QCOMPARE(cell(1, 6).data().toString(), QString("Runway is missing"));
		QVERIFY(dialog->windowTitle().contains("XGWA"));
		QCOMPARE(next->text(), QString("Import"));
		QVERIFY(!next->isEnabled() && next->isVisible() && next->isDefault() && back->isEnabled() && !with_file->isEnabled());
		QCOMPARE(QApplication::focusWidget(), list);						// not Cancel, though "Next" was disabled while it had the focus

		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(Page(dialog)->findChild<QLineEdit *>("search")->text(), QString("gwa"));
		QVERIFY(!dialog->windowTitle().contains("XGWA"));
		QVERIFY(next->isEnabled() && next->text() == "Next" && !back->isEnabled() && with_file->isEnabled());		// the airport is still selected
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95001");
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList("XGWA"));
		QCOMPARE(Airports(doc, true), QStringList("XGWA"));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 95001);
		QVERIFY(WED_GetCurrentAirport(doc.d)->ContainsMetaDataKey(wed_AddMetaDataCity));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(sQuestions.isEmpty() && sAlerts.isEmpty());
		QCOMPARE(CountUndos(doc), 1);
		QVERIFY(!(doc.w->GetMapPane()->GetMapVisibleBounds() == seen));		// the map shows the airport

		// The tree shows the airport with its groups closed, and that is stored
		Hierarchy tree(doc);
		const QModelIndex apt = tree.model->Find(WED_GetCurrentAirport(doc.d)->GetID());
		QVERIFY(tree.list->isExpanded(apt) && tree.model->rowCount(apt) > 0);
		QCOMPARE(tree.Rows().size(), 1 + tree.model->rowCount(apt));
		QCOMPARE(tree.Marked(), tree.Selected());
		QVERIFY(tree.list->viewport()->rect().intersects(tree.list->visualRect(apt)));
		set<int> folders;
		for (int n = 0; n < tree.model->rowCount(apt); ++n)
			if (const QModelIndex at = tree.model->index(n, 0, apt); tree.model->rowCount(at)) folders.insert(tree.model->GetID(at));
		QVERIFY(!folders.empty());
		doc.d->Save();
		const set<int> closed = ClosedIn(doc.File());
		QVERIFY(std::includes(closed.begin(), closed.end(), folders.begin(), folders.end()));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);
#endif
	}

	static void	EachButtonLayout(const char * column)						// a function without arguments here would be a test
	{
		QTest::addColumn<int>(column);
		QTest::newRow("Windows")	<< int(QDialogButtonBox::WinLayout);
		QTest::newRow("Mac")		<< int(QDialogButtonBox::MacLayout);
		QTest::newRow("KDE")		<< int(QDialogButtonBox::KdeLayout);
		QTest::newRow("GNOME")		<< int(QDialogButtonBox::GnomeLayout);
	}
	static void	SetButtonLayout(QDialog * dialog, int layout)
	{
		ButtonLayout * style = new ButtonLayout(layout);
		style->setParent(qApp);												// longer than the dialog, however this ends
		dialog->findChild<QDialogButtonBox *>()->setStyle(style);
	}
	static QList<QRect>	Places(QDialog * dialog)							// of its buttons
	{
		QList<QRect> all;
		for (QPushButton * b : dialog->findChildren<QPushButton *>()) all << (b->isVisible() ? QRect(b->mapTo(dialog, QPoint()), b->size()) : QRect());
		return all;
	}
	static void	ClickTwice(const QPointer<QDialog>& dialog, QPushButton * b)	// at the same place, whatever is there then
	{
		const QPoint at = b->mapTo(dialog, b->rect().center());
		for (int n = 0; n < 2; ++n)
		{
			if (dialog) QTest::mouseClick(dialog->windowHandle(), Qt::LeftButton, { }, at);
			QTest::qWait(100);
		}
	}

	void gatewayImportClickTwice_data()		{ EachButtonLayout("layout"); }			// when the page has changed after the first click
	void gatewayImportClickTwice()
	{
#if HAS_GATEWAY
		QFETCH(int, layout);
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		SetButtonLayout(dialog, layout);
		WED_Download::sAsk = [](const WED_file_cache_request& r) { return r.in_url.find("/scenery/") != string::npos ? Loading(10) : gFileCache.request_file(r); };
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel");
		QTest::qWait(50);
		const QList<QRect> first = Places(dialog);
		QCOMPARE(next->x() > cancel->x(), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);		// so it is this layout
		Choose(dialog, { "XGWA", "XGWB" });
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("download"));
		QCOMPARE(Places(dialog), first);
		QCOMPARE(next->text(), QString("Import Recommended"));
		ClickTwice(dialog, back);
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(sFolderAsked, 0);
		QCOMPARE(Places(dialog), first);
		Choose(dialog, { "XGWA" });
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		QCOMPARE(Places(dialog), first);
		ClickRow(Page(dialog), "95001");
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("download"));
		QCOMPARE(Places(dialog), first);
		QCOMPARE(next->text(), QString("Import"));
		ClickTwice(dialog, back);											// two pages back
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(sFolderAsked, 0);
#endif
	}

	void gatewayImportSeveral_data()
	{
		QTest::addColumn<int>("answer");
		QTest::newRow("without the zones of X-Plane 11") << 1;
		QTest::newRow("with them") << 0;
	}
	void gatewayImportSeveral()
	{
#if HAS_GATEWAY
		QFETCH(int, answer);
		sConfirmAnswer = answer;
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Page(dialog)->findChild<QTreeView *>("list")->sortByColumn(1, Qt::DescendingOrder);
		ClickRow(Page(dialog), "XGWB");
		QVERIFY(Button(dialog, "Next"));
		ClickRow(Page(dialog), "XGWA", Qt::ControlModifier);
		ClickRow(Page(dialog), "XGWN", Qt::ControlModifier);				// has nothing to import
		QPushButton * import = Button(dialog, "Import Recommended");
		QVERIFY(import && import->isEnabled());
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));			// as in the Gateway's list
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(!sConfirmInCommand[0]);
		QVERIFY(sAlerts.isEmpty());
		vector<WED_Thing *> apts { WED_GetWorld(doc.d)->GetNthChild(0), WED_GetWorld(doc.d)->GetNthChild(1) };
		QVERIFY(FindKind<WED_ExclusionZone>(apts[0]));
		QCOMPARE(FindKind<WED_ExclusionZone>(apts[1]) == nullptr, answer == 1);
		QCOMPARE(CountUndos(doc), 1);
#endif
	}

	void gatewayImportFails_data()
	{
		QTest::addColumn<QString>("says");
		QTest::addColumn<int>("loads");										// of its pack, for two tries
		QTest::newRow("XGWE") << "500" << 1;								// the cache waits before it asks for that again
		QTest::newRow("XGWZ") << "The pack of XGWZ has no airport." << 2;							// else each try would meet the same file
		QTest::newRow("XGWK") << "The pack of XGWK has no airport." << 2;
		QTest::newRow("XGWJ") << "The pack can't be read, the download is damaged." << 2;
		QTest::newRow("XGWL") << "The Gateway sent another pack than that of XGWL." << 2;
	}
	void gatewayImportFails()
	{
#if HAS_GATEWAY
		QFETCH(QString, says);
		QFETCH(int, loads);
		const QString id = QTest::currentDataTag();
		const map<QString, string> packs { { "XGWE", "95500" }, { "XGWZ", "95600" }, { "XGWK", "95650" }, { "XGWJ", "95700" }, { "XGWL", "95770" } };
		const string pack = "GET /scenery/" + packs.at(id);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;
		const string before = doc.Content();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", id });
		QPushButton * next = Button(dialog, "Import Recommended"), * back = Button(dialog, "Back");
		QVERIFY(next);
		const int loaded = CountRequests(pack);
		for (int n = 0; n < 2; ++n)
		{
			QTest::mouseClick(next, Qt::LeftButton);
			QCOMPARE(Shown(dialog), QString("download"));
			QVERIFY(back->isEnabled() && !next->isEnabled());
			if (id == "XGWE" && n) says = "wait";
			QTRY_VERIFY2(dialog && Text(dialog).contains(says), qPrintable(Text(dialog)));
			QVERIFY(dialog && dialog->isVisible() && Shown(dialog) == "download");
			QVERIFY(back->isEnabled() && !next->isEnabled());
			QVERIFY(doc.Content() == before && CountUndos(doc) == 0 && !doc.d->IsDirty() && !IsCommandOpen());
			QCOMPARE(int(gExportTarget), int(wet_xplane_1200));
			if (id == "XGWE")												// it goes on by itself
			{
				QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
				QCOMPARE(Shown(dialog), QString("download"));
				QTest::mouseClick(back, Qt::LeftButton);
			}
			else
			{
				QCOMPARE(QApplication::focusWidget(), back);
				QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
			}
			QCOMPARE(Shown(dialog), QString("airports"));
			QCOMPARE(next->text(), QString("Import Recommended"));			// both are still selected
		}
		QCOMPARE(CountRequests(pack), loaded + loads);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QCOMPARE(sAlerts.size(), id == "XGWK" ? 2 : 0);						// from WED_ImportOneAptFile
#endif
	}

	void gatewayImportCantWrite()											// not the pack's fault, so it isn't loaded again
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		const TempFolder temp("missing");
		const auto files = Contents(doc);
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWB" });
		int loaded = 0;
		for (int n = 0; n < 2; ++n)
		{
			QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
			QTRY_VERIFY2(Text(dialog).contains("Could not create a temporary folder"), qPrintable(Text(dialog)));
			QCOMPARE(Contents(doc), files);
			if (n)	QCOMPARE(CountRequests("GET /scenery/88001"), loaded);
			else	loaded = CountRequests("GET /scenery/88001");
			QTest::mouseClick(Button(dialog, "Back"), Qt::LeftButton);
		}
#endif
	}

	void gatewayImportOtherID()												// the pack of XGWM still has the ID XGWA, and is imported together with that of XGWA
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWM" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY2(!dialog, qPrintable(Text(dialog)));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWA" }));
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(0))->GetSceneryID(), 95001);
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(1))->GetSceneryID(), 95750);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void gatewayImportLeftOut()												// the user hears of it when the dialog has gone
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWP" });
		bool gone = false;
		auto hook = qScopeGuard([] { sWhileTold = nullptr; });
		sWhileTold = [&] { QTest::qWait(100); gone = !dialog || !dialog->isVisible(); };		// as a real alert runs an event loop
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY2(!dialog, qPrintable(Text(dialog)));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWP" }));
		QCOMPARE(sAlerts, QStringList("Some items could not be imported: 1 object.\nWED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
		QVERIFY(gone);
#endif
	}

	void badMetadataIsEmpty()
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("icao,city\nXGWA,Betaville\n") > 0);
		file.close();
		CSVParser::CSVTable table = Metadata();
		QVERIFY(!table.GetRows().empty());
		QVERIFY(!WED_ReadMetadataCSV(file.fileName().toStdString(), table));
		QVERIFY(table.GetHeader().empty() && table.GetRows().empty());
#endif
	}

	void gatewayImportBadMetadata()											// for example the login page of a network
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("<html>\n<body>Log in to this network</body>\n</html>\n") > 0);
		file.close();
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_domain != cache_domain_metadata_csv) return gFileCache.request_file(r);
			return WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		};
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QLabel * note = dialog->findChild<QLabel *>("note");
		QVERIFY(note && note->isVisible() && note->text().contains("without it"));
		QVERIFY(note->height() >= note->heightForWidth(note->width()));
		QVERIFY(!file.exists());											// so the next try gets a new one
		Choose(dialog, { "XGWA", "XGWM" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		QVERIFY(!apt->ContainsMetaDataKey(wed_AddMetaDataCity) && apt->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));		// nor from anywhere else, which could wait for the network
		QVERIFY(sAlerts.isEmpty());

		WED_Download::sAsk = nullptr;
		dialog = ImportFromGateway(doc);
		QVERIFY(dialog && dialog->findChild<QLabel *>("note")->isHidden());
#endif
	}

	void gatewayImportFailsWithOneVersion()									// "Back" leads to where the user chose it
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back");
		Choose(dialog, { "XGWJ" });
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95700");
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY(Text(dialog).contains("damaged"));
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("versions"));
		QVERIFY(next->isEnabled() && next->text() == "Import");
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));

		Choose(dialog, { "XGWN" });											// there is no list of versions for this one
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY2(Text(dialog).contains("No scenery found"), qPrintable(Text(dialog)));
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty() && CountUndos(doc) == 0);
#endif
	}

	void gatewayImportCancel()
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		const string before = doc.Content();
		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTRY_VERIFY(Text(dialog).contains("airport metadata"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);			// Cancel doesn't have the focus, though there is nothing else
		QTest::qWait(100);
		QVERIFY(dialog && dialog->isVisible());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		WED_Download::sAsk = nullptr;
		dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next");
		Choose(dialog, { "XGWH" });
		sGateway->hold = true;
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QCOMPARE(Shown(dialog), QString("download"));
		QTRY_COMPARE(CountRequests("GET /airport/XGWH"), 1);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);			// one too many
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Space);
		QTest::qWait(200);
		QVERIFY(dialog && dialog->isVisible() && Shown(dialog) == "download");
		QTest::mouseClick(Button(dialog, "Back"), Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QVERIFY(next->isEnabled());
		QTest::mouseClick(next, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("download"));
		QTest::qWait(200);
		QCOMPARE(CountRequests("GET /airport/XGWH"), 1);					// the first one goes on
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		sGateway->hold = false;
		QTest::qWait(500);
		QVERIFY(!AnyDialog() && sAlerts.isEmpty() && doc.Content() == before && CountUndos(doc) == 0);
#endif
	}

	void gatewayImportKeys()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(dialog->windowHandle(), k, m); };
		for (Qt::Key k : { Qt::Key_X, Qt::Key_G, Qt::Key_W, Qt::Key_A, Qt::Key_Return }) key(k);
		QCOMPARE(Shown(dialog), QString("airports"));						// nothing is selected
		QCOMPARE(Page(dialog)->findChild<QTreeView *>("list")->model()->rowCount(), 1);
		key(Qt::Key_Tab);
		key(Qt::Key_Space);
		key(Qt::Key_Return);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		key(Qt::Key_Return);
		QCOMPARE(Shown(dialog), QString("versions"));
		key(Qt::Key_F, Qt::ControlModifier);
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));		// of this page
		for (Qt::Key k : { Qt::Key_9, Qt::Key_5, Qt::Key_0 }) key(k);
		key(Qt::Key_Tab);
		key(Qt::Key_Down);
		QCOMPARE(Row(Page(dialog), "95001").row(), 0);
		QVERIFY(Page(dialog)->findChild<QTreeView *>("list")->selectionModel()->isSelected(Row(Page(dialog), "95001")));
		key(Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList("XGWA"));
		QCOMPARE(CountUndos(doc), 1);										// not twice

		dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Search(Page(dialog), "xgwb");
		DoubleClickRow(Page(dialog), "XGWB");								// goes on too
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		DoubleClickRow(Page(dialog), "88001");
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));
		QCOMPARE(CountUndos(doc), 2);
#endif
	}

	void gatewayImportWithFile()
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("ids.txt"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(" xgwh\r\n  XGWB and more\r\nNOPE\r\n\r\n") > 0);
		file.close();
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA" });
		QTreeView * list = Page(dialog)->findChild<QTreeView *>("list");
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);		// cancelled
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(Page(dialog)->findChild<QLineEdit *>("search")->text(), QString("XGWA"));
		QVERIFY(list->selectionModel()->isSelected(Row(Page(dialog), "XGWA")));
		sFolderAnswer = file.fileName().toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(list->selectionModel()->selectedRows().size(), 2);
		QVERIFY(list->selectionModel()->isSelected(Row(Page(dialog), "XGWB")) && list->selectionModel()->isSelected(Row(Page(dialog), "XGWH")));
		QCOMPARE(QApplication::focusWidget(), list);						// so Return goes on, and doesn't ask for a file again
		QVERIFY(sAlerts.isEmpty());
		sFolderAnswer = dir.filePath("none.txt").toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("NOPE\nneither\n") > 0);
		file.close();
		sFolderAnswer = file.fileName().toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("ids.txt"), qPrintable(sAlerts[1]));
		QCOMPARE(list->selectionModel()->selectedRows().size(), 2);			// as before
#endif
	}

	void gatewayImportModerator()
	{
#if HAS_GATEWAY
		gModeratorMode = 1;
		auto back = qScopeGuard([before = gExportTarget] { gModeratorMode = 0; gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		const QAbstractItemModel * rows = Page(dialog)->findChild<QTreeView *>("list")->model();
		auto cell = [&](int row, int column) { return rows->index(row, column).data().toString(); };
		QCOMPARE(cell(0, 0), QString("XGWC"));								// by date
		QCOMPARE(cell(0, 3), QString("2022-02-03"));
		QCOMPARE(cell(0, 4), QString("Tester 1"));
		QCOMPARE(cell(1, 3) + cell(2, 3) + cell(3, 3), QString("UnknownUnknown"));
		QCOMPARE(Row(Page(dialog), "XGWF").siblingAtColumn(4).data().toString(), QString("Tester 1"));
		QCOMPARE(Row(Page(dialog), "XGWG").siblingAtColumn(4).data().toString(), QString());		// WED couldn't ask
		QVERIFY(dialog->findChild<QLabel *>("note")->isVisible() && dialog->findChild<QLabel *>("note")->text().contains(" 1 airport "));
		Choose(dialog, { "XGWB", "XGWC", "XGWG" });
		QPushButton * import = Button(dialog, "Import Accepted");
		QVERIFY(import);
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWB", "XGWC" }));
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(1))->GetSceneryID(), 95101);
#endif
	}

	void gatewayImportModeratorSkips()										// the accepted versions, if the Gateway is slow
	{
#if HAS_GATEWAY
		gModeratorMode = 1;
		auto back = qScopeGuard([] { gModeratorMode = 0; });
		Doc doc = NewDoc();
		QString asked;
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_url.find("/airport/") == string::npos || r.in_url.find("XGWC") != string::npos) return gFileCache.request_file(r);
			asked = QString::fromStdString(r.in_url);
			return Loading(10);
		};
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTRY_VERIFY(asked.contains("XGWF"));
		QPushButton * skip = Button(dialog, "Skip");
		QVERIFY(skip && skip->isEnabled() && !Button(dialog, "Back")->isEnabled());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);				// may have been meant for the page before
		QCOMPARE(Shown(dialog), QString("download"));
		skip->setFocus();
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);				// now it is meant
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(Row(Page(dialog), "XGWC").siblingAtColumn(3).data().toString(), QString("2022-02-03"));
		for (const char * id : { "XGWF", "XGWG" }) QCOMPARE(Row(Page(dialog), id).siblingAtColumn(3).data().toString(), QString("Unknown"));
		const QString note = dialog->findChild<QLabel *>("note")->text();
		QVERIFY2(note.contains(" 2 airports "), qPrintable(note));
		QVERIFY(Button(dialog, "Next") == skip && !skip->isEnabled() && skip->isDefault());
		asked.clear();
		QTest::qWait(300);
		QVERIFY(asked.isEmpty());											// nothing goes on behind it
#endif
	}

	void gatewayImportMany()												// or none at all
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWN", "XGWD" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QCOMPARE(sAlerts, QStringList("None of these airports has scenery to import."));
		QCOMPARE(Shown(dialog), QString("airports"));
		vector<string> asked;
		WED_Download::sAsk = [&](const WED_file_cache_request& r) { asked.push_back(r.in_url); return Loading(10); };
		Search(Page(dialog), "x00");
		Page(dialog)->findChild<QTreeView *>("list")->selectAll();
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("300") && sAlerts[1].contains("1000"), qPrintable(sAlerts[1]));
		QTRY_VERIFY(!asked.empty());
		QCOMPARE(asked[0], sGateway->Url() + "scenery/100000");
		QVERIFY2(Text(dialog).contains("1 of 300: X00000"), qPrintable(Text(dialog)));
#endif
	}

	void gatewayImportBadList_data()
	{
		QTest::addColumn<QByteArray>("answer");
		QTest::newRow("damaged") << QByteArray("<html>Log in to this network</html>");
		QTest::newRow("nothing") << QByteArray();
		QTest::newRow("no airports") << QByteArray("{\"airports\": []}");
	}
	void gatewayImportBadList()
	{
#if HAS_GATEWAY
		QFETCH(QByteArray, answer);
		QTemporaryDir dir;
		QFile file(dir.filePath("airports"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(answer) == answer.size());
		file.close();
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_url != sGateway->Url() + "airports") return gFileCache.request_file(r);
			return WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		};
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = answer.contains("[]") ? ImportFromGateway(doc) : nullptr;
		if (answer.contains("[]"))
		{
			QVERIFY(dialog);
			QCOMPARE(Page(dialog)->findChild<QTreeView *>("list")->model()->rowCount(), 0);
			QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
			QVERIFY(dialog->isVisible() && Shown(dialog) == "airports");
			return;
		}
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTRY_VERIFY(Text(dialog).contains("can't be read"));
		QVERIFY(!file.exists());											// so the next try gets a new one
		QPushButton * again = Button(dialog, "Try Again");
		QVERIFY(again && again->isEnabled() && !Button(dialog, "Back")->isEnabled());
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(answer) == answer.size());		// still damaged
		file.close();
		QTest::mouseClick(again, Qt::LeftButton);
		QTRY_VERIFY(!file.exists() && again->isEnabled());
		QCOMPARE(again->text(), QString("Try Again"));
		QCOMPARE(QApplication::focusWidget(), again);
		WED_Download::sAsk = nullptr;
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_COMPARE_WITH_TIMEOUT(Shown(dialog), QString("airports"), 30000);
		QCOMPARE(again->text(), QString("Next"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void gatewayImportKeepsTypedText()										// see aptImportKeepsTypedText
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		EditName(doc, "Tower");
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA" });
		QTest::mouseClick(Button(dialog, "Next"), Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95001");
		QTest::mouseClick(Button(dialog, "Import"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
#endif
	}

	void gatewayImportEndsWithItsDocument_data()							// on each page
	{
		QTest::addColumn<int>("none");
		for (const char * at : { "airports", "versions", "versions on their way", "packs on their way", "failure" }) QTest::newRow(at);
	}
	void gatewayImportEndsWithItsDocument()
	{
#if HAS_GATEWAY
		const string at = QTest::currentDataTag();
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		string held;
		if (at == "versions")				Choose(dialog, { "XGWA" });
		if (at == "versions on their way")	Choose(dialog, { "XGWI" }), held = "GET /airport/XGWI";
		if (at == "packs on their way")		Choose(dialog, { "X00012", "X00013" }), held = "GET /scenery/100012";
		if (at == "failure")				Choose(dialog, { "XGWA", "XGWZ" });
		sGateway->hold = !held.empty();
		if (at != "airports") QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		if (at == "versions") QTRY_COMPARE(Shown(dialog), QString("versions"));
		if (at == "failure") QTRY_VERIFY(Text(dialog).contains("no airport"));
		if (!held.empty()) QTRY_COMPARE(CountRequests(held), 1);
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!dialog && !doc.IsOpen());
		sGateway->hold = false;
		QTest::qWait(300);
		QVERIFY(!AnyDialog() && !QApplication::activeModalWidget() && sAlerts.isEmpty());
		Start start(mStart);
#endif
	}

#if HAS_GATEWAY
	QDialog *	ExportToGateway(const Doc& doc)								// waits until the form can be filled in
	{
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		if (!dialog || !dialog->isModal() || !QTest::qWaitForWindowFocused(dialog)) return nullptr;
		return QTest::qWaitFor([&] { return Text(dialog).startsWith("Airport metadata is ready.") || Text(dialog).contains("may have arrived"); }) ? dialog.data() : nullptr;
	}
	static void	FillIn(QDialog * dialog)
	{
		const char * texts[][2] = { { "user", "tester" }, { "password", "not-a-password" } };
		for (auto& t : texts)
		{
			QLineEdit * field = dialog->findChild<QLineEdit *>(t[0]);
			field->clear();													// they keep what an earlier test has typed
			QTest::keyClicks(field, t[1]);
		}
		QPlainTextEdit * comment = dialog->findChild<QPlainTextEdit *>("comment");
		comment->clear();
		QTest::keyClicks(comment, "First line");
		QTest::keyClick(comment, Qt::Key_Return);
		QTest::keyClicks(comment, "second");
	}
	static bool	IsFilledIn(QDialog * dialog)
	{
		return dialog->findChild<QLineEdit *>("user")->text() == "tester" && dialog->findChild<QLineEdit *>("password")->text() == "not-a-password" &&
			dialog->findChild<QPlainTextEdit *>("comment")->toPlainText() == "First line\nsecond";
	}
	static QString	Result(QDialog * dialog)		{ return dialog ? dialog->findChild<QPlainTextEdit *>("answer")->toPlainText() : "the dialog is gone"; }
	static void	HeldReturn(QWindow * window)								// what comes while the key stays down
	{
		for (int n = 0; n < 3; ++n)
		{
			QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r", true);
			QCoreApplication::sendEvent(window, &key);
			QTest::qWait(30);
		}
	}
#endif

	void gatewayExport()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const int airport = WED_GetCurrentAirport(doc.d)->GetID();
		auto scenery_id = [&] { return dynamic_cast<WED_Airport *>(doc.d->GetArchive()->Fetch(airport))->GetSceneryID(); };
		sConfirmAnswer = 1;
		FILE * log = std::exchange(gLogFile, tmpfile());
		auto log_back = qScopeGuard([&] { delete ShownDialog(); fclose(gLogFile); gLogFile = log; });		// an upload that still runs writes to it
		const size_t uploads = sGateway->Uploads().size();

		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && dialog->isModal() && QTest::qWaitForWindowFocused(dialog));
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel"), * more = Button(dialog, "Learn More");
		QLineEdit * user = dialog->findChild<QLineEdit *>("user"), * password = dialog->findChild<QLineEdit *>("password");
		QVERIFY(upload && back && cancel && more && user && password);
		QCOMPARE(password->echoMode(), QLineEdit::Password);
		QVERIFY(dialog->findChild<QLabel *>("airport")->text().contains("XTST") && dialog->findChild<QLabel *>("airport")->text().contains("Test Airport"));
		FillIn(dialog);
		QTRY_VERIFY(Text(dialog).contains("Downloading"));
		QVERIFY(!upload->isEnabled() && !back->isEnabled() && cancel->isEnabled() && more->isEnabled());		// the CSV isn't there yet
		QTest::keyClick(user, Qt::Key_Return);
		WED_Download::sAsk = nullptr;
		QTRY_COMPARE(Text(dialog), QString("Airport metadata is ready."));
		QVERIFY(upload->isEnabled() && upload->isDefault());
		password->clear();
		QVERIFY(!upload->isEnabled());
		QTest::keyClicks(password, "x");
		user->clear();
		QVERIFY(!upload->isEnabled());
		QTest::keyClick(user, Qt::Key_Return);
		QTest::qWait(200);
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(sQuestions.isEmpty() && sGateway->Uploads().size() == uploads);

		FillIn(dialog);
		sGateway->hold = true;
		ClickTwice(dialog, upload);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		QCOMPARE(sQuestions.size(), 1);
		QCOMPARE(Shown(dialog), QString("result"));
		QCOMPARE(Result(dialog), QString("Uploading the airport. This can take a few minutes."));
		QVERIFY(dialog->findChild<QProgressBar *>("busy")->isVisible());
		for (QPushButton * b : { upload, back, cancel, more }) QVERIFY(!b->isEnabled());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible());
		CloseBox(dialog);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible());
		ClickTwice(dialog, upload);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTest::qWait(300);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("result"));
		sGateway->hold = false;
		QTRY_VERIFY2(Result(dialog).contains("has been uploaded") && Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QVERIFY(sGateway->Uploads().back().find("First line\\nsecond") != string::npos);
		QCOMPARE(scenery_id(), 4711);
		QVERIFY(!dialog->findChild<QProgressBar *>("busy")->isVisible());
		QVERIFY(!upload->isEnabled() && !back->isEnabled() && cancel->isEnabled() && cancel->text() == "Close" && more->isEnabled());
		QCOMPARE(QApplication::focusWidget(), cancel);
		HeldReturn(dialog->windowHandle());									// it may have been held since the form
		QVERIFY(dialog && dialog->isVisible());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());

		dialog = ExportToGateway(doc);
		QVERIFY(dialog && IsFilledIn(dialog));								// WED knows them until it ends
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QCOMPARE(scenery_id(), 4711);
		doc.d->Save();
		WED_Document::WriteGlobalPrefs();
		GUI_Prefs_Write("WED");
		string logged(ftell(gLogFile), 0);
		rewind(gLogFile);
		QCOMPARE(fread(&logged[0], 1, logged.size(), gLogFile), logged.size());
		QVERIFY(logged.find("PUT /scenery") != string::npos);
		for (const string& text : { logged, ReadFile(sPrefsFile), ReadFile(doc.File()) }) QVERIFY(!text.empty() && text.find("not-a-password") == string::npos);
		doc.d->GetUndoMgr()->Undo();
		QCOMPARE(scenery_id(), 7);
#endif
	}

	void gatewayExportClickTwice_data()		{ EachButtonLayout("layout"); }
	void gatewayExportClickTwice()											// never a second upload, and nothing else that the user didn't mean
	{
#if HAS_GATEWAY
		QFETCH(int, layout);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		SetButtonLayout(dialog, layout);
		FillIn(dialog);
		QTest::qWait(50);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel");
		QCOMPARE(upload->x() > cancel->x(), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);
		const QList<QRect> first = Places(dialog);
		size_t uploads = sGateway->Uploads().size();
		for (int status : { 500, 401, 200 })
		{
			sGateway->upload_status = status;
			sGateway->SetUploadAnswer(status == 200 ? "{\"sceneryId\": 4711}" : string(3000, 'x'));		// far more than there is room for
			ClickTwice(dialog, upload);
			QTRY_VERIFY2(Result(dialog).contains(status == 200 ? "4711" : "xxx"), qPrintable(Result(dialog)));
			QTest::qWait(200);
			QCOMPARE(sGateway->Uploads().size(), ++uploads);
			QCOMPARE(Places(dialog), first);
			if (status == 200) break;
			QPlainTextEdit * text = dialog->findChild<QPlainTextEdit *>("answer");
			QVERIFY(text->verticalScrollBar()->maximum() > 0 && text->horizontalScrollBar()->maximum() == 0);
			ClickTwice(dialog, back);
			QVERIFY(dialog && dialog->isVisible());
			QCOMPARE(Shown(dialog), QString("form"));
			QCOMPARE(Places(dialog), first);
		}
#endif
	}

	void gatewayExportReturn()												// starts an upload only after the user has typed something in the form
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QLineEdit * password = dialog->findChild<QLineEdit *>("password");
		auto key = [&](Qt::Key k) { QTest::keyClick(dialog->windowHandle(), k); };
		auto nothing_happens = [&](int questions)
		{
			key(Qt::Key_Return);
			key(Qt::Key_Enter);
			HeldReturn(dialog->windowHandle());
			QTest::qWait(150);
			return dialog && Shown(dialog) == "form" && IsFilledIn(dialog) && sQuestions.size() == questions;
		};
		FillIn(dialog);
		password->setFocus();
		HeldReturn(dialog->windowHandle());
		QTest::qWait(150);
		QVERIFY(Shown(dialog) == "form" && sQuestions.isEmpty());
		key(Qt::Key_Return);												// the answer to the question is "Cancel"
		QTRY_COMPARE(sQuestions.size(), 1);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QVERIFY(nothing_happens(1));

		sConfirmAnswer = 1;
		sGateway->upload_status = 500;
		sGateway->SetUploadAnswer("broken");
		password->setFocus();
		key(Qt::Key_End);
		key(Qt::Key_X);
		key(Qt::Key_Backspace);
		key(Qt::Key_Return);
		QTRY_VERIFY(Result(dialog).contains("broken"));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		HeldReturn(dialog->windowHandle());
		QCOMPARE(Shown(dialog), QString("result"));
		key(Qt::Key_Return);												// "Back" has the focus
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(nothing_happens(2));
		QVERIFY2(Text(dialog).contains("may have arrived"), qPrintable(Text(dialog)));
		key(Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		dialog = ExportToGateway(doc);										// everything is filled in
		QVERIFY(dialog);
		QVERIFY2(Text(dialog).contains("Return"), qPrintable(Text(dialog)));	// why it does nothing, although "Upload" looks as if it did
		QVERIFY(nothing_happens(2));
		dialog->findChild<QLineEdit *>("password")->setFocus();
		key(Qt::Key_End);
		key(Qt::Key_X);
		QVERIFY2(!Text(dialog).contains("Return"), qPrintable(Text(dialog)));
		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
		key(Qt::Key_Return);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));		// WED also forgets then that the first one may have arrived
		QCOMPARE(sGateway->Uploads().size(), uploads + 2);
#endif
	}

	void gatewayExportRemembersUncertainUploads()							// until one succeeds. A new package can have the name of one from the test before: so each test must end without one
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QPointer<QDialog> dialog;
		auto open = [&] { delete dialog; dialog = ExportToGateway(doc); return dialog && Text(dialog).contains("may have arrived"); };
		auto upload = [&](int status, const QString& says)
		{
			sGateway->upload_status = status;
			FillIn(dialog);
			QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
			return QTest::qWaitFor([&] { return Result(dialog).contains(says); });
		};
		QVERIFY(!open() && dialog);
		QVERIFY(upload(500, "500"));
		QVERIFY(open());
		QVERIFY(upload(401, "401"));
		QVERIFY(open());													// that says nothing about the one before
		QVERIFY(!Text(dialog).contains("last upload"));
		QVERIFY2(Text(dialog).contains("Return") && !Text(dialog).contains("Click"), qPrintable(Text(dialog)));
		QTest::mouseClick(Button(dialog, "Cancel"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);

		const int first = WED_GetCurrentAirport(doc.d)->GetID();
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Other"}}])"), string());
		auto select = [&](WED_Thing * t) { t->StartOperation("Select"); WED_GetSelect(doc.d)->Select(t); t->CommitOperation(); };
		select(doc.Find("Other"));
		QVERIFY(!open() && dialog);
		delete dialog;
		select(dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(first)));
		QVERIFY(open());
		QVERIFY(upload(200, "4711"));
		QVERIFY(!open() && dialog);

		FillIn(dialog);														// the document closes before the answer comes
		const size_t uploads = sGateway->Uploads().size();
		sGateway->hold = true;
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		doc.d->Save();
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!dialog && !doc.IsOpen());
		sGateway->hold = false;
		Open(doc);
		select(dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(first)));
		QVERIFY(open());
		QVERIFY(upload(200, "4711"));
		delete dialog;
#endif
	}

	void gatewayExportKeepsMetadata()										// the list that was there when WED said so
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QTemporaryDir dir;
		const QString csv = dir.filePath("metadata.csv");
		QVERIFY(QFile::copy(QString::fromStdString(gFileCache.url_to_cache_path(WED_MetadataCSVRequest())), csv));
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return WED_file_cache_response(-1, "", cache_error_type_none, csv.toStdString(), cache_status_available); };
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QVERIFY(QFile::remove(csv));
		FillIn(dialog);
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
#endif
	}

	void gatewayExportHeldReturn()											// it doesn't answer the real question either
	{
#if HAS_GATEWAY
		if (APL) QSKIP("needs real keys: the question is a box of AppKit's own");
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		dialog->findChild<QLineEdit *>("password")->setFocus();
		bool asked = false, still_there = false;
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QPointer<QMessageBox> box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			watch.stop();
			asked = QTest::qWaitForWindowFocused(box) && box->text().contains("warnings");
			HeldReturn(box->windowHandle());
			still_there = box && box->isVisible();
			if (box) box->escapeButton()->click();
		});
		watch.start(20);
		gPlatformModalHooks = nullptr;
		auto hooks = qScopeGuard([] { gPlatformModalHooks = &kHooks; });
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_VERIFY(asked);
		QVERIFY(still_there);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QCOMPARE(sGateway->Uploads().size(), uploads);
#endif
	}

	void gatewayExportFails_data()
	{
		QTest::addColumn<int>("status");
		QTest::addColumn<QString>("answer");
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("may_have_arrived");
		QTest::newRow("refused")		<< 401 << "bad password" << "bad password" << false;
		QTest::newRow("server error")	<< 500 << "" << "500" << true;
		QTest::newRow("no answer")		<< 200 << "" << "not able to confirm" << true;
	}
	void gatewayExportFails()
	{
#if HAS_GATEWAY
		QFETCH(int, status);
		QFETCH(QString, answer);
		QFETCH(QString, says);
		QFETCH(bool, may_have_arrived);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		sGateway->upload_status = status;
		sGateway->SetUploadAnswer(answer.toStdString());
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * close = Button(dialog, "Cancel");
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains(says), qPrintable(Result(dialog)));
		QCOMPARE(Result(dialog).contains("may have arrived"), may_have_arrived);
		QVERIFY(back->isEnabled() && !upload->isEnabled() && close->isEnabled() && close->text() == "Close");
		QVERIFY(!dialog->findChild<QProgressBar *>("busy")->isVisible());
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 7);
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(IsFilledIn(dialog) && upload->isEnabled() && !back->isEnabled() && close->text() == "Cancel");
		QCOMPARE(Text(dialog).contains("may have arrived"), may_have_arrived);		// also where the user can start the next one
		QCOMPARE(QApplication::focusWidget(), dialog->findChild<QLineEdit *>("password"));

		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 2);
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 4711);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void gatewayExportStops()												// before anything is sent
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload");
		QTest::mouseClick(upload, Qt::LeftButton);							// "Cancel" to the question about warnings
		QTRY_COMPARE(sQuestions.size(), 1);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QVERIFY(IsFilledIn(dialog) && upload->isEnabled() && sAlerts.isEmpty());

		WED_Airport * apt = WED_GetCurrentAirport(doc.d);					// only MCP can do this now
		apt->StartOperation("Hide");
		SetHidden(apt);
		apt->CommitOperation();
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("Unhide it"), qPrintable(Result(dialog)));
		QVERIFY(Button(dialog, "Back")->isEnabled() && !upload->isEnabled());
		QTest::qWait(200);
		QCOMPARE(sGateway->Uploads().size(), uploads);
#endif
	}

	void gatewayExportBadMetadata()											// for example the login page of a network
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("<html>\n<body>Log in to this network</body>\n</html>\n") > 0);
		file.close();
		WED_file_cache_response answer(0, "broken", cache_error_type_client_side, "", cache_status_error);
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return answer; };
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload");
		QTRY_VERIFY(Text(dialog).contains("broken"));						// and WED goes on asking
		QVERIFY(!upload->isEnabled());
		answer = WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		QTRY_VERIFY2(Text(dialog).contains("can't be read"), qPrintable(Text(dialog)));
		QVERIFY(!upload->isEnabled() && !file.exists());
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
#endif
	}

	void gatewayExportAirportGone_data()
	{
		QTest::addColumn<bool>("sent");
		QTest::newRow("before") << false;
		QTest::newRow("during the upload") << true;
	}
	void gatewayExportAirportGone()											// only MCP can do this while the dialog is open
	{
#if HAS_GATEWAY
		QFETCH(bool, sent);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		auto undo_all = [&] { while (doc.d->GetUndoMgr()->HasUndo()) doc.d->GetUndoMgr()->Undo(); };
		sGateway->hold = sent;
		if (!sent) undo_all();
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		if (sent)
		{
			QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
			undo_all();
			sGateway->hold = false;
		}
		QVERIFY(!doc.Find("Test Airport"));
		QTRY_VERIFY2(Result(dialog).contains("gone") && Result(dialog).contains("4711") == sent, qPrintable(Result(dialog)));
		QTest::qWait(100);
		QCOMPARE(sGateway->Uploads().size(), uploads + sent);
		QCOMPARE(CountUndos(doc), 0);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void gatewayExportOtherDocument()										// asks for the same while the first upload runs
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc docs[2] = { NewDoc(), NewDoc() };
		Front(docs[1]);
		FILL(docs[1]);
		SELECT_AIRPORT(docs[1], "XGWA");
		Front(docs[0]);
		GATEWAY_READY(docs[0]);
		sConfirmAnswer = 1;
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(docs[0]);
		QVERIFY(dialog);
		FillIn(dialog);
		sGateway->hold = true;
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		ImplOf(docs[1].w)->raise();
		ImplOf(docs[1].w)->activateWindow();
		QTest::qWait(300);
		WED_DoExportToGateway(docs[1].d);
		QVERIFY(dialog && ShownDialog() == dialog && Shown(dialog) == "result" && Result(dialog).contains("Uploading"));
		QTest::qWait(100);
		sGateway->hold = false;
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QCOMPARE(WED_GetCurrentAirport(docs[0].d)->GetSceneryID(), 4711);
		QVERIFY(WED_GetCurrentAirport(docs[1].d)->GetSceneryID() != 4711);
#endif
	}

	void gatewayExportKeepsTypedText()										// see aptImportKeepsTypedText
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		string name;
		WED_GetCurrentAirport(doc.d)->GetName(name);
		EditName(doc, name.c_str());
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog && dialog->findChild<QLabel *>("airport")->text().contains("Typed"));
		WED_GetCurrentAirport(doc.d)->GetName(name);
		QCOMPARE(name, string("Typed"));
#endif
	}

	// Of a document that Fill has filled. Shows them and waits until the list is the active window.
	QDialog *	ShowProblems(const Doc& doc)
	{
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		validation_error_vector msgs;
		msgs.push_back(validation_error_t("Odd taxiway", warn_airport_name_style, doc.Find("Taxi"), apt));
		msgs.push_back(validation_error_t("Two are wrong", err_truck_custom, vector<WED_Thing *>{ doc.Find("Hangar"), doc.Find("Tower") }, apt));
		msgs.push_back(validation_error_t("Not in an airport", warn_airport_impossible_size, doc.Find("Tower"), nullptr));
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QDialog * dialog = ShownDialog();
		if (!dialog || !QTest::qWaitForWindowFocused(dialog)) return nullptr;
		dialog->findChild<QTreeView *>("list")->setStyleSheet("activate-on-singleclick: 1");		// see ImportApt
		return dialog;
	}
	static QString	Summary(QDialog * dialog)		{ return dialog->findChild<QLabel *>("summary")->text(); }
	static void	ClickProblem(QDialog * dialog, const QString& text, Qt::KeyboardModifiers m = Qt::NoModifier)	{ ClickRow(dialog, text, m, 2); }

	static QStringList	TabOrder(QDialog * dialog)				// of the buttons in the last row
	{
		QStringList out;
		for (QWidget * w = dialog->nextInFocusChain(); w != dialog; w = w->nextInFocusChain())
			if (QPushButton * b = qobject_cast<QPushButton *>(w); b && qobject_cast<QDialogButtonBox *>(b->parentWidget())) out << b->text();
		return out;
	}
	static bool	CancelIsLeftOfDefault(QDialog * dialog)
	{
		QDialogButtonBox * box = dialog->findChild<QDialogButtonBox *>();
		for (QAbstractButton * b : box->buttons())
			if (box->buttonRole(b) == QDialogButtonBox::AcceptRole) return box->button(QDialogButtonBox::Cancel)->x() < b->x();
		return false;
	}
	void tabComesToCancelLast_data()		{ EachButtonLayout("layout"); }
	void tabComesToCancelLast()
	{
		QFETCH(int, layout);
		AllButtonLayouts style(layout);
		QPointer<QDialog> dialog;
		QTemporaryDir dir;
		sFilesAnswer << AptFile(dir);
		Doc doc = NewDoc();
		FILL(doc);
		dialog = ImportApt(doc);
		QVERIFY(dialog);
		QCOMPARE(CancelIsLeftOfDefault(dialog), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);		// so it is this layout
		QCOMPARE(TabOrder(dialog), QStringList({ "Import", "Cancel" }));
		delete dialog;
		dialog = ShowProblems(doc);
		QVERIFY(dialog);
		QCOMPARE(TabOrder(dialog), QStringList({ "Zoom to Issue", "Zoom Out", "Close" }));
		delete dialog;
	}
	void tabComesToCancelLastGateway_data()		{ EachButtonLayout("layout"); }
	void tabComesToCancelLastGateway()
	{
		QFETCH(int, layout);
		AllButtonLayouts style(layout);
		QPointer<QDialog> dialog;
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QCOMPARE(CancelIsLeftOfDefault(dialog), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);
		QCOMPARE(TabOrder(dialog), QStringList({ "Learn More", "Back", "Upload", "Cancel" }));
		delete dialog;
		dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QCOMPARE(TabOrder(dialog), QStringList({ "Select with File...", "Back", "Next", "Cancel" }));
		delete dialog;
#endif
	}

	void validateRowSelectsAndZooms()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog && !dialog->isModal());
		QVERIFY2(QRegularExpression("^1 error, 2 warnings\\. Checked at \\d\\d:\\d\\d:\\d\\d\\.$").match(Summary(dialog)).hasMatch(), qPrintable(Summary(dialog)));
		QAbstractItemModel * rows = dialog->findChild<QTreeView *>("list")->model();
		QStringList shown;
		for (int row = 0; row < rows->rowCount(); ++row)
			for (int column = 0; column < rows->columnCount(); ++column) shown << rows->index(row, column).data().toString();
		string id;
		WED_GetCurrentAirport(doc.d)->GetICAO(id);
		const QString apt = QString::fromStdString(id);
		QCOMPARE(shown, QStringList({ "Error", apt, "Two are wrong", "Warning", apt, "Odd taxiway", "Warning", "Off Airport", "Not in an airport" }));
		QPushButton * zoom = Button(dialog, "Zoom to Issue");
		QPushButton * out = Button(dialog, "Zoom Out");
		QVERIFY(zoom && out && !zoom->isEnabled() && !out->isEnabled());
		QTest::keyClick(dialog->findChild<QLineEdit *>("search"), Qt::Key_Return);
		QVERIFY(dialog && dialog->isVisible());

		WED_MapPane * map = doc.w->GetMapPane();
		map->ZoomShowSel(3);
		const Bbox2 before = map->GetMapVisibleBounds();
		auto zoomed = [&](double scale)
		{
			const Bbox2 seen = map->GetMapVisibleBounds();
			map->ZoomShowSel(scale);
			return map->GetMapVisibleBounds() == seen;
		};
		int undos = CountUndos(doc);
		ClickProblem(dialog, "Two are wrong");
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QCOMPARE(CountUndos(doc), undos + 1);
		vector<string> names;
		doc.d->GetUndoMgr()->GetUndoNames(names);
		QVERIFY(std::count(names.begin(), names.end(), "Select Invalid") == 1);
		QVERIFY(map->GetMapVisibleBounds() == before);
		QVERIFY(zoom->isEnabled() && out->isEnabled() && zoom->isDefault());
		QTest::mouseClick(zoom, Qt::LeftButton);
		QVERIFY(!(map->GetMapVisibleBounds() == before) && zoomed(1.05));
		QTest::mouseClick(out, Qt::LeftButton);
		QVERIFY(zoomed(1.05 * 1.4) && !zoomed(1.05));
		QTest::mouseClick(out, Qt::LeftButton);
		QVERIFY(zoomed(1.05 * 1.4 * 1.4));
		ClickProblem(dialog, "Odd taxiway");
		ClickProblem(dialog, "Two are wrong");
		QTest::mouseClick(out, Qt::LeftButton);
		QVERIFY(zoomed(1.05 * 1.4));							// starts anew with each row
		undos = CountUndos(doc) - 1;
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		list->setFocus();										// with the focus on "Zoom Out" Return would press that
		QTRY_VERIFY(list->hasFocus());
		QTest::keyClick(list, Qt::Key_Return);
		QVERIFY(zoomed(1.05));
		map->ZoomShowSel(3);
		QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualRect(Row(dialog, "Two are wrong", 2)).center());
		QVERIFY(zoomed(1.05));
		QCOMPARE(CountUndos(doc), undos + 1);

		doc.Select("Taxi");
		undos = CountUndos(doc);
		QTest::mouseClick(zoom, Qt::LeftButton);
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QVERIFY(zoomed(1.05));
		QTest::mouseClick(zoom, Qt::LeftButton);
		QCOMPARE(CountUndos(doc), undos + 1);
		doc.Select("Taxi");
		QTest::mouseClick(out, Qt::LeftButton);
		QCOMPARE(Selected(doc), string("Hangar Tower"));

		doc.Select("Taxi");
		undos = CountUndos(doc);
		ClickProblem(dialog, "Two are wrong");					// is still the selected row
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QCOMPARE(CountUndos(doc), undos + 1);

		ClickProblem(dialog, "Odd taxiway", Qt::ControlModifier);
		QCOMPARE(Selected(doc), string("Hangar Taxi Tower"));
		undos = CountUndos(doc);
		QLineEdit * search = dialog->findChild<QLineEdit *>("search");
		search->setFocus();
		QTRY_VERIFY(search->hasFocus());
		QTest::keyClicks(search, "wr");
		QCOMPARE(Selected(doc), string("Hangar Tower"));		// else Delete would hit what isn't highlighted
		QCOMPARE(CountUndos(doc), undos + 1);
		QVERIFY(search->hasFocus() && zoom->isEnabled());
		QTest::keyClicks(search, "ong");
		QCOMPARE(CountUndos(doc), undos + 1);
		Search(dialog, "off");									// no row is left
		QVERIFY(!zoom->isEnabled() && !out->isEnabled());
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QCOMPARE(CountUndos(doc), undos + 1);

		string name;
		int check = 0;
		QTRY_VERIFY(XWin::IsDialogActive());
		QCOMPARE(doc.w->MenuQuery(gui_Undo, name, check), !APL);
	}

	void validateRowAfterEdits()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		auto remove = [&](const char * what) { doc.Select(what); doc.w->MenuPicked(gui_Clear); };
		remove("Hangar");
		QVERIFY(dialog && !doc.Find("Hangar"));
		ClickProblem(dialog, "Two are wrong");
		QCOMPARE(Selected(doc), string("Tower"));

		remove("Tower");
		doc.Select("Taxi");
		QPushButton * zoom = Button(dialog, "Zoom to Issue");
		QPushButton * out = Button(dialog, "Zoom Out");
		const QString counts = Summary(dialog), gone = "The objects of this row no longer exist. Validate again.";
		WED_MapPane * map = doc.w->GetMapPane();
		map->ZoomShowSel(3);
		const Bbox2 before = map->GetMapVisibleBounds();
		int undos = CountUndos(doc);
		QVERIFY(zoom->isEnabled() && counts != gone);
		QTest::mouseClick(out, Qt::LeftButton);					// the row was selected before its last object was deleted
		QCOMPARE(Summary(dialog), gone);
		QVERIFY(Selected(doc).empty() && !zoom->isEnabled() && !out->isEnabled());
		QCOMPARE(CountUndos(doc), undos + 1);
		QVERIFY(map->GetMapVisibleBounds() == before);
		ClickProblem(dialog, "Odd taxiway");
		QVERIFY(Summary(dialog) == counts && zoom->isEnabled() && out->isEnabled());
		QCOMPARE(Selected(doc), string("Taxi"));
		undos = CountUndos(doc);
		ClickProblem(dialog, "Not in an airport");
		QCOMPARE(Summary(dialog), gone);
		QVERIFY(Selected(doc).empty() && !zoom->isEnabled() && !out->isEnabled());
		ClickProblem(dialog, "Two are wrong");
		QCOMPARE(Summary(dialog), gone);
		QCOMPARE(CountUndos(doc), undos + 1);
		ClickProblem(dialog, "Not in an airport", Qt::ControlModifier);
		QCOMPARE(Summary(dialog), QString("The objects of these rows no longer exist. Validate again."));
		Search(dialog, "wrong");
		QCOMPARE(Summary(dialog), gone);
		QVERIFY(!zoom->isEnabled() && !out->isEnabled());
		Search(dialog, "odd");
		QCOMPARE(Summary(dialog), counts);						// no row is selected any more
		Search(dialog, "");
		ClickProblem(dialog, "Two are wrong");
		QVERIFY(map->GetMapVisibleBounds() == before);

		while (!doc.Find("Hangar")) { QVERIFY(doc.d->GetUndoMgr()->HasUndo()); doc.d->GetUndoMgr()->Undo(); }
		QVERIFY(doc.Find("Tower"));
		ClickProblem(dialog, "Two are wrong");					// is still the selected row
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QVERIFY(Summary(dialog) == counts && zoom->isEnabled() && out->isEnabled());
	}

	void validateClickKeepsTypedText_data()
	{
		QTest::addColumn<bool>("other_window");					// was active since
		QTest::newRow("at once") << false;
		QTest::newRow("after another document") << true;
	}
	void validateClickKeepsTypedText()
	{
		QFETCH(bool, other_window);
		Doc other = NewDoc(), doc = NewDoc();
		FILL(doc);
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		Front(doc);
		doc.Select("Tower");
		QTest::qWait(50);
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.text_val == "Tower"; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.Type("Typed");
		QVERIFY(!doc.Find("Typed"));
		if (other_window) Front(other);
		dialog->activateWindow();
		QVERIFY(QTest::qWaitForWindowFocused(dialog));
		QVERIFY(!doc.Find("Typed"));							// what saves it is the click
		ClickProblem(dialog, "Odd taxiway");
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
		QCOMPARE(Selected(doc), string("Taxi"));
		Front(doc);
		doc.Key(Qt::Key_D, Qt::ControlModifier);				// the keys go to the document again
		QCOMPARE(Selected(doc), string());
	}

	void validateAgain()
	{
		Doc doc = NewDoc();
		FILL(doc);
		gApplication->MenuPicked(doc.w, wed_Validate);
		QPointer<QDialog> first = ShownDialog();
		QVERIFY(first && first->parentWidget() == ImplOf(doc.w));
		gApplication->MenuPicked(doc.w, wed_Validate);
		QPointer<QDialog> second = ShownDialog();
		QVERIFY(second && second == first);
		QVERIFY(sAlerts.isEmpty());
		WED_ValidateApt(doc.d, nullptr, nullptr, true);			// as the MCP server does it
		QVERIFY(second && second->isVisible());
		while (doc.d->GetUndoMgr()->HasUndo()) doc.d->GetUndoMgr()->Undo();
		gApplication->MenuPicked(doc.w, wed_Validate);
		QVERIFY(!second && !AnyDialog());
		QCOMPARE(sAlerts, QStringList("Your layout is valid - no problems were found."));
	}

	void validateAgainKeepsTheList()
	{
		Doc other = NewDoc(), doc = NewDoc();
		FILL(doc);
		Front(doc);
		validation_error_vector msgs;
		for (int n = 0; n < 200; ++n)
			msgs.push_back(validation_error_t((n % 2 ? "odd " : "even ") + to_string(1000 + n), n < 100 ? err_truck_custom : warn_airport_name_style, doc.Find("Tower"), nullptr));
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		dialog->resize(dialog->width() + 60, dialog->height() + 40);
		QTRY_COMPARE(dialog->windowHandle()->size(), dialog->size());
		list->header()->resizeSection(1, 200);
		list->sortByColumn(2, Qt::DescendingOrder);
		Search(dialog, "odd");
		ClickProblem(dialog, "odd 1199");
		QCOMPARE(Selected(doc), string("Tower"));
		doc.Select("Taxi");
		list->verticalScrollBar()->setValue(40);
		QCOMPARE(list->verticalScrollBar()->value(), 40);
		const QRect place = dialog->geometry();
		const int undos = CountUndos(doc);

		msgs.erase(msgs.begin());
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QVERIFY(dialog && ShownDialog() == dialog);
		QTest::qWait(50);
		QCOMPARE(dialog->geometry(), place);
		QCOMPARE(list->verticalScrollBar()->value(), 40);
		QCOMPARE(dialog->findChild<QLineEdit *>("search")->text(), QString("odd"));
		QCOMPARE(list->model()->rowCount(), 100);
		QCOMPARE(list->columnWidth(1), 200);
		QCOMPARE(list->model()->index(0, 2).data().toString(), QString("odd 1199"));
		QVERIFY(!list->selectionModel()->hasSelection() && !Button(dialog, "Zoom to Issue")->isEnabled());
		QVERIFY(Selected(doc) == "Taxi" && CountUndos(doc) == undos);
		QVERIFY2(Summary(dialog).startsWith("99 errors, 100 warnings. Checked again at "), qPrintable(Summary(dialog)));
		ClickProblem(dialog, "odd 1001");						// the row numbers are those of the new list
		QCOMPARE(Selected(doc), string("Tower"));
		const QString last = Summary(dialog);
		QTest::qWait(1100);
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QVERIFY(Summary(dialog) != last);						// also if nothing else has changed
		Search(dialog, "");
		QTRY_VERIFY(list->verticalScrollBar()->maximum() > 150);
		list->verticalScrollBar()->setValue(150);
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QTest::qWait(50);
		QCOMPARE(list->verticalScrollBar()->value(), 150);

		WED_ShowValidateList(other.d, other.w->GetMapPane(), msgs, validate_only);
		QVERIFY(!dialog && ShownDialog());
	}

	void validateFocusStaysInList_data()						// when the zoom button that has it is disabled
	{
		QTest::addColumn<bool>("again");
		QTest::newRow("objects gone") << false;
		QTest::newRow("validated again") << true;
	}
	void validateFocusStaysInList()
	{
		QFETCH(bool, again);
		Doc doc = NewDoc();
		FILL(doc);
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		ClickProblem(dialog, "Two are wrong");
		QPushButton * button = Button(dialog, again ? "Zoom to Issue" : "Zoom Out");
		if (again)
		{
			button->setFocus();									// a click doesn't do that in the Mac's style
			QTRY_VERIFY(button->hasFocus());
			Front(doc);
			QVERIFY(ShowProblems(doc) == dialog);
		}
		else
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			doc.Select("Tower");
			doc.w->MenuPicked(gui_Clear);
			QTest::mouseClick(button, Qt::LeftButton);
		}
		QVERIFY(!button->isEnabled());
		QTRY_VERIFY(list->hasFocus());
		QTest::keyClick(dialog->focusWidget(), Qt::Key_Return);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible());
		QTest::keyClick(dialog->focusWidget(), Qt::Key_Down);
		QCOMPARE(list->currentIndex().row(), again ? 0 : 1);
		QCOMPARE(list->selectionModel()->selectedRows().size(), 1);
		QVERIFY(list->hasFocus());
	}

	void validateAgainWhileMinimized()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		dialog->showMinimized();
		// Wayland doesn't say that a window is minimized. Newer systems say that it isn't seen, though a frame that is still under way undoes that for
		// a moment; KWin 5.24 doesn't say anything.
		auto away = [&] { return !dialog->windowHandle()->isExposed(); };
		if (doc.w->HasKnownPosition())	QTRY_VERIFY(dialog->isMinimized() && away());
		else							(void) QTest::qWaitFor(away, 1000);
		Front(doc);												// openbox and others minimize the two together, and bring them back so
		if (!doc.w->HasKnownPosition())	(void) QTest::qWaitFor(away, 1000);
#if IBM
		QVERIFY(dialog->isMinimized());							// it stays so
#endif
		const QString state = QDebug::toString(dialog->windowState()) + (dialog->isVisible() ? ", visible" : ", hidden") + (away() ? ", away" : ", exposed");
		QDialog * shown = ShowProblems(doc);					// waits until it has the focus
		QVERIFY2(shown == dialog, qPrintable(QString(shown ? "another list" : "no list with the focus") + "; before: " + state));
		QVERIFY(!dialog->isMinimized());
		QTRY_VERIFY(dialog->windowHandle()->isExposed());
	}

	void validateKeys()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		QCOMPARE(dialog->focusWidget(), list);
		QTRY_VERIFY(list->hasFocus());
		QVERIFY(!list->selectionModel()->hasSelection());
		QTest::keyClick(dialog->focusWidget(), Qt::Key_Down);
		QCOMPARE(list->currentIndex().row(), 0);				// not the second
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QTest::keyClick(dialog->focusWidget(), Qt::Key_Down);
		QCOMPARE(Selected(doc), string("Taxi"));
		const int undos = CountUndos(doc);
		QTest::keyClick(dialog->focusWidget(), Qt::Key_N);
		QTest::keyClick(dialog->focusWidget(), Qt::Key_O);
		QCOMPARE(dialog->findChild<QLineEdit *>("search")->text(), QString("no"));
		QVERIFY(Selected(doc) == "Taxi" && CountUndos(doc) == undos);
	}

	void validateOnExport()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_MapPane * map = doc.w->GetMapPane();
		const string exported = gPackageMgr->ComputePath(doc.name, "Earth nav data/apt.dat");
		auto summary = [] { QDialog * d = ShownDialog(); return d ? Summary(d) : QString("no list"); };
		QVERIFY(!WED_DoExportPack(doc.d, map));						// the facade has no resource
		QVERIFY2(summary().startsWith("Nothing was exported: fix the errors first. 2 errors, 2 warnings. "), qPrintable(summary()));
		QVERIFY(!FILE_exists(exported.c_str()));
		WED_DoExportApt(doc.d, map);
		QVERIFY2(summary().startsWith("Nothing was exported: fix the errors first. 2 errors, 2 warnings. "), qPrintable(summary()));
		delete ShownDialog();
		QVERIFY(!WED_DoExportPack(doc.d, map, true));
		QCOMPARE(summary(), QString("no list"));

		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		QVERIFY(WED_DoExportPack(doc.d, map));
		QVERIFY2(summary().startsWith("These are only warnings. They don't stop the export. ") && summary().contains(" warning"), qPrintable(summary()));
		QVERIFY(FILE_exists(exported.c_str()));
		delete ShownDialog();
		QVERIFY(WED_DoExportPack(doc.d, map, true));
		QCOMPARE(summary(), QString("no list"));
		QVERIFY(sAlerts.isEmpty());
	}

	void gatewayAndValidateWindowsClose_data()
	{
		QTest::addColumn<QString>("what");
		QTest::newRow("validate") << "validate";
		QTest::newRow("apt import") << "apt import";
#if HAS_GATEWAY
		QTest::newRow("gateway import") << "gateway";
		QTest::newRow("gateway export") << "export";
		QTest::newRow("metadata") << "metadata";
#endif
	}

	void gatewayAndValidateWindowsClose()
	{
		QFETCH(QString, what);
		QTemporaryDir dir;
		Doc doc = NewDoc();
		FILL(doc);
		if (what == "validate")
			doc.Key(Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
		else if (what == "apt import")
		{
			sFilesAnswer << AptFile(dir);
			WED_DoImportApt(doc.d, doc.d->GetArchive(), doc.w->GetMapPane());
		}
#if HAS_GATEWAY
		else if (what == "gateway")
			WED_DoImportFromGateway(doc.d, [](const set<int>&) { });
		else if (what == "export" || what == "metadata")
		{
			SELECT_AIRPORT(doc, "XTST");
			if (what == "export")	WED_DoExportToGateway(doc.d);
			else					WED_DoUpdateMetadata(doc.d);
		}
#endif
		QPointer<QDialog> window = ShownDialog();
		QVERIFY(window);
		QVERIFY(QTest::qWaitForWindowExposed(window->windowHandle()));
		QVERIFY(window->windowFlags() & Qt::WindowCloseButtonHint);
		CloseBox(window);
		QTRY_VERIFY(!window);
		QVERIFY(doc.IsOpen());
	}

	void dialogEndsWithItsDocument_data()
	{
		QTest::addColumn<QString>("what");
		QTest::newRow("apt import") << "apt import";
		QTest::newRow("validate") << "validate";
#if HAS_GATEWAY
		QTest::newRow("gateway import") << "gateway";
		QTest::newRow("gateway export") << "export";
		QTest::newRow("gateway export, at once") << "export at once";
		QTest::newRow("gateway upload") << "upload";
		QTest::newRow("metadata") << "metadata";
		QTest::newRow("metadata, at once") << "metadata at once";
#endif
	}
	void dialogEndsWithItsDocument()				// also in the middle of a download, and nothing is asked for after it
	{
		QFETCH(QString, what);
		QTemporaryDir dir;
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		std::unique_ptr<ExtraLibrary> lib;
		if (what == "upload") lib.reset(new ExtraLibrary(X_PLANES_LIBRARY));
#endif
		Doc doc = NewDoc();
		if (what != "upload")
		{
			FILL(doc);
			SELECT_AIRPORT(doc, "XTST");
		}
		int asked = 0;
		WED_Download::sAsk = [&](const WED_file_cache_request&) { ++asked; return Loading(10); };
		if (what == "apt import")
		{
			sFilesAnswer << AptFile(dir);
			WED_DoImportApt(doc.d, doc.d->GetArchive(), doc.w->GetMapPane());
		}
		else if (what == "validate") gApplication->MenuPicked(doc.w, wed_Validate);
#if HAS_GATEWAY
		else if (what == "gateway")	gApplication->MenuPicked(doc.w, wed_ImportGateway);
		else if (what.startsWith("export"))	WED_DoExportToGateway(doc.d);
		else if (what == "upload")
		{
			GATEWAY_READY(doc);
			WED_Download::sAsk = nullptr;
			sConfirmAnswer = 1;
			const size_t uploads = sGateway->Uploads().size();
			QDialog * dialog = ExportToGateway(doc);
			QVERIFY(dialog);
			FillIn(dialog);
			sGateway->hold = true;							// until init of the next test
			QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
			QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		}
		else						WED_DoUpdateMetadata(doc.d);
#endif
		QPointer<QDialog> window = ShownDialog();
		QVERIFY(window);
		const bool at_once = what.endsWith("at once");
		if (!at_once)
		{
			QVERIFY(QTest::qWaitForWindowExposed(window->windowHandle()));
			doc.d->Save();									// its messages leave the dialog alone
			QTest::qWait(300);
			QVERIFY(window && (asked > 1 || !(what == "gateway" || what == "export" || what == "metadata")));
		}
		const int before_closing = asked;
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!window && !doc.IsOpen());
		QTest::qWait(300);
		QCOMPARE(asked, before_closing);
		QVERIFY(!at_once || !asked);
		QVERIFY(!QApplication::activeModalWidget());		// else no window takes the mouse any more
		Start start(mStart);
	}

	void aboutDialog()
	{
		Doc doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_About);
		QPointer<QDialog> about = ShownDialog();
		QVERIFY(about && about->parentWidget() == ImplOf(doc.w));
		QTRY_COMPARE(QApplication::activeWindow(), about.data());
		gApplication->HandleCommand(gui_About);
		QCOMPARE(ShownDialog(), about.data());
		QLabel * text = about->findChild<QLabel *>("text");
		QVERIFY(text);
		for (const char * part : { WED_VERSION_STRING, WED_COPYRIGHT_STRING, QTCORE_VERSION_STR, "LGPL version 3", "openstreetmap.org/copyright", "esri.com" })
			QVERIFY2(text->text().contains(part), part);
		QTest::keyClick(about, Qt::Key_Escape);
		gApplication->HandleCommand(gui_About);				// before the event loop deletes the closed one
		QVERIFY(ShownDialog() && ShownDialog() != about.data());
		QTRY_VERIFY(!about);
		QVERIFY(ShownDialog());
	}

	void aboutText()
	{
		gApplication->HandleCommand(gui_About);
		QVERIFY(ShownDialog());
		QLabel * text = ShownDialog()->findChild<QLabel *>("text");
		QVERIFY(text);
		const QImage before = text->grab().toImage();
		QPalette colors = QApplication::palette();
		colors.setColor(QPalette::Link, QColor(255, 0, 255));
		QApplication::setPalette(colors);						// as when the desktop changes from light to dark
		QCoreApplication::processEvents();
		const QImage after = text->grab().toImage();
		delete ShownDialog();
		gApplication->HandleCommand(gui_About);					// a new one has the right colors anyway
		text = ShownDialog() ? ShownDialog()->findChild<QLabel *>("text") : nullptr;
		const QImage expected = text ? text->grab().toImage() : QImage();
		QApplication::setPalette(QPalette());
		QVERIFY(text);
		QVERIFY(after != before && after == expected);

		text->setFocus();
		QKeyEvent copy(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);		// the Mac asks before its menu bar takes the key
		copy.ignore();
		QCoreApplication::sendEvent(text, &copy);
		QVERIFY(copy.isAccepted());
		text->setSelection(0, 11);
		QTest::keyClick(text, Qt::Key_C, Qt::ControlModifier);
		QCOMPARE(QGuiApplication::clipboard()->text(), QString("WorldEditor"));
	}

	void dialogGoesWithItsWindow()
	{
		Doc doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_About);
		QPointer<QDialog> about = ShownDialog();
		QVERIFY(about);
		doc.d->TryClose();
		QTRY_VERIFY(!doc.IsOpen() && !about);
		ImplOf(mStart)->activateWindow();
		QTRY_COMPARE(QApplication::activeWindow(), ImplOf(mStart));
		gApplication->HandleCommand(gui_About);
		QVERIFY(ShownDialog() && ShownDialog()->parentWidget() == ImplOf(mStart));
	}

	// On the Mac the menu bar works all the same. Elsewhere a click on it means the document, and on Wayland its window becomes active only later.
	void noCommandsUnderDialog()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		string name;
		int check = 0;
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
		gApplication->HandleCommand(gui_About);
		QTRY_VERIFY(XWin::IsDialogActive());
		QCOMPARE(doc.w->MenuQuery(gui_Clear, name, check), !APL);
		QVERIFY(doc.w->MenuQuery(gui_Quit, name, check));
		string before = doc.Content();
		QTest::keyClick(ShownDialog(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);		// Create Airport
		QTest::qWait(50);
		QVERIFY(doc.Content() == before);
		ShownDialog()->close();
		QTRY_VERIFY(!XWin::IsDialogActive());
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
	}

	void settingsApplyAtOnce()
	{
		KeepSettings keep;
		gIsFeet = gInfoDMS = gModeratorMode = 0; gOrthoExport = 1; gFontSize = 12; gCustomSlippyMap = "";
		Doc other = NewDoc(), doc = NewDoc();
		Front(doc);
		gApplication->HandleCommand(gui_Prefs);
		QPointer<QDialog> d = ShownDialog();
		QVERIFY(d);
		QTRY_COMPARE(QApplication::activeWindow(), d.data());
		QVERIFY(d->findChild<QRadioButton *>("meters")->isChecked() && d->findChild<QRadioButton *>("degrees")->isChecked());
		QVERIFY(d->findChild<QCheckBox *>("ortho_dds")->isChecked() && !d->findChild<QCheckBox *>("moderator")->isChecked());

		QDialogButtonBox * buttons = d->findChild<QDialogButtonBox *>();
		const int below = d->height() - buttons->geometry().bottom();
		d->resize(d->width(), d->height() + 150);
		QTRY_COMPARE(d->height() - buttons->geometry().bottom(), below);

		Paints draws, other_draws;								// see previewIsDrawnForEachSelection
		ImplOf(doc.w)->content->installEventFilter(&draws);
		ImplOf(other.w)->content->installEventFilter(&other_draws);
		auto drawn = [&](std::function<void()> change)
		{
			QTest::qWait(300);
			draws.count = other_draws.count = 0;
			change();
			return QTest::qWaitFor([&] { return draws.count > 0 && other_draws.count > 0; });
		};
		QVERIFY(drawn([&] { d->findChild<QRadioButton *>("feet")->click(); }));
		QVERIFY(drawn([&] { d->findChild<QRadioButton *>("dms")->click(); }));
		QVERIFY(drawn([&] { d->findChild<QSpinBox *>("font_size")->setValue(16); }));
		QCOMPARE(GUI_GetFontSize(font_UI_Basic), 16.0f);
		d->findChild<QCheckBox *>("ortho_dds")->click();
		d->findChild<QCheckBox *>("moderator")->click();
		QLineEdit * url = d->findChild<QLineEdit *>("tile_url");
		QVERIFY(url->toolTip().contains("Custom"));
		url->setFocus();
		QTest::keyClicks(url, "http://a.b/${z} \\=");
		QTest::keyClick(d, Qt::Key_Escape);						// straight after typing
		QTRY_VERIFY(!d);

		WED_Document::WriteGlobalPrefs();
		auto stored = [](const char * key) { return string(GUI_GetPrefString("preferences", key, "?")); };
		QCOMPARE(stored("use_feet"), string("1"));
		QCOMPARE(stored("InfoDMS"), string("1"));
		QCOMPARE(stored("FontSize"), string("16"));
		QCOMPARE(stored("OrthoExport"), string("0"));
		QCOMPARE(stored("CustomSlippyMap"), string("http://a.b/${z} \\="));
		QCOMPARE(gModeratorMode, 1);

		gApplication->HandleCommand(gui_Prefs);
		d = ShownDialog();
		QVERIFY(d && d->findChild<QCheckBox *>("moderator")->isChecked() && d->findChild<QRadioButton *>("feet")->isChecked());
		url = d->findChild<QLineEdit *>("tile_url");
		url->setFocus();
		QTest::keyClicks(url, "x");
		doc.d->TryClose();										// the dialog goes with its document
		QTRY_VERIFY(!d);
		QCOMPARE(gCustomSlippyMap, string("http://a.b/${z} \\=x"));
	}

	void unitChangeEndsOpenEdits_data()
	{
		QTest::addColumn<QString>("title");
		QTest::addColumn<bool>("to_feet");
		for (const char * title : { "Width", "Length" })
		{
			QTest::addRow("%s, to feet", title) << title << true;
			QTest::addRow("%s, to meters", title) << title << false;
		}
	}
	void unitChangeEndsOpenEdits()							// their text is meant in the old unit
	{
		QFETCH(QString, title);
		QFETCH(bool, to_feet);
		KeepSettings keep;
		gIsFeet = !to_feet;
		Doc docs[3] = { NewDoc(), NewDoc(), NewDoc() };		// typed; nothing typed; nothing typed, and in front
		auto length = [&](const Doc& d)						// in meters
		{
			PropertyVal_t v;
			WED_Thing * t = d.Find("09/27");
			t->GetNthProperty(t->FindProperty(title.toLatin1()), v);
			return v.double_val * (gIsFeet ? 0.3048 : 1.0);
		};
		double want[3], before = 0;
		for (int n = 0; n < 3; ++n)
		{
			Front(docs[n]);
			FILL(docs[n]);
			Json::Value rwy, end, all;
			rwy["class"] = "WED_Runway";
			rwy["props"]["hierarchy.name"] = "09/27";
			rwy["props"]["line.width"] = 45.0;
			end["class"] = "WED_RunwayNode";
			end["props"]["point.latitude"] = 42.0;
			for (double lon : { -71.01, -70.99 }) { end["props"]["point.longitude"] = lon; rwy["children"].append(end); }
			all.append(rwy);
			map<string, int> refs;
			vector<int> ids;
			WED_MCPError err;
			WED_Thing * apt = WED_GetCurrentAirport(docs[n].d);
			apt->StartCommand("Runway");
			QVERIFY(WED_MCP_InjectObjects(apt, 0, all, refs, ids, err));
			apt->CommitCommand();
			docs[n].Select("09/27");
			QTest::qWait(50);
			want[n] = length(docs[n]);
			QPoint cell = FindCell(docs[n], [&](const GUI_CellContent& c, const string&)
				{ return c.content_type == gui_Cell_Double && fabs(c.double_val * (gIsFeet ? 0.3048 : 1.0) - want[n]) < 0.01; });
			QVERIFY(!cell.isNull());
			Click(docs[n], cell);
			if (n == 0) { docs[n].Type("30"); before = want[n]; want[n] = to_feet ? 30 : 30 * 0.3048; }
		}
		gApplication->HandleCommand(gui_Prefs);
		QVERIFY(ShownDialog());
		WaitForSystem(ShownDialog());						// as for a user: then a document becomes active after it, which it needs, see GUI_TextTable::EndAllEdits
		ShownDialog()->findChild<QRadioButton *>(to_feet ? "feet" : "meters")->click();
		QCOMPARE(gIsFeet, int(to_feet));
		ShownDialog()->close();
		for (int n = 2; n >= 0; --n)
		{
			Front(docs[n]);
			docs[n].Key(Qt::Key_Return);
			QVERIFY2(fabs(length(docs[n]) - want[n]) < 0.06, qPrintable(QString("document %1: %2 m, not %3").arg(n).arg(length(docs[n])).arg(want[n])));
		}
		docs[0].Key(Qt::Key_Z, Qt::ControlModifier);		// one step, and only in this document
		want[0] = before;
		for (int n = 0; n < 3; ++n)
			QVERIFY2(fabs(length(docs[n]) - want[n]) < 0.06, qPrintable(QString("document %1 after undo: %2 m, not %3").arg(n).arg(length(docs[n])).arg(want[n])));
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

		// Without a selection the preview is empty, and the map keeps what it has
		Preview preview(doc);
		lib.Toggle("b");
		lib.Pick("three.fac");
		QCOMPARE(preview.Shows(), string("test/b/three.fac"));
		lib.Pick("three.fac", Qt::ControlModifier);
		QVERIFY(!lib.IsSelected("three.fac"));
		QCOMPARE(preview.Shows(), string());
		QCOMPARE(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()), string("Facades"));
	}

	void libraryTellsMapAndPreview()						// folders and the two top rows reach only the preview
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		const int marquee = pane->CountTools() - 1;
		pane->SetCurrentTool(marquee);
		for (auto [row, shows] : { pair("a", "test/a"), pair("Library", "Library"), pair("test", "test"), pair("Local", "Local") })
		{
			lib.Pick(row);
			QVERIFY(lib.IsSelected(row));
			QCOMPARE(preview.Shows(), string(shows));
			QCOMPARE(pane->GetCurrentTool(), marquee);
		}

		// A second click on the selected item reaches neither
		lib.Pick("three.fac");
		QVERIFY(pane->GetCurrentTool() != marquee);
		pane->SetCurrentTool(marquee);
		Library::Click(preview.variant, preview.variant->rect().center());
		QCOMPARE(preview.variant->text(), QString("2/2"));
		lib.Pick("three.fac");
		QVERIFY(lib.IsSelected("three.fac"));
		QCOMPARE(pane->GetCurrentTool(), marquee);
		QCOMPARE(preview.variant->text(), QString("2/2"));
	}

	void previewWithoutResource_data()
	{
		QTest::addColumn<QString>("item");
		QTest::addColumn<bool>("deselect");
		QTest::newRow("deselected polygon") << "good.pol" << true;
		QTest::newRow("bad polygon") << "bad.pol" << false;
		QTest::newRow("bad forest") << "bad.for" << false;
		QTest::newRow("agp without tiles") << "empty.agp" << false;
		QTest::newRow("network without roads") << "empty.net" << false;
		QTest::newRow("deselected facade") << "three.fac" << true;
		QTest::newRow("deselected folder") << "a" << true;
		QTest::newRow("folder without pictures") << "test" << false;
		QTest::newRow("top folder") << "Library" << false;		// the library manager doesn't know this one
	}
	void previewWithoutResource()							// drawing it and using the mouse in it used to crash
	{
		QFETCH(QString, item);
		QFETCH(bool, deselect);
		const QByteArray name = item.toUtf8();
		ExtraLibrary extra({
			{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/c/good.pol good.pol\nEXPORT test/c/bad.pol bad.pol\nEXPORT test/c/bad.for bad.for\n"
								"EXPORT test/c/empty.agp empty.agp\nEXPORT test/c/empty.net empty.net\n" },
			{ "good.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP none.png\nSCALE 10 10\n" },
			{ "bad.pol",		"nothing\n" },
			{ "bad.for",		"nothing\n" },
			{ "empty.agp",		"A\n1000\nAG_POINT\n" },
			{ "empty.net",		"A\n800\nROADS\n" } });
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		lib.Pick(name);
		QVERIFY(lib.IsSelected(name));
		QTest::qWait(100);
		if (deselect)
		{
			lib.Pick(name, Qt::ControlModifier);
			QVERIFY(!lib.IsSelected(name));
			QTest::qWait(100);
		}
		const QPoint at = preview.view->rect().center();
		Library::Click(preview.view, at);
		for (Qt::MouseButton button : { Qt::LeftButton, Qt::RightButton }) preview.Drag(button, at, at + QPoint(20, 20));
		QWheelEvent wheel(at, preview.view->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
		QCoreApplication::sendEvent(preview.view, &wheel);
		QTest::qWait(100);
		QVERIFY(!preview.variant->isVisible());
		QCOMPARE(lib.list->selectionModel()->hasSelection(), !deselect);		// no picture of a folder is left to click
		if (item.startsWith("empty")) QVERIFY(preview.info->text().startsWith("No preview for this"));
		if (item == "test" || item == "Library") QCOMPARE(preview.info->text(), QString("No previews for this folder available"));
	}

	void previewLongTextIsCut()								// WED puts it together in buffers of 120 bytes
	{
		// So long that a write after the end of it is outside of the stack and crashes. A shorter one only damages other variables.
		const QByteArray road = QByteArray("A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n#VROAD ") + QByteArray(1000000, 'x') + "\nROAD_DRAPED 0 1 0 0\nROAD_DRAPE_CHOICE 0 7\n";
		const QByteArray big(38, '9');
		const QByteArray agp = "A\n1000\nAG_POINT\n\nTEXTURE_SCALE 10 10\nTEXTURE_WIDTH 10\nOBJECT one.obj\nTILE 0 0 10 10\nOBJ_SCRAPER 5 5 0 0 1 " + big + " " + big + "\n";
		ExtraLibrary extra({
			{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/c/long.net long.net\nEXPORT test/c/long.agp long.agp\n" },
			{ "one.obj",		"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT 0 0 0 0 0 1 0 0\nVT 9 0 0 0 0 1 1 0\nVT 0 9 0 0 0 1 0 1\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n" },
			{ "long.net",		road.constData() },
			{ "long.agp",		agp.constData() } });
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		lib.Pick("long.net");
		QCOMPARE(preview.info->text(), "Road #7 '" + QString(110, 'x') + "\nTotal 1 vroad, 1 road types");
		lib.Pick("long.agp");
		QVERIFY2(preview.info->text().startsWith("max h=9") && preview.info->text().contains(", set_AGL 1"), qPrintable(preview.info->text()));
		QCOMPARE(preview.info->text().size(), 119);
	}

	void previewDrag()										// left turns the object, right changes its size: up is higher, right is wider
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("three.fac");
		Preview preview(doc);
		QTest::qWait(100);
		auto size = [&](const char * what)
		{
			const QRegularExpressionMatch m = QRegularExpression(QString("@ %1=(\\d+)").arg(what)).match(preview.info->text());
			return m.hasMatch() ? m.captured(1).toInt() : -1;
		};
		const int w = size("w"), h = size("h");
		QVERIFY2(w > 10 && h > 5, qPrintable(preview.info->text()));
		const QPoint at = preview.view->rect().center();
		const QImage before = preview.view->grabFramebuffer();
		preview.Drag(Qt::LeftButton, at, at + QPoint(40, -40));
		QCOMPARE(size("w"), w);
		QCOMPARE(size("h"), h);
		QVERIFY(preview.view->grabFramebuffer() != before);
		preview.Drag(Qt::RightButton, at, at + QPoint(0, -40));
		QCOMPARE(size("w"), w);
		QCOMPARE(size("h"), h + 4);
		preview.Drag(Qt::RightButton, at, at + QPoint(40, 0));
		QCOMPARE(size("w"), w + 8);
		QCOMPARE(size("h"), h + 4);
		preview.Drag(Qt::RightButton, at, at + QPoint(-20, 20));
		QCOMPARE(size("w"), w + 4);
		QCOMPARE(size("h"), h + 2);
	}

	void previewZoomsAsMap()								// see wheelTurnedFast in test_xwin.cpp
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("three.fac");
		Preview preview(doc);
		QTest::qWait(100);
		auto zoomed = [&](int angle, int pixels)			// from the smallest picture
		{
			for (auto [a, p] : { pair(-120 * 30, 0), pair(angle, pixels) })
				QTest::wheelEvent(preview.view->window()->windowHandle(), preview.view->mapTo(preview.view->window(), preview.view->rect().center()), QPoint(0, a), QPoint(0, p));
			return preview.view->grabFramebuffer();
		};
		const QImage one = zoomed(120, 0), five = zoomed(120 * 5, 0);
		QVERIFY(one != five);
		QVERIFY(zoomed(120, 1) == one);
#if APL
		QVERIFY(zoomed(120, 100) == five);
#else
		QVERIFY(zoomed(120, 100) == one);
#endif
	}

	void previewFollowsLibrary()							// while its item stays selected
	{
		ExtraLibrary extra({ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT test/c/a.obj a.obj\nEXPORT test/c/f.fac f.fac\nEXPORT test/c/f.fac g.fac\n" } });
		auto change = [&](const char * exports)
		{
			QFile file(extra.dir.filePath("library.txt"));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(QByteArray("A\n800\nLIBRARY\n\n") + exports) > 0);
			file.close();
			gPackageMgr->Rescan(true);
		};
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		lib.Pick("f.fac");
		Library::Click(preview.variant, preview.variant->rect().center());
		QCOMPARE(preview.variant->text(), QString("2/2"));
		const int marquee = pane->CountTools() - 1;
		pane->SetCurrentTool(marquee);
		change("EXPORT test/c/f.fac f.fac\nEXPORT test/c/f.fac g.fac\nEXPORT test/c/f.fac h.fac\n");
		QCOMPARE(preview.variant->text(), QString("2/3"));
		Library::Click(preview.variant, preview.variant->rect().center());
		QCOMPARE(preview.variant->text(), QString("3/3"));
		change("EXPORT test/c/f.fac f.fac\nEXPORT test/c/f.fac g.fac\n");
		QCOMPARE(preview.variant->text(), QString("1/2"));
		change("EXPORT test/c/a.obj a.obj\n");
		QVERIFY(!preview.variant->isVisible());
		QCOMPARE(preview.info->text(), QString("This item is no longer in the library"));
		QCOMPARE(preview.Shows(), string("test/c/f.fac"));
		change("EXPORT test/c/a.obj a.obj\nEXPORT test/c/f.fac f.fac\nEXPORT test/c/f.fac g.fac\n");
		QCOMPARE(preview.variant->text(), QString("1/2"));
		QCOMPARE(pane->GetCurrentTool(), marquee);			// the map hears nothing of it

		lib.Pick("c");
		change("EXPORT test/c/b.obj b.obj\n");
		Library::Click(preview.view, preview.view->rect().center());
		QCOMPARE(preview.Shows(), string("test/c/b.obj"));
	}

	void previewClickOnTile_data()							// five columns of four rows, and the last three places are empty
	{
		QTest::addColumn<double>("x");						// 0 to 1, from the left and the bottom
		QTest::addColumn<double>("y");
		QTest::addColumn<QString>("picks");
		QTest::newRow("empty tile") << 0.9 << 0.1 << "";
		QTest::newRow("first") << 0.0 << 1.0 << "a.obj";
		QTest::newRow("last column") << 1.0 << 1.0 << "e.obj";
		QTest::newRow("last") << 0.3 << 0.0 << "q.obj";
	}
	void previewClickOnTile()
	{
		QFETCH(double, x);
		QFETCH(double, y);
		QFETCH(QString, picks);
		string library = "A\n800\nLIBRARY\n\n";
		for (char c = 'a'; c <= 'q'; ++c) library += string("EXPORT test/c/") + c + ".obj " + c + ".obj\n";
		ExtraLibrary extra({ { "library.txt", library.c_str() } });
		SetDefaultWindow(1000, 640);						// room for all tiles
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("c");
		Preview preview(doc);
		const int width = 300, height = 220;
		preview.view->setFixedSize(width, height);
		QTRY_COMPARE(preview.view->size(), QSize(width, height));
		// It has its size before the panel is as wide, and then the panel cuts it off
		auto seen = [&] { return QString("%1 of %2 is visible, the panel is %3").arg(QTest::toString(preview.view->visibleRegion().boundingRect()),
							QTest::toString(preview.view->size()), QTest::toString(preview.dock->geometry())); };
		QTRY_VERIFY2(preview.view->visibleRegion().boundingRect() == preview.view->rect(), qPrintable(seen()));
		// Where the line between the dock areas is one pixel wide, as on the Mac, Qt takes the mouse for it two pixels further (QDockAreaLayoutInfo::updateSeparatorWidgets)
		const int line = preview.view->window()->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, preview.view->window()) == 1 ? 2 : 0;
		const QPoint at(min<int>(lround(x * width), width - 1 - line), min<int>(lround((1 - y) * height), height - 1));
		QWidget * window = preview.view->window(), * under = window->childAt(preview.view->mapTo(window, at));
		Library::Click(preview.view, at);
		QVERIFY2(lib.IsSelected(picks.isEmpty() ? "c" : qPrintable(picks)), qPrintable(QString("shows %1; the click at %2 was on %3; %4").arg(
				 QString::fromStdString(preview.Shows()), QTest::toString(at), under ? under->metaObject()->className() : "nothing", seen())));
		QCOMPARE(preview.Shows(), picks.isEmpty() ? string("test/c") : "test/c/" + picks.toStdString());
	}

	void previewIsDrawnForEachSelection()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		Paints draws;
		preview.view->installEventFilter(&draws);
		auto pick = [&](const char * name, Qt::KeyboardModifiers m, const char * shows)
		{
			QTest::qWait(300);								// what was still to be drawn
			draws.count = 0;
			lib.Pick(name, m);
			QCOMPARE(preview.Shows(), string(shows));
			if (*shows)	QTRY_VERIFY2(draws.count > 0, name);
			else												// Qt doesn't paint what it covers. Its layout puts it there, a moment later.
				QTRY_VERIFY2(preview.hint->isVisible() && preview.hint->size() == preview.view->size(),
							 qPrintable(QString("%1: %2 over %3").arg(name, QTest::toString(preview.hint->geometry()), QTest::toString(preview.view->size()))));
		};
		pick("one.obj", Qt::NoModifier, "test/a/one.obj");
		pick("a", Qt::NoModifier, "test/a");
		pick("b", Qt::NoModifier, "test/b");
		pick("b", Qt::ControlModifier, "");
		pick("three.fac", Qt::NoModifier, "test/b/three.fac");
		pick("three.fac", Qt::ControlModifier, "");
	}

	void previewIsDrawnInNewWindow()						// on X11 it was black after a drag out of the window, and after one back into it
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("one.obj");
		Preview preview(doc);
		preview.dock->setFloating(true);
		const Qt::WindowFlags flags = preview.dock->windowFlags();
		Paints draws;
		preview.view->installEventFilter(&draws);
		auto drawn = [&](std::function<void()> change)
		{
			QTest::qWait(300);								// what was still to be drawn
			draws.count = 0;
			change();
			QTRY_VERIFY(draws.count >= 2);					// the first one makes the texture, which Qt shows only in the frame after that
		};
		for (Qt::WindowFlags f : { flags | Qt::X11BypassWindowManagerHint, flags })		// as Qt does it at the start and end of a drag
			drawn([&] { preview.dock->setWindowFlags(f); preview.dock->show(); });
		drawn([&] { preview.dock->setFloating(false); });
	}

	void previewBackgroundKeepsColor()						// also after the coloured box round a part of a texture
	{
		ExtraLibrary extra({
			{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/c/parts.pol parts.pol\n" },
			{ "parts.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP parts.png\nSCALE 10 10\n#subtex 0.25 0.25 0.75 0.75\n" } });
		QImage image(64, 64, QImage::Format_RGB32);
		image.fill(Qt::blue);
		QVERIFY(image.save(extra.dir.filePath("parts.png")));
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		lib.Pick("parts.pol");
		const QImage before = preview.view->grabFramebuffer();
		QVERIFY(before.pixelColor(before.rect().center()) == QColor(Qt::blue) && before.pixelColor(3, 3) != QColor(Qt::blue));
		Library::Click(preview.view, preview.view->rect().center());
		QVERIFY(preview.view->grabFramebuffer() != before);			// the box is there
		QCOMPARE(preview.view->grabFramebuffer().pixelColor(3, 3), before.pixelColor(3, 3));
	}

	void previewPanel_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::newRow("new") << "";
		QTest::newRow("layout from before the preview had a panel") << "AAAA/wAAAAH9AAAAAQAAAAAAAAEsAAADhPwCAAAAAfsAAAAOAGwAaQBiAHIAYQByAHkBAAAAFwAAA4QAAACeAP///wAABCYAAAOEAAAABAAAAAQAAAAIAAAACPwAAAACAAAAAAAAAAEAAAAUAHMAdAByAGkAcABfAGwAZQBmAHQDAAAAAP////8AAAAAAAAAAAAAAAEAAAABAAAAFgBzAHQAcgBpAHAAXwByAGkAZwBoAHQCAAAAAP////8AAAAAAAAAAA==";
	}
	void previewPanel()										// under the library, and the map has all of the rest
	{
		QFETCH(QString, stored);
		GUI_SetPrefString("qt", "document_panels", stored.toUtf8());
		SetDefaultWindow(1200, 760);						// so high that the preview gets all it wants
		Doc doc = NewDoc();
		Library lib(doc);
		Preview preview(doc);
		QVERIFY(preview.view);
		XWinQtImpl * im = ImplOf(doc.w);
		QTest::qWait(300);
		QVERIFY(lib.dock->isVisible() && preview.dock->isVisible());		// before Restore Frames: what the user sees first
		QVERIFY(preview.dock->y() > lib.dock->geometry().bottom());
		QCOMPARE(preview.dock->width(), lib.dock->width());
		QVERIFY2(preview.dock->height() >= 250, qPrintable(QString::number(preview.dock->height())));
		const QSize room = im->screen()->availableGeometry().size() - QSize(50, 100), large = QSize(1400, 900).boundedTo(room);
		for (QSize size : { large, QSize(700, 400), large })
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

	void previewSmallPanel()								// the text leaves room for the picture, and lies below it
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("three.fac");
		Preview preview(doc);
		QWidget * all = preview.dock->widget();
		preview.dock->setFloating(true);
		for (QSize size : { all->minimumSize(), QSize(140, 100), QSize(200, 100), QSize(100, 110), QSize(100, 200) })
		{
			preview.dock->resize(size + preview.dock->size() - all->size());
			QTest::qWait(300);
			QCOMPARE(all->size(), size);
			QVERIFY2(preview.view->height() >= 50, qPrintable(QString::number(preview.view->height())));
			QVERIFY2(preview.info->y() >= preview.view->geometry().bottom() + 1, qPrintable(QString("%1 %2").arg(preview.info->y()).arg(preview.view->geometry().bottom())));
			QVERIFY(preview.info->isVisible() && preview.info->height() >= preview.info->fontMetrics().height());
		}
	}

	void previewTextIsBelowPicture()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		QWidget * all = preview.dock->widget();
		QVERIFY(preview.hint->isVisible() && !preview.info->isVisible());
		QTRY_COMPARE(preview.view->height(), all->height());
		lib.Pick("one.obj");
		QVERIFY(!preview.hint->isVisible() && preview.info->isVisible());
		QTRY_VERIFY(preview.view->mapTo(all, QPoint(0, preview.view->height())).y() <= preview.info->mapTo(all, QPoint()).y());
		QVERIFY(all->rect().contains(preview.info->geometry()));
		lib.Pick("one.obj", Qt::ControlModifier);
		QVERIFY(preview.hint->isVisible() && !preview.info->isVisible());
		QTRY_COMPARE(preview.view->height(), all->height());
	}

	void closeInSelection_data()
	{
		QTest::addColumn<bool>("tile");
		QTest::newRow("in the list") << false;
		QTest::newRow("with a click on a picture of a folder") << true;
	}
	void closeInSelection()									// the window closes while the preview gets the new item
	{
		QFETCH(bool, tile);
		struct OnShow : public QObject {
			std::function<void(void)>	call;
			bool	eventFilter(QObject *, QEvent * e) override
			{
				if (e->type() == QEvent::Show && call) std::exchange(call, nullptr)();
				return false;
			}
		} closer;
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		Preview preview(doc);
		if (tile) lib.Pick("a");
		QTest::qWait(300);
		QVERIFY(!preview.info->isVisible());				// it appears with the item, and that closes the window
		closer.call = [&] { doc.w->DispatchHandleCommand(gui_Close); };
		preview.info->installEventFilter(&closer);
		QPointer<QWidget> view(preview.view);
		if (tile)	Library::Click(preview.view, QPoint(2, 2));
		else												// no release: the window is gone by then
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, lib.list->viewport()->mapTo(ImplOf(doc.w), lib.Cell("one.obj").center()));
		QVERIFY(!closer.call);
		QVERIFY(!doc.IsOpen());
		QTRY_VERIFY(!view);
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

	void libraryTakesArrows()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.Pick("Library");
		QTRY_VERIFY(lib.list->hasFocus());
		doc.Key(Qt::Key_Right);
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library", "test" }));
		doc.Key(Qt::Key_Down);
		QVERIFY(lib.IsSelected("test"));
		doc.Key(Qt::Key_Up);
		QVERIFY(lib.IsSelected("Library"));
		doc.Key(Qt::Key_Left);
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));
	}

	void libraryModelIsSound()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();								// the tester can't handle a model that lists more while it looks at it
		QCOMPARE(lib.Rows().size(), 8);
		QAbstractItemModelTester listed(lib.list->model());
		lib.field->setText("o");
		lib.field->setText("three");
		lib.packs->setCurrentText("Laminar Library");
		lib.packs->setCurrentText("TestLib");
		QCOMPARE(lib.Rows().size(), 4);
	}

	void treeModel()
	{
		Doc doc = NewDoc();
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
		model.Fill("");
		QCOMPARE(model.rowCount(), 0);								// the world isn't a row
		FILL(doc);
		QVERIFY(model.Fill(""));
		QVERIFY(!model.Fill(""));
		WED_Thing * taxi = doc.Find("Taxi"), * hangar = doc.Find("Hangar"), * apt = taxi->GetParent();
		QCOMPARE(model.rowCount(), 1);
		const QModelIndex a = model.index(0, 0);
		QCOMPARE(model.GetID(a), apt->GetID());
		QCOMPARE(model.GetID(QModelIndex()), WED_GetWorld(doc.d)->GetID());
		QCOMPARE(model.rowCount(a), 3);
		QCOMPARE(model.Find(hangar->GetID()).data().toString(), QString("Hangar"));
		QCOMPARE(model.Find(hangar->GetID()).parent(), a);
		QCOMPARE(model.rowCount(model.Find(taxi->GetID())), 0);		// it has a ring with points, but isn't a folder
		QVERIFY(!model.HasRow(taxi->GetNthChild(0)->GetID()));
		QCOMPARE(model.GetFolders(), vector<int>{ apt->GetID() });

		// Name and resource, upper or lower case; and the folders above
		QVERIFY(model.Fill("hang"));
		QVERIFY(model.HasRow(apt->GetID()) && model.HasRow(hangar->GetID()) && !model.HasRow(taxi->GetID()));
		QCOMPARE(model.Find(hangar->GetID()).row(), 0);				// the taxiway before it isn't counted
		apt->StartCommand("Resource");								// else it is empty, and "^$" finds everything that has none
		dynamic_cast<IHasResource *>(hangar)->SetResource("lib/test.fac");
		apt->CommitCommand();
		model.Fill("^LIB/test.fac$");
		QCOMPARE(model.rowCount(model.Find(apt->GetID())), 1);
		PropertyVal_t line;											// the same marking at all its points: IHasAttr
		line.prop_kind = prop_EnumSet;
		line.set_val = { line_SolidYellow };
		apt->StartCommand("Marking");
		taxi->SetNthProperty(taxi->FindProperty("Line Attributes"), line);
		apt->CommitCommand();
		model.Fill("^solid yellow$");
		QVERIFY(model.HasRow(taxi->GetID()) && !model.HasRow(hangar->GetID()));
		model.Fill("nothing has this name");
		QCOMPARE(model.rowCount(), 0);
		QVERIFY(model.IsSearching());
		QVERIFY(model.Fill(""));
		QVERIFY(!model.IsSearching());
		QVERIFY(!model.Fill("$") && model.IsSearching());			// is in "^resource$", so all stay
		model.Fill("");

		const int id = hangar->GetID();
		doc.Select("Hangar");
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!model.Find(id).data().isValid());					// not filled again yet
		QCOMPARE(model.Find(id).flags() & Qt::ItemIsEditable, Qt::ItemFlags());
		QVERIFY(model.Fill("") && !model.HasRow(id));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(model.Fill("") && model.HasRow(id));
		model.Detach();
		QCOMPARE(model.rowCount(), 0);
		QCOMPARE(model.GetID(QModelIndex()), 0);
		QVERIFY(!model.Fill(""));
	}

	void treeModelFlagsAndIcons()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QTreeView view;
		view.ensurePolished();										// else it gets the colors of its class, which the Mac has, only at the first setPalette
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		WED_Thing * hangar = doc.Find("Hangar"), * apt = hangar->GetParent();
		const QModelIndex h = model.Find(hangar->GetID()), a = model.Find(apt->GetID());
		QVERIFY(h.flags() & Qt::ItemIsEditable && h.flags() & Qt::ItemIsDragEnabled && !(h.flags() & Qt::ItemIsDropEnabled));
		QVERIFY(a.flags() & Qt::ItemIsDropEnabled);
		QVERIFY(!(h.siblingAtColumn(1).flags() & Qt::ItemIsEditable));
		auto icon = [&](const QModelIndex& row, int column, QIcon::Mode mode = QIcon::Normal)
		{
			return row.siblingAtColumn(column).data(Qt::DecorationRole).value<QIcon>().pixmap(QSize(16, 16), view.devicePixelRatioF(), mode).toImage();
		};
		auto alpha = [](const QImage& i)							// of its strongest pixel
		{
			int most = 0;
			for (int y = 0; y < i.height(); ++y) for (int x = 0; x < i.width(); ++x) most = max(most, i.pixelColor(x, y).alpha());
			return most;
		};
		auto lock = [&](int on) { WED_SetProperty(apt, "Locked", on); };
		const QImage open = icon(h, 1);
		QVERIFY(!open.isNull() && open != icon(h, 2));
		QVERIFY(alpha(open) > 40 && alpha(icon(h, 1, QIcon::Selected)) > alpha(open) + 30);		// it would be lost in a selected row
		lock(1);
		const QImage inherited = icon(h, 1), locked = icon(a, 1);
		QVERIFY(open != inherited && inherited != locked && open != locked);
		QCOMPARE(h.siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Locked by a group above it"));
		QCOMPARE(a.siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Locked"));
		QCOMPARE(a.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Click to hide"));
		// In a selected row it has the color of the name. Not tinted, as Qt does if there is no picture for it.
		QPalette colors = view.palette();
		colors.setColor(QPalette::HighlightedText, QColor(255, 0, 0));
		view.setPalette(colors);
		const bool windows = view.style()->inherits("QWindowsVistaStyle");		// has the same names in all rows
		QCOMPARE(icon(a, 1, QIcon::Selected).pixelColor(8, 10), windows ? colors.color(QPalette::Text) : QColor(255, 0, 0));
		QCOMPARE(icon(a, 1), locked);
		const bool dark = view.palette().color(QPalette::Text).lightness() > 128;
		view.setPalette(QPalette(dark ? Qt::white : Qt::black));	// text turns black, or white
		QVERIFY(icon(a, 1) != locked);
		lock(0);
		WED_SetProperty(WED_GetWorld(doc.d), "Hidden", 1);			// it has no row, but counts
		QCOMPARE(h.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Hidden by a group above it"));
		const QImage by_world = icon(h, 2);
		WED_SetProperty(hangar, "Hidden", 1);						// a struck eye, at full strength
		QCOMPARE(h.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Hidden"));
		QVERIFY(icon(h, 2) != by_world && alpha(icon(h, 2)) == 255);

		// What has neither shows nothing there, whatever is above it
		QCOMPARE(AddTo(apt, R"([{"class": "WED_ATCFrequency", "props": {"hierarchy.name": "Ground"}}])"), string());
		QVERIFY(model.Fill(""));
		WED_Thing * atc = doc.Find("Ground");
		QVERIFY(atc->FindProperty(model.PropertyOf(1)) == -1 && atc->FindProperty(model.PropertyOf(2)) == -1);
		for (int column : { 1, 2 })
			for (int role : { Qt::DecorationRole, Qt::ToolTipRole }) QVERIFY(!model.Find(atc->GetID(), column).data(role).isValid());
		QCOMPARE(model.Find(atc->GetID()).data().toString(), QString("Ground"));
	}

	void treeModelNames()
	{
		Doc doc = NewDoc();
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "A1", "point.latitude": 42.001, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "A2", "point.latitude": 42.002, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "A"}, "sources": ["a", "b"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}A", "point.latitude": 42.001, "point.longitude": -71.001}}])"), string());
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		auto row = [&](const char * name) { return model.Find(doc.Find(name)->GetID()); };

		QVERIFY(row("A").flags() & Qt::ItemIsEditable);
		QVERIFY(!(row("{@L}A").flags() & Qt::ItemIsEditable));		// needs the sign editor
		QCOMPARE(row("{@L}A").data().toString(), QString("{@L}A"));
		WED_Thing * route = doc.Find("A");
		const int runway = route->FindProperty("Runway");
		PropertyDict_t runways;
		route->GetNthPropertyDict(runway, runways);
		PropertyVal_t val;
		val.prop_kind = prop_Enum;
		val.int_val = 0;
		for (auto& [value, name] : runways) if (name.first == "09/27") val.int_val = value;
		QVERIFY(val.int_val);
		route->StartCommand("Runway");
		route->SetNthProperty(runway, val);
		route->CommitCommand();
		const QModelIndex on_runway = model.Find(route->GetID());
		QVERIFY(!(on_runway.flags() & Qt::ItemIsEditable));			// now it has the name of the runway
		QCOMPARE(on_runway.data().toString(), QString("09/27"));

		WED_Thing * node = doc.Find("A1");
		const QModelIndex at = model.Find(node->GetID());
		QVERIFY(!model.setData(at, "nobody listens"));
		QStringList renamed;
		model.on_rename = [&](int id, const string& name) { renamed << QString("%1 %2").arg(id).arg(name.c_str()); };
		node->StartCommand("Name");
		node->SetName("Caf\xe9");									// from an old file: no UTF-8
		node->CommitCommand();
		QVERIFY(model.setData(at, at.data(Qt::EditRole)));
		QCOMPARE(renamed, QStringList());
		QVERIFY(model.setData(at, "Bar"));
		QCOMPARE(renamed, QStringList(QString("%1 Bar").arg(node->GetID())));
		QVERIFY(!model.setData(at.siblingAtColumn(1), "Bar"));
	}

	void treeModelRangesAndDrops()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		WED_Thing * taxi = doc.Find("Taxi"), * hangar = doc.Find("Hangar"), * tower = doc.Find("Tower"), * apt = taxi->GetParent();
		const int world = WED_GetWorld(doc.d)->GetID(), a = apt->GetID();
		QItemSelection rows = model.GetRows({ taxi->GetID(), hangar->GetID(), tower->GetID(), world, taxi->GetNthChild(0)->GetID() });
		QCOMPARE(rows.size(), 1);
		QCOMPARE(rows[0], QItemSelectionRange(model.index(0, 0, model.Find(a)), model.index(2, 2, model.Find(a))));
		QCOMPARE(model.GetRows({ taxi->GetID(), tower->GetID(), a }).size(), 3);
		QVERIFY(model.IsFolder(a) && !model.IsFolder(taxi->GetID()) && !model.HasRow(world) && !model.Find(world).isValid());

		std::unique_ptr<QMimeData> drag(model.mimeData({}));
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, model.Find(a)));		// nobody listens
		vector<int> asked, dropped;
		model.can_drop = [&](int row, int parent) { asked = { row, parent }; return parent == a; };
		model.on_drop = [&](int row, int parent) { dropped = { row, parent }; return true; };
		QVERIFY(model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, model.Find(a)));
		QCOMPARE(asked, vector<int>({ 1, a }));
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, -1, -1, QModelIndex()));
		QCOMPARE(asked, vector<int>({ -1, world }));
		QVERIFY(model.dropMimeData(drag.get(), Qt::MoveAction, 2, 0, model.Find(a)));
		QCOMPARE(dropped, vector<int>({ 2, a }));
		QMimeData other;
		other.setText("not ours");
		asked.clear();
		QVERIFY(!model.canDropMimeData(&other, Qt::MoveAction, 1, 0, model.Find(a)));
		QVERIFY(!model.dropMimeData(&other, Qt::MoveAction, 1, 0, model.Find(a)));
		QVERIFY(asked.empty());

		// A folder in a folder
		QCOMPARE(AddTo(apt, R"([{"class": "WED_Group", "props": {"hierarchy.name": "Outer"}, "children": [
			{"class": "WED_Group", "props": {"hierarchy.name": "Inner"}, "children": [
				{"class": "WED_TowerViewpoint", "props": {"hierarchy.name": "Deep", "point.latitude": 42.0, "point.longitude": -71.0}}]}]}])"), string());
		QVERIFY(model.Fill(""));
		const int outer = doc.Find("Outer")->GetID(), inner = doc.Find("Inner")->GetID(), deep = doc.Find("Deep")->GetID();
		vector<int> folders = model.GetFolders();
		QCOMPARE(set<int>(folders.begin(), folders.end()), set<int>({ a, outer, inner }));
		QCOMPARE(model.Find(deep).parent(), model.Find(inner));
		QCOMPARE(model.Find(inner).parent(), model.Find(outer));
		QCOMPARE(model.GetRows({ outer, inner, deep }).size(), 3);
		model.Fill("deep");
		QVERIFY(model.HasRow(deep) && model.HasRow(outer) && !model.HasRow(taxi->GetID()));

		const QModelIndex row = model.Find(deep);
		model.on_rename = [&](int, const string&) { asked = { 1 }; };
		model.Detach();												// whoever listened can be gone
		asked.clear();
		dropped.clear();
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, QModelIndex()));
		QVERIFY(!model.dropMimeData(drag.get(), Qt::MoveAction, 1, 0, QModelIndex()));
		QVERIFY(!model.setData(row, "New"));
		QVERIFY(asked.empty() && dropped.empty());
	}

	void hierarchyPanelPlace_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::newRow("new") << "";
		QTest::newRow("layout from before the hierarchy had a panel") << "AAAA/wAAAAL9AAAAAQAAAAAAAAEsAAADhPwCAAAAAvsAAAAOAGwAaQBiAHIAYQByAHkBAAAAFwAAAbEAAACeAP////sAAAAeAGwAaQBiAHIAYQByAHkAXwBwAHIAZQB2AGkAZQB3AQAAAc4AAAHNAAAAeAD///8AAAQmAAADhAAAAAQAAAAEAAAACAAAAAj8AAAAAgAAAAAAAAABAAAAFABzAHQAcgBpAHAAXwBsAGUAZgB0AwAAAAD/////AAAAAAAAAAAAAAABAAAAAQAAABYAcwB0AHIAaQBwAF8AcgBpAGcAaAB0AgAAAAD/////AAAAAAAAAAA=";
	}
	void hierarchyPanelPlace()								// a tab behind the library. Neither the map nor the preview gives any room for it.
	{
		QFETCH(QString, stored);
		GUI_SetPrefString("qt", "document_panels", stored.toUtf8());
		Doc doc = NewDoc();
		XWinQtImpl * im = ImplOf(doc.w);
		NEED_SCREEN(1450, 900);
		QDockWidget * library = im->findChild<QDockWidget *>("library"), * preview = im->findChild<QDockWidget *>("library_preview"), * tree = im->findChild<QDockWidget *>("hierarchy");
		QVERIFY(library && preview && tree);
		QTest::qWait(300);
		QVERIFY(library->widget()->isVisible() && !tree->widget()->isVisible());
		QCOMPARE(im->tabifiedDockWidgets(library), QList<QDockWidget *>{ tree });
		QVERIFY(preview->y() > library->geometry().bottom());
		doc.w->Resize(1400, 800);
		doc.w->ShowAllPanels();
		QTest::qWait(300);
		QVERIFY2(abs(preview->height() - 300) <= 30, qPrintable(QString::number(preview->height())));
		const int width = im->content->width();
		tree->close();
		QTest::qWait(100);
		QCOMPARE(im->content->width(), width);
		QToolButton * b = StripButtonOf(tree);
		QVERIFY(b);
		Library::Click(b, b->rect().center());				// opens it, and brings it to the front
		QTRY_VERIFY(tree->widget()->isVisible() && !library->widget()->isVisible());
		QCOMPARE(im->content->width(), width);
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QTRY_VERIFY(library->widget()->isVisible() && !tree->widget()->isVisible());
		QCOMPARE(im->content->width(), width);
		Library::Click(b, b->rect().center());
		QTRY_VERIFY(tree->widget()->isVisible());
		QVERIFY(tree->widget()->rect().width() == library->widget()->width());
	}

	void treeSelects()										// each click or key is one step, and tree and document agree
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Taxi", "Hangar", "Tower" }));
		const QStringList one("Change Selection");
		auto does = [&](std::function<void(void)> what, const QStringList& steps, const vector<string>& names)
		{
			const QStringList made = NewSteps(doc, what);
			QCOMPARE(made, steps);
			set<int> ids;
			for (const string& n : names) ids.insert(doc.Find(n)->GetID());
			QCOMPARE(tree.Marked(), Hierarchy::Names(doc, ids));
			QCOMPARE(tree.Selected(), tree.Marked());
		};
#define DOES(...)	do { does(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		QTRY_VERIFY(tree.list->hasFocus());
		DOES([&] { tree.Click("Taxi"); }, QStringList(), { "Taxi" });
		DOES([&] { tree.Click("Tower", 0, Qt::ControlModifier); }, one, { "Taxi", "Tower" });
		DOES([&] { tree.Click("Taxi", 0, Qt::ControlModifier); }, one, { "Tower" });
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		DOES([&] { tree.Click("Tower", 0, Qt::ShiftModifier); }, one, { "Taxi", "Hangar", "Tower" });
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		DOES([&] { doc.Key(Qt::Key_Down); }, one, { "Hangar" });
		DOES([&] { doc.Key(Qt::Key_Down, Qt::ShiftModifier); }, one, { "Hangar", "Tower" });
		DOES([&] { doc.Type("ta"); }, one, { "Taxi" });									// a letter goes to a name
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QCOMPARE(tree.Marked(), Hierarchy::Names(doc, { doc.Find("Hangar")->GetID(), doc.Find("Tower")->GetID() }));
		QCOMPARE(tree.Selected(), tree.Marked());
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QVERIFY(tree.IsOnly("Taxi"));
		DOES([&] { QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(50)); }, one, { });
		DOES([&] { tree.Click("Hangar", 1); tree.Click("Hangar", 2); }, QStringList({ "Change Locked", "Change Hidden" }), { });		// the icons
		DOES([&] { QVERIFY(WithMenu([&] { tree.Click("Hangar", 0, Qt::NoModifier, Qt::RightButton); })); }, one, { "Hangar" });
	}

	static void	Send(QTreeView * list, QWidget * window, QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons, Qt::KeyboardModifiers m)
	{
		const QPoint p = list->viewport()->mapFrom(window, at);
		QMouseEvent e(type, p, list->viewport()->mapToGlobal(p), button, buttons, m);
		QCoreApplication::sendEvent(list->viewport(), &e);
	}
	static void	DragTo(QTreeView * list, QWidget * window, QPoint from, QPoint to, Qt::KeyboardModifiers m)		// not QTest::mouseMove, which knows no keys
	{
		for (int n = 1; n <= 5; ++n) Send(list, window, QEvent::MouseMove, from + (to - from) * n / 5, Qt::NoButton, Qt::LeftButton, m);
	}

	void treeSelectsWithTheMouse_data()
	{
		QTest::addColumn<bool>("icons");
		QTest::newRow("over the names") << false;
		QTest::newRow("over the icons") << true;
	}
	void treeSelectsWithTheMouse()							// a selection that is drawn is one step, when the button goes up
	{
		QFETCH(bool, icons);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const int x = icons ? tree.list->viewport()->width() - 10 : 60;
		const QPoint from = tree.BelowRows(x), to(from.x(), tree.At("Taxi").y());
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
			for (int n = 1; n <= 8; ++n) QTest::mouseMove(doc.Window(), from + (to - from) * n / 8);
			QCOMPARE(tree.Marked().size(), size_t(3));
		}), QStringList());
		QCOMPARE(tree.Selected().size(), size_t(0));
		QCOMPARE(NewSteps(doc, [&] { QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to); }), QStringList("Change Selection"));
		QCOMPARE(tree.Selected().size(), size_t(3));
		QCOMPARE(tree.Marked(), tree.Selected());

		// With something else selected. From a row it would drag that.
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			tree.Click("Taxi");
			const QPoint end(x, tree.At("Hangar").y());
			const QStringList made = NewSteps(doc, [&]
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
				DragTo(tree.list, ImplOf(doc.w), from, end, m);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, end);
			});
			QCOMPARE(made, QStringList("Change Selection"));
			QCOMPARE(tree.Selected().size(), size_t(m ? 3 : 2));
			QCOMPARE(tree.Marked(), tree.Selected());
		}
		tree.Click("Taxi");
		tree.Click("Tower", 0, Qt::ShiftModifier);

		// It can't begin on an icon
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Tower", 1));
			for (const char * name : { "Hangar", "Taxi" }) QTest::mouseMove(doc.Window(), tree.At(name, 1));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Taxi", 1));
		}), QStringList());
		QCOMPARE(tree.Marked().size(), size_t(3));
	}

	void treeSelectsInOneStep_data()
	{
		QTest::addColumn<QString>("what");
		for (const char * what : { "Ctrl", "Shift", "a letter", "an arrow", "right button", "double click" }) QTest::newRow(what) << what;
	}
	void treeSelectsInOneStep()								// what else is pressed while the mouse draws a selection makes no steps
	{
		QFETCH(QString, what);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		for (bool ctrl : { false, true })					// how the gesture began decides what becomes of a selected thing without a row
		{
			if (ctrl && what == "double click") break;
			doc.w->HandleCommand(gui_SelectNone);
			if (what == "double click") QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));		// the first one
			node->StartOperation("Select");
			WED_GetSelect(doc.d)->Insert(node);
			node->CommitOperation();
			const Qt::KeyboardModifiers m = ctrl ? Qt::ControlModifier : Qt::NoModifier;
			const QPoint from = tree.BelowRows(60), mid = tree.At("Hangar"), to = tree.At("Taxi");
			int before_release = -1;
			const QStringList made = NewSteps(doc, [&]
			{
				const int undos = CountUndos(doc);
				const bool twice = what == "double click";		// its second press. QTest sends that only with a release.
				if (twice)	Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonDblClick, from, Qt::LeftButton, Qt::LeftButton, m);
				else		QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
				DragTo(tree.list, ImplOf(doc.w), from, mid, m);
				if (what == "Ctrl")			QTest::keyPress(doc.Window(), Qt::Key_Control, m);
				if (what == "Shift")		QTest::keyPress(doc.Window(), Qt::Key_Shift, m);
				if (what == "a letter")		QTest::keyPress(doc.Window(), Qt::Key_T);
				if (what == "an arrow")		QTest::keyPress(doc.Window(), Qt::Key_Down);
				if (what == "right button")	QTest::mousePress(doc.Window(), Qt::RightButton, m, mid);
				DragTo(tree.list, ImplOf(doc.w), mid, to, m);
				if (what == "right button")	QTest::mouseRelease(doc.Window(), Qt::RightButton, m, to);
				before_release = CountUndos(doc) - undos;
				if (twice)	Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, m);
				else		QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, to);
				if (what == "Ctrl")			QTest::keyRelease(doc.Window(), Qt::Key_Control);
				if (what == "Shift")		QTest::keyRelease(doc.Window(), Qt::Key_Shift);
				if (what == "a letter")		QTest::keyRelease(doc.Window(), Qt::Key_T);
				if (what == "an arrow")		QTest::keyRelease(doc.Window(), Qt::Key_Down);
			});
			QCOMPARE(before_release, 0);
			QCOMPARE(made, QStringList("Change Selection"));
			QCOMPARE(WED_GetSelect(doc.d)->IsSelected(node), ctrl);
			QCOMPARE(tree.Marked().size(), size_t(3));
			QCOMPARE(tree.Selected().size(), tree.Marked().size() + ctrl);
		}
	}

	void treeWithoutRelease_data()
	{
		QTest::addColumn<QString>("then");
		for (const char * then : { "key", "shortcut while it is down", "focus goes", "panel closes" }) QTest::newRow(then) << then;
	}
	void treeWithoutRelease()								// the button's release never comes. A command then still goes to what is marked.
	{
		QFETCH(QString, then);
		struct Eater : public QObject {
			bool	eventFilter(QObject *, QEvent * e) override { return e->type() == QEvent::MouseButtonRelease; }
		} eater;
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Tower");
		tree.list->viewport()->installEventFilter(&eater);
		const QPoint at = tree.At("Hangar");
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (then == "shortcut while it is down")	QTest::keyClick(doc.Window(), Qt::Key_F12, Qt::ControlModifier);
			else										QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (then == "key")							QTest::keyClick(doc.Window(), Qt::Key_Q);
			if (then == "focus goes")					ImplOf(doc.w)->content->setFocus();
			if (then == "panel closes")					tree.dock->close();
		}), QStringList("Change Selection"));
		QVERIFY(tree.IsOnly("Hangar"));
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!doc.Find("Hangar") && doc.Find("Tower"));
		if (then == "shortcut while it is down") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
	}

	void treeDropsNodesOnce_data()
	{
		QTest::addColumn<bool>("undo");
		QTest::newRow("no release") << false;
		QTest::newRow("undo, then the release") << true;
	}
	void treeDropsNodesOnce()								// what is selected but has no row goes with the click. A shortcut in the middle of it does that at once, and the release then nothing more.
	{
		QFETCH(bool, undo);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		tree.Click(undo ? "Tower" : "Hangar");				// Hangar is marked already then, so Qt sends no signal for the click
		node->StartOperation("Select");
		sel->Insert(node);
		node->CommitOperation();
		const set<string> before = tree.Selected();
		const QPoint at = tree.At("Hangar");
		const QStringList made = NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			doc.Key(undo ? Qt::Key_Z : Qt::Key_F12, Qt::ControlModifier);
			if (undo) QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		});
		QCOMPARE(made, undo ? QStringList() : QStringList("Change Selection"));
		if (undo)
		{
			QCOMPARE(tree.Selected(), before);
			QVERIFY(doc.d->GetUndoMgr()->HasRedo());
			return;
		}
		QVERIFY(tree.IsOnly("Hangar"));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);		// else QTest thinks that it is still down
	}

	static bool	IsSet(WED_Thing * thing, const char * property)
	{
		PropertyVal_t val;
		thing->GetNthProperty(thing->FindProperty(property), val);
		return val.int_val;
	}

	void treeLocks()										// a click on the lock or the eye is one step and changes no selection
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		enum { lock = WED_HierarchyModel::LockColumn, eye = WED_HierarchyModel::HideColumn };
		const QStringList locks("Change Locked"), hides("Change Hidden");
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto is = [&](const char * name, const char * property) { return IsSet(doc.Find(name), property); };
		tree.Click("Tower");
		QCOMPARE(steps([&] { tree.Click("Hangar", lock); }), locks);
		QVERIFY(is("Hangar", "Locked") && !is("Hangar", "Hidden") && !is("Tower", "Locked"));
		QVERIFY(tree.IsOnly("Tower"));
		QCOMPARE(steps([&] { tree.Click("Hangar", lock); }), locks);
		QVERIFY(!is("Hangar", "Locked"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(is("Hangar", "Locked"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(!is("Hangar", "Locked") && tree.IsOnly("Tower"));

		// The second of two quick clicks is a double click for Qt
		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar", eye)); }), hides + hides);
		QVERIFY(!is("Hangar", "Hidden"));
		WED_Thing * apt = doc.Find("Hangar")->GetParent();
		const QModelIndex folder = tree.model->Find(apt->GetID(), lock);
		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.list->viewport()->mapTo(ImplOf(doc.w), tree.list->visualRect(folder).center())); }), locks + locks);
		QVERIFY(tree.list->isExpanded(folder.siblingAtColumn(0)) && !IsSet(apt, "Locked"));

		// With Ctrl or Alt all that is selected gets what the clicked one gets
		tree.Click("Tower", 0, Qt::ControlModifier);
		tree.Click("Tower");
		tree.Click("Hangar", 0, Qt::ControlModifier);
		QCOMPARE(steps([&] { tree.Click("Hangar", eye, Qt::ControlModifier); }), hides);
		QVERIFY(is("Hangar", "Hidden") && is("Tower", "Hidden") && !is("Taxi", "Hidden"));
		QCOMPARE(tree.Selected().size(), size_t(2));
		QCOMPARE(steps([&] { tree.Click("Hangar", eye, Qt::AltModifier); }), hides);
		QVERIFY(!is("Hangar", "Hidden") && !is("Tower", "Hidden"));
		const QPoint p = tree.At("Hangar", eye);
		for (int hidden : { 1, 0 })							// from the MCP server, which sends its events itself
		{
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QCOMPARE(steps([&] { QVERIFY(doc.w->MousePanel({ { p.x(), p.y() } }, 0, gui_ControlFlag)); }), hides);
			QVERIFY(is("Hangar", "Hidden") == hidden && is("Tower", "Hidden") == hidden);
		}
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), hides);
		QVERIFY(is("Hangar", "Hidden") && is("Tower", "Hidden") && !is("Taxi", "Hidden"));		// it isn't selected
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), QStringList());	// they are hidden already
		doc.w->HandleCommand(gui_Undo);
		doc.w->HandleCommand(gui_SelectNone);
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), hides);			// nothing is
		QVERIFY(is("Taxi", "Hidden") && !is("Hangar", "Hidden"));
		doc.w->HandleCommand(gui_Undo);

		// The right button changes nothing. Nor does one that goes down there and up elsewhere, but a hand may shake.
		tree.Click("Tower");
		const QPoint at = tree.At("Hangar", lock);
		for (int moved : { 40, 2 })
		{
			const QPoint to = at - QPoint(moved, 0);
			QCOMPARE(steps([&]
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
				DragTo(tree.list, ImplOf(doc.w), at, to, Qt::NoModifier);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
			}), moved == 2 ? locks : QStringList());
			QCOMPARE(is("Hangar", "Locked"), moved == 2);
			QVERIFY(tree.IsOnly("Tower"));
		}
		// Rings can be selected on the map, but must never be locked or hidden
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(!is("Hangar", "Locked"));
		WED_Thing * ring = doc.Find("Taxi")->GetNthChild(0);
		ISelection * sel = WED_GetSelect(doc.d);
		tree.Click("Hangar");
		ring->StartOperation("Select");
		sel->Insert(ring);
		ring->CommitOperation();
		QCOMPARE(steps([&] { tree.Click("Hangar", lock, Qt::ControlModifier); }), locks);
		QVERIFY(is("Hangar", "Locked") && !IsSet(ring, "Locked"));
		QCOMPARE(sel->GetSelectionCount(), 2);

		// A name that is being typed is saved first
		tree.Edit("Tower");
		doc.Type("Mast");
		QCOMPARE(steps([&] { tree.Click("Tower", lock); }), QStringList({ "Change Name", "Change Locked" }));
		QVERIFY(is("Mast", "Locked") && !tree.Editor());
	}

	void treeDeletes_data()
	{
		QTest::addColumn<int>("key");
		QTest::newRow("Delete") << int(Qt::Key_Delete);
		QTest::newRow("Backspace") << int(Qt::Key_Backspace);
	}
	void treeDeletes()										// exactly what the tree marks, and one undo brings it back
	{
		QFETCH(int, key);
		const Qt::Key other = key == Qt::Key_Delete ? Qt::Key_Backspace : Qt::Key_Delete;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		const QStringList clear("Clear"), none, all = tree.Rows();
		QCOMPARE(all.mid(1), QStringList({ "Group", "In0", "In1", "In2", "Taxi", "Hangar", "Tower" }));
		const string before = doc.Content();
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto press = [&] { doc.Key(key); };
		auto undo = [&]
		{
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(tree.Rows(), all);
			QVERIFY(doc.Content() == before);
		};
		auto current = [&] { return tree.list->currentIndex().data().toString(); };
#define UNDO()	do { undo(); if (QTest::currentTestFailed()) return; } while (0)

		tree.list->setFocus();
		QCOMPARE(steps(press), none);						// nothing is selected
		tree.Click("Hangar");
		tree.Click("In1", 0, Qt::ControlModifier);
		QCOMPARE(steps([&] { for (Qt::KeyboardModifier m : { Qt::ShiftModifier, Qt::ControlModifier, Qt::AltModifier }) doc.Key(key, m); }), none);
		QCOMPARE(steps(press), clear);
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Group", "In0", "In2", "Taxi", "Tower" }));
		// The row that takes its place is where the keyboard goes on, but it isn't selected. So the key again, or held down, removes nothing more.
		QCOMPARE(current(), QString("In2"));
		QVERIFY(tree.Marked().empty() && tree.Selected().empty() && tree.list->hasFocus());
		QCOMPARE(steps(press), none);
		UNDO();
		QCOMPARE(tree.Marked(), Hierarchy::Names(doc, { doc.Find("Hangar")->GetID(), doc.Find("In1")->GetID() }));
		QCOMPARE(tree.Selected(), tree.Marked());

		if (key == Qt::Key_Delete)
		{
			tree.Click("Tower");								// the last one: the one before it
			press();
			QCOMPARE(current(), QString("Hangar"));
			UNDO();
			tree.Click("In0");									// the only ones in their group: the group
			tree.Click("In2", 0, Qt::ShiftModifier);
			press();
			QCOMPARE(current(), QString("Group"));
			QCOMPARE(steps([&] { doc.Key(Qt::Key_Down); }), QStringList("Change Selection"));
			QVERIFY(tree.IsOnly("Taxi"));
			doc.w->HandleCommand(gui_Undo);
			UNDO();
			tree.Click("In1");									// a group with what is in it
			tree.Click("Group");
			press();
			QCOMPARE(tree.Rows().mid(1), QStringList({ "Taxi", "Hangar", "Tower" }));
			QCOMPARE(current(), QString("Taxi"));
			UNDO();
			tree.Click("In1");									// marked, and then its folder is closed: it is deleted all the same, as it is still selected
			tree.list->collapse(tree.Row("Group"));
			QVERIFY(tree.IsOnly("In1"));
			const QStringList closed({ all[0], "Group", "Taxi", "Hangar", "Tower" });
			QCOMPARE(steps(press), clear);
			QCOMPARE(tree.Rows(), closed);						// the folder stays closed
			QCOMPARE(doc.Find("Group")->CountChildren(), 2);
			QVERIFY(!doc.Find("In1"));
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(tree.Rows(), closed);
			QVERIFY(doc.Content() == before && tree.IsOnly("In1"));
			tree.list->expand(tree.Row("Group"));
			QCOMPARE(tree.Rows(), all);

			tree.Click("Hangar");								// what was current before a search is gone when it ends
			tree.search->setText("a");
			tree.list->setFocus();
			QCOMPARE(steps(press), clear);
			QCOMPARE(current(), QString("Taxi"));
			tree.search->clear();
			QCOMPARE(current(), QString("Taxi"));
			UNDO();
		}

		// Keys that belong to a text
		tree.Edit("Hangar");
		for (Qt::Key k : { Qt::Key(key), other })
			for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ShiftModifier), Qt::KeyboardModifiers(Qt::ControlModifier), Qt::KeyboardModifiers(Qt::AltModifier), Qt::ControlModifier | Qt::ShiftModifier })
				for (const char * text : { "Hangar", "" })		// also if there is nothing left
				{
					const QString pressed = QKeySequence(m | k).toString() + " in \"" + text + "\"";
					tree.Editor()->setText(text);				// also forgets what could be undone: Alt+Backspace does that on Windows
					tree.Editor()->selectAll();
					doc.Key(k, m);
					QVERIFY2(tree.Editor() && tree.Editor()->hasFocus(), qPrintable(pressed));
					QVERIFY2(doc.Content() == before && tree.Rows() == all, qPrintable(pressed));
					if (!m) QVERIFY2(tree.Editor()->text().isEmpty(), qPrintable(pressed));
				}
		doc.Key(Qt::Key_Escape);
		QVERIFY(!tree.Editor() && doc.Content() == before && tree.IsOnly("Hangar"));
		QKeyEvent held(QEvent::KeyPress, key, Qt::NoModifier, QString(), true);		// still down since the text
		QCoreApplication::sendEvent(tree.list, &held);
		QVERIFY(doc.Content() == before);
		tree.search->setFocus();
		doc.Type("hang");
		QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
		for (int n = 0; n < 6; ++n) doc.Key(Qt::Key_Backspace);
		doc.Key(Qt::Key_Delete);
		QVERIFY(tree.search->text().isEmpty() && doc.Content() == before);
		if (key != Qt::Key_Delete) return;

		// What is selected but isn't marked stays
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		auto select = [&](std::initializer_list<WED_Thing *> things)
		{
			node->StartOperation("Select");
			sel->Clear();
			for (WED_Thing * t : things) sel->Insert(t);
			node->CommitOperation();
		};
		const QStringList dropped({ "Change Selection", "Clear" });
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			select({ node, doc.Find("Hangar") });
			if (m)	tree.Click("Tower", 0, m);
			else	QTest::mouseMove(doc.Window(), tree.At("Tower"));
			tree.list->setFocus();
			QCOMPARE(steps(press), dropped);
			QCOMPARE(tree.Rows().size(), all.size() - (m ? 2 : 1));
			QCOMPARE(doc.Find("Taxi")->GetNthChild(0)->CountChildren(), 4);
			UNDO();
		}
		select({ node });									// and if nothing is marked, nothing happens
		QCOMPARE(steps(press), none);
		QVERIFY(sel->IsSelected(node));
		doc.Select("Tower");
		tree.search->setText("hang");						// the search hides what is selected
		tree.list->setFocus();
		QCOMPARE(steps(press), none);
		tree.search->clear();
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
#undef UNDO

		// The mouse has marked a row and never came up again
		QCOMPARE(steps([&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar"));
			press();
		}), dropped);
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Taxi"));		// else QTest thinks that it is still down
		QVERIFY(!doc.Find("Hangar") && doc.Find("Tower"));
	}

	static string	Objects(std::initializer_list<const char *> names)		// JSON. They need no airport.
	{
		string all;
		for (const char * name : names)
			all += string(all.empty() ? "" : ",") + "{\"class\": \"WED_ObjPlacement\", \"props\": {\"hierarchy.name\": \"" + name +
				"\", \"obj_placement.resource\": \"lib/test/shed.obj\", \"point.latitude\": 42.001, \"point.longitude\": -71.0}}";
		return all;
	}
	// Behind what Fill makes: a group "Shed" with the objects "One" and "Two"
	static string	AddShed(const Doc& doc)
	{
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		return AddTo(apt, ("[" + GroupOf("Shed", Objects({ "One", "Two" })) + "]").c_str(), apt->CountChildren());
	}
	static QString	Outline(WED_Thing * in)						// "A" is the airport
	{
		QStringList kids;
		for (int n = 0; n < in->CountChildren(); ++n)
		{
			WED_Thing * t = in->GetNthChild(n);
			string name;
			t->GetName(name);
			kids << (dynamic_cast<WED_Airport *>(t) ? QString("A") : QString::fromStdString(name)) + (WED_IsFolder(t) ? "(" + Outline(t) + ")" : QString());
		}
		return kids.join(' ');
	}
	static QString	Outline(const Doc& doc)		{ return Outline(WED_GetWorld(doc.d)); }

	// In the view. height: 0 is the top of the row, 1 its lower edge
	static QPoint	InRow(const Hierarchy& tree, const string& name, double height)
	{
		const QRect r = tree.list->visualRect(name == "airport" ? tree.model->Find(WED_GetCurrentAirport(tree.doc.d)->GetID()) : tree.Row(name));
		return QPoint(r.center().x(), r.top() + int((r.height() - 1) * height));
	}
	static QPoint	InEmptyArea(const Hierarchy& tree)		{ return tree.list->viewport()->mapFrom(ImplOf(tree.doc.w), tree.BelowRows(60)); }

	void treeDrops_data()
	{
		QTest::addColumn<QStringList>("selected");
		QTest::addColumn<QString>("target");				// none: the empty area
		QTest::addColumn<double>("height");
		QTest::addColumn<QString>("setup");
		QTest::addColumn<QString>("expected");				// none: refused
		const QString none;
		auto row = [](const char * what, const QStringList& selected, const QString& target, double height, const QString& setup, const QString& expected)
		{
			QTest::newRow(what) << selected << target << height << setup << expected;
		};
		row("above", { "Tower" }, "Taxi", 0.1, none, "A(Tower Taxi Hangar Shed(One Two))");
		row("below", { "Taxi" }, "Hangar", 0.9, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("upper half of what is no folder", { "Tower" }, "Hangar", 0.4, none, "A(Taxi Tower Hangar Shed(One Two))");
		row("lower half of what is no folder", { "Taxi" }, "Hangar", 0.6, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("into a folder", { "Taxi" }, "Shed", 0.5, none, "A(Hangar Tower Shed(One Two Taxi))");
		row("into a closed folder", { "Taxi" }, "Shed", 0.5, "close", "A(Hangar Tower Shed(One Two Taxi))");
		row("under an open folder's line", { "Taxi" }, "Shed", 0.97, none, "A(Hangar Tower Shed(Taxi One Two))");
		row("under a closed folder", { "Taxi" }, "Shed", 0.97, "close", "A(Hangar Tower Shed(One Two) Taxi)");
		row("under the last one in a folder", { "Taxi" }, "Two", 0.97, none, "A(Hangar Tower Shed(One Two Taxi))");
		row("several, in the tree's order", { "Tower", "Taxi" }, "One", 0.9, none, "A(Hangar Shed(One Taxi Tower Two))");
		row("several, round the place", { "Taxi", "Tower" }, "Hangar", 0.9, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("from two folders", { "Two", "Taxi" }, "Tower", 0.1, none, "A(Hangar Taxi Two Tower Shed(One))");
		row("folder with what is in it", { "Shed" }, "Taxi", 0.1, none, "A(Shed(One Two) Taxi Hangar Tower)");
		row("folder into itself", { "Shed" }, "One", 0.1, none, none);
		row("a group and its child", { "Shed", "One" }, "Taxi", 0.1, none, none);
		row("airport into its group", { "airport" }, "Shed", 0.5, none, none);
		row("airport member out", { "Taxi" }, none, 0, none, none);
		row("airport member out, above the airport", { "Taxi" }, "airport", 0.05, none, none);
		row("scenery out", { "One" }, none, 0, none, none);
		row("scenery out, under a closed airport", { "One" }, "airport", 0.97, "shut", none);
		row("scenery out, under what is outside", { "One" }, "W1", 0.97, "outside", none);
		row("scenery out, above what is outside", { "One" }, "W1", 0.05, "outside", "A(Taxi Hangar Tower Shed(Two)) W0 One W1");
		row("some of it is outside", { "One", "W0" }, none, 0, "outside", none);
		row("outside, to the end", { "W0" }, none, 0, "outside", "A(Taxi Hangar Tower Shed(One Two)) W1 W0");
		row("outside, under the last one", { "W0" }, "W1", 0.97, "outside", "A(Taxi Hangar Tower Shed(One Two)) W1 W0");
		row("scenery out, above the airport", { "One" }, "airport", 0.05, none, "One A(Taxi Hangar Tower Shed(Two))");
		row("scenery into the airport", { "One" }, "airport", 0.5, none, "A(Taxi Hangar Tower Shed(Two) One)");
		row("grouped airport, scenery out, under it", { "One" }, "airport", 0.97, "grouped", none);
		row("grouped airport, scenery out, under the last one", { "One" }, "W0", 0.97, "grouped", none);
		row("grouped airport, scenery out, under the group's line", { "One" }, "Group", 0.97, "grouped", none);
		row("grouped airport, scenery out, above it", { "One" }, "airport", 0.05, "grouped", "Group(One A(Taxi Hangar Tower Shed(Two)) W0)");
		row("grouped airport, scenery into the group", { "One" }, "Group", 0.5, "grouped", "Group(A(Taxi Hangar Tower Shed(Two)) W0 One)");
		row("grouped airport to the end", { "airport" }, none, 0, "grouped", "Group(W0) A(Taxi Hangar Tower Shed(One Two))");
		row("out of a group, to the end", { "W0" }, none, 0, "grouped", "Group(A(Taxi Hangar Tower Shed(One Two))) W0");
		row("into another airport, under a row", { "One" }, "B0", 0.97, "second", "A(Taxi Hangar Tower Shed(Two)) A(B0 One B1)");
		row("search hides the one behind it", { "Tower" }, "Taxi", 0.9, "t", "A(Taxi Tower Hangar Shed(One Two))");
		row("search hides those before it", { "Shed" }, "Tower", 0.1, "e", "A(Taxi Hangar Shed(One Two) Tower)");
		row("search hides the last ones", { "Taxi" }, "airport", 0.5, "tax", "A(Hangar Tower Shed(One Two) Taxi)");
		row("where it is, above", { "Hangar" }, "Tower", 0.1, none, "A(Taxi Hangar Tower Shed(One Two))");
		row("where it is, below", { "Hangar", "Tower" }, "Taxi", 0.9, none, "A(Taxi Hangar Tower Shed(One Two))");
	}
	void treeDrops()										// where the line is drawn. One step, and one undo brings everything back.
	{
		QFETCH(QStringList, selected);
		QFETCH(QString, target);
		QFETCH(double, height);
		QFETCH(QString, setup);
		QFETCH(QString, expected);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		if (setup == "outside") QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + Objects({ "W0", "W1" }) + "]").c_str(), 1), string());
		if (setup == "second") QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[{\"class\": \"WED_Airport\", \"props\": {\"hierarchy.name\": \"Second\"}, \"children\": [" + Objects({ "B0", "B1" }) + "]}]").c_str(), 1), string());
		if (setup == "grouped")
		{
			QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Group", Objects({ "W0" })) + "]").c_str(), 1), string());
			WED_Thing * airport = WED_GetCurrentAirport(doc.d);
			airport->StartCommand("Group");
			airport->SetParent(doc.Find("Group"), 0);
			airport->CommitCommand();
		}
		const QString before = Outline(doc), airport_only = "A(Taxi Hangar Tower Shed(One Two))";
		QCOMPARE(before, setup == "outside" ? airport_only + " W0 W1" : setup == "grouped" ? "Group(" + airport_only + " W0)" : setup == "second" ? airport_only + " A(B0 B1)" : airport_only);
		if (setup == "close")			tree.list->collapse(tree.Row("Shed"));
		else if (setup == "shut")		tree.list->collapse(tree.model->index(0, 0));
		else if (setup == "outside")	QVERIFY(tree.Rows().contains("W1"));
		else if (setup == "second")		QVERIFY(tree.Rows().contains("B1"));
		else if (setup == "grouped")
		{
			QVERIFY(tree.Rows().contains("W0"));
			if (target == "airport" && height > 0.5) tree.list->collapse(tree.model->Find(WED_GetCurrentAirport(doc.d)->GetID()));		// under an open one is in front of its first child
		}
		else if (!setup.isEmpty())		tree.search->setText(setup);
		if (setup == "t" || setup == "e")	QVERIFY(!tree.Rows().contains("Hangar") && tree.Rows().contains(target));
		QCOMPARE(tree.Rows().contains("Taxi"), setup != "e" && setup != "shut" && !(setup == "grouped" && target == "airport" && height > 0.5));
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		ISelection * sel = WED_GetSelect(doc.d);
		const bool stays = expected.isEmpty() || expected == before;
		apt->StartOperation("Select");
		sel->Clear();
		for (const QString& name : selected) sel->Insert(name == "airport" ? apt : doc.Find(name.toStdString()));
		apt->CommitOperation();
		QCOMPARE(tree.Marked(), tree.Selected());
		const set<string> marked = tree.Marked();
		const string content = doc.Content();
		bool open = tree.list->isExpanded(tree.Row("Shed"));
		if (stays)											// what was undone before can still be done again
		{
			apt->StartCommand("Name");
			doc.Find("Tower")->SetName("Again");
			apt->CommitCommand();
			doc.w->HandleCommand(gui_Undo);
			QVERIFY(doc.Content() == content);
		}

		const QPoint at = target.isEmpty() ? InEmptyArea(tree) : InRow(tree, target.toStdString(), height);
		const QStringList made = NewSteps(doc, [&]
		{
			FakeDrag drag(tree);
			QCOMPARE(drag.Move(at), !expected.isEmpty());
			QVERIFY(doc.Content() == content);
			QCOMPARE(drag.Drop(at), !expected.isEmpty());
		});
		QCOMPARE(tree.Marked(), marked);
		QCOMPARE(tree.Selected(), marked);
		QCOMPARE(Outline(doc), expected.isEmpty() ? before : expected);
		if (stays)
		{
			QCOMPARE(made, QStringList());
			QVERIFY(doc.Content() == content);
			doc.w->HandleCommand(gui_Redo);
			QVERIFY(doc.Find("Again"));
			return;
		}
		QCOMPARE(made, QStringList("Reorder"));
		if (setup == "close" && height == 0.5) open = true;		// what was dropped into it must not vanish
		QCOMPARE(tree.list->isExpanded(tree.Row("Shed")), open);
		tree.search->clear();
		if (open)											// the tree shows the new order
		{
			QStringList rows = expected.replace('(', ' ').remove(')').split(' ');
			rows[rows.indexOf("A")] = tree.model->Find(apt->GetID()).data().toString();
			if (setup == "second") rows[rows.indexOf("A")] = "Second";
			QCOMPARE(tree.Rows(), rows);
		}
		const string after = doc.Content();
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == content);
		QCOMPARE(Outline(doc), before);
		QCOMPARE(tree.Marked(), marked);
		doc.w->HandleCommand(gui_Redo);
		QVERIFY(doc.Content() == after);
	}

	void treeEditsWhatIsSeen_data()
	{
		QTest::addColumn<bool>("search");
		QTest::addColumn<QString>("how");
		QTest::newRow("in a closed folder") << false << "click";
		QTest::newRow("picked on the map") << false << "pick";
		QTest::newRow("scrolled away") << false << "scroll";
		QTest::newRow("search, in a closed folder") << true << "click";
		QTest::newRow("search, picked on the map") << true << "pick";
	}
	void treeEditsWhatIsSeen()								// the current row can be in a closed folder. Else one types a name into a field without height.
	{
		QFETCH(bool, search);
		QFETCH(QString, how);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "," + Towers(100, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		if (search) tree.search->setText("in");
		if (how != "pick") tree.Click("In1");
		if (how == "scroll")	tree.list->scrollToBottom();
		else					tree.list->collapse(tree.Row("Group"));
		if (how == "pick") doc.Select("In1");
		QVERIFY(tree.IsOnly("In1") && !tree.IsInView("In1"));
		QVERIFY(tree.list->currentIndex() == tree.Row("In1"));
		const int id = doc.Find("In1")->GetID();
		tree.list->setFocus();
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(tree.Editor());
		QVERIFY(tree.Editor()->height() > 8 && tree.list->viewport()->rect().contains(tree.Editor()->geometry()));
		doc.Type("xyz");
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(doc.Find("xyz"));
		QCOMPARE(doc.Find("xyz")->GetID(), id);
	}

	void searchMarksOnlyHits()								// a folder that is listed only for what is in it isn't selected with that: it has things in it that the search hides
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		const string before = doc.Content();
		const QString airport = tree.Rows()[0];
		auto undo = [&] { while (doc.Content() != before && doc.d->GetUndoMgr()->HasUndo()) doc.w->HandleCommand(gui_Undo); };
		auto color = [&](const char * name) { return tree.Row(name).data(Qt::ForegroundRole); };
		QVERIFY(!color("Group").isValid());
		tree.search->setText("in1");
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group", "In1" }));

		tree.Click("In1");
		tree.Click("Group", 0, Qt::ShiftModifier);
		QVERIFY(tree.IsOnly("In1"));
		tree.list->selectAll();
		QVERIFY(tree.IsOnly("In1"));
		tree.Click("In1", WED_HierarchyModel::LockColumn, Qt::ControlModifier);
		QVERIFY(IsSet(doc.Find("In1"), "Locked") && !IsSet(doc.Find("Group"), "Locked"));
		undo();
		{
			tree.list->selectAll();
			FakeDrag drag(tree);
			const QPoint at = InRow(tree, "airport", 0.5);
			QVERIFY(drag.Move(at) && drag.Drop(at));
		}
		QCOMPARE(Outline(doc), QString("A(Group(In0 In2) Taxi Hangar Tower Shed(One Two) In1)"));
		undo();
		tree.Click("In1");
		tree.Click("Group", 0, Qt::ShiftModifier);
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Delete); }), QStringList("Clear"));
		QCOMPARE(Outline(doc), QString("A(Group(In0 In2) Taxi Hangar Tower Shed(One Two))"));
		undo();
		QVERIFY(doc.Content() == before);
		QVERIFY(color("Group").isValid() && !color("In1").isValid());

		// It still opens and closes, and a click on it selects nothing
		tree.Click("In1");
		tree.Click("Group");
		QVERIFY(tree.Marked().empty() && tree.Selected().empty());
		doc.Key(Qt::Key_Left);
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group" }));
		doc.Key(Qt::Key_Right);
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group", "In1" }));

		// One that is selected stays so, but isn't marked. So Delete spares it, alone and with others
		doc.Select("Group");
		QVERIFY(tree.Marked().empty());
		QCOMPARE(tree.Selected(), Hierarchy::Names(doc, { doc.Find("Group")->GetID() }));
		QCOMPARE(NewSteps(doc, [&] { tree.Click("In1", WED_HierarchyModel::LockColumn, Qt::ControlModifier); }), QStringList("Change Locked"));
		QVERIFY(IsSet(doc.Find("In1"), "Locked") && !IsSet(doc.Find("Group"), "Locked"));	// nor does it get what a click on an icon does to all that are marked
		doc.w->HandleCommand(gui_Undo);
		tree.list->setFocus();
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Delete); }), QStringList());
		tree.Click("In1", 0, Qt::ControlModifier);
		QCOMPARE(tree.Selected().size(), size_t(2));
		doc.Key(Qt::Key_Delete);
		QVERIFY(doc.Find("Group") && !doc.Find("In1"));
		undo();
		doc.Select("Group");
		tree.search->clear();
		QVERIFY(tree.IsOnly("Group"));

		// A folder that is found itself is like all others
		tree.search->setText("gro");
		QVERIFY(tree.IsOnly("Group") && !color("Group").isValid());
		tree.search->setText("in");								// the same rows, but another reason for one of them
		QVERIFY(tree.Rows().contains("Group") && tree.Marked().empty());
		doc.Find("Group")->StartCommand("Name");
		doc.Find("Group")->SetName("In all");
		doc.Find("In all")->CommitCommand();
		tree.search->setText("i");
		tree.search->setText("in");
		QVERIFY(tree.IsOnly("In all") && !color("In all").isValid());
	}

	// As the system sends them. A held key repeats, on X11 with a release each time.
	static void	SendKey(const Doc& doc, QEvent::Type type, int key, bool repeats = false, Qt::KeyboardModifiers m = Qt::NoModifier)
	{
		QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(doc.Window(), type, key, m, QString(key == Qt::Key_Space ? " " : ""), repeats);
	}
	static void	HoldKey(const Doc& doc, int key, int repeats, Qt::KeyboardModifiers m = Qt::NoModifier)
	{
		SendKey(doc, QEvent::KeyPress, key, false, m);
		for (int n = 0; n < repeats; ++n)
		{
			SendKey(doc, QEvent::KeyRelease, key, true, m);
			SendKey(doc, QEvent::KeyPress, key, true, m);
		}
	}
	void heldKeyIsOneStep()									// else a walk through a long tree pushes all else out of the undo list
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(100, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		const QStringList one("Change Selection");
		tree.Click("T0");
		const set<string> before = tree.Selected();
		QCOMPARE(NewSteps(doc, [&]
		{
			HoldKey(doc, Qt::Key_Down, 9);
			QCOMPARE(tree.list->currentIndex().data().toString(), QString("T10"));
			QCOMPARE(tree.Selected(), before);
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Down);
			QVERIFY(tree.IsOnly("T10"));
		}), one);
		QCOMPARE(NewSteps(doc, [&]							// several are added
		{
			HoldKey(doc, Qt::Key_Down, 4, Qt::ShiftModifier);
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Down, false, Qt::ShiftModifier);
		}), one);
		QCOMPARE(tree.Selected().size(), size_t(6));
		QCOMPARE(tree.Marked(), tree.Selected());

		// The release never comes, or another key comes first
		tree.Click("T0");
		QCOMPARE(NewSteps(doc, [&] { HoldKey(doc, Qt::Key_Down, 4); tree.search->setFocus(); }), one);
		QVERIFY(tree.IsOnly("T5"));
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Down);
		tree.list->setFocus();
		QCOMPARE(NewSteps(doc, [&] { HoldKey(doc, Qt::Key_Down, 4); doc.Key(Qt::Key_Delete); }), QStringList({ "Change Selection", "Clear" }));
		QVERIFY(!doc.Find("T10") && doc.Find("T5") && doc.Find("T9") && doc.Find("T11"));
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Down);

		// What has no row stays if the key was pressed with Ctrl, also if that is let go first. The next key drops it.
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		ISelection * sel = WED_GetSelect(doc.d);
		tree.Click("T0");
		node->StartOperation("Select");
		sel->Insert(node);
		node->CommitOperation();
		tree.list->selectionModel()->setCurrentIndex(tree.Row("T1"), QItemSelectionModel::NoUpdate);
		SendKey(doc, QEvent::KeyPress, Qt::Key_Control, false);
		SendKey(doc, QEvent::KeyPress, Qt::Key_Space, false, Qt::ControlModifier);
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Control, false);
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Space, false);
		QVERIFY(sel->IsSelected(node) && tree.Marked().size() == 2);
		QCOMPARE(tree.Selected().size(), size_t(3));
		doc.Key(Qt::Key_Down);
		QVERIFY(tree.IsOnly("T2"));

		// Ctrl is let go before the button, as people do
		const QPoint at = tree.At("T4");
		SendKey(doc, QEvent::KeyPress, Qt::Key_Control, false);
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::ControlModifier, at);
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Control, false);
			QCOMPARE(tree.Selected().size(), size_t(1));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		}), one);
		QCOMPARE(tree.Selected().size(), size_t(2));
	}

	void treeDropLine()										// is where a drop goes, and nowhere if it would be refused
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		tree.Click("Taxi");
		tree.list->clearFocus();
		QTest::mouseMove(doc.Window(), QPoint(300, 5));		// no hover
		QTest::qWait(50);
		auto look = [&] { return tree.list->viewport()->grab().toImage(); };
		auto lines = [&]									// the rows of pixels that Qt's line changes. The style can mark the row under the mouse too, as on Windows.
		{
			const QImage is = look();
			tree.list->setDropIndicatorShown(false);
			const QImage was = look();
			tree.list->setDropIndicatorShown(true);
			QList<int> all;
			for (int y = 0; y < is.height(); ++y)
				if (memcmp(was.constScanLine(y), is.constScanLine(y), is.bytesPerLine())) all << int(y / is.devicePixelRatio());
			return all;
		};
		const QImage plain = look();
		{
			FakeDrag drag(tree);
			for (const char * name : { "Hangar", "Shed" })
			{
				QVERIFY(drag.Move(InRow(tree, name, 0.97)));
				const QList<int> line = lines();
				const int edge = tree.list->visualRect(tree.Row(name)).bottom();
				QVERIFY(!line.isEmpty());
				QVERIFY2(line.first() >= edge - 3 && line.last() <= edge + 3, qPrintable(QString("%1 to %2, not at %3").arg(line.first()).arg(line.last()).arg(edge)));
			}
			QVERIFY(!drag.Move(InEmptyArea(tree)));
			QVERIFY(look() == plain);
			QVERIFY(drag.Move(InRow(tree, "Hangar", 0.1)));		// and comes back
			QVERIFY(!lines().isEmpty());
		}
		QVERIFY(look() == plain);
	}

	void dropShowsWhereItWent()								// in a closed folder with more than fits
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Many", Towers(100, "T")) + "]").c_str()), string());
		Hierarchy tree(doc);
		tree.list->collapse(tree.Row("Many"));
		tree.Click("Hangar");
		QCOMPARE(NewSteps(doc, [&]
		{
			FakeDrag drag(tree);
			const QPoint at = InRow(tree, "Many", 0.5);
			QVERIFY(drag.Move(at) && drag.Drop(at));
		}), QStringList("Reorder"));
		QVERIFY(tree.list->isExpanded(tree.Row("Many")) && tree.IsInView("Hangar") && tree.IsOnly("Hangar"));
	}

	void dragOpensFolder()									// a closed one that it waits over, and that stays open
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		auto open = [&] { return tree.list->isExpanded(tree.Row("Shed")); };
		tree.list->collapse(tree.Row("Shed"));
		{
			FakeDrag drag(tree);
			drag.Move(InRow(tree, "Shed", 0.5));
			drag.Move(InRow(tree, "Hangar", 0.5));			// only passes over it
			QTest::qWait(1200);
			QVERIFY(!open());
			drag.Move(InRow(tree, "Shed", 0.5));
		}
		QTest::qWait(1200);									// it has left
		QVERIFY(!open());
		{
			FakeDrag drag(tree);
			drag.Move(InRow(tree, "Shed", 0.5));
			QVERIFY(!open());
			QTRY_VERIFY(open());
		}
		tree.search->setText("tow");
		tree.search->clear();								// closes again what counts as closed
		QVERIFY(open());
	}

	// With the window's own mouse events. All after the press comes from timers, as the drag runs an event loop.
	static void	DragRow(QWindow * window, QPoint from, QPoint to, Qt::KeyboardModifiers m = Qt::NoModifier, bool escape = false, std::function<void(void)> there = nullptr)
	{
		enum { moves = 6, look = moves + 2, end, done = end + 2 };
		QPointer<QWindow> win(window);
		int n = 0;
		std::function<void(void)> next = [&]
		{
			if (++n > done) return;
			Later(30, next);								// first, as this can start the event loop of the drag
			if (!win) return;
			if (n <= moves)				Move(win, from + (to - from) * n / moves);
			else if (n == look && there)	there();
			else if (n == end && escape)	QTest::keyClick(win, Qt::Key_Escape);
			else if (n == end + 1)		QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, to);
			else if (n == end && !escape)	QVERIFY(XWin::IsBusy());
		};
		QTest::mouseMove(win, from);
		QTest::mousePress(win, Qt::LeftButton, m, from);
		Later(30, next);
		QVERIFY(QTest::qWaitFor([&] { return n > done; }));
		QVERIFY(!XWin::IsBusy());
	}
#define DRAG(...)	do { DragRow(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
#define NEED_DRAGS()	do { if (!SyntheticDrags()) QSKIP("NOT TESTED: this system wants a real mouse button for a drag, see treeDragsWithARealMouse"); } while (0)

	void openTimerEndsWithTheDrag()							// else the next press opens the folder that the drag was over
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		for (int n = 0; n < 10; ++n)						// it must still wait when the drag ends. On a machine that stalls the folder opens before that.
		{
			tree.list->collapse(tree.Row("Shed"));
			DRAG(doc.Window(), tree.At("Tower"), tree.At("Shed"), Qt::NoModifier, true);
			if (!tree.list->isExpanded(tree.Row("Shed"))) break;
		}
		QVERIFY2(!tree.list->isExpanded(tree.Row("Shed")), "each drag took longer than a folder waits");
		const QPoint at = tree.At("Hangar");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		Move(doc.Window(), at + QPoint(2, 0));				// too little for a drag, but Qt gets ready for it
		QTest::qWait(1000);
		QVERIFY(!tree.list->isExpanded(tree.Row("Shed")));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
	}

	void dropInHierarchy_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void dropInHierarchy()
	{
		NEED_DRAGS();
		QFETCH(bool, floating);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		if (floating)
		{
			tree.dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(tree.dock->windowHandle()));
			tree.dock->windowHandle()->setPosition(ImplOf(doc.w)->mapToGlobal(QPoint(450, 0)));
			QTest::qWait(200);
		}
		QWindow * win = tree.list->window()->windowHandle();
		auto at = [&](const char * name, double height = 0.5) { return tree.list->viewport()->mapTo(tree.list->window(), InRow(tree, name, height)); };
		auto click = [&](const char * name) { QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, at(name)); };
		const QStringList none, select("Change Selection"), move("Reorder");
		QStringList made;
#define MAKES(what, steps)	do { made = NewSteps(doc, [&] { what; }); if (QTest::currentTestFailed()) return; QCOMPARE(made, steps); } while (0)
		auto works = [&]									// after a drag the mouse and the keys do what they always do
		{
			click("Taxi");
			QCOMPARE(NewSteps(doc, [&] { QTest::keyClick(win, Qt::Key_Down); }), QStringList("Change Selection"));
			QCOMPARE(tree.Marked(), tree.Selected());
			QCOMPARE(NewSteps(doc, [&] { click("Two"); }), QStringList("Change Selection"));
			QVERIFY(tree.IsOnly("Two"));
		};

		// A row that wasn't selected. The drag gets the release that would have told the document.
		click("Taxi");
		MAKES(DragRow(win, at("Tower"), at("Taxi", 0.1)), select + move);
		QCOMPARE(Outline(doc), QString("A(Tower Taxi Hangar Shed(One Two))"));
		QVERIFY(tree.IsOnly("Tower"));
		MAKES(QTest::keyClick(win, Qt::Key_Up), select);	// without a click before it
		QCOMPARE(tree.Marked(), tree.Selected());
		works();
		QVERIFY(!QTest::currentTestFailed());

		// On what is dragged, and next to it: Qt refuses
		const string before = doc.Content();
		if (!floating)										// nothing in here depends on that
		{
			click("Shed");
			for (double height : { 0.1, 0.5, 0.97 }) MAKES(DragRow(win, at("Shed"), at("Shed", height) + QPoint(30, 0)), none);
			MAKES(DragRow(win, at("Shed"), at("One")), none);
			QVERIFY(doc.Content() == before && tree.IsOnly("Shed"));
		}

		// Escape. The row stays selected, as after a click.
		MAKES(DragRow(win, at("Hangar"), at("Tower", 0.1), Qt::NoModifier, true), select);
		QVERIFY(doc.Content() == before && tree.IsOnly("Hangar"));
		MAKES(QTest::keyClick(win, Qt::Key_Down), select);
		QCOMPARE(tree.Marked(), tree.Selected());
		works();
		QVERIFY(!QTest::currentTestFailed());

		if (floating) return;

		// Several, begun on one of them
		click("Hangar");
		QTest::mouseClick(win, Qt::LeftButton, Qt::ControlModifier, at("Two"));
		MAKES(DragRow(win, at("Two"), at("Tower", 0.1)), move);
		QCOMPARE(Outline(doc), QString("A(Hangar Two Tower Taxi Shed(One))"));
		QCOMPARE(tree.Selected().size(), size_t(2));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);

		// A drag that begins on an icon is none
		MAKES(QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, tree.list->viewport()->mapTo(tree.list->window(), tree.list->visualRect(tree.Row("Two", 1)).center()));
			Move(win, at("Taxi", 0.1)); QVERIFY(!XWin::IsBusy()); QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, at("Taxi", 0.1)), none);
		QVERIFY(doc.Content() == before);
	}

	void nextDragBeginsWithoutLine()						// that of the last one, until the mouse is over a place for the drop
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		DRAG(doc.Window(), tree.At("Tower"), tree.list->viewport()->mapTo(ImplOf(doc.w), InRow(tree, "Taxi", 0.1)));
		QVERIFY(tree.IsOnly("Tower"));
		const QPoint from = tree.At("Hangar");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
		QTest::mouseMove(doc.Window(), from + QPoint(2, 0));		// too little for a drag
		auto look = [&] { return tree.list->viewport()->grab().toImage(); };
		const QImage begun = look();
		tree.list->setDropIndicatorShown(false);
		QVERIFY(begun == look());
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, from + QPoint(2, 0));
	}

	void onlyTheLeftButtonDrags()							// Qt drags with any. A press of the right one that slips a little must still be a menu.
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Taxi");
		struct Drags : public QObject {						// a QDrag of the view is its child
			int		count = 0;
			bool	eventFilter(QObject *, QEvent * e) override	{ count += e->type() == QEvent::ChildAdded; return false; }
		} drags;
		tree.list->installEventFilter(&drags);
		QWidget * view = tree.list->viewport();
		const QPoint from = InRow(tree, "Taxi", 0.5), to = InRow(tree, "Tower", 0.5);
		for (Qt::MouseButton b : { Qt::RightButton, Qt::MiddleButton })
		{
			auto send = [&](QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons)		// no menu comes from these
			{
				QMouseEvent e(type, at, view->mapToGlobal(at), button, buttons, Qt::NoModifier);
				QCoreApplication::sendEvent(view, &e);
			};
			QTimer::singleShot(1000, view, [] { if (XWin::IsBusy()) QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); });
			send(QEvent::MouseButtonPress, from, b, b);
			for (int n = 1; n <= 4; ++n) send(QEvent::MouseMove, from + (to - from) * n / 4, Qt::NoButton, b);
			send(QEvent::MouseButtonRelease, to, b, Qt::NoButton);
			QCOMPARE(drags.count, 0);
			QVERIFY(tree.IsOnly("Taxi"));
		}
	}

	static void	LoseRelease(const Doc& doc, QPoint at)			// a box takes it
	{
		QMessageBox box(ImplOf(doc.w));
		box.addButton(QMessageBox::Ok);
		QTimer::singleShot(100, &box, [&]
		{
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			box.accept();
			WakeLoops();								// the Mac's own box waits for an event
		});
		box.exec();
	}
	static QPoint	TriangleOfAirport(const Hierarchy& tree)
	{
		const QRect airport = tree.list->visualRect(tree.model->index(0, 0));
		return tree.list->viewport()->mapTo(ImplOf(tree.doc.w), QPoint(airport.left() - tree.list->indentation() / 2, airport.center().y()));
	}
	void triangleAfterLostRelease()							// while a selection was drawn. The next click on a triangle works.
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const QPoint from = tree.BelowRows(60), to = tree.At("Tower");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
		DragTo(tree.list, ImplOf(doc.w), from, to, Qt::NoModifier);
		QVERIFY(tree.Marked().size() > 0);
		LoseRelease(doc, to);
		const QPoint triangle = TriangleOfAirport(tree);
		for (bool open : { false, true })
		{
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, triangle);
			QCOMPARE(tree.list->isExpanded(tree.model->index(0, 0)), open);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
		}
	}

	void noDragAfterLostRelease()							// a press on a triangle begins none, and must not go on with the one before it
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		int drags = 0;
		struct Drags : public QObject {						// a QDrag of the view is its child
			int *	count;
			bool	eventFilter(QObject *, QEvent * e) override	{ *count += e->type() == QEvent::ChildAdded; return false; }
		} filter;
		filter.count = &drags;
		const QPoint from = tree.At("Tower");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
		Move(doc.Window(), from + QPoint(1, 0));			// too little for a drag, but Qt gets ready for it
		LoseRelease(doc, from);
		const QPoint triangle = TriangleOfAirport(tree);
		tree.list->installEventFilter(&filter);
		QTimer escape;
		connect(&escape, &QTimer::timeout, [] { if (XWin::IsBusy()) QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); });
		escape.start(1000);
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, triangle);
		const QPoint beside = triangle + QPoint(tree.list->indentation() / 2 + 3, 0);		// Qt drops moves on the triangle itself
		Move(doc.Window(), beside);
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, beside);
		QCOMPARE(drags, 0);
		QCOMPARE(tree.Marked(), tree.Selected());			// Qt draws a selection there, as always
	}

	void dropMovesWhatIsMarked()							// and nothing that is selected but has no row, also if Ctrl was down
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		const string before = doc.Content();
		struct Way { Qt::KeyboardModifiers m; bool shortcut; };		// that comes while the button is down
		for (bool search : { true, false })
			for (auto [m, shortcut] : { Way{ Qt::NoModifier, false }, Way{ Qt::ControlModifier, false }, Way{ Qt::ControlModifier, true } })
			{
				WED_Thing * hidden = search ? doc.Find("Hangar") : node;
				hidden->StartOperation("Select");
				sel->Select(hidden);
				hidden->CommitOperation();
				tree.search->setText(search ? "t" : "");
				QVERIFY(tree.Marked().empty());
				if (shortcut) Later(5, [&] { doc.Key(Qt::Key_F12, Qt::ControlModifier); });
				DRAG(doc.Window(), tree.At("Tower"), tree.At("Two"), m);
				QCOMPARE(Outline(doc), QString("A(Taxi Hangar Shed(One Two Tower))"));
				QVERIFY(tree.IsOnly("Tower"));
				doc.w->HandleCommand(gui_Undo);
				QVERIFY(doc.Content() == before);
			}
	}

	void dropFromOtherDocument()							// a tree takes only what comes from itself
	{
		NEED_DRAGS();
		NEED_SCREEN(1650, 700);
		Doc docs[2];
		for (Doc& d : docs)
		{
			d = NewDoc();
			FILL(d);
			ImplOf(d.w)->move(&d == docs ? 10 : 830, 50);
		}
		Hierarchy from(docs[0]), to(docs[1]);
		to.Click("Hangar");
		from.Click("Hangar");
		QTest::qWait(300);
		const string before[2] = { docs[0].Content(), docs[1].Content() };
		const QPoint target = ImplOf(docs[0].w)->mapFromGlobal(ImplOf(docs[1].w)->mapToGlobal(to.At("Taxi") - QPoint(0, 6)));
		struct Arrivals : public QObject {
			int		count = 0, accepted = 0;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() != QEvent::DragEnter && e->type() != QEvent::DragMove) return false;		// no moves come once the first is refused
				++count;
				o->removeEventFilter(this);
				QCoreApplication::sendEvent(o, e);
				accepted += e->isAccepted();
				o->installEventFilter(this);
				return true;
			}
		} arrivals;
		to.list->viewport()->installEventFilter(&arrivals);
		const QStringList made = NewSteps(docs[1], [&] { DragRow(docs[0].Window(), from.At("Tower"), target); });
		QCOMPARE(made, QStringList());
		QVERIFY2(arrivals.count > 0, "it never got there");
		QCOMPARE(arrivals.accepted, 0);
		QVERIFY(docs[0].Content() == before[0] && docs[1].Content() == before[1]);
		QVERIFY(from.IsOnly("Tower") && to.IsOnly("Hangar"));
		DRAG(docs[0].Window(), from.At("Tower"), from.At("Taxi") - QPoint(0, 6));		// the next one works
		QCOMPARE(Outline(docs[0]), QString("A(Tower Taxi Hangar)"));

		// Nor does the map or anything else in its own window
		const string after = docs[0].Content();
		int b[4];
		docs[0].w->GetMapPane()->GetMap()->GetBounds(b);
		DRAG(docs[0].Window(), from.At("Hangar"), docs[0].At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2));
		DRAG(docs[0].Window(), from.At("Hangar"), from.search->mapTo(ImplOf(docs[0].w), from.search->rect().center()));
		QVERIFY(docs[0].Content() == after && from.search->text().isEmpty());
	}

	static double WorkOfThisThread(void)						// in ms
	{
#if LIN
		timespec t;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
		return t.tv_sec * 1000.0 + t.tv_nsec / 1000000.0;
#else
		return 0.0;
#endif
	}

	void treeDragsWithARealMouse()							// on Wayland, where a drag needs one. In KWin 6 without a screen, with drag_real_input.py.
	{
		if (QGuiApplication::platformName() != "wayland") QSKIP("dropInHierarchy tests it");
		QProcess mouse;
		mouse.start("python3", { QFileInfo(__FILE__).dir().filePath("drag_real_input.py"), "--commands" });
		auto answer = [&](const char * end)
		{
			QByteArray said;
			(void) QTest::qWaitFor([&]
			{
				while (mouse.canReadLine() && !said.endsWith(end)) said += mouse.readLine();
				return said.endsWith(end) || mouse.state() == QProcess::NotRunning;
			}, 30000);
			return said;
		};
		auto end = qScopeGuard([&]
		{
			mouse.closeWriteChannel();
			if (!mouse.waitForFinished(5000)) mouse.kill();
		});
		if (!answer("ready\n").endsWith("ready\n")) QSKIP(qPrintable("NOT TESTED: no real mouse here: " + QString::fromLocal8Bit(mouse.readAllStandardError().trimmed().split('\n').last())));

		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		im->showFullScreen();								// else nobody knows where the window is
		QTRY_COMPARE(im->geometry().size(), im->screen()->size());
		QTest::qWait(500);
		auto at = [&](const char * name, double height = 0.5) { return QPoint(100, InRow(tree, name, height).y()); };
		auto place = [&](QPoint in_view)
		{
			const QPoint p = tree.list->viewport()->mapTo(im, in_view);
			return QString("%1 %2").arg(p.x()).arg(p.y());
		};
		auto told = [&](const QString& what)				// and WED has all events that come of it. No pauses: a busy compositor can take a second for one step.
		{
			mouse.write(what.toUtf8() + "\n");
			if (!answer("done\n").endsWith("done\n")) return false;
			WaitForCompositor();
			QCoreApplication::processEvents();
			return true;
		};
		auto clicks = [&](const char * name) { return NewSteps(doc, [&] { QVERIFY(told("move " + place(at(name)) + "; down; up")); }); };
		// The button goes up, or Escape down, only once the drag is there and the compositor has WED's answer to that. Before, it would take the drop back.
		auto drags = [&](const char * name, QPoint to, const QString& end = "up", int stay = 0)
		{
			struct Arrival : public QObject {
				QPoint		to;
				bool		there = false;
				double		moved = 0.0, work = -1.0;		// WED's own work from the move that starts the drag until there is a QDrag, in ms of processor time: neither the compositor nor other programs count
				bool	eventFilter(QObject *, QEvent * e) override
				{
					if (e->type() == QEvent::MouseMove) moved = WorkOfThisThread();
					if (e->type() == QEvent::ChildAdded && work < 0.0) work = WorkOfThisThread() - moved;		// a QDrag of the view is its child
					if (e->type() == QEvent::DragMove) there = (static_cast<QDragMoveEvent *>(e)->position().toPoint() - to).manhattanLength() <= 2;
					return false;
				}
			} arrival;
			arrival.to = to;
			tree.list->viewport()->installEventFilter(&arrival);
			tree.list->installEventFilter(&arrival);
			bool ended = false;
			QTimer watch;									// the event loop of the drag runs inside of ours
			connect(&watch, &QTimer::timeout, [&]
			{
				if (!arrival.there) return;
				watch.stop();
				Later(stay, [&]
				{
					WaitForCompositor();
					mouse.write(end.toUtf8() + "\n");
					ended = true;
				});
			});
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			return NewSteps(doc, [&]
			{
				watch.start(5);
				mouse.write(QString("move %1; down; glide %2 12\n").arg(place(at(name)), place(to)).toUtf8());
				QVERIFY(answer("done\n").endsWith("done\n"));
				QVERIFY(QTest::qWaitFor([&] { return ended && !XWin::IsBusy(); }, 30000));
				QVERIFY(answer("done\n").endsWith("done\n"));
				QVERIFY(told(end == "up" ? "" : "up"));
				QVERIFY2(arrival.work >= 0.0 && arrival.work < 200.0, qPrintable(QString("WED worked for %1 ms before the drag").arg(arrival.work)));
			});
		};
		const QString escape("key 1");
		const QStringList none, select("Change Selection"), move("Reorder");
		auto works = [&]									// the next click, and a key
		{
			clicks("Two");
			QCOMPARE(clicks("Taxi"), select);
			QVERIFY(tree.IsOnly("Taxi"));
			QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Down); }), select);
			QCOMPARE(tree.Marked(), tree.Selected());
		};
#define WORKS()	do { works(); if (QTest::currentTestFailed()) return; } while (0)

		QCOMPARE(drags("Tower", at("Taxi", 0.1)), select + move);
		QCOMPARE(Outline(doc), QString("A(Tower Taxi Hangar Shed(One Two))"));
		QVERIFY(tree.IsOnly("Tower"));
		WORKS();
		const string before = doc.Content();
		clicks("Tower");
		QCOMPARE(drags("Tower", at("Two"), escape), none);
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
		WORKS();
		clicks("Tower");
		QCOMPARE(drags("Tower", InEmptyArea(tree)), none);			// refused
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
		WORKS();

		// A closed folder opens when the drag waits over it, and the one that is dragged stays closed
		tree.list->collapse(tree.Row("Shed"));
		drags("Shed", at("Taxi"), escape, 1200);
		QVERIFY(!tree.list->isExpanded(tree.Row("Shed")));
		drags("Tower", at("Shed"), escape, 1200);
		QVERIFY(tree.list->isExpanded(tree.Row("Shed")));
		QVERIFY(doc.Content() == before);
		WORKS();

		// A selected node has no row, so it doesn't come along
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		node->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(node);
		node->CommitOperation();
		QCOMPARE(drags("Tower", at("Two")), select + move);
		QCOMPARE(Outline(doc), QString("A(Taxi Hangar Shed(One Two Tower))"));
		QVERIFY(tree.IsOnly("Tower"));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);
		WORKS();

		// At the edge of a long tree it scrolls
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(200, "T") + "]").c_str(), 4), string());
		tree.list->scrollToTop();
		QScrollBar * bar = tree.list->verticalScrollBar();
		QCOMPARE(bar->value(), 0);
		QCOMPARE(drags("Tower", QPoint(100, tree.list->viewport()->height() - 5), escape, 1500), select);
		QVERIFY2(bar->value() > 20, qPrintable(QString::number(bar->value())));
		const int there = bar->value();
		QTest::qWait(300);
		QCOMPARE(bar->value(), there);						// and stops
		QVERIFY(told("move " + place(QPoint(100, 60)) + "; down; up"));
		QCOMPARE(tree.Marked().size(), size_t(1));
		QCOMPARE(tree.Marked(), tree.Selected());
	}

	void closeDuringTreeDrag_data()
	{
		QTest::addColumn<bool>("escape");
		QTest::newRow("drop") << false;
		QTest::newRow("escape") << true;
	}
	void closeDuringTreeDrag()								// it closes once the drag is over
	{
		NEED_DRAGS();
		QFETCH(bool, escape);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		DRAG(doc.Window(), tree.At("Tower"), tree.At("Taxi") - QPoint(0, 6), Qt::NoModifier, escape, [&]
		{
			CloseBox(doc.w);
			QVERIFY(doc.IsOpen() && list);
		});
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
	}

	void quitDuringTreeDrag()								// the menu refuses, and what the start window's close box asks comes once the drag is over
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		sSaveAnswers = { close_Cancel };
		DRAG(doc.Window(), tree.At("Tower"), tree.At("Taxi") - QPoint(0, 6), Qt::NoModifier, false, [&]
		{
			string name;
			int check = 0;
			QVERIFY(!gApplication->MenuQuery(doc.w, gui_Quit, name, check));
			CloseBox(mStart);
			QCOMPARE(sSavePrompts, 0);
		});
		QTRY_COMPARE(sSavePrompts, 1);
		QVERIFY(doc.IsOpen() && tree.IsOnly("Tower"));
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Tower", "Taxi", "Hangar" }));
		tree.Click("Taxi");
		QVERIFY(tree.IsOnly("Taxi"));
	}

	void treeCommands_data()
	{
		QTest::addColumn<bool>("shortcut");
		QTest::newRow("shortcut") << true;
		QTest::newRow("menu") << false;
	}
	void treeCommands()										// with the focus in the tree they act on the document
	{
		QFETCH(bool, shortcut);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(2, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		auto command = [&](int cmd, Qt::Key key, Qt::KeyboardModifiers m)
		{
			return NewSteps(doc, [&] { if (shortcut) doc.Key(key, m); else doc.w->DispatchHandleCommand(cmd); });
		};
		const Qt::KeyboardModifiers both = Qt::ControlModifier | Qt::ShiftModifier;
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.Key(Qt::Key_V);
		const int undos = CountUndos(doc);
		tree.Click("Hangar");
		QTRY_VERIFY(tree.list->hasFocus());
		const auto tool = pane->GetCurrentTool();
		for (const char * k : { "m", "v", "b" }) doc.Type(k);
		QCOMPARE(pane->GetCurrentTool(), tool);
		while (CountUndos(doc) > undos) doc.w->HandleCommand(gui_Undo);

		tree.Click("Hangar");
		const int rows = tree.Rows().size();
		QCOMPARE(command(gui_Duplicate, Qt::Key_D, both), QStringList("Duplicate"));
		QCOMPARE(tree.Rows().size(), rows + 1);
		doc.w->HandleCommand(gui_Undo);
		tree.Click("Tower");
		QCOMPARE(command(wed_MoveFirst, Qt::Key_BracketLeft, both), QStringList("Reorder"));
		QCOMPARE(tree.Rows()[1], QString("Tower"));
		tree.Click("Hangar", 0, Qt::ControlModifier);
		QCOMPARE(command(wed_Group, Qt::Key_G, Qt::ControlModifier), QStringList("Group"));
		QCOMPARE(tree.Rows().size(), rows + 1);
		QVERIFY(tree.list->hasFocus());
		QCOMPARE(command(gui_SelectAll, Qt::Key_A, Qt::ControlModifier), QStringList("Select All"));
		QCOMPARE(tree.Selected().size(), size_t(1));		// the top level, not Qt's own that marks each row
		QCOMPARE(tree.Marked(), tree.Selected());

		tree.Edit("Taxi");
		tree.Editor()->deselect();
		QCOMPARE(command(gui_SelectAll, Qt::Key_A, Qt::ControlModifier), QStringList());
		QVERIFY(tree.Editor());
		QCOMPARE(tree.Editor()->selectedText(), QString("Taxi"));
		QVERIFY(tree.IsOnly("Taxi"));
	}

	// Runs f while the context menu is open, that `open` opens. False if none came.
	static bool	WithMenu(std::function<void(void)> open, std::function<void(QMenu *)> f = [](QMenu *) { })
	{
		KeepPopup keep;
		bool seen = false;
		QTimer poll;
		connect(&poll, &QTimer::timeout, [&]
		{
			QMenu * menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
			if (!menu) return;
			if (!std::exchange(seen, true)) f(menu);
			keep.Stop();
			menu->close();									// if f hasn't
		});
		poll.start(30);
		open();
		return QTest::qWaitFor([] { return !QApplication::activePopupWidget(); }) && seen;
	}

	void treeExpandCollapse()								// in the context menu
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[" + GroupOf("One", GroupOf("Two", Towers(2, "a"))) + "," + GroupOf("Empty", "") + "]").c_str()), string());
		Hierarchy tree(doc);
		const string before = doc.Content();
		const int folders = tree.model->GetFolders().size();
		QCOMPARE(folders, 4);
		const QStringList all = tree.Rows();
		auto closed = [&]
		{
			doc.d->Save();
			return int(ClosedIn(doc.File()).size());
		};
		QPoint at;
		auto press = [&]
		{
			for (int n = 1; n >= 0; --n) QTest::mouseMove(doc.Window(), at - QPoint(n, 0));		// a real one gets there first, and Qt sends the menu to the widget that had it last
			if (IBM)	QTest::mouseClick(doc.Window(), Qt::RightButton, Qt::NoModifier, at);
			else		QTest::mousePress(doc.Window(), Qt::RightButton, Qt::NoModifier, at);
		};
		auto right = [&] { at = tree.At("Hangar"); press(); };
		auto up = [&] { if (!IBM) QTest::mouseRelease(doc.Window(), Qt::RightButton, Qt::NoModifier, at); };	// where the press opens the menu, the menu gets this
		auto choose = [&](int n)
		{
			return WithMenu(right, [&](QMenu * menu)
			{
				up();
				QCOMPARE(menu->actions().size(), qsizetype(2));
				QCOMPARE(menu->actions()[0]->text(), QString("Expand All"));
				QCOMPARE(menu->actions()[1]->text(), QString("Collapse All"));
				for (int i = 0; i <= n; ++i) QTest::keyClick(menu, Qt::Key_Down);
				QTest::keyClick(menu, Qt::Key_Return);
			});
		};
		tree.Click("Hangar");
		QCOMPARE(closed(), 0);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(choose(1)); }), QStringList());
		QCOMPARE(tree.Rows(), QStringList(all[0]));
		QCOMPARE(closed(), folders);
		QVERIFY(tree.IsOnly("Hangar"));
		tree.list->expand(tree.model->index(0, 0));			// only that one
		QCOMPARE(tree.Rows(), QStringList({ all[0], "One", "Empty", "Taxi", "Hangar", "Tower" }));
		QVERIFY(WithMenu(press, [&](QMenu *) { up(); }));	// beside the rows by now
		tree.Click("Hangar");
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(choose(0)); }), QStringList());
		QCOMPARE(tree.Rows(), all);
		QCOMPARE(closed(), 0);
		QPointer<QMenu> opened;
		QVERIFY(WithMenu(right, [&](QMenu * menu) { opened = menu; QVERIFY(!XWin::IsBusy()); up(); QTest::keyClick(menu, Qt::Key_Escape); }));
		QTRY_VERIFY(!opened);
		QTRY_COMPARE(QApplication::focusWidget(), tree.list);		// on Wayland only later
		QCOMPARE(tree.Rows(), all);

		// A search opens all anyway
		tree.search->setText("hang");
		QVERIFY(WithMenu(right, [&](QMenu * menu) { up(); for (QAction * a : menu->actions()) QVERIFY(!a->isEnabled()); }));
		tree.search->clear();

		// The menu key: at the current row
		tree.Click("Tower");
		QTRY_COMPARE(QApplication::focusWidget(), tree.list);
		QVERIFY(WithMenu([&]
		{
			QWindowSystemInterface::handleContextMenuEvent<QWindowSystemInterface::SynchronousDelivery>(doc.Window(), false, QPoint(5, 5), doc.Window()->mapToGlobal(QPoint(5, 5)), Qt::NoModifier);
		}, [&](QMenu * menu)
		{
			for (QAction * a : menu->actions()) QVERIFY(a->isEnabled());
			if (QGuiApplication::platformName() == "wayland") return;		// Qt doesn't know there where a popup is
			const QPoint at = tree.list->viewport()->mapFromGlobal(menu->pos());
			QVERIFY2(QRect(0, tree.list->visualRect(tree.Row("Tower")).top(), tree.list->viewport()->width(), 40).contains(at), qPrintable(QString("%1 %2").arg(at.x()).arg(at.y())));
		}));

		// No keys and no commands reach the document meanwhile
		QVERIFY(WithMenu(right, [&](QMenu * menu)
		{
			up();
			QTest::keyClick(menu, Qt::Key_Delete);
			QTest::keyClick(menu, Qt::Key_Z, Qt::ControlModifier);
		}));
		QVERIFY(doc.Content() == before);

		// Not while the left button draws a selection
		QVERIFY(!WithMenu([&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
			QTest::mouseClick(doc.Window(), Qt::RightButton, Qt::NoModifier, tree.At("Hangar"));
			QTest::qWait(100);
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
		}));

		// The window closes under it
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		QVERIFY(WithMenu(right, [&](QMenu *) { up(); CloseBox(doc.w); }));
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
	}

	static string	Towers(int count, const char * name)		// JSON
	{
		string all;
		for (int n = 0; n < count; ++n)
			all += string(n ? "," : "") + "{\"class\": \"WED_TowerViewpoint\", \"props\": {\"hierarchy.name\": \"" + name + to_string(n) + "\", \"point.latitude\": 42.0, \"point.longitude\": -71.0}}";
		return all;
	}

	void treeFollowsMap()									// marks what is selected there, and scrolls if none of it can be seen
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QCOMPARE(NewSteps(doc, [&] { doc.Select("Tower"); }), QStringList("Select"));
		QVERIFY(tree.IsOnly("Tower"));
		tree.list->setFocus();
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Up); }), QStringList("Change Selection"));		// from what was picked there
		QVERIFY(tree.IsOnly("Hangar"));

		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[" + Towers(200, "T") + "]").c_str()), string());
		QScrollBar * bar = tree.list->verticalScrollBar();
		bar->setValue(0);
		QVERIFY(!tree.IsInView("T199"));
		doc.Select("T199");
		QVERIFY(tree.IsInView("T199") && tree.IsOnly("T199"));
		bar->setValue(100);
		const QString seen = tree.list->indexAt(QPoint(0, 0)).siblingAtRow(tree.list->indexAt(QPoint(0, 0)).row() + 3).data().toString();
		doc.Select(seen.toStdString());
		QCOMPARE(bar->value(), 100);						// it can be seen already
		doc.Select("T5");
		tree.Click("T100", 0, Qt::ControlModifier);
		const int place = bar->value();
		QVERIFY(!tree.IsInView("T5"));
		tree.Click("T100", 0, Qt::ControlModifier);
		QVERIFY(tree.IsOnly("T5"));
		QCOMPARE(bar->value(), place);						// the user is here, not there
		doc.Select("T6");
		tree.list->collapse(tree.model->Find(apt->GetID()));
		doc.Select("T5");
		QVERIFY(!tree.list->isExpanded(tree.model->Find(apt->GetID())));
		QCOMPARE(tree.Rows().size(), 1);
		QVERIFY(tree.IsOnly("T5"));
		tree.list->expandAll();

		// While the library covers it, or the panel is closed, it waits
		for (bool closed : { false, true })
		{
			bar->setValue(0);
			if (closed) tree.dock->close(); else ToFront(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
			QTRY_VERIFY(!tree.list->isVisible());
			doc.Select(closed ? "T150" : "T199");
			QTest::qWait(50);
			if (closed) tree.dock->show();
			tree.dock->raise();
			QTRY_VERIFY(tree.list->isVisible());
			QTest::qWait(100);
			QVERIFY(tree.IsInView(closed ? "T150" : "T199"));
		}
		bar->setValue(0);									// if nothing was selected meanwhile, the user's place stays
		ToFront(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
		ToFront(tree.dock);
		QTest::qWait(100);
		QCOMPARE(bar->value(), 0);

		Doc other = NewDoc();								// whose tree nobody has seen yet
		FILL(other);
		QCOMPARE(AddTo(WED_GetCurrentAirport(other.d), ("[" + Towers(200, "T") + "]").c_str()), string());
		other.Select("T120");
		Hierarchy unseen(other);
		QTest::qWait(100);
		QVERIFY(unseen.IsOnly("T120") && unseen.IsInView("T120"));
	}

	void clickDropsWhatHasNoRow()							// else Delete would remove something that nobody sees
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0), * hangar = doc.Find("Hangar");
		auto only_node = [&] { node->StartOperation("Select"); sel->Clear(); sel->Insert(node); node->CommitOperation(); };
		auto both = [&] { node->StartOperation("Select"); sel->Clear(); sel->Insert(node); sel->Insert(hangar); node->CommitOperation(); };
		both();
		tree.Click("Tower", 0, Qt::ControlModifier);
		QCOMPARE(sel->GetSelectionCount(), 3);						// Ctrl adds
		both();
		tree.Click("Hangar");										// is marked already, so Qt sends no signal
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(hangar));
		both();
		tree.Click("Tower", 1);										// an icon: changes no selection
		QCOMPARE(sel->GetSelectionCount(), 2);
		QVERIFY(WithMenu([&] { tree.Click("Hangar", 0, Qt::NoModifier, Qt::RightButton); }));
		QCOMPARE(sel->GetSelectionCount(), 2);

		// The triangle of a folder selects nothing either
		const QModelIndex apt = tree.model->Find(hangar->GetParent()->GetID());
		const QRect r = tree.list->visualRect(apt);
		for (bool open : { false, true })
		{
			QCOMPARE(NewSteps(doc, [&] { Library::Click(tree.list->viewport(), QPoint(r.left() - tree.list->indentation() / 2, r.center().y())); }), QStringList());
			QCOMPARE(tree.list->isExpanded(apt), open);
			QCOMPARE(sel->GetSelectionCount(), 2);
		}

		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			only_node();
			QCOMPARE(tree.Marked().size(), size_t(0));
			const QPoint from = tree.BelowRows(60), to(from.x(), tree.At("Hangar").y());
			QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
			DragTo(tree.list, ImplOf(doc.w), from, to, m);
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, to);
			QCOMPARE(tree.Marked().size(), size_t(2));
			QCOMPARE(sel->IsSelected(node), bool(m));
			QCOMPARE(sel->GetSelectionCount(), m ? 3 : 2);
		}
		only_node();												// a click beside the rows drops it too
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
		QCOMPARE(sel->GetSelectionCount(), 0);
	}

	void treeFollowsDocument()								// keeps open folders and the place, and makes no steps of its own
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[{\"class\": \"WED_Group\", \"props\": {\"hierarchy.name\": \"Shut\"}, \"children\": [" + Towers(3, "In") + "]}," + Towers(80, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		const int shut = doc.Find("Shut")->GetID();
		tree.list->collapse(tree.Row("Shut"));
		doc.d->Save();										// with the closed folder, as reverting brings back what is in the file
		doc.d->Revert();									// it has fewer decimals
		tree.list->verticalScrollBar()->setValue(30);
		QCOMPARE(NewSteps(doc, [&] { tree.Click("T40"); tree.Click("T41", 0, Qt::ControlModifier); }), QStringList({ "Change Selection", "Change Selection" }));

		std::function<void(WED_Thing *, QStringList&)> walk = [&](WED_Thing * in, QStringList& rows)
		{
			for (int n = 0; n < in->CountChildren(); ++n)
			{
				WED_Thing * t = in->GetNthChild(n);
				PropertyVal_t name;
				t->GetNthProperty(t->FindProperty("Name"), name);
				rows << QString::fromStdString(name.string_val);
				if (WED_IsFolder(t) && t->GetID() != shut) walk(t, rows);
			}
		};
		auto after = [&](const char * what, int command, const QStringList& steps, bool stays = true)
		{
			const int first = tree.model->GetID(tree.list->indexAt(QPoint(0, 0)));
			const int undos = CountUndos(doc);
			const QStringList made = NewSteps(doc, [&] { doc.w->HandleCommand(command); });
			QVERIFY2(made == steps, qPrintable(QString("%1: %2").arg(what, made.join(", "))));
			if (command == gui_Undo) QCOMPARE(CountUndos(doc), undos - 1);
			QStringList rows;
			walk(WED_GetWorld(doc.d), rows);
			QVERIFY2(tree.Rows() == rows, what);
			if (tree.model->HasRow(shut)) QVERIFY2(!tree.list->isExpanded(tree.model->Find(shut)), what);
			QVERIFY2(tree.Marked() == tree.Selected(), what);
			if (stays && tree.model->HasRow(first)) QVERIFY2(tree.model->GetID(tree.list->indexAt(QPoint(0, 0))) == first, what);
		};
#define AFTER(...)	do { after(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		AFTER("delete", gui_Clear, { "Clear" });
		QVERIFY(!doc.Find("T40"));
		AFTER("undo delete", gui_Undo, { });
		QCOMPARE(tree.Marked().size(), size_t(2));
		AFTER("redo delete", gui_Redo, { "Clear" });
		AFTER("undo delete again", gui_Undo, { });
		AFTER("group", wed_Group, { "Group" });
		AFTER("ungroup", wed_Ungroup, { "Ungroup" });
		AFTER("undo ungroup", gui_Undo, { });
		AFTER("undo group", gui_Undo, { });
		AFTER("move first", wed_MoveFirst, { "Reorder" });
		AFTER("undo move", gui_Undo, { });
		tree.Click("Shut");
		AFTER("delete the closed one", gui_Clear, { "Clear" });
		AFTER("undo that", gui_Undo, { }, false);			// it is selected again, but just above the first row
		QVERIFY(tree.IsInView("Shut"));
		QVERIFY(tree.model->HasRow(shut));
		tree.Click("T50");
		AFTER("delete before revert", gui_Clear, { "Clear" });
		sAnswers = { 1 };									// "Are you sure ..."
		AFTER("revert", gui_Revert, { "Revert from Saved." });
		QVERIFY(doc.Find("T50"));
		AFTER("undo revert", gui_Undo, { });
		QCOMPARE(NewSteps(doc, [&] { tree.Click("T51"); doc.Key(Qt::Key_Down); }), QStringList({ "Change Selection", "Change Selection" }));
	}

	static set<int>	ClosedIn(const string& file)			// the folders that a file has as closed
	{
		string xml = ReadFile(file);
		const size_t from = xml.find("<pref name=\"PropertyPane0/Closed\">");
		set<int> ids;
		if (from == string::npos) return ids;
		xml = xml.substr(from, xml.find("</pref>", from) - from);
		for (size_t p = 0; (p = xml.find("<item value=\"", p)) != string::npos; ++p) ids.insert(atoi(xml.c_str() + p + 13));
		return ids;
	}
	static void	SetClosedIn(const string& file, int id)		// 0: the file doesn't say
	{
		string xml = ReadFile(file);
		if (const size_t old = xml.find("<pref name=\"PropertyPane0/Closed\">"); old != string::npos) xml.erase(old, xml.find("</pref>", old) + 7 - old);
		if (id) xml.insert(xml.find("<prefs>") + 7, "\n<pref name=\"PropertyPane0/Closed\"><item value=\"" + to_string(id) + "\"/></pref>");
		QFile f(QString::fromStdString(file));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(xml.data(), xml.size());
	}
	static string	GroupOf(const char * name, const string& things)		// JSON
	{
		return string("{\"class\": \"WED_Group\", \"props\": {\"hierarchy.name\": \"") + name + "\"}, \"children\": [" + things + "]}";
	}

	void closedFoldersAreStored()							// by their IDs, as in older versions
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("One", Towers(2, "a")) + "," + GroupOf("Two", Towers(2, "b")) + "]").c_str()), string());
		const string file = doc.File();
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>());
		CloseAll();
		Open(doc);
		const int one = doc.Find("One")->GetID(), two = doc.Find("Two")->GetID();
		CloseAll();
		SetClosedIn(file, one);
		Open(doc);
		doc.d->Save();										// the library covers the tree, which nobody has seen yet
		QCOMPARE(ClosedIn(file), set<int>{ one });
		optional<Hierarchy> tree(doc);
		auto closed = [&]
		{
			set<int> ids;
			for (int id : tree->model->GetFolders())
				if (!tree->list->isExpanded(tree->model->Find(id))) ids.insert(id);
			return ids;
		};
		QCOMPARE(closed(), set<int>{ one });
		QVERIFY(!doc.d->IsDirty());

		tree->list->expand(tree->Row("One"));
		tree->list->collapse(tree->Row("Two"));
		QVERIFY(!doc.d->IsDirty());							// nobody is asked to save that
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });

		// A search opens everything, and none of that is stored
		tree->search->setText("b1");
		QCOMPARE(closed(), set<int>());
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });
		tree->list->collapse(tree->list->model()->index(0, 0));
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });
		tree->search->clear();
		QCOMPARE(closed(), set<int>{ two });

		// What is new is open. What is gone isn't stored, but is closed again if undo brings it back.
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Three", Towers(2, "c")) + "]").c_str()), string());
		QCOMPARE(closed(), set<int>{ two });
		tree->Click("Two");
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!doc.Find("Two"));
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(closed(), set<int>{ two });
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });

		// Reverting takes it from the file, also during a search
		tree->list->expand(tree->Row("Two"));
		tree->list->collapse(tree->Row("One"));
		sAnswers = { 1, 1, 1, 1, 1 };						// if it asks "Are you sure ..."
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>{ two });
		SetClosedIn(file, one);
		tree->search->setText("b1");
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());
		tree->search->clear();
		QCOMPARE(closed(), set<int>{ one });
		SetClosedIn(file, 0);
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());

		// Older versions can have the world closed, which has no row here
		const int world = WED_GetWorld(doc.d)->GetID();
		SetClosedIn(file, world);
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ world });
		SetClosedIn(file, 0);
		doc.w->HandleCommand(gui_Revert);

		tree->list->collapse(tree->Row("One"));
		doc.d->Save();
		CloseAll();
		Open(doc);
		tree.emplace(doc);
		QCOMPARE(closed(), set<int>{ one });
	}

	void closeNewFolders()									// as an import does. For all of it see gatewayImportOne.
	{
		for (bool before : { true, false })					// before or after the tree has heard of them
		{
			Doc doc = NewDoc();
			FILL(doc);
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Shut", Towers(2, "a")) + "," + GroupOf("Open", Towers(2, "b")) + "]").c_str()), string());
			Hierarchy tree(doc);
			auto open = [&](const char * name) { return tree.list->isExpanded(tree.Row(name)); };
			tree.list->collapse(tree.Row("Shut"));
			WED_Thing * world = WED_GetWorld(doc.d);
			world->StartCommand("Make");
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive()), * inner = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetName("New");
			group->SetParent(world, world->CountChildren());
			inner->SetName("Inner");
			inner->SetParent(group, 0);
			if (before) doc.w->GetHierarchy()->Close({ group->GetID() });
			world->CommitCommand();
			if (!before)
			{
				QVERIFY(open("New"));
				doc.w->GetHierarchy()->Close({ group->GetID() });
			}
			QVERIFY(!open("New") && !open("Shut") && open("Open"));
			doc.d->Save();
			QCOMPARE(ClosedIn(doc.File()), (set<int>{ group->GetID(), doc.Find("Shut")->GetID() }));
		}
	}

	void treeSearch()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Shut", Towers(2, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		tree.list->collapse(tree.Row("Shut"));
		const QStringList all = tree.Rows();
		QCOMPARE(all.mid(1), QStringList({ "Shut", "Taxi", "Hangar", "Tower" }));
		tree.Click("Hangar");
		QTRY_VERIFY(tree.IsOnly("Hangar"));
		const string before = doc.Content();

		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.search->mapTo(ImplOf(doc.w), tree.search->rect().center()));
		QTRY_VERIFY(tree.search->hasFocus());
		QCOMPARE(NewSteps(doc, [&]
		{
			doc.Type("hang");
			QCOMPARE(tree.search->text(), QString("hang"));
			QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
			QCOMPARE(tree.Marked(), tree.Selected());
			doc.Key(Qt::Key_Return);
			doc.Key(Qt::Key_Enter, Qt::KeypadModifier);
			doc.Key(Qt::Key_Escape);
			QVERIFY(tree.search->hasFocus());
			QCOMPARE(tree.search->text(), QString("hang"));
			for (int n = 0; n < 4; ++n) doc.Key(Qt::Key_Backspace);
			QCOMPARE(tree.Rows(), all);
			QVERIFY(tree.IsOnly("Hangar"));
			doc.Type("IN1");								// in a closed folder. Upper case is the same.
			QCOMPARE(tree.Rows(), QStringList({ all[0], "Shut", "In1" }));
			QCOMPARE(tree.Marked().size(), size_t(0));
			tree.search->clear();
			QCOMPARE(tree.Rows(), all);
			QVERIFY(tree.IsOnly("Hangar"));
			tree.search->setText("zzz");
			QCOMPARE(tree.Rows(), QStringList());
			tree.search->clear();
			QCOMPARE(tree.Rows(), all);
		}), QStringList());
		QVERIFY(doc.Content() == before);
		QVERIFY(tree.IsOnly("Hangar"));

		// If everything is found, the rows are the same as before, but not what is open
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Qa", Towers(2, "Qb")) + "]").c_str()), string());
		doc.Select(all[0].toStdString());
		doc.w->HandleCommand(gui_Clear);
		QCOMPARE(tree.Rows(), QStringList({ "Qa", "Qb0", "Qb1" }));
		tree.list->collapse(tree.Row("Qa"));
		tree.search->setText("q");
		QCOMPARE(tree.Rows(), QStringList({ "Qa", "Qb0", "Qb1" }));
		tree.search->clear();
		QCOMPARE(tree.Rows(), QStringList("Qa"));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(tree.Rows().mid(2), all.mid(1));

		// Changes of the document leave the search on
		tree.search->setText("hang");
		tree.Click("Hangar");
		doc.w->HandleCommand(gui_Clear);
		QCOMPARE(tree.Rows(), QStringList());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
		QVERIFY(tree.IsOnly("Hangar"));

		// What was picked among the results can be seen when they go
		tree.search->clear();
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(200, "T") + "]").c_str()), string());
		tree.search->setText("t17");
		tree.Click("T177");
		tree.search->clear();
		QVERIFY(tree.IsOnly("T177") && tree.IsInView("T177"));

		// also if it is in a closed folder, which then stays open. Others don't open.
		QCOMPARE(AddTo(doc.Find("Shut"), ("[" + GroupOf("Inner", Towers(1, "Deep")) + "," + GroupOf("Side", Towers(1, "Sd")) + "]").c_str()), string());
		for (const char * name : { "Inner", "Side", "Shut" }) tree.list->collapse(tree.Row(name));
		tree.search->setText("deep");
		tree.Click("Deep0");
		tree.search->setText("dee");
		tree.search->clear();
		QVERIFY(tree.IsOnly("Deep0") && tree.IsInView("Deep0"));
		QVERIFY(tree.list->isExpanded(tree.Row("Shut")) && tree.list->isExpanded(tree.Row("Inner")) && !tree.list->isExpanded(tree.Row("Side")));
		doc.Select("T50");
		doc.w->HandleCommand(gui_Clear);					// the tree is filled again
		QVERIFY(tree.list->isExpanded(tree.Row("Inner")) && !tree.list->isExpanded(tree.Row("Side")));

		// If nothing is selected, the tree goes back to where it was
		doc.w->HandleCommand(gui_SelectNone);
		tree.list->selectionModel()->setCurrentIndex(tree.Row("T80"), QItemSelectionModel::NoUpdate);
		tree.list->verticalScrollBar()->setValue(70);
		const int first = tree.model->GetID(tree.list->indexAt(QPoint(0, 0)));
		QVERIFY(first != tree.model->GetID(QModelIndex()));
		for (const char * text : { "h", "ha", "hang", "h" }) tree.search->setText(text);
		tree.search->clear();
		QCOMPARE(tree.model->GetID(tree.list->indexAt(QPoint(0, 0))), first);
		QVERIFY(tree.list->currentIndex() == tree.Row("T80"));

		// Upper and lower case are the same in all languages
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(1, "\u00c4rger") + "]").c_str()), string());
		tree.search->setText(QString::fromUtf8("\xc3\xa4RGER"));
		QCOMPARE(tree.Rows(), QStringList({ all[0], QString::fromUtf8("\xc3\x84rger0") }));
	}

	void bigHierarchy_data()
	{
		QTest::addColumn<int>("groups");
		QTest::newRow("15 groups") << 15;
		QTest::newRow("2000 groups") << 2000;
	}
	void bigHierarchy()										// 50000 objects make nobody wait
	{
		QFETCH(int, groups);
		const int count = 50000;
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		WED_Archive * archive = doc.d->GetArchive();
		const int bounds[4] = { 50, 50, 650, 850 };
		TestWindow window(bounds);
		window.AddPanel("library", "Library", xwin_panel_left, 300, new QWidget);
		WED_HierarchyPanel panel(&window, doc.w, archive, doc.d);		// one that does only what is timed here. The document's window has six tables more.
		archive->RemoveListener(&panel);
		QDockWidget * dock = ImplOf(&window)->findChild<QDockWidget *>("hierarchy");
		QTRY_VERIFY(!dock->widget()->isVisible());			// the library covers it
		ToFront(dock);
		QTreeView * list = dock->findChild<QTreeView *>();
		QLineEdit * search = dock->findChild<QLineEdit *>();
		WED_HierarchyModel * model = static_cast<WED_HierarchyModel *>(list->model());
		QTRY_VERIFY(list->viewport()->height() > 300);

		QTreeView plain;
		plain.resize(list->size());
		plain.setUniformRowHeights(true);
		plain.setSelectionMode(QAbstractItemView::ExtendedSelection);
		auto measure = [&]									// ms for a fixed piece of work of the same kind, only with Qt
		{
			QElapsedTimer clock;
			clock.start();
			QStandardItemModel filled;
			for (int n = 0; n < 20000; ++n) filled.appendRow(new QStandardItem("Object " + QString::number(n)));
			plain.setModel(&filled);
			plain.viewport()->grab();
			plain.setModel(nullptr);
			return clock.nsecsElapsed() / 1e6;
		};
		Timing timing(measure, to_string(groups) + " groups", [&] { list->viewport()->grab(); });
		auto timed = [&](const string& what, double usual, std::function<void(void)> f) { timing.Time(what, usual, f); };
		auto changed = [&](intptr_t what) { panel.ReceiveMessage(archive, msg_ArchiveChanged, what); };
		auto rows = [&] { int n = 0; for (QModelIndex i = model->index(0, 0); i.isValid(); i = list->indexBelow(i)) ++n; return n; };
		auto marked = [&] { return int(model->GetIDs(list->selectionModel()->selection()).size()); };

		vector<int> objects;
		QElapsedTimer clock;
		clock.start();
		world->StartCommand("Make");
		for (int g = 0; g < groups; ++g)
		{
			WED_Group * group = WED_Group::CreateTyped(archive);
			group->SetName("Group " + to_string(g));
			group->SetParent(world, g);
			for (int n = 0; n < count / groups + (g < count % groups); ++n)
			{
				WED_ObjPlacement * o = WED_ObjPlacement::CreateTyped(archive);
				o->SetName("Object " + to_string(objects.size()));
				o->SetResource("lib/test/shed.obj");
				o->SetParent(group, n);
				objects.push_back(o->GetID());
			}
		}
		world->CommitCommand();
		fprintf(stderr, "TIME   : %6lld ms in the whole window: make them, %d groups\n", (long long) clock.elapsed(), groups);
		QCOMPARE(int(objects.size()), count);

		for (int round = 0; timing.Again(round); ++round)
		{
			if (round)
			{
				doc.w->HandleCommand(gui_Undo);
				changed(wed_Change_Any);
				QCOMPARE(rows(), 0);
				doc.w->HandleCommand(gui_Redo);
			}
			timed("everything is new", 3.2, [&] { changed(wed_Change_CreateDestroy | wed_Change_Topology); });
			QCOMPARE(rows(), count + groups);
			timed("nothing has changed", 1, [&] { changed(wed_Change_Topology); });
			for (int each : { 1, 2 })							// not committed: the document's window would need long for so many
			{
				const string which = each == 1 ? " (all are selected)" : " (every second one is selected)";
				ISelection * sel = WED_GetSelect(doc.d);
				world = WED_GetWorld(doc.d);
				world->StartOperation("Select");
				sel->Clear();
				for (int n = 0; n < count; n += each) sel->Insert(dynamic_cast<ISelectable *>(archive->Fetch(objects[n])));
				timed("select" + which, each == 1 ? 2.9 : 10, [&] { changed(wed_Change_Selection); });
				QCOMPARE(marked(), count / each);
				timed("search, many are found" + which, each == 1 ? 4.2 : 6.9, [&] { search->setText("7"); });
				QVERIFY(marked() > count / each / 5 && marked() < count / each);
				timed("search ends" + which, each == 1 ? 6.2 : 12.3, [&] { search->clear(); });
				QCOMPARE(marked(), count / each);
				qsizetype can = 0;
				timed("a drag starts" + which, each == 1 ? 3.9 : 8, [&] { for (const QModelIndex& i : list->selectionModel()->selectedIndexes()) can += i.flags().testFlag(Qt::ItemIsDragEnabled); });
				QCOMPARE(can, qsizetype(count) / each * WED_HierarchyModel::ColumnCount);
				world->AbortOperation();
			}
			timed("select none", 1.9, [&] { changed(wed_Change_Selection); });
			QCOMPARE(marked(), 0);
			timed("search, many are found", 3.4, [&] { search->setText("1"); });
			QVERIFY(rows() > count / 3 && rows() < count);
			timed("search, few are found", 3.1, [&] { search->setText("777"); });
			QVERIFY(rows() > 0 && rows() < count / 100);
			timed("search, none is found", 2.7, [&] { search->setText("777q"); });
			QCOMPARE(rows(), 0);
			timed("search ends", 3, [&] { search->clear(); });
			QCOMPARE(rows(), count + groups);

			const vector<int> folders = model->GetFolders();
			doc.d->WriteIntSetPref("PropertyPane0/Closed", set<int>(folders.begin(), folders.end()));
			timed("all folders close", 0.5, [&] { panel.FromPrefs(doc.d); });
			QCOMPARE(rows(), groups);
			timed("search, all are found, in closed folders", 3.8, [&] { search->setText("o"); });
			QCOMPARE(rows(), count + groups);
			timed("search ends, all folders close", 1.3, [&] { search->clear(); });
			QCOMPARE(rows(), groups);
			doc.d->WriteIntSetPref("PropertyPane0/Closed", set<int>());
			timed("all folders open", 2.4, [&] { panel.FromPrefs(doc.d); });
			QCOMPARE(rows(), count + groups);
		}

		QVERIFY2(timing.Slow().isEmpty(), qPrintable(timing.Slow().join(", ")));
		if (!qEnvironmentVariableIsSet("WEDQTTEST_TIMES")) return;

		// The whole window, only to look at
		Hierarchy tree(doc);
		auto look = [&](const char * what, std::function<void(void)> f)
		{
			clock.start();
			f();
			QCoreApplication::processEvents();
			fprintf(stderr, "TIME   : %6lld ms in the whole window: %s, %d groups\n", (long long) clock.elapsed(), what, groups);
		};
		look("first repaint", [&] { doc.w->Refresh(); });
		look("click", [&] { tree.Click("Object 5"); });
		QVERIFY(tree.IsOnly("Object 5"));
		look("another click", [&] { tree.Click("Object 7"); });
		look("Shift+End, all rows below it", [&] { doc.Key(Qt::Key_End, Qt::ShiftModifier); });
		QVERIFY(tree.Selected().size() > size_t(count - 10));
		look("Select All", [&] { doc.w->HandleCommand(gui_SelectAll); });
		QCOMPARE(int(tree.Selected().size()), groups);
		look("letter in the search", [&] { tree.search->setText("7"); });
		look("search ends", [&] { tree.search->clear(); });
		look("undo of the four selections", [&] { for (int n = 0; n < 4; ++n) doc.w->HandleCommand(gui_Undo); });
		look("undo of all", [&] { doc.w->HandleCommand(gui_Undo); });
		QCOMPARE(tree.Rows(), QStringList());
	}

	void missingObjectIsLookedForOnce()						// not for each object that uses it, at each redraw. For 50000 a redraw took 10 s.
	{
#if LIN
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/gone.obj gone.obj\n" } });
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Make");
		for (int n = 0; n < 500; ++n)
		{
			WED_ObjPlacement * o = WED_ObjPlacement::CreateTyped(doc.d->GetArchive());
			o->SetResource("lib/test/gone.obj");
			o->SetParent(world, n);
		}
		world->CommitCommand();
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-0.0001, -0.0001, 0.0001, 0.0001);
		FolderReads reads(lib.dir.path());
		QElapsedTimer clock;
		clock.start();
		for (int n = 0; n < 5; ++n)
		{
			doc.w->Refresh();
			doc.w->UpdateNow();
		}
		const int looks = reads.Count(), most = 10 + 2 * int(clock.elapsed() / 1000);		// some at first, then once a second as .obj and as .agp
		QVERIFY2(looks > 0 && looks <= most, qPrintable(QString("%1, not %2").arg(looks).arg(most)));
#else
		QSKIP("Only Linux tells how often a folder is read");
#endif
	}

	void bigTreeDrag()										// thousands of taxiways can be dragged without waiting
	{
		const int count = 10000, points = 20;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Outside", "") + "]").c_str()), string());
		Hierarchy tree(doc);
		WED_Archive * archive = doc.d->GetArchive();
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		ISelection * sel = WED_GetSelect(doc.d);
		apt->StartCommand("Make");
		sel->Clear();
		for (int t = 0; t < count; ++t)
		{
			WED_Taxiway * taxi = WED_Taxiway::CreateTyped(archive);
			WED_AirportChain * chain = WED_AirportChain::CreateTyped(archive);
			taxi->SetName("Big " + to_string(t));
			taxi->SetParent(apt, apt->CountChildren());
			chain->SetParent(taxi, 0);
			for (int n = 0; n < points; ++n)
			{
				WED_AirportNode * node = WED_AirportNode::CreateTyped(archive);
				node->SetLocation(gis_Geo, Point2(-71.0 + 0.0001 * cos(n * 2 * M_PI / points), 42.01 + 0.0001 * sin(n * 2 * M_PI / points)));
				node->SetParent(chain, n);
			}
			chain->SetClosed(true);
			sel->Insert(taxi);
		}
		apt->CommitCommand();
		QCOMPARE(int(tree.Marked().size()), count);
		tree.list->scrollToTop();

		auto time = [&](const char * what, std::function<void(void)> f)
		{
			qint64 best = 0;
			for (int round = 0; round < 3; ++round)			// it can be the machine
			{
				QElapsedTimer clock;
				clock.start();
				f();
				const qint64 ms = clock.elapsed();
				fprintf(stderr, "TIME   : %6lld ms: %s\n", (long long) ms, what);
				best = round ? min(best, ms) : ms;
			}
			return best;
		};
		// Only for a move over a folder where the mouse was before. The first one over each, and what Qt does at each move, take longer: they are only printed.
		const int limit = qEnvironmentVariableIsSet("CI") ? 40 : 20;
		time("Qt looks whether something is dropped on itself, at each move", [&] { (void) tree.list->selectionModel()->selectedIndexes().contains(tree.Row("Hangar")); });
		FakeDrag drag(tree);
		int n = 0;
		time("first move over a folder", [&] { ++n; (void) tree.model->can_drop(-1, n == 1 ? apt->GetID() : n == 2 ? doc.Find("Outside")->GetID() : tree.model->GetID(QModelIndex())); });
		const qint64 again = time("next move", [&] { drag.Move(InRow(tree, "Hangar", 0.1)); });
		QVERIFY(drag.Move(InRow(tree, "Hangar", 0.1)));
		QVERIFY(!drag.Move(InRow(tree, "Outside", 0.5)));
		QVERIFY2(again <= limit, qPrintable(QString::number(again)));

		// The answer isn't kept for longer than it is true
		doc.Select("Shed");
		QVERIFY(drag.Move(InRow(tree, "Outside", 0.5)));
	}

	void hiddenTreeGetsNoKeys()								// Delete there would remove what nobody can see
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Hangar");
		QTRY_VERIFY(tree.list->hasFocus());
		XWinQtImpl * im = ImplOf(doc.w);
		QTabBar * tabs = nullptr;
		for (QTabBar * bar : im->findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
			if (bar->isVisible() && bar->count() == 2) tabs = bar;
		QVERIFY(tabs);
		QCOMPARE(tabs->tabText(0), QString("Library"));
		Library::Click(tabs, tabs->tabRect(0).center());
		QTRY_VERIFY(!tree.list->isVisible());
		QTreeView * lib = im->findChild<QDockWidget *>("library")->findChild<QTreeView *>();
		QVERIFY(lib->hasFocus());
		const string before = doc.Content();
		QCOMPARE(NewSteps(doc, [&]
		{
			doc.Key(Qt::Key_Delete);
			doc.Type("xt");
			for (Qt::Key key : { Qt::Key_Tab, Qt::Key_Backtab })
				for (int n = 0; n < 12; ++n)
				{
					doc.Key(key, key == Qt::Key_Tab ? Qt::NoModifier : Qt::ShiftModifier);
					QWidget * now = im->focusWidget();
					QVERIFY2(now && !tree.dock->isAncestorOf(now), now ? now->metaObject()->className() : "nowhere");
					if (now == im->content) lib->setFocus();		// it keeps Tab for WED
				}
			lib->setFocus();
			doc.Key(Qt::Key_Delete);
			doc.Type("t");
		}), QStringList());
		QVERIFY(doc.Content() == before);
	}

	void coveredEditorSaves()								// a name that is typed when another tab covers the tree, as one step
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		QCOMPARE(NewSteps(doc, [&] { ImplOf(doc.w)->findChild<QDockWidget *>("library")->raise(); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Shed") && !doc.Find("Hangar"));
		Library lib(doc);
		QTRY_VERIFY(lib.list->hasFocus());
		ToFront(tree.dock);
		QVERIFY(!tree.Editor());
		QVERIFY(tree.IsOnly("Shed"));
	}

	static QTabBar *	TabsOf(QDockWidget * dock)				// null if it isn't a tab
	{
		for (QTabBar * bar : static_cast<QMainWindow *>(dock->parentWidget())->findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
			for (int n = 0; n < bar->count(); ++n)
				if (bar->isVisible() && bar->tabText(n) == dock->windowTitle()) return bar;
		return nullptr;
	}
	static void	ClickTab(QDockWidget * dock)
	{
		QTabBar * tabs = TabsOf(dock);
		QVERIFY(tabs);
		for (int n = 0; n < tabs->count(); ++n)
			if (tabs->tabText(n) == dock->windowTitle()) Library::Click(tabs, tabs->tabRect(n).center());
	}
	static void	ClickMap(const Doc& doc)
	{
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2));
	}

	void panelMapPanel()									// the focus goes back and forth, and each drag is one step
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		doc.Type("v");
		tree.Click("Tower");
		QVERIFY(tree.list->hasFocus() && !doc.w->IsFocused() && doc.w->IsFocusedChain());
		doc.w->GetMapPane()->ZoomShowSel(2);
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint middle = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const string before = doc.Content();
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, middle);
			for (int n = 1; n <= 4; ++n) QTest::mouseMove(doc.Window(), middle + QPoint(10 * n, 5 * n));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, middle + QPoint(40, 20));
		}).size(), 1);
		QVERIFY(doc.Content() != before);						// it has moved
		QVERIFY(ImplOf(doc.w)->content->hasFocus() && doc.w->IsFocused());
		QVERIFY(tree.IsOnly("Tower"));
		tree.Click("Hangar");
		QVERIFY(tree.list->hasFocus() && !doc.w->IsFocused() && doc.w->IsFocusedChain());
		QVERIFY(tree.IsOnly("Hangar"));
		doc.Key(Qt::Key_Down);									// and the keys go there
		QVERIFY(tree.IsOnly("Tower"));
	}

	void alertTakesTheFocus()								// a click in a panel ends an edit, that asks, and the focus is somewhere else after it
	{
		for (bool moves : { false, true })
		{
			Doc doc = NewDoc();
			FILL(doc);
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
			TestPanel p(doc);
			EditName(doc, "09/27");
			if (QTest::currentTestFailed()) return;
			doc.Type("Main");
			QWidget * content = ImplOf(doc.w)->content;
			sAnswers = { 1 };
			sQuestions.clear();
			sWhileAsked = [&] { if (moves) content->setFocus(); };
			p.Click(p.plain);
			sWhileAsked = nullptr;
			QCOMPARE(sQuestions.size(), 1);
			QVERIFY(doc.Find("Main"));
			QCOMPARE(p.focus->IsFocused(), !moves);
			QVERIFY(doc.w->IsFocusedChain());
			QVERIFY((moves ? content : p.plain)->hasFocus());
		}
	}

	void treeRenames()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const QStringList change("Change Name");
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto edits = [&](const char * name) { QLineEdit * e = tree.Editor(); return e && e->hasFocus() && e->text() == name && e->selectedText() == name; };

		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar")); }), QStringList("Change Selection"));
		QVERIFY(edits("Hangar"));
		QCOMPARE(steps([&] { doc.Type("Shed"); }), QStringList());
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), change);
		QVERIFY(doc.Find("Shed") && !doc.Find("Hangar") && !tree.Editor() && tree.list->hasFocus());
		QVERIFY(tree.IsOnly("Shed"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);				// right after it
		QVERIFY(doc.Find("Hangar") && !doc.Find("Shed") && !tree.Editor());
		QCOMPARE(tree.Row("Hangar").data().toString(), QString("Hangar"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QVERIFY(doc.Find("Shed"));

		tree.Edit("Shed");
		QVERIFY(edits("Shed"));
		QCOMPARE(steps([&] { doc.Type("Hut"); doc.Key(Qt::Key_Return); }), change);
		QVERIFY(doc.Find("Hut"));
		tree.Edit("Hut");
		QCOMPARE(steps([&] { doc.Type("x"); doc.Key(Qt::Key_Escape); }), QStringList());
		QVERIFY(doc.Find("Hut") && !tree.Editor());
		tree.Edit("Hut");
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), QStringList());
		QVERIFY(!tree.Editor());
		tree.Edit("Hut");
		doc.Type("xy");
		doc.Key(Qt::Key_Z, Qt::ControlModifier);				// that is for the text
		QVERIFY(tree.Editor() && doc.Find("Hut"));
		doc.Key(Qt::Key_Escape);

		WED_Thing * tower = doc.Find("Tower");
		tower->StartCommand("Name");
		tower->SetName("Caf\xe9");								// from an old file: no UTF-8
		tower->CommitCommand();
		tree.Edit("Caf\xe9");
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), QStringList());
		QVERIFY(doc.Find("Caf\xe9") && !tree.Editor());

		// Tab goes on with the next one, and at the last there is none
		tree.Edit("Taxi");
		QCOMPARE(steps([&] { doc.Type("T1"); doc.Key(Qt::Key_Tab); }), QStringList({ "Change Name", "Change Selection" }));
		QVERIFY(doc.Find("T1") && edits("Hut"));
		QVERIFY(tree.IsOnly("Hut"));
		QCOMPARE(steps([&] { doc.Type("H1"); doc.Key(Qt::Key_Backtab, Qt::ShiftModifier); }), QStringList({ "Change Name", "Change Selection" }));
		QVERIFY(doc.Find("H1") && edits("T1"));
		doc.Key(Qt::Key_Escape);

		// After a click on an icon the keys are for the row's name too
		tree.Click("H1", 1);
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(edits("H1"));
		doc.Type("H2");
		doc.Key(Qt::Key_Backtab, Qt::ShiftModifier);
		QVERIFY(doc.Find("H2") && edits("T1"));
		doc.Key(Qt::Key_Escape);

		// What opens nothing: a slow second click, a letter, a double click on an icon
		tree.Click("T1");
		tree.Click("T1");
		QTest::qWait(QApplication::doubleClickInterval() + 50);
		QVERIFY(!tree.Editor());
		doc.Type("h");
		QVERIFY(!tree.Editor());
		QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("H2", 1));
		QVERIFY(!tree.Editor());

		// With a shaky hand it still edits, and draws no selection
		tree.Click("T1");
		QCOMPARE(steps([&]
		{
			const QPoint from = tree.At("T1");
			Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonDblClick, from, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			DragTo(tree.list, ImplOf(doc.w), from, tree.At("H2"), Qt::NoModifier);
			Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonRelease, tree.At("H2"), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
		}), QStringList());
		QVERIFY(edits("T1") && tree.IsOnly("T1"));

		QStringList made = steps([&] { doc.Type("T2"); ClickMap(doc); });
		QCOMPARE(made.value(0), change[0]);
		QCOMPARE(made.count(change[0]), 1);
		QVERIFY(doc.Find("T2") && !tree.Editor() && ImplOf(doc.w)->content->hasFocus());
		tree.Edit("T2");
		QCOMPARE(steps([&] { doc.Type("T3"); ClickTab(ImplOf(doc.w)->findChild<QDockWidget *>("library")); }), change);
		QVERIFY(doc.Find("T3"));
		QTRY_VERIFY(!tree.list->isVisible());
		QVERIFY(!tree.Editor());
	}

	void editorSurvivesTheMouse()							// WED sends commands of its own when it moves
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Taxi");
		doc.Type("Lane");
		struct Watch : public GUI_Commander_Notifiable {
			void	PreCommandNotification(GUI_Commander *, int command) override { all.insert(command); }
			set<int>	all;
		} watch;
		GUI_Commander::RegisterNotifiable(&watch);
		QCOMPARE(NewSteps(doc, [&]
		{
			const QRect map = ImplOf(doc.w)->content->geometry();
			for (int n = 1; n < 40; ++n) QTest::mouseMove(doc.Window(), QPoint(map.left() + map.width() * n / 40, map.center().y()));
			doc.w->DispatchHandleCommand(wed_autoOpenPropPane);		// the mouse sends it only over very narrow ones
			doc.w->DispatchHandleCommand(wed_autoClosePane);
		}), QStringList());
		GUI_Commander::UnregisterNotifiable(&watch);
		QVERIFY(watch.all.count(wed_autoClosePane));
		QVERIFY(tree.Editor() && tree.Editor()->hasFocus() && doc.Find("Taxi"));
		doc.Type("s");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Lanes"));
	}

	void typedNameIsKept_data()
	{
		QTest::addColumn<bool>("saved_before");
		QTest::addColumn<QString>("then");						// what becomes of the document
		QTest::newRow("Ctrl+S")					<< false << "saved";
		QTest::newRow("Ctrl+S, saved before")	<< true << "saved";
		QTest::newRow("close box")				<< false << "saved and closed";
		QTest::newRow("close box, saved before")	<< true << "saved and closed";
		QTest::newRow("quit")					<< true << "saved and closed";
		QTest::newRow("close box, cancelled")	<< true << "";
		QTest::newRow("close box, discarded")	<< true << "closed";
#if !IBM
		QTest::newRow("close box, can't save")	<< true << "";
#endif
		for (const char * what : { "Duplicate", "strip", "library strip", "library", "search", "panel's X", "Restore Frames", "problems", "metadata", "upload", "import apt.dat", "import from the Gateway" }) QTest::newRow(what) << false << "";
	}
	void typedNameIsKept()									// without Return
	{
		QFETCH(bool, saved_before);
		QFETCH(QString, then);
		const QString what = QTest::currentDataTag();
		Doc doc = NewDoc();
		FILL(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		string name = "Taxi";
		QTemporaryDir dir;
		QPointer<QDialog> problems;
		if (what == "problems")
		{
			problems = ShowProblems(doc);
			QVERIFY(problems);
			Front(doc);
		}
		if (what == "import apt.dat") sFilesAnswer << AptFile(dir);
		if (what == "metadata" || what == "upload" || what == "import from the Gateway")
		{
#if HAS_GATEWAY
			SELECT_AIRPORT(doc, "XTST");
			WED_Thing * apt = WED_GetCurrentAirport(doc.d);
			name = "Airfield";								// more than one thing has the name from before
			apt->StartCommand("Name");
			apt->SetName(name);
			apt->CommitCommand();
#else
			return;
#endif
		}
		Hierarchy tree(doc);
		if (what == "library")									// else it is behind the tree
		{
			QDockWidget * lib = im->findChild<QDockWidget *>("library");
			im->addDockWidget(Qt::RightDockWidgetArea, lib);
			QTRY_VERIFY(lib->widget()->isVisible() && tree.list->isVisible());
		}
		const string file = doc.File();
		tree.Edit(name);
		if (saved_before)
		{
			doc.Key(Qt::Key_Escape);
			doc.d->Save();									// with the row that is selected now
			doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		}
		doc.Type("Typed");
		QVERIFY(tree.Editor() && !doc.Find("Typed"));
		if (saved_before) QVERIFY(!doc.d->IsDirty());

		QStringList made;
		auto does = [&](std::function<void(void)> f) { made = then.contains("closed") ? (f(), QStringList("Change Name")) : NewSteps(doc, f); };
		if (what.startsWith("Ctrl+S"))		does([&] { doc.Key(Qt::Key_S, Qt::ControlModifier); });
		if (what.startsWith("close box"))
		{
			sSaveAnswers = { what.endsWith("cancelled") ? close_Cancel : what.endsWith("discarded") ? close_Discard : close_Save };
#if !IBM
			std::optional<FailingDisk> failing;
			if (what.endsWith("can't save")) failing.emplace("full in the middle", QStringList());
#endif
			if (what.endsWith("can't save"))
			{
				vector<string> before, after;					// no event loop here
				doc.d->GetUndoMgr()->GetUndoNames(before);
				doc.d->TryClose();
				doc.d->GetUndoMgr()->GetUndoNames(after);
				QCOMPARE(after.size(), before.size() + 1);
				made << QString::fromStdString(after[0]);
			}
			else does([&] { CloseBox(doc.w); });
		}
		if (what == "quit")
		{
			sSaveAnswers = { close_Save };
			does([&] { QVERIFY(WED_Document::TryCloseAll()); });
		}
		if (what == "Duplicate")			does([&] { doc.Key(Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier); });
		if (what == "strip")				does([&] { QToolButton * b = StripButtonOf(tree.dock); Library::Click(b, b->rect().center()); });
		if (what == "library strip")		does([&] { QToolButton * b = StripButtonOf(im->findChild<QDockWidget *>("library")); Library::Click(b, b->rect().center()); });
		if (what == "library")				does([&] { Library lib(doc); Library::Click(lib.list->viewport(), QPoint(50, 5)); });
		if (what == "search")				does([&] { Library::Click(tree.search, tree.search->rect().center()); });
		if (what == "panel's X")			does([&] { tree.dock->close(); });
		if (what == "Restore Frames")		does([&] { doc.w->DispatchHandleCommand(wed_RestorePanes); });
		if (what == "problems")				does([&] { problems->activateWindow(); QVERIFY(QTest::qWaitForWindowFocused(problems)); ClickProblem(problems, "Two are wrong"); });
		// These only open their dialog here
		if (what == "metadata")				does([&] { gApplication->MenuPicked(doc.w, wed_UpdateMetadata); });
		if (what == "upload")				does([&] { gApplication->MenuPicked(doc.w, wed_ExportToGateway); });
		if (what == "import apt.dat")		does([&] { gApplication->MenuPicked(doc.w, wed_ImportApt); });
		if (what == "import from the Gateway")	does([&] { gApplication->MenuPicked(doc.w, wed_ImportGateway); });
		if (QTest::currentTestFailed()) return;

		QCOMPARE(made.value(0), QString("Change Name"));
		QCOMPARE(made.count("Change Name"), 1);
		QCOMPARE(sSavePrompts, what.startsWith("close box") || what == "quit" ? 1 : 0);
		if (then.contains("closed"))	QTRY_VERIFY(!doc.IsOpen());
		else
		{
			QVERIFY(doc.Find("Typed") && !doc.Find(name));
			QVERIFY(!tree.Editor());
		}
		const bool in_file = ReadFile(file).find("\"Typed\"") != string::npos;
		if (then.contains("saved")) QVERIFY(in_file && (then.contains("closed") || !doc.d->IsDirty()));
		if (what.endsWith("discarded")) QVERIFY(!in_file);
		if (what == "problems") QCOMPARE(Selected(doc), string("Hangar Tower"));
		if (what == "Duplicate") QCOMPARE(tree.Rows().count("Typed"), 2);
	}

	void redoUnderEditor()									// saving what is typed would empty the redo list
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		doc.w->DispatchHandleCommand(gui_Undo);
		QVERIFY(doc.Find("Hangar"));
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(tree.Editor() && tree.Editor()->text() == "Hangar");
		doc.Type("Other");
		doc.w->DispatchHandleCommand(gui_Redo);
		QVERIFY(!tree.Editor());
		QTest::qWait(50);
		QVERIFY(doc.Find("Shed") && !doc.Find("Hangar") && !doc.Find("Other"));
	}

	void undoUnderEditor_data()
	{
		QTest::addColumn<bool>("redo");
		QTest::newRow("undo") << false;
		QTest::newRow("redo") << true;
	}
	void undoUnderEditor()									// takes away what is being renamed
	{
		QFETCH(bool, redo);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (redo)
		{
			doc.Select("Tower");
			doc.w->HandleCommand(gui_Clear);
			doc.w->HandleCommand(gui_Undo);
		}
		tree.list->selectionModel()->setCurrentIndex(tree.Row("Tower"), QItemSelectionModel::NoUpdate);
		tree.list->edit(tree.Row("Tower"));
		QVERIFY(tree.Editor() && doc.Find("Tower"));
		doc.Type("Typed");
		if (redo) doc.d->GetUndoMgr()->Redo(); else while (doc.Find("Tower")) doc.d->GetUndoMgr()->Undo();		// not as commands, which would end the edit
		QVERIFY(!tree.Editor());
		QTest::qWait(50);
		QVERIFY(!doc.Find("Tower") && !doc.Find("Typed"));
		QVERIFY(tree.list->hasFocus());							// not whatever comes after the editor
		if (redo) doc.d->GetUndoMgr()->Undo(); else doc.d->GetUndoMgr()->Redo();
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Taxi"); }), QStringList("Change Selection"));
		QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar"));
		QVERIFY(tree.Editor());
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Shed"));
	}

	void selectionUnderEditor()								// something else selects, without a command of the window
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		WED_Thing * taxi = doc.Find("Taxi");
		QCOMPARE(NewSteps(doc, [&]
		{
			taxi->StartOperation("Select");
			WED_GetSelect(doc.d)->Select(taxi);
			taxi->CommitOperation();
		}), QStringList("Select"));
		QVERIFY(tree.Editor() && tree.Editor()->hasFocus() && tree.IsOnly("Taxi"));
		QCOMPARE(tree.list->currentIndex().data().toString(), QString("Hangar"));
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_S, Qt::ControlModifier); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Shed") && doc.Find("Taxi") && !tree.Editor() && tree.IsOnly("Taxi"));
	}

	void closeWithEditor_data()
	{
		QTest::addColumn<bool>("typed");
		QTest::newRow("typed") << true;
		QTest::newRow("only open") << false;
	}
	void closeWithEditor()									// another document stays as it is
	{
		QFETCH(bool, typed);
		Doc other = NewDoc();
		FILL(other);
		other.d->Save();
		const string before = other.Content();
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QPointer<QWidget> list(tree.list);
		doc.d->Save();
		tree.list->selectionModel()->setCurrentIndex(tree.Row("Tower"), QItemSelectionModel::NoUpdate);
		tree.list->edit(tree.Row("Tower"));
		QVERIFY(tree.Editor());
		if (typed) doc.Type("Typed");
		QVERIFY(!doc.d->IsDirty());
		sSaveAnswers = { close_Discard };
		QVERIFY(doc.d->TryClose());
		QVERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
		QCOMPARE(sSavePrompts, typed ? 1 : 0);
		QVERIFY(other.Content() == before && !other.d->IsDirty());
	}

	void quitWithTypedName()								// the first document has closed, and the second one has a typed name
	{
		Doc a = NewDoc();
		FILL(a);
		Doc b = NewDoc();
		FILL(b);
		Doc& first = a.d < b.d ? a : b, & doc = a.d < b.d ? b : a;		// the order in which they are asked
		first.d->Save();
		Front(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Key(Qt::Key_Escape);
		doc.d->Save();
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		doc.Type("Shed");
		QVERIFY(tree.Editor() && !doc.d->IsDirty());
		sSaveAnswers = { close_Cancel };
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_Document::TryCloseAll()); }), QStringList("Change Name"));
		QCOMPARE(sSavePrompts, 1);
		QVERIFY(!first.IsOpen() && doc.IsOpen());
		QVERIFY(doc.Find("Shed") && doc.d->IsDirty() && !tree.Editor());
		tree.Edit("Shed");										// it goes on as before
		doc.Type("Hut");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Hut"));
	}

	static string	RunwayInUse(void)						// JSON. By a sign, and by the route after RouteOnRunway. In a function, as moc stumbles over it outside.
	{
		return R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "N1", "point.latitude": 42.011, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "N2", "point.latitude": 42.012, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "Route"}, "sources": ["a", "b"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R}09-27", "point.latitude": 42.011, "point.longitude": -71.001}}])";
	}

	static void	RouteOnRunway(const Doc& doc)				// that of RunwayInUse
	{
		WED_Thing * route = doc.Find("Route");
		const int n = route->FindProperty("Runway");
		PropertyDict_t runways;
		route->GetNthPropertyDict(n, runways);
		PropertyVal_t val;
		val.prop_kind = prop_Enum;
		val.int_val = 0;
		for (auto& [value, name] : runways) if (name.first == "09/27") val.int_val = value;
		QVERIFY(val.int_val);
		route->StartCommand("Runway");
		route->SetNthProperty(n, val);
		route->CommitCommand();
	}

	static int	IdOf(const Doc& doc, const char * what)		// the first of this class in the airport. A route on a runway has the same name as that.
	{
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		for (int n = 0; n < apt->CountChildren(); ++n)
			if (string(apt->GetNthChild(n)->GetClass()) == what) return apt->GetNthChild(n)->GetID();
		return 0;
	}

	void namesNotToEdit()									// a sign has an editor of its own, a route on a runway has the runway's name
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		RouteOnRunway(doc);
		Hierarchy tree(doc);
		const int route = IdOf(doc, "WED_TaxiRoute"), sign = IdOf(doc, "WED_AirportSign");
		QCOMPARE(tree.model->Find(sign).data().toString(), QString("{@R}09-27"));
		QCOMPARE(tree.model->Find(route).data().toString(), QString("09/27"));
		for (int id : { route, sign })
		{
			tree.list->scrollTo(tree.model->Find(id));
			const QPoint at = tree.list->viewport()->mapTo(ImplOf(doc.w), tree.list->visualRect(tree.model->Find(id)).center());
			QCOMPARE(NewSteps(doc, [&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at); }), QStringList("Change Selection"));
			QVERIFY(!tree.Editor());
			doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
			QVERIFY(!tree.Editor());
		}
	}

	#define NAME_ILLEGAL	"New runway name is illegal, Smart Runway Rename can not be applied. Really use new name ?"
	void runwayRename_data()
	{
		QTest::addColumn<QString>("to");
		QTest::addColumn<int>("answer");
		QTest::addColumn<bool>("used");							// a route and a sign refer to it
		QTest::addColumn<QStringList>("steps");					// These three as in the old table, but there "Keep old" was a step
		QTest::addColumn<QStringList>("alerts");
		QTest::addColumn<QStringList>("questions");
		QTest::addColumn<QStringList>("names");					// of the runway, the route and the sign
		const QStringList none, change("Change Name"), ask(NAME_ILLEGAL);
		QTest::newRow("illegal, Rename")		<< "Main" << 1 << true << change << none << ask << QStringList({ "Main", "09/27", "{@R}09-27" });
		QTest::newRow("illegal, Keep old")		<< "Main" << 0 << true << none << none << ask << QStringList({ "09/27", "09/27", "{@R}09-27" });
		QTest::newRow("smart")					<< "10/28" << 0 << true << QStringList({ "Change Name", "Smart Runway Rename" })
			<< QStringList("Smart Runway Rename completed:\n1 taxi route edges\n0 ATC flows\n1 taxi signs\nrefering to this runway were updated.") << none << QStringList({ "10/28", "10/28", "{@R}10-28" });
		QTest::newRow("nothing refers to it")	<< "10/28" << 0 << false << change << none << none << QStringList("10/28");
		QTest::newRow("name of another")		<< "13/31" << 0 << true << change << QStringList("Another runway of same name already exists, Smart Runway Rename will not be applied.") << none
			<< QStringList({ "13/31", "09/27", "{@R}09-27" });
	}
	void runwayRename()										// it asks and tells while it is written
	{
		QFETCH(QString, to);
		QFETCH(int, answer);
		QFETCH(bool, used);
		QFETCH(QStringList, steps);
		QFETCH(QStringList, alerts);
		QFETCH(QStringList, questions);
		QFETCH(QStringList, names);
		Doc doc = NewDoc();
		FILL(doc);
		string things = RunwayInUse();
		if (!used) things = things.substr(0, things.find(",\n\t\t\t{\"class\": \"WED_TaxiRouteNode\"")) + "]";
		if (to == "13/31")									// before the other, which then comes first
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_Runway", "props": {"hierarchy.name": "13/31", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]}])"), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), things.c_str()), string());
		if (used) RouteOnRunway(doc);
		Hierarchy tree(doc);
		const int runway = IdOf(doc, "WED_Runway"), route = IdOf(doc, "WED_TaxiRoute"), sign = IdOf(doc, "WED_AirportSign");
		auto thing = [&](int id) { return dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id)); };
		tree.Edit(runway);
		doc.Key(Qt::Key_Escape);
		doc.d->Save();
		const string before = doc.Content();
		string after[2];
		for (bool in_tree : { false, true })
		{
			sAnswers = { answer };
			sAlerts.clear();
			sQuestions.clear();
			if (in_tree) tree.Edit(runway);
			QCOMPARE(NewSteps(doc, [&]
			{
				if (in_tree)
				{
					doc.Type(to.toLatin1().constData());
					doc.Key(Qt::Key_Return);
				}
				else QCOMPARE(WED_WriteProperty({ thing(runway) }, "Name", ValueFor(thing(runway), "Name", to)), !steps.isEmpty());
			}), steps);
			QCOMPARE(sAlerts, alerts);
			QCOMPARE(sQuestions, questions);
			QCOMPARE(QString::fromStdString(WED_PropertyText(thing(runway), CellOf(thing(runway), "Name"), false)), names[0]);
			if (used)
			{
				QCOMPARE(QString::fromStdString(WED_PropertyText(thing(route), CellOf(thing(route), "Name"), false)), names[1]);
				QCOMPARE(QString::fromStdString(WED_PropertyText(thing(sign), CellOf(thing(sign), "Name"), false)), names[2]);
			}
			QVERIFY(!tree.Editor());
			QCOMPARE(tree.model->Find(runway).data().toString(), names[0]);
			QCOMPARE(doc.d->IsDirty() != 0, !steps.isEmpty());
			after[in_tree] = doc.Content();
			for (int n = 0; n < steps.size(); ++n) doc.w->HandleCommand(gui_Undo);
			QVERIFY(doc.Content() == before);
		}
		QVERIFY(after[0] == after[1]);
	}

	void runwayRenameAsks()									// WED_WriteProperty, while the question has an event loop and a command is open. For the alert see treeWaitsForTheAlert.
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "4/22", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]},
			{"class": "WED_Runway", "props": {"hierarchy.name": "18", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.03, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.03, "point.longitude": -70.99}}]}])", apt->CountChildren()), string());
		RouteOnRunway(doc);
		SelectThings(doc, { "09/27", "4/22", "18", "Hangar" });
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto undo = [&](int steps) { for (int n = 0; n < steps; ++n) doc.w->HandleCommand(gui_Undo); };
		auto name = [&](const char * to) { return ValueFor(apt, "Name", QString(to)); };
		const QStringList change("Change Name");
		vector<bool> writing;
		sWhileAsked = [&] { writing.push_back(WED_IsWriting()); };
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });

		for (const char * to : { "10/28", "Main" })				// the same as the old table
		{
			sAnswers = { 1 };
			QStringList old_steps = NewSteps(doc, [&] { WriteInTable(doc, doc.Find("09/27"), "Name", name(to), false); });
			const QByteArray old = JsonOf(WED_GetWorld(doc.d));
			undo(old_steps.size());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			sAnswers = { 1 };
			writing.clear();
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", name(to))); }), old_steps);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), old);
			QVERIFY(!WED_IsWriting() && !doc.d->GetUndoMgr()->IsCommandOpen());
			QVERIFY(writing == vector<bool>(string(to) == "Main" ? 1 : 0, true));
			undo(old_steps.size());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		}

		for (const char * runway : { "09/27", "4/22", "18" })	// the last two aren't written as WED does it
		{
			doc.d->Save();
			sAnswers = { 0 };
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_WriteProperty({ doc.Find(runway) }, "Name", name("Main"))); }), QStringList());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty() && !WED_IsWriting());
		}

		sAnswers = { 0, 1 };									// one of two is kept
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27"), doc.Find("4/22") }, "Name", name("Main"))); }), change);
		QVERIFY(doc.Find("09/27") && doc.Find("Main") && !doc.Find("4/22"));
		undo(1);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// The first ends the command. What comes after it is in the second one.
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("Hangar"), doc.Find("09/27"), doc.Find("Tower") }, "Name", name("10/28"))); }), QStringList({ "Change Name", "Smart Runway Rename" }));
		QVERIFY(!doc.Find("Hangar") && !doc.Find("09/27") && !doc.Find("Tower"));
		undo(2);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// In the loop of the question something is deleted, and something else writes
		const int hangar = doc.Find("Hangar")->GetID();
		bool wrote = true;
		int later = 0;
		sWhileAsked = [&]
		{
			set<WED_Thing *> gone = { doc.Find("Hangar") };
			WED_RecursiveDelete(gone);
			wrote = WED_WriteProperty({ doc.Find("Taxi") }, "Name", name("Lane"));
			WED_AfterWriting([&] { later += WED_IsWriting() || doc.d->GetUndoMgr()->IsCommandOpen() ? 100 : 1; });
		};
		sAnswers = { 1 };
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27"), doc.Find("Hangar"), doc.Find("Tower") }, "Name", name("Main"))); }), change);
		QVERIFY(!wrote && doc.Find("Taxi") && !doc.Find("Tower") && !doc.d->GetArchive()->Fetch(hangar));
		QCOMPARE(later, 1);
		undo(1);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		sWhileAsked = nullptr;
		WED_AfterWriting([&] { ++later; });						// at once
		QCOMPARE(later, 2);
		QVERIFY(WED_WriteProperty({ doc.Find("Taxi") }, "Name", name("Lane")));
		QCOMPARE(later, 2);										// only once
	}

	void stillWindowDrawsNothing_data()
	{
		QTest::addColumn<bool>("clicked");
		QTest::newRow("as opened") << false;
		QTest::newRow("tree clicked") << true;
	}
	void stillWindowDrawsNothing()							// else it costs a laptop's battery
	{
		QFETCH(bool, clicked);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (clicked) tree.Click("Taxi");
		QWidget * content = ImplOf(doc.w)->content, * rows = tree.list->viewport();
		Paints map_draws, tree_draws;
		content->installEventFilter(&map_draws);
		rows->installEventFilter(&tree_draws);
		const bool rests = WaitUntilStill({ &map_draws, &tree_draws }, 700);		// longer than a scroll bar waits before it fades
		FrameTrace trace({ content, rows });
		map_draws.count = tree_draws.count = 0;
		QTest::qWait(1000);
		QVERIFY2(rests && !map_draws.count && !tree_draws.count, qPrintable(QString("%1; in the next second the map drew %2 times and the tree %3 times. ")
			.arg(rests ? "it was still for 700 ms" : "never still for 700 ms").arg(map_draws.count).arg(tree_draws.count) + trace.Text()));
	}

	void treeHearsOfOtherWrites()							// names and icons are read when they are drawn, so what counts is that it draws, and that it has the rows
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		tree.Click("Taxi");
		Paints paints;
		tree.list->viewport()->installEventFilter(&paints);
		QVERIFY(tree.IsInView("Hangar"));
		paints.all_of = tree.list->visualRect(tree.Row("Hangar")) & tree.list->viewport()->rect();
		PropertyVal_t yes = CellOf(doc.Find("Hangar"), "Locked").val;
		yes.int_val = 1;
		for (const char * property : { "Name", "Locked" })
		{
			const PropertyVal_t value = string(property) == "Name" ? ValueFor(doc.Find("Hangar"), "Name", QString("Shed")) : yes;
			QVERIFY(WaitUntilStill({ &paints }));
			paints.count = 0;
			QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, property, value));
			QTRY_VERIFY(paints.count);
			doc.w->HandleCommand(gui_Undo);
		}

		// In the question the tree must not change. What it has missed comes before the write returns.
		Doc other = NewDoc();
		FILL(other);
		QPointer<QWidget> others(Hierarchy(other).list);
		int id = 0;
		bool early = true, closed = false;
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetName("Meanwhile");
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());
			id = group->GetID();
			for (int n = 0; n < 2; ++n) doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			early = tree.model->HasRow(id);
			other.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);		// its tree waits too, and is gone when the write is done
			closed = other.d->TryClose();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		int resets = 0;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelReset, &counter, [&] { ++resets; });
		sAnswers = { 1 };
		QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(!early && closed && !other.IsOpen());
		QVERIFY(tree.model->HasRow(id));
		QCOMPARE(resets, 1);
		QTRY_VERIFY(!others);

		// The same, but the write is given up, and with it what was made meanwhile
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
		};
		doc.w->HandleCommand(gui_Undo);
		const QStringList rows = tree.Rows();
		sAnswers = { 0 };
		QVERIFY(!WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(!doc.d->GetArchive()->Fetch(id) && !tree.model->HasRow(id));
		QCOMPARE(tree.Rows(), rows);
	}

	void treeWaitsForTheAlert()								// that ends "Smart Runway Rename". The first step has sent its message by then, and the second command is open.
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		RouteOnRunway(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartCommand("City");
		apt->AddMetaDataKey("city", "Leiden");
		apt->CommitCommand();
		QVERIFY(CellOf(apt, "City|Locality").info.can_delete);
		Hierarchy tree(doc);
		const int runway = doc.Find("09/27")->GetID();
		const string before = doc.Content();
		int resets = 0, told = 0, id = 0;
		bool writing = false, early = true;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelReset, &counter, [&] { ++resets; });
		sWhileTold = [&]
		{
			++told;
			writing = WED_IsWriting() && doc.d->GetUndoMgr()->IsCommandOpen();
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			WED_DeleteProperty(WED_GetCurrentAirport(doc.d), "City|Locality");
			QTest::qWait(50);
			early = tree.model->HasRow(id) || resets;
		};
		auto hook = qScopeGuard([] { sWhileTold = nullptr; });
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("10/28"))));
			QVERIFY(told == 1 && writing && !early && !WED_IsWriting());
			QCOMPARE(resets, 1);
			QVERIFY(tree.model->HasRow(id));
			QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue("city"), string("Leiden"));
			QCOMPARE(tree.model->Find(runway).data().toString(), QString("10/28"));
		}), QStringList({ "Change Name", "Smart Runway Rename" }));
		for (int n = 0; n < 2; ++n) doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);
	}

	void refusedNameIsNotShown()							// the views have drawn it behind the question
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		Paints map, rows;
		ImplOf(doc.w)->content->installEventFilter(&map);
		tree.list->viewport()->installEventFilter(&rows);
		QVERIFY(tree.IsInView("09/27"));
		rows.all_of = tree.list->visualRect(tree.Row("09/27")) & tree.list->viewport()->rect();
		const PropertyVal_t value = ValueFor(doc.Find("Hangar"), "Name", QString("Main"));
		QVERIFY(WaitUntilStill({ &map, &rows }));
		map.count = rows.count = 0;
		bool drawn = false;
		sWhileAsked = [&]
		{
			doc.w->Refresh();
			tree.list->viewport()->update();
			QTRY_VERIFY(map.count && rows.count);
			QVERIFY(WaitUntilStill({ &map, &rows }));
			drawn = true;
			map.count = rows.count = 0;							// what comes now is WED's own
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 0 };										// Keep old
		QVERIFY(!WED_WriteProperty({ doc.Find("09/27") }, "Name", value));
		QVERIFY(drawn);
		QTRY_VERIFY(map.count);
		QTRY_VERIFY(rows.count);
	}

	void writeEndsWithException()							// then what waits for its end is dropped, as it could find anything, and the next write works
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		int later = 0;
		struct Thrower : public GUI_Listener {
			int&	later;
			explicit Thrower(int& l) : later(l) { }
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override
			{
				if (msg != msg_ArchiveChanged) return;
				WED_AfterWriting([this] { ++later; });
				throw 1;
			}
		};
		auto write = [&] { return WED_WriteProperty({ doc.Find("Taxi") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Lane"))); };
		{
			Thrower thrower(later);
			doc.d->GetArchive()->AddListener(&thrower);
			bool caught = false;
			try { write(); } catch (int) { caught = true; }
			QVERIFY(caught && !WED_IsWriting());
		}
		QVERIFY(doc.Find("Lane"));
		int id = 0;												// The tree still knows of the message that it has missed, and gets the next one in a write too
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());		// a part of the open command
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(id && tree.model->HasRow(id));
		for (int n = 0; n < 2; ++n) doc.w->HandleCommand(gui_Undo);
		QVERIFY(write());
		QCOMPARE(later, 0);
	}

	void abortTellsTheViews()								// else they show for good what was moved or typed before it was given up
	{
		Doc doc = NewDoc();
		FILL(doc);
		const string before = doc.Content();
		Heard heard(doc);
		WED_Thing * hangar = doc.Find("Hangar");
		hangar->StartCommand("Test");
		hangar->SetName("Shed");
		WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
		group->SetParent(WED_GetWorld(doc.d), 0);
		const size_t count = heard.ephemeral.size();
		QVERIFY(count && heard.open);
		QVERIFY(doc.Content() != before);
		hangar->AbortCommand();
		QCOMPARE(heard.ephemeral.size(), count + 1);
		QVERIFY(heard.ephemeral.back() == before);
		QVERIFY(!heard.open);
		QCOMPARE(heard.changed, 0);
	}

	void abortedWriteKeepsTheEditor()						// a value that isn't taken, while a name is being typed
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		Hierarchy tree(doc);
		doc.d->Save();
		tree.Edit("Hangar");
		doc.d->Save();
		doc.Type("Shed");
		QPointer<QLineEdit> editor(tree.Editor());
		int resets = 0;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelAboutToBeReset, &counter, [&] { ++resets; });
		Heard heard(doc);
		PropertyVal_t none = CellOf(doc.Find("Taxi"), "Line Attributes").val;
		const vector<set<int>> nothing = { {}, { 0 } };
		QCOMPARE(NewSteps(doc, [&]
		{
			for (const set<int>& is : nothing)
			{
				none.set_val = is;
				QVERIFY(!WED_WriteProperty({ doc.Find("Taxi") }, "Line Attributes", none));
			}
			QCOMPARE(heard.ephemeral.size(), size_t(0));		// not even a command
			QVERIFY(!WED_WriteProperty({ doc.Find("Ground") }, "Frequency", ValueFor(doc.Find("Ground"), "Frequency", 123.02)));
			QVERIFY(!heard.ephemeral.empty() && !heard.open);	// that one is given up
		}), QStringList());
		QCOMPARE(heard.changed, 0);
		QCOMPARE(resets, 0);
		QVERIFY(!doc.d->IsDirty());
		QVERIFY(editor && editor == tree.Editor() && editor->hasFocus());
		QCOMPARE(editor->text(), QString("Shed"));
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Return); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Shed"));
	}

	void orthophotoEditIsUndone_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<bool>("drapes");						// moves the texture
		QTest::newRow("Texture Top")	<< "Texture Top" << QVariant(0.5) << true;
		QTest::newRow("Resource")		<< "Resource" << QVariant(QString("photo.pol")) << false;
		QTest::newRow("Name")			<< "Name" << QVariant(QString("Field")) << false;
		QTest::newRow("Locked")			<< "Locked" << QVariant(true) << false;
	}
	void orthophotoEditIsUndone()
	{
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(bool, drapes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("\"photo.png\"", "\"photo.png\", \"draped_orthophoto.tex_top\": 1.0, \"draped_orthophoto.tex_right\": 1.0").constData()), string());
		WED_Thing * photo = doc.Find("photo");
		WED_Thing * corner = photo->GetNthChild(0)->GetNthChild(2);
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		QVERIFY(IsStored(corner, "texture_node.t", "1.0"));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ photo }, name.toStdString(), ValueFor(photo, name.toStdString(), value))); }), QStringList("Change " + name));
		QVERIFY(IsStored(corner, "texture_node.t", drapes ? "0.5" : "1.0"));
		const QByteArray after = JsonOf(WED_GetWorld(doc.d));
		QVERIFY(after != before);
		for (int n = 0; n < 2; ++n)
		{
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty());
			doc.w->HandleCommand(gui_Redo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), after);
		}
	}

	static QByteArray	JsonOf(WED_Thing * thing)				// with all that is in it, without IDs
	{
		WED_MCPDumpOptions options;
		options.ids = false;
		map<int, Json::Value> names;
		return QByteArray::fromStdString(WED_MCP_DumpTree(thing, options, names).toStyledString());
	}

	void hiddenPropertiesAreDuplicated()						// a value that isn't shown now still counts when the user goes back to the other kind
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_TruckParkingLocation", "props": {"hierarchy.name": "Fuel", "truck_parking_spot.number_of_cars": 5, "point.latitude": 42.001, "point.longitude": -71.0}},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Mast", "obj_placement.resource": "lib/test/mast.obj", "obj_placement.msl": 120.5, "point.latitude": 42.002, "point.longitude": -71.0}},
			{"class": "WED_AutogenPlacement", "props": {"hierarchy.name": "Houses", "autogen_placement.resource": "lib/test/houses.ags", "autogen_placement.spelling": 7}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.001, "point.longitude": -71.001, "autogen_node.spawn_tiles": false}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.001, "point.longitude": -71.002}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.002, "point.longitude": -71.002}}]}]},
			{"class": "WED_AutogenPlacement", "props": {"hierarchy.name": "Block", "autogen_placement.resource": "lib/test/block.agb"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.003, "point.longitude": -71.001, "autogen_node.spawn_tiles": false}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.003, "point.longitude": -71.002}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.004, "point.longitude": -71.002}}]}]}])"), string());
		for (const char * name : { "Fuel", "Mast", "Houses", "Block" })
		{
			WED_Thing * thing = doc.Find(name);
			thing->StartCommand("Clone");
			WED_Thing * clone = dynamic_cast<WED_Thing *>(thing->Clone());
			clone->SetParent(apt, 0);
			thing->CommitCommand();
			QCOMPARE(JsonOf(clone), JsonOf(thing));
		}
	}

	void unknownKeyIsDuplicated()							// a metadata key of a newer WED
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Future"}, "extra": {"meta_data": {"city": "Leiden", "from_the_future": "1", "state": "ZH"}}}])"), string());
		const int original = doc.Find("Future")->GetID();
		SelectThings(doc, { "Future" });
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto check = [&]										// the duplicate is what is selected
		{
			vector<ISelectable *> selected;
			WED_GetSelect(doc.d)->GetSelectionVector(selected);
			QCOMPARE(selected.size(), size_t(1));
			WED_Airport * apt = dynamic_cast<WED_Airport *>(doc.d->GetArchive()->Fetch(original)), * copy = dynamic_cast<WED_Airport *>(selected[0]);
			QVERIFY(apt && copy && copy != apt);
			QCOMPARE(JsonOf(copy), JsonOf(apt));
			QCOMPARE(copy->CountMetaDataKeys(), 3);
			QCOMPARE(copy->GetMetaDataValue("from_the_future"), string("1"));
		};
		QCOMPARE(NewSteps(doc, [&] { doc.w->HandleCommand(gui_Duplicate); }), QStringList("Duplicate"));
		check();
		if (QTest::currentTestFailed()) return;
		const QByteArray after = JsonOf(WED_GetWorld(doc.d));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		doc.w->HandleCommand(gui_Redo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), after);
		check();
		if (QTest::currentTestFailed()) return;
		doc.d->Save();
		CloseAll();
		Open(doc);
		if (QTest::currentTestFailed()) return;
		check();												// not the whole document: coordinates can come back with another last digit
	}

	static string	ThingsToEdit(void)						// JSON. In a function, as moc stumbles over it outside.
	{
		return R"JSON([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt", "runway.center_lites": true}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "N1", "point.latitude": 42.011, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "N2", "point.latitude": 42.012, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "Route"}, "sources": ["a", "b"]},
			{"class": "WED_RoadNode", "ref": "c", "props": {"hierarchy.name": "R1", "point.latitude": 42.013, "point.longitude": -71.0}},
			{"class": "WED_RoadNode", "ref": "d", "props": {"hierarchy.name": "R2", "point.latitude": 42.014, "point.longitude": -71.0}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Road", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 3}, "sources": ["c", "d"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}A", "point.latitude": 42.011, "point.longitude": -71.001}},
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.0}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp", "ramp_start.traffic": ["Props"], "point.latitude": 42.005, "point.longitude": -71.0}},
			{"class": "WED_ATCFrequency", "props": {"hierarchy.name": "Ground", "atc_frequency.freq": 123.025}},
			{"class": "WED_PolygonPlacement", "props": {"hierarchy.name": "Apron", "polygon_placement.resource": "lib/test/apron.pol"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.006, "point.longitude": -71.0}},
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.006, "point.longitude": -71.001}},
					{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.007, "point.longitude": -71.001}}]}]},
			{"class": "WED_LinePlacement", "props": {"hierarchy.name": "Line", "line_placement.resource": "lib/test/own.lin"}, "children": [
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.008, "point.longitude": -71.0}},
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.008, "point.longitude": -71.001}}]},
			{"class": "WED_StringPlacement", "props": {"hierarchy.name": "Lights", "string_placement.resource": "lib/test/own.str"}, "children": [
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.009, "point.longitude": -71.0}},
				{"class": "WED_SimpleBezierBoundaryNode", "props": {"point.latitude": 42.009, "point.longitude": -71.001}}]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Marked", "taxiway.surface": "Asphalt"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.015, "point.longitude": -71.0, "markings.marking": ["Solid Yellow", "Taxiway Centerline Lights (Green)"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.015, "point.longitude": -71.001}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.016, "point.longitude": -71.001}}]}]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Mixed", "taxiway.surface": "Asphalt"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.017, "point.longitude": -71.0, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.017, "point.longitude": -71.001, "markings.marking": ["Broken Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.018, "point.longitude": -71.001, "markings.marking": ["Broken Yellow"]}}]}]}])JSON";
	}

	static WED_PropertyCell	CellOf(WED_Thing * t, const string& name)
	{
		WED_PropertyCell cell;
		if (!WED_ReadProperty(t, name, cell)) return WED_PropertyCell();
		return cell;
	}
	// A number, a text, true or false, or the names of choices. The kind of the result is -1 if one of them isn't there.
	static PropertyVal_t	ValueFor(WED_Thing * t, const string& name, const QVariant& v)
	{
		const WED_PropertyCell cell = CellOf(t, name);
		PropertyVal_t val;
		val.prop_kind = cell.info.prop_kind;
		if (val.prop_kind == prop_Enum || val.prop_kind == prop_EnumSet || val.prop_kind == prop_RoadType)
		{
			PropertyDict_t choices;
			WED_PropertyChoices(t, cell, choices);
			for (const QString& label : v.toStringList())
			{
				auto c = std::find_if(choices.begin(), choices.end(), [&](auto& choice) { return choice.second.first == label.toStdString(); });
				if (c == choices.end()) return PropertyVal_t();
				val.int_val = c->first;
				val.set_val.insert(c->first);
			}
		}
		else if (val.prop_kind == prop_Double)	val.double_val = v.toDouble();
		else if (v.typeId() == QMetaType::QString) val.string_val = v.toString().toStdString();
		else									val.int_val = v.toInt();
		return val;
	}
	// In the old table, for one or all of what is selected, as GUI_TextTable does it
	static void	WriteInTable(const Doc& doc, WED_Thing * t, const string& name, const PropertyVal_t& val, bool all)
	{
		const char * names[] = { "Name", nullptr };
		int widths[] = { 100 };
		WED_PropertyTable table(doc.d, names, widths, 1, 1, 1);
		const string thing = WED_PropertyText(t, CellOf(t, "Name"), false);
		for (int y = 0; y < table.GetRowCount(); ++y)
		{
			GUI_HeaderContent title;
			table.GetHeaderContent(y, title);
			if (title.title != name) continue;
			for (int x = 0; x < table.GetColCount(); ++x)
			{
				GUI_CellContent c;
				for (int row = 0; row < table.GetRowCount(); ++row)
				{
					table.GetHeaderContent(row, title);
					if (title.title == "Name") table.GetCellContent(x, row, c);
				}
				if (c.text_val != thing) continue;
				table.GetCellContent(x, y, c);
				c.int_val = val.int_val;
				c.double_val = val.double_val;
				c.int_set_val = val.set_val;
				c.text_val = val.string_val;
				if (c.content_type == gui_Cell_FileText)		// it asks for one, and stores where that is from the package on
				{
					sFolderAnswer = gPackageMgr->ComputePath(doc.name, val.string_val);
					if (APL) sFolderAnswer = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""))).canonicalFilePath().toStdString() + "/" + val.string_val;
				}
				table.AcceptEdit(x, y, c, all);
				sFolderAnswer.clear();
				return;
			}
		}
		QFAIL("no such cell");
	}
	static void	SelectAt(const Doc& doc, const vector<WED_Thing *>& things)
	{
		WED_GetWorld(doc.d)->StartOperation("Select");
		WED_GetSelect(doc.d)->Clear();
		for (WED_Thing * t : things) WED_GetSelect(doc.d)->Insert(t);
		WED_GetWorld(doc.d)->CommitOperation();
	}
	static void	SelectThings(const Doc& doc, const QStringList& names)
	{
		vector<WED_Thing *> things;
		for (const QString& name : names) things.push_back(doc.Find(name.toStdString()));
		SelectAt(doc, things);
	}
	static Json::Value	StoredIn(WED_Thing * in, const string& key)		// as in earth.wed.xml, of this thing or the first one in it that has this key
	{
		std::function<Json::Value(const Json::Value&)> look = [&](const Json::Value& v)
		{
			if (v["props"].isMember(key)) return v["props"][key];
			for (const Json::Value& child : v["children"])
				if (const Json::Value found = look(child); !found.isNull()) return found;
			return Json::Value();
		};
		Json::Value all;
		Json::Reader().parse(JsonOf(in).toStdString(), all);
		return look(all);
	}
	static bool	IsStored(WED_Thing * in, const QString& key, const QByteArray& json)
	{
		Json::Value wanted;
		Json::Reader().parse("[" + json.toStdString() + "]", wanted);
		const Json::Value found = StoredIn(in, key.toStdString());
		if (wanted[0].isDouble()) return found.isNumeric() && fabs(found.asDouble() - wanted[0].asDouble()) < 1e-9;
		return found == wanted[0];
	}

	void propertyWrites_data()
	{
		QTest::addColumn<QString>("thing");
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<bool>("feet");
		QTest::addColumn<QString>("key");						// in earth.wed.xml. "" = it isn't in there itself.
		QTest::addColumn<QByteArray>("stored");
		QTest::addColumn<QString>("text");
		QTest::newRow("whole number")	<< "Road" << "End Layer" << QVariant(1) << false << "road_edge.end_layer" << QByteArray("1") << "1";
		QTest::newRow("number")			<< "Apron" << "Heading" << QVariant(30.5) << false << "polygon_placement.heading" << QByteArray("30.5") << "30.50";
		QTest::newRow("meters")			<< "09/27" << "Width" << QVariant(50.5) << false << "line.width" << QByteArray("50.5") << "50.50 m";
		QTest::newRow("feet")			<< "09/27" << "Width" << QVariant(100.0) << true << "line.width" << QByteArray("30.48") << "100.00 ft";
		QTest::newRow("frequency")		<< "Ground" << "Frequency" << QVariant(119.705) << false << "atc_frequency.freq" << QByteArray("119.705") << "119.705 (8.3k)";
		QTest::newRow("length")			<< "09/27" << "Length" << QVariant(1500.0) << false << "" << QByteArray() << "1500.0 m";
		QTest::newRow("yes/no")			<< "09/27" << "Centerline Lights" << QVariant(false) << false << "runway.center_lites" << QByteArray("false") << "";
		QTest::newRow("text")			<< "Hangar" << "Name" << QVariant(QString::fromUtf8(" Hangar \u00dc ")) << false << "hierarchy.name" << QByteArray("\" Hangar \u00dc \"") << QString::fromUtf8(" Hangar \u00dc ");
		QTest::newRow("sign")			<< "{@L}A" << "Name" << QVariant(QString("{@Y}B")) << false << "hierarchy.name" << QByteArray("\"{@Y}B\"") << "{@Y}B";
		QTest::newRow("metadata")		<< "Test" << "City|Locality" << QVariant(QString("Delft")) << false << "" << QByteArray() << "Delft";
		QTest::newRow("choice")			<< "09/27" << "Surface" << QVariant(QStringList("Concrete")) << false << "runway.surface" << QByteArray("\"Concrete\"") << "Concrete";
		QTest::newRow("choices")		<< "Zone" << "Exclusions" << QVariant(QStringList({ "Objects", "Facades" })) << false << "excluzions.exclusion" << QByteArray(R"(["Objects", "Facades"])") << "Objects, Facades";
		QTest::newRow("choices, bits")	<< "Ramp" << "Equipment Type" << QVariant(QStringList({ "Heavy Jets", "Jets" })) << false << "ramp_start.traffic" << QByteArray(R"(["Heavy Jets", "Jets"])") << "Heavy Jets, Jets";
		QTest::newRow("no choice")		<< "Zone" << "Exclusions" << QVariant(QStringList()) << false << "excluzions.exclusion" << QByteArray("[]") << "None";
		QTest::newRow("line")			<< "Taxi" << "Line Attributes" << QVariant(QStringList("Solid Yellow")) << false << "markings.marking" << QByteArray(R"(["Solid Yellow"])") << "Solid Yellow";
		QTest::newRow("no line")		<< "Marked" << "Line Attributes" << QVariant(QStringList("None")) << false << "markings.marking" << QByteArray(R"JSON(["Taxiway Centerline Lights (Green)"])JSON") << "None";
		QTest::newRow("road type")		<< "Road" << "Type" << QVariant(QStringList("primary")) << false << "road_edge.sub_type" << QByteArray("5") << "primary";
		QTest::newRow("file")			<< "Hill" << "Resource" << QVariant(QString("other.tif")) << false << "ter_placement.Resource" << QByteArray("\"other.tif\"") << "other.tif";
		QTest::newRow("line of the library")	<< "Line" << "= Airport Line" << QVariant(QStringList("Solid Yellow")) << false << "line_placement.resource" << QByteArray("\"lib/airport/lines/1_solid_yellow.lin\"") << "Solid Yellow";
		QTest::newRow("Locked")			<< "Hangar" << "Locked" << QVariant(true) << false << "hierarchy.locked" << QByteArray("true") << "";
	}
	#define LINES_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/airport/lines/1_solid_yellow.lin line.lin\nEXPORT lib/test/roads.net roads.net\n" }, { "line.lin", "A\n850\nLINE_PAINT\n" }, \
							  { "roads.net", "A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n#VROAD local\nROAD_DRAPED 0 3 0 0\nROAD_DRAPE_CHOICE 0 7\n#VROAD primary\nROAD_DRAPED 0 5 0 0\nROAD_DRAPE_CHOICE 0 7\n" } }, \
							"Resources/default scenery/TestDefault"
	void propertyWrites()									// the same as the old table, for each kind
	{
		QFETCH(QString, thing);
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(bool, feet);
		QFETCH(QString, key);
		QFETCH(QByteArray, stored);
		QFETCH(QString, text);
		ExtraLibrary lib(LINES_LIBRARY);
		auto unit = qScopeGuard([before = gIsFeet] { gIsFeet = before; });
		gIsFeet = feet;
		Doc docs[2];
		int ids[2];
		PropertyVal_t vals[2];
		QByteArray before[2], after[2];
		QStringList steps[2];
		for (int n = 0; n < 2; ++n)
		{
			docs[n] = NewDoc();
			FILL(docs[n]);
			WED_Airport * apt = WED_GetCurrentAirport(docs[n].d);
			QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
			QCOMPARE(AddTo(WED_GetWorld(docs[n].d), kTerrain), string());
			apt->StartCommand("Name");
			apt->SetName("Test");
			apt->AddMetaDataKey("city", "Leiden");
			apt->CommitCommand();
			SelectThings(docs[n], { thing });
			WED_Thing * t = docs[n].Find(thing.toStdString());
			ids[n] = t->GetID();
			vals[n] = ValueFor(t, name.toStdString(), value);
			QVERIFY(vals[n].prop_kind != -1);
			before[n] = JsonOf(WED_GetWorld(docs[n].d));
			steps[n] = NewSteps(docs[n], [&]
			{
				if (n)	QVERIFY(WED_WriteProperty({ t }, name.toStdString(), vals[n]));
				else	WriteInTable(docs[n], t, name.toStdString(), vals[n], false);
			});
			if (QTest::currentTestFailed()) return;
			after[n] = JsonOf(WED_GetWorld(docs[n].d));
			QVERIFY(after[n] != before[n]);
			t = dynamic_cast<WED_Thing *>(docs[n].d->GetArchive()->Fetch(ids[n]));
			if (!key.isEmpty()) QVERIFY2(IsStored(t, key, stored), StoredIn(t, key.toStdString()).toStyledString().c_str());
			QCOMPARE(QString::fromStdString(WED_PropertyText(t, CellOf(t, name.toStdString()), true)), text);
			docs[n].w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(docs[n].d)), before[n]);
		}
		QCOMPARE(steps[1], QStringList("Change " + name));
		QCOMPARE(steps[1], steps[0]);
		QCOMPARE(before[1], before[0]);
		QCOMPARE(after[1], after[0]);
	}

	void propertyWritesToAll_data()
	{
		QTest::addColumn<QStringList>("things");
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<QString>("key");
		QTest::addColumn<QStringList>("stored");				// for each of them
		QTest::newRow("text, not for a sign")	<< QStringList({ "Hangar", "Apron", "{@L}A" }) << "Name" << QVariant(QString("Same")) << "hierarchy.name" << QStringList({ "\"Same\"", "\"Same\"", "\"{@L}A\"" });
		QTest::newRow("number, one has none")	<< QStringList({ "Apron", "09/27", "Tower" }) << "Heading" << QVariant(30.0) << "polygon_placement.heading" << QStringList({ "30.0", "null", "null" });
		QTest::newRow("choice, one has none")	<< QStringList({ "09/27", "Marked", "Hangar" }) << "Surface" << QVariant(QStringList("Concrete")) << "runway.surface" << QStringList({ "\"Concrete\"", "null", "null" });
		QTest::newRow("line")					<< QStringList({ "Taxi", "Marked", "Hangar" }) << "Line Attributes" << QVariant(QStringList("Double Solid Yellow")) << "markings.marking"
												<< QStringList({ R"(["Double Solid Yellow"])", R"JSON(["Double Solid Yellow", "Taxiway Centerline Lights (Green)"])JSON", "null" });
		QTest::newRow("line, two there")		<< QStringList({ "Mixed", "Taxi" }) << "Line Attributes" << QVariant(QStringList("Double Solid Yellow")) << "markings.marking"
												<< QStringList({ R"(["Double Solid Yellow"])", R"(["Double Solid Yellow"])" });
		QTest::newRow("Locked")					<< QStringList({ "Hangar", "09/27", "Tower" }) << "Locked" << QVariant(true) << "hierarchy.locked" << QStringList({ "true", "true", "true" });
	}
	void propertyWritesToAll()
	{
		QFETCH(QStringList, things);
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(QString, key);
		QFETCH(QStringList, stored);
		QByteArray after[2];
		QStringList steps[2];
		for (int n = 0; n < 2; ++n)
		{
			Doc doc = NewDoc();
			FILL(doc);
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
			SelectThings(doc, things);
			vector<WED_Thing *> all;
			for (const QString& thing : things) all.push_back(doc.Find(thing.toStdString()));
			const QByteArray before = JsonOf(WED_GetWorld(doc.d));
			const PropertyVal_t val = ValueFor(all[0], name.toStdString(), value);
			QVERIFY(val.prop_kind != -1);
			steps[n] = NewSteps(doc, [&]
			{
				if (n)	QVERIFY(WED_WriteProperty(all, name.toStdString(), val));
				else	WriteInTable(doc, all[0], name.toStdString(), val, true);
			});
			if (QTest::currentTestFailed()) return;
			after[n] = JsonOf(WED_GetWorld(doc.d));
			for (int i = 0; i < things.size(); ++i) QVERIFY2(IsStored(all[i], key, stored[i].toUtf8()), qPrintable(things[i]));
			if (name == "Heading") QCOMPARE(WED_PropertyText(all[1], CellOf(all[1], "Heading"), false), string("30.00"));		// the runway stores only its ends
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		}
		QCOMPARE(steps[1], QStringList("Change " + name));
		QCOMPARE(steps[1], steps[0]);
		QCOMPARE(after[1], after[0]);
	}

	static void	AllIn(WED_Thing * in, vector<WED_Thing *>& all)
	{
		all.push_back(in);
		for (int n = 0; n < in->CountChildren(); ++n) AllIn(in->GetNthChild(n), all);
	}

	void writeChangesNothing()
	{
		ExtraLibrary lib(LINES_LIBRARY);
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
		apt->StartCommand("City");
		apt->AddMetaDataKey("city", "Leiden");
		apt->CommitCommand();
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		vector<WED_Thing *> all;
		AllIn(WED_GetWorld(doc.d), all);
		for (int feet : { 0, 1 })
		{
			auto unit = qScopeGuard([was = gIsFeet] { gIsFeet = was; });
			gIsFeet = feet;
			int looked = 0;
			QCOMPARE(NewSteps(doc, [&]
			{
				for (WED_Thing * t : all)
					for (const string& name : WED_PropertyNames({ t }))
					{
						WED_PropertyCell cell;
						QVERIFY2(WED_ReadProperty(t, name, cell), name.c_str());
						QVERIFY2(!WED_WriteProperty({ t }, name, cell.val), name.c_str());
						++looked;
					}
			}), QStringList());
			if (QTest::currentTestFailed()) return;
			QVERIFY(looked > 300);
		}
		QVERIFY(!doc.d->IsDirty());
		auto write = [&](const char * thing, const char * name, PropertyVal_t val) { return WED_WriteProperty({ doc.Find(thing) }, name, val); };

		WED_Thing * ground = doc.Find("Ground");				// is rounded to what it was
		QVERIFY(!write("Ground", "Frequency", ValueFor(ground, "Frequency", 123.02)));
		QVERIFY(!write("Line", "= Airport Line", ValueFor(doc.Find("Line"), "= Airport Line", QStringList("None"))));
		QVERIFY(!write("Lights", "= Airport Light", ValueFor(doc.Find("Lights"), "= Airport Light", QStringList("None"))));
		PropertyVal_t none = CellOf(doc.Find("Line"), "= Airport Line").val;
		none.set_val.clear();
		QVERIFY(!write("Line", "= Airport Line", none));
		QVERIFY(!write("Lights", "= Airport Light", none));
		QVERIFY(!write("Taxi", "Line Attributes", none));				// it has none
		PropertyVal_t two = none;
		two.set_val = { line_SolidYellow, line_BrokenYellow };
		QVERIFY(!write("Taxi", "Line Attributes", two));				// takes one only
		QVERIFY(!write("Taxi", "Line Attributes", CellOf(doc.Find("Line"), "= Airport Line").val));		// unknown
		QVERIFY(!write("Marked", "Line Attributes", CellOf(doc.Find("Line"), "= Airport Line").val));	// its own line would be gone
		PropertyVal_t wrong = CellOf(doc.Find("09/27"), "Surface").val;
		wrong.int_val = line_SolidYellow;
		QVERIFY(!write("09/27", "Surface", wrong));
		QVERIFY(!WED_WriteProperty({}, "Name", CellOf(ground, "Name").val));
		QVERIFY(!doc.d->IsDirty());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("Hangar"), doc.Find("Tower"), doc.Find("Apron") }, "Name", CellOf(doc.Find("Tower"), "Name").val)); }), QStringList("Change Name"));
		QVERIFY(!doc.Find("Hangar") && !doc.Find("Apron"));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(!doc.d->IsDirty());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		PropertyVal_t facades = CellOf(doc.Find("Zone"), "Exclusions").val;		// 0 is none, and no reason to refuse the others
		facades.set_val = { 0, exclude_Fac };
		QVERIFY(write("Zone", "Exclusions", facades));
		QVERIFY(IsStored(doc.Find("Zone"), "excluzions.exclusion", R"(["Facades"])"));
	}

	void linesAreCopied()									// from one taxiway to others
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		WED_Thing * taxi = doc.Find("Taxi"), * marked = doc.Find("Marked"), * mixed = doc.Find("Mixed");
		const string name = "Line Attributes";
		auto lines = [&](WED_Thing * t) { return CellOf(t, name).val.set_val; };
		const PropertyVal_t one = CellOf(marked, name).val, two = CellOf(mixed, name).val;
		QCOMPARE(one.set_val, set<int>({ 0, line_SolidYellow }));			// shown as one line
		QCOMPARE(two.set_val, set<int>({ line_SolidYellow, line_BrokenYellow }));

		PropertyVal_t three = two;								// which one is meant?
		three.set_val.insert(0);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(!WED_WriteProperty({ taxi, marked }, name, two));
			QVERIFY(!WED_WriteProperty({ taxi, marked }, name, three));
		}), QStringList());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QVERIFY(!doc.d->IsDirty());

		const vector<vector<WED_Thing *>> targets = { { taxi }, { mixed }, { taxi, taxi, mixed }, { taxi, taxi->GetNthChild(0) }, { taxi->GetNthChild(0), taxi } };
		for (const vector<WED_Thing *>& all : targets)
		{
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty(all, name, one)); }), QStringList("Change Line Attributes"));
			for (WED_Thing * t : all) QCOMPARE(lines(t), set<int>({ line_SolidYellow }));		// on all of its sides
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		}

		// What reads the same already stays as it is, the source too. The line alone fills all sides.
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_WriteProperty({ marked }, name, one)); }), QStringList());
		QCOMPARE(lines(marked), one.set_val);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ marked, taxi }, name, one)); }), QStringList("Change Line Attributes"));
		QCOMPARE(lines(marked), one.set_val);
		QCOMPARE(lines(taxi), set<int>({ line_SolidYellow }));
		doc.w->HandleCommand(gui_Undo);
		PropertyVal_t alone = one;
		alone.set_val.erase(0);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ marked }, name, alone)); }), QStringList("Change Line Attributes"));
		QCOMPARE(lines(marked), set<int>({ line_SolidYellow }));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
	}

	void writeRespectsRules()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").constData()), string());
		RouteOnRunway(doc);
		WED_Thing * ring = doc.Find("Hangar")->GetNthChild(0), * photo = doc.Find("photo"), * world = WED_GetWorld(doc.d);
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		const PropertyVal_t yes = [] { PropertyVal_t v; v.prop_kind = prop_Bool; v.int_val = 1; return v; }();
		const PropertyVal_t text = [] { PropertyVal_t v; v.prop_kind = prop_String; v.string_val = "New"; return v; }();
		PropertyVal_t size = CellOf(route, "Size").val;
		QCOMPARE(size.int_val, int(width_E));
		size.int_val = width_A;

		for (const char * name : { "Locked", "Hidden" })
		{
			const WED_PropertyCell cell = CellOf(ring, name);
			QVERIFY(!cell.can_edit && cell.inherited && !cell.val.int_val);
			QVERIFY(CellOf(doc.Find("Hangar"), name).can_edit && !CellOf(doc.Find("Hangar"), name).inherited);
			QVERIFY(!CellOf(world, name).can_edit);
		}
		QVERIFY(photo->FindProperty("Decal") != -1);
		WED_PropertyCell cell;
		QVERIFY(!WED_ReadProperty(photo, "Decal", cell) && cell.index == -1);
		const vector<string> names = WED_PropertyNames({ photo });
		QVERIFY(std::count(names.begin(), names.end(), "Resource") && !std::count(names.begin(), names.end(), "Decal"));
		QVERIFY(!CellOf(route, "Name").can_edit && !CellOf(route, "Size").can_edit);

		doc.d->Save();
		const string before = doc.Content();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(!WED_WriteProperty({ ring, world }, "Locked", yes));
			QVERIFY(!WED_WriteProperty({ ring, world }, "Hidden", yes));
			QVERIFY(!WED_WriteProperty({ photo }, "Decal", text));
			QVERIFY(!WED_WriteProperty({ route, sign, world }, "Name", text));		// the sign's is of another kind
			QVERIFY(!WED_WriteProperty({ route }, "Size", size));
			QVERIFY(!WED_WriteProperty({ route }, "Class", text));
			QVERIFY(!WED_WriteProperty({ route }, "No such thing", text));
		}), QStringList());
		QVERIFY(doc.Content() == before && !doc.d->IsDirty());

		QVERIFY(WED_WriteProperty({ WED_GetCurrentAirport(doc.d) }, "Hidden", yes));		// counts for all that is in it
		QVERIFY(CellOf(doc.Find("Hangar"), "Hidden").inherited && !CellOf(doc.Find("Hangar"), "Locked").inherited);
		QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, "Hidden", yes));
		QVERIFY(!CellOf(doc.Find("Hangar"), "Hidden").inherited && CellOf(ring, "Hidden").inherited);
	}

	static QString	PlainTip(const QAbstractItemModel& model, const QModelIndex& at)		// as one reads it
	{
		return QTextDocumentFragment::fromHtml(model.data(at, Qt::ToolTipRole).toString()).toPlainText();
	}

	void propertyModel()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Shut", Towers(1, "In")) + "]").c_str()), string());
		RouteOnRunway(doc);
		WED_SetProperty(doc.Find("Shut"), "Hidden", 1);
		WED_Thing * runway = doc.Find("09/27"), * hangar = doc.Find("Hangar"), * tower = doc.Find("In0"), * apt = WED_GetCurrentAirport(doc.d);
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		QVERIFY(!model.rowCount() && !model.columnCount());
		SelectAt(doc, {});
		QVERIFY(!model.WouldChange());
		model.Fill();
		QVERIFY(!model.rowCount() && !model.columnCount());

		// In the order of the tree, not in that of the selection or the IDs
		SelectAt(doc, { hangar, runway });
		QVERIFY(model.WouldChange() && !model.columnCount());
		model.Fill();
		QVERIFY(!model.WouldChange());
		QCOMPARE(model.columnCount(), 2);
		QVERIFY(model.GetID(0) == runway->GetID() && model.GetID(1) == hangar->GetID());
		const vector<string> names = WED_PropertyNames({ runway, hangar });
		QCOMPARE(model.rowCount(), int(names.size()));
		int empty = 0, checks = 0, units = 0;
		for (int row = 0; row < model.rowCount(); ++row)
		{
			QCOMPARE(model.GetName(row), names[row]);
			QCOMPARE(model.headerData(row, Qt::Vertical).toString(), QString::fromStdString(names[row]));
			for (int column = 0; column < 2; ++column)
			{
				WED_Thing * t = column ? hangar : runway;
				const QModelIndex at = model.index(row, column);
				QVERIFY(model.Find(t->GetID(), names[row]) == at && model.GetThing(at) == t);
				WED_PropertyCell cell, own;
				const bool has = WED_ReadProperty(t, names[row], cell);
				QCOMPARE(model.GetCell(at, own), has);
				if (!has)
				{
					++empty;
					QCOMPARE(at.flags(), Qt::NoItemFlags);
					for (int role : { Qt::DisplayRole, Qt::EditRole, Qt::ToolTipRole, Qt::CheckStateRole, Qt::ForegroundRole }) QVERIFY(!at.data(role).isValid());
					continue;
				}
				QCOMPARE(own.index, cell.index);
				const bool yes_no = cell.info.prop_kind == prop_Bool;
				QCOMPARE(at.data(Qt::CheckStateRole).isValid(), yes_no);
				QCOMPARE(at.data().isValid(), !yes_no);
				QCOMPARE(at.data().toString(), QString::fromStdString(WED_PropertyText(t, cell, true)));
				QCOMPARE(at.data(Qt::EditRole).toString(), QString::fromStdString(WED_PropertyText(t, cell, false)));
				QCOMPARE(PlainTip(model, at), at.data().toString());
				QCOMPARE(at.flags().testFlag(Qt::ItemIsUserCheckable), yes_no && cell.can_edit);
				QCOMPARE(at.flags().testFlag(Qt::ItemIsEditable), !yes_no && cell.can_edit);
				QVERIFY(at.flags().testFlag(Qt::ItemIsEnabled));
				checks += yes_no;
				units += at.data() != at.data(Qt::EditRole);
			}
		}
		QVERIFY(empty > 5 && checks > 3 && units > 1);
		QVERIFY(!model.Find(tower->GetID(), "Name").isValid() && !model.Find(runway->GetID(), "No such thing").isValid());

		// The name of the route is the runway's
		SelectAt(doc, { runway, route, sign, tower });
		model.Fill();
		QCOMPARE(model.columnCount(), 4);
		auto at = [&](WED_Thing * t, const char * name) { return model.Find(t->GetID(), name); };
		QVERIFY(at(runway, "Name").flags().testFlag(Qt::ItemIsEditable) && !at(route, "Name").flags().testFlag(Qt::ItemIsEditable));
		QVERIFY(!at(runway, "Name").data(Qt::ForegroundRole).isValid());
		QColor pale = view.palette().color(QPalette::Text);
		pale.setAlphaF(0.6f);
		QCOMPARE(at(route, "Name").data(Qt::ForegroundRole).value<QColor>(), pale);
		for (auto& [t, title] : { pair(runway, "09/27"), pair(route, "09/27"), pair(sign, "{@R}09-27"), pair(tower, "In0") })
			QCOMPARE(model.headerData(at(t, "Name").column(), Qt::Horizontal).toString(), QString(title));

		// A group above it is hidden, but not locked
		QCOMPARE(at(tower, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QCOMPARE(at(tower, "Locked").data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
		QCOMPARE(at(runway, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
		WED_SetProperty(tower, "Hidden", 1);
		QCOMPARE(at(tower, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::Checked));

		// Text that looks like HTML is text
		tower->StartCommand("Name");
		tower->SetName("<b>A</b>  & B");
		tower->CommitCommand();
		QCOMPARE(at(tower, "Name").data().toString(), QString("<b>A</b>  & B"));
		QCOMPARE(PlainTip(model, at(tower, "Name")).replace(QChar::Nbsp, ' '), QString("<b>A</b>  & B"));

		// What has no row in the tree has a column too. Rings can't be locked.
		WED_Thing * chain = doc.Find("Taxi")->GetNthChild(0), * node = chain->GetNthChild(2);
		SelectAt(doc, { node, chain, apt });
		model.Fill();
		QCOMPARE(model.columnCount(), 3);
		QVERIFY(model.GetID(0) == apt->GetID() && model.GetID(1) == chain->GetID() && model.GetID(2) == node->GetID());
		QVERIFY(at(node, "latitude").data().isValid());
		QCOMPARE(at(chain, "Locked").data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QVERIFY(!at(chain, "Locked").flags().testFlag(Qt::ItemIsUserCheckable));

		// Something else is selected: nothing of the model has changed until it is filled
		SelectAt(doc, {});
		QCOMPARE(model.columnCount(), 3);
		model.Fill();
		QVERIFY(!model.rowCount() && !model.columnCount());
		SelectAt(doc, { apt });
		model.Fill();
		QCOMPARE(model.columnCount(), 1);

		// The same object with one property more
		const int rows = model.rowCount();
		QVERIFY(!at(apt, "City|Locality").isValid());
		apt->StartCommand("Metadata");
		static_cast<WED_Airport *>(apt)->AddMetaDataKey("city", "Delft");
		apt->CommitCommand();
		QVERIFY(model.WouldChange());
		model.Fill();
		QCOMPARE(model.rowCount(), rows + 1);
		QCOMPARE(at(apt, "City|Locality").data().toString(), QString("Delft"));
		model.Detach();
		QVERIFY(!model.rowCount() && !model.columnCount() && !model.WouldChange());
	}

	void propertyModelWrites()
	{
		ExtraLibrary lib(LINES_LIBRARY);
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.0}}]},
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Other zone"}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.02}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]},
			{"class": "WED_RoadNode", "ref": "c", "props": {"hierarchy.name": "R1", "point.latitude": 42.013, "point.longitude": -71.0}},
			{"class": "WED_RoadNode", "ref": "d", "props": {"hierarchy.name": "R2", "point.latitude": 42.014, "point.longitude": -71.0}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Road", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 3}, "sources": ["c", "d"]},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj", "point.latitude": 42.002, "point.longitude": -71.0, "point.heading": 91.256789}}])"), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		RouteOnRunway(doc);
		WED_Thing * other_zone = doc.Find("Other zone"), * road = doc.Find("Road"), * hill = doc.Find("Hill");
		WED_Thing * runway = doc.Find("09/27"), * zone = doc.Find("Zone"), * shed = doc.Find("Shed"), * hangar = doc.Find("Hangar");
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		SelectAt(doc, { runway, zone, other_zone, road, shed, hangar, route, sign, apt, hill });
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill();
		int resets = 0;
		connect(&model, &QAbstractItemModel::modelReset, &view, [&] { ++resets; });
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto at = [&](WED_Thing * t, const char * name) { return model.Find(t->GetID(), name); };
		auto refused = [&](WED_Thing * t, const char * name, const QVariant& value, int role = Qt::EditRole)
		{
			QVERIFY(at(t, name).isValid());
			QCOMPARE(NewSteps(doc, [&] { QVERIFY2(!model.setData(at(t, name), value, role), qPrintable(name + (" " + value.toString()))); }), QStringList());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty());
		};
		auto taken = [&](WED_Thing * t, const char * name, const QVariant& value, int role, std::function<bool(void)> good)
		{
			QVERIFY(at(t, name).isValid());
			QCOMPARE(NewSteps(doc, [&] { QVERIFY2(model.setData(at(t, name), value, role), name); }), QStringList(QString("Change ") + name));
			QVERIFY(good());
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		};
		#define MODEL_REFUSES(...)	do { refused(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		#define MODEL_TAKES(...)		do { taken(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		auto number = [&](WED_Thing * t, const char * name) { return CellOf(t, name).val.double_val; };

		// Numbers. An editor makes a point of the comma. Here it must never vanish.
		const bool feet = gIsFeet;
		auto unit = qScopeGuard([feet] { gIsFeet = feet; });
		gIsFeet = 0;
		MODEL_TAKES(runway, "Width", "50.505", Qt::EditRole, [&] { return fabs(number(runway, "Width") - 50.505) < 1e-5; });
		MODEL_TAKES(shed, "heading", "-1.5e1", Qt::EditRole, [&] { return number(shed, "heading") == -15 || number(shed, "heading") == 345; });
		for (const char * text : { "45,5", "1,234", "1,234.5", "45.5 m", "abc", "", "nan", "inf", "-inf", "1e999" }) MODEL_REFUSES(runway, "Width", QString(text));
		MODEL_REFUSES(runway, "Width", QVariant());
		MODEL_REFUSES(runway, "Width", QString("50"), Qt::DisplayRole);
		MODEL_REFUSES(runway, "Width", QString("50"), Qt::CheckStateRole);
		const char * whole = nullptr;							// a property that is a whole number
		for (const string& name : WED_PropertyNames({ apt }))
			if (CellOf(apt, name).info.prop_kind == prop_Int && CellOf(apt, name).can_edit) whole = model.GetName(at(apt, name.c_str()).row()).c_str();
		QVERIFY(whole);
		MODEL_TAKES(apt, whole, "1234", Qt::EditRole, [&] { return CellOf(apt, whole).val.int_val == 1234; });
		for (const char * text : { "1,234", "12.5", "12a", "", "99999999999" }) MODEL_REFUSES(apt, whole, QString(text));

		// Texts
		MODEL_TAKES(hangar, "Name", "Halle \u00fc", Qt::EditRole, [&] { return hangar == doc.Find("Halle \xc3\xbc"); });
		MODEL_TAKES(sign, "Name", "{@Y}B", Qt::EditRole, [&] { return CellOf(sign, "Name").val.string_val == "{@Y}B"; });
		MODEL_REFUSES(hangar, "Name", QString("Hangar"));				// is that already
		MODEL_REFUSES(hangar, "Name", 5);
		MODEL_REFUSES(route, "Name", QString("Main"));				// can't be edited

		// Choices
		const int concrete = ValueFor(runway, "Surface", QStringList("Concrete")).int_val, facades = ValueFor(zone, "Exclusions", QStringList("Facades")).int_val;
		MODEL_TAKES(runway, "Surface", concrete, Qt::EditRole, [&] { return CellOf(runway, "Surface").val.int_val == concrete; });
		for (const QVariant& wrong : { QVariant("Concrete"), QVariant("52"), QVariant(2.7), QVariant(true), QVariant(facades), QVariant() }) MODEL_REFUSES(runway, "Surface", wrong);
		QCOMPARE(CellOf(road, "Type").info.prop_kind, int(prop_RoadType));
		MODEL_TAKES(road, "Type", 5, Qt::EditRole, [&] { return CellOf(road, "Type").val.int_val == 5; });
		for (const QVariant& wrong : { QVariant("5"), QVariant(5.2), QVariant(true) }) MODEL_REFUSES(road, "Type", wrong);
		MODEL_TAKES(zone, "Exclusions", QVariantList { facades }, Qt::EditRole, [&] { return CellOf(zone, "Exclusions").val.set_val == set<int>({ facades }); });
		MODEL_TAKES(zone, "Exclusions", QVariantList(), Qt::EditRole, [&] { return CellOf(zone, "Exclusions").val.set_val.empty(); });
		MODEL_REFUSES(zone, "Exclusions", facades);
		MODEL_REFUSES(zone, "Exclusions", QString("Facades"));
		for (const QVariant& wrong : { QVariant("x"), QVariant(QString::number(facades)), QVariant(facades + 0.2), QVariant(true), QVariant(concrete) })
			MODEL_REFUSES(zone, "Exclusions", QVariantList({ facades, wrong }));

		// A file
		MODEL_TAKES(hill, "Resource", "other.tif", Qt::EditRole, [&] { return CellOf(hill, "Resource").val.string_val == "other.tif"; });
		MODEL_REFUSES(hill, "Resource", 5);

		// Yes and no
		MODEL_TAKES(hangar, "Locked", Qt::Checked, Qt::CheckStateRole, [&] { return CellOf(hangar, "Locked").val.int_val == 1; });
		MODEL_REFUSES(hangar, "Locked", Qt::Unchecked, Qt::CheckStateRole);
		MODEL_REFUSES(hangar, "Locked", Qt::PartiallyChecked, Qt::CheckStateRole);
		for (const QVariant& wrong : { QVariant(true), QVariant(2.7), QVariant("52"), QVariant(3), QVariant() })
		{
			MODEL_REFUSES(hangar, "Locked", wrong, Qt::CheckStateRole);
			if (wrong.isValid()) MODEL_REFUSES(hangar, "Locked", wrong, WED_PropertyModel::AllRole);
		}
		MODEL_REFUSES(hangar, "Locked", Qt::Checked);				// not a text

		// All columns, one step. An invalid value is the exact one of the cell, also if that can't be edited itself. Other kinds stay as they are.
		MODEL_TAKES(hangar, "Locked", Qt::Checked, WED_PropertyModel::AllRole, [&]
		{
			for (WED_Thing * t : { runway, zone, other_zone, road, shed, hangar, route, sign, apt, hill }) if (!CellOf(t, "Locked").val.int_val) return false;
			return true;
		});
		MODEL_TAKES(shed, "heading", QVariant(), WED_PropertyModel::AllRole, [&] { return number(sign, "heading") == number(shed, "heading") && fabs(number(sign, "heading") - 91.256789) < 1e-9; });
		MODEL_TAKES(route, "Name", QVariant(), WED_PropertyModel::AllRole, [&] { return CellOf(hangar, "Name").val.string_val == "09/27" && CellOf(sign, "Name").val.string_val == "{@R}09-27"; });
		MODEL_TAKES(zone, "Exclusions", QVariant(), WED_PropertyModel::AllRole, [&] { return CellOf(other_zone, "Exclusions").val.set_val == CellOf(zone, "Exclusions").val.set_val; });
		MODEL_REFUSES(runway, "Width", QVariant(), WED_PropertyModel::AllRole);		// no other has it
		MODEL_REFUSES(runway, "Width", QString("1,234"), WED_PropertyModel::AllRole);

		// Partly checked is no value, also where it would be a change
		QVERIFY(model.setData(at(hangar, "Locked"), Qt::Checked, Qt::CheckStateRole));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!model.setData(at(hangar, "Locked"), Qt::PartiallyChecked, Qt::CheckStateRole)); }), QStringList());
		QCOMPARE(CellOf(hangar, "Locked").val.int_val, 1);
		doc.w->HandleCommand(gui_Undo);

		// Nothing is written while something else asks
		bool nested = true;
		sWhileAsked = [&] { nested = model.setData(at(hangar, "Name"), "Nested", Qt::EditRole); };
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		MODEL_TAKES(runway, "Name", "Main", Qt::EditRole, [&] { return doc.Find("Main") && doc.Find("Hangar"); });
		QVERIFY(!nested);

		// A name that isn't valid UTF-8 is still the same after its editor was open, and is copied as it is
		const string odd = "Caf\xe9";
		hangar->StartCommand("Name");
		hangar->SetName(odd);
		hangar->CommitCommand();
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!model.setData(at(hangar, "Name"), at(hangar, "Name").data(Qt::EditRole), Qt::EditRole)); }), QStringList());
		QVERIFY(CellOf(hangar, "Name").val.string_val == odd);
		QVERIFY(model.setData(at(hangar, "Name"), at(hangar, "Name").data(Qt::EditRole), WED_PropertyModel::AllRole));
		QVERIFY(CellOf(shed, "Name").val.string_val == odd && CellOf(hangar, "Name").val.string_val == odd);
		QCOMPARE(resets, 0);									// it never fills itself
	}

	void propertyModelIsSound()								// also between a change and the next Fill
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
		auto look = [&]											// at all of it
		{
			int found = 0;
			for (int column = 0; column < model.columnCount(); ++column)
			{
				(void) model.headerData(column, Qt::Horizontal);
				for (int row = 0; row < model.rowCount(); ++row)
				{
					const QModelIndex at = model.index(row, column);
					for (int role : { Qt::DisplayRole, Qt::EditRole, Qt::ToolTipRole, Qt::CheckStateRole, Qt::ForegroundRole }) found += at.data(role).isValid();
					found += at.flags() != Qt::NoItemFlags;
				}
			}
			return found;
		};
		auto fill = [&](int columns)
		{
			look();
			model.Fill();
			QCOMPARE(model.columnCount(), columns);
			QVERIFY(!model.WouldChange());
			QCOMPARE(look() > 0, columns > 0);
		};
		vector<WED_Thing *> all;
		AllIn(WED_GetWorld(doc.d), all);
		SelectAt(doc, all);
		fill(all.size());
		SelectThings(doc, { "Hangar", "09/27", "Tower" });
		fill(3);
		QVERIFY(model.setData(model.Find(doc.Find("Tower")->GetID(), "Name"), "Mast"));
		fill(3);
		doc.w->HandleCommand(gui_Undo);
		fill(3);
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(model.columnCount() == 3 && !look());			// all gone
		QVERIFY(!model.GetThing(model.index(0, 0)) && !model.setData(model.index(0, 0), "New"));
		fill(0);
		doc.w->HandleCommand(gui_Undo);
		fill(3);
		doc.w->HandleCommand(gui_Redo);
		QVERIFY(model.columnCount() == 3 && !look());
		fill(0);
		doc.w->HandleCommand(gui_Undo);
		doc.w->HandleCommand(gui_Undo);
		model.Fill();
		look();
		model.Detach();
		QVERIFY(!look() && !model.columnCount());
	}

	void	Show(PropertyTable& t)							// and gives it the keyboard
	{
		t.window.show();
		QTRY_VERIFY2((HasFocus(&t.window) && QApplication::activeWindow() == &t.window) || AskForFocus(&t.window), qPrintable(WhoHasFocus()));
	}
	#define SHOW(table)	do { Show(table); if (QTest::currentTestFailed()) return; } while (0)

	void openedFieldSavesNothing_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("text");						// in the field
		QTest::addColumn<QString>("end");
		for (const char * end : { "Return", "Tab", "click elsewhere", "Escape", "same text, Return" })
		{
			QTest::addRow("number, %s", end) << "Width" << "45.12" << end;
			QTest::addRow("name, %s", end) << "Name" << QString("Caf") + QChar(QChar::ReplacementCharacter) << end;
		}
		QTest::newRow("feet") << "Width" << "148.04" << "Return";
	}
	void openedFieldSavesNothing()							// the number has more digits than one sees, and the name a byte that isn't UTF-8
	{
		QFETCH(QString, name);
		QFETCH(QString, text);
		QFETCH(QString, end);
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		WED_Thing * runway = doc.Find("09/27");
		QVERIFY(WED_WriteProperty({ runway }, "Width", ValueFor(runway, "Width", 45.1234)));
		WED_Thing * hangar = doc.Find("Hangar");
		hangar->StartCommand("Name");
		hangar->SetName("Caf\xe9");
		hangar->CommitCommand();
		SelectAt(doc, { name == "Name" ? hangar : runway });
		gIsFeet = QTest::currentDataTag() == QByteArray("feet");
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		PropertyTable t(doc, QSize(400, 700));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell(name.toStdString());
			QVERIFY(t.Editor() && t.Editor()->hasFocus());
			QCOMPARE(t.Editor()->text(), text);
			QCOMPARE(t.Editor()->selectedText(), text);
			if (end == "click elsewhere")	t.Leave();
			else if (end.startsWith("same"))
			{
				t.Editor()->insert(text);
				t.Key(Qt::Key_Return);
			}
			else							t.Key(end == "Tab" ? Qt::Key_Tab : end == "Escape" ? Qt::Key_Escape : Qt::Key_Return);
			if (end != "Tab") QTRY_VERIFY(!t.Editor());
		}), QStringList());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QVERIFY(!doc.d->IsDirty());
		if (end == "click elsewhere") QVERIFY(t.away->hasFocus());
		else if (end != "Tab") QVERIFY(t.table->hasFocus());
	}

	void numbersAsTyped_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("typed");
		QTest::addColumn<QString>("end");						// "paste" stands for the way in, and Return
		QTest::addColumn<double>("value");						// the old one: no step
		QTest::addColumn<QString>("field");						// what is in the field before the end
		QTest::addColumn<bool>("stays");						// it is still open after Return
		QTest::addColumn<bool>("german");
		for (bool german : { false, true })
		{
			const char * lang = german ? "de" : "C";
			auto row = [&](const char * what) -> QTestData& { return QTest::addRow("%s, %s", what, lang); };
			row("point")				<< "Width" << "50.505" << "Return" << 50.505 << "50.505" << false << german;
			row("comma")				<< "Width" << "45,5" << "Return" << 45.5 << "45.5" << false << german;
			row("comma, pasted")		<< "Width" << "45,5" << "paste" << 45.5 << "45.5" << false << german;
			row("comma, focus")			<< "Width" << "45,5" << "focus" << 45.5 << "45.5" << false << german;
			row("comma, Tab")			<< "Width" << "45,5" << "Tab" << 45.5 << "45.5" << false << german;
			row("spaces, pasted")		<< "Width" << " 45.5\t" << "paste" << 45.5 << "45.5" << false << german;
			row("letters")				<< "Width" << "12ab" << "Return" << 12.0 << "12" << false << german;
			row("many digits")			<< "Width" << "12.3456789" << "Return" << 12.3456789 << "12.3456789" << false << german;
			row("dropped")				<< "Width" << "50" << "Escape" << 45.0 << "50" << false << german;
			row("empty, Return")		<< "Width" << "" << "Return" << 45.0 << "" << true << german;
			row("empty, focus")			<< "Width" << "" << "focus" << 45.0 << "" << false << german;
			row("sign only, Return")	<< "Width" << "-" << "Return" << 45.0 << "-" << true << german;
			row("whole")				<< "End Layer" << "2" << "Return" << 2.0 << "2" << false << german;
			row("whole, letters")		<< "End Layer" << "1ab" << "Return" << 1.0 << "1" << false << german;
			row("whole, point")			<< "End Layer" << "2.9" << "Return" << 2.0 << "2.9" << false << german;
			row("whole, comma")			<< "End Layer" << "2,9" << "Return" << 2.0 << "2.9" << false << german;
			row("whole, comma, focus")	<< "End Layer" << "2,9" << "focus" << 2.0 << "2.9" << false << german;
			row("whole, spaces, pasted")	<< "End Layer" << " 2 " << "paste" << 2.0 << "2" << false << german;
			row("whole, negative")		<< "End Layer" << "-12.9" << "Return" << -12.0 << "-12.9" << false << german;
			row("whole, only a fraction")	<< "End Layer" << "0.5" << "Return" << 0.0 << "0.5" << false << german;
			row("whole, too large")		<< "End Layer" << "2147483648" << "Return" << 0.0 << "2147483648" << true << german;
		}
	}
	void numbersAsTyped()
	{
		QFETCH(QString, name);
		QFETCH(QString, typed);
		QFETCH(QString, end);
		QFETCH(double, value);
		QFETCH(QString, field);
		QFETCH(bool, stays);
		QFETCH(bool, german);
		auto unit = qScopeGuard([feet = gIsFeet, locale = QLocale()] { gIsFeet = feet; QLocale::setDefault(locale); });
		gIsFeet = 0;
		QLocale::setDefault(german ? QLocale(QLocale::German, QLocale::Germany) : QLocale::c());
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		WED_Thing * thing = doc.Find(name == "Width" ? "09/27" : "Road");
		SelectAt(doc, { thing });
		PropertyTable t(doc, QSize(400, 700));
		SHOW(t);
		auto now = [&] { const WED_PropertyCell c = CellOf(thing, name.toStdString()); return c.info.prop_kind == prop_Int ? c.val.int_val : c.val.double_val; };
		const double before = now();
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell(name.toStdString());
			QVERIFY(t.Editor());
			if (end == "paste")
			{
				QGuiApplication::clipboard()->setText(typed);
				t.Key(Qt::Key_V, Qt::ControlModifier);
			}
			else if (typed.isEmpty())	t.Key(Qt::Key_Delete);
			else						t.Type(typed.toLatin1().constData());
			QCOMPARE(t.Editor()->text(), field);
			if (end == "focus")			t.Leave();
			else						t.Key(end == "Tab" ? Qt::Key_Tab : end == "Escape" ? Qt::Key_Escape : Qt::Key_Return);
			QTest::qWait(50);									// Qt saves from the event loop
			if (end != "Tab") QCOMPARE(t.Editor() != nullptr, stays);
			if (stays) QCOMPARE(t.Editor()->text(), field);
			if (stays) t.Key(Qt::Key_Escape);
		}), fabs(value - before) < 1e-6 ? QStringList() : QStringList("Change " + name));
		QVERIFY2(fabs(now() - value) < 1e-6, qPrintable(QString::number(now(), 'g', 12)));
	}

	void checkBoxCells()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Shut", Towers(1, "In")) + "]").c_str()), string());
		WED_SetProperty(doc.Find("Shut"), "Hidden", 1);
		WED_Thing * hangar = doc.Find("Hangar"), * ring = hangar->GetNthChild(0), * tower = doc.Find("In0");
		SelectAt(doc, { hangar, ring, tower });
		PropertyTable t(doc, QSize(700, 500));
		SHOW(t);
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const int h = column(hangar), r = column(ring), in = column(tower);
		QWindow * w = t.window.windowHandle();
		const QStringList none, locked("Change Locked");
		auto key = [&](QEvent::Type type, bool repeat) { QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, type, Qt::Key_Space, Qt::NoModifier, " ", repeat); };

		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked", h); }), locked);
		QVERIFY(IsSet(hangar, "Locked") && !t.Editor());
		QCOMPARE(t.Current(), string("Locked"));
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), locked);
		QVERIFY(!IsSet(hangar, "Locked"));
		QCOMPARE(NewSteps(doc, [&]
		{
			key(QEvent::KeyPress, false);
			for (int n = 0; n < 3; ++n) key(QEvent::KeyPress, true);
			key(QEvent::KeyRelease, false);
		}), locked);
		QVERIFY(IsSet(hangar, "Locked"));
		QCOMPARE(t.Current(), string("Locked"));

		// Both clicks of a double click count, as in the tree
		QCOMPARE(NewSteps(doc, [&] { QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Locked", h)); }), locked + locked);
		QVERIFY(IsSet(hangar, "Locked"));

		// Beside the box, and what isn't a click on one cell
		const QPoint box = t.At("Locked", h), other = t.At("Hidden", h), beside = box + QPoint(60, 0);
		QCOMPARE(t.table->indexAt(t.table->viewport()->mapFrom(&t.window, beside)), t.Find("Locked", h));
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, beside);
			for (const QPoint& to : { other, beside })
			{
				QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box);
				QTest::mouseMove(w, to);
				QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, to);
			}
			QTest::mouseClick(w, Qt::RightButton, Qt::NoModifier, box);
		}), none);

		// The right button while the left one is down. QTest forgets that one then.
		auto right = [&](QEvent::Type type, Qt::MouseButtons down, const QPoint& at)
		{
			QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(w, at, w->mapToGlobal(at), down, Qt::RightButton, type);
		};
		t.table->setCurrentIndex(t.Find("Name", h));
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box);
			right(QEvent::MouseButtonPress, Qt::LeftButton | Qt::RightButton, box);
			right(QEvent::MouseButtonRelease, Qt::LeftButton, box);
			QCOMPARE(t.Current(), string("Name"));
			QVERIFY(IsSet(hangar, "Locked"));
			QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, box);
		}), locked);
		QVERIFY(!IsSet(hangar, "Locked"));
		QCOMPARE(t.Current(), string("Locked"));

		// The rings of a polygon stay as they are. Of what only a group above has the thing gets its own, as in the tree.
		QCOMPARE(NewSteps(doc, [&]
		{
			for (const char * name : { "Locked", "Hidden" })
			{
				t.Cell(name, r);
				t.Key(Qt::Key_Space);
			}
		}), none);
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Hidden", in); }), QStringList("Change Hidden"));
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::Checked));
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), QStringList("Change Hidden"));
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
	}

	void keysInTheTable()
	{
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "13/31", "line.width": 30.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]}])"), string());
		SelectThings(doc, { "13/31", "09/27" });
		PropertyTable t(doc, QSize(500, 250));
		SHOW(t);
		const int f2 = APL ? Qt::Key_Return : Qt::Key_F2;
		QWindow * w = t.window.windowHandle();
		auto in_view = [&] { return t.table->viewport()->rect().contains(t.table->visualRect(t.table->currentIndex())); };
		auto is_current = [&](const char * name, int column) { return t.table->currentIndex() == t.Find(name, column) && t.table->selectionModel()->selectedIndexes() == QModelIndexList({ t.Find(name, column) }); };

		// Tab goes into the table: one sees where, also after other things were selected
		for (const QStringList& things : { QStringList({ "13/31", "09/27" }), QStringList("09/27"), QStringList({ "13/31", "09/27" }) })
		{
			SelectThings(doc, things);
			t.model->Fill();
			t.away->setFocus();
			QVERIFY(!t.table->currentIndex().isValid());
			t.Key(Qt::Key_Tab);
			QVERIFY(t.table->hasFocus() && is_current("Name", 0));
		}
		const string before = doc.Content();

		// Arrows. The current cell is marked, also after a click with Ctrl, and after Ctrl+Space.
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("Name"));
		QCOMPARE(NewSteps(doc, [&]
		{
			for (int key : { Qt::Key_Down, Qt::Key_Right, Qt::Key_Down, Qt::Key_Left }) t.Key(key);
			QVERIFY(is_current("Heading", 0));
			t.Key(Qt::Key_Up);
			QVERIFY(is_current("Length", 0));
			for (int n = 0; n < 2; ++n)
			{
				t.Cell("Length", 0, Qt::ControlModifier);
				QVERIFY(t.Editor());
				t.Key(Qt::Key_Escape);
				QVERIFY(is_current("Length", 0) && !t.Editor());
			}
			t.table->setCurrentIndex(t.Find("Class"));
			QTest::keyClick(t.table, Qt::Key_Space, Qt::ControlModifier);		// Qt would deselect it
			QVERIFY(is_current("Class", 0) && !t.Editor());
			QTest::qWait(QApplication::keyboardInputInterval() + 50);			// that was the first letter of a search
			t.Key(Qt::Key_A);													// not to be edited: Qt searches the column, for "Asphalt"
			QVERIFY(is_current("Surface", 0) && !t.Editor());
		}), QStringList());

		// F2 and a letter scroll to the cell before one types into it
		QScrollBar * bar = t.table->verticalScrollBar();
		QVERIFY(bar->maximum() > 5);
		for (bool letter : { false, true })
		{
			t.table->setCurrentIndex(t.Find("Width", 1));
			bar->setValue(bar->maximum());
			QVERIFY(!in_view());
			if (letter)	t.Type("5");
			else		t.Key(f2);
			QVERIFY(t.Editor() && t.Editor()->hasFocus() && in_view());
			QCOMPARE(t.Editor()->geometry(), t.table->visualRect(t.table->currentIndex()));
			QCOMPARE(t.Editor()->text(), letter ? QString("5") : t.Find("Width", 1).data(Qt::EditRole).toString());
			t.Key(Qt::Key_Escape);
			QVERIFY(!t.Editor() && t.table->hasFocus());
		}

		// Moved away from a cell, no click: nothing opens
		QCOMPARE(NewSteps(doc, [&]
		{
			const QPoint from = t.At("Width"), to = t.At("Width", 1);
			QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, from);
			QTest::mouseMove(w, to);
			QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, to);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QVERIFY(!t.Editor());
			QTest::mouseClick(w, Qt::RightButton, Qt::NoModifier, from);
			QVERIFY(!t.Editor() && is_current("Width", 0));
		}), QStringList());

		// A double click is one edit
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Width"));
			QPointer<QLineEdit> editor(t.Editor());
			QVERIFY(editor);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QVERIFY(editor && t.Editor() == editor && editor->hasFocus());
			t.Key(Qt::Key_Escape);
		}), QStringList());
		QVERIFY(doc.Content() == before);

		// Tab saves and goes to the next object, then to the next row, and Shift+Tab back. It stops at a check box.
		t.Cell("Width");
		t.Type("50");
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Tab); }), QStringList("Change Width"));
		QVERIFY(is_current("Width", 1) && t.Editor() && t.Editor()->hasFocus());
		QCOMPARE(t.Editor()->selectedText(), t.Find("Width", 1).data(Qt::EditRole).toString());
		t.Key(Qt::Key_Backtab, Qt::ShiftModifier);
		QVERIFY(is_current("Width", 0) && t.Editor());
		t.Key(Qt::Key_Escape);
		t.Cell("Roughness", 1);
		t.Key(Qt::Key_Tab);
		QVERIFY(is_current("Centerline Lights", 0) && !t.Editor() && t.table->hasFocus());
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), QStringList("Change Centerline Lights"));

		// Another cell while a value is typed: that is saved, and the other one opens
		t.Cell("Width");
		t.Type("60");
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Width", 1); }), QStringList("Change Width"));
		QVERIFY(is_current("Width", 1) && t.Editor() && t.Editor()->hasFocus());
		QCOMPARE(t.Find("Width").data(Qt::EditRole).toString(), QString("60.00"));
		t.Key(Qt::Key_Escape);

		// A change from outside doesn't take what is typed
		t.Cell("Width");
		t.Type("70");
		emit t.model->dataChanged(t.Find("Width"), t.Find("Width"));
		QCOMPARE(t.Editor()->text(), QString("70"));
		t.Key(Qt::Key_Escape);

		// Larger text, as when the user changes that of the system
		const int row = t.table->rowHeight(0), width = t.table->columnWidth(0);
		QFont font = t.table->font();
		font.setPointSizeF(font.pointSizeF() * 2);
		t.table->setFont(font);
		QCOMPARE(t.table->rowHeight(0), t.table->fontMetrics().height() + 8);
		QVERIFY(t.table->rowHeight(0) > row && t.table->columnWidth(0) > width);
	}

	void pressEndsEditThatAsks()							// in the table. The release goes to the question, and the box changes all the same, once.
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const QPoint box = t.At("Locked");
		bool kept = false;
		sWhileAsked = [&]
		{
			QPointer<QLineEdit> editor(t.Editor());
			QDialog question(&t.window);
			QTimer::singleShot(100, &question, [&]
			{
				QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, box);
				if (editor) t.table->closeEditor(editor, QAbstractItemDelegate::NoHint);	// as Qt does if Return has begun the write
				kept = editor && !editor->isHidden();
				question.accept();
			});
			question.exec();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		t.Cell("Name");
		t.Type("Main");
		QCOMPARE(NewSteps(doc, [&] { QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box); }), QStringList({ "Change Name", "Change Locked" }));
		QVERIFY(kept && doc.Find("Main") && IsSet(doc.Find("Main"), "Locked") && !t.Editor());
		sWhileAsked = nullptr;
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked"); }), QStringList("Change Locked"));
	}

	void endCellEdit()
	{
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		WED_Thing * runway = doc.Find("09/27");
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		auto width = [&] { return CellOf(runway, "Width").val.double_val; };
		QVERIFY(!WED_GetCellEditor(t.table) && !WED_EndCellEdit(t.table, true) && !WED_EndCellEdit(t.table, false));

		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Width");
			t.Type("50");
			QVERIFY(t.Editor());
			QCOMPARE(WED_GetCellEditor(t.table), static_cast<QWidget *>(t.Editor()));
			QVERIFY(WED_EndCellEdit(t.table, true));
			QCOMPARE(width(), 50.0);							// not only from the event loop
			QVERIFY(!t.Editor() && !WED_GetCellEditor(t.table) && t.table->hasFocus());
			QVERIFY(!WED_EndCellEdit(t.table, true));
		}), QStringList("Change Width"));
		for (const char * typed : { "60", "", "-", "same" })	// dropped, no number, and only looked at
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("Width");
				if (!*typed)						t.Key(Qt::Key_Delete);
				else if (typed != string("same"))	t.Type(typed);
				QVERIFY(WED_EndCellEdit(t.table, typed != string("60")));
				QVERIFY(!t.Editor());
			}), QStringList());
		QCOMPARE(width(), 50.0);

		// A sign, in its popup
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@Y}C", "point.latitude": 42.011, "point.longitude": -71.001}}])"), string());
		WED_Thing * sign = doc.Find("{@Y}C");
		SelectThings(doc, { "{@Y}C" });
		t.model->Fill();
		for (bool save : { false, true })
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.Pops([&] { t.Cell("Name"); }));
				t.TypeSign("D");
				QVERIFY(WED_EndCellEdit(t.table, save));
				QCOMPARE(CellOf(sign, "Name").val.string_val, string(save ? "{@Y}CD" : "{@Y}C"));
				QVERIFY(!t.List() && !WED_GetCellEditor(t.table));
				QVERIFY(t.IsClosed());
			}), save ? QStringList("Change Name") : QStringList());

		// In the tree
		Hierarchy tree(doc);
		Front(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		QCOMPARE(WED_GetCellEditor(tree.list), static_cast<QWidget *>(tree.Editor()));
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(WED_EndCellEdit(tree.list, true));
			QVERIFY(doc.Find("Shed") && !tree.Editor() && !WED_EndCellEdit(tree.list, true));
		}), QStringList("Change Name"));

		// An editor that is no text field, in a view of Qt
		QTableView plain;
		QStandardItemModel numbers(1, 1);
		numbers.setData(numbers.index(0, 0), 5);
		plain.setModel(&numbers);
		plain.setCurrentIndex(numbers.index(0, 0));
		plain.edit(numbers.index(0, 0));
		QSpinBox * box = qobject_cast<QSpinBox *>(WED_GetCellEditor(&plain));
		QVERIFY(box);
		box->setValue(7);
		QVERIFY(WED_EndCellEdit(&plain, true));
		QCOMPARE(numbers.index(0, 0).data().toInt(), 7);
	}

	void keysThatLeaveAField_data()
	{
		QTest::addColumn<int>("key");
		QTest::addColumn<QString>("typed");
		QTest::addColumn<bool>("saves");
		QTest::addColumn<bool>("stays");
		const std::pair<const char *, int> keys[] = { { "Down", Qt::Key_Down }, { "Up", Qt::Key_Up }, { "PageDown", Qt::Key_PageDown }, { "PageUp", Qt::Key_PageUp } };
		for (auto& [name, key] : keys)
		{
			QTest::addRow("%s", name) << key << "50" << true << false;
			QTest::addRow("%s, no number", name) << key << "-" << false << false;
		}
		QTest::newRow("Tab, no number") << int(Qt::Key_Tab) << "-" << false << true;
		QTest::newRow("Backtab, no number") << int(Qt::Key_Backtab) << "-" << false << true;
	}
	void keysThatLeaveAField()
	{
		QFETCH(int, key);
		QFETCH(QString, typed);
		QFETCH(bool, saves);
		QFETCH(bool, stays);
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Width");
			t.Type(typed.toLatin1().constData());
			t.Key(key, key == Qt::Key_Backtab ? Qt::ShiftModifier : Qt::NoModifier);
			QTest::qWait(50);
			QCOMPARE(t.Editor() != nullptr, stays);
			QCOMPARE(t.Current() == "Width", stays);
			if (stays) QCOMPARE(t.Editor()->text(), typed);
		}), saves ? QStringList("Change Width") : QStringList());
		QCOMPARE(CellOf(doc.Find("09/27"), "Width").val.double_val, saves ? 50.0 : 45.0);
	}

	void applyToAll()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj",
			"point.latitude": 42.002, "point.longitude": -71.0, "point.heading": 91.256789}}])"), string());
		RouteOnRunway(doc);
		WED_Thing * runway = doc.Find("09/27"), * taxi = doc.Find("Taxi"), * shed = doc.Find("Shed");
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		const vector<WED_Thing *> all = { runway, taxi, sign, shed, route };
		SelectAt(doc, all);
		PropertyTable t(doc, QSize(700, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const auto heading = [&](WED_Thing * thing) { return CellOf(thing, "heading").val.double_val; };
		const auto locked = [&] { return std::count_if(all.begin(), all.end(), [](WED_Thing * thing) { return IsSet(thing, "Locked"); }); };
		const double turned = heading(shed), straight = heading(sign);
		QVERIFY(turned != straight && fabs(turned - 91.256789) < 1e-9);
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const QStringList one("Change heading"), lock("Change Locked");
		const Qt::KeyboardModifiers none = Qt::NoModifier, ctrl = Qt::ControlModifier, alt = Qt::AltModifier;
		auto undo = [&]
		{
			WED_EndCellEdit(t.table, false);					// Tab has opened the next one
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		};
		auto type = [&](const char * text)
		{
			t.Cell("heading", column(shed));
			QVERIFY(t.Editor());
			t.Type(text);
		};

		// Keys, with a new value and with the one that is there: all its digits. That only at Return, as with Tab one goes through fields.
		const struct { int key; Qt::KeyboardModifiers m; bool all; } keys[] = { { Qt::Key_Return, none, false }, { Qt::Key_Return, ctrl, true }, { Qt::Key_Return, alt, true },
			{ Qt::Key_Enter, ctrl | Qt::KeypadModifier, true }, { Qt::Key_Tab, none, false }, { Qt::Key_Tab, ctrl, true }, { Qt::Key_Backtab, ctrl | Qt::ShiftModifier, true },
			{ Qt::Key_Backtab, Qt::ShiftModifier, false } };
		for (auto& k : keys)
		{
			QCOMPARE(NewSteps(doc, [&] { type("12.5"); t.Key(k.key, k.m); QTRY_COMPARE(heading(shed), 12.5); }), one);
			QCOMPARE(heading(sign), k.all ? 12.5 : straight);
			undo();
			const bool copies = k.all && (k.key == Qt::Key_Return || k.key == Qt::Key_Enter);
			QCOMPARE(NewSteps(doc, [&] { t.Cell("heading", column(shed)); t.Key(k.key, k.m); }), copies ? one : QStringList());
			QCOMPARE(heading(sign), copies ? turned : straight);
			QCOMPARE(heading(shed), turned);
			if (copies) undo();
			WED_EndCellEdit(t.table, false);
		}

		// Only the same kind, and only what may be edited: not a sign, nor a route with the runway's name
		sAnswers = { 1 };
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Name", column(taxi));
			t.Type("Main");
			t.Key(Qt::Key_Return, ctrl);
			QTRY_VERIFY(!t.Editor());
		}), QStringList("Change Name"));
		for (WED_Thing * thing : { runway, taxi, shed }) QCOMPARE(CellOf(thing, "Name").val.string_val, string("Main"));
		QCOMPARE(CellOf(route, "Name").val.string_val, string("09/27"));
		QCOMPARE(CellOf(sign, "Name").val.string_val, string("{@R}09-27"));
		undo();

		// A sign, and only to signs
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Name", column(sign)); }));
			t.TypeSign("L");
			t.ListKey(Qt::Key_Return, ctrl);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Name"));
		QCOMPARE(CellOf(sign, "Name").val.string_val, string("{@R}09-27L"));
		for (WED_Thing * thing : { runway, taxi, shed }) QVERIFY(CellOf(thing, "Name").val.string_val != "{@R}09-27L");
		undo();

		// What counts is the key itself, not what is down when the value is written
		auto key = [&](QEvent::Type type, int code, Qt::KeyboardModifiers m, const char * text)
		{
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, type, code, m, text);
		};
		for (bool first : { true, false })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				type("12.5");
				if (first)
				{
					key(QEvent::KeyPress, Qt::Key_Control, ctrl, "");
					key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
					key(QEvent::KeyRelease, Qt::Key_Control, none, "");
				}
				else
				{
					key(QEvent::KeyPress, Qt::Key_Return, none, "\r");
					key(QEvent::KeyPress, Qt::Key_Control, ctrl, "");
				}
				QVERIFY(t.Editor() && heading(shed) == turned);	// nothing is written yet
				QTRY_VERIFY(!t.Editor());
			}), one);
			key(QEvent::KeyRelease, Qt::Key_Return, none, "\r");
			if (!first) key(QEvent::KeyRelease, Qt::Key_Control, none, "");
			QCOMPARE(heading(shed), 12.5);
			QCOMPARE(heading(sign), first ? 12.5 : straight);
			undo();
		}

		// Held, and again and again: what comes after the typed value stays as it is
		auto repeat = [&](int code, Qt::KeyboardModifiers m)
		{
			for (int n = 0; n < 5; ++n)
			{
				QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyPress, code, m, code == Qt::Key_Return ? "\r" : "\t", true);
				if (n) QTest::qWait(10);						// the first one comes before Qt saves
			}
		};
		for (WED_Thing * thing : { sign, shed })				// the fields of this one come next, with other values than the other has
			for (int code : { Qt::Key_Tab, Qt::Key_Backtab, Qt::Key_Return })
				for (bool held : { true, false })
				{
					const Qt::KeyboardModifiers m = code == Qt::Key_Backtab ? ctrl | Qt::ShiftModifier : ctrl;
					if (code == Qt::Key_Return && !held) continue;		// each one copies, as asked for
					QCOMPARE(NewSteps(doc, [&]
					{
						t.Cell("heading", column(thing));
						t.Type("12.5");
						if (held)
						{
							key(QEvent::KeyPress, code, m, code == Qt::Key_Return ? "\r" : "\t");
							const string next = t.Current();
							repeat(code, m);
							QCOMPARE(t.Current(), next);			// it goes on by one
							key(QEvent::KeyRelease, code, m, "");
						}
						else for (int n = 0; n < 12; ++n) t.Key(code, m);
					}), one);
					QVERIFY(heading(sign) == 12.5 && heading(shed) == 12.5);
					if (code == Qt::Key_Return) QVERIFY(!t.Editor());
					undo();
				}

		// Ctrl is let go before Return, which repeats once more before Qt saves
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("heading", column(shed));
			t.Type("12.5");
			key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r", true);
			key(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
			QTRY_VERIFY(!t.Editor());
		}), one);
		QVERIFY(heading(sign) == 12.5 && heading(shed) == 12.5);
		undo();

		// A second key before Qt saves changes nothing: neither who gets the value, nor which cell is open
		for (int code : { Qt::Key_Return, Qt::Key_Tab })
			for (bool first : { true, false })						// Ctrl with the first key, or with the second
			{
				QCOMPARE(NewSteps(doc, [&]
				{
					t.Cell("heading", column(shed));
					t.Type("12.5");
					key(QEvent::KeyPress, Qt::Key_Return, first ? ctrl : none, "\r");
					key(QEvent::KeyPress, code, first ? none : ctrl, code == Qt::Key_Return ? "\r" : "\t");
					QVERIFY(t.Editor() && heading(shed) == turned);
					key(QEvent::KeyRelease, code, none, "");
					QTRY_VERIFY(!t.Editor());
					QVERIFY(t.Current() == "heading");
				}), one);
				QVERIFY(heading(sign) == (first ? 12.5 : straight) && heading(shed) == 12.5);
				undo();
			}

		// Something that is no value any more when Qt comes to save it
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("heading", column(shed));
			key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
			t.Editor()->clear();
			key(QEvent::KeyRelease, Qt::Key_Return, ctrl, "\r");
			QTRY_VERIFY(!t.Editor());
		}), QStringList());

		// A key that is held opens nothing. On the Mac Return opens a field, and it would open again what it has just ended.
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("heading", column(shed)));
		key(QEvent::KeyRelease, Qt::Key_F2, Qt::NoModifier, "");
		QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyPress, APL ? Qt::Key_Return : Qt::Key_F2, Qt::NoModifier, "", true);
		QVERIFY(!t.Editor());

		// What has Ctrl or Alt for something else gives the value to nobody else, whether it ends the edit or not
		const std::pair<int, Qt::KeyboardModifiers> others[] = { { Qt::Key_Down, ctrl }, { Qt::Key_Up, ctrl }, { Qt::Key_Down, Qt::AltModifier }, { Qt::Key_Up, Qt::AltModifier }, { Qt::Key_A, ctrl },
			{ Qt::Key_Space, ctrl }, { Qt::Key_Space, Qt::AltModifier }, { 0, ctrl }, { 0, Qt::AltModifier } };		// 0: a click on another cell
		for (auto& [code, m] : others)
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Type("12.5");
				if (code)	t.Key(code, m);
				else		t.Cell("Name", column(sign), m);
				t.Leave();
				QTRY_VERIFY(!t.Editor());
			}), one);
			QVERIFY(heading(sign) == straight && heading(shed) == 12.5);
			undo();
		}

		// AltGr is Ctrl and Alt on Windows: only the one value
		for (int code : { Qt::Key_Return, Qt::Key_Tab })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Type("12.5");
				t.Key(code, ctrl | Qt::AltModifier);
				t.Leave();
				QTRY_VERIFY(!t.Editor());
			}), one);
			QVERIFY(heading(sign) == straight && heading(shed) == 12.5);
			undo();
		}

		// Alt+Tab is a key of the system. If it comes to WED after all, it ends the edit as a change of program does: saved for this one, and no other cell opens.
		for (int code : { Qt::Key_Tab, Qt::Key_Backtab })
			for (const char * typed : { "12.5", "" })
			{
				const Qt::KeyboardModifiers m = code == Qt::Key_Tab ? alt : alt | Qt::ShiftModifier;
				QCOMPARE(NewSteps(doc, [&]
				{
					t.Cell("heading", column(shed));
					if (*typed) t.Type(typed);
					key(QEvent::KeyPress, code, m, "\t");
					QVERIFY(!t.Editor() && t.Current() == "heading" && t.table->currentIndex().column() == column(shed));
					key(QEvent::KeyRelease, code, m, "");
					QTest::qWait(50);
					QVERIFY(!t.Editor() && t.HasFocus());
				}), *typed ? one : QStringList());
				QVERIFY(heading(sign) == straight && heading(shed) == (*typed ? 12.5 : turned));
				if (*typed) undo();
			}

		// A key that didn't end the edit says nothing about how it ends later
		for (const char * then : { "30", "" })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Key(Qt::Key_Delete);
				t.Key(Qt::Key_Return, ctrl);
				QTest::qWait(50);
				QVERIFY(t.Editor());
				t.Type(then);
				if (*then)	t.Leave();
				else		QVERIFY(WED_EndCellEdit(t.table, true));
				QVERIFY(!t.Editor());
			}), *then ? one : QStringList());
			QCOMPARE(heading(sign), straight);
			if (*then) undo();
		}
		// Nor does one whose edit was dropped before it was written
		type("40");
		key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
		QVERIFY(WED_EndCellEdit(t.table, false));
		key(QEvent::KeyRelease, Qt::Key_Return, ctrl, "\r");
		QTest::qWait(50);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QCOMPARE(NewSteps(doc, [&] { type("30"); t.Leave(); }), one);
		QCOMPARE(heading(sign), straight);
		undo();

		// Check boxes
		t.table->setFocus();
		for (auto m : { none, ctrl, alt })
		{
			QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked", column(taxi), m); }), lock);
			QVERIFY(IsSet(taxi, "Locked"));
			QCOMPARE(locked(), m ? int(all.size()) : 1);
			QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space, m); }), lock);
			QCOMPARE(locked(), 0);
			doc.w->HandleCommand(gui_Undo);
			undo();
		}
		QCOMPARE(NewSteps(doc, [&]								// a click beside the box, and one that opens a field
		{
			QTest::mouseClick(w, Qt::LeftButton, ctrl, t.At("Locked", column(taxi)) + QPoint(60, 0));
			t.Cell("heading", column(shed), ctrl);
			QVERIFY(t.Editor());
			t.Leave();
		}), QStringList());
	}

	static string	ThingsToChoose(void)					// JSON. In a function, as moc stumbles over it outside.
	{
		return R"JSON([
			{"class": "WED_RoadNode", "ref": "e", "props": {"hierarchy.name": "R3", "point.latitude": 42.013, "point.longitude": -71.002}},
			{"class": "WED_RoadNode", "ref": "f", "props": {"hierarchy.name": "R4", "point.latitude": 42.014, "point.longitude": -71.002}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Lane", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 5}, "sources": ["e", "f"]},
			{"class": "WED_RoadNode", "ref": "g", "props": {"hierarchy.name": "R5", "point.latitude": 42.013, "point.longitude": -71.003}},
			{"class": "WED_RoadNode", "ref": "h", "props": {"hierarchy.name": "R6", "point.latitude": 42.014, "point.longitude": -71.003}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Unknown", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 99}, "sources": ["g", "h"]},
			{"class": "WED_Taxiway", "props": {"hierarchy.name": "Lined", "taxiway.surface": "Concrete"}, "children": [
				{"class": "WED_AirportChain", "extra": {"closed": true}, "children": [
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.019, "point.longitude": -71.0, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.019, "point.longitude": -71.001, "markings.marking": ["Solid Yellow"]}},
					{"class": "WED_AirportNode", "props": {"point.latitude": 42.020, "point.longitude": -71.001, "markings.marking": ["Solid Yellow"]}}]}]}])JSON";
	}
	// The names of the roads are not in the order of their numbers
	#define ROADS_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/airport/lines/1_solid_yellow.lin line.lin\nEXPORT lib/test/roads.net roads.net\n" }, { "line.lin", "A\n850\nLINE_PAINT\n" }, \
							  { "roads.net", "A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n#VROAD secondary\nROAD_DRAPED 0 3 0 0\nROAD_DRAPE_CHOICE 0 7\n#VROAD primary\nROAD_DRAPED 0 5 0 0\nROAD_DRAPE_CHOICE 0 7\n" \
								"#VROAD local\nROAD_DRAPED 0 8 0 0\nROAD_DRAPE_CHOICE 0 7\n" } }, "Resources/default scenery/TestDefault"
	void	WithChoices(Doc& doc)							// needs ROADS_LIBRARY
	{
		doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToChoose().c_str()), string());
	}
	#define CHOICES(doc)	do { WithChoices(doc); if (QTest::currentTestFailed()) return; } while (0)

	void choices()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27", "Apron", "Road", "Unknown" });
		PropertyTable t(doc, QSize(700, 600));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const int runway = column("09/27"), apron = column("Apron"), road = column("Road"), unknown = column("Unknown");
		const auto text = [&](const char * name, int c) { return t.Find(name, c).data().toString(); };
		const QStringList none, surface("Change Surface");
		const QPoint outside(1, 1);								// the margin: a long list can cover all else
		QWindow * w = t.window.windowHandle();

		// Each way in opens the list and changes nothing, nor does each way out without a choice
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (const char * in : { "click", "double click", "F2", "letter", "Space" })
			for (const char * out : { "Escape", "outside", "Return" })
			{
				const QByteArray what = QByteArray(in) + ", " + out;
				QCOMPARE(NewSteps(doc, [&]
				{
					t.At("Surface", runway);						// scrolls
					t.table->setFocus();
					if (!QByteArray(in).endsWith("click")) t.table->setCurrentIndex(t.Find("Surface", runway));
					QVERIFY2(t.Lists([&]
					{
						if (in == string("click"))				t.Cell("Surface", runway);
						else if (in == string("double click"))	t.DoubleClick("Surface", runway);
						else if (in == string("F2"))			t.Key(APL ? Qt::Key_Return : Qt::Key_F2);
						else if (in == string("letter"))		t.Key(Qt::Key_C);
						else									t.Key(Qt::Key_Space);
					}), what);
					QCOMPARE(t.Box()->currentText(), QString("Asphalt"));
					QCOMPARE(t.Box()->geometry(), t.table->visualRect(t.Find("Surface", runway)));
					if (out == string("outside"))	QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, outside);
					else							t.ListKey(out == string("Return") ? Qt::Key_Return : Qt::Key_Escape);
					QVERIFY2(t.IsClosed(), what);
					if (out != string("outside")) QVERIFY2(t.HasFocus(), what);
					QCOMPARE(t.Current(), string("Surface"));
				}), none);
				if (QTest::currentTestFailed()) return;
			}
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// A choice, with keys and with the mouse
		QString next;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface", runway); }));
			next = t.Box()->itemText(t.Box()->currentIndex() + 1);
			t.ListKey(Qt::Key_Down);
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), surface);
		QVERIFY(!next.isEmpty() && next != "Asphalt");
		QCOMPARE(text("Surface", runway), next);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface", runway); }));
			t.Pick(t.Box()->findText("Asphalt"));
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), surface);
		QCOMPARE(text("Surface", runway), QString("Asphalt"));

		// Tab opens the box without its list. The arrows change what is in it, and nothing is written before the edit ends. The wheel is the table's.
		for (const char * out : { "Escape", "Return", "Tab", "focus", "list, Escape, Escape", "list, outside, Return" })
		{
			const QString what = out;
			const bool saves = !what.startsWith("Escape") && !what.endsWith("Escape");
			QCOMPARE(NewSteps(doc, [&]
			{
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Surface", runway));
				QVERIFY(t.HasFocus());
				t.table->edit(t.table->currentIndex());				// as Qt does it for Tab
				QVERIFY(t.Box() && t.Box()->hasFocus() && !t.List());
				QWheelEvent wheel(QPointF(5, 5), t.Box()->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
				QCoreApplication::sendEvent(t.Box(), &wheel);
				QCOMPARE(t.Box()->currentText(), QString("Asphalt"));
				t.Key(Qt::Key_Down);
				QTest::qWait(20);
				QVERIFY(t.Box() && !t.List());
				QCOMPARE(t.Box()->currentText(), next);
				QCOMPARE(text("Surface", runway), QString("Asphalt"));
				if (what.startsWith("list"))						// it closes, and the box keeps what is in it
				{
					QVERIFY(t.Lists([&] { t.Key(Qt::Key_Down, Qt::AltModifier); }));
					if (what.contains("outside"))	QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));		// the margin, which takes no focus
					else							t.ListKey(Qt::Key_Escape);
					QVERIFY(QTest::qWaitFor([&] { return !t.List(); }));
					QTest::qWait(50);
					QVERIFY2(t.Box() && t.Box()->currentText() == next, out);
				}
				if (what.endsWith("Escape"))		t.Key(Qt::Key_Escape);
				else if (what.endsWith("Return"))	t.Key(Qt::Key_Return);
				else if (what == "Tab")				t.Key(Qt::Key_Tab);
				else								t.away->setFocus();
				QTest::qWait(50);
				QVERIFY(!t.List());
				if (what == "Tab") WED_EndCellEdit(t.table, false);
				QVERIFY(t.IsClosed());
			}), saves ? surface : none);
			if (QTest::currentTestFailed()) return;
			QCOMPARE(text("Surface", runway), saves ? next : QString("Asphalt"));
			if (saves) doc.w->HandleCommand(gui_Undo);
		}

		// What the library hasn't can't be chosen. The names are there all the same.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("= Taxi Surface", apron); }));
			const QAbstractItemModel * list = t.Box()->model();
			PropertyDict_t all;
			WED_PropertyChoices(doc.Find("Apron"), CellOf(doc.Find("Apron"), "= Taxi Surface"), all);
			QCOMPARE(list->rowCount(), int(all.size()));
			int off = 0;
			for (int n = 0; n < list->rowCount(); ++n)
			{
				const auto& choice = all.at(t.Box()->itemData(n).toInt());
				QCOMPARE(t.Box()->itemText(n).toStdString(), choice.first);
				QCOMPARE(bool(list->index(n, 0).flags() & Qt::ItemIsEnabled), choice.second);
				if (!choice.second) off = n;
			}
			QVERIFY(off);
			t.Pick(off);
			QTest::qWait(50);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// Roads are sorted by name. One that isn't in the list shows its number, and leaving it changes nothing.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Type", road); }));
			QStringList names;
			for (int n = 0; n < t.Box()->count(); ++n) names << t.Box()->itemText(n);
			QCOMPARE(names, QStringList({ "local", "primary", "secondary" }));
			QCOMPARE(t.Box()->currentText(), QString("secondary"));
			t.ListKey(Qt::Key_Up);
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Type"));
		QCOMPARE(CellOf(doc.Find("Road"), "Type").val.int_val, 5);
		QCOMPARE(NewSteps(doc, [&]
		{
			QCOMPARE(text("Type", unknown), QString("99"));
			QVERIFY(t.Lists([&] { t.Cell("Type", unknown); }));
			QCOMPARE(t.Box()->currentIndex(), -1);
			QCOMPARE(t.Box()->placeholderText(), QString("99"));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Type", unknown); }));
			t.Pick(0);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Type"));
		QCOMPARE(text("Type", unknown), QString("local"));

		// Tab from a field, here backwards, and on from there: no list, and no step
		SelectThings(doc, { "09/27" });
		t.model->Fill();
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Roughness");
			int boxes = 0;
			for (int n = 0; n < 3; ++n)
			{
				t.Key(Qt::Key_Backtab, Qt::ShiftModifier);
				QVERIFY2(WED_GetCellEditor(t.table) && WED_GetCellEditor(t.table)->hasFocus() && !t.List(), t.Current().c_str());
				boxes += t.Box() != nullptr;
			}
			QVERIFY(boxes > 0 && boxes < 3);
			t.Key(Qt::Key_Escape);
		}), none);

		// A letter of an input method opens the list too, but only once it is one
		QCOMPARE(NewSteps(doc, [&]
		{
			t.table->setFocus();
			t.table->setCurrentIndex(t.Find("Surface", column("09/27")));
			t.Compose("^", "");
			QVERIFY(!WED_GetCellEditor(t.table));
			QVERIFY(t.Lists([&] { t.Compose("", "c"); }));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// A box that was only looked at doesn't write its old value back over a newer one
		{
			const QModelIndex at = t.Find("Surface", column("09/27"));
			t.table->setCurrentIndex(at);
			t.table->edit(at);
			QVERIFY(t.Box());
			const int next = t.Box()->currentIndex() + 1;
			const QString name = t.Box()->itemText(next);
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.model->setData(at, t.Box()->itemData(next)));
				QVERIFY(t.Box() && t.Box()->currentIndex() == next - 1);
				t.Key(Qt::Key_Return);
				QVERIFY(t.IsClosed());
			}), surface);
			QCOMPARE(t.Find("Surface", at.column()).data().toString(), name);
		}

		// The table is filled again, or goes, while the list is open
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface"); }));
			SelectThings(doc, { "Road" });
			t.model->Fill();
			QVERIFY(t.IsClosed());
		}), QStringList("Select"));
		QVERIFY(t.Lists([&] { t.Cell("Type"); }));
	}

	void signModel_data()
	{
		QTest::addColumn<QString>("code");
		QTest::addColumn<bool>("good");
		QTest::addColumn<QString>("after");					// from_code and to_code. What WED wrote before this code was taken out of the sign editor
		QTest::addColumn<int>("front");
		QTest::addColumn<int>("back");
		const auto row = [](const char * code, const char * after, int front, int back = 0) { QTest::newRow(*code ? code : "empty") << code << true << after << front << back; };
		const auto bad = [](const char * code) { QTest::newRow(code) << code << false << "" << 0 << 0; };
		row("{@L}A", "{@L}A", 32);
		row("{@L}A{@Y,^r}B-C", "{@L}A{@Y,^r}B-C", 136);
		row("{@L}B{@Y}TEST{@@,@R}18-22{@B}1", "{@L}B{@Y}TEST{@@,@R}18-22{@B}1", 136, 160);
		row("{@R}09-27", "{@R}09-27", 128);
		row("{@R}18{critical}", "{@R}18{critical}", 120);
		row("{hazard,@Y}A{^lu,^u,^ru,^l,^r,^ld,^d,^rd}", "{hazard,@Y}A{^lu,^u,^ru,^l,^r,^ld,^d,^rd}", 288);
		row("{@Y}A|B|{^r}", "{@Y}A|B|{^r}", 128);
		row("{@B}5{@@,@B}6", "{@B}5{@@}6", 32, 32);
		row("{@R,no-entry}ILS{r2,r3}", "{no-entry,@R}ILS{r2,r3}", 160);
		row("{@Y}A,B{comma}C*D./_E", "{@Y}A,B,C*D./_E", 272);
		row("{safety}{@L}Z9|8", "{safety,@L}Z9|8", 168);
		row("{@Y}A{hazard}B", "{@Y}A{hazard}B", 128);
		row("{@Y}|A||B|", "{@Y}A|B", 80);
		row("{@Y}A|{@R}B", "{@Y}A", 32);
		row("{@Y,A,B,@Y}C", "{@Y}ABC", 80);
		row("{@Y}{@R}A", "{@R}A", 32);
		row("{@Y}A{@@}", "{@Y}A", 32);
		row("{@@,@Y}A", "{@@,@Y}A", 0, 32);
		row("{@Y}A{@@}B{@Y}C", "{@Y}A{@@}BC", 32, 56);
		row("{@Y,A,@@,@Y,A}", "{@Y}A{@@}A", 32, 32);
		row("{@Y}", "", 0);
		row("", "", 0);
		bad("A");
		bad("{@Y}a");
		bad("{@B}A");
		bad("{@L}-");
		bad("{@Y}A{@@}B{@@}C");
		bad("{@Y}A}");
		bad("{@Y}A{hazard");
		bad("{@Y}A{^r");
		bad("{@Y}A{");
		bad("{@Y}A{foo}");
		bad("no {sign");
		bad("{@Y}A|{@@}B");
		bad("{@G}A");
		bad("{@YA}");
		bad("{@Y}A,,B{,C}");
		bad("{@Y}@A");
		bad("{@Y} A");
	}

	void signModel()
	{
		QFETCH(QString, code);
		QFETCH(bool, good);
		sign_data sign;
		QCOMPARE(sign.from_code(code.toStdString()), good);
		QFETCH(QString, after);
		QCOMPARE(QString::fromStdString(sign.to_code()), after);
		QTEST(sign.calc_width(0), "front");
		QTEST(sign.calc_width(1), "back");
		for (auto * side : { &sign.front, &sign.back })
			for (const sign_token& t : *side) QVERIFY(lookup_glyph(t.glyph, t.color));

		// What can't be read leaves the sign as it was
		QVERIFY(sign.from_code("{@L}A"));
		QCOMPARE(sign.from_code(code.toStdString()), good);
		QCOMPARE(QString::fromStdString(sign.to_code()), good ? after : QString("{@L}A"));
	}

	void signEdits()										// the results are from before this code was taken out of the sign editor, too
	{
		const char * const code = "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}";
		const struct { const char * name, * code; int side, start, end; char what; parser_glyph_t glyph; char color; const char * after; int start_after, end_after; char color_after; } edits[] = {
			{ "beyond both ends", code, 0, -1, 99, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 5, 'Y' },
			{ "color of the glyph before", code, 0, 1, 1, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 1, 1, 'L' },
			{ "nothing before keeps the color", code, 0, 0, 0, 'M', glyph_Invalid, 'B',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 0, 'B' },
			{ "selection backwards", code, 0, 3, 1, 'M', glyph_Invalid, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 1, 'Y' },
			{ "hazard has no color", code, 1, 3, 3, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "back is shorter", code, 1, 4, 5, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "erase nothing", code, 0, 2, 2, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 2, 2, 'Y' },
			{ "erase", code, 0, 1, 3, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y}-C{@@,@R}18{hazard}", 1, 1, 'Y' },
			{ "erase backwards", code, 0, 3, 1, 'E', glyph_Invalid, 'R',  "{@L}A{@Y}-C{@@,@R}18{hazard}", 1, 1, 'R' },
			{ "erase the back", code, 1, 0, 3, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C", 0, 0, 'Y' },
			{ "insert", code, 0, 1, 1, 'I', glyph_D, 'Y',  "{@L}A{@Y}D{^r}B-C{@@,@R}18{hazard}", 2, 2, 'Y' },
			{ "insert at the end", code, 1, 3, 3, 'I', glyph_leftup, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard,^lu}", 4, 4, 'R' },
			{ "insert in place of a selection", code, 0, 4, 1, 'I', glyph_X, 'R',  "{@L}A{@R}X{@Y}C{@@,@R}18{hazard}", 2, 2, 'R' },
			{ "insert without a color", code, 0, 3, 3, 'I', glyph_critical, 'I',  "{@L}A{@Y,^r}B{critical}-C{@@,@R}18{hazard}", 4, 4, 'I' },
			{ "insert into nothing", "", 1, 0, 0, 'I', glyph_7, 'B',  "{@@,@B}7", 1, 1, 'B' },
			{ "separator", code, 0, 3, 3, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B|-C{@@,@R}18{hazard}", 4, 4, 'Y' },
			{ "separator in place of a selection", code, 0, 3, 4, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B|C{@@,@R}18{hazard}", 4, 4, 'Y' },
			{ "separator at the start", code, 0, 0, 0, 'I', glyph_separator, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 0, 'L' },
			{ "separator at the end", code, 0, 5, 5, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 5, 5, 'Y' },
			{ "separator in place of the end", code, 0, 3, 5, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 5, 'Y' },
			{ "separator of another color", code, 0, 3, 3, 'I', glyph_separator, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "separator between two colors", code, 0, 1, 1, 'I', glyph_separator, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 1, 1, 'L' },
			{ "separator before a hazard", code, 1, 2, 2, 'I', glyph_separator, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 2, 2, 'R' },
			{ "separator between black ones", "{@B}12", 0, 1, 1, 'I', glyph_separator, 'B',  "{@B}12", 1, 1, 'B' },
			{ "two separators", "{@Y}A|B", 0, 2, 2, 'I', glyph_separator, 'Y',  "{@Y}A||B", 3, 3, 'Y' },
		};
		for (const auto& k : edits)
		{
			sign_edit e;
			QVERIFY(e.data.from_code(k.code));
			e.side = k.side;
			e.start = k.start;
			e.end = k.end;
			e.color = parser_color_t(k.color);
			if (k.what == 'M')		e.Moved();
			else if (k.what == 'E')	e.Erase();
			else					e.Insert(k.glyph, parser_color_t(k.color));
			QVERIFY2(e.data.to_code() == k.after && e.side == k.side && e.start == k.start_after && e.end == k.end_after && e.color == k.color_after,
				qPrintable(QString("%1: %2, %3 to %4, %5").arg(k.name, e.data.to_code().c_str()).arg(e.start).arg(e.end).arg(QChar(char(e.color)))));
		}
	}

	void signPicture()
	{
		const string code = "{@L}A{@Y,^r}B-C";
		const QPixmap one = WED_SignPicture(code, 16, 2);
		sign_data sign;
		QVERIFY(sign.from_code(code));
		QCOMPARE(one.size(), QSize(sign.calc_width(0), 32));
		QCOMPARE(one.deviceIndependentSize(), QSizeF(sign.calc_width(0) / 2.0, 16));
		const auto count = [](const QPixmap& p, std::function<bool(const QColor& c)> match)
		{
			const QImage dots = p.toImage();
			int n = 0;
			for (int y = 0; y < dots.height(); ++y) for (int x = 0; x < dots.width(); ++x) n += match(dots.pixelColor(x, y));
			return n;
		};
		const auto yellow = [](const QColor& c) { return c.red() > 150 && c.green() > 120 && c.blue() < 110; };
		const auto black = [](const QColor& c) { return c.red() < 60 && c.green() < 60 && c.blue() < 60; };
		const auto red = [](const QColor& c) { return c.red() > 120 && c.green() < 90 && c.blue() < 90; };
		const auto clear = [](const QColor& c) { return c.alpha() < 255; };
		QVERIFY(count(one, yellow) > 500 && count(one, black) > 500);
		QCOMPARE(count(one, red), 0);
		QCOMPARE(count(one, clear), 0);						// no seams between the glyphs
		QCOMPARE(count(WED_SignPicture(code, 17, 1.5), clear), 0);

		// The border goes round both letters, and not between them
		const QImage two = WED_SignPicture("{@Y}BC", 32, 1).toImage();
		QCOMPARE(two.width(), 56);
		for (int x : { 26, 27, 28, 29 }) QVERIFY(yellow(two.pixelColor(x, 16)));
		QVERIFY(!yellow(two.pixelColor(0, 16)) && !yellow(two.pixelColor(55, 16)));

		// Other sizes keep the shape, and the ratio of the screen is that which was asked for
		for (int height : { 13, 16, 21, 40 })
			for (qreal scale : { 1.0, 1.5, 2.0 })
			{
				const QPixmap p = WED_SignPicture(code, height, scale);
				QCOMPARE(p.height(), qRound(height * scale));
				QCOMPARE(p.width(), qRound(qRound(sign.calc_width(0) * height / 32.0) * scale));		// whole logical pixels, else a view scales it again
				QCOMPARE(p.devicePixelRatio(), scale);
			}

		// The back is behind the front, with a gap
		const QPixmap both = WED_SignPicture(code + "{@@,@R}18", 16, 2), back = WED_SignPicture("{@R}18", 16, 2);
		QVERIFY(count(both, red) > 200 && both.width() > one.width() + back.width());
		const auto dots = [](const QPixmap& p) { return p.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied); };		// what is clear nowhere has another one
		QCOMPARE(dots(both.copy(0, 0, one.width(), 32)), dots(one));
		QCOMPARE(dots(both.copy(both.width() - back.width(), 0, back.width(), 32)), dots(back));
		QCOMPARE(count(both, clear), (both.width() - one.width() - back.width()) * 32);

		// All that can be on a sign has a picture of its own
		QSet<QByteArray> seen;
		int all = 0;
		for (int g = glyph_A; g <= glyph_r3; ++g)
			for (parser_color_t c : { sign_color_yellow, sign_color_red, sign_color_location, sign_color_black, sign_color_independent })
			{
				if (!parser_is_color_legal(parser_glyph_t(g), c) || g == glyph_separator) continue;		// a separator can't be alone
				const string name = parser_name_for_glyph(parser_glyph_t(g));
				const QImage dots = WED_SignPicture(c == sign_color_independent ? "{" + name + "}" : string("{@") + char(c) + "," + name + "}", 32, 1).toImage().convertToFormat(QImage::Format_RGB32);
				QVERIFY2(!dots.isNull(), name.c_str());
				seen << QByteArray(reinterpret_cast<const char *>(dots.constBits()), dots.sizeInBytes());
				++all;
			}
		QCOMPARE(seen.size(), all);

		for (const char * none : { "no {sign", "", "{@Y}", "{@B}A" }) QVERIFY2(WED_SignPicture(none, 16, 2).isNull(), none);
	}

	void signsInTheTable()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R}09-27{@@,@Y}B", "point.latitude": 42.011, "point.longitude": -71.001}},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "not a sign", "point.latitude": 42.012, "point.longitude": -71.001}}])"), string());
		SelectThings(doc, { "{@R}09-27{@@,@Y}B", "not a sign" });
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const QModelIndex good = t.Find("Name", column("{@R}09-27{@@,@Y}B")), bad = t.Find("Name", column("not a sign"));
		QVERIFY(!good.data().isValid());
		QCOMPARE(good.data(Qt::EditRole).toString(), QString("{@R}09-27{@@,@Y}B"));
		QVERIFY(good.data(Qt::ToolTipRole).toString().contains("09-27"));
		QCOMPARE(good.data(Qt::AccessibleTextRole).toString(), QString("{@R}09-27{@@,@Y}B"));		// for a screen reader
		QCOMPARE(bad.data().toString(), QString("not a sign"));
		QVERIFY(!bad.data(Qt::DecorationRole).isValid());

		const QPixmap picture = good.data(Qt::DecorationRole).value<QPixmap>();
		QCOMPARE(picture.height(), qRound(t.table->fontMetrics().height() * t.table->devicePixelRatioF()));
		QVERIFY(picture.deviceIndependentSize().height() < t.table->rowHeight(good.row()));

		// The table draws it dot for dot, also in the marked cell
		if (t.table->devicePixelRatioF() == qRound(t.table->devicePixelRatioF()))
			for (const QModelIndex& current : { bad, good })
			{
				t.table->setCurrentIndex(current);
				const QImage cell = t.table->viewport()->grab(t.table->visualRect(good)).toImage().convertToFormat(QImage::Format_RGB32);
				const QImage front = picture.copy(0, 0, 40, picture.height()).toImage().convertToFormat(QImage::Format_RGB32);
				bool found = false;
				for (int y = 0; y <= cell.height() - front.height() && !found; ++y)
					for (int x = 0; x < 20 && !found; ++x) found = cell.copy(x, y, front.width(), front.height()) == front;
				QVERIFY(found);
			}
	}

	void signEditor()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		SelectThings(doc, { "{@Y}C", "{@R,no-entry}ILS", "not a sign" });
		WED_Thing * yellow = doc.Find("{@Y}C"), * red = doc.Find("{@R,no-entry}ILS"), * broken = doc.Find("not a sign");
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const auto open = [&](WED_Thing * thing) { return t.Pops([&] { t.Cell("Name", column(thing)); }); };
		const auto stored = [](WED_Thing * thing) { return CellOf(thing, "Name").val.string_val; };
		const auto code = [&] { return t.Sign() ? t.Sign()->GetCode() : string("closed"); };
		const QStringList none, step("Change Name");
		const Qt::KeyboardModifiers alt = Qt::AltModifier, shift = Qt::ShiftModifier, ctrl = Qt::ControlModifier;

		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(t.Sign()));
			QCOMPARE(t.Popup()->geometry(), t.table->visualRect(t.Find("Name", column(yellow))));
			t.TypeSign("a");										// at the end, in the color of what is there
			t.TypeSign("b");
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_R, alt);								// only the color
			QCOMPARE(code(), string("{@Y}CAB"));
			t.TypeSign("3");
			QCOMPARE(code(), string("{@Y}CAB{@R}3"));
			t.ListKey(Qt::Key_Left, alt);
			t.ListKey(Qt::Key_Down, alt);
			t.ListKey(Qt::Key_9, Qt::KeypadModifier);
			QCOMPARE(code(), string("{@Y}CAB{@R}3{^l,^d,^ru}"));
			t.ListKey(Qt::Key_Left);
			t.ListKey(Qt::Key_Left, shift);
			t.ListKey(Qt::Key_Left, shift);
			t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@Y}CAB{@R}3{^ru}"));
			t.ListKey(Qt::Key_Delete);
			t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_L, alt);
			t.TypeSign("-");										// there is no such hyphen
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_Down);								// the back
			t.ListKey(Qt::Key_Y, alt);
			t.TypeSign("x y");
			QCOMPARE(code(), string("{@Y}CAB{@@}X_Y"));
			t.ListKey(Qt::Key_Up);
			t.TypeSign("z");
			QCOMPARE(code(), string("{@Y}CABZ{@@}X_Y"));
			// Ctrl and Alt together are AltGr: they type what the key has there, and nothing else. Ctrl alone types nothing.
			t.ListKey(Qt::Key_R, ctrl | alt);
			t.ListKey(Qt::Key_Left, ctrl | alt);
			t.ListKey(Qt::Key_V, ctrl);
			QTest::sendKeyEvent(QTest::Press, t.List()->windowHandle(), Qt::Key_A, QString("\x01"), ctrl);
			t.TypeSign("w");
			QCOMPARE(code(), string("{@Y}CABZW{@@}X_Y"));
			QCOMPARE(stored(yellow), string("{@Y}C"));				// nothing is written yet
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(yellow), string("{@Y}CABZW{@@}X_Y"));
		if (!APL)													// where AltGr is that
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(open(yellow));
				t.ListKey(Qt::Key_Left);
				QTest::sendKeyEvent(QTest::Click, t.List()->windowHandle(), Qt::Key_Bar, QString("|"), ctrl | alt);
				QCOMPARE(code(), string("{@Y}CABZ|W{@@}X_Y"));
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed());
			}), none);

		// The keys that it uses do nothing else, not even as a shortcut. The others can.
		{
			QVERIFY(open(yellow));
			const auto takes = [&](int key, Qt::KeyboardModifiers m, const char * text = "")
			{
				QKeyEvent e(QEvent::ShortcutOverride, key, m, text);
				e.ignore();
				QCoreApplication::sendEvent(t.Sign(), &e);
				return e.isAccepted();
			};
			for (int key : { Qt::Key_R, Qt::Key_L, Qt::Key_Y, Qt::Key_B, Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down }) QVERIFY(takes(key, alt));
			for (int key : { Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down, Qt::Key_Backspace, Qt::Key_Delete }) QVERIFY(takes(key, Qt::NoModifier));
			QVERIFY(takes(Qt::Key_A, Qt::NoModifier, "a") && takes(Qt::Key_Escape, Qt::NoModifier));
			QCOMPARE(takes(Qt::Key_F, alt, "f"), bool(APL));		// Option types what the key has there
			QVERIFY(!takes(Qt::Key_R, ctrl) && !takes(Qt::Key_R, ctrl | alt) && !takes(Qt::Key_F5, Qt::NoModifier));
			QCOMPARE(code(), stored(yellow));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}

		// With the mouse: a glyph of the palette in place of a selection, then twice quickly
		doc.d->GetUndoMgr()->Undo();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			t.TypeSign("ab");
			const auto fields = [&](int side)
			{
				vector<QWidget *> all;
				for (QWidget * w : t.Sign()->findChildren<QWidget *>()) if (w->cursor().shape() == Qt::IBeamCursor) all.push_back(w);
				std::sort(all.begin(), all.end(), [](QWidget * a, QWidget * b) { return a->y() < b->y(); });
				return all.size() == 2 ? all[side] : nullptr;
			};
			QVERIFY(fields(0) && fields(1));
			QWindow * popup = t.List()->windowHandle();
			const auto at = [&](QWidget * w, const QPoint& p) { return w->mapTo(t.List(), p); };
			const QPoint begin = at(fields(0), QPoint(3, 20)), end = at(fields(0), QPoint(fields(0)->width() - 5, 20));
			QTest::mousePress(popup, Qt::LeftButton, Qt::NoModifier, begin);
			QTest::mouseMove(popup, begin + QPoint(50, 0));
			QTest::mouseMove(popup, end);
			QTest::mouseRelease(popup, Qt::LeftButton, Qt::NoModifier, end);
			// Without the left button the selection stays
			QTest::mousePress(popup, Qt::RightButton, Qt::NoModifier, end);
			QTest::mouseMove(popup, begin);
			QTest::mouseRelease(popup, Qt::RightButton, Qt::NoModifier, begin);
			const auto glyph = [&](const char * name, int nth)
			{
				QListWidget * list = t.Sign()->findChild<QListWidget *>();
				for (int n = 0; n < list->count(); ++n)
					if (list->item(n)->toolTip() == name && nth-- == 0) return at(list->viewport(), list->visualItemRect(list->item(n)).center());
				return QPoint();
			};
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("7", 1));
			QCOMPARE(code(), string("{@R}7"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("critical", 0));
			t.TypeSign("a");										// that one has no color, so the red one stays
			QCOMPARE(code(), string("{@R}7{critical}A"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(fields(1), QPoint(50, 20)));
			QTest::mouseDClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("B", 0));
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(t.Sign(), QPoint(2, 2)));	// beside the parts
			for (QToolButton * b : t.Sign()->findChildren<QToolButton *>()) if (b->text() == "Black") QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(b, b->rect().center()));
			t.TypeSign("a5");										// there is no black A
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB{@B}5"));
			// One that is wider than its field: what is seen is the end, where the caret is
			t.TypeSign("0123456789012345678901234567890123456789");
			t.ListKey(Qt::Key_Left);
			QVERIFY(t.List()->grab().width() > 0);
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(fields(1), QPoint(fields(1)->width() - 5, 20)));
			for (int n = 0; n < 39; ++n) t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB{@B}50"));
			t.ListKey(Qt::Key_Backspace);
			QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(yellow), string("{@R}7{critical}A{@@,@Y}BB{@B}5"));
		doc.d->GetUndoMgr()->Undo();

		// A letter opens it too, and is typed. Return and F2 only open it.
		for (int key : { int(Qt::Key_D), int(APL ? Qt::Key_Return : Qt::Key_F2) })
			QCOMPARE(NewSteps(doc, [&]
			{
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Name", column(yellow)));
				QVERIFY(t.HasFocus());
				QVERIFY(t.Pops([&] { t.Key(key); }));
				QCOMPARE(code(), string(key == Qt::Key_D ? "{@Y}CD" : "{@Y}C"));
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed() && t.HasFocus());
			}), none);

		// A change from outside doesn't take what is typed
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			t.TypeSign("a");
			emit t.model->dataChanged(t.Find("Name", column(yellow)), t.Find("Name", column(yellow)));
			QCOMPARE(code(), string("{@Y}CA"));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// What can't be read is a text
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Name", column(broken));
			QVERIFY(t.Editor() && !t.Popup());
			QCOMPARE(t.Editor()->text(), QString("not a sign"));
			t.Type("{@B}5");
			t.Key(Qt::Key_Return);
			QTRY_VERIFY(!t.Editor());
			QVERIFY(open(broken));									// and now a sign
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(broken), string("{@B}5"));
		QCOMPARE(stored(red), string("{@R,no-entry}ILS"));
	}

	void signEnds_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<bool>("typed");
		QTest::addColumn<QString>("changes");					// "", "one" or "all"
		const std::pair<const char *, const char *> ends[] = { { "Return", "one" }, { "Enter", "one" }, { "Escape", "" }, { "Tab", "one" }, { "Shift+Tab", "one" }, { "outside", "one" }, { "F4", "one" }, { "end, save", "one" },
			{ "end, drop", "" }, { "Ctrl+Return", "all" }, { "Alt+Return", "all" }, { "Ctrl+Alt+Return", "one" }, { "Ctrl+Tab", "all" }, { "Alt+Tab", "one" } };
		for (auto& [by, changes] : ends)
		{
			QTest::addRow("%s", by) << by << true << changes;
			QTest::addRow("%s, and back", by) << by << false << (QString(changes) == "all" && QString(by).endsWith("Return") ? "all" : "");
		}
	}
	void signEnds()											// how the edit of a sign ends, and who gets it. The code is one that to_code writes in another way.
	{
		QFETCH(QString, by);
		QFETCH(bool, typed);
		QFETCH(QString, changes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		SelectThings(doc, { "{@Y}C", "{@R,no-entry}ILS" });
		WED_Thing * sign = doc.Find("{@R,no-entry}ILS"), * other = doc.Find("{@Y}C");
		PropertyTable t(doc, QSize(600, 500));
		SHOW(t);
		const auto stored = [](WED_Thing * thing) { return CellOf(thing, "Name").val.string_val; };
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Name", t.model->Find(sign->GetID(), "Name").column()); }));
			t.TypeSign("5");
			if (!typed) t.ListKey(Qt::Key_Backspace);
			Qt::KeyboardModifiers m;
			if (by.contains("Ctrl")) m |= Qt::ControlModifier;
			if (by.contains("Alt")) m |= Qt::AltModifier;
			if (by.contains("Shift")) m |= Qt::ShiftModifier;
			if (by.startsWith("end"))	QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
			else if (by == "outside")	QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			else t.ListKey(by.endsWith("Return") ? Qt::Key_Return : by == "Enter" ? Qt::Key_Enter : by == "Shift+Tab" ? Qt::Key_Backtab : by.endsWith("Tab") ? Qt::Key_Tab : by == "F4" ? Qt::Key_F4 : Qt::Key_Escape, m);
			QTest::qWait(50);
			if (by.endsWith("Tab")) WED_EndCellEdit(t.table, false);		// the next one
			QVERIFY(t.IsClosed());
		}), changes.isEmpty() ? QStringList() : QStringList("Change Name"));
		const string now = typed && !changes.isEmpty() ? "{no-entry,@R}ILS5" : "{@R,no-entry}ILS";
		QCOMPARE(stored(sign), now);
		QCOMPARE(stored(other), changes == "all" ? now : string("{@Y}C"));
	}

	void signPalette()										// all glyphs once, sorted by color, in full rows
	{
		QWidget parent;
		WED_SignWidget sign(&parent);
		parent.show();
		sign.show();
		QListWidget * list = sign.findChild<QListWidget *>();
		QVERIFY(list);
		QSet<QPair<int, int>> seen;
		for (int n = 0; n < list->count(); ++n) seen << qMakePair(list->item(n)->data(Qt::UserRole).toInt(), list->item(n)->data(Qt::UserRole + 1).toInt());
		int legal = 0;
		for (int g = glyph_A; g <= glyph_r3; ++g)
			for (parser_color_t c : { sign_color_yellow, sign_color_red, sign_color_location, sign_color_black, sign_color_independent }) legal += parser_is_color_legal(parser_glyph_t(g), c);
		QCOMPARE(list->count(), legal);
		QCOMPARE(int(seen.size()), legal);

		QMap<int, int> right;								// of each row
		for (int n = 0; n < list->count(); ++n)
		{
			const QRect cell = list->visualItemRect(list->item(n));
			QVERIFY(list->viewport()->rect().contains(cell));
			right[cell.top()] = max(right.value(cell.top()), cell.right());
		}
		QCOMPARE(int(right.size()), 9);
		for (int edge : right) QCOMPARE(edge, right.first());

		// A code that can't be read changes nothing. Half of the edits of the old editor write a sign that reads as before.
		QVERIFY(sign.SetCode("{@Y}A{@Y}B") && !sign.IsChanged());
		QVERIFY(!sign.SetCode("no {sign"));
		QCOMPARE(sign.GetCode(), string("{@Y}A{@Y}B"));
		QTest::keyClick(&sign, Qt::Key_Backspace);
		QVERIFY(sign.IsChanged());
		QCOMPARE(sign.GetCode(), string("{@Y}A"));
		QTest::keyClick(&sign, 'b');
		QVERIFY(!sign.IsChanged());
		QCOMPARE(sign.GetCode(), string("{@Y}A{@Y}B"));
	}

	void lines()
	{
		QVERIFY(WED_LinePicture({}, 20, 1).isNull() && WED_LinePicture({ 0 }, 20, 1).isNull() && WED_LinePicture({ -1 }, 20, 1).isNull());
		for (int line = line_SolidYellow; line <= line_BoundaryEdge; ++line)
			if (ENUM_Domain(line) == LinearFeature) QVERIFY2(!WED_LinePicture({ line }, 20, 1).isNull(), ENUM_Name(line));
		const QPixmap one = WED_LinePicture({ 0, line_SolidYellow }, 20, 2), two = WED_LinePicture({ line_SolidYellow, line_BrokenYellow }, 20, 2);
		QCOMPARE(one.size(), QSize(40, 40));
		QCOMPARE(one.deviceIndependentSize(), QSizeF(20, 20));
		QVERIFY(two.height() == 40 && two.width() > 80);
		QCOMPARE(two.copy(0, 0, 40, 40).toImage(), one.toImage());
		QVERIFY(two.copy(two.width() - 40, 0, 40, 40).toImage() != one.toImage());

		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "Taxi", "Mixed", "Marked", "Line" });
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const int taxi = column("Taxi"), mixed = column("Mixed"), marked = column("Marked"), line = column("Line");
		const char * const name = "Line Attributes";
		const QStringList none, step("Change Line Attributes");
		const auto width = [&](int c) { return t.Find(name, c).data(Qt::DecorationRole).value<QPixmap>().deviceIndependentSize().width(); };
		const auto line_of = [&](const char * thing) { return CellOf(doc.Find(thing), name).val.set_val; };

		QCOMPARE(t.Find(name, taxi).data().toString(), QString("None"));
		QVERIFY(!t.Find(name, taxi).data(Qt::DecorationRole).isValid());
		QVERIFY(t.Find("= Airport Line", line).data().toString().isEmpty() && !t.Find("= Airport Line", line).data(Qt::DecorationRole).isValid());
		for (int c : { mixed, marked })
		{
			QVERIFY(!t.Find(name, c).data().isValid() && width(c) > 0);
			QVERIFY(t.Find(name, c).data(Qt::ToolTipRole).toString().contains("Solid Yellow"));
			QVERIFY(t.Find(name, c).data(Qt::AccessibleTextRole).toString().contains("Solid Yellow"));
			QVERIFY(t.Find(name, c).data(Qt::DecorationRole).value<QPixmap>().deviceIndependentSize().height() < t.table->rowHeight(0));
		}
		QVERIFY(width(mixed) > 2 * width(marked));

		// The marked cell shows them in their own colours. Qt would tint them.
		t.table->setCurrentIndex(t.Find(name, marked));
		{
			const QPixmap picture = t.Find(name, marked).data(Qt::DecorationRole).value<QPixmap>();
			const QColor middle = picture.toImage().pixelColor(picture.width() / 2, picture.height() / 2);
			const QImage cell = t.table->viewport()->grab(t.table->visualRect(t.Find(name, marked))).toImage();
			int found = 0;
			for (int x = 0; x < cell.width(); ++x) found += cell.pixelColor(x, cell.height() / 2) == middle;
			QVERIFY(found && middle.red() > middle.blue() + 50);
		}

		// Several lines, or one on only some sides: none of them is the chosen one, and a look changes nothing. A double click takes none by accident.
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (int c : { mixed, marked })
			for (bool twice : { false, true })
				QCOMPARE(NewSteps(doc, [&]
				{
					QVERIFY(t.Lists([&]
					{
						if (twice)	t.DoubleClick(name, c);
						else		t.Cell(name, c);
					}));
					QCOMPARE(t.Box()->currentIndex(), -1);
					QCOMPARE(t.Box()->placeholderText(), QString(c == mixed ? "Solid Yellow, Broken Yellow" : "Solid Yellow"));
					QCOMPARE(t.Box()->geometry(), t.table->visualRect(t.Find(name, c)));
					QCOMPARE(t.Box()->itemText(0), QString("None"));
					QVERIFY(t.Box()->itemIcon(0).isNull() && !t.Box()->itemIcon(1).isNull());
					t.ListKey(Qt::Key_Escape);
					QVERIFY(t.IsClosed());
				}), none);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// The line that some sides have already goes to all
		for (int c : { mixed, marked })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.Lists([&] { t.Cell(name, c); }));
				t.Pick(t.Box()->findText("Solid Yellow"));
				QVERIFY(t.IsClosed());
			}), step);
			QCOMPARE(line_of(c == mixed ? "Mixed" : "Marked"), set<int>({ line_SolidYellow }));
		}
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell(name, mixed); }));
			QCOMPARE(t.Box()->currentText(), QString("Solid Yellow"));
			t.Pick(0);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(t.Find(name, mixed).data().toString(), QString("None"));
	}

	void listEdits_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QStringList>("things");					// the edited one first. Both have the property, with other values.
		QTest::addColumn<QString>("by");
		QTest::addColumn<QString>("changes");					// "", "one", or "all"
		const std::pair<const char *, std::pair<const char *, QStringList>> kinds[] = { { "choice", { "Surface", { "09/27", "Lined" } } }, { "road", { "Type", { "Lane", "Road" } } },
			{ "line", { "Line Attributes", { "Lined", "Marked" } } } };
		const std::pair<const char *, const char *> ends[] = {
			{ "Return", "" }, { "Escape", "" }, { "outside", "" }, { "end, save", "" }, { "end, drop", "" }, { "Down, end, save", "" }, { "Down, Escape", "" },
			{ "Down, Return", "one" }, { "Down, Ctrl+Return", "all" }, { "Down, Alt+Return", "all" }, { "Ctrl+Return", "all" },
			{ "mouse", "one" }, { "Ctrl+mouse", "all" }, { "Alt+mouse", "all" }, { "opened with Ctrl, mouse", "one" }, { "mouse, end, drop", "" }, { "mouse, end, save", "one" },
			{ "no list, Return", "" }, { "no list, end, save", "" }, { "no list, Down, end, save", "one" }, { "no list, Down, end, drop", "" }, { "no list, Down, Return", "one" },
			{ "no list, Down, Ctrl+Return", "all" }, { "no list, Down, Ctrl+Tab", "all" }, { "no list, Ctrl+Return", "all" },
			{ "no list, Ctrl+Tab", "" }, { "no list, Down, held Ctrl+Tab", "all" }, { "no list, Down, held Ctrl+Return", "all" }, { "no list, no choice, Ctrl+Return", "" },
			{ "Ctrl+Tab", "" }, { "held Ctrl+Tab", "" }, { "Down, held Ctrl+Return", "all" },
			{ "Alt+Tab", "" }, { "Down, Alt+Tab", "" }, { "Down, Alt+Shift+Tab", "" }, { "Down, held Alt+Tab", "" }, { "no list, Alt+Tab", "" }, { "no list, Down, Alt+Tab", "one" },
			{ "Alt+Down", "" }, { "Down, Alt+Down", "" }, { "F4", "" }, { "Down, F4", "" }, { "Down, Ctrl+F4", "" }, { "Down, Alt+Up, Alt+Down", "" },
			{ "Down, Ctrl+Space, Escape", "" }, { "Down, Alt+Space, Escape", "" }, { "Down, repeated Ctrl+Return, Escape", "" },
			{ "no list, Alt+Up, end, save", "one" }, { "no list, Ctrl+Down, end, save", "" }, { "no list, Ctrl+Space, end, save", "" },
			{ "keyboard goes", "" }, { "Down, keyboard goes", "" } };
		for (auto& [kind, what] : kinds)
			for (auto& [by, changes] : ends) QTest::addRow("%s, %s", kind, by) << what.first << what.second << by << changes;
	}
	void listEdits()										// how the edit of a choice ends
	{
		QFETCH(QString, name);
		QFETCH(QStringList, things);
		QFETCH(QString, by);
		QFETCH(QString, changes);
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, things);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		const string prop = name.toStdString();
		WED_Thing * thing = doc.Find(things[0].toStdString()), * other = doc.Find(things[1].toStdString());
		const auto at = [&] { return t.model->Find(thing->GetID(), prop); };
		const auto value = [&](WED_Thing * of) { return CellOf(of, prop).val; };
		const PropertyVal_t first = value(thing), other_first = value(other);
		QVERIFY(!WED_SameValue(first, other_first));
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const Qt::KeyboardModifiers m = by.contains("Ctrl+") ? Qt::ControlModifier : by.contains("Alt+Shift+") ? Qt::AltModifier | Qt::ShiftModifier : by.contains("Alt+") ? Qt::AltModifier : Qt::NoModifier;
		int row = -1, picked = -1;
		QCOMPARE(NewSteps(doc, [&]
		{
			const bool list = !by.startsWith("no list");
			if (list)	QVERIFY(t.Lists([&] { t.Cell(prop, at().column(), by.startsWith("opened with Ctrl") ? Qt::ControlModifier : Qt::NoModifier); }));
			else
			{
				t.table->setFocus();
				t.table->setCurrentIndex(at());
				QVERIFY(t.HasFocus());
				t.table->edit(at());							// as Tab does it
				QVERIFY(t.Box() && t.Box()->hasFocus() && !t.List());
			}
			row = t.Box()->currentIndex();
			QVERIFY(row >= 0);
			const bool down = by.startsWith("Down") || by.startsWith("no list, Down");		// Alt+Down closes the list
			const int to = down || by.contains("mouse") ? (row + 1) % t.Box()->count() : row;
			if (down)
			{
				const int key = to ? Qt::Key_Down : Qt::Key_Home;
				if (list)	t.ListKey(key);
				else		t.Key(key);
			}
			picked = t.Box()->itemData(to).toInt();
			if (by.contains("mouse")) t.Pick(to, m);
			// Keys whose Ctrl or Alt means something else. None of them ends the edit.
			if (by.contains("Alt+Up"))
			{
				if (row == 0 && !list) t.Key(Qt::Key_Down);			// it has to go somewhere
				if (list)	t.ListKey(Qt::Key_Up, Qt::AltModifier);
				else		t.Key(Qt::Key_Up, Qt::AltModifier);
				if (row == 0 && !list) t.Key(Qt::Key_Down);
				picked = t.Box()->currentData().toInt();
			}
			if (by.contains("Space"))
			{
				if (list)	t.ListKey(Qt::Key_Space, m);
				else		t.Key(Qt::Key_Space, m);
			}
			if (by.contains("Ctrl+Down")) t.Key(Qt::Key_Down, m);
			if (by.contains("repeated"))
				for (int n = 0; n < 3; ++n)
				{
					QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(t.List()->windowHandle(), QEvent::KeyPress, Qt::Key_Return, m, "\r", true);
					QVERIFY(t.List());
				}
			if (list && !by.contains("mouse")) QVERIFY(t.List());
			if (by.endsWith("keyboard goes"))							// to another program, and comes back
			{
				for (QWindow * to : { static_cast<QWindow *>(nullptr), t.window.windowHandle() })
				{
					QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
					QTest::qWait(50);
					QVERIFY(!t.List() && !t.Box());
				}
			}
			else if (by.contains("end,"))
			{
				QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
				QVERIFY(!WED_GetCellEditor(t.table) && !t.List() && t.HasFocus());		// at once
				QCOMPARE(WED_SameValue(value(thing), first), changes.isEmpty());
			}
			else if (by == "outside")		QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			else if (!by.contains("mouse"))
			{
				const int key = by.endsWith("Return") ? Qt::Key_Return : by.endsWith("Shift+Tab") ? Qt::Key_Backtab : by.endsWith("Tab") ? Qt::Key_Tab : by.endsWith("Down") ? Qt::Key_Down : by.endsWith("F4") ? Qt::Key_F4 : Qt::Key_Escape;
				if (by.contains("no choice"))					// it is gone before Qt saves
				{
					qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyPress, Qt::Key(key), m);
					t.Box()->setCurrentIndex(-1);
					qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key(key), m);
				}
				else if (list)	t.ListKey(key, key == Qt::Key_Escape ? Qt::NoModifier : m);
				else			t.Key(key, key == Qt::Key_Escape ? Qt::NoModifier : m);
				for (int n = 0; by.contains("held") && n < 5; ++n)
				{
					QWindow * to = t.List() ? t.List()->windowHandle() : t.window.windowHandle();
					QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(to, QEvent::KeyPress, key, m, key == Qt::Key_Tab ? "\t" : "\r", true);
					QTest::qWait(10);
				}
			}
			if (by.endsWith("Tab") && !changes.isEmpty()) QTRY_VERIFY(!WED_SameValue(value(thing), first));
			if (by.endsWith("Tab") && by.contains("Alt+"))			// a key of the system: the edit is over. Its repeats only go on in the table.
			{
				QVERIFY(!t.List());
				QTest::qWait(50);
				QVERIFY(!t.Box() && (by.contains("held") || t.table->currentIndex() == at()));
			}
			else if (by.endsWith("Tab")) WED_EndCellEdit(t.table, false);
			QVERIFY(t.IsClosed());
			QTest::qWait(50);
			QVERIFY(t.IsClosed());								// and stays so, also if the key comes to the table afterwards
		}), changes.isEmpty() ? QStringList() : QStringList("Change " + name));
		if (changes.isEmpty())
		{
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			return;
		}
		PropertyVal_t wanted(first);
		wanted.int_val = picked;
		if (first.prop_kind == prop_EnumSet) wanted.set_val = { picked };
		QVERIFY(WED_SameValue(value(thing), wanted));
		QVERIFY(WED_SameValue(value(other), changes == "all" ? wanted : other_first));
		if (!by.endsWith("Tab")) QVERIFY(t.Current() == prop && t.HasFocus());
	}

	void	WithSets(Doc& doc)
	{
		doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Other zone", "excluzions.exclusion": ["Facades"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.02}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Other ramp", "ramp_start.traffic": ["Helicopters"], "point.latitude": 42.005, "point.longitude": -71.001}}])"), string());
	}
	#define SETS(doc)	do { WithSets(doc); if (QTest::currentTestFailed()) return; } while (0)

	void severalChoices()
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const string name = "Exclusions";
		const QStringList none, step("Change Exclusions"), first("Objects");
		const auto text = [&] { return t.Find(name).data().toString(); };
		const auto key = [&](QEvent::Type type, int code, const char * typed) { QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, type, code, Qt::NoModifier, typed); };

		// Each way in opens it, ticks nothing, and the key that did it does nothing more while it is held. The first row is the current one.
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (const char * in : { "click", "double click", "F2", "letter", "Space", "Tab", "input method" })
		{
			const QString how = in;
			QCOMPARE(NewSteps(doc, [&]
			{
				t.At(name);
				t.table->setFocus();
				t.table->setCurrentIndex(how == "Tab" ? t.model->index(t.Find(name).row() - 1, 0) : t.Find(name));
				QVERIFY(t.HasFocus());
				const int code = how == "F2" ? (APL ? Qt::Key_Return : Qt::Key_F2) : how == "Space" ? Qt::Key_Space : Qt::Key_D;
				const char * typed = how == "Space" ? " " : how == "letter" ? "d" : APL ? "\r" : "";
				const bool is_key = how == "F2" || how == "Space" || how == "letter";
				QVERIFY2(t.Pops([&]
				{
					if (how == "click")					t.Cell(name);
					else if (how == "double click")		t.DoubleClick(name);
					else if (how == "Tab")				t.table->setCurrentIndex(t.Find(name)), t.table->edit(t.Find(name));		// as Qt does it for Tab
					else if (how == "input method")		t.Compose("", "d");
					else								key(QEvent::KeyPress, code, typed);
				}), in);
				if (is_key) t.HeldKey(code, Qt::NoModifier, typed);
				if (is_key) t.HeldKey(Qt::Key_Return, Qt::ControlModifier, "\r");		// opens it on the Mac
				QVERIFY2(t.Pops([] { }), in);
				if (is_key) key(QEvent::KeyRelease, code, typed);
				QCOMPARE(t.Ticked(), first);
				if (how != "letter") QCOMPARE(t.Ticks()->currentRow(), 0);
				QCOMPARE(t.Popup()->geometry(), t.table->visualRect(t.Find(name)));
				QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(t.Ticks()));
				t.ListKey(Qt::Key_Escape);
				QVERIFY2(t.IsClosed() && t.HasFocus(), in);
				QCOMPARE(t.Current(), name);
			}), none);
			if (QTest::currentTestFailed()) return;
		}
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// All choices are there. Ticks with the mouse, on the box and beside it, and with keys: one step, when it closes
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			PropertyDict_t all;
			WED_PropertyChoices(doc.Find("Zone"), CellOf(doc.Find("Zone"), name), all);
			QCOMPARE(t.Ticks()->count(), int(all.size()));
			t.Tick("Facades");
			t.Tick("Forests", true);
			QCOMPARE(t.Ticked(), QStringList({ "Objects", "Facades", "Forests" }));
			t.Ticks()->setCurrentItem(t.TickItem("Objects"));
			t.ListKey(Qt::Key_Space);
			t.HeldKey(Qt::Key_Space, Qt::NoModifier, " ");
			QCOMPARE(t.Ticked(), QStringList({ "Facades", "Forests" }));
			t.ListKey(Qt::Key_Down);
			t.ListKey(Qt::Key_Space);
			QCOMPARE(t.Ticked(), QStringList("Forests"));
			t.Tick("Lines");
			QCOMPARE(text(), QString("Objects"));					// nothing is written yet
			QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(text(), QString("Forests, Lines"));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// Two quick clicks are two ticks, and one that ends elsewhere is none
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			QTest::mouseDClick(t.List()->windowHandle(), Qt::LeftButton, Qt::NoModifier, t.TickAt("Facades", false));
			QCOMPARE(t.Ticked(), first);
			QTest::mousePress(t.List()->windowHandle(), Qt::LeftButton, Qt::NoModifier, t.TickAt("Facades", false));
			QTest::mouseRelease(t.List()->windowHandle(), Qt::LeftButton, Qt::NoModifier, t.TickAt("Objects", false));
			QTest::mouseClick(t.List()->windowHandle(), Qt::RightButton, Qt::NoModifier, t.TickAt("Facades", false));
			QCOMPARE(t.Ticked(), first);
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), none);

		// A change from outside, as the document redraws the table: the ticks stay
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			t.Tick("Facades");
			emit t.model->dataChanged(t.Find(name), t.Find(name));
			QCOMPARE(t.Ticked(), QStringList({ "Objects", "Facades" }));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// None at all. A ramp must have one, and refuses that as it always has.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			t.Tick("Objects");
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(text(), QString("None"));
		SelectThings(doc, { "Ramp" });
		t.model->Fill();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Equipment Type"); }));
			t.Tick("Props");
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), none);
		QCOMPARE(t.Find("Equipment Type").data().toString(), QString("Props"));

		// The table goes while it is open
		QVERIFY(t.Pops([&] { t.Cell("Equipment Type"); }));
	}

	void setEdits_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QStringList>("things");				// the edited one first, with "had". The other one has another value.
		QTest::addColumn<QString>("tick");
		QTest::addColumn<QString>("by");
		QTest::addColumn<QString>("changes");					// "", "one", or "all"
		const std::pair<const char *, const char *> ends[] = {
			{ "Return", "" }, { "Enter", "" }, { "Escape", "" }, { "Tab", "" }, { "Shift+Tab", "" }, { "outside", "" }, { "Ctrl+outside", "" }, { "cell", "" }, { "Ctrl+cell", "" }, { "other cell", "" },
			{ "F4", "" }, { "Alt+Down", "" }, { "keyboard goes", "" }, { "Alt, keyboard goes", "" }, { "end, save", "" }, { "end, drop", "" }, { "filled again", "" },
			{ "Ctrl+Return", "all" }, { "Alt+Return", "all" }, { "Ctrl+Alt+Return", "" }, { "Ctrl+Tab", "" }, { "Ctrl+Shift+Tab", "" }, { "Alt+Tab", "" }, { "held Alt+Tab", "" }, { "held Ctrl+Return", "all" }, { "held Ctrl+Tab", "" },
			{ "tick, Return", "one" }, { "tick, Enter", "one" }, { "tick, Escape", "" }, { "tick, Tab", "one" }, { "tick, Shift+Tab", "one" }, { "tick, outside", "one" }, { "tick, Ctrl+outside", "one" },
			{ "tick, Alt+outside", "one" }, { "tick, cell", "one" }, { "tick, Ctrl+cell", "one" }, { "tick, other cell", "one" },
			{ "tick, F4", "one" }, { "tick, Ctrl+F4", "one" }, { "tick, Alt+Down", "one" }, { "tick, keyboard goes", "one" }, { "tick, Ctrl, keyboard goes", "one" }, { "tick, Alt, keyboard goes", "one" },
			{ "tick, end, save", "one" }, { "tick, end, drop", "" }, { "tick, outside, end, drop", "" }, { "tick, Ctrl+outside, end, save", "one" }, { "tick, filled again", "" },
			{ "tick, Ctrl+Return", "all" }, { "tick, Alt+Return", "all" }, { "tick, Ctrl+Alt+Return", "one" }, { "tick, Ctrl+Tab", "all" }, { "tick, Ctrl+Shift+Tab", "all" }, { "tick, Alt+Tab", "one" }, { "tick, Alt+Shift+Tab", "one" }, { "tick, held Alt+Tab", "one" },
			{ "tick, Ctrl+Alt+Tab", "one" }, { "tick, held Ctrl+Return", "all" }, { "tick, held Return", "one" }, { "tick, held Ctrl+Tab", "all" }, { "tick, Ctrl+Return, then Return", "all" },
			{ "tick, Return, then Ctrl+Return", "one" }, { "tick with Ctrl, Return", "one" }, { "tick twice, Return", "" }, { "tick twice, outside", "" }, { "tick twice, Ctrl+Tab", "" } };
		for (auto& [by, changes] : ends) QTest::addRow("zone, %s", by) << "Exclusions" << QStringList({ "Zone", "Other zone" }) << "Forests" << by << changes;
		for (auto& [by, changes] : ends)						// stored in another way
			if (QString(by).endsWith("Return") && !QString(by).contains(", then")) QTest::addRow("ramp, %s", by) << "Equipment Type" << QStringList({ "Ramp", "Other ramp" }) << "Jets" << by << changes;
	}
	void setEdits()											// how the edit of several choices ends, and who gets them
	{
		QFETCH(QString, name);
		QFETCH(QStringList, things);
		QFETCH(QString, tick);
		QFETCH(QString, by);
		QFETCH(QString, changes);
		Doc doc;
		SETS(doc);
		SelectThings(doc, things);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const string prop = name.toStdString();
		WED_Thing * thing = doc.Find(things[0].toStdString()), * other = doc.Find(things[1].toStdString());
		const auto at = [&] { return t.model->Find(thing->GetID(), prop); };
		const auto value = [&](WED_Thing * of) { return CellOf(of, prop).val.set_val; };
		const set<int> first = value(thing), other_first = value(other);
		QVERIFY(first != other_first && first.size() == 1);
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const QString last = by.section(", ", by.contains(", then") || by.contains("keyboard goes") || by.contains("end,") ? -2 : -1);
		Qt::KeyboardModifiers m;
		if (last.contains("Ctrl")) m |= Qt::ControlModifier;
		if (last.contains("Alt")) m |= Qt::AltModifier;
		if (last.contains("Shift+")) m |= Qt::ShiftModifier;
		set<int> wanted = first;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(prop, at().column()); }));
			if (by.startsWith("tick"))
			{
				t.Tick(tick.toUtf8().constData(), false, by.startsWith("tick with Ctrl") ? Qt::ControlModifier : Qt::NoModifier);
				if (by.startsWith("tick twice"))	t.Tick(tick.toUtf8().constData());
				else								wanted.insert(t.TickItem(tick.toUtf8().constData())->data(Qt::UserRole).toInt());
			}
			const auto press = [&](QWindow * to, int key, Qt::KeyboardModifiers with) { QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(to, QEvent::KeyPress, key, with, key == Qt::Key_Tab || key == Qt::Key_Backtab ? "\t" : "\r"); };
			if (by.contains("outside"))		PropertyTable::ClickNow(w, QPoint(1, 1), by.contains("Ctrl+") ? Qt::ControlModifier : by.contains("Alt+") ? Qt::AltModifier : Qt::NoModifier);
			if (last.endsWith("other cell"))		t.Cell("Name", at().column());
			else if (last.endsWith("cell"))
			{
				QTest::qWait(QApplication::doubleClickInterval() + 50);
				t.Cell(prop, at().column(), m);
			}
			else if (by.endsWith("keyboard goes"))					// to another program, as with Alt+Tab, and comes back
			{
				if (m) press(t.List()->windowHandle(), m & Qt::AltModifier ? Qt::Key_Alt : Qt::Key_Control, m);
				for (QWindow * to : { static_cast<QWindow *>(nullptr), w })
				{
					QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
					QTest::qWait(50);
					QVERIFY(!t.List() && !t.Popup());
				}
				if (m) QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyRelease, m & Qt::AltModifier ? Qt::Key_Alt : Qt::Key_Control, Qt::NoModifier);
			}
			else if (by.endsWith("filled again"))
			{
				WED_GetSelect(doc.d)->Clear();						// no step for this
				t.model->Fill();
			}
			else if (by.contains("end,"))
			{
				// The popup is closed before the value is saved, as that can show an alert
				QPointer<QWidget> popup(t.Ticks()->window());
				int saves = 0, open = 0;
				connect(t.table->itemDelegate(), &QAbstractItemDelegate::commitData, &t.window, [&] { ++saves; open += popup && popup->isVisible(); });
				QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
				QVERIFY(!WED_GetCellEditor(t.table) && !t.List());		// at once
				QCOMPARE(saves, by.endsWith("save") ? 1 : 0);
				QCOMPARE(open, 0);
				disconnect(t.table->itemDelegate(), &QAbstractItemDelegate::commitData, &t.window, nullptr);
				QCOMPARE(value(thing) == first, changes.isEmpty());
			}
			else if (!by.contains("outside"))
			{
				const int key = last.contains("Return") ? Qt::Key_Return : last.endsWith("Enter") ? Qt::Key_Enter : last.endsWith("Shift+Tab") ? Qt::Key_Backtab : last.endsWith("Tab") ? Qt::Key_Tab
					: last.endsWith("Down") ? Qt::Key_Down : last.endsWith("F4") ? Qt::Key_F4 : Qt::Key_Escape;
				if (by.contains(", then"))							// before Qt saves
				{
					press(t.List()->windowHandle(), key, by.contains("Ctrl+Return, then") ? Qt::ControlModifier : Qt::NoModifier);
					QVERIFY(!t.List() && value(thing) == first);
					press(w, key, by.contains("then Ctrl") ? Qt::ControlModifier : Qt::NoModifier);
				}
				else press(t.List()->windowHandle(), key, m);
				if (last.contains("held")) t.HeldKey(key, m, key == Qt::Key_Return ? "\r" : "\t");
				QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyRelease, key, Qt::NoModifier);
			}
			QTest::qWait(50);
			const bool goes_on = last.endsWith("Tab") && (m & Qt::ControlModifier || !(m & Qt::AltModifier));		// Alt+Tab is a key of the system, and the edit is over
			if (!last.endsWith("other cell") && last != "held Alt+Tab") QVERIFY((t.table->currentIndex() != at()) == goes_on);
			if (last.contains("held Ctrl+Tab")) QVERIFY(t.Popup() ? t.Popup()->Content()->isVisible() : t.Editor() || t.Box());		// and what is open there takes keys
			if (goes_on || last.endsWith("other cell"))	WED_EndCellEdit(t.table, false);
			QVERIFY(t.IsClosed());
			QTest::qWait(50);
			QVERIFY(t.IsClosed());								// and stays so
		}), changes.isEmpty() ? QStringList() : QStringList("Change " + name));
		if (QTest::currentTestFailed()) return;
		if (changes.isEmpty())
		{
			if (by.endsWith("filled again")) SelectThings(doc, things);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			return;
		}
		QCOMPARE(value(thing), wanted);
		QCOMPARE(value(other), changes == "all" ? wanted : other_first);		// all of it: the other one loses what the first hasn't
		if (!last.endsWith("Tab") && !last.endsWith("other cell") && !by.contains("outside")) QVERIFY(t.Current() == prop && t.HasFocus());
	}

	void setCellsInARow()									// Tab from popup to popup, and from a field into one
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone", "Other zone" });
		PropertyTable t(doc, QSize(600, 500));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Exclusions", 0); }));
			t.Tick("Forests");
			QVERIFY(t.Pops([&] { t.ListKey(Qt::Key_Tab); }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 1));
			t.Tick("Forests");
			QVERIFY(t.Pops([&] { t.ListKey(Qt::Key_Backtab, Qt::ShiftModifier); }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 0));
			// Held Ctrl+Tab goes on by one, and its popup stays
			t.Tick("Beaches");
			QVERIFY(t.Pops([&] { qt_handleKeyEvent(t.List()->windowHandle(), QEvent::KeyPress, Qt::Key_Tab, Qt::ControlModifier); }));
			t.HeldKey(Qt::Key_Tab, Qt::ControlModifier, "\t");
			QVERIFY(t.Pops([] { }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 1));
			qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key_Tab, Qt::ControlModifier);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), QStringList({ "Change Exclusions", "Change Exclusions", "Change Exclusions" }));
		for (const char * thing : { "Zone", "Other zone" }) QCOMPARE(CellOf(doc.Find(thing), "Exclusions").val.set_val.size(), size_t(3));
	}

	void endWaitsForOtherWrite_data()
	{
		QTest::addColumn<QString>("by");
		for (const char * by : { "set, F4", "choice, Return", "choice, Ctrl+Return" }) QTest::newRow(by) << by;
	}
	void endWaitsForOtherWrite()							// something else asks when a popup or a list says that the edit is over: it is saved after that, and for the same objects
	{
		QFETCH(QString, by);
		const bool is_set = by.startsWith("set"), all = by.contains("Ctrl");
		Doc doc;
		SETS(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		const string prop = is_set ? "Exclusions" : "Size";
		WED_Thing * thing = doc.Find(is_set ? "Zone" : "Ramp"), * other = doc.Find(is_set ? "Other zone" : "Other ramp"), * runway = doc.Find("09/27");
		SelectThings(doc, { is_set ? "Zone" : "Ramp", is_set ? "Other zone" : "Other ramp" });
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		const PropertyVal_t first = CellOf(thing, prop).val, other_first = CellOf(other, prop).val;
		const auto open = [&] { t.Cell(prop, t.model->Find(thing->GetID(), prop).column()); };
		QPointer<QWidget> editor;
		bool waits = false;
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(100, &loop, &QEventLoop::quit);
			loop.exec();
			waits = editor && !editor->isHidden() && WED_SameValue(CellOf(thing, prop).val, first);
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		QVERIFY(is_set ? t.Pops(open) : t.Lists(open));
		editor = WED_GetCellEditor(t.table);
		if (is_set)	t.Tick("Forests");
		else		t.ListKey(t.Box()->currentIndex() + 1 < t.Box()->count() ? Qt::Key_Down : Qt::Key_Home);
		QCOMPARE(NewSteps(doc, [&]
		{
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(t.List()->windowHandle(), QEvent::KeyPress, is_set ? Qt::Key_F4 : Qt::Key_Return, all ? Qt::ControlModifier : Qt::NoModifier, is_set ? "" : "\r");
			PropertyVal_t name = CellOf(runway, "Name").val;
			name.string_val = "Main";
			QVERIFY(WED_WriteProperty({ runway }, "Name", name));
			QTRY_VERIFY(!editor);
		}), QStringList({ "Change Name", QString("Change %1").arg(prop.c_str()) }));
		QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
		QVERIFY(waits);
		QVERIFY(!WED_SameValue(CellOf(thing, prop).val, first));
		QVERIFY(WED_SameValue(CellOf(other, prop).val, all ? CellOf(thing, prop).val : other_first));
	}

	void keepsUnknownValues()								// that the list doesn't have. No property of WED has one now.
	{
		struct Fake : public IPropertyObject {
			int		FindProperty(const char *) const override							{ return 0; }
			int		CountProperties(void) const override								{ return 1; }
			void	GetNthPropertyInfo(int, PropertyInfo_t&) const override				{ }
			void	GetNthPropertyDict(int, PropertyDict_t& dict) const override
			{
				dict[1] = { "One", true };
				dict[2] = { "Two", true };
				dict[3] = { "Three", false };
			}
			void	GetNthPropertyDictItem(int, int, string& item) const override		{ item = "?"; }
			void	GetNthProperty(int, PropertyVal_t&) const override					{ }
			void	SetNthProperty(int, const PropertyVal_t&) override					{ }
			void	DeleteNthProperty(int) override										{ }
		} fake;
		WED_PropertyCell cell;
		cell.index = 0;
		cell.info.prop_kind = cell.val.prop_kind = prop_EnumSet;
		cell.val.set_val = { 1, 3, 77 };
		cell.can_edit = true;
		QWidget parent;
		QWidget * editor = WED_PropertyDelegate::MakeEditor(&parent, &fake, cell, nullptr);
		WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(editor);
		QVERIFY(popup);
		WED_PropertyDelegate::SetEditor(editor, &fake, cell);
		QListWidget * list = qobject_cast<QListWidget *>(popup->Content());
		QVERIFY(list && list->count() == 3);
		QVERIFY(!(list->item(2)->flags() & Qt::ItemIsEnabled) && list->item(2)->checkState() == Qt::Checked);
		PropertyVal_t out;
		QVERIFY(!WED_PropertyDelegate::GetEditor(editor, cell, out));
		list->item(1)->setCheckState(Qt::Checked);
		QVERIFY(WED_PropertyDelegate::GetEditor(editor, cell, out));
		QCOMPARE(out.set_val, set<int>({ 1, 2, 3, 77 }));
		list->item(0)->setCheckState(Qt::Unchecked);
		QVERIFY(WED_PropertyDelegate::GetEditor(editor, cell, out));
		QCOMPARE(out.set_val, set<int>({ 2, 3, 77 }));

		// Room for the scroll bar, if there are more than 20
		struct Many : public Fake {
			void	GetNthPropertyDict(int, PropertyDict_t& dict) const override		{ for (int n = 0; n < 30; ++n) dict[n] = { "A rather long name " + std::to_string(n), true }; }
		} many;
		WED_PopupEditor * tall = dynamic_cast<WED_PopupEditor *>(WED_PropertyDelegate::MakeEditor(&parent, &many, cell, nullptr));
		list = qobject_cast<QListWidget *>(tall->Content());
		parent.show();
		tall->Open();
		QVERIFY(list->isVisible() && list->verticalScrollBar()->isVisible());
		QVERIFY2(list->viewport()->width() >= list->sizeHintForColumn(0), qPrintable(QString("%1 < %2").arg(list->viewport()->width()).arg(list->sizeHintForColumn(0))));
		tall->Close();
	}

	void popupStaysOnTheScreen()
	{
		if (QGuiApplication::platformName() == "wayland") QSKIP("nobody knows where a window is, and the compositor places the popup");
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(300, 300));
		SHOW(t);
		const QRect screen = t.window.screen()->availableGeometry();
		struct { QPoint to; bool below; } places[] = { { screen.topLeft(), true }, { screen.bottomRight() - QPoint(250, 260), false }, { QPoint(screen.right() - 60, screen.top() + 20), true } };
		for (auto& [to, below] : places)
		{
			t.window.move(to);
			QTest::qWait(100);
			QVERIFY(t.Pops([&]
			{
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Exclusions"));
				t.table->edit(t.Find("Exclusions"));
			}));
			const QRect popup = t.List()->frameGeometry(), cell(t.Popup()->mapToGlobal(QPoint()), t.Popup()->size());
			QVERIFY2(screen.contains(popup), qPrintable(QString("%1,%2 %3 x %4").arg(popup.x()).arg(popup.y()).arg(popup.width()).arg(popup.height())));
			if (below)	QCOMPARE(popup.top(), cell.bottom() + 1);
			else		QCOMPARE(popup.bottom(), cell.top() - 1);
			QVERIFY(!t.Ticks()->verticalScrollBar()->isVisible());
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}

		// With room for it neither below the cell nor above it
		t.window.move(screen.center() - QPoint(150, 150));
		QTest::qWait(100);
		QWidget * tall = new QWidget;
		tall->setMinimumSize(100, screen.height() * 3 / 4);
		WED_PopupEditor popup(t.table->viewport(), tall);
		popup.show();
		popup.Open();
		const QRect all = tall->window()->geometry();
		popup.Close();
		QVERIFY2(screen.contains(all), qPrintable(QString("%1,%2 %3 x %4").arg(all.x()).arg(all.y()).arg(all.width()).arg(all.height())));
	}

	void popupTakesEscape()									// before a shortcut of the window
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		int taken = 0;
		QShortcut escape(QKeySequence(Qt::Key_Escape), &t.window, [&] { ++taken; });
		escape.setContext(Qt::ApplicationShortcut);
		QVERIFY(t.Pops([&] { t.Cell("Exclusions"); }));
		for (QWidget * to : { static_cast<QWidget *>(t.Ticks()), t.List() })
		{
			QKeyEvent e(QEvent::ShortcutOverride, Qt::Key_Escape, Qt::NoModifier);
			e.ignore();
			QCoreApplication::sendEvent(to, &e);
			QVERIFY(e.isAccepted());
		}
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());
		QCOMPARE(taken, 0);
	}

	void popupEditorAlone()									// without a table, as in a tool bar
	{
		QWidget window;
		QHBoxLayout * row = new QHBoxLayout(&window);
		QListWidget * content = new QListWidget;
		content->addItems({ "a", "b" });
		WED_PopupEditor * popup = new WED_PopupEditor(nullptr, content);
		popup->setMinimumSize(100, 30);
		row->addWidget(popup);
		QLineEdit * next = new QLineEdit;
		row->addWidget(next);
		QCOMPARE(popup->Content(), static_cast<QWidget *>(content));
		window.show();
		QTRY_VERIFY2((HasFocus(&window) && QApplication::activeWindow() == &window) || AskForFocus(&window), qPrintable(WhoHasFocus()));
		QStringList ends;
		popup->on_end = [&](bool save) { ends << (save ? "save" : "drop"); };
		auto open = [&]
		{
			KeepPopup keep;
			popup->setFocus();
			popup->Open();
			popup->Open();
			return PopupStays([&] { return content->isVisible() && QApplication::activePopupWidget() == content->window(); });
		};
		const std::pair<int, const char *> keys[] = { { Qt::Key_Return, "save" }, { Qt::Key_Enter, "save" }, { Qt::Key_Tab, "save" }, { Qt::Key_Escape, "drop" }, { Qt::Key_F4, "save" } };
		for (auto& [key, end] : keys)
		{
			ends.clear();
			QVERIFY(open());
			qt_handleKeyEvent(content->window()->windowHandle(), QEvent::KeyPress, Qt::Key(key), Qt::NoModifier);
			QVERIFY(ends.isEmpty() && !content->isVisible());		// from the event loop
			QTest::qWait(50);
			QCOMPARE(ends, QStringList(end));
			if (key == Qt::Key_Tab) QCOMPARE(window.focusWidget(), static_cast<QWidget *>(next));
			qt_handleKeyEvent(window.windowHandle(), QEvent::KeyRelease, Qt::Key(key), Qt::NoModifier);
			QTRY_COMPARE(QGuiApplication::focusWindow(), window.windowHandle());
		}
		for (const char * how : { "close", "hide", "click, close", "click" })
		{
			ends.clear();
			QVERIFY(open());
			if (QString(how).startsWith("click")) PropertyTable::ClickNow(window.windowHandle(), QPoint(1, 1));
			if (QString(how).endsWith("close"))	popup->Close();
			if (how == string("hide"))			popup->hide();
			QVERIFY(!content->isVisible());
			QTest::qWait(50);
			QCOMPARE(ends, how == string("click") ? QStringList("save") : QStringList());
			popup->show();
			QTRY_COMPARE(QGuiApplication::focusWindow(), window.windowHandle());
		}
	}

	void popupStaysAtDoubleClick_data()
	{
		QTest::addColumn<QString>("kind");
		QTest::addColumn<QString>("second");
		for (const char * kind : { "list of the style", "list below the box", "set" })
			for (const char * second : { "held", "handled late", "pressed late", "opened by a key", "no times", "elsewhere" }) QTest::addRow("%s, %s", kind, second) << kind << second;
	}
	// The second press of a double click comes to the popup that the first click has opened, as with a real mouse. It does nothing, but a later click closes the popup.
	// What counts is when the user pressed: a slow machine handles that press much later.
	void popupStaysAtDoubleClick()
	{
		QFETCH(QString, kind);
		QFETCH(QString, second);
		Doc doc;
		SETS(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		const bool set = kind == "set", by_key = second.startsWith("opened"), late = second == "pressed late", timeless = second == "no times", elsewhere = second == "elsewhere";
		const string name = set ? "Exclusions" : "Surface";
		SelectThings(doc, { set ? "Zone" : "09/27" });
		std::unique_ptr<QStyle> windows(QStyleFactory::create("Windows"));		// has the list below the box on all systems
		QVERIFY(windows);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		const QPoint at = t.At(name);
		const ulong interval = QApplication::doubleClickInterval(), time = timeless ? 0 : t.NextTime();
		t.table->setCurrentIndex(t.Find(name));
		t.table->setFocus();
		if (kind == "list below the box")
		{
			t.table->edit(t.Find(name));
			QVERIFY(t.Box());
			t.Box()->setStyle(windows.get());
		}
		const auto open = [&]
		{
			if (!by_key)		t.Click(at, time);
			else if (t.Box())	t.Box()->showPopup();
			else				t.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		};
		QCOMPARE(NewSteps(doc, [&]
		{
			if (by_key && !t.Box())								// before it a click that isn't meant
			{
				const auto click = [&] { t.Click(at, time); };
				QVERIFY(set ? t.Pops(click) : t.Lists(click));
				t.ListKey(Qt::Key_Escape);
				QTRY_VERIFY(t.IsClosed());
			}
			QVERIFY(set ? t.Pops(open) : t.Lists(open));
			const bool covers = t.List()->geometry().contains(t.window.mapToGlobal(at));		// then a later click picks what is there
			if (kind == "list below the box") QVERIFY(!covers);
			if (second == "handled late") QTest::qWait(int(interval) + 100);
			if (!late && !by_key && !elsewhere)
			{
				t.Button(QEvent::MouseButtonPress, at, timeless ? 0 : time + 50);
				if (second == "held") QTest::qWait(int(interval) + 50);
				QVERIFY(t.List());
				t.Button(QEvent::MouseButtonRelease, at, timeless ? 0 : time + 50 + (second == "held" ? interval + 50 : 0));
				QTest::qWait(50);
				QVERIFY(t.List() && WED_GetCellEditor(t.table));
			}
			if (timeless) QTest::qWait(int(interval) + 50);
			if (covers)	t.ListKey(Qt::Key_Escape);
			else		t.Click(elsewhere ? at + QPoint(QGuiApplication::styleHints()->mouseDoubleClickDistance() + 1, 0) : at, timeless ? 0 : by_key || elsewhere ? time + 100 : time + 2 * interval + 100);
			QVERIFY(t.IsClosed());
			QTest::qWait(50);
			QVERIFY(t.IsClosed());								// and isn't opened again by that click
		}), QStringList());
		QTest::lastMouseTimestamp = int(t.NextTime());
	}

	// Windows rolls lists out in 150 ms, and a key or a click would go elsewhere in that time. In Qt's plain style of Windows, as on Linux only that has it.
	void listIsThereAtOnce()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27" });
		const bool general = QApplication::isEffectEnabled(Qt::UI_General);
		QApplication::setEffectEnabled(Qt::UI_General, true);
		auto back = qScopeGuard([&] { QApplication::setEffectEnabled(Qt::UI_General, general); });
		QVERIFY(!QApplication::isEffectEnabled(Qt::UI_AnimateCombo));		// only the styles of Windows ask for it
		std::unique_ptr<QStyle> windows(QStyleFactory::create("Windows"));
		QVERIFY(windows);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		t.table->setCurrentIndex(t.Find("Surface"));
		t.table->setFocus();
		t.table->edit(t.Find("Surface"));
		QVERIFY(t.Box());
		t.Box()->setStyle(windows.get());
		t.Box()->showPopup();
		QVERIFY(t.Box()->view()->isVisible());
		QVERIFY(QTest::qWaitFor([&] { return t.List() != nullptr; }));
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());

		Library panel(doc);
		QVERIFY(panel.IsThere());
		QStyle * style = panel.packs->style();
		panel.packs->setStyle(windows.get());
		panel.packs->showPopup();
		const bool there = panel.packs->view()->isVisible();
		panel.packs->hidePopup();
		panel.packs->setStyle(style);
		QVERIFY(there);
	}

	void fileCells()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		SelectThings(doc, { "Hill" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QStringList asked;
		QWindow * w = t.window.windowHandle();
		const QModelIndex file = t.Find("Resource");
		QCOMPARE(CellOf(doc.Find("Hill"), "Resource").info.prop_kind, int(prop_FilePath));
		t.table->on_file = [&](const QModelIndex& at, bool all)
		{
			if (at == file) asked << (all ? "all" : "one");
			QVERIFY(!WED_GetCellEditor(t.table));
		};
		const QStringList one("one"), all("all"), none;
		auto asks = [&](std::function<void(void)> what)
		{
			asked.clear();
			what();
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QTest::mouseMove(w, QPoint(1, 1));
			return asked;
		};
		QCOMPARE(NewSteps(doc, [&]
		{
			QCOMPARE(asks([&] { t.Cell("Resource"); }), one);
			QCOMPARE(asks([&] { t.Cell("Resource", 0, Qt::AltModifier); }), all);
			QCOMPARE(asks([&] { QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Resource")); }), one);
			QCOMPARE(asks([&] { t.Key(APL ? Qt::Key_Return : Qt::Key_F2); }), one);
			QCOMPARE(asks([&] { t.Key(Qt::Key_O); }), one);
			QVERIFY(t.Current() == "Resource");
			QCOMPARE(asks([&]										// not within the click
			{
				emit t.table->clicked(file);
				QVERIFY(asked.isEmpty());
			}), one);
			QCOMPARE(asks([&]										// a key that is held asks once
			{
				for (bool repeat : { false, true, true }) QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyPress, Qt::Key_O, Qt::NoModifier, "o", repeat);
				QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyRelease, Qt::Key_O, Qt::NoModifier, "o");
			}), one);
			QCOMPARE(asks([&] { t.Compose("^", ""); }), none);		// a letter of an input method, once it is one
			QCOMPARE(asks([&] { t.Compose("", "o"); }), one);
			QCOMPARE(asks([&]										// Tab only comes by
			{
				t.table->setCurrentIndex(t.model->index(file.row() - 1, 0));
				t.Key(Qt::Key_Tab);
				t.table->edit(file);								// as Qt does it if Tab comes from an editor
				QVERIFY(t.table->currentIndex() == file && t.HasFocus());
			}), none);
		}), none);
		QCOMPARE(asks([&]											// what it was asked for is gone
		{
			emit t.table->clicked(file);
			SelectAt(doc, {});
			t.model->Fill();
		}), none);
	}

	// On Wayland each list takes the keyboard from the window and gives it back, both some time later. If the list is closed before that, the table still has the
	// focus afterwards, and not the widget that comes next.
	void listClosesWithoutTheKeyboard()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(700, 600));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const auto keyboard = [&](QWindow * to)
		{
			QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
		};
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("Surface"));
		QVERIFY(t.HasFocus());
		keyboard(nullptr);
		qt_handleKeyEvent(w, QEvent::KeyPress, APL ? Qt::Key_Return : Qt::Key_F2, Qt::NoModifier);
		QVERIFY(t.List() && t.Box());
		t.ListKey(Qt::Key_Escape);
		QCoreApplication::sendPostedEvents(t.Box());				// it ends the edit
		QCoreApplication::sendPostedEvents(t.table);
		keyboard(w);
		QCOMPARE(t.window.focusWidget(), t.table);
		QVERIFY(t.IsClosed() && t.HasFocus());
	}

	void tableRenameAsks_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<int>("answer");
		QTest::addColumn<bool>("closes");						// the document, for the table: that is all it hears of it
		for (const char * by : { "Return", "Tab", "click elsewhere", "Return, then focus", "check box" })
			for (int answer : { 0, 1 }) QTest::addRow("%s, %s", by, answer ? "Rename" : "Keep old") << by << answer << false;
		for (const char * by : { "Return", "Tab", "click elsewhere" }) QTest::addRow("%s, closes", by) << by << 1 << true;
	}
	void tableRenameAsks()									// What ends an edit does nothing in the loop of its own question, and nobody asks twice
	{
		QFETCH(QString, by);
		QFETCH(int, answer);
		QFETCH(bool, closes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		WED_Thing * runway = doc.Find("09/27");
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const QPoint box = t.At("Locked");
		QPointer<QLineEdit> editor;
		bool alive = false, ended = true;
		sWhileAsked = [&]
		{
			QDialog question(&t.window);
			QTimer::singleShot(100, &question, [&]
			{
				if (by == "check box") QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, box);
				ended = WED_EndCellEdit(t.table, true) || WED_EndCellEdit(t.table, false);
				if (closes) t.model->Detach();
				QTimer::singleShot(50, &question, &QDialog::accept);		// what was deleted later is gone by then
			});
			question.exec();
			alive = editor && !editor->isHidden();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { answer };
		t.Cell("Name");
		t.Type("Main");
		editor = t.Editor();
		QVERIFY(editor);
		QStringList steps;
		if (answer) steps << "Change Name";
		if (by == "check box") steps << "Change Locked";
		QCOMPARE(NewSteps(doc, [&]
		{
			if (by == "Return")					t.Key(Qt::Key_Return);
			else if (by == "Tab")				t.Key(Qt::Key_Tab);
			else if (by == "click elsewhere")	t.Leave();
			else if (by == "check box")			QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box);
			else								// Qt's delegate still has Return in the queue
			{
				QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
				t.away->setFocus();
				QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(w, QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
			}
			QTRY_VERIFY(!editor);
		}), steps);
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(alive && !ended);
		QCOMPARE(CellOf(runway, "Name").val.string_val, string(answer ? "Main" : "09/27"));
		QCOMPARE(IsSet(runway, "Locked"), by == "check box");
		QCOMPARE(t.model->columnCount(), closes ? 0 : 1);
		if (closes) return;
		sWhileAsked = nullptr;
		SHOW(t);
		WED_EndCellEdit(t.table, false);						// Tab has opened the next one
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked"); }), QStringList("Change Locked"));		// the view isn't stuck
	}

	void editEndsInOtherWrite_data()
	{
		QTest::addColumn<bool>("in_tree");
		QTest::addColumn<QString>("when");
		for (bool in_tree : { false, true })
			for (const char * when : { "before a message", "after a message", "no message", "deleted" }) QTest::addRow("%s, %s", in_tree ? "tree" : "table", when) << in_tree << when;
	}
	void editEndsInOtherWrite()								// The value can't be written while something else asks. It is afterwards, and before the view is filled again.
	{
		QFETCH(bool, in_tree);
		QFETCH(QString, when);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "Hangar" });
		Hierarchy tree(doc);
		PropertyTable t(doc, QSize(400, 500));
		int group_id = 0;
		QPointer<QWidget> editor;
		bool open = false;
		auto message = [&]										// both views have to be filled again
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());
			WED_GetSelect(doc.d)->Insert(group);
			group_id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			WED_AfterWriting([&] { t.model->Fill(); });
		};
		sWhileAsked = [&]
		{
			if (when == "after a message") message();
			if (in_tree)	tree.dock->findChild<QLineEdit *>()->setFocus();		// that of the search
			else			t.away->setFocus();
			if (when == "deleted")
			{
				WED_GetSelect(doc.d)->Clear();
				set<WED_Thing *> gone = { doc.Find("Hangar") };
				WED_RecursiveDelete(gone);
			}
			if (when == "before a message" || when == "deleted") message();
			open = editor && !editor->isHidden() && (doc.Find("Hangar") || when == "deleted");
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		const PropertyVal_t name = ValueFor(doc.Find("09/27"), "Name", QString("Main"));
		if (in_tree)
		{
			tree.Edit("Hangar");
			doc.Type("Shed");
			editor = tree.Editor();
		}
		else
		{
			SHOW(t);
			t.Cell("Name");
			t.Type("Shed");
			editor = t.Editor();
		}
		QVERIFY(editor && editor->hasFocus());
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", name)); }), when == "deleted" ? QStringList("Change Name") : QStringList({ "Change Name", "Change Name" }));
		QVERIFY(open && doc.Find("Main"));
		QVERIFY(!doc.Find("Shed") == (when == "deleted") && !doc.Find("Hangar"));		// what is gone can't get a name
		QTRY_VERIFY(!editor);
		QCOMPARE(tree.model->HasRow(group_id), when != "no message");
		QCOMPARE(t.model->columnCount(), when == "no message" || when == "deleted" ? 1 : 2);
		QVERIFY(!WED_IsWriting() && !doc.d->GetUndoMgr()->IsCommandOpen());
		if (when == "deleted") return;
		doc.w->HandleCommand(gui_Undo);							// two steps, and that of the question is the first
		QVERIFY(doc.Find("Hangar") && !doc.Find("Shed") && doc.Find("Main"));
	}

	void treeDetachedInQuestion()							// as when its document closes: the editor is still in use
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		tree.Edit("09/27");
		doc.Type("Main");
		QPointer<QLineEdit> editor(tree.Editor());
		bool alive = false;
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, &loop, [&] { tree.model->Detach(); });		// in the loop, so that what it deletes later is gone at its end
			QTimer::singleShot(50, &loop, &QEventLoop::quit);
			loop.exec();
			alive = editor;
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(!editor);
		QVERIFY(alive && doc.Find("Main") && !tree.model->rowCount());
	}

	void bigSelection()										// 10000 objects of four classes, all selected
	{
		const int count = 10000;
		double bounds[4] = { -180, -90, 180, 90 };
		gPackageMgr->Rescan();
		const string package = NewPackage();
		gPackageMgr->Rescan();
		WED_Document doc(package, bounds);				// without a window: that has the hierarchy and six tables, which are not what is timed here
		WED_Archive * archive = doc.GetArchive();
		WED_Thing * world = WED_GetWorld(&doc);
		world->StartCommand("Make");
		for (int n = 0; n < count; ++n)
		{
			WED_Thing * t;
			if (n % 4 == 0)			t = WED_ObjPlacement::CreateTyped(archive);
			else if (n % 4 == 1)	t = WED_RampPosition::CreateTyped(archive);
			else if (n % 4 == 2)	t = WED_AirportSign::CreateTyped(archive);
			else					t = WED_TowerViewpoint::CreateTyped(archive);
			t->SetName("Object " + to_string(n));
			t->SetParent(world, n);
			WED_GetSelect(&doc)->Insert(t);
		}
		world->CommitCommand();

		QWidget view;
		std::optional<WED_PropertyModel> model;
		// glibc gives the end of the heap back to the system when it is free, and to get it again costs a fifth of the measure. So a block stays above it.
		std::unique_ptr<char[]> above;
		auto measure = [&]
		{
			QElapsedTimer clock;
			clock.start();
			QStandardItemModel plain;
			for (int row = 0; row < 2; ++row)
			{
				QList<QStandardItem *> items;
				for (int n = 0; n < count; ++n) items << new QStandardItem("Object " + QString::number(n));
				plain.appendRow(items);
			}
			const double ms = clock.nsecsElapsed() / 1e6;
			if (!above) above.reset(new char[100000]);
			return ms;
		};
		for (int n = 0; n < 5; ++n) measure();
		Timing timing(measure, "10000 objects");
		double heading = 0;
		for (int round = 0; timing.Again(round); ++round)
		{
			model.emplace(archive, &doc, &view);
			timing.Time("Fill", 1, [&] { model->Fill(); });
			QCOMPARE(model->columnCount(), count);
			bool changed = true;
			timing.Time("WouldChange, without a change", 1, [&] { changed = model->WouldChange(); });
			QVERIFY(!changed);
			const QModelIndex at = model->Find(model->GetID(0), "heading");
			// 1.7 was the ratio to a measure that also had to get its memory from the system. With the block above it's 1.8 to 2.1.
			timing.Time("one heading for all", 2, [&] { changed = model->setData(at, QString::number(++heading), WED_PropertyModel::AllRole); });
			QVERIFY(changed);
			QCOMPARE(CellOf(model->GetThing(model->index(0, count - 2)), "heading").val.double_val, heading);
		}
		QVERIFY2(timing.Slow().isEmpty(), qPrintable(timing.Slow().join(", ")));
	}

	void hiddenPropertyInTheTable()							// the old one
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kPhoto), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").replace("\"photo\"", "\"draped\", \"draped_orthophoto.decal\": \"lib/test/old.dcl\"").constData()), string());
		SelectThings(doc, { "photo", "draped" });
		PropertyVal_t val;
		val.prop_kind = prop_String;
		val.string_val = "lib/test/grass.dcl";
		WriteInTable(doc, doc.Find("photo"), "Decal", val, true);
		QVERIFY(IsStored(doc.Find("photo"), "draped_orthophoto.decal", "\"lib/test/grass.dcl\""));
		QVERIFY(IsStored(doc.Find("draped"), "draped_orthophoto.decal", "\"lib/test/old.dcl\""));		// it hides its own
	}

	void propertyTexts()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
		apt->StartCommand("Keys");
		apt->AddMetaDataKey("city", "Leiden");
		apt->AddMetaDataKey("from_the_future", "1");
		apt->SetAirportType(-1);								// as after reading a kind that a newer WED knows
		apt->CommitCommand();

		WED_PropertyCell cell;
		cell.info.prop_kind = cell.val.prop_kind = prop_Double;
		cell.info.digits = 5;
		cell.info.decimals = 2;
		cell.val.double_val = 5.0;
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00"));
		cell.info.units = "m";
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00 m"));
		QCOMPARE(WED_PropertyText(apt, cell, false), string("5.00"));
		cell.info.units = "(8.3k) and what comes after it";		// 6 characters have no zero end
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00 (8.3k)"));
		cell.val.double_val = -1e300;
		QCOMPARE(WED_PropertyText(apt, cell, false).size(), size_t(1 + 301 + 3));

		vector<string> names = WED_PropertyNames({ apt });
		QCOMPARE(names[0], string("Name"));
		QCOMPARE(std::count(names.begin(), names.end(), "City|Locality"), 1);
		QCOMPARE(std::count(names.begin(), names.end(), ""), 0);
		QVERIFY(!WED_ReadProperty(apt, "", cell));
		QVERIFY(!WED_ReadProperty(apt, "from_the_future", cell));
		QCOMPARE(CellOf(apt, "City|Locality").val.prop_kind, int(prop_String));
		QCOMPARE(WED_PropertyText(apt, CellOf(apt, "Type"), true), string());
		QVERIFY(WED_PropertyNames({}).empty());
		names = WED_PropertyNames({ doc.Find("Tower"), doc.Find("09/27"), doc.Find("Tower") });		// first those of the tower
		const vector<string> tower = WED_PropertyNames({ doc.Find("Tower") });
		QVERIFY(names.size() > tower.size() && std::equal(tower.begin(), tower.end(), names.begin()));
		QCOMPARE(set<string>(names.begin(), names.end()).size(), names.size());

		WED_Thing * line = doc.Find("Line");
		QCOMPARE(CellOf(line, "= Airport Line").val.set_val, set<int>({ -1 }));
		QCOMPARE(WED_PropertyText(line, CellOf(line, "= Airport Line"), true), string());
		QCOMPARE(WED_PropertyText(doc.Find("Taxi"), CellOf(doc.Find("Taxi"), "Line Attributes"), true), string("None"));
		QCOMPARE(CellOf(doc.Find("Marked"), "Line Attributes").val.set_val, set<int>({ 0, line_SolidYellow }));		// not all of its sides have one
		QCOMPARE(WED_PropertyText(doc.Find("Marked"), CellOf(doc.Find("Marked"), "Line Attributes"), true), string("Solid Yellow"));

		PropertyDict_t choices;
		WED_PropertyChoices(line, CellOf(line, "= Airport Line"), choices);
		QCOMPARE(choices[0].first, string("None"));
		WED_PropertyChoices(doc.Find("Zone"), CellOf(doc.Find("Zone"), "Exclusions"), choices);
		QVERIFY(!choices.empty() && !choices.count(0));
		WED_PropertyChoices(line, CellOf(line, "Name"), choices);
		QVERIFY(choices.empty());
	}

	void deletesTheRightKey()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([
			{"class": "WED_Airport", "props": {"hierarchy.name": "First"}, "extra": {"meta_data": {"city": "Leiden", "country": "NLD", "state": "ZH"}}},
			{"class": "WED_Airport", "props": {"hierarchy.name": "Second"}, "extra": {"meta_data": {"a_new_key": "1", "country": "BEL", "region_code": "EB"}}}])"), string());
		SelectThings(doc, { "First", "Second" });
		WED_Airport * first = dynamic_cast<WED_Airport *>(doc.Find("First")), * second = dynamic_cast<WED_Airport *>(doc.Find("Second"));
		const QByteArray before = JsonOf(first);
		QCOMPARE(NewSteps(doc, [&] { WED_DeleteProperty(second, "Country"); }), QStringList("Delete Meta Data Key"));
		QCOMPARE(JsonOf(first), before);
		QCOMPARE(second->CountMetaDataKeys(), 2);
		QVERIFY(second->ContainsMetaDataKey("a_new_key") && second->ContainsMetaDataKey("region_code"));
		QCOMPARE(NewSteps(doc, [&]
		{
			WED_DeleteProperty(second, "Country");				// gone already
			WED_DeleteProperty(second, "Name");					// not a key
		}), QStringList());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(second->GetMetaDataValue("country"), string("BEL"));
	}

	void renameAsks_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<bool>("real");
		// "Return, then": both events wait in the queue, as while WED is busy. Qt's delegate also only queues what Return does.
		for (const char * by : { "Return", "Tab", "tab of the library", "command", "strip", "library strip", "close box", "Return, then Ctrl+S" })
		{
			QTest::addRow("%s", by) << by << false;
			QTest::addRow("%s, real box", by) << by << true;
		}
		// What becomes of a press only shows with a real box. On Linux Qt gets the release while that is open and drops it, on other systems it never hears of it.
		for (const char * by : { "map", "row", "map, no release", "row, no release", "lock", "lock, no release", "lock, Ctrl", "lock, then Ctrl", "Return, then map" }) QTest::addRow("%s, real box", by) << by << true;
	}
	void renameAsks()										// The tree has to be filled again, and something ends the edit, in the event loop of the question
	{
		QFETCH(QString, by);
		QFETCH(bool, real);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		doc.d->Save();
		tree.Edit("09/27");
		doc.Type("Main");
		QPointer<QLineEdit> editor(tree.Editor());
		QVERIFY(editor);
		if (by.contains("Ctrl") && by.startsWith("lock"))
		{
			WED_GetWorld(doc.d)->StartOperation("Select");
			WED_GetSelect(doc.d)->Clear();
			for (const char * name : { "Taxi", "Hangar" }) WED_GetSelect(doc.d)->Insert(doc.Find(name));
			WED_GetWorld(doc.d)->CommitOperation();
			QVERIFY(tree.Editor() == editor && tree.Marked().size() == 2);
		}
		int asked = 0;
		bool alive = false;
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint at = by.startsWith("row") ? tree.At("Tower") : by.startsWith("lock") ? tree.At("Tower", 1) : doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		bool seen = false;
		auto meanwhile = [&]
		{
			++asked;
			seen = !tree.dock->visibleRegion().isEmpty();
			if (by == "map" || by == "row" || by == "lock" || by == "lock, Ctrl") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (by == "lock, then Ctrl") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::ControlModifier, at);
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());		// a part of the open command
			group->SetName("Meanwhile");
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());	// below the others, which stay under the mouse
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			ImplOf(doc.w)->owner->PanelButton();
			doc.d->BroadcastMessage(msg_DocWillClose, 0);
		};
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, &loop, meanwhile);
			QTimer::singleShot(100, &loop, &QEventLoop::quit);
			loop.exec();
			alive = editor;
		};
		sAnswers = { 1 };
		sSaveAnswers = { close_Cancel };
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			watch.stop();
			if (box->text().contains("illegal"))
			{
				meanwhile();
				QTest::qWait(50);
				alive = editor;
				box->defaultButton()->click();
				watch.start();
			}
			else box->escapeButton()->click();				// "Save changes ..."
		});
		connect(&watch, &QTimer::timeout, WakeLoops);		// the Mac's own box waits for an event
		auto hooks = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)]
		{
			gPlatformModalHooks = &kHooks;
			QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had);
		});
		if (real)
		{
			// On the Mac no timer of Qt runs in AppKit's own box if it opens inside of a call of processEvents, and QTest makes such calls.
			// WED's loops are those of QEventLoop::exec, where they do run.
			if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
			watch.start(50);
			gPlatformModalHooks = nullptr;
		}
		const QStringList made = NewSteps(doc, [&]
		{
			if (by == "Return")				doc.Key(Qt::Key_Return);
			if (by == "Tab")				doc.Key(Qt::Key_Tab);
			if (by.startsWith("Return, then"))
			{
				using Later = QWindowSystemInterface::AsynchronousDelivery;
				// There Qt asks for shortcuts before it queues a key, so they are none in the queue. So on the Mac this row is about a save right after
				// the question, not about a key that waits during it.
				if (APL && by.endsWith("Ctrl+S"))
					QMetaObject::invokeMethod(qApp, [win = doc.Window()]
					{
						QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(win, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
						QWindowSystemInterface::handleShortcutEvent(win, 0, Qt::Key_S, Qt::ControlModifier, 0, 0, 0, "\x13");
					}, Qt::QueuedConnection);
				else
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
				if (by.endsWith("map"))
					QWindowSystemInterface::handleMouseEvent<Later>(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
				else if (!APL)
				{
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier, "\x13");
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyRelease, Qt::Key_S, Qt::ControlModifier);
				}
				QTRY_COMPARE(asked, 1);
				QTRY_VERIFY(!editor);
			}
			else if (by.startsWith("map") || by.startsWith("row") || by.startsWith("lock"))
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, by == "lock, Ctrl" ? Qt::ControlModifier : Qt::NoModifier, at);
				for (int n = 1; n < 10; ++n)					// not QTest::mouseMove, which may think that the button is down
				{
					const QPoint p = at - QPoint(0, 4 * n);
					QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(doc.Window(), p, doc.Window()->mapToGlobal(p), Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
				}
			}
			if (by == "tab of the library")	ClickTab(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
			if (by == "command")			doc.w->DispatchHandleCommand(wed_RestorePanes);
			if (by == "strip")				{ QToolButton * b = StripButtonOf(tree.dock); Library::Click(b, b->rect().center()); }
			if (by == "library strip")		{ QToolButton * b = StripButtonOf(ImplOf(doc.w)->findChild<QDockWidget *>("library")); Library::Click(b, b->rect().center()); }
			if (by == "close box")			CloseBox(doc.w);
			QTest::qWait(100);
		});
		gPlatformModalHooks = &kHooks;
		QCOMPARE(asked, 1);
		QVERIFY(alive);
		if (by.contains("strip")) QVERIFY(seen);				// not while Qt hides it
		QCOMPARE(made.value(0), QString("Change Name"));
		QCOMPARE(made.count("Change Name"), 1);
		QVERIFY(doc.Find("Main") && !doc.Find("09/27"));
		QTRY_VERIFY(!editor);
		QVERIFY(tree.model->HasRow(doc.Find("Meanwhile")->GetID()));		// filled after it
		QCOMPARE(tree.Editor() != nullptr, by == "Tab");
		if (by == "Tab" && APL) QTRY_VERIFY(tree.Editor() && tree.Editor()->hasFocus());	// once the window is active again
		if (by == "Tab") QVERIFY(tree.Editor() && tree.Editor()->hasFocus());
		QVERIFY(!XWin::IsBusy());
		if (by.startsWith("row")) QCOMPARE(Selected(doc), string("Tower"));		// the document knows it too
		if (by.startsWith("row")) QVERIFY(tree.IsOnly("Tower"));
		if (by.startsWith("lock"))								// With Ctrl all that is selected gets it. That counts as at the release, but this one is lost, so as at the press.
		{
			QCOMPARE(made.count("Change Locked"), 1);
			for (const char * name : { "Tower", "Taxi", "Hangar" }) QCOMPARE(IsSet(doc.Find(name), "Locked"), (by == "lock, Ctrl") == (string(name) != "Tower"));
		}
		if (by.endsWith("Ctrl+S")) QVERIFY(!doc.d->IsDirty());
		if (by.contains("map")) QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());	// that is where the user is now
		if (by == "strip") Library::Click(StripButtonOf(tree.dock), StripButtonOf(tree.dock)->rect().center());		// opens it again
		ToFront(tree.dock);
		Front(doc);
		QTRY_VERIFY(tree.list->isVisible());
		tree.Edit("Hangar");									// the view isn't stuck
		QVERIFY(tree.Editor());
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Shed"));
	}

	void closeWithTree_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void closeWithTree()									// a document closes while the mouse draws a selection. That of another one stays as it is.
	{
		QFETCH(bool, floating);
		Doc other = NewDoc();
		FILL(other);
		other.Select("Hangar");
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (floating)
		{
			tree.dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(tree.dock->windowHandle()));
		}
		QWindow * window = tree.list->window()->windowHandle();
		auto at = [&](const char * name) { return tree.list->viewport()->mapTo(tree.list->window(), tree.list->visualRect(tree.Row(name)).center()); };
		QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at("Tower") + QPoint(0, 3 * tree.list->visualRect(tree.Row("Tower")).height()));		// beside the rows
		QTest::mouseMove(window, at("Hangar"));
		QTest::mouseMove(window, at("Taxi"));
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		doc.w->DispatchHandleCommand(gui_Close);
		QVERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
		QTest::mouseRelease(ImplOf(other.w)->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));		// else QTest thinks that it is still down
		Hierarchy left(other);
		QVERIFY(left.IsOnly("Hangar"));
	}

	void treeInModeratorMode()								// the map goes to what is selected
	{
		KeepSettings keep;
		gModeratorMode = 1;
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		double before[4], after[4];
		map->GetMapVisibleBounds(before[0], before[1], before[2], before[3]);
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Hangar"); }), QStringList("Change Selection"));
		map->GetMapVisibleBounds(after[0], after[1], after[2], after[3]);
		QVERIFY(after[2] - after[0] < (before[2] - before[0]) / 10);
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));		// then nothing is selected
		QCOMPARE(tree.Selected().size(), size_t(0));
		QVERIFY(doc.IsOpen());
	}

	void mapModes()											// each has a command and a line in the View menu
	{
		Doc doc = NewDoc();
		const WED_MapPane * map = doc.w->GetMapPane();
		const struct { int cmd, tab; const char * name; } modes[] = {
			{ wed_MapSelection,		tab_Selection,	"Selection" },
			{ wed_MapPavement,		tab_Pavement,	"Pavement" },
			{ wed_MapATC,			tab_ATC,		"Taxi Routes" },
			{ wed_MapLights,		tab_Lights,		"Lights and Markings" },
			{ wed_Map3D,			tab_3D,			"3D Objects" },
			{ wed_MapExclusions,	tab_Exclusions,	"Exclusions and Boundaries" },
			{ wed_MapTexture,		tab_Texture,	"Texture" } };
		QCOMPARE(int(std::size(modes)), int(tab_Count));

		auto text = [](const QAction * a) { return a->text().remove('&'); };
		auto submenu = [&](const QList<QAction *>& actions, const char * name) -> QMenu *
		{
			for (QAction * a : actions) if (text(a) == name) return a->menu();
			return nullptr;
		};
		QMenu * view = submenu(qobject_cast<QMenuBar *>(ImplOf(doc.w)->menuWidget())->actions(), "View");
		QVERIFY(view);
		QStringList submenus;								// with their first line, as they are attached by a counted index
		for (QAction * a : view->actions()) if (a->menu()) submenus << text(a) + ": " + text(a->menu()->actions().at(0));
		QCOMPARE(submenus, QStringList({ "Pavement Transparency: None", "Object Density: 1 Default/Minimum", "Map Mode: Selection",
			"Slippy Map: None", "3D Preview Window: Toggle Window" }));
		QMenu * menu = submenu(view->actions(), "Map Mode");
		QCOMPARE(menu->actions().size(), int(tab_Count));

		auto isOnly = [&](int tab)
		{
			QCOMPARE(map->GetTabFilterMode(), tab);
			emit menu->aboutToShow();
			for (int n = 0; n < tab_Count; ++n)
			{
				string name;
				int check = 0;
				QCOMPARE(doc.w->DispatchCanHandleCommand(modes[n].cmd, name, check), 1);
				QCOMPARE(check, int(modes[n].tab == tab));
				QCOMPARE(text(menu->actions()[n]), QString(modes[n].name));
				QVERIFY(menu->actions()[n]->isEnabled());
				QCOMPARE(menu->actions()[n]->isChecked(), modes[n].tab == tab);
			}
			emit menu->aboutToHide();
		};
#define IS_ONLY(tab)	do { isOnly(tab); if (QTest::currentTestFailed()) return; } while (0)
		IS_ONLY(tab_Selection);
		for (int n = tab_Count - 1; n >= 0; --n)
		{
			QCOMPARE(doc.w->DispatchHandleCommand(modes[n].cmd), 1);
			IS_ONLY(modes[n].tab);
		}
		for (int n = tab_Count - 1; n >= 0; --n)
		{
			menu->actions()[n]->trigger();
			QTRY_COMPARE(map->GetTabFilterMode(), modes[n].tab);
			IS_ONLY(modes[n].tab);
		}
#undef IS_ONLY
		QVERIFY(!doc.d->GetArchive()->IsDirty());
	}

	void treeCommandsOfModerator_data()
	{
		QTest::addColumn<bool>("key");
		QTest::newRow("mouse") << false;
		QTest::newRow("key") << true;
	}
	void treeCommandsOfModerator()							// which tab the map gets, and the window goes away in the first command
	{
		QFETCH(bool, key);
		KeepSettings keep;
		struct Commands : public GUI_Commander {
			Commands(void) : GUI_Commander(nullptr) { }
			int		HandleCommand(int command) override
			{
				all.push_back(command);
				if (on_command) std::exchange(on_command, nullptr)();
				return 1;
			}
			int		CanHandleCommand(int, string&, int&) override	{ return 1; }
			vector<int>					all;
			std::function<void(void)>	on_command;
		} commands;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Group", "props": {"hierarchy.name": "Ramp Starts"}},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Gate", "point.latitude": 42.0, "point.longitude": -71.0}}])"), string());
		const int bounds[4] = { 50, 50, 650, 850 };
		TestWindow * window = new TestWindow(bounds);
		window->AddPanel("library", "Library", xwin_panel_left, 300, new QWidget);
		WED_HierarchyPanel * panel = new WED_HierarchyPanel(window, &commands, doc.d->GetArchive(), doc.d);
		QPointer<QDockWidget> dock = ImplOf(window)->findChild<QDockWidget *>("hierarchy");
		QTRY_VERIFY(!dock->widget()->isVisible());			// the library covers it
		ToFront(dock);
		QTreeView * list = dock->findChild<QTreeView *>();
		WED_HierarchyModel * model = static_cast<WED_HierarchyModel *>(list->model());
		auto click = [&](const char * name) { Library::Click(list->viewport(), list->visualRect(model->Find(doc.Find(name)->GetID())).center()); };
		click("Hangar");
		QVERIFY(commands.all.empty());						// only a moderator's
		gModeratorMode = 1;
		for (const char * name : { "Gate", "Ramp Starts" })
		{
			commands.all.clear();
			click(name);
			QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection, wed_MapATC }));
		}
		commands.all.clear();
		click("Hangar");
		QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection, wed_MapSelection }));

		commands.all.clear();
		commands.on_command = [&] { delete panel; delete window; };
		if (key)
		{
			QTRY_VERIFY(list->hasFocus());
			QTest::keyClick(list, Qt::Key_Down);
		}
		else click("Taxi");
		QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection }));
		QTRY_VERIFY(!dock);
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
		lib.packs->setCurrentText("Newly Released Items");
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));
	}

	void libraryKeepsItsStateOverRebuild_data()
	{
		QTest::addColumn<QString>("why");
		for (const char * w : { "scan", "other library" }) QTest::newRow(w) << w;
	}
	void libraryKeepsItsStateOverRebuild()				// and the map and the preview keep theirs
	{
		QFETCH(QString, why);
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		for (const char * folder : { "Library", "test", "b" }) lib.Toggle(folder);
		lib.Pick("three.fac");
		Preview preview(doc);
		QCOMPARE(preview.variant->text(), QString("1/2"));
		Library::Click(preview.variant, preview.variant->rect().center());
		QCOMPARE(preview.variant->text(), QString("2/2"));
		WED_MapPane * pane = doc.w->GetMapPane();
		const int marquee = pane->CountTools() - 1;
		pane->SetCurrentTool(marquee);
		const int row = lib.Cell("b").height();
		lib.dock->setFixedHeight(lib.dock->height() - lib.list->viewport()->height() + 3 * row);
		QTRY_COMPARE(lib.list->viewport()->height() / row, 3);
		lib.list->verticalScrollBar()->setValue(lib.list->verticalScrollBar()->maximum());
		const QStringList rows({ "Local", "Library", "test", "a", "b", "three.fac" });
		QCOMPARE(lib.Rows(), rows);
		const int scrolled = lib.list->verticalScrollBar()->value();
		QVERIFY(scrolled > 0);

		if (why == "scan")	gPackageMgr->Rescan(true);
		else				lib.packs->setCurrentText("TestLib");
		QCOMPARE(lib.Rows(), rows);
		QCoreApplication::processEvents();
		QCOMPARE(lib.list->verticalScrollBar()->value(), scrolled);
		QVERIFY(lib.IsSelected("three.fac"));
		QCOMPARE(pane->GetCurrentTool(), marquee);
		QCOMPARE(preview.variant->text(), QString("2/2"));

		// A library without it: nothing is marked, and it is there again afterwards
		lib.packs->setCurrentText("Laminar Library");
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library" }));
		lib.packs->setCurrentText("All Libraries");
		lib.field->setText("three");
		QVERIFY(lib.IsSelected("three.fac"));
		QCOMPARE(pane->GetCurrentTool(), marquee);
		QCOMPARE(preview.variant->text(), QString("2/2"));
	}

	void librarySearchLeavesSelectedItemInView()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.field->setText("  two\tTHREE ");					// either word, in the whole path
		QCOMPARE(lib.Rows(), QStringList({ "Library", "test", "a", "two.obj", "b", "three.fac" }));
		lib.Toggle("a");
		QCOMPARE(lib.Rows(), QStringList({ "Library", "test", "a", "b", "three.fac" }));
		lib.Toggle("a");
		lib.Pick("two.obj");
		lib.field->setText("three");							// it isn't in there
		QCOMPARE(lib.Rows(), QStringList({ "Library", "test", "b", "three.fac" }));
		lib.field->clear();
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library", "test", "a", "one.obj", "two.obj", "b" }));
		QVERIFY(lib.IsSelected("two.obj"));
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

	void libraryShowsIcons()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.field->setText("one");
		QVERIFY2(lib.list->columnWidth(1) < 10, qPrintable(QString::number(lib.list->columnWidth(1))));					// the names need the room
		lib.field->setText("three");
		const QModelIndex icons = lib.Index("three.fac").siblingAtColumn(1);
		QPalette colors = lib.list->palette();
		for (QColor text : { colors.color(QPalette::Text), QColor(Qt::red) })		// it can change while WED runs
		{
			colors.setColor(QPalette::Text, text);
			lib.list->setPalette(colors);
			const QImage var = icons.data(Qt::DecorationRole).value<QPixmap>().toImage();
			QCOMPARE(var.size(), QSize(20, 15));
			int solid = 0;
			for (int y = 0; y < var.height(); ++y)
				for (int x = 0; x < var.width(); ++x)
					if (var.pixelColor(x, y).alpha() == 255 && ++solid) QCOMPARE(var.pixelColor(x, y), text);
			QVERIFY(solid > 5);
		}
		QCOMPARE(icons.data(Qt::ToolTipRole).toString(), QString("Varies randomly"));
		QVERIFY(lib.list->columnWidth(1) >= 20 && lib.list->columnWidth(1) < 40);

		ExtraLibrary extra({ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT_SEASON sum test/c/four.obj four.obj\n" } });
		lib.field->setText("four");
		QCOMPARE(lib.Index("four.obj").siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Varies seasonally"));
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
		Preview preview(doc);
		QTest::qWait(50);
		lib.Toggle("Library");								// it opens again
		Library::Click(preview.view, QPoint(preview.view->width() / 4, preview.view->height() / 4));		// the first one
		QVERIFY(lib.IsSelected("one.obj"));
		QVERIFY(lib.list->viewport()->rect().contains(lib.list->visualRect(lib.Index("one.obj"))));
	}

	// Wherever in the panel: a name is saved in one step, a line choice is cancelled
	void clickInLibraryEndsEdit_data()
	{
		QTest::addColumn<QString>("where");
		for (const char * w : { "row", "below the rows", "scroll bar", "search", "libraries", "margin", "title", "strip", "strip, floating", "preview", "preview's title", "hierarchy" })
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
			lib.field->setText(".");
			QTRY_VERIFY(lib.list->model()->rowCount() > 0);
			lib.list->setFixedHeight(2 * lib.list->sizeHintForRow(0));		// so that it needs one, whatever the font is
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
				QTRY_VERIFY(!QApplication::activePopupWidget());		// the Mac's style flashes the row first
			}
			else if (where == "margin")				Library::Click(box, QPoint(1, 1));
			else if (where == "hierarchy")			Hierarchy(doc).Click("Taxi");
			else if (where.startsWith("strip"))
			{
				const bool shown = lib.dock->isVisible();
				QVERIFY(lib.ClickStrip());
				QCOMPARE(lib.dock->isVisible(), !shown);
			}
			else if (where == "preview")
			{
				Preview preview(doc);
				Library::Click(preview.view, preview.view->rect().center());
			}
			else if (where == "preview's title")
			{
				QDockWidget * dock = Preview(doc).dock;
				Library::Click(dock, QPoint(dock->width() / 3, dock->widget()->y() / 2));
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
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_LineEnumSet; });
		QVERIFY(!cell.isNull());
		Click(doc, cell);
		QVERIFY(FindEditor<WED_Line_Selector>(doc));
		doc.Key(Qt::Key_Down);
		click();
		QVERIFY(!FindEditor<WED_Line_Selector>(doc));
		QVERIFY(doc.Content() == before);
	}

	// The clicks of the MCP server
	void mousePanel()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		XWinQtImpl * im = ImplOf(doc.w);
		auto click = [&](QWidget * widget, const QPoint& p, int flags = 0)
		{
			const QPoint at = widget->mapTo(im, p);
			return doc.w->MousePanel({ { at.x(), at.y() } }, 0, flags);
		};
		lib.packs->setCurrentText("All Libraries");

		QRect r = lib.Cell("Library");
		QVERIFY(click(lib.list->viewport(), QPoint(r.left() - lib.list->indentation() / 2, r.center().y())));
		QCOMPARE(lib.Rows(), QStringList({ "Local", "Library", "test" }));
		QVERIFY(click(lib.list->viewport(), lib.Cell("Library").center()));
		QVERIFY(lib.IsSelected("Library"));
		QVERIFY(lib.list->hasFocus());
		QVERIFY(click(lib.list->viewport(), lib.Cell("Library").center(), gui_ControlFlag));		// takes it out of the selection
		QVERIFY(!lib.IsSelected("Library"));
		QVERIFY(click(lib.field, lib.field->rect().center()));
		QVERIFY(lib.field->hasFocus());

		QVERIFY(!click(lib.packs, lib.packs->rect().center()));				// these would open a popup
		if (QWidget * bar = im->menuWidget(); bar && bar->height()) QVERIFY(!click(bar, QPoint(10, bar->height() / 2)));
		QVERIFY(!QApplication::activePopupWidget());
		QMenu popup;
		popup.addAction("x");
		popup.popup(QPoint(0, 0));
		QVERIFY(!click(lib.list->viewport(), lib.Cell("Library").center()));
		QVERIFY(popup.isVisible());
		popup.close();
		QDialog dialog;
		dialog.setModal(true);
		dialog.show();
		QVERIFY(!click(lib.list->viewport(), lib.Cell("Library").center()));
		dialog.close();
		QVERIFY(!lib.IsSelected("Library"));

		QAbstractButton * close = lib.dock->findChild<QAbstractButton *>("qt_dockwidget_closebutton");
		QVERIFY(close);
		QVERIFY(click(close, close->rect().center()));
		QVERIFY(!lib.dock->isVisible());
		QVERIFY(lib.StripButton());
		QVERIFY(click(lib.StripButton(), lib.StripButton()->rect().center()));
		QVERIFY(lib.dock->isVisible());
	}

	void mousePanelRefusesMenuButtons()
	{
		Doc doc = NewDoc();
		TestPanel p(doc);
		QToolButton * button = new QToolButton;
		p.box->layout()->addWidget(button);
		QTest::qWait(50);
		int clicks = 0;
		connect(button, &QToolButton::clicked, button, [&] { ++clicks; });
		XWinQtImpl * im = ImplOf(doc.w);
		auto click = [&]
		{
			const QPoint at = button->mapTo(im, button->rect().center());
			return doc.w->MousePanel({ { at.x(), at.y() } }, 0, 0);
		};
		QVERIFY(click());
		QCOMPARE(clicks, 1);
		QMenu menu;
		menu.addAction("x");
		QAction with_menu("y"), other("z");
		with_menu.setMenu(&menu);
		button->setMenu(&menu);
		QVERIFY(!click());
		button->setMenu(nullptr);
		QVERIFY(click());
		button->setDefaultAction(&with_menu);
		QVERIFY(!click());
		with_menu.setMenu(nullptr);
		QVERIFY(click());
		button->addAction(&other);							// Qt makes a menu of these
		QVERIFY(!click());
		QVERIFY(!QApplication::activePopupWidget());
	}

	// The keys of the MCP server
	void keyPanel()
	{
		Doc doc = NewDoc();
		FILL(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		auto key = [&](int code, int vk, int flags = 0) { return doc.w->KeyPanel(code, vk, flags); };
		im->content->setFocus();
		QCOMPARE(key('m', GUI_VK_M), int(xwin_key_no_panel));

		Hierarchy tree(doc);
		tree.Click("Hangar");
		QVERIFY(tree.list->hasFocus());
		QCOMPARE(NewSteps(doc, [&] { QCOMPARE(key(GUI_KEY_DOWN, GUI_VK_DOWN), int(xwin_key_used)); }), QStringList("Change Selection"));
		QVERIFY(tree.IsOnly("Tower"));
		QCOMPARE(key(0, GUI_VK_HOME), int(xwin_key_used));
		QVERIFY(!tree.IsOnly("Tower"));
		tree.Click("Tower");
		auto rename = [&]
		{
			if (APL)	key(GUI_KEY_RETURN, GUI_VK_RETURN);
			else		QCOMPARE(key(0, GUI_VK_F2), int(xwin_key_used));
			QVERIFY(tree.Editor());
			QCOMPARE(key('Q', GUI_VK_Q, gui_ShiftFlag), int(xwin_key_used));
			QCOMPARE(key('x', GUI_VK_X), int(xwin_key_used));
			QCOMPARE(tree.Editor()->text(), QString("Qx"));
			key(GUI_KEY_RETURN, GUI_VK_RETURN);				// writes it from the event loop
			QTRY_VERIFY(doc.Find("Qx"));
		};
		const QStringList steps = NewSteps(doc, rename);
		if (QTest::currentTestFailed()) return;
		QCOMPARE(steps, QStringList("Change Name"));
		QVERIFY(!tree.Editor() && !XQtKeyTracker::Get().IsDown(GUI_VK_X) && !XQtKeyTracker::Get().IsDown(GUI_VK_RETURN));

		// A menu's shortcut comes first, as from a real keyboard. But Alt and a letter would open a menu, and no key or click would work until it is closed.
		QCOMPARE(key('z', GUI_VK_Z, gui_ControlFlag), int(xwin_key_used));
		QVERIFY(doc.Find("Tower") && !doc.Find("Qx"));
		QCOMPARE(key('f', GUI_VK_F, gui_OptionAltFlag), int(xwin_key_refused));
		QCOMPARE(key('f', GUI_VK_F, gui_OptionAltFlag | gui_ControlFlag), int(xwin_key_refused));	// AltGr on Windows, which types
		QVERIFY(!QApplication::activePopupWidget());
		tree.Click("Hangar");
		QCOMPARE(key(GUI_KEY_DELETE, GUI_VK_DELETE), int(xwin_key_used));
		QVERIFY(!doc.Find("Hangar"));

		Library lib(doc);
		lib.Click(lib.field, lib.field->rect().center());
		QVERIFY(lib.field->hasFocus());
		const string before = doc.Content();
		for (int c : { 'm', '1', ' ', ',', '.' }) QCOMPARE(key(c, c == ',' ? GUI_VK_COMMA : c == '.' ? GUI_VK_PERIOD : toupper(c)), int(xwin_key_used));
		QCOMPARE(lib.field->text(), QString("m1 ,."));
		QCOMPARE(key(GUI_KEY_BACK, GUI_VK_BACK), int(xwin_key_used));
		QCOMPARE(key(GUI_KEY_LEFT, GUI_VK_LEFT), int(xwin_key_used));
		QCOMPARE(key(GUI_KEY_DELETE, GUI_VK_DELETE), int(xwin_key_used));
		QCOMPARE(lib.field->text(), QString("m1 "));
		QCOMPARE(key(GUI_KEY_TAB, GUI_VK_TAB), int(xwin_key_used));
		QVERIFY(!lib.field->hasFocus());
		lib.field->setFocus();

		QMenu popup;
		popup.addAction("x");
		popup.popup(QPoint(0, 0));
		QCOMPARE(key('m', GUI_VK_M), int(xwin_key_refused));
		popup.close();
		QDialog dialog;
		dialog.setModal(true);
		dialog.show();
		QCOMPARE(key('m', GUI_VK_M), int(xwin_key_refused));
		dialog.close();
		QCOMPARE(lib.field->text(), QString("m1 "));

		lib.packs->setFocus();
		if (lib.packs->hasFocus())							// not on the Mac, if its settings leave boxes out
		{
			QCOMPARE(key(' ', GUI_VK_SPACE), int(xwin_key_refused));
			QCOMPARE(key(GUI_KEY_DOWN, GUI_VK_DOWN), int(xwin_key_refused));
		}
		QVERIFY(!QApplication::activePopupWidget());
		QVERIFY(doc.Content() == before);

		im->content->setFocus();
		QCOMPARE(key(GUI_KEY_DELETE, GUI_VK_DELETE), int(xwin_key_no_panel));

		// The widget goes away with the press
		TestPanel p(doc);
		struct Goes : QWidget { void keyPressEvent(QKeyEvent *) override { delete this; } };
		QPointer<QWidget> goes(new Goes);
		p.box->layout()->addWidget(goes);
		goes->setFocusPolicy(Qt::StrongFocus);
		QTRY_VERIFY(goes->isVisible());
		goes->setFocus();
		QVERIFY(im->focusWidget() == goes);
		key('m', GUI_VK_M);
		QVERIFY(!goes && !XQtKeyTracker::Get().IsDown(GUI_VK_M));	// its release has nowhere to go
	}

	void keyPanelBehindAnother()							// Qt runs the shortcuts of the window that is active, whatever widget gets the key
	{
		Doc a = NewDoc();
		FILL(a);
		Doc b = NewDoc();
		FILL(b);
		Hierarchy tree(b);
		tree.Click("Hangar");
		Front(a);
		QTRY_COMPARE(QApplication::activeWindow(), ImplOf(a.w));
		QVERIFY(ImplOf(b.w)->focusWidget() == tree.list);
		const string in_a = a.Content(), in_b = b.Content();
		QCOMPARE(b.w->KeyPanel('z', GUI_VK_Z, gui_ControlFlag), int(xwin_key_refused));
		QCOMPARE(b.w->KeyPanel('w', GUI_VK_W, gui_ControlFlag), int(xwin_key_refused));
		QTest::qWait(50);
		QVERIFY(a.IsOpen() && b.IsOpen());
		QVERIFY(a.Content() == in_a && b.Content() == in_b);
		QCOMPARE(b.w->KeyPanel(GUI_KEY_DOWN, GUI_VK_DOWN, 0), int(xwin_key_used));
		QVERIFY(tree.IsOnly("Tower"));

		// A floating panel of the document has its shortcuts too
		Library lib(b);
		lib.dock->setFloating(true);
		QTRY_VERIFY(tree.list->isVisible());				// the library was in front of it
		Front(b);
		tree.list->setFocus();
		lib.dock->activateWindow();
		QTRY_COMPARE(QApplication::activeWindow(), lib.dock);
		QVERIFY(ImplOf(b.w)->focusWidget() == tree.list);
		QVERIFY(b.w->KeyPanel('z', GUI_VK_Z, gui_ControlFlag) != xwin_key_refused);
		QVERIFY(tree.IsOnly("Hangar"));
		QVERIFY(a.Content() == in_a);
	}

	void mousePanelDrags()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("three.fac");
		Preview preview(doc);
		QTest::qWait(100);										// the text below takes its room
		XWinQtImpl * im = ImplOf(doc.w);
		auto at = [&](QWidget * widget, int dx = 0, int dy = 0)
		{
			const QPoint p = widget->mapTo(im, widget->rect().center()) + QPoint(dx, dy);
			return make_pair(p.x(), p.y());
		};
		const QString text = preview.info->text();
		const QImage picture = preview.view->grabFramebuffer();
		QVERIFY(doc.w->MousePanel({ at(preview.view), at(preview.view, 20, 0), at(preview.view, 40, -10) }, 0, 0));		// turns it
		QCOMPARE(preview.info->text(), text);
		QVERIFY(preview.view->grabFramebuffer() != picture);
		QVERIFY(doc.w->MousePanel({ at(preview.view) }, 1, 0));
		QCOMPARE(preview.info->text(), text);
		QVERIFY(doc.w->MousePanel({ at(preview.view), at(preview.view, 40, -40) }, 1, 0));								// its size
		QVERIFY(preview.info->text() != text);
		QVERIFY(!QApplication::activePopupWidget());
		QVERIFY(doc.w->MousePanel({ at(lib.field) }, 0, 0));
		QVERIFY(doc.w->MousePanel({ at(preview.view) }, 1, 0));
		QVERIFY(!QApplication::activePopupWidget());			// Qt gives the menu event to the widget that had the mouse before

		QWidget * list = lib.list->viewport();
		QVERIFY(!doc.w->MousePanel({ at(list) }, 1, 0));
		QVERIFY(!doc.w->MousePanel({ at(list), at(list, 0, 10) }, 0, 0));
		QVERIFY(!doc.w->MousePanel({ at(list), at(preview.view) }, 0, 0));
		QVERIFY(!doc.w->MousePanel({ at(im->content), at(preview.view) }, 0, 0));
		QVERIFY(!doc.w->MousePanel({ }, 0, 0));
		QVERIFY(lib.IsSelected("three.fac"));
	}

	// As the MCP server does it: these clicks on the OpenGL area don't come through Qt
	void mousePanelEndsEachEdit()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		XWinQtImpl * im = ImplOf(doc.w);
		doc.Select("Taxi");
		QTest::qWait(50);
		string name = "Taxi";
		for (const char * next : { "Q", "Z", "Y" })
		{
			const QPoint cell = FindCell(doc, [&](const GUI_CellContent& c, const string&) { return c.text_val == name; });
			QVERIFY(!cell.isNull());
			const QPoint at = im->content->mapFrom(im, cell);
			for (int kind : { GUI_Window::synth_down, GUI_Window::synth_up })
				doc.w->SynthMouse(kind, at.x(), im->content->height() - at.y(), 0);
			QVERIFY(im->content->hasFocus());
			doc.w->DispatchKeyPress(next[0], next[0], gui_DownFlag);
			name = next;											// in place of the whole text
			QVERIFY(!doc.Find(name));								// still being typed
			const QPoint row = lib.list->viewport()->mapTo(im, lib.Cell("Library").center());
			QVERIFY(doc.w->MousePanel({ { row.x(), row.y() } }, 0, 0));
			QVERIFY2(doc.Find(name), name.c_str());
			QVERIFY(lib.list->hasFocus());
		}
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
		if (place == "floating")
		{
			QVERIFY(QTest::qWaitForWindowExposed(lib.dock->windowHandle()));
			WaitForSystem(lib.dock);
		}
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
				WaitForSystem(lib.dock);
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

		// The list and the box search with letters
		lib.Pick("Library");
		QTRY_VERIFY(lib.list->hasFocus());
		doc.Type("lv");
		QVERIFY(lib.IsSelected("Local"));
		QCOMPARE(pane->GetCurrentTool(), tool);
	}

	void libraryKeepsUnusedKeys_data()
	{
		QTest::addColumn<QString>("place");
		QTest::newRow("docked") << "left";
		QTest::newRow("floating") << "floating";
	}
	void libraryKeepsUnusedKeys()					// only shortcuts of the menus go to the document
	{
		QFETCH(QString, place);
		SetDefaultWindow(1000, 640);						// room for the map beside the panels
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		doc.Select("Taxi");
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.Type("m");
		lib.Place(place);
		QWindow * window = lib.list->window()->windowHandle();
		auto try_keys = [&]
		{
			if (place == "floating")
			{
				lib.dock->activateWindow();
				QVERIFY(QTest::qWaitForWindowActive(lib.dock));
				QTRY_VERIFY(QApplication::activeWindow() == lib.dock);		// for Qt it is active earlier, with its window
			}
			lib.list->setFocus();
			QTRY_VERIFY(lib.list->hasFocus());
			const string before = doc.Content();
			const int tool = pane->GetCurrentTool();
			for (Qt::Key k : { Qt::Key_Delete, Qt::Key_Backspace, Qt::Key_Escape, Qt::Key_Return, Qt::Key_V })
			{
				QTest::keyClick(window, k);
				QVERIFY2(doc.Content() == before, qPrintable(QKeySequence(k).toString()));
				QCOMPARE(pane->GetCurrentTool(), tool);
			}
		};
		try_keys();
		if (QTest::currentTestFailed()) return;
		QTest::keyPress(window, Qt::Key_Shift);				// for a tool, with the mouse over the map
		QVERIFY(XWin::LiveModifiers() & gui_ShiftFlag);
		QTest::keyRelease(window, Qt::Key_Shift);
		for (int n = 0; n < 2; ++n) QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);		// the selection, and Clear
		QVERIFY(doc.Find("Hangar"));

		// With a shape that isn't finished
		int taxiway = 0, b[4];
		while (!pane->GetNthTool(taxiway) || string(pane->GetNthTool(taxiway)->GetToolName()) != "Taxiway") ++taxiway;
		pane->SetCurrentTool(taxiway);
		pane->GetMap()->GetBounds(b);
		const QPoint c = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const vector<QPoint> shape({ c, c + QPoint(80, 0), c + QPoint(80, 60) });
		auto click = [&](const vector<QPoint>& points)
		{
			if (place == "floating") Front(doc);
			for (QPoint p : points) QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, p);
			QVERIFY(ImplOf(doc.w)->content->hasFocus());
		};
		const string before = doc.Content();
		click(shape);
		try_keys();
		if (QTest::currentTestFailed()) return;

		// After a click on the map they work there
		click({ c + QPoint(0, 60) });
		doc.Key(Qt::Key_Backspace);
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Content() != before);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(doc.Content() == before);
		click(shape);
		doc.Key(Qt::Key_Escape);
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Content() == before);
		doc.Type("v");
		QCOMPARE(string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()), string("Vertex"));
		doc.Select("Taxi");
		doc.Key(Qt::Key_Delete);
		QVERIFY(!doc.Find("Taxi"));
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
		QPointer<QAbstractItemModel> model(lib.list->model());
		if (how == "box")				CloseBox(doc.w);
		else if (how == "shortcut")		doc.Key(Qt::Key_W, Qt::ControlModifier);
		else
		{
			doc.d->TryClose();
			QVERIFY(!model || !model->rowCount());				// the widgets are still there, but nothing that asks the library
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
		const int stored = min(1500, QGuiApplication::primaryScreen()->availableGeometry().width() - 50);
		Doc doc = NewDoc();
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/width", to_string(stored) }, { "window/height", "800" }, { "window/main_split", "300" }, { "window/main_split2", to_string(stored - 500) } });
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
		QCOMPARE(shows.log, QStringList(QString::number(stored)));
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
		const int width = min(1500, QGuiApplication::primaryScreen()->availableGeometry().width() - 50), panel = min(900, width - 350);
		QVERIFY(panel > 300);
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/width", to_string(width) }, { "window/height", "800" }, { "window/main_split", "300" }, { "window/main_split2", to_string(width - 500) } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		Library wide(doc);
		QVERIFY(wide.IsThere());
		ImplOf(doc.w)->resizeDocks({ wide.dock }, { panel }, Qt::Horizontal);
		QTRY_COMPARE(wide.dock->width(), panel);
		CloseAll();
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTRY_COMPARE(ImplOf(doc.w)->findChild<QDockWidget *>("library")->width(), panel);		// though a window starts smaller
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
		WaitUntilOpened(doc);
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
		const int wide = min(1200, ImplOf(doc.w)->width() - 50);			// a small screen has less room
		ImplOf(doc.w)->resize(wide, ImplOf(doc.w)->height() - 40);
		QTRY_COMPARE(ImplOf(doc.w)->width(), wide);
		QTest::qWait(300);
		const int right = ImplOf(doc.w)->size[0] - split->GetSplitPoint();
		for (int n = 0; n < 2; ++n)
			for (const char * where : { "closed", "back", "floating", "back", "right", "back" })
			{
				if (!strcmp(where, "back"))	doc.w->ShowAllPanels();
				else						lib.Place(where);
				QTRY_COMPARE(ImplOf(doc.w)->size[0] - split->GetSplitPoint(), right);
				QStringList now = saved();
				QCOMPARE(now[2], QString::number(wide));
				QCOMPARE(now[5].toInt(), wide - right);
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
		QTest::newRow("contradictory") << QStringList({ "1000", "600", "600", "550", "450", "300" }) << QSize() << 0 << QStringList({ "450", "300" });
		// On a screen without room for those
		QTest::newRow("narrower, small") << QStringList({ "960", "600", "320", "640", "300", "200" }) << QSize(620, 600) << 0 << QStringList();
		QTest::newRow("lower, small") << QStringList({ "960", "600", "192", "640", "300", "550" }) << QSize(960, 400) << 0 << QStringList({ "192", "-50" });
		QTest::newRow("dragged, small") << QStringList({ "960", "600", "400", "640", "300", "200" }) << QSize() << 200 << QStringList();
	}
	void splittersFitAfterResize()
	{
		QFETCH(QStringList, stored);
		QFETCH(QSize, resized);
		QFETCH(int, drag);
		QFETCH(QStringList, expected);
		NEED_SCREEN(stored[0].toInt(), stored[1].toInt());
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
		WaitUntilOpened(doc);
		auto right = [&] { return ImplOf(doc.w)->size[0] - FindPane<GUI_Splitter>(doc.w)->GetSplitPoint(); };
		if (resized.isValid())
		{
			ImplOf(doc.w)->resize(resized);
			QTRY_COMPARE(ImplOf(doc.w)->width(), resized.width());
			QTest::qWait(300);
		}
		if (drag)
		{
			drag = min(drag, FindPane<GUI_Splitter>(doc.w)->GetSplitPoint() - 100);		// on a small screen the map is narrower than that
			QVERIFY(drag >= 100);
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
			QVERIFY(now[4] >= 0 && now[4] <= now[1] - 100);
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
		const QSize screen = QGuiApplication::primaryScreen()->availableGeometry().size();
		const bool halved = screen.width() < 1800 || screen.height() < 900;		// then all at about half the size
		auto scaled = [=](int w) { return halved ? w / 2 : w; };
		auto wide = [=](int w) { return (halved ? 1000 : 1800) - scaled(1800 - w); };		// how wide the window gets, for the names
		const QStringList usual = halved ? QStringList({ "1000", "600", "160", "660", "300", "200" }) : QStringList({ "1800", "900", "300", "1200", "450", "300" }), large({ "9000", "5000", "4000", "5000", "2500", "1666" }),
			strip = halved ? QStringList({ "1000", "600", "160", "950", "300", "200" }) : QStringList({ "1800", "900", "300", "1750", "450", "300" });
		for (const char * p : { "closed", "left", "floating" })
		{
			for (int w : { 1300, 1100, 850 }) QTest::addRow("%s, %d", p, wide(w)) << p << usual << QSize(scaled(1800 - w), 0) << "" << 0;
			QTest::addRow("%s, lower", p) << p << usual << QSize(0, halved ? 200 : 400) << "" << 0;
			QTest::addRow("%s, larger than the screen", p) << p << large << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, wider than the screen", p) << p << QStringList({ "9000", "900", "300", "600", "450", "300" }) << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, half as wide", p) << p << QStringList({ "4000", "900", "100", "150", "450", "300" }) << QSize(100, 100) << "" << 0;
			QTest::addRow("%s, %d, dragged", p, wide(850)) << p << usual << QSize(scaled(950), 0) << "" << -40;
		}
		QTest::addRow("left, %d, dragged wider", wide(850)) << "left" << usual << QSize(scaled(950), 0) << "" << 20;
		QTest::addRow("closed, %d, dragged", wide(1100)) << "closed" << usual << QSize(scaled(700), 0) << "" << 60;
		QTest::newRow("larger than the screen, dragged") << "closed" << large << QSize(100, 100) << "" << scaled(300);
		QTest::newRow("docked and closed") << "closed" << usual << QSize(scaled(900), 0) << "dock" << 0;
		QTest::newRow("opened by the mouse") << "closed" << strip << QSize(scaled(300), 0) << "hover" << 0;
	}
	void splittersComeBack()								// with the size of the window, except for one the user has dragged
	{
		QFETCH(QString, panel);
		QFETCH(QStringList, stored);
		QFETCH(QSize, by);
		QFETCH(QString, then);
		QFETCH(int, drag);
		NEED_SCREEN(1000, 600);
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
		WaitUntilOpened(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		auto right = [&] { return im->size[0] - split->GetSplitPoint(); };
		auto resize = [&](QSize to)
		{
			im->resize(to);
			QTRY_COMPARE(im->QWidget::size(), to);
			QTRY_COMPARE(QSize(im->size[0], im->size[1]), im->content->size());
			QTest::qWait(300);
			QCOMPARE(im->QWidget::size(), to);			// on X11 the window manager can refuse, and tells it late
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
		bool moved = false;
		QCOMPARE(saved(), stored);

		if (QGuiApplication::platformName() == "xcb" && opened.width() >= im->screen()->availableGeometry().width())
		{													// KWin has maximised it, perhaps only its width, and then keeps its size
			im->showMaximized();
			QTest::qWait(300);
			im->showNormal();
			QTRY_VERIFY(!im->isMaximized() && im->QWidget::size() != opened);
			QTest::qWait(300);
			moved = true;
		}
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
			if (stored[2] != "9000") QCOMPARE(now[5].toInt(), stored[2].toInt() - dragged);
			QVERIFY(now[5].toInt() < stored[5].toInt() == (dragged > right_before));
			now[4] = stored[4];
			now[5] = stored[5];
		}
		if (moved)											// not by the user
			for (int n = 0; n < 2; ++n) now[n] = stored[n];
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

	void oldHierarchySplitterStays()						// that of older versions, above the properties. This one has nothing there, so nothing here may change it.
	{
		NEED_SCREEN(1300, 900);
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "40" }, { "window/y_loc", APL ? "950" : "30" }, { "window/width", "1300" }, { "window/height", "900" },
						 { "window/main_split", "260" }, { "window/main_split2", "867" }, { "window/prop_split", "650" }, { "window/prev_split", "300" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		WaitUntilOpened(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		auto stored = [&] { doc.d->Save(); return atoi(Attribute(ReadFile(file), "window/prop_split").c_str()); };
		QCOMPARE(stored(), 650);
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QCOMPARE(stored(), 650);
		Library(doc).Place("closed");
		QTest::qWait(100);
		QCOMPARE(stored(), 650);
		auto resize = [&](int height)
		{
			im->resize(im->width(), height);
			QTRY_COMPARE(im->QWidget::height(), height);
			QTest::qWait(300);
		};
		const int height = im->QWidget::height(), other = height - im->size[1];		// that is the menu bar
		resize(780 + other);
		QCOMPARE(im->size[1], 780);
		QCOMPARE(stored(), 650);							// there is still room for a hierarchy above it
		for (int n = 0; n < 2; ++n)
		{
			resize(500 + other);
			QCOMPARE(stored(), 400);						// else an older version would show none
			resize(height);
			QCOMPARE(stored(), 650);
		}
		resize(500 + other);
		doc.d->Save();
		CloseAll();
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(300);
		QCOMPARE(stored(), 400);
	}

	void propertiesHaveTheWholeHeight()
	{
		Doc doc = NewDoc();
		FILL(doc);
		GUI_Splitter * split = FindPane<GUI_Splitter>(doc.w);
		int window[4], all[4], tabs[4], bar[4];
		doc.w->GUI_Pane::GetBounds(window);
		split->GetBounds(all);
		GUI_TabPane * pane = dynamic_cast<GUI_TabPane *>(split->GetNthChild(1));
		QVERIFY(pane);
		pane->GetBounds(tabs);
		doc.w->GetMapPane()->GetTopBar()->GetBounds(bar);
		QCOMPARE(tabs[1], window[1]);
		QCOMPARE(tabs[2], window[2]);
		QCOMPARE(tabs[3], bar[1]);
		QCOMPARE(tabs[3], all[3]);
		QVERIFY(!FindPane<GUI_Splitter>(split->GetNthChild(1)));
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
		QTest::addColumn<int>("maximized");
		QTest::newRow("on the screen") << QStringList { "200", APL ? "700" : "150", "700", "400" } << 0;
		QTest::newRow("at 0,0") << QStringList { "0", "0", "700", "400" } << 0;
		QTest::newRow("larger than the screen") << QStringList { "40", APL ? "700" : "30", "9000", "5000" } << 0;
		QTest::newRow("larger, with wide panes at the sides") << QStringList { "40", APL ? "700" : "30", "9000", "5000", "4000", "5000", "2500", "1666" } << 0;
		QTest::newRow("splitters of a wider window") << QStringList { "200", APL ? "700" : "150", "700", "400", "204", "1620", "585", "133" } << 0;
		QTest::newRow("half off the screen") << QStringList { "-300", APL ? "700" : "150", "700", "400" } << 0;
		QTest::newRow("off the screen") << QStringList { "99999", "99999", "700", "400" } << 0;
		// Lower than the screen, as one that is larger in both ways gets the size of a maximized one before it is maximized
		QTest::newRow("maximized on a wider screen") << QStringList { "40", APL ? "700" : "30", "9000", "800" } << 1;
		QTest::newRow("maximized on a wider screen, with wide panes") << QStringList { "40", APL ? "700" : "30", "9000", "800", "4000", "5000", "400", "266" } << 1;
	}
	void storedPlaceStays()						// until the user moves or resizes the window
	{
		QFETCH(QStringList, place);
		QFETCH(int, maximized);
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
		prefs["window/maximized"] = to_string(maximized);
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
		int right_x = 0;							// where the properties begin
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
			if (maximized) QTRY_VERIFY(im->isMaximized() && im->width() >= im->screen()->availableGeometry().width() - 2);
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
				if (b[3] - b[1] < 50) continue;
				++right;
				right_x = min(right_x, b[0]);
			}
			QCOMPARE(right, 1);						// the properties
			doc.Select("Taxi");
			doc.d->Save();
			CloseAll();
			QCOMPARE(stored(), place);
			if (maximized) QCOMPARE(Attribute(ReadFile(file), "window/maximized"), string("1"));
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

		if (w == 9000) NEED_SCREEN(1400, 700);		// wide panes on a small screen are stored in proportion, see WantedWidth
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		WaitUntilOpened(doc);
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
		if (place[4] == "4000")	scale = (double) w / ImplOf(doc.w)->size[0];
		QVERIFY2(fabs(moved - 60 * scale) <= 1 + scale, qPrintable(QString("moved by %1").arg(moved)));		// rounded at scale 1.5
		dragged[5] = place[5];
		QCOMPARE(dragged, place);

		if (ImplOf(doc.w)->isMaximized())			// KWin does that on X11 to a window that fills the screen when it appears
		{
			const QSize filled = ImplOf(doc.w)->geometry().size();
			ImplOf(doc.w)->showNormal();
			QTRY_VERIFY(ImplOf(doc.w)->geometry().size() != filled);	// Qt calls it normal at once. Until the system has answered it has the old size, and a resize gets lost.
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

	void maximizedOnTheSecondScreen()			// with a file whose window covers both (KWin makes it smaller at once): there it is as much where it was as on the first one
	{
		const QList<QScreen *> screens = QGuiApplication::screens();
		if (screens.size() < 2) QSKIP("needs two screens beside each other, see SCREENS in headless.sh");
		const QRect a = screens[0]->availableGeometry(), b = screens[1]->availableGeometry();
		QVERIFY(b.left() > a.left());
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		doc.d->Save();
		CloseAll();
		const string width = to_string(b.right() - a.left() - 200);
		SetPrefs(file, { { "window/x_loc", to_string(a.left() + 100) }, { "window/y_loc", APL ? "700" : "150" }, { "window/width", width }, { "window/height", "400" }, { "window/maximized", "0" } });
		Open(doc);
		if (!doc.w->HasKnownPosition()) QSKIP("the system places the window");
		XWinQtImpl * im = ImplOf(doc.w);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(300);
		im->windowHandle()->setGeometry(QRect(b.topLeft() + QPoint(100, 100), QSize(600, 400)));		// the system maximizes a window where most of it is
		QTRY_VERIFY(im->geometry().left() >= b.left());
		im->showMaximized();
		QTRY_VERIFY(im->isMaximized() && im->geometry().left() >= b.left() - 10 && im->geometry().width() >= b.width() - 2);
		doc.Select("Taxi");
		doc.d->Save();
		QCOMPARE(Attribute(ReadFile(file), "window/width"), width);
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
		QTRY_VERIFY(ImplOf(doc.w)->width() >= ImplOf(doc.w)->screen()->availableGeometry().width() - 2);
		QTest::qWait(1500);
		doc.Select("Taxi");
		doc.d->Save();
		string xml = ReadFile(file);
		int client[2];
		doc.w->GetClientSize(client, client + 1);
		QCOMPARE(atoi(Attribute(xml, "window/width").c_str()), client[0]);
		QCOMPARE(atoi(Attribute(xml, "window/height").c_str()), client[1]);
	}

	void fullScreenComesBackMaximized()				// the green button of a Mac gives a full screen
	{
		SetDefaultWindow(700, 400);
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		ImplOf(doc.w)->showFullScreen();
		QTRY_VERIFY(ImplOf(doc.w)->isFullScreen() && ImplOf(doc.w)->width() >= ImplOf(doc.w)->screen()->geometry().width() - 2);
		doc.d->Save();
		ImplOf(doc.w)->showNormal();				// a Mac needs time to leave it
		QTRY_VERIFY(!ImplOf(doc.w)->isFullScreen());
		CloseAll();
		QCOMPARE(Attribute(ReadFile(file), "window/maximized"), string("1"));
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTRY_VERIFY(ImplOf(doc.w)->isMaximized() && !ImplOf(doc.w)->isFullScreen());
	}

	void maximizedComesBack_data()
	{
		QTest::addColumn<int>("stored");			// width before the user maximizes it, 0: a new document, which opens so
		QTest::newRow("new document") << 0;
		QTest::newRow("by the user") << 700;
	}
	void maximizedComesBack()
	{
		QFETCH(int, stored);
		SetDefaultWindow(stored, stored ? 400 : 0);
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		auto fills = [&]
		{
			XWinQtImpl * im = ImplOf(doc.w);
			return im->isMaximized() && im->width() >= im->screen()->availableGeometry().width() - 2 && im->size[0] == im->content->width();
		};
		auto right = [&] { return ImplOf(doc.w)->size[0] - FindPane<GUI_Splitter>(doc.w)->GetSplitPoint(); };
		auto save = [&]
		{
			doc.d->Save();
			QStringList now;
			const string xml = ReadFile(file);
			for (const char * k : { "window/width", "window/height", "window/main_split2" }) now << QString::fromStdString(Attribute(xml, k));
			return now;
		};
		auto reopen = [&]
		{
			CloseAll();
			Open(doc);
			QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
			WaitUntilOpened(doc);
		};
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		if (stored) ImplOf(doc.w)->showMaximized();
		QTRY_VERIFY(fills());
		WaitUntilOpened(doc);
		const int panes = right();
		const QStringList prefs = save();
		for (int n = 0; n < 2; ++n)
		{
			reopen();
			QTRY_VERIFY(fills());
			QCOMPARE(right(), panes);
			QCOMPARE(save(), prefs);
		}
		if (IBM)									// from the task bar it is maximized again
		{
			ImplOf(doc.w)->showMinimized();
			QTRY_VERIFY(!doc.Window()->isExposed());
			QCOMPARE(save(), prefs);
			reopen();
			QTRY_VERIFY(fills());
		}

		// A new document is like the last one, but a file of an older version isn't
		Doc other = NewDoc();
		QTRY_VERIFY(ImplOf(other.w)->isMaximized());
		const string old = other.File();
		other.d->Save();
		CloseAll();
		string xml = ReadFile(old);
		const string key = "<pref name=\"window/maximized\" value=\"1\"/>";
		QVERIFY(xml.find(key) != string::npos);
		xml.erase(xml.find(key), key.size());
		QFile f(QString::fromStdString(old));
		QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml.data(), xml.size()) == xml.size());
		f.close();
		SetPrefs(old, { { "window/width", "700" }, { "window/height", "400" } });
		Open(other);
		QVERIFY(QTest::qWaitForWindowExposed(other.Window()));
		QTest::qWait(300);
		QVERIFY(!ImplOf(other.w)->isMaximized());
		QCOMPARE(ImplOf(other.w)->width(), 700);

		// Nor does it come back once the user has made it a normal window
		reopen();
		QTRY_VERIFY(fills());
		doc.w->Resize(700, 400);					// showNormal and resize would be overtaken by the answer of Wayland to the first
		QTRY_VERIFY(!ImplOf(doc.w)->isMaximized());
		QTRY_COMPARE(ImplOf(doc.w)->width(), 700);
		QTest::qWait(300);
		save();
		reopen();
		QTest::qWait(300);
		QVERIFY(!ImplOf(doc.w)->isMaximized());
		QCOMPARE(ImplOf(doc.w)->width(), 700);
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
									  { "window/main_split2", "450" }, { "window/prop_split", "200" }, { "window/prev_split", "133" },
									  { "map_preview_window/width", "600" }, { "map_preview_window/height", "300" } };
		for (const char * k : keys) prefs[k] = "99999";
		SetPrefs(file, prefs);
		Open(doc);
		doc.Select("Taxi");
		doc.d->Save();								// now these are the program's, too
		string xml = ReadFile(file);
		QString where;								// if it isn't stored so: how it is, and how a second later
		for (int n = 0; n < 2 && std::any_of(begin(keys), end(keys), [&](const char * k) { return Attribute(xml, k) != "99999"; }); ++n)
		{
			for (XWinQtImpl * im : Windows())
				if (im->owner == doc.w || dynamic_cast<WED_MapPreviewWindow *>(im->owner))
					where += QString("%1 at %2, visible %3, maximized %4; ").arg(im->owner == doc.w ? "document" : "preview", QTest::toString(im->geometry())).arg(im->isVisible()).arg(im->isMaximized());
			for (const char * k : keys) where += QString("%1=%2 ").arg(k, QString::fromStdString(Attribute(ReadFile(file), k)));
			where += "\n   ";
			QTest::qWait(1000);
			doc.d->Save();
		}
		CloseAll();
		QCOMPARE(Attribute(xml, "map_preview_window/width") + " x " + Attribute(xml, "map_preview_window/height"), string("600 x 300"));
		for (const char * k : keys)
		{
			string line = string("<pref name=\"") + k + "\" value=\"99999\"/>";
			QVERIFY2(xml.find(line) != string::npos, qPrintable(where));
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
		QPoint cell = FindCell(doc, [](const GUI_CellContent& c, const string&) { return c.content_type == gui_Cell_Double && fabs(c.double_val - 42.004) < 1e-6; });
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
		Start start(mStart);								// a real question would have been in front too. The document that closed has taken WED's focus from this one.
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
				ImplOf(mStart)->activateWindow();				// its dialogs live until XQt_Shutdown, those of the documents don't
				QTRY_COMPARE(QApplication::activeWindow(), ImplOf(mStart));
				for (int cmd : { gui_About, gui_Prefs }) gApplication->HandleCommand(cmd);
				const QList<QDialog *> dialogs = ImplOf(mStart)->findChildren<QDialog *>(Qt::FindDirectChildrenOnly);
				QVERIFY(dialogs.size() == 2 && dialogs[0]->isVisible() && dialogs[1]->isVisible());
				sQuitTested = true;
				Quit();
			}
			QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 0);
			QCOMPARE(sSavePrompts, 2);
		}
	}
};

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
		if (!strcmp(argv[n], "-AppleLocale")) ++n;
		else if (strcmp(argv[n], "--wed")) sTestArgs << QString::fromLocal8Bit(argv[n]);
	QTemporaryDir scratch;
	scratch.setAutoRemove(!sKeep);
	if (sKeep) printf("kept: %s\n", qPrintable(scratch.path()));
	QDir dir(scratch.path());
	dir.mkpath("xp/Custom Scenery");
	dir.mkpath("xp/Resources/default scenery");
	WriteTestLibrary(dir);
	sScratch = dir.path();
	dir.mkpath("cache");
	qputenv("XDG_CACHE_HOME", dir.filePath("cache").toUtf8());
	dir.mkpath("downloads");
	QFile mine(dir.filePath("downloads/mine.txt"));
	if (mine.open(QIODevice::WriteOnly)) mine.write("mine");
	mine.close();
	qputenv("LC_ALL", "de_DE.UTF-8");
	gPlatformModalHooks = &kHooks;
	atexit([]
	{
		if (sFinished) return;
		const bool only_asked = sTestArgs.contains("-datatags");		// QTest prints them and calls exit() itself
		if (!only_asked) fprintf(stderr, "FAIL!  : WED called exit()\n");
		fflush(nullptr);
		_Exit(only_asked ? 0 : 1);
	});
	qAddPreRoutine(RunInWED);

	vector<QByteArray> options { argv[0], "--prefs=" + dir.filePath("wed.prefs").toLocal8Bit(), "--xsystem=" + dir.filePath("xp").toLocal8Bit(),
		"--cache=" + dir.filePath("downloads").toLocal8Bit() };
#if HAS_GATEWAY
	std::unique_ptr<FakeGateway> gateway(sGateway = new FakeGateway);
	gateway->SeedCache(dir.filePath("downloads"));
	options.push_back("--gateway_api_url=" + QByteArray::fromStdString(gateway->Url()));
#endif
	vector<char *> args;
	for (QByteArray& o : options) args.push_back(o.data());
	args.push_back(nullptr);
	sPrefsFile = dir.filePath("wed.prefs").toStdString();
	int result = WED_Main(options.size(), args.data());
#if HAS_GATEWAY
	sGateway = nullptr;
	gateway.reset();
#endif
	bool ok = result == 0 && QFile::exists(dir.filePath("wed.prefs"));
	if (!ok) fprintf(stderr, "FAIL!  : WED returned %d, prefs file %s\n", result, QFile::exists(dir.filePath("wed.prefs")) ? "written" : "missing");
	QFile file(dir.filePath("wed.prefs"));
	const QByteArray written = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	for (const char * key : { "use_feet=", "InfoDMS=", "FontSize=", "OrthoExport=", "CustomSlippyMap=" })
		if (!written.contains(key))
		{
			fprintf(stderr, "FAIL!  : no %s in the prefs file\n", key);
			ok = false;
		}
	sFinished = true;
	return ok && !sFailed ? 0 : 1;
}

// For crashIsReported, lostDisplayIsAnError, quitDuringDownload, lostDisplayDuringUpload and emptyCacheOptionIsRefused: WED --crash <how> ..., which
// crashes or ends while it runs, or ends with 3. If <how> is a URL, it begins to download that and quits a moment later. With "upload " before it,
// it begins to send something there, which a widget owns that is gone only with Qt, and its event loop ends a moment later as if the display was lost.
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
			if (how == "exit")		{ QCoreApplication::exit(1); return; }
			if (how == "quit")		{ gApplication->HandleCommand(gui_Quit); return; }
			if (how.find("http") == 0)
			{
				gFileCache.request_file(WED_file_cache_request(cache_domain_scenery_pack, "test", how));
				how = "quit";
				return;
			}
			if (how.find("upload ") == 0)
			{
				struct Sends : public QObject {
					const string		data = "{}";
					vector<char>		answer;
					curl_http_get_file	curl;
					Sends(const string& url) : QObject(qApp), curl(url, nullptr, &data, &answer, true) { }
				};
				new Sends(how.substr(7));
				how = "exit";
				return;
			}
			fprintf(stderr, "WED found a display\n");
			_Exit(3);
		});
		t->start(300);
	});
	argv[2] = argv[0];
	gPlatformModalHooks = &kHooks;
	const int result = WED_Main(argc - 2, argv + 2);
	for (const QString& alert : sAlerts) fprintf(stderr, "alert: %s\n", qPrintable(alert));
	return result;
}

static bool	IsName(const QStringList& args, int n)		// of a test, not an option or its value
{
	return args[n][0] != '-' && (n == 1 || args[n - 1][0] != '-');
}

// The command line for one of the classes: without the functions of the other. False if only the other was asked for.
static bool	ArgsFor(const QMetaObject& tests, QStringList& args)
{
	bool named = false, wanted = false;
	QStringList kept(args.mid(0, 1));
	for (int n = 1; n < args.size(); ++n)
	{
		bool is_name = IsName(args, n);
		bool here = is_name && tests.indexOfSlot((args[n].section(':', 0, 0) + "()").toLatin1()) >= 0;
		named |= is_name;
		wanted |= here;
		if (!is_name || here) kept << args[n];
	}
	args = kept;
	return wanted || !named;
}

// What Qt takes for tests, with the names that it leaves out
static QStringList	TestsOf(const QMetaObject& tests)
{
	QStringList names;
	for (int n = tests.methodOffset(); n < tests.methodCount(); ++n)
	{
		const QMetaMethod m = tests.method(n);
		const QString name = QString::fromLatin1(m.name());
		if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private || m.parameterCount() || m.returnMetaType().id() != QMetaType::Void) continue;
		if (name.endsWith("_data") || QStringList({ "initTestCase", "init", "cleanup", "cleanupTestCase" }).contains(name)) continue;
		names << name;
	}
	return names;
}

// Leaves of what would run only every n-th test function, in the same order, always with all of its rows. Those that measure how long
// something takes are in none of these parts, but in one of their own, "alone". False if WEDQTTEST_PART makes no sense.
static bool	TakePart(bool run[2], QStringList args[2])
{
	static const QStringList measure_time = { "bigHierarchy", "bigSelection", "bigTreeDrag", "missingObjectsCostNothingToMeasure" };
	const QString part = qEnvironmentVariable("WEDQTTEST_PART");
	if (part.isNull()) return true;
	const QRegularExpressionMatch numbers = QRegularExpression("^([0-9]{1,3})/([0-9]{1,3})$").match(part);
	const int which = numbers.captured(1).toInt(), of = numbers.captured(2).toInt();
	if (part != "alone" && (which < 1 || which > of)) return false;
	QStringList functions, mine;				// a function can be named more than once, with single rows
	int shared = 0;
	for (int c = 0; c < 2; ++c)
	{
		if (!run[c]) continue;
		QStringList options, names;
		for (int n = 0; n < args[c].size(); ++n) (n && IsName(args[c], n) ? names : options) << args[c][n];
		if (names.isEmpty()) names = TestsOf(c ? RunningWEDTests::staticMetaObject : WEDTests::staticMetaObject);
		run[c] = false;							// without a name all would run
		for (const QString& name : names)
		{
			const QString function = name.section(':', 0, 0), key = QString::number(c) + function;
			if (!functions.contains(key))
			{
				functions << key;
				const bool alone = measure_time.contains(function);
				if (part == "alone" ? alone : !alone && shared++ % of == which - 1) mine << key;
			}
			if (!mine.contains(key)) continue;
			options << name;
			run[c] = true;
		}
		args[c] = options;
	}
	printf("PART   : %s runs %d of %d tests\n", qPrintable(part), int(mine.size()), int(functions.size()));
	return true;
}

int main(int argc, char ** argv)
{
	if (const QTemporaryDir dir; !dir.isValid())	// else the tests, and WED in them, would write into the current folder
	{
		fprintf(stderr, "FAIL!  : no temporary folder: %s\n", qPrintable(dir.errorString()));
		return 1;
	}
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	for (const char * proxy : { "http_proxy", "https_proxy", "all_proxy" }) qputenv(proxy, "http://127.0.0.1:1");	// so what wants to leave this computer fails
	qputenv("no_proxy", "127.0.0.1");
	for (int n = 1; n < argc; ++n)
		if (!strcmp(argv[n], "--wed"))
			return RunWED(argc, argv);
	if (argc > 2 && !strcmp(argv[1], "--crash"))
		return CrashWED(argc, argv);
	if (argc == 2 && !strcmp(argv[1], "--list"))
	{
		for (const QMetaObject * tests : { &WEDTests::staticMetaObject, &RunningWEDTests::staticMetaObject })
			for (const QString& name : TestsOf(*tests)) printf("%s::%s\n", tests->className(), qPrintable(name));
		return 0;
	}

	gLogFile = stdout;
	QStringList args[2];
	for (int n = 0; n < argc; ++n) args[0] << QString::fromLocal8Bit(argv[n]);
	args[1] = args[0];
	bool run[2] = { ArgsFor(WEDTests::staticMetaObject, args[0]), ArgsFor(RunningWEDTests::staticMetaObject, args[1]) };
	if (!run[0] && !run[1])
	{
		fprintf(stderr, "FAIL!  : no test has that name\n");
		return 1;
	}
	if (!TakePart(run, args))
	{
		fprintf(stderr, "FAIL!  : WEDQTTEST_PART is neither like 1/3 nor \"alone\"\n");
		return 1;
	}
	int failed = 0;
	if (run[0])
	{
		XQt_Init(argc, argv);
		{
			new TestApp(argc, argv);
			WEDTests tests;
			failed = QTest::qExec(&tests, args[0]);
		}
		XQt_Shutdown();
	}
	fflush(nullptr);
	if (run[1])
	{
		args[1][0] = "--wed";
#if APL
		args[1] = QStringList { "-AppleLocale", "de_DE" } + args[1];		// AppKit reads this, and Qt asks it. LC_ALL counts only for C.
#endif
		const int result = QProcess::execute(ThisProgram(), args[1]);
		if (result < 0) fprintf(stderr, "CRASHED: the process with WED\n");		// run_wed_tests_here.py reads this
		failed += result != 0;
	}
	return failed ? 1 : 0;
}

#include "WEDQtTest.moc"

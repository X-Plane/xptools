// Windows, mouse gestures, keys, closing (src/UI/XWin.qt.cpp). All events go in at Qt's platform interface where that is
// possible, so that Qt's own handling of modal windows, shortcuts and focus is part of the test.

#include "XWinQtTest.h"
#include "ActiveWindow.h"
#include "NeedPopups.h"
#include "XQtApp.qt.h"
#include "XWin.qt.h"
#include "GUI_Defs.h"
#include "XMenuModel.h"
#include <private/qguiapplication_p.h>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qplatformintegration.h>
#include <qpa/qwindowsysteminterface.h>
#include <QtTest>
#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QDrag>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QHelpEvent>
#include <QLineEdit>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QOpenGLWidget>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleHints>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <map>
#include <stdlib.h>
#include <utility>

static const int kStyle = xwin_style_resizable | xwin_style_visible;
static const QPoint kSpot(100, 100);

// The functions of QTest call processEvents(). If that happens after QEventLoop::exit(), it takes the wake-up, and the loop that
// should end sleeps on. (On the Mac until something else calls interrupt().)
static void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }

// Writes down every callback.
class TestWin : public XWin {
public:
	TestWin(int style = kStyle, int dnd = 1, int w = 400, int h = 300) : XWin(dnd, "TestWin", style, 50, 50, w, h) { }

	QStringList				log;			// input
	QStringList				sys;			// size, activation, drawing: the system decides when these come
	std::function<void()>	on_down, on_drag, on_up, on_closed, on_timer;
	bool					close_result = false;
	int						key_result = 1;
	int						tip_bounds[4] = { 0, 0, 0, 0 };		// if not empty, there is a tip

	void	Timer(void) override					{ log << "timer"; if (on_timer) on_timer(); }
	bool	Closed(void) override					{ log << "closed"; if (on_closed) on_closed(); return close_result; }
	void	Resized(int w, int h) override			{ sys << QString("resized %1 %2").arg(w).arg(h); }
	void	Update(XContext ctx) override			{ sys << (ctx ? "update" : "update without context"); }
	void	Activate(void) override			{ sys << "activate"; }
	void	ClickDown(int x, int y, int b) override
	{
		down_at = QPoint(x, y);
		if (!on_down) { log << QString("down %1").arg(b); return; }
		log << QString("down %1 begin").arg(b);
		on_down();
		log << QString("down %1 end").arg(b);
	}
	void	ClickUp(int x, int y, int b) override	{ log << QString("up %1").arg(b); up_at = QPoint(x, y); if (on_up) on_up(); }
	void	ClickDrag(int x, int y, int b) override	{ log << QString("drag %1").arg(b); if (on_drag) on_drag(); }
	void	ClickMove(int x, int y) override		{ log << "move"; }
	void	MouseWheel(int x, int y, int d, int a) override		{ log << QString("wheel %1 axis %2").arg(d).arg(a); }
	void	DragEnter(int x, int y) override		{ log << "drag enter"; }
	void	DragOver(int x, int y) override			{ log << "drag over"; }
	void	DragLeave(void) override				{ log << "drag leave"; }
	void	ReceiveFiles(const vector<string>& files, int x, int y) override
	{
		for (auto& f : files) log << QString("file %1 at %2 %3").arg(QString::fromStdString(f)).arg(x).arg(y);
	}
	int		KeyPressed(uint32_t ch, long msg, long flags, long p2) override
	{
		log << (ch > 32 ? "key " + QString::fromUcs4((const char32_t *) &ch, 1) : QString("key #%1").arg(ch));
		last_vk = msg;
		last_flags = flags;
		return key_result;
	}
	int		HandleMenuCmd(xmenu, int) override		{ return 0; }
	int		CalcHelpTip(int x, int y, int bounds[4], string& msg) override
	{
		if (tip_bounds[2] == 0) return 0;
		for (int n = 0; n < 4; ++n) bounds[n] = tip_bounds[n];
		msg = "a tip";
		return 1;
	}

	QPoint	down_at, up_at;
	long	last_vk = 0, last_flags = 0;

	QWindow *	Window(void)	{ return mImpl->windowHandle(); }

	// On the screen, with the start-up callbacks done and forgotten.
	bool	Open(void)
	{
		if (!QTest::qWaitForWindowExposed(Window())) return false;
		if (!QTest::qWaitFor([this] { return !sys.filter("resized").isEmpty(); })) return false;
		QTest::mouseMove(Window(), kSpot);		// else Qt sends a move before the first press
		QTest::qWait(50);
		QTest::mouseMove(Window(), kSpot);		// again: X11 can tell late that its own mouse is over the new window. Makes that rare, but it can still come later.
		log.clear();
		sys.clear();
		return true;
	}
	void	Press(Qt::MouseButton b = Qt::LeftButton, Qt::KeyboardModifiers m = Qt::NoModifier, QPoint p = kSpot)
								{ QTest::mousePress(Window(), b, m, p); }
	void	Move(QPoint p)		{ QTest::mouseMove(Window(), p); }
	void	Release(Qt::MouseButton b = Qt::LeftButton, QPoint p = kSpot)
								{ QTest::mouseRelease(Window(), b, Qt::NoModifier, p); WakeLoops(); }
};

static QObject *	sTimers = nullptr;		// owns the timers of the current test: they use its local variables

// Runs f in the next event loop, usually the nested one that the test starts right after.
static void	Later(std::function<void()> f, int ms = 1) { QTimer::singleShot(ms, sTimers, [f] { f(); WakeLoops(); }); }

static QStringList	List(std::initializer_list<const char *> l)
{
	QStringList r;
	for (auto s : l) r << s;
	return r;
}

#define COMPARE_LOG(LOG, ...)	QCOMPARE((LOG).join(" | "), List(__VA_ARGS__).join(" | "))		// shows both when it fails

// What a window can have round its content, next to panels
struct Tools {
	QPointer<QWidget>	left, corner;
	QPointer<QToolBar>	bar;

	static QWidget *	Box(int width, int height)
	{
		QWidget * box = new QWidget;
		box->setMinimumSize(width, height);
		(new QGridLayout(box))->setContentsMargins(0, 0, 0, 0);
		return box;
	}
	void	AddRound(XWin& w)		{ w.AddContentTools(left = Box(64, 0), corner = Box(60, 60)); }
	void	AddBar(XWin& w)
	{
		bar = new QToolBar;
		bar->addWidget(Box(10, 34));
		w.AddTopBar("options", bar);
	}
};

// With the panel "lib" at the left, added like in WED while the window is under construction
class PanelWin : public TestWin {
public:
	PanelWin(int style = kStyle, std::function<void(XWin&)> before = nullptr) : TestWin(style, 1, 800, 600)
	{
		if (before) before(*this);
		AddPanel("lib", "Library", xwin_panel_left, 200, widget = new QWidget);
	}

	QPointer<QWidget>	widget;

	QDockWidget *	Dock(const char * id = "lib")		{ return mImpl->findChild<QDockWidget *>(id); }
	Qt::DockWidgetArea	Side(const char * id = "lib")	{ return mImpl->dockWidgetArea(Dock(id)); }
	QSize	Client(void)	{ int w = 0, h = 0; GetClientSize(&w, &h); return QSize(w, h); }
	QSize	Bounds(void)	{ int w = 0, h = 0; GetBounds(&w, &h); return QSize(w, h); }
	// Of the content when no panel is docked
	QSize	Rest(void)
	{
		QSize rest = Client();
		for (QToolBar * strip : mImpl->findChildren<QToolBar *>())
			if (!strip->isHidden()) rest.rwidth() -= strip->width();
		return rest;
	}
	// In the strip at the edge of the window
	QToolButton *	Button(const char * id = "lib")
	{
		for (QToolBar * strip : mImpl->findChildren<QToolBar *>())
			for (QToolButton * b : strip->findChildren<QToolButton *>())
				if (b->text() == Dock(id)->windowTitle() && b->isVisible()) return b;
		return nullptr;
	}
	Qt::ToolBarArea	Strip(const char * id = "lib")
	{
		QToolButton * b = Button(id);
		return b ? mImpl->toolBarArea(static_cast<QToolBar *>(b->parentWidget())) : Qt::NoToolBarArea;
	}
	void	ClickButton(const char * id = "lib", Qt::MouseButton with = Qt::LeftButton)
	{
		QTest::mouseClick(Window(), with, Qt::NoModifier, Button(id)->mapTo(mImpl, Button(id)->rect().center()));
	}
	// The button shows what the panel does, and nothing else has changed
	bool	Fits(bool shown, Qt::ToolBarArea side, const char * id = "lib")
	{
		QToolButton * b = Button(id);
		return b && Strip(id) == side && b->isChecked() == shown && Dock(id)->isVisible() == shown &&
			   b->toolTip() == (shown ? "Hide " : "Show ") + Dock(id)->windowTitle() && Client() == QSize(800, 600) &&
			   Bounds() == mImpl->content->size() && Bounds() == QSize(mImpl->sent_size[0], mImpl->sent_size[1]);
	}
	// What GetBounds says is true, and the XWin knows it
	bool	Agrees(void)
	{
		return Bounds() == mImpl->content->size() && !sys.filter("resized").isEmpty() &&
			   sys.filter("resized").last() == QString("resized %1 %2").arg(Bounds().width()).arg(Bounds().height());
	}
};

// "lib" with "tree" behind it, and "preview" below them
class TabWin : public PanelWin {
public:
	TabWin(bool with_tree = true)
	{
		AddPanel("preview", "Preview", xwin_panel_left, 200, new QWidget, 0.25);
		if (!with_tree) return;
		QWidget * box = new QWidget;
		(new QVBoxLayout(box))->addWidget(field = new Field);
		AddPanel("tree", "Tree", xwin_panel_right, 300, box, 0, "lib");		// side and width don't count
		XQt_SetPanelFocus(box, field);
	}
	struct Field : public QLineEdit {
		std::function<void()>	on_leave;
		void	focusOutEvent(QFocusEvent * e) override
		{
			QLineEdit::focusOutEvent(e);
			if (on_leave) std::exchange(on_leave, nullptr)();
		}
	};
	Field *		field = nullptr;

	bool	InTree(void)				{ return Dock("tree")->isAncestorOf(mImpl->focusWidget()); }
	bool	InFront(const char * id)	{ return Dock(id)->isVisible() && !Dock(id)->visibleRegion().isEmpty(); }
	// As it was added
	bool	IsFirstLayout(int content_width)
	{
		return mImpl->tabifiedDockWidgets(Dock()) == QList<QDockWidget *>{ Dock("tree") } && InFront("lib") && !InFront("tree") && InFront("preview") &&
			   Dock("preview")->y() > Dock()->geometry().bottom() && abs(Dock("preview")->height() - 150) <= 10 && Bounds().width() == content_width;
	}
	void	ClickTab(const char * title)
	{
		for (QTabBar * bar : mImpl->findChildren<QTabBar *>())
			for (int n = 0; bar->isVisible() && n < bar->count(); ++n)
				if (bar->tabText(n) == title)
				{
					QTest::mouseClick(Window(), Qt::LeftButton, Qt::NoModifier, bar->mapTo(mImpl, bar->tabRect(n).center()));
					return;
				}
		QFAIL("no such tab");
	}
};

// Made of Qt widgets. It overrides only what such a window needs, and two callbacks that must not come.
class WidgetWin : public XWin {
public:
	WidgetWin(int style = kStyle, QSize min = QSize(0, 0)) : XWin(1, "WidgetWin", style, 50, 50, 400, 300)
	{
		widget = new QWidget;
		widget->setMinimumSize(min);
		QVBoxLayout * layout = new QVBoxLayout(widget);
		layout->addWidget(field = new QLineEdit);
		layout->addWidget(button = new QPushButton("Push"));
		QObject::connect(button, &QPushButton::clicked, button, [this] { ++clicks; });
		QStackedWidget * pages = new QStackedWidget;		// the label is two layouts down
		layout->addWidget(pages);
		QWidget * page = new QWidget;
		pages->addWidget(page);
		QHBoxLayout * row = new QHBoxLayout(page);
		row->addWidget(label = new QLabel("a"));
		row->addStretch();
		QWidget * box = new QWidget;						// and one of these is another layout down, in a box as wide as its text
		row->addWidget(box);
		(new QHBoxLayout(box))->addWidget(deep_label = new QLabel("a"));
		SetWidget(widget);
	}

	QStringList				log;
	bool					close_result = false;
	int						clicks = 0;
	QPointer<QWidget>		widget;
	QLineEdit *				field;
	QPushButton *			button;
	QLabel *				label;
	QLabel *				deep_label;

	bool	Closed(void) override					{ log << "closed"; return close_result; }
	void	Resized(int w, int h) override			{ log << QString("resized %1 %2").arg(w).arg(h); }
	void	Activate(void) override			{ log << "activate"; }
	void	ClickDown(int, int, int) override		{ log << "down"; }
	int		KeyPressed(uint32_t, long, long, long) override		{ log << "key"; return 1; }

	QWindow *	Window(void)	{ return mImpl->windowHandle(); }
	void	CloseBox(void)		{ QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(Window()); }
	QSize	Client(void)		{ int w = 0, h = 0; GetClientSize(&w, &h); return QSize(w, h); }
	// What GetClientSize says is true, and the last that Resized told
	bool	Agrees(void)
	{
		return Client() == widget->size() && !log.filter("resized").isEmpty() &&
			   log.filter("resized").last() == QString("resized %1 %2").arg(Client().width()).arg(Client().height());
	}
};

int		XWinExitTest(const string& when)
{
	static std::unique_ptr<TestWin> w;		// "never": deleted by the C++ runtime after main()
	static int widgets = 0;
	struct GL : public QOpenGLWidget {
		 GL(void)	{ ++widgets; }
		~GL(void)	{ --widgets; }
		void paintGL(void) override { glClear(GL_COLOR_BUFFER_BIT); }
	};
	w.reset(new TestWin(xwin_style_resizable));
	w->mImpl->SetContent(new GL);
	w->SetVisible(true);
	QTimer::singleShot(300, qApp, [&]
	{
		if (when == "before quit") w.reset();
		XQt_Quit();
	});
	XQt_Run();
	if (when == "after XQt_Run") w.reset();
	XQt_Shutdown();
	if (when == "after XQt_Shutdown") w.reset();
	return widgets ? 3 : 0;
}

class XWinTests : public QObject {
	Q_OBJECT

	QTimer	mWatchdog;

private Q_SLOTS:

	void initTestCase()
	{
		// A nested loop that never ends would hang the whole program. A timer still runs in there.
		WatchForHangs(mWatchdog, this);
	}
	void init()
	{
		mWatchdog.start(HANG_TIME);
		sTimers = new QObject;
	}
	void cleanup()
	{
		mWatchdog.stop();
		delete sTimers;
		XQt_SetCallbacks(XQtCallbacks());
		QVERIFY(!XWin::IsBusy());
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		const bool all_gone = QTest::qWaitFor([]
		{
			for (QWidget * w : QApplication::topLevelWidgets())
				if (dynamic_cast<XWinQtImpl *>(w)) return false;
			return true;
		});
		XWinQtImpl::DeleteAll();				// else the tests after this one fail too
		QVERIFY(all_gone);
	}

	//-------------------------------------------------------------------------------------------------- construction and size

	void noCallbacksDuringConstruction()
	{
		TestWin w;
		QCOMPARE(w.log + w.sys, QStringList());
		int x = 0, y = 0;
		w.GetBounds(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(400, 300));
		QVERIFY(w.GetVisible());
		QTRY_VERIFY(w.sys.contains("activate"));
		QVERIFY(w.sys.contains("resized 400 300"));
		QTRY_VERIFY(w.sys.contains("update"));
		QCOMPARE(w.sys.filter("resized").size(), 1);
	}

	void resizeReportsAtOnce()
	{
		struct ResizingWin : public TestWin {
			ResizingWin() { Resize(500, 350); in_ctor = sys; }
			QStringList in_ctor;
		} w;
		QCOMPARE(w.in_ctor, List({ "resized 500 350" }));
		QVERIFY(w.Open());
		QTest::qWait(300);						// on Wayland, the message that we are active now also sets the size of before
		w.Resize(450, 320);
		COMPARE_LOG(w.sys.filter("resized"), { "resized 450 320" });
		int x = 0, y = 0;
		w.GetBounds(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(450, 320));
		QTest::qWait(100);
		QCOMPARE(w.sys.filter("resized").size(), 1);			// the system agrees
		QCOMPARE(w.mImpl->content->size(), QSize(450, 320));
	}

	void widgetWindow_data()
	{
		QTest::addColumn<bool>("later");
		QTest::newRow("visible at once") << false;
		QTest::newRow("shown later") << true;
	}
	void widgetWindow()
	{
		QFETCH(bool, later);
		WidgetWin w(later ? xwin_style_resizable | xwin_style_centered : kStyle);
		QCOMPARE(w.log, QStringList());
		QCOMPARE(w.Client(), QSize(400, 300));
		XMenuModel menu;
		menu.title = "File";
		if (later)
		{
			w.SetMenuBarModel({ &menu }, true);
			w.SetVisible(true);
		}
		QVERIFY(QTest::qWaitForWindowActive(w.Window()));
		QTRY_VERIFY(w.log.contains("activate"));
		QVERIFY(w.log.contains("resized 400 300"));
		QCOMPARE(w.log.filter("resized").size(), 1);
		QVERIFY(w.Agrees());

		// Qt gives the focus to the first field, and input goes only to the widgets
		QTRY_VERIFY2(w.field->hasFocus(), qPrintable(QDebug::toString(QApplication::focusWidget())));
		for (char c : { 'a', 'b', '=' }) QTest::keyClick(w.Window(), c);
		QCOMPARE(w.field->text(), QString("ab="));
		QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, w.button->mapTo(w.mImpl, w.button->rect().center()));
		QCOMPARE(w.clicks, 1);
		QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, w.widget->mapTo(w.mImpl, QPoint(2, 2)));		// beside them
		QTest::keyClick(w.Window(), Qt::Key_F5);
		QVERIFY(!w.log.contains("key") && !w.log.contains("down"));

		QTest::qWait(300);						// see resizeReportsAtOnce
		w.Resize(500, 400);
		QCOMPARE(w.log.last(), QString("resized 500 400"));
		QTRY_COMPARE(w.widget->size(), QSize(500, 400));
		QTest::qWait(100);
		QVERIFY(w.Agrees());

		w.CloseBox();
		QCOMPARE(w.log.filter("closed").size(), 1);
		QVERIFY(w.GetVisible());
		w.close_result = true;
		w.CloseBox();
		QCOMPARE(w.log.filter("closed").size(), 2);
		QVERIFY(!w.GetVisible());
	}

	void widgetInActiveWindow()					// Qt gives the focus to a first field only when a window becomes active
	{
		TestWin w;
		QVERIFY(w.Open());
		QTRY_VERIFY(w.mImpl->isActiveWindow());
		QWidget * widget = new QWidget;
		QVBoxLayout * layout = new QVBoxLayout(widget);
		layout->addWidget(new QLabel("a"));
		QLineEdit * field = new QLineEdit;
		layout->addWidget(field);
		w.SetWidget(widget);
		QTRY_VERIFY(field->hasFocus());
	}

	void widgetWindowUpdateNow()				// draws a text that was just set, whole and in its place
	{
		WidgetWin w;
		struct Painted : public QObject {
			int count = 0, width = 0;
			bool eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() == QEvent::Paint) { ++count; width = static_cast<QWidget *>(o)->width(); }
				return false;
			}
		};
		for (QLabel * label : { w.label, w.deep_label })
		for (const char * text : { "Loading", "Loading the library" })		// the first of all before any event loop
		{
			Painted painted;
			label->installEventFilter(&painted);
			label->setText(text);
			XWinQtBusy busy;					// else UpdateNow itself handles events after drawing
			w.UpdateNow();
			QVERIFY(painted.count > 0);
			QVERIFY2(painted.width >= label->sizeHint().width(), qPrintable(QString("%1 of %2").arg(painted.width).arg(label->sizeHint().width())));
		}
	}

	void widgetWindowMinimum()					// the widget needs more than the XWin asks for
	{
		WidgetWin w(kStyle, QSize(450, 350));
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QTRY_VERIFY(w.Agrees());
		QCOMPARE(w.Client(), QSize(450, 350));
		QTest::qWait(300);
		w.Resize(300, 200);
		QTest::qWait(100);
		QVERIFY2(w.Agrees(), qPrintable(w.log.join(" | ")));
	}

	void contentResizedOnItsOwn()			// a menu bar appears, say
	{
		TestWin w;
		QVERIFY(w.Open());
		QWidget * bar = new QWidget;
		bar->setFixedHeight(20);
		w.mImpl->setMenuWidget(bar);
		QTRY_VERIFY(!w.sys.filter("resized").isEmpty());
		COMPARE_LOG(w.sys.filter("resized"), { "resized 400 280" });
	}

	void hiddenWindow()
	{
		TestWin w(xwin_style_resizable);
		QVERIFY(!w.GetVisible());
		QTRY_VERIFY(w.sys.contains("resized 400 300"));
		w.Resize(300, 200);
		w.SetVisible(true);
		QVERIFY(w.GetVisible());
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QCOMPARE(w.mImpl->content->size(), QSize(300, 200));
		QCOMPARE(w.sys.filter("resized").last(), QString("resized 300 200"));
		w.SetVisible(false);
		QVERIFY(!w.GetVisible());
		QVERIFY(!w.log.contains("closed"));
	}

	void fullscreenStyleIsMaximised()
	{
		TestWin w(kStyle | xwin_style_fullscreen);
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		int x = 0, y = 0;
		QTRY_VERIFY(w.mImpl->size[0] > QGuiApplication::primaryScreen()->availableGeometry().width() * 3 / 4);
		w.GetBounds(&x, &y);
		QVERIFY(w.mImpl->isMaximized());
		QCOMPARE(w.sys.filter("resized").last(), QString("resized %1 %2").arg(x).arg(y));

		struct SavedSizeWin : public TestWin {			// a document with a saved window size
			SavedSizeWin() : TestWin(kStyle | xwin_style_fullscreen) { Resize(500, 350); }
		} saved;
		QVERIFY(QTest::qWaitForWindowExposed(saved.Window()));
		QTest::qWait(300);
		saved.GetBounds(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(500, 350));
		QVERIFY(!saved.mImpl->isMaximized());

		w.Resize(500, 350);
		QTest::qWait(300);
		w.GetBounds(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(500, 350));
		QVERIFY(!w.mImpl->isMaximized());
		QVERIFY(w.GetVisible());
	}

	void fixedSizeWindow()
	{
		TestWin w(xwin_style_movable | xwin_style_visible);
		QVERIFY(w.Open());
		QCOMPARE(w.mImpl->minimumSize(), QSize(400, 300));
		QCOMPARE(w.mImpl->maximumSize(), QSize(400, 300));
		w.Resize(300, 200);
		QTest::qWait(50);
		QCOMPARE(w.mImpl->content->size(), QSize(300, 200));
	}

	void position()
	{
		TestWin w;
		QVERIFY(w.Open());
		QCOMPARE(w.HasKnownPosition(), !QGuiApplication::platformName().startsWith("wayland"));
		int desk[4];
		w.GetDesktop(desk);
		QVERIFY(desk[2] - desk[0] >= QGuiApplication::primaryScreen()->geometry().width());
		QVERIFY(desk[3] - desk[1] >= QGuiApplication::primaryScreen()->geometry().height());
		if (!w.HasKnownPosition()) return;

		TestWin hidden(xwin_style_resizable);			// moved before the system has given it a frame
		hidden.MoveTo(220, 520);
		hidden.SetVisible(true);
		QVERIFY(QTest::qWaitForWindowExposed(hidden.Window()));
		QTest::qWait(200);
#if APL
		QCOMPARE(hidden.mImpl->geometry().bottomLeft() + QPoint(0, 1), QPoint(220, 520));
#else
		QCOMPARE(hidden.mImpl->pos(), QPoint(220, 520));
#endif
		int x = 0, y = 0;
		w.MoveTo(200, 500);
		QTest::qWait(200);
		w.GetWindowLoc(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(200, 500));
	}

	void titleAndUnsavedMark()
	{
		TestWin w;
		w.SetTitle("a [*] b");
		QCOMPARE(w.mImpl->windowTitle(), QString("a [*][*] b[*]"));
		w.SetFilePath("/tmp/\xC3\xBC.xml", true);
		QVERIFY(w.mImpl->isWindowModified());
		w.SetFilePath(NULL, false);
		QVERIFY(!w.mImpl->isWindowModified());
		QCOMPARE(w.mImpl->windowFilePath(), QString::fromUtf8("/tmp/\xC3\xBC.xml"));
	}

	//-------------------------------------------------------------------------------------------------- gestures

	void dragClickWithoutButton()
	{
		TestWin w;
		QVERIFY(w.Open());
		QVERIFY(!w.TrackDragClick(100, 100, 0));
		int result = -1;
		w.on_down = [&] { result = w.TrackDragClick(100, 100, 0); };
		w.ClickDown(100, 100, 0);			// as MCP does
		QCOMPARE(result, 0);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end" });		// and no fake up: MCP sends its own
	}

	void clickIsBalanced()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Press();
		QVERIFY(XWin::IsBusy());
		w.Move(QPoint(120, 110));
		w.Release(Qt::LeftButton, QPoint(120, 110));
		COMPARE_LOG(w.log, { "down 0", "drag 0", "up 0" });
		QCOMPARE(w.up_at, QPoint(120, 110));
		QVERIFY(!XWin::IsBusy());
		int x = 0, y = 0;
		w.GetMouseLoc(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(120, 110));

		w.Move(kSpot);
		w.log.clear();
		QTest::mouseDClick(w.Window(), Qt::LeftButton, Qt::NoModifier, kSpot, 10);
		COMPARE_LOG(w.log, { "down 0", "up 0", "down 0", "up 0" });

		w.log.clear();
		w.Press(Qt::RightButton);
		w.Release(Qt::RightButton);
		w.Press(Qt::MiddleButton);
		w.Release(Qt::MiddleButton);
		COMPARE_LOG(w.log, { "down 1", "up 1", "down 2", "up 2" });
	}

	void doubleClickIsKnownInClickDown()
	{
		TestWin other, w;
		QVERIFY(other.Open());
		QVERIFY(w.Open());
		QStringList seen;
		auto note = [&] { seen << QString("%1%2").arg(w.IsDoubleClick()).arg(other.IsDoubleClick()); };
		auto click = [&](TestWin& at) { QTest::mouseClick(at.Window(), Qt::LeftButton, Qt::NoModifier, kSpot, 10); };
		w.on_down = other.on_down = w.on_up = note;
		click(w); click(w); click(w);							// press, double, press
		QCOMPARE(seen, (QStringList{ "00", "00", "10", "00", "00", "00" }));
		seen.clear();
		click(other);											// quick, but the first one here
		QCOMPARE(seen, QStringList("00"));

		// The first press was refused
		struct Doubles : QObject {
			int	n = 0;
			bool eventFilter(QObject * o, QEvent * e) override	{ n += o->isWindowType() && e->type() == QEvent::MouseButtonDblClick; return false; }
		} doubles;
		QTest::mouseClick(other.Window(), Qt::LeftButton, Qt::NoModifier, kSpot);		// moves the clock on, so what follows is a first press
		seen.clear();
		{
			XWinQtBusy busy;
			click(other);
		}
		QCOMPARE(seen, QStringList());
		qApp->installEventFilter(&doubles);
		click(other);
		QCOMPARE(seen, QStringList("00"));
		QCOMPARE(doubles.n, 1);									// for Qt it was one

		// It ends with its own ClickDown, and a press inside it has its own
		seen.clear();
		bool inner = false;
		w.on_down = [&]
		{
			note();
			if (inner) return;
			inner = true;
			w.SendClickDown(0, 0, 0, false);
			note();
		};
		w.SendClickDown(0, 0, 0, true);
		note();
		QCOMPARE(seen, (QStringList{ "10", "00", "10", "00" }));
		w.on_down = [] { throw 1; };
		bool caught = false;
		try { w.SendClickDown(0, 0, 0, true); } catch (int) { caught = true; }
		QVERIFY(caught && !w.IsDoubleClick());
		struct Gone : TestWin { void ClickDown(int, int, int) override { delete this; } };
		(new Gone)->SendClickDown(0, 0, 0, true);
	}

	void releaseInNestedLoopComesAfterDown()
	{
		TestWin w;
		QVERIFY(w.Open());
		int result = -1;
		w.on_down = [&] { Later([&] { w.Release(); }); result = w.TrackDragClick(100, 100, 0); };
		w.Press();
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		QCOMPARE(result, 0);
	}

	void secondLoopAfterReleaseEndsAtOnce()
	{
		TestWin w;
		QVERIFY(w.Open());
		int second = -1;
		w.on_down = [&]
		{
			Later([&] { w.Release(); });
			w.TrackDragClick(100, 100, 0);
			second = w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QCOMPARE(second, 0);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void dragClickThreshold()
	{
		TestWin w;
		QVERIFY(w.Open());
		int result = -1, near_ended_it = -1;
		int over = QApplication::startDragDistance() + 1;
		w.on_down = [&]
		{
			bool returned = false;
			Later([&]
			{
				w.Move(kSpot + QPoint(over - 1, 0));
				Later([&] { near_ended_it = returned; w.Move(kSpot + QPoint(over, 0)); }, 50);
			});
			result = w.TrackDragClick(100, 100, 0);
			returned = true;
		};
		w.Press();
		QCOMPARE(result, 1);
		QCOMPARE(near_ended_it, 0);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end" });
		w.Release();
		w.log.removeAll("drag 0");
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void escapeEndsDragClick()
	{
		TestWin w;
		QVERIFY(w.Open());
		int result = -1;
		w.on_down = [&] { Later([&] { QTest::keyClick(w.Window(), Qt::Key_Escape); }); result = w.TrackDragClick(100, 100, 0); };
		w.Press();
		QCOMPARE(result, 0);
		w.log.removeAll("key #27");
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		w.Release();
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void focusLossEndsDragClick()
	{
		TestWin w;
		QVERIFY(w.Open());
		int result = -1;
		w.on_down = [&]
		{
			Later([&] { QEvent e(QEvent::WindowDeactivate); QCoreApplication::sendEvent(w.mImpl, &e); });
			result = w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QCOMPARE(result, 0);
		w.Release();
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void inputInNestedLoopIsSwallowed()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.on_down = [&]
		{
			Later([&]
			{
				QTest::keyClick(w.Window(), Qt::Key_A);
				QTest::keyClick(w.Window(), Qt::Key_Shift);
				QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 120));
				w.Move(kSpot + QPoint(1, 0));
				w.Release();
			});
			w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void secondButtonIgnored()
	{
		TestWin w, other;
		QVERIFY(w.Open());
		QVERIFY(other.Open());
		w.log.clear();
		w.Press();
		w.log.clear();
		w.Press(Qt::RightButton);
		w.Release(Qt::RightButton);
		other.log.clear();
		other.Press(Qt::RightButton);		// all windows share one gesture
		other.Release(Qt::RightButton);
		w.log.removeAll("drag 0");			// Qt may send a move before a press
		COMPARE_LOG(w.log, {});
		other.log.removeAll("move");
		COMPARE_LOG(other.log, {});
		w.Release();
		w.log.removeAll("drag 0");
		COMPARE_LOG(w.log, { "up 0" });
	}

	void unmappedButtonIgnored()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Press(Qt::BackButton);
		w.Release(Qt::BackButton);
		COMPARE_LOG(w.log, {});
	}

#if APL
	void macControlClickIsRight()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Press(Qt::LeftButton, Qt::MetaModifier);
		w.Release();						// Control was let go first
		COMPARE_LOG(w.log, { "down 1", "up 1" });
	}
#endif

	void lostGrabEndsGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Press();
		w.Move(QPoint(130, 120));
		{
			TestWin modal(kStyle | xwin_style_modal);		// say, an alert from a timer: the release goes nowhere
			QTRY_COMPARE(w.log.filter("up"), List({ "up 0" }));
			QCOMPARE(w.up_at, QPoint(130, 120));
		}
		w.Release();
		COMPARE_LOG(w.log.filter("up"), { "up 0" });
	}

	void loseAnyGrabEndsGesture()
	{
		TestWin w, other;
		QVERIFY(w.Open());
		XWinQtImpl::LoseAnyGrab();				// no gesture
		QCOMPARE(w.log + other.log, QStringList());

		w.Press();
		XWinQtImpl::LoseAnyGrab();
		XWinQtImpl::LoseAnyGrab();
		w.Release();
		COMPARE_LOG(w.log, { "down 0", "up 0" });

		w.log.clear();
		w.on_down = [&]							// shows an alert, say
		{
			{
				XWinQtBusy busy;
				QEventLoop loop;
				Later([&] { loop.exit(); });
				loop.exec();
			}
			XWinQtImpl::LoseAnyGrab();
		};
		w.Press();
		w.Release();
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		QVERIFY(!other.log.contains("up 0"));
		QVERIFY(!XWin::IsBusy());
	}

	// One that nobody waits for, such as the list of a combo box: Qt gives it the release
	void popupEndsGesture_data()
	{
		QTest::addColumn<bool>("inside");
		QTest::newRow("after the press") << false;
		QTest::newRow("inside the press") << true;
	}
	void popupEndsGesture()
	{
		QFETCH(bool, inside);
		NEED_POPUPS();
		TestWin w;
		QVERIFY(w.Open());
		QWidget popup(w.mImpl, Qt::Popup);
		popup.setGeometry(QRect(w.mImpl->mapToGlobal(QPoint(200, 200)), QSize(50, 50)));
		if (inside) w.on_down = [&] { popup.show(); };
		w.Press();
		if (!inside)
		{
			popup.show();
			COMPARE_LOG(w.log, { "down 0" });				// nothing of WED runs inside show, as commands may wait for the end
			QCoreApplication::processEvents();
			COMPARE_LOG(w.log, { "down 0", "up 0" });
		}
		w.Release();
		popup.close();
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		if (inside)	COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		else		COMPARE_LOG(w.log, { "down 0", "up 0" });
		QVERIFY(!XWin::IsBusy());
	}

	void hidingEndsGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Press();
		w.SetVisible(false);
		COMPARE_LOG(w.log, { "down 0", "up 0" });
		QVERIFY(!XWin::IsBusy());
		QTestPrivate::qtestMouseButtons = Qt::NoButton;

		w.SetVisible(true);
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		(void) QTest::qWaitForWindowActive(w.Window());		// a late change of focus would end the next gesture
		QTest::qWait(50);
		w.Move(kSpot);
		w.log.clear();
		int result = -1;
		w.on_down = [&] { Later([&] { w.SetVisible(false); }); result = w.TrackDragClick(100, 100, 0); };
		w.Press();
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QCOMPARE(result, 0);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void releaseOverOtherWindow()
	{
		TestWin w, other;
		QVERIFY(w.Open());
		QVERIFY(other.Open());
		w.log.clear();
		w.Press();
		other.log.clear();
		other.Release();
		QTRY_VERIFY(w.log.contains("up 0"));
		QCOMPARE(w.log.count("up 0"), 1);
		QVERIFY(!other.log.contains("up 0"));
		QVERIFY(!XWin::IsBusy());
	}

	void secondButtonInDragClick()
	{
		TestWin w;
		QVERIFY(w.Open());
		int result = -1;
		bool ended_it = true;
		w.on_down = [&]
		{
			bool returned = false;
			Later([&]
			{
				w.Press(Qt::RightButton);
				w.Release(Qt::RightButton);
				Later([&] { ended_it = returned; w.Release(); }, 30);
			});
			result = w.TrackDragClick(100, 100, 0);
			returned = true;
		};
		w.Press();
		QCOMPARE(result, 0);
		QVERIFY(!ended_it);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	void dragClickInsideDragClick()
	{
		TestWin w;
		QVERIFY(w.Open());
		int outer = -1, inner = -1;
		w.on_down = [&]
		{
			Later([&]
			{
				inner = w.TrackDragClick(100, 100, 0);
				w.Release();
			});
			outer = w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QCOMPARE(inner, 0);
		QCOMPARE(outer, 0);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
	}

	// The release never comes, say because of a lock screen
	void lostReleaseEndsGesture_data()
	{
		QTest::addColumn<QString>("sign");
		for (const char * s : { "press here", "press in other window", "press in drag click", "window deactivated", "application inactive" })
			QTest::newRow(s) << s;
	}
	void lostReleaseEndsGesture()
	{
		QFETCH(QString, sign);
		TestWin other, w;
		QVERIFY(other.Open());
		QVERIFY(w.Open());
		other.log.clear();
		int result = -1;
		if (sign == "press in drag click")
			w.on_down = [&]
			{
				Later([&] { QTestPrivate::qtestMouseButtons = Qt::NoButton; w.Press(); });
				result = w.TrackDragClick(100, 100, 0);
			};
		w.Press();
		if (sign != "press in drag click") QCOMPARE(w.log.filter("up"), QStringList());
		QTestPrivate::qtestMouseButtons = Qt::NoButton;

		if (sign == "press here")
		{
			w.Press();
			w.log.removeAll("drag 0");		// Qt may send a move before a press
			COMPARE_LOG(w.log, { "down 0", "up 0", "down 0" });
			w.Release();
			COMPARE_LOG(w.log, { "down 0", "up 0", "down 0", "up 0" });
		}
		else if (sign == "press in other window")
		{
			other.Press();
			other.Release();
			COMPARE_LOG(w.log.filter("up"), { "up 0" });
			other.log.removeAll("move");
			COMPARE_LOG(other.log, { "down 0", "up 0" });
		}
		else if (sign == "press in drag click")
		{
			QCOMPARE(result, 0);
			COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		}
		else if (sign == "window deactivated")
		{
			TestWin third;
			QVERIFY(QTest::qWaitForWindowActive(third.Window()));
			COMPARE_LOG(w.log.filter("up"), { "up 0" });
		}
		else
		{
			QApplicationStateChangeEvent e(Qt::ApplicationInactive);
			QCoreApplication::sendEvent(qApp, &e);
			COMPARE_LOG(w.log, { "down 0", "up 0" });
		}
		QVERIFY(!XWin::IsBusy());
	}

	void questionBeforeThePress_data()
	{
		QTest::addColumn<bool>("release");
		QTest::newRow("release while it asks") << true;			// Qt hears of it on Linux, and drops it
		QTest::newRow("no release") << false;					// as on the Mac and Windows
	}
	void questionBeforeThePress()			// a field asks something when a click takes its focus. The press comes after that, and the release never.
	{
		QFETCH(bool, release);
		PanelWin w;
		QVERIFY(w.Open());
		QLineEdit * field = new QLineEdit(w.widget);
		field->show();
		field->setFocus();
		QTRY_VERIFY(field->hasFocus());
		QTest::keyClick(w.Window(), Qt::Key_A);					// else Qt doesn't say editingFinished
		const QPoint spot = w.mImpl->content->mapTo(w.mImpl, kSpot);
		int asked = 0, track = -1;
		connect(field, &QLineEdit::editingFinished, w.mImpl, [&]
		{
			if (asked++) return;
			QMessageBox box(QMessageBox::Question, "Question", "Really?", QMessageBox::Ok, w.mImpl);
			Later([&]
			{
				if (release) w.Release(Qt::LeftButton, spot);
				box.accept();
			}, 100);
			box.exec();
		});
		QElapsedTimer time;
		w.on_down = [&]
		{
			Later([&] { w.mImpl->LoseGrab(); }, 1000);			// else it would wait for ever
			time.start();
			track = w.TrackDragClick(kSpot.x(), kSpot.y(), 0);
			QVERIFY(time.elapsed() < 500);
		};
		w.log.clear();
		w.Press(Qt::LeftButton, Qt::NoModifier, spot);
		QCOMPARE(asked, 1);
		QCOMPARE(track, 0);
		QVERIFY(!XWin::IsBusy());
		w.log.removeAll("move");
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0" });
		w.log.clear();
		const QPoint next = spot + QPoint(30, 30);				// not w.Move: QTest thinks that the button is down
		QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(w.Window(), next, w.Window()->mapToGlobal(next), Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
		QVERIFY(w.log.contains("move") && !w.log.contains("drag 0"));
		w.log.clear();
		w.on_down = nullptr;
		w.Press(Qt::LeftButton, Qt::NoModifier, spot);			// the next one is as always
		w.Move(spot + QPoint(20, 0));
		w.Release(Qt::LeftButton, spot);
		w.log.removeAll("move");
		w.log.removeDuplicates();
		COMPARE_LOG(w.log, { "down 0", "drag 0", "up 0" });
	}

	void dragClickEndsInsideUpdateNow()		// a timer that shows progress, just when the user switches to another program
	{
		TestWin w, other;
		QVERIFY(other.Open());
		QVERIFY(w.Open());
		QTest::qWait(300);					// nothing must happen but what follows
		int result = -1;
		QElapsedTimer t;
		qint64 took = -1;
		w.on_down = [&]
		{
			QTimer::singleShot(0, sTimers, [&]
			{
				t.start();
				w.mImpl->LoseGrab();
				other.mImpl->exposed = false;	// so that UpdateNow handles events
				other.UpdateNow();
			});
			result = w.TrackDragClick(100, 100, 0);
			took = t.elapsed();
		};
		w.Press();
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QCOMPARE(result, 0);
		QVERIFY2(took < 500, qPrintable(QString::number(took) + " ms"));
	}

	// On a scaled screen the position is not a whole number, and may be a little too low where it should be one.
	void pixelPosition_data()
	{
		QTest::addColumn<double>("scale");
		for (double s : { 1.0, 1.25, 1.5, 1.75, 2.0 })
			QTest::addRow("%g", s) << s;
	}
	void pixelPosition()
	{
		QFETCH(double, scale);
		TestWin w;
		QVERIFY(w.Open());
		for (int px = 0; px < 400; ++px)			// on the screen
			for (double error : { 0.0, 1e-5, -1e-5, -1.0 / 256 })		// Wayland counts in 1/256
			{
				QPointF p(px / scale + error, 50);
				QMouseEvent e(QEvent::MouseMove, p, w.mImpl->content->mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
				QCoreApplication::sendEvent(w.mImpl->content, &e);
				int x = 0, y = 0;
				w.GetMouseLoc(&x, &y);
				QCOMPARE(QPoint(x, y), QPoint(px * 100 / qRound(scale * 100), 50));
			}
	}

	void timerRunsDuringGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.on_timer = [&] { if (w.log.count("timer") == 3) w.Release(); };
		w.on_down = [&] { w.TrackDragClick(100, 100, 0); };
		w.SetTimerInterval(0.01);
		w.Press();
		QVERIFY(w.log.count("timer") >= 3);
		w.SetTimerInterval(0);
		w.log.clear();
		QTest::qWait(60);
		COMPARE_LOG(w.log, {});
	}

	//-------------------------------------------------------------------------------------------------- closing

	void closeWaitsForGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.on_down = [&]
		{
			Later([&] { w.Window()->close(); w.Release(); });
			w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QTRY_VERIFY(w.log.contains("closed"));
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0", "closed" });

		w.log.clear();						// also in a plain drag, and for another window
		w.on_down = nullptr;
		TestWin other;
		QVERIFY(other.Open());
		w.log.clear();
		w.Press();
		other.Window()->close();
		QTest::qWait(50);
		QVERIFY(!other.log.contains("closed"));
		w.Release();
		QTRY_COMPARE(other.log.count("closed"), 1);

#if IBM
		w.log.clear();						// Alt+F4 and the title bar send this, and Qt has no event for it now
		w.on_down = [&]
		{
			Later([&]
			{
				PostMessageW((HWND) w.mImpl->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
				Later([&] { w.Release(); }, 50);
			});
			w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QTRY_VERIFY(w.log.contains("closed"));
		QTest::qWait(50);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0", "closed" });
#endif
	}

	void closeWaitsForClickUp()
	{
		TestWin w;
		QVERIFY(w.Open());
		bool too_soon = false;
		w.on_up = [&]						// a button that shows an alert when it is released
		{
			w.Window()->close();
			QTest::qWait(30);
			too_soon = w.log.contains("closed");
		};
		w.Press();
		w.Release();
		QTRY_VERIFY(w.log.contains("closed"));
		QVERIFY(!too_soon);
	}

	void closeAndQuitWaitForUpdateNow()
	{
		TestWin w;
		XQtCallbacks cb;
		cb.try_quit = [&] { w.log << "try_quit"; };
		XQt_SetCallbacks(cb);
		for (int n = 0; n < 2; ++n)			// a new window, which has to wait for the screen, and one that is there already
		{
			w.log.clear();
			QMetaObject::invokeMethod(qApp, [&]
			{
				w.log << "requested";
				w.Window()->close();
				QEvent quit(QEvent::Quit);
				QCoreApplication::sendEvent(qApp, &quit);
			}, Qt::QueuedConnection);
			w.UpdateNow();
			COMPARE_LOG(w.log, { "requested" });
			QTRY_VERIFY(w.log.contains("try_quit"));
			QTest::qWait(30);
			COMPARE_LOG(w.log, { "requested", "closed", "try_quit" });
		}
	}

	void quitInsideUpdateNow_data()
	{
		QTest::addColumn<bool>("deleted");
		QTest::newRow("window stays") << false;
		QTest::newRow("window deleted") << true;
	}
	void quitInsideUpdateNow()
	{
		QFETCH(bool, deleted);
		TestWin * w = new TestWin;
		QVERIFY(w->Open());
		QTest::qWait(300);					// nothing must happen but what follows
		// If the wake-up is lost, the main loop goes to sleep once more. The time limit is only what a user would notice: with the
		// window deleted, Windows often takes 250 ms.
		bool quit = false, slept = false;
		QElapsedTimer t;
		qint64 deleting = 0;
		auto c = connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::aboutToBlock, [&] { slept |= quit; });
		QTimer::singleShot(0, sTimers, [&]
		{
			QMetaObject::invokeMethod(qApp, [&]
			{
				t.start();
				if (deleted) delete w;
				deleting = t.elapsed();
				quit = true;
				XQt_Quit();
			}, Qt::QueuedConnection);
			w->mImpl->exposed = false;		// so that UpdateNow checks its window after handling the events
			w->UpdateNow();
		});
		XQt_Run();
		qint64 took = t.elapsed();
		disconnect(c);
		if (!deleted) delete w;
#if !APL		// Cocoa also reports a wait of 1 to 3 ms for a wake-up that is on its way. After a lost one it sleeps past the limit below.
		QVERIFY(!slept);
#endif
		QVERIFY2(took < 1000, qPrintable(QString("%1 ms, %2 of them in delete").arg(took).arg(deleting)));
		if (took >= 100) qInfo("%lld ms, %lld of them in delete", took, deleting);
	}

	void closeDuringClosedIgnored_data()
	{
		QTest::addColumn<bool>("pending");
		QTest::newRow("plain") << false;
		QTest::newRow("after a gesture") << true;
	}
	void closeDuringClosedIgnored()
	{
		QFETCH(bool, pending);
		TestWin w;
		QVERIFY(w.Open());
		w.on_closed = [&]					// "Save changes?", and the user cancels
		{
			w.on_closed = nullptr;
			XWinQtBusy busy;
			QEventLoop loop;
			Later([&]
			{
				w.Window()->close();
#if IBM
				PostMessageW((HWND) w.mImpl->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
			});
			QTimer::singleShot(50, &loop, [&] { loop.exit(); });
			loop.exec();
		};
		if (pending) w.Press();
		w.Window()->close();
		if (pending) w.Release();
		QTRY_VERIFY(w.log.contains("closed"));
		QTest::qWait(100);
		QCOMPARE(w.log.count("closed"), 1);
		w.Window()->close();				// a later one counts again
		QTRY_COMPARE(w.log.count("closed"), 2);
	}

	void quitEventWaitsForGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		XQtCallbacks cb;
		cb.try_quit = [&] { w.log << "try_quit"; };
		XQt_SetCallbacks(cb);
		bool accepted = true;
		w.on_down = [&]
		{
			Later([&]
			{
				QEvent e(QEvent::Quit);
				QCoreApplication::sendEvent(qApp, &e);
				accepted = e.isAccepted();
				w.Release();
			});
			w.TrackDragClick(100, 100, 0);
		};
		w.Press();
		QTRY_VERIFY(w.log.contains("try_quit"));
		QTest::qWait(50);
		COMPARE_LOG(w.log, { "down 0 begin", "down 0 end", "up 0", "try_quit" });
		QVERIFY(!accepted);					// or the Mac would quit at once
	}

	void deleteThisInsideClosed()
	{
		struct Doomed : public TestWin {
			bool Closed(void) override { delete this; return false; }
		};
		Doomed * w = new Doomed;
		QVERIFY(w->Open());
		QPointer<QObject> host(w->mImpl);
		w->Window()->close();
		QTRY_VERIFY(host.isNull());

		w = new Doomed;						// after a wait for a gesture
		QVERIFY(w->Open());
		host = w->mImpl;
		w->Press();
		w->Window()->close();
		w->Release();
		QTRY_VERIFY(host.isNull());
	}

	// Straight away, or by a timer in a nested loop: Qt then runs the deleteLater() of the XWinQtImpl in that same loop.
	void deleteThisInsideOtherCallbacks_data()
	{
		QTest::addColumn<QString>("where");
		QTest::addColumn<bool>("nested");
		for (const char * s : { "down", "drag", "up", "move", "key", "key wheel", "wheel", "resized", "resize call", "activate", "update",
								"update now", "timer", "drag enter", "drag over", "drag leave", "files", "tip", "closed" })
		{
			QTest::newRow(s) << s << false;
			if (!QString(s).startsWith("update"))		// no nested loops while drawing
				QTest::addRow("%s, nested", s) << s << true;
		}
		QTest::newRow("drag click, nested") << "drag click" << true;
	}
	void deleteThisInsideOtherCallbacks()
	{
		QFETCH(QString, where);
		QFETCH(bool, nested);
		struct Doomed : public TestWin {
			QString		where;
			bool		nested = false;
			bool *		freed = nullptr;			// the host was gone while its handler was still running
			bool Die(const char * s)
			{
				if (where != s) return false;
				where.clear();
				if (nested)
				{
					QPointer<QObject> host(mImpl);
					bool * result = freed;
					Later([this] { delete this; });
					if (!strcmp(s, "drag click"))	TrackDragClick(100, 100, 0);
					else							RunLoop();
					RunLoop();						// as if the handler shows an alert next
					*result = host.isNull();
				}
				else
					delete this;
				return true;
			}
			static void RunLoop(void)
			{
				XWinQtBusy busy;
				QEventLoop loop;
				QTimer::singleShot(30, &loop, [&] { loop.exit(); });
				loop.exec();
			}
			void ClickDown(int, int, int) override			{ if (!Die("down")) Die("drag click"); }
			void ClickDrag(int, int, int) override			{ Die("drag"); }
			void ClickUp(int, int, int) override			{ Die("up"); }
			void ClickMove(int, int) override				{ Die("move"); }
			int  KeyPressed(uint32_t, long, long, long) override		{ Die("key"); return 0; }
			void MouseWheel(int, int, int, int a) override	{ if (!Die("wheel")) Die("key wheel"); }
			void Resized(int w, int h) override				{ if (!Die("resized") && !Die("resize call")) TestWin::Resized(w, h); }
			void Activate(void) override						{ Die("activate"); }
			void Update(XContext) override					{ if (!Die("update")) Die("update now"); }
			void Timer(void) override						{ Die("timer"); }
			void DragEnter(int, int) override				{ Die("drag enter"); }
			void DragOver(int, int) override				{ Die("drag over"); }
			void DragLeave(void) override					{ Die("drag leave"); }
			void ReceiveFiles(const vector<string>&, int, int) override	{ Die("files"); }
			int  CalcHelpTip(int, int, int *, string&) override			{ Die("tip"); return 0; }
			bool Closed(void) override						{ Die("closed"); return true; }
		};
		Doomed * w = new Doomed;
		bool freed = false;
		QVERIFY(w->Open());
		w->freed = &freed;
		w->nested = nested;
		w->where = where;
		QPointer<XWinQtImpl> host(w->mImpl);
		QPointer<QWindow> win(w->Window());
		if (where == "down" || where == "drag click" || where == "drag" || where == "up")
		{
			QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, kSpot);
			if (win) QTest::mouseMove(win, kSpot + QPoint(20, 0));
			if (win) QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, kSpot);
			else	 QTestPrivate::qtestMouseButtons = Qt::NoButton;
		}
		else if (where == "move")			QTest::mouseMove(win, kSpot + QPoint(7, 7));
		else if (where == "wheel")			QTest::wheelEvent(win, kSpot, QPoint(120, 120));
		else if (where == "resized")		host->resize(350, 250);
		else if (where == "resize call")	w->Resize(350, 250);
		else if (where == "activate")		{ TestWin other; QVERIFY(other.Open()); host->activateWindow(); QTRY_VERIFY(!host); }
		else if (where == "update")			w->ForceRefresh();
		else if (where == "update now")		w->UpdateNow();
		else if (where == "timer")			w->SetTimerInterval(0.01);
		else if (where == "closed")			win->close();
		else if (where == "files")			DropFile(w, "/tmp/x");
		else if (where.startsWith("drag "))
		{
			QMimeData data;
			data.setUrls({ QUrl::fromLocalFile("/tmp/x") });
			QDragEnterEvent enter(QPointF(kSpot), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
			QDragMoveEvent over(QPointF(kSpot), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
			QDragLeaveEvent leave;
			for (QEvent * e : std::initializer_list<QEvent *>{ &enter, &over, &leave })
				if (host) QCoreApplication::sendEvent(host->content, e);
		}
		else if (where == "tip")
		{
			QHelpEvent e(QEvent::ToolTip, kSpot, host->mapToGlobal(kSpot));
			QCoreApplication::sendEvent(host->content, &e);
		}
		else
			for (int n = 0; n < 2; ++n)
			{
				QInputMethodEvent e;
				e.setCommitString("==");
				if (host) QCoreApplication::sendEvent(host->content, &e);
			}
		bool died = QTest::qWaitFor([&] { return host.isNull(); }, 2000);
		if (!died) delete w;
		QVERIFY(died);
		QVERIFY(!freed);
	}

	void busyUntilDeletedHandlerReturns_data()
	{
		QTest::addColumn<bool>("drag");
		QTest::newRow("down") << false;
		QTest::newRow("drag") << true;
	}
	void busyUntilDeletedHandlerReturns()
	{
		QFETCH(bool, drag);
		TestWin other;
		QVERIFY(other.Open());
		bool busy = false, too_soon = false;
		struct Bare : public TestWin {
			bool drag;
			std::function<void()> f;
			void ClickDown(int, int, int) override { if (!drag) { auto g = f; g(); } }
			void ClickDrag(int, int, int) override { auto g = f; g(); }
		};
		Bare * bare = new Bare;
		QVERIFY(bare->Open());
		bare->drag = drag;
		bare->f = [&]
		{
			delete bare;
			busy = XWin::IsBusy();
			other.Window()->close();
			QTest::qWait(30);
			too_soon = other.log.contains("closed");
		};
		QTest::mousePress(bare->Window(), Qt::LeftButton, Qt::NoModifier, kSpot);
		if (drag) QTest::mouseMove(bare->Window(), kSpot + QPoint(20, 0));
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QVERIFY(busy);
		QVERIFY(!too_soon);
		QTRY_COMPARE(other.log.count("closed"), 1);
	}

	void cleanExit_data()
	{
		QTest::addColumn<QString>("when");
		for (const char * s : { "before quit", "after XQt_Run", "after XQt_Shutdown", "never" })
			QTest::newRow(s) << s;
	}
	void cleanExit()						// needs its own process
	{
		QFETCH(QString, when);
		QProcess p;
		p.setProcessChannelMode(QProcess::ForwardedChannels);
		p.start(QCoreApplication::applicationFilePath(), { "--exit-test", when });
		QVERIFY(p.waitForFinished(15000));
		QCOMPARE(p.exitStatus(), QProcess::NormalExit);
		QCOMPARE(p.exitCode(), 0);
	}

	void closedFalseKeepsWindow()
	{
		TestWin w;
		QVERIFY(w.Open());
		w.Window()->close();
		QTRY_VERIFY(w.log.contains("closed"));
		QTest::qWait(50);
		QVERIFY(w.GetVisible());
		QCOMPARE(w.log.count("closed"), 1);

		w.close_result = true;
		w.Window()->close();
		QTRY_VERIFY(!w.GetVisible());
	}

	//-------------------------------------------------------------------------------------------------- wheel and keys

	void wheelAccumulates()
	{
		TestWin w;
		QVERIFY(w.Open());
		for (int n = 0; n < 7; ++n) QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 15));
		COMPARE_LOG(w.log, {});
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 15));
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
		QTest::wheelEvent(w.Window(), kSpot, QPoint(120, 0));
		COMPARE_LOG(w.log, { "wheel 1 axis 0", "wheel 1 axis 1" });
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, -240));
		COMPARE_LOG(w.log, { "wheel 1 axis 0", "wheel 1 axis 1", "wheel -2 axis 0" });
	}

	// The deltas of these three are those that Qt makes on the Mac.
	void wheelTurnedFast()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 120), QPoint(0, 20));
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
		w.log.clear();
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 120), QPoint(0, 100));
#if APL
		COMPARE_LOG(w.log, { "wheel 5 axis 0" });
#else
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
#endif
	}

	void wheelTurnedSlowly()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 120), QPoint(0, 1));
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
	}

	void trackpadGesture()
	{
		TestWin w;
		QVERIFY(w.Open());
		for (int n = 0; n < 10; ++n)
			QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 20), QPoint(0, 10), Qt::NoModifier, n ? Qt::ScrollUpdate : Qt::ScrollBegin);
		QTest::wheelEvent(w.Window(), kSpot, QPoint(), QPoint(), Qt::NoModifier, Qt::ScrollEnd);
#if APL
		COMPARE_LOG(w.log, { "wheel 1 axis 0", "wheel 1 axis 0", "wheel 1 axis 0", "wheel 1 axis 0", "wheel 1 axis 0" });
#else
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
#endif
	}

	void wheelTurnsAround()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::wheelEvent(w.Window(), kSpot, QPoint(90, 0));
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 90));
		COMPARE_LOG(w.log, {});
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, -120));
		COMPARE_LOG(w.log, { "wheel -1 axis 0" });
		QTest::wheelEvent(w.Window(), kSpot, QPoint(30, 0));		// sideways did not turn
		COMPARE_LOG(w.log, { "wheel -1 axis 0", "wheel 1 axis 1" });
	}

	void newGestureStartsAtZero()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 90));
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 90), QPoint(), Qt::NoModifier, Qt::ScrollBegin);
		QTest::wheelEvent(w.Window(), kSpot, QPoint(), QPoint(), Qt::NoModifier, Qt::ScrollEnd);
		COMPARE_LOG(w.log, {});
		QTest::wheelEvent(w.Window(), kSpot, QPoint(0, 30));
		COMPARE_LOG(w.log, { "wheel 1 axis 0" });
	}

	void modifierSendsMove()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::keyPress(w.Window(), Qt::Key_Shift);
		COMPARE_LOG(w.log, { "move" });
		QTest::keyRelease(w.Window(), Qt::Key_Shift);
		COMPARE_LOG(w.log, { "move", "move" });
		w.Press();
		w.log.clear();
		QTest::keyPress(w.Window(), Qt::Key_Shift);
		COMPARE_LOG(w.log, { "drag 0" });
		QTest::keyRelease(w.Window(), Qt::Key_Shift);
		w.Release();
	}

	void unhandledEqualsIsWheel()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::keyClick(w.Window(), '=');
		COMPARE_LOG(w.log, { "key =" });			// handled
		w.key_result = 0;
		w.log.clear();
		QTest::keyClick(w.Window(), '=');
		QTest::keyClick(w.Window(), '-');
		QTest::keyClick(w.Window(), 'a');
		COMPARE_LOG(w.log, { "key =", "wheel 1 axis 0", "key -", "wheel -1 axis 0", "key a" });
	}

	void keyUpNotDelivered()
	{
		TestWin w;
		QVERIFY(w.Open());
		QTest::keyPress(w.Window(), 'a');
		QVERIFY(XWin::IsKeyDown(GUI_VK_A));
		QTest::keyRelease(w.Window(), 'a');
		QVERIFY(!XWin::IsKeyDown(GUI_VK_A));
		COMPARE_LOG(w.log, { "key a" });
		QCOMPARE(w.last_vk, long(GUI_VK_A));
		QCOMPARE(w.last_flags, long(gui_DownFlag));
		w.log.clear();
		QTest::keyClick(w.Window(), Qt::Key_Tab);	// Qt would move its own focus
		COMPARE_LOG(w.log, { "key #9" });
	}

	void titleGivesFocusToTheList()						// and Tab still finds the field above it. Qt's Tab goes past that if the panel has a focus proxy
	{
		PanelWin w;
		QWidget * box = new QWidget, * list = new QWidget;
		QLineEdit * search = new QLineEdit;
		QVBoxLayout * column = new QVBoxLayout(box);
		column->setContentsMargins(10, 10, 10, 10);
		column->addWidget(search);
		column->addWidget(list, 1);
		list->setFocusPolicy(Qt::StrongFocus);
		w.AddPanel("tree", "Tree", xwin_panel_right, 200, box);
		XQt_SetPanelFocus(box, list);
		w.key_result = 0;
		QVERIFY(w.Open());
		QWidget * content = w.mImpl->content;
		QTRY_COMPARE(QApplication::focusWidget(), content);
		QDockWidget * dock = w.Dock("tree");
		for (const QPoint& at : { QPoint(40, 8), box->mapTo(dock, QPoint(3, box->height() / 2)) })
		{
			content->setFocus();
			QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, dock->mapTo(w.mImpl, at));
			QCOMPARE(QApplication::focusWidget(), list);
		}
		if (!APL)											// there the system says what Tab goes to
			for (bool back : { false, true })
			{
				content->setFocus();
				for (QWidget * next : back ? QList<QWidget *>{ list, search, content } : QList<QWidget *>{ search, list, content })
				{
					QTest::keyClick(w.Window(), back ? Qt::Key_Backtab : Qt::Key_Tab, back ? Qt::ShiftModifier : Qt::NoModifier);
					QCOMPARE(QApplication::focusWidget(), next);
				}
			}

		// Not active: Qt tells nobody of the focus
		{
			TestWin other;
			QVERIFY(other.Open());
			QTRY_VERIFY(QApplication::activeWindow() == other.mImpl);
			const QPoint at = dock->mapTo(w.mImpl, QPoint(40, 8));
			QVERIFY(w.MousePanel({ { at.x(), at.y() } }, 0, 0));
			QCOMPARE(w.mImpl->focusWidget(), list);
		}

		// A floating panel that gets the keyboard for the first time
		content->setFocus();
		dock->setFloating(true);
		QVERIFY(QTest::qWaitForWindowExposed(dock));
		dock->activateWindow();
		QTRY_COMPARE(QApplication::activeWindow(), dock);
		QTRY_COMPARE(QApplication::focusWidget(), list);
	}

	void escapeInPanel_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void escapeInPanel()									// goes back to the content. What it means to a widget in the panel comes first.
	{
		QFETCH(bool, floating);
		PanelWin w;
		QWidget * box = new QWidget;
		QTreeWidget * tree = new QTreeWidget;
		QLineEdit * search = new QLineEdit, * plain = new QLineEdit;
		search->setClearButtonEnabled(true);
		QVBoxLayout * column = new QVBoxLayout(box);
		for (QWidget * one : { static_cast<QWidget *>(search), static_cast<QWidget *>(plain), static_cast<QWidget *>(tree) }) column->addWidget(one);
		QTreeWidgetItem * item = new QTreeWidgetItem(tree, { "a" });
		item->setFlags(item->flags() | Qt::ItemIsEditable);
		tree->setCurrentItem(item);
		w.AddPanel("tree", "Tree", xwin_panel_right, 200, box);
		QVERIFY(w.Open());
		QWidget * content = w.mImpl->content;
		QDockWidget * dock = w.Dock("tree");
		dock->setFloating(floating);
		QVERIFY(QTest::qWaitForWindowExposed(dock));
		const auto enter = [&](QWidget * to)					// as a click does
		{
			to->setFocus();
			to->activateWindow();
			return QTest::qWaitFor([&] { return QApplication::focusWidget() == to && IsActiveForAll(to->window()->windowHandle()); });
		};
		const auto key = [&](bool repeats = false) { TellTimeOnX11(); qt_handleKeyEvent(box->window()->windowHandle(), QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier, "\x1b", repeats); };
		const auto is_back = [&] { return QTest::qWaitFor([&] { return QApplication::focusWidget() == content && QApplication::activeWindow() == w.mImpl && IsActiveForAll(w.Window()); }); };
		w.log.clear();

		QVERIFY(enter(tree));
		key();
		QVERIFY(is_back());

		// In the middle of a drag it does nothing: when the focus goes, the drag would end as if the button was up
		QVERIFY(enter(tree));
		const QPoint empty = tree->viewport()->mapTo(box->window(), tree->viewport()->rect().center());
		TellTimeOnX11();
		QTest::mousePress(box->window()->windowHandle(), Qt::LeftButton, Qt::NoModifier, empty);
		key();
		QCOMPARE(QApplication::focusWidget(), tree);
		QTest::mouseRelease(box->window()->windowHandle(), Qt::LeftButton, Qt::NoModifier, empty);
		QCOMPARE(QApplication::focusWidget(), tree);

		search->setText("abc");
		QVERIFY(enter(search));
		key();
		QCOMPARE(search->text(), QString());
		QCOMPARE(QApplication::focusWidget(), search);
		key(true);												// still held
		QCOMPARE(QApplication::focusWidget(), search);
		key();
		QVERIFY(is_back());

		plain->setText("abc");
		QVERIFY(enter(plain));
		key();
		QVERIFY(is_back());
		QCOMPARE(plain->text(), QString("abc"));

		// An open editor
		QVERIFY(enter(tree));
		tree->editItem(item);
		QLineEdit * editor = tree->findChild<QLineEdit *>();
		QVERIFY(editor && editor->hasFocus());
		editor->setText("typed");
		key();
		QCOMPARE(item->text(0), QString("a"));
		QCOMPARE(QApplication::focusWidget(), tree);
		key();
		QVERIFY(is_back());
		QCOMPARE(item->text(0), QString("a"));
		QCOMPARE(w.log.filter("key"), QStringList());

		// In the content it is a key as any other, but not while it is held since it was in the panel
		qt_handleKeyEvent(w.Window(), QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier, "\x1b", true);
		QCOMPARE(w.log.filter("key"), QStringList());
		QTest::keyClick(w.Window(), Qt::Key_Escape);
		QCOMPARE(w.log.filter("key"), QStringList("key #27"));
		QCOMPARE(QApplication::focusWidget(), content);
	}

	void tabLeavesTheContent()								// if the XWin has no use for it
	{
		PanelWin w;
		w.widget->setFocusPolicy(Qt::StrongFocus);
		QVERIFY(w.Open());
		QTRY_COMPARE(QApplication::focusWidget(), w.mImpl->content);
		const auto tab = [&](Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(w.Window(), m & Qt::ShiftModifier ? Qt::Key_Backtab : Qt::Key_Tab, m); };
		w.key_result = 0;
		for (Qt::KeyboardModifier m : { Qt::NoModifier, Qt::ShiftModifier })
		{
			tab(m);
			QCOMPARE(QApplication::focusWidget(), w.widget.data());
			tab(m);
			QCOMPARE(QApplication::focusWidget(), w.mImpl->content);
		}
		QCOMPARE(w.log.count("key #9"), 2);				// it is asked first
		tab(Qt::ControlModifier);
		QCOMPARE(QApplication::focusWidget(), w.mImpl->content);
		w.key_result = 1;
		tab();
		QCOMPARE(QApplication::focusWidget(), w.mImpl->content);

		// Alone, it keeps the focus
		w.key_result = 0;
		w.Dock()->hide();
		QCOMPARE(QApplication::focusWidget(), w.mImpl->content);
		tab();
		QCOMPARE(QApplication::focusWidget(), w.mImpl->content);
	}

	void inputMethodCommit()
	{
		TestWin w;
		QVERIFY(w.Open());
		QVERIFY(w.mImpl->content->testAttribute(Qt::WA_InputMethodEnabled));
		QTRY_COMPARE(QGuiApplication::focusObject(), w.mImpl->content);		// where input methods send their text
		QInputMethodEvent composing("e", {});
		QCoreApplication::sendEvent(w.mImpl->content, &composing);
		COMPARE_LOG(w.log, {});
		QInputMethodEvent e;
		e.setCommitString(QString::fromUtf8("\xC3\xA9\xE6\xBC\xA2"));
		QCoreApplication::sendEvent(w.mImpl->content, &e);
		COMPARE_LOG(w.log, { "key \xC3\xA9", "key \xE6\xBC\xA2" });
	}

	// Plasma's input method takes a held key from windows that have one
	void noInputMethodWithoutText()
	{
		class KeysWin : public TestWin {
			bool	HasTextInput(void) override		{ return false; }
		} w;
		QVERIFY(w.Open());
		QTRY_COMPARE(QGuiApplication::focusObject(), w.mImpl->content);
		QInputMethodQueryEvent query(Qt::ImEnabled);
		QCoreApplication::sendEvent(w.mImpl->content, &query);
		QVERIFY(!query.value(Qt::ImEnabled).toBool());
		QTest::keyPress(w.Window(), '.');
		QVERIFY(XWin::IsKeyDown(GUI_VK_PERIOD));
		QTest::keyRelease(w.Window(), '.');
		COMPARE_LOG(w.log, { "key ." });
	}

	//-------------------------------------------------------------------------------------------------- the rest

	void modalReturnsAtOnce()
	{
		TestWin w;
		QVERIFY(w.Open());
		{
			TestWin modal(kStyle | xwin_style_modal);
			COMPARE_LOG(modal.log, {});
			QVERIFY(modal.Open());
			w.log.clear();
			w.Press();
			w.Release();
			COMPARE_LOG(w.log, {});
			modal.Press();
			modal.Release();
			modal.log.removeAll("move");
			COMPARE_LOG(modal.log, { "down 0", "up 0" });
		}
		QTest::qWait(50);
		w.log.clear();
		w.Press();
		w.Release();
		w.log.removeAll("move");
		COMPARE_LOG(w.log, { "down 0", "up 0" });
	}

	// Showing a window calls back into others at once. If one of those runs a nested loop, the new window is not complete yet.
	void noCallbacksDuringConstructionInNestedLoop()
	{
		TestWin w;
		QVERIFY(w.Open());
		int loops = 0;
		XWinQtImpl * half_built = nullptr;
		w.on_up = [&]
		{
			++loops;
			for (QWidget * t : QApplication::topLevelWidgets())
				if (auto im = dynamic_cast<XWinQtImpl *>(t))
					if (im != w.mImpl) half_built = im;
			if (half_built) Later([&] { half_built->close(); });
			XWinQtBusy busy;
			QEventLoop loop;
			QTimer::singleShot(50, &loop, [&] { loop.exit(); });
			loop.exec();
		};
		w.Press();
		TestWin modal(kStyle | xwin_style_modal);		// ends the gesture of w, so on_up runs inside this constructor
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QCOMPARE(loops, 1);
		QCOMPARE(half_built, modal.mImpl);
		QCOMPARE(modal.log + modal.sys, QStringList());
		QTRY_VERIFY(modal.log.contains("closed"));		// later, when it is complete
		QVERIFY(modal.sys.contains("resized 400 300"));
	}

	void updateNowPaintsNow()
	{
		TestWin w;
		w.UpdateNow();						// before any event loop has run, as the start window does
		QVERIFY(w.sys.contains("update"));
		QTest::qWait(50);
		w.sys.clear();
		w.UpdateNow();
		QVERIFY(w.sys.contains("update"));

		QTest::qWait(50);
		w.sys.clear();
		w.ForceRefresh();
		QCOMPARE(w.sys, QStringList());		// later
		QTRY_COMPARE(w.sys, List({ "update" }));
	}

	void DropFile(TestWin * w, const QString& path)
	{
		QMimeData data;
		data.setUrls({ QUrl::fromLocalFile(path) });
		QPointer<QWidget> content(w->mImpl->content);
		QDragEnterEvent enter(QPointF(kSpot), Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(content, &enter);
		QVERIFY(enter.isAccepted());
		QDropEvent drop(kSpot, Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(content, &drop);
		QVERIFY(drop.isAccepted());
		QCOMPARE(drop.dropAction(), Qt::CopyAction);
	}

	void filesDropped()
	{
		QString path = QDir::tempPath() + QString::fromUtf8("/\xC3\xBC \xE6\xBC\xA2.obj");
		{
			TestWin w;
			QVERIFY(w.Open());
			DropFile(&w, path);
			QCOMPARE(w.log, QStringList({ "drag enter", "file " + QDir::toNativeSeparators(path) + " at 100 100" }));

			QMimeData text;
			text.setText("not a file");
			QDragEnterEvent enter(QPointF(kSpot), Qt::CopyAction, &text, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(w.mImpl->content, &enter);
			QVERIFY(!enter.isAccepted());

			w.log.clear();
			QDragLeaveEvent leave;
			QCoreApplication::sendEvent(w.mImpl->content, &leave);		// Qt sends it all the same
			COMPARE_LOG(w.log, {});
			QMimeData data;
			data.setUrls({ QUrl::fromLocalFile(path) });
			QDragEnterEvent again(QPointF(kSpot), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(w.mImpl->content, &again);
			QCoreApplication::sendEvent(w.mImpl->content, &leave);
			QCoreApplication::sendEvent(w.mImpl->content, &leave);
			COMPARE_LOG(w.log, { "drag enter", "drag leave" });
		}
		TestWin no_files(kStyle, 0);
		QVERIFY(no_files.Open());
		QMimeData data;
		data.setUrls({ QUrl::fromLocalFile(path) });
		QDropEvent drop(kSpot, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(no_files.mImpl->content, &drop);
		COMPARE_LOG(no_files.log, {});
	}

	void fileDropActions_data()
	{
		const Qt::DropActions move = Qt::MoveAction, copy = Qt::CopyAction;
		QTest::addColumn<Qt::DropActions>("allowed");
		QTest::addColumn<bool>("taken");
		QTest::newRow("move only") << move << false;			// the sender would delete a file that we only open
		QTest::newRow("copy only") << copy << true;
		QTest::newRow("both") << (move | copy) << true;
	}
	void fileDropActions()						// what the sender hears
	{
		QFETCH(Qt::DropActions, allowed);
		QFETCH(bool, taken);
		const Qt::DropAction told = taken ? Qt::CopyAction : Qt::IgnoreAction;
		TestWin w;
		QVERIFY(w.Open());
		QMimeData data;
		data.setUrls({ QUrl::fromLocalFile(QDir::tempPath() + "/a.obj") });
		QWindow * win = w.Window();
		QPointF at = QHighDpi::toNativeLocalPosition(QPointF(kSpot), win);
		for (int i = 0; i < 2; ++i)				// enter, move
		{
			QPlatformDragQtResponse r = QWindowSystemInterface::handleDrag(win, &data, at.toPoint(), allowed, Qt::LeftButton, Qt::NoModifier);
			QCOMPARE(r.isAccepted(), taken);
			QCOMPARE(r.acceptedAction(), told);
		}
		QPlatformDropQtResponse r = QWindowSystemInterface::handleDrop(win, &data, at.toPoint(), allowed, Qt::NoButton, Qt::NoModifier);
		QCOMPARE(r.isAccepted(), taken);
		QCOMPARE(r.acceptedAction(), told);
		QCOMPARE(w.log.filter("file ").size(), taken ? 1 : 0);

		w.log.clear();							// the keys can change what is on offer during a drag
		QWindowSystemInterface::handleDrag(win, &data, at.toPoint(), Qt::CopyAction, Qt::LeftButton, Qt::NoModifier);
		QVERIFY(!QWindowSystemInterface::handleDrop(win, &data, at.toPoint(), Qt::MoveAction, Qt::NoButton, Qt::NoModifier).isAccepted());
		QCOMPARE(w.log.first(), QString("drag enter"));
		QCOMPARE(w.log.last(), QString("drag leave"));
		QVERIFY(w.log.filter("file ").isEmpty());
	}

	void helpTip()
	{
		TestWin w;
		QVERIFY(w.Open());
		(void) QTest::qWaitForWindowActive(w.Window());		// can come late on Wayland, and Qt hides a tip then
		QHelpEvent e(QEvent::ToolTip, kSpot, w.mImpl->mapToGlobal(kSpot));
		QCoreApplication::sendEvent(w.mImpl->content, &e);
		QVERIFY(!QToolTip::isVisible());
		int b[4] = { 80, 80, 140, 120 };
		std::copy(b, b + 4, w.tip_bounds);
		QCoreApplication::sendEvent(w.mImpl->content, &e);
		QTRY_VERIFY(QToolTip::isVisible());		// Windows fades it in
		QCOMPARE(QToolTip::text(), QString("a tip"));
		w.Move(QPoint(135, 115));
		QTest::qWait(400);
		QVERIFY(QToolTip::isVisible());
		w.Move(QPoint(150, 115));
		QTRY_VERIFY(!QToolTip::isVisible());
	}

	void cursorShape()
	{
		TestWin w;
		w.SetCursorShape(gui_Cursor_Resize_H);
		QCOMPARE(w.mImpl->content->cursor().shape(), Qt::SizeHorCursor);
		w.SetCursorShape(gui_Cursor_Resize_V);
		QCOMPARE(w.mImpl->content->cursor().shape(), Qt::SizeVerCursor);
		w.SetCursorShape(gui_Cursor_Arrow);
		QCOMPARE(w.mImpl->content->cursor().shape(), Qt::ArrowCursor);
	}

	//-------------------------------------------------------------------------------------------------- panels

	void panelTakesRoomFromContent()
	{
		PanelWin w;
		QCOMPARE(w.log + w.sys, QStringList());			// still under construction
		QCOMPARE(w.Client(), QSize(800, 600));
		QVERIFY(w.Bounds().width() < 600 && w.Bounds().width() > 550);
		QCOMPARE(w.Bounds().height(), 600);
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QTRY_VERIFY(w.Agrees());
		QTest::qWait(100);
		QCOMPARE(w.Client(), QSize(800, 600));
		QCOMPARE(w.mImpl->geometry().size(), QSize(800, 600));
		QCOMPARE(w.Dock()->width(), 200);
		QVERIFY(w.widget->isVisible());
		QVERIFY(w.Agrees());

		w.AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);
		QVERIFY(w.Agrees());							// at once, as after Resize
		QVERIFY(w.Bounds().width() < 450);
		QCOMPARE(w.Dock()->width(), 200);
		QCOMPARE(w.Dock("props")->width(), 150);
		QCOMPARE(w.Client(), QSize(800, 600));
	}

	void windowWithoutPanels()
	{
		TestWin w;
		w.ShowAllPanels();
		int x = 0, y = 0;
		w.GetClientSize(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(400, 300));
		w.Resize(500, 350);
		w.GetClientSize(&x, &y);
		QCOMPARE(QPoint(x, y), QPoint(500, 350));
	}

	void resizeWithPanel_data()
	{
		QTest::addColumn<int>("style");
		QTest::newRow("visible") << kStyle;
		QTest::newRow("hidden") << (int) xwin_style_resizable;
		QTest::newRow("maximised") << (kStyle | xwin_style_fullscreen);
	}
	void resizeWithPanel()
	{
		QFETCH(int, style);
		struct SavedSizeWin : public PanelWin {			// a document with a saved window size
			SavedSizeWin(int style) : PanelWin(style)	{ Resize(900, 550); client = Client(); agrees = Agrees(); }
			QSize	client;
			bool	agrees;
		} w(style);
		QCOMPARE(w.client, QSize(900, 550));
		QVERIFY(w.agrees);
		if (style & xwin_style_visible) QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QTest::qWait(300);
		QCOMPARE(w.Client(), QSize(900, 550));
		QVERIFY(w.Agrees());

		w.Resize(1000, 600);
		QCOMPARE(w.Client(), QSize(1000, 600));
		QVERIFY(w.Agrees());
		QCOMPARE(w.Dock()->width(), 200);
		w.SetVisible(true);
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QTest::qWait(300);
		QCOMPARE(w.Client(), QSize(1000, 600));
		QCOMPARE(w.mImpl->geometry().size(), QSize(1000, 600));
		QCOMPARE(w.Dock()->width(), 200);
		QVERIFY(w.Agrees());
	}

	void maximisedWithPanel()
	{
		PanelWin w(kStyle | xwin_style_fullscreen);
		QVERIFY(QTest::qWaitForWindowExposed(w.Window()));
		QTRY_VERIFY(w.Client().width() > QGuiApplication::primaryScreen()->availableGeometry().width() * 3 / 4);
		QTRY_VERIFY(w.Agrees());
		QCOMPARE(w.Client(), w.mImpl->geometry().size());
		QCOMPARE(w.Dock()->width(), 200);				// all the new room goes to the content

		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		w.mImpl->resizeDocks({ w.Dock() }, { 300 }, Qt::Horizontal);
		QTRY_COMPARE(w.Dock()->width(), 300);
		struct NextWin : public PanelWin {				// the next document gets the layout before the window has its size
			NextWin(const string& layout) : PanelWin(kStyle | xwin_style_fullscreen) { fits = SetPanelLayout(layout); }
			bool fits;
		} next(w.GetPanelLayout());
		QVERIFY(next.fits);
		QVERIFY(QTest::qWaitForWindowExposed(next.Window()));
		QTRY_VERIFY(next.Client().width() > QGuiApplication::primaryScreen()->availableGeometry().width() * 3 / 4);
		QTRY_VERIFY(next.Agrees());
		QCOMPARE(next.Side(), Qt::RightDockWidgetArea);
		QCOMPARE(next.Dock()->width(), 300);
	}

	void menuBarWithPanel_data()
	{
		QTest::addColumn<int>("style");
		QTest::newRow("visible") << kStyle;
		QTest::newRow("hidden") << (int) xwin_style_resizable;
	}
	void menuBarWithPanel()
	{
		QFETCH(int, style);
		PanelWin w(style);
		XMenuModel menu;
		menu.title = "File";
		for (int n = 0; n < 2; ++n)						// appears, and is replaced
		{
			w.SetMenuBarModel({ &menu }, true);
			QTest::qWait(200);
			QCOMPARE(w.Client(), QSize(800, 600));
			QCOMPARE(w.Bounds().height(), 600);
			QCOMPARE(w.Bounds(), w.mImpl->content->size());
			QVERIFY(w.Bounds().width() < 600);
		}
		w.Resize(900, 650);
		QCOMPARE(w.Client(), QSize(900, 650));
		QVERIFY(w.Agrees());
		QCOMPARE(w.Bounds().height(), 650);
	}

	void panelLayoutRoundTrip()
	{
		PanelWin w;
		QVERIFY(w.Open());
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		w.mImpl->resizeDocks({ w.Dock() }, { 250 }, Qt::Horizontal);
		QTRY_COMPARE(w.Dock()->width(), 250);
		string right = w.GetPanelLayout();
		w.ShowAllPanels();
		QCOMPARE(w.Side(), Qt::LeftDockWidgetArea);
		QVERIFY(w.SetPanelLayout(right));
		QCOMPARE(w.Side(), Qt::RightDockWidgetArea);
		QCOMPARE(w.GetPanelLayout(), right);
		QVERIFY(w.Agrees());
		QVERIFY(!w.SetPanelLayout("nonsense"));
		QVERIFY(!w.SetPanelLayout(""));
		QVERIFY(!w.SetPanelLayout(right.substr(0, right.size() / 2)));
		QCOMPARE(w.GetPanelLayout(), right);

		w.Dock()->close();
		string closed = w.GetPanelLayout();
		w.ShowAllPanels();
		QVERIFY(w.SetPanelLayout(closed));
		QVERIFY(!w.Dock()->isVisible());
		QCOMPARE(w.Bounds(), w.Rest());
		QVERIFY(w.Agrees());

		w.ShowAllPanels();
		w.Dock()->setFloating(true);
		string floating = w.GetPanelLayout();
		w.ShowAllPanels();
		QVERIFY(w.SetPanelLayout(floating));
		QVERIFY(w.Dock()->isFloating() && w.Dock()->isVisible());

		struct NextWin : public PanelWin {				// a new window with the stored layout
			NextWin(const string& layout) { fits = SetPanelLayout(layout); }
			bool fits;
		} next(right);
		QVERIFY(next.fits);
		QCOMPARE(next.sys, QStringList());
		QVERIFY(next.Open());
		QCOMPARE(next.Side(), Qt::RightDockWidgetArea);
		QCOMPARE(next.Dock()->width(), 250);
		QCOMPARE(next.Client(), QSize(800, 600));
	}

	void panelsBesideEachOther()							// the user can put one there, it stays in a stored layout, and Restore Frames puts it back
	{
		struct Win : public TestWin {
			bool fits = false;
			Win(const string& layout = string()) : TestWin(kStyle, 1, 960, 600)
			{
				SetMinContentSize(100, 100);
				AddPanel("lib", "Library", xwin_panel_left, 150, new QWidget);
				AddPanel("a", "A", xwin_panel_right, 300, new QWidget);
				AddPanel("b", "B", xwin_panel_right, 300, new QWidget, 0.5);
				if (!layout.empty()) fits = SetPanelLayout(layout);
			}
			QDockWidget *	Dock(const char * id)	{ return mImpl->findChild<QDockWidget *>(id); }
			bool	Beside(void)		{ return Dock("a")->y() == Dock("b")->y() && Dock("a")->height() == Dock("b")->height() && Dock("b")->x() > Dock("a")->geometry().right(); }
			bool	Below(void)			{ return Dock("a")->x() == Dock("b")->x() && Dock("b")->y() > Dock("a")->geometry().bottom(); }
			void	Mouse(QEvent::Type type, const QPoint& at)
			{
				QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(Window(), at, Window()->mapToGlobal(at),
					type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type);
				QTest::qWait(20);
			}
		} w;
		QVERIFY(w.Open());
		QVERIFY(w.Below());
		XWinQtImpl * im = w.mImpl;
		if (QGuiApplication::platformName() == "xcb")		// elsewhere the system moves the panel, or Qt doesn't dock it in one drag
		{
			const QPoint from = w.Dock("b")->mapTo(im, QPoint(40, 8)), to(w.Dock("a")->geometry().right() - 12, (w.Dock("a")->y() + w.Dock("b")->geometry().bottom()) / 2);		// "a" is as high as both during the drag
			w.Mouse(QEvent::MouseButtonPress, from);
			for (int n = 1; n <= 10; ++n) w.Mouse(QEvent::MouseMove, from + (to - from) * n / 10);
			w.Mouse(QEvent::MouseButtonRelease, to);
		}
		else im->splitDockWidget(w.Dock("a"), w.Dock("b"), Qt::Horizontal);
		QTRY_VERIFY(!w.Dock("b")->isFloating() && w.Beside());
		im->resizeDocks({ w.Dock("a"), w.Dock("b") }, { 200, 250 }, Qt::Horizontal);
		QTest::qWait(50);
		const string layout = w.GetPanelLayout();
		const QRect a = w.Dock("a")->geometry(), b = w.Dock("b")->geometry();

		w.Dock("a")->close();								// and back, as with its button in the strip
		QTest::qWait(20);
		w.Dock("a")->show();
		QTRY_VERIFY(w.Beside());
		w.ShowAllPanels();
		QTRY_VERIFY(w.Below());
		QVERIFY(abs(w.Dock("a")->width() - 300) <= 1 && abs(w.Dock("a")->height() - w.Dock("b")->height()) <= 5);
		QVERIFY(w.SetPanelLayout(layout));
		QCOMPARE(w.Dock("a")->geometry(), a);
		QCOMPARE(w.Dock("b")->geometry(), b);
		w.SetVisible(false);

		Win next(layout);
		QVERIFY(next.fits);
		QVERIFY(next.Open());
		QTRY_VERIFY(next.Beside());
		QCOMPARE(next.Dock("a")->width(), a.width());
		QCOMPARE(next.Dock("b")->width(), b.width());
	}

	void layoutReturnsInNewWindow_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("closed") << false;
		QTest::newRow("floating") << true;
	}
	void layoutReturnsInNewWindow()
	{
		QFETCH(bool, floating);
		string layout;
		{
			PanelWin w;
			QVERIFY(w.Open());
			if (floating)	w.Dock()->setFloating(true);
			else			w.Dock()->close();
			QTRY_COMPARE(w.Bounds(), w.Rest());
			layout = w.GetPanelLayout();
		}
		struct NextWin : public PanelWin {
			NextWin(const string& layout) { fits = SetPanelLayout(layout); }
			bool fits;
		} next(layout);
		QVERIFY(next.fits);
		QVERIFY(next.Open());
		QCOMPARE(next.Dock()->isVisible(), floating);
		QCOMPARE(next.Dock()->isFloating(), floating);
		QTRY_COMPARE(next.mImpl->content->size(), next.Rest());
		QCOMPARE(next.Bounds(), next.Rest());
		QCOMPARE(next.Client(), QSize(800, 600));
		QCOMPARE(next.GetPanelLayout(), layout);

		next.ShowAllPanels();
		QVERIFY(next.Dock()->isVisible() && !next.Dock()->isFloating());
		QCOMPARE(next.Side(), Qt::LeftDockWidgetArea);
		QCOMPARE(next.Dock()->width(), 200);
		QTRY_VERIFY(next.Agrees());
		QVERIFY(next.Bounds().width() < 600);
		QCOMPARE(next.Client(), QSize(800, 600));
	}

	void layoutOfOtherPanels()							// can't take a panel from the user
	{
		PanelWin w;
		QVERIFY(w.Open());
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea));
		const string before = w.GetPanelLayout();
		const int width_before = w.Dock()->width();
		QVERIFY(!w.SetPanelLayout(w.mImpl->saveState(XWinQtImpl::layout_version + 1).toBase64().toStdString()));
		QCOMPARE(w.GetPanelLayout(), before);

		TestWin other;
		other.AddPanel("other", "Other", xwin_panel_left, 200, new QWidget);
		for (const string& layout : { other.GetPanelLayout(), QMainWindow().saveState(XWinQtImpl::layout_version).toBase64().toStdString() })
		{
			w.SetPanelLayout(layout);
			QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea));
			QCOMPARE(w.Side(), Qt::RightDockWidgetArea);
			// Qt makes it as narrow as it can be. It is empty, so what it needs is a title that can be read. That depends on the font.
			const int width = w.Dock()->width(), needs = w.Dock()->minimumSizeHint().width();
			QVERIFY2(needs > 0 && width >= needs && width <= width_before && w.Bounds().width() > 400,
					 qPrintable(QString("the panel is %1 wide, was %2 and needs %3, the content is %4").arg(width).arg(width_before).arg(needs).arg(w.Bounds().width())));
		}
		w.AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);		// not in the layout
		w.SetPanelLayout(before);
		QVERIFY(w.Dock("props")->isVisible());
		QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea, "props"));
	}

	void damagedLayout()								// cut off anywhere
	{
		PanelWin w;
		QVERIFY(w.Open());
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		w.Dock()->close();
		const QByteArray layout = w.mImpl->saveState(XWinQtImpl::layout_version);
		w.ShowAllPanels();
		for (int size = 0; size < layout.size(); ++size)
		{
			QVERIFY2(!w.SetPanelLayout(layout.first(size).toBase64().toStdString()), qPrintable(QString::number(size)));
			QVERIFY2(w.Fits(true, Qt::LeftToolBarArea), qPrintable(QString::number(size)));
			QCOMPARE(w.Side(), Qt::LeftDockWidgetArea);
		}
		QVERIFY(w.SetPanelLayout(layout.toBase64().toStdString()));
		QVERIFY(w.Fits(false, Qt::RightToolBarArea));
	}

	void damagedLayoutInNewWindow()
	{
		QByteArray layout;
		{
			PanelWin w;
			QVERIFY(w.Open());
			w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
			w.Dock()->close();
			layout = w.mImpl->saveState(XWinQtImpl::layout_version);
		}
		for (int size = 0; size < layout.size(); size += 10)	// a window for each, as a document gets its layout
		{
			PanelWin w(xwin_style_resizable);
			QVERIFY2(!w.SetPanelLayout(layout.first(size).toBase64().toStdString()), qPrintable(QString::number(size)));
			w.SetVisible(true);
			QVERIFY(w.Open());
			QTRY_VERIFY2(w.Fits(true, Qt::LeftToolBarArea), qPrintable(QString::number(size)));
			QCOMPARE(w.Side(), Qt::LeftDockWidgetArea);
			QCOMPARE(w.Dock()->width(), 200);
		}
	}

	void closedPanelComesBack()
	{
		PanelWin w;
		QVERIFY(w.Open());
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		w.mImpl->resizeDocks({ w.Dock() }, { 300 }, Qt::Horizontal);
		w.Dock()->close();
		QTRY_COMPARE(w.Bounds(), w.Rest());		// the content gets the room
		QTRY_VERIFY(w.Agrees());
		QCOMPARE(w.Client(), QSize(800, 600));
		w.ShowAllPanels();
		QVERIFY(w.Dock()->isVisible());
		QCOMPARE(w.Side(), Qt::LeftDockWidgetArea);
		QCOMPARE(w.Dock()->width(), 200);
		QVERIFY(w.Agrees());

		w.Dock()->setFloating(true);
		w.Dock()->close();
		w.ShowAllPanels();
		QVERIFY(w.Dock()->isVisible() && !w.Dock()->isFloating());
		QCOMPARE(w.Side(), Qt::LeftDockWidgetArea);

		for (int width : { 1100, 500 })			// it keeps its width in a window of another size
		{
			w.mImpl->resizeDocks({ w.Dock() }, { 300 }, Qt::Horizontal);
			w.Resize(width, 500);
			QTRY_COMPARE(w.mImpl->width(), width);
			w.ShowAllPanels();
			QCOMPARE(w.Dock()->width(), 200);
			QCOMPARE(w.Client(), QSize(width, 500));
			QTRY_VERIFY(w.Agrees());
		}
	}

	void floatingPanelKeepsClientSize()
	{
		PanelWin w;
		QVERIFY(w.Open());
		w.Dock()->setFloating(true);
		QTRY_COMPARE(w.Bounds(), w.Rest());
		QTRY_VERIFY(w.Agrees());
		QCOMPARE(w.Client(), QSize(800, 600));
		w.Resize(700, 500);
		QCOMPARE(w.Client(), QSize(700, 500));
		QCOMPARE(w.Bounds(), w.Rest());
		w.Dock()->setFloating(false);
		QTRY_VERIFY(w.Bounds().width() < 500);
		QCOMPARE(w.Client(), QSize(700, 500));
	}

	void stripHidesAndShowsPanel_data()
	{
		QTest::addColumn<bool>("right");
		QTest::newRow("left") << false;
		QTest::newRow("right") << true;
	}
	void stripHidesAndShowsPanel()
	{
		QFETCH(bool, right);
		const Qt::ToolBarArea strip = right ? Qt::RightToolBarArea : Qt::LeftToolBarArea;
		PanelWin w;
		QVERIFY(w.Open());
		QVERIFY(w.Button());
		if (right) w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		w.mImpl->resizeDocks({ w.Dock() }, { 270 }, Qt::Horizontal);
		QTRY_COMPARE(w.Dock()->width(), 270);
		QTRY_VERIFY(w.Fits(true, strip));

		// From the menu bar to the bottom, at the edge
		QToolButton * button = w.Button();
		const QRect at = button->parentWidget()->geometry();
		QCOMPARE(at.height(), 600);
		QVERIFY(at.width() > 10 && at.width() < 40);
		QCOMPARE(right ? at.right() : at.left(), right ? 799 : 0);
		QVERIFY(button->height() > button->width());

		w.mImpl->content->setFocus();
		for (int n = 0; n < 2; ++n)
		{
			w.sys.clear();
			w.ClickButton();
			QTRY_VERIFY(w.Fits(false, strip));
			QCOMPARE(w.Bounds(), w.Rest());
			w.sys.clear();
			w.ClickButton();
			QTRY_VERIFY(w.Fits(true, strip));
			QCOMPARE(w.Side(), right ? Qt::RightDockWidgetArea : Qt::LeftDockWidgetArea);
			QCOMPARE(w.Dock()->width(), 270);
			QCOMPARE(w.mImpl->focusWidget(), w.mImpl->content);		// also if the system has not activated the window yet
			QTRY_VERIFY(w.mImpl->content->hasFocus());
		}
	}

	void stripKeepsPanelFloating()
	{
		PanelWin w;
		QVERIFY(w.Open());
		QVERIFY(w.Button());
		w.Dock()->setFloating(true);
		w.Dock()->resize(320, 240);
		QTRY_VERIFY(w.Fits(true, Qt::LeftToolBarArea));
		w.mImpl->activateWindow();
		QVERIFY(QTest::qWaitForWindowActive(w.Window()));
		w.ClickButton();
		QTRY_VERIFY(w.Fits(false, Qt::LeftToolBarArea));
		w.ClickButton();
		QTRY_VERIFY(w.Fits(true, Qt::LeftToolBarArea));
		QVERIFY(w.Dock()->isFloating());
		QVERIFY(QTest::qWaitForWindowExposed(w.Dock()->windowHandle()));
		QTRY_COMPARE(w.Dock()->size(), QSize(320, 240));				// the system decides which window has the focus
		QCOMPARE(w.Bounds(), w.Rest());
	}

	void stripFollowsPanel()
	{
		PanelWin w;
		QVERIFY(w.Open());
		QVERIFY(w.Fits(true, Qt::LeftToolBarArea));
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());	// as a drag does
		QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea));
		w.Dock()->close();
		QTRY_VERIFY(w.Fits(false, Qt::RightToolBarArea));
		w.ClickButton();
		w.Dock()->setFloating(true);
		QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea));
		w.mImpl->addDockWidget(Qt::BottomDockWidgetArea, w.Dock());	// has no strip
		w.Dock()->setFloating(false);
		QTRY_VERIFY(w.Fits(true, Qt::RightToolBarArea));
		w.ShowAllPanels();
		QVERIFY(w.Fits(true, Qt::LeftToolBarArea));

		// The panel's own close button, and the menu of Qt
		QAbstractButton * close = w.Dock()->findChild<QAbstractButton *>("qt_dockwidget_closebutton");
		QVERIFY(close);
		QTest::mouseClick(close, Qt::LeftButton);
		QTRY_VERIFY(w.Fits(false, Qt::LeftToolBarArea));
		w.Dock()->toggleViewAction()->trigger();
		QTRY_VERIFY(w.Fits(true, Qt::LeftToolBarArea));
		w.ClickButton();
		w.ShowAllPanels();
		QVERIFY(w.Fits(true, Qt::LeftToolBarArea));
	}

	void stripWithTwoPanels()
	{
		PanelWin w;
		w.AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);
		QVERIFY(w.Open());
		QVERIFY(w.Button());
		QCOMPARE(w.Strip(), Qt::LeftToolBarArea);
		QCOMPARE(w.Strip("props"), Qt::RightToolBarArea);
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());
		QTRY_COMPARE(w.Strip(), Qt::RightToolBarArea);
		w.widget->setFocusPolicy(Qt::StrongFocus);
		w.Dock("props")->widget()->setFocusPolicy(Qt::StrongFocus);
		w.widget->setFocus();
		w.ClickButton("props");
		QVERIFY(!w.Dock("props")->isVisible() && w.Dock()->isVisible());
		QCOMPARE(w.mImpl->focusWidget(), w.widget.data());
		w.ClickButton("props");
		w.ClickButton();
		QVERIFY(w.Dock("props")->isVisible() && !w.Dock()->isVisible());
		QCOMPARE(w.mImpl->focusWidget(), w.mImpl->content);
	}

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

	void titleButtonsFollowTheme_data()
	{
		QTest::addColumn<bool>("to_dark");
		QTest::newRow("to dark") << true;
		QTest::newRow("to light") << false;
	}
	void titleButtonsFollowTheme()						// while the window is open. They look as in a window that is made after the change.
	{
#if !IBM
		QSKIP("only on Windows does Qt draw them with a font, and take the scheme that a program asks for at once");
#endif
		QFETCH(bool, to_dark);
		struct Asked { ~Asked() { QGuiApplication::styleHints()->unsetColorScheme(); } } asked;
		auto ask = [](bool dark) { QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light); };
		// Not the pixmap of the icon: that is drawn anew in any other size than the one on the screen
		auto look = [](PanelWin& w, const char * button) { return w.Dock()->findChild<QAbstractButton *>(button)->grab().toImage(); };
		const char * const buttons[] = { "qt_dockwidget_floatbutton", "qt_dockwidget_closebutton" };
		ask(!to_dark);
		PanelWin w, floats;
		QVERIFY(w.Open() && floats.Open());
		const QImage before[] = { look(w, buttons[0]), look(w, buttons[1]) };
		floats.Dock()->setFloating(true);
		ask(to_dark);
		floats.Dock()->setFloating(false);
		PanelWin fresh;
		QVERIFY(fresh.Open());
		QCoreApplication::processEvents();
		for (int n = 0; n < 2; ++n)
		{
			const QImage now = look(w, buttons[n]);
			if (QApplication::style()->inherits("QWindows11Style")) QVERIFY(now != before[n]);		// the Vista style, on older Windows, is always light
			QCOMPARE(now, look(fresh, buttons[n]));
			QCOMPARE(look(floats, buttons[n]), now);
		}
	}

	void stripCanBeRead_data()
	{
		QTest::addColumn<bool>("dark");
		QTest::addColumn<bool>("pressed");
		for (bool dark : { false, true })
			for (bool pressed : { false, true })
				QTest::addRow("%s, %s", dark ? "dark" : "light", pressed ? "pressed" : "not pressed") << dark << pressed;
	}
	void stripCanBeRead()
	{
#if !APL
		QSKIP("only on the Mac is the name not drawn by the style");
#endif
		QFETCH(bool, dark);
		QFETCH(bool, pressed);
		struct Asked { ~Asked() { QGuiApplication::styleHints()->unsetColorScheme(); } } asked;
		QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
		PanelWin w;
		QVERIFY(w.Open());
		if (!pressed) w.ClickButton();
		QTRY_VERIFY(w.Button() && w.Button()->isChecked() == pressed);
		QTest::mouseMove(w.Window(), QPoint(400, 300));
		QTest::qWait(50);
		const QImage image = w.Button()->grab().toImage();
		const int edge = qRound(5 * image.devicePixelRatio());		// the corners are round
		std::map<int, int> count;
		for (int y = edge; y < image.height() - edge; ++y)
			for (int x = edge; x < image.width() - edge; ++x) ++count[qGray(image.pixel(x, y))];
		const int back = std::max_element(count.begin(), count.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
		int good = 0, bad = 0;
		for (auto& [grey, n] : count)
		{
			const int stronger = dark ? grey - back : back - grey;
			if (stronger > 80) good += n;
			if (stronger < -15) bad += n;
		}
		QVERIFY2(dark ? back < 100 : back > 180, QTest::toString(back));
		QVERIFY2(good > 20 && bad == 0, qPrintable(QString("%1 pixels of the name can be seen on %2, %3 are on the wrong side").arg(good).arg(back).arg(bad)));
	}

	void panelBehindAnother()
	{
		int width = 0;										// of the content without the tree
		{
			TabWin without(false);
			QVERIFY(without.Open());
			width = without.Bounds().width();
		}
		TabWin w;
		QVERIFY(w.Open());
		QTRY_VERIFY(w.IsFirstLayout(width));
		w.ShowAllPanels();
		QTRY_VERIFY(w.IsFirstLayout(width));

		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree") && !w.InFront("lib"));
		const string tree_in_front = w.GetPanelLayout();
		w.ShowAllPanels();
		QTRY_VERIFY(w.IsFirstLayout(width));

		w.Dock("tree")->close();
		QTRY_VERIFY(!w.Dock("tree")->isVisible() && w.InFront("lib"));
		w.ShowAllPanels();
		QTRY_VERIFY(w.IsFirstLayout(width));

		w.Dock("tree")->raise();							// else it floats where Qt had put it out of sight, and Windows never draws it there
		QTRY_VERIFY(w.InFront("tree"));
		w.Dock("tree")->setFloating(true);
		QWindow * floating = w.Dock("tree")->windowHandle();
		const bool exposed = QTest::qWaitForWindowExposed(floating);
		QString state;
		QDebug(&state) << "visible" << floating->isVisible() << floating->geometry() << "on" << floating->screen()->geometry();
		QVERIFY2(exposed, qPrintable(state));
		w.ShowAllPanels();
		QTRY_VERIFY(w.IsFirstLayout(width));

		struct NextWin : public TabWin {
			NextWin(const string& layout) { fits = SetPanelLayout(layout); }
			bool fits;
		} next(tree_in_front);
		QVERIFY(next.fits);
		QVERIFY(next.Open());
		QTRY_VERIFY(next.InFront("tree") && !next.InFront("lib"));
		QCOMPARE(next.Bounds().width(), width);
		next.ShowAllPanels();
		QTRY_VERIFY(next.IsFirstLayout(width));
	}

	void tabTakesFocus_data()
	{
		QTest::addColumn<QString>("how");					// "lib" comes to the front
		QTest::newRow("tab") << "tab";
		QTest::newRow("strip") << "strip";
		QTest::newRow("first layout") << "first layout";
	}
	void tabTakesFocus()									// Qt leaves it in the panel that is covered
	{
		QFETCH(QString, how);
		TabWin w;
		QVERIFY(w.Open());
		auto to_front = [&]
		{
			if (how == "tab")			w.ClickTab("Library");
			else if (how == "strip")	w.ClickButton();
			else						w.ShowAllPanels();
		};
		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		w.field->setFocus();
		QCOMPARE(w.mImpl->focusWidget(), w.field);
		to_front();
		QTRY_VERIFY(w.InFront("lib") && !w.InFront("tree"));
		for (int n = 0; n < 2; ++n)							// at once, and when Qt has done what it does later
		{
			QWidget * focus = w.mImpl->focusWidget();
			QVERIFY2(focus == w.widget || (how == "first layout" && focus == w.mImpl->content), focus ? focus->metaObject()->className() : "nowhere");
			QTest::qWait(50);
		}

		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		w.mImpl->content->setFocus();
		to_front();
		QTRY_VERIFY(w.InFront("lib") && !w.InFront("tree"));
		QTest::qWait(50);
		QCOMPARE(w.mImpl->focusWidget(), w.mImpl->content);	// not in a panel, so it stays
	}

	void shownTabTakesFocus()								// a closed one that comes back in front of the panel with the focus
	{
		TabWin w;
		QVERIFY(w.Open());
		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		w.ClickButton("tree");
		QTRY_VERIFY(!w.Dock("tree")->isVisible() && w.InFront("lib"));
		w.widget->setFocus();
		w.ClickButton("tree");
		QTRY_VERIFY(w.InFront("tree") && !w.InFront("lib"));
		QTest::qWait(50);
		QVERIFY(w.Dock("tree")->isAncestorOf(w.mImpl->focusWidget()));
	}

	void damagedLayoutTakesFocus()							// it brings back the first layout, which covers the tree
	{
		TabWin w;
		QVERIFY(w.Open());
		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		const QByteArray layout = w.mImpl->saveState(XWinQtImpl::layout_version);
		int covered = 0;
		for (int size = 0; size < layout.size(); ++size)
		{
			w.Dock("tree")->raise();
			w.field->setFocus();
			QVERIFY(!w.SetPanelLayout(layout.first(size).toBase64().toStdString()));
			if (w.InFront("tree")) continue;				// Qt has refused all of it, so nothing has changed
			++covered;
			QVERIFY2(w.mImpl->focusWidget() == w.mImpl->content || w.mImpl->focusWidget() == w.widget, qPrintable(QString::number(size)));
		}
		QVERIFY(covered > 0);
	}

	void tabKeySkipsCoveredPanel_data()
	{
		QTest::addColumn<QString>("how");					// "lib" got in front of the tree
		QTest::addColumn<bool>("back");						// Shift+Tab
		for (const char * how : { "added", "tab", "first layout", "layout", "shown again" })
			for (bool back : { false, true })
				QTest::addRow("%s, %s", how, back ? "Shift+Tab" : "Tab") << how << back;
	}
	void tabKeySkipsCoveredPanel()							// Qt only moves it out of sight
	{
		QFETCH(QString, how);
		QFETCH(bool, back);
		TabWin w;
		w.widget->setFocusPolicy(Qt::StrongFocus);
		QVERIFY(w.Open());
		QVERIFY(QTest::qWaitForWindowActive(w.Window()));
		const string layout = w.GetPanelLayout();
		if (how != "added")
		{
			w.Dock("tree")->raise();
			QTRY_VERIFY(w.InFront("tree") && !w.InFront("lib"));
			QTRY_VERIFY(w.field->isVisible() && !w.widget->isVisible());
			if (how == "tab")				w.ClickTab("Library");
			else if (how == "first layout")	w.ShowAllPanels();
			else if (how == "layout")		QVERIFY(w.SetPanelLayout(layout));
			else
			{
				w.SetVisible(false);
				w.Dock()->raise();
				w.SetVisible(true);
				QVERIFY(QTest::qWaitForWindowActive(w.Window()));
			}
		}
		QTRY_VERIFY(w.InFront("lib") && !w.InFront("tree"));
		QTest::qWait(50);
		w.widget->setFocus();
		bool left = false;
		for (int n = 0; n < 10; ++n)
		{
			QTest::keyClick(w.Window(), back ? Qt::Key_Backtab : Qt::Key_Tab, back ? Qt::ShiftModifier : Qt::NoModifier);
			QVERIFY2(!w.InTree(), qPrintable(QString::number(n)));
			left |= w.mImpl->focusWidget() != w.widget;
			QTest::keyClick(w.Window(), Qt::Key_A);
			if (w.mImpl->focusWidget() == w.mImpl->content) w.widget->setFocus();	// this one keeps Tab, see key_result
		}
		QVERIFY(left);
		QCOMPARE(w.field->text(), QString());

		w.Dock("tree")->raise();							// and all of it comes back
		QTRY_VERIFY(w.InFront("tree") && w.field->isVisible() && !w.field->visibleRegion().isEmpty());
		w.Dock("tree")->setFloating(true);
		QTRY_VERIFY(w.widget->isVisible() && w.field->isVisible());
	}

	void frontTabGoes_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "close", "title", "strip", "action", "float" }) QTest::newRow(how) << how;
	}
	void frontTabGoes()										// Qt leaves the focus on its tab bar, which goes too
	{
		QFETCH(QString, how);
		TabWin w;
		QVERIFY(w.Open());
		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		w.field->setFocus();
		QTest::qWait(50);								// so that nothing of raise() is left to do
		struct Empty : public QObject {					// "lib" is drawn before its widget is back
			TabWin *	w;
			int			count = 0;
			bool	eventFilter(QObject *, QEvent * e) override
			{
				count += e->type() == QEvent::Paint && w->Dock()->x() >= 0 && !w->widget->isVisible();
				return false;
			}
		} empty;
		empty.w = &w;
		w.Dock()->installEventFilter(&empty);
		if (how == "close")			w.Dock("tree")->close();
		else if (how == "title")
		{
			QWidget * x = w.Dock("tree")->findChild<QWidget *>("qt_dockwidget_closebutton");
			QVERIFY(x && x->isVisible());
			QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, x->mapTo(w.mImpl, x->rect().center()));
		}
		else if (how == "strip")	w.ClickButton("tree");
		else if (how == "action")	w.Dock("tree")->toggleViewAction()->trigger();
		else						w.Dock("tree")->setFloating(true);
		QTRY_VERIFY(w.InFront("lib") && w.widget->isVisible());
		QTRY_COMPARE(w.mImpl->focusWidget(), w.mImpl->content);
		QTest::qWait(50);
		QCOMPARE(w.mImpl->focusWidget(), w.mImpl->content);
		QCOMPARE(empty.count, 0);
	}

	void layoutTakesFocus()									// a good one that covers the panel with the focus
	{
		TabWin w;
		QVERIFY(w.Open());
		const string layout = w.GetPanelLayout();
		w.Dock("tree")->raise();
		QTRY_VERIFY(w.InFront("tree"));
		w.field->setFocus();
		QVERIFY(w.SetPanelLayout(layout));
		for (int n = 0; n < 2; ++n)
		{
			QVERIFY(w.mImpl->focusWidget() == w.mImpl->content || w.mImpl->focusWidget() == w.widget);
			QTest::qWait(50);
		}
	}

	void focusLeavesAndWindowGoes_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "tab", "strip", "first layout", "layout", "dropped", "close", "float" }) QTest::newRow(how) << how;
	}
	void focusLeavesAndWindowGoes()							// as when an editor saves, and the alert about that closes the document
	{
		QFETCH(QString, how);
		TabWin * w = new TabWin;
		QVERIFY(w->Open());
		QVERIFY(QTest::qWaitForWindowActive(w->Window()));
		const string layout = w->GetPanelLayout();
		w->Dock("tree")->raise();
		QTRY_VERIFY(w->InFront("tree"));
		w->field->setFocus();
		QTRY_VERIFY(w->field->hasFocus());
		QPointer<XWinQtImpl> im = w->mImpl;
		bool gone = false;
		const bool ours = how != "close" && how != "float";		// else nothing of ours is on the stack that keeps the window during a loop
		w->field->on_leave = [&] { delete w; gone = true; if (ours) QTest::qWait(30); };
		if (how == "tab")				w->ClickTab("Library");
		else if (how == "strip")		w->ClickButton();
		else if (how == "first layout")	w->ShowAllPanels();
		else if (how == "layout")		w->SetPanelLayout(layout);
		else if (how == "dropped")							// another panel into the same tabs, in front. Qt lays that out later.
		{
			im->tabifyDockWidget(w->Dock("tree"), w->Dock("preview"));
			w->Dock("preview")->raise();
			QVERIFY(!gone);
		}
		else if (how == "close")		w->Dock("tree")->close();
		else							w->Dock("tree")->setFloating(true);
		QTRY_VERIFY(gone);
		QTRY_VERIFY(!im);
	}

	void panelBelowTabs()									// added after one that went behind another
	{
		int height[2];
		for (bool with_tree : { false, true })
		{
			PanelWin w;
			if (with_tree) w.AddPanel("tree", "Tree", xwin_panel_left, 200, new QWidget, 0, "lib");
			w.AddPanel("more", "More", xwin_panel_left, 200, new QWidget, 0.25);
			QVERIFY(w.Open());
			QVERIFY(w.Dock("more")->y() > w.Dock()->geometry().bottom());
			height[with_tree] = w.Dock("more")->height();
		}
		QVERIFY2(abs(height[0] - 150) <= 10 && abs(height[1] - 150) <= 10, qPrintable(QString("%1 %2").arg(height[0]).arg(height[1])));
		TabWin w;											// and with a panel below them already
		w.AddPanel("more", "More", xwin_panel_left, 200, new QWidget, 0.2);
		QVERIFY(w.Open());
		QVERIFY(w.Dock("more")->y() > w.Dock("preview")->geometry().bottom());
		QVERIFY2(abs(w.Dock("more")->height() - 120) <= 10, qPrintable(QString::number(w.Dock("more")->height())));
	}

	// A panel at the bottom is there in the next window too, and its button in the strip where it was
	void panelAtTheBottomStays_data()
	{
		QTest::addColumn<bool>("other_side");				// it was docked at the other side before
		QTest::addColumn<bool>("late");						// the layout comes after the window is on the screen, as in a document
		QTest::addColumn<QString>("place");
		for (bool other_side : { false, true })
			for (bool late : { false, true })
				for (const char * place : { "docked", "closed", "floating" })
					QTest::addRow("%s%s, %s", other_side ? "from the other side" : "from its side", late ? ", late" : "", place) << other_side << late << place;
	}
	void panelAtTheBottomStays()
	{
		QFETCH(bool, other_side);
		QFETCH(bool, late);
		QFETCH(QString, place);
		struct Win : public PanelWin {
			Win(void)
			{
				SetMinContentSize(200, 200);
				AddPanel("preview", "Preview", xwin_panel_left, 200, new QWidget, 0.4);
				AddPanel("tree", "Tree", xwin_panel_right, 200, new QWidget);
			}
		};
		const Qt::ToolBarArea strip = other_side ? Qt::RightToolBarArea : Qt::LeftToolBarArea;
		string layout;
		QRect at;
		{
			Win w;
			QVERIFY(w.Open());
			const string first = w.GetPanelLayout();
			QDockWidget * dock = w.Dock("preview");
			if (other_side) w.mImpl->addDockWidget(Qt::RightDockWidgetArea, dock);
			QTRY_COMPARE(w.Strip("preview"), strip);
			w.mImpl->addDockWidget(Qt::BottomDockWidgetArea, dock);
			w.mImpl->resizeDocks({ dock }, { 170 }, Qt::Vertical);
			QTRY_COMPARE(dock->height(), 170);
			QVERIFY(dock->y() > w.Dock()->geometry().bottom());
			at = dock->geometry();
			if (place == "closed") dock->close();
			if (place == "floating") dock->setFloating(true);
			QTest::qWait(50);
			QCOMPARE(w.Strip("preview"), strip);
			layout = w.GetPanelLayout();
			w.ShowAllPanels();								// and in the same window
			QTRY_COMPARE(w.Strip("preview"), Qt::LeftToolBarArea);
			QVERIFY(w.SetPanelLayout(layout));
			QTRY_COMPARE(w.Strip("preview"), strip);
			// What is behind Qt's part and names no panel does no harm
			const string qt = layout.substr(0, layout.find('|'));
			for (const char * names : { "|", "||", "|nobody", "|previe", "|preview2", "|preview|", "|nobody|preview", "|tree" })
			{
				QVERIFY2(w.SetPanelLayout(qt + names), names);
				const bool right = QString(names).split('|').contains("preview");
				QTRY_VERIFY2(w.Strip("preview") == (right ? Qt::RightToolBarArea : Qt::LeftToolBarArea) && w.Strip("tree") == Qt::RightToolBarArea && w.Side("preview") == Qt::BottomDockWidgetArea, names);
			}
			QVERIFY(w.SetPanelLayout(first));
			QTRY_COMPARE(w.Strip("preview"), Qt::LeftToolBarArea);
		}
		Win next;
		if (late) QVERIFY(next.Open());
		QVERIFY(next.SetPanelLayout(layout));
		if (!late) QVERIFY(next.Open());
		QDockWidget * dock = next.Dock("preview");
		QCOMPARE(next.Side("preview"), Qt::BottomDockWidgetArea);
		QCOMPARE(dock->isVisible(), place != "closed");
		QCOMPARE(dock->isFloating(), place == "floating");
		if (place == "docked") QTRY_COMPARE(dock->geometry(), at);
		QTRY_COMPARE(next.Strip("preview"), strip);
		QCOMPARE(next.Strip("tree"), Qt::RightToolBarArea);
		QCOMPARE(next.Strip(), Qt::LeftToolBarArea);
		QCOMPARE(QString::fromStdString(next.GetPanelLayout()).section('|', 1), QString(other_side ? "preview" : ""));
	}

	void threePanelsShareTheHeight()						// the third takes its part from both, and they keep their ratio
	{
		struct Win : public TestWin { Win() : TestWin(kStyle, 1, 800, 600) { } } w;
		w.AddPanel("a", "a", xwin_panel_right, 200, new QWidget, 2. / 9);
		w.AddPanel("b", "b", xwin_panel_right, 200, new QWidget, 4. / 9);
		w.AddPanel("c", "c", xwin_panel_right, 200, new QWidget, 3. / 9);
		QVERIFY(w.Open());
		QTest::qWait(50);
		QList<int> heights;
		for (const char * id : { "a", "b", "c" }) heights << w.mImpl->findChild<QDockWidget *>(id)->height();
		QVERIFY2(abs(heights[2] - 200) <= 10 && abs(heights[0] * 2 - heights[1]) <= 10, QTest::toString(heights));
	}

	void panelBehindNothing()
	{
#if DEV
		QSKIP("an assert");
#else
		PanelWin w;
		w.AddPanel("tree", "Tree", xwin_panel_right, 250, new QWidget, 0, "nothing");
		QVERIFY(w.Open());
		QVERIFY(w.mImpl->tabifiedDockWidgets(w.Dock()).isEmpty());
		QCOMPARE(w.Side("tree"), Qt::RightDockWidgetArea);
		QCOMPARE(w.Dock("tree")->width(), 250);
#endif
	}

	// Qt moves a panel with a drag there, which ends by itself, as no real button is down
	void dragLeavesMouseFree()
	{
		if (!QGuiApplication::platformName().startsWith("wayland")) QSKIP("Qt drags panels only on Wayland");
		PanelWin w;
		QVERIFY(w.Open());
		QTest::qWait(300);
		const QPoint title = w.Dock()->mapTo(w.mImpl, QPoint(30, 8));
		bool dragged = false;
		QObject context;
		connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, &context,		// a timer can come too late
			[&] { dragged |= !!QGuiApplicationPrivate::platformIntegration()->drag()->currentDrag(); });
		QTimer::singleShot(5000, &context, [] { QDrag::cancel(); });
		QTest::mousePress(w.Window(), Qt::LeftButton, Qt::NoModifier, title);
		QTest::mouseMove(w.Window(), title + QPoint(60, 60));
		QWidget * grabber = QWidget::mouseGrabber();			// now, as a release would end the grab and hide it
		if (grabber) grabber->releaseMouse();
		QTest::mouseRelease(w.Window(), Qt::LeftButton, Qt::NoModifier, title + QPoint(60, 60));
		QVERIFY(dragged);
		QVERIFY(!grabber);
	}

	void panelHeight_data()
	{
		QTest::addColumn<bool>("floating");					// before Restore Frames
		QTest::addColumn<bool>("closed");
		QTest::newRow("resized") << false << false;
		QTest::newRow("closed") << false << true;
		QTest::newRow("floating") << true << false;
		QTest::newRow("closed floating") << true << true;
	}
	void panelHeight()									// of a widget that asks for none
	{
		QFETCH(bool, floating);
		QFETCH(bool, closed);
		PanelWin w;
		w.AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);		// at the other side, so it doesn't count
		w.AddPanel("second", "Second", xwin_panel_left, 200, new QWidget, 0.2);
		w.Resize(900, 500);			// not the size when they were added: it is a part of what there is now. Fits on a small screen too. Not later: a slow Wayland then gives it back the size that it opened with
		QVERIFY(w.Open());
		w.ShowAllPanels();
		for (int n = 0; n < 2; ++n)
		{
			QTRY_VERIFY2(abs(w.Dock("second")->height() - 100) <= 4,		// Qt shares out the line between the two
				qPrintable(QString("%1 of %2 x %3").arg(w.Dock("second")->height()).arg(w.Client().width()).arg(w.Client().height())));
			QVERIFY(w.Dock("second")->y() > w.Dock()->y());
			w.mImpl->resizeDocks({ w.Dock("second") }, { 200 }, Qt::Vertical);
			if (floating) w.Dock("second")->setFloating(true);
			if (closed) w.Dock("second")->close();
			QTest::qWait(100);
			w.ShowAllPanels();
		}
	}

	void stripWithStoredLayout_data()
	{
		QTest::addColumn<bool>("old");
		QTest::addColumn<QString>("place");
		for (bool old : { false, true })							// written before there was a strip
			for (const char * place : { "docked", "closed", "floating", "closed floating" })
				QTest::addRow("%s, %s", old ? "old" : "new", place) << old << place;
	}
	void stripWithStoredLayout()
	{
		QFETCH(bool, old);
		QFETCH(QString, place);
		const bool closed = place.startsWith("closed"), floating = place.endsWith("floating");
		QTest::failOnWarning(QRegularExpression("saveState|restoreState"));
		string layout;
		{
			PanelWin w;
			QMainWindow plain;
			plain.resize(800, 600);
			plain.setCentralWidget(new QWidget);
			QDockWidget * dock = new QDockWidget;
			dock->setObjectName("lib");
			dock->setWidget(new QWidget);
			plain.addDockWidget(Qt::LeftDockWidgetArea, dock);
			plain.show();
			QVERIFY(w.Open() && QTest::qWaitForWindowExposed(&plain));
			QMainWindow * from = old ? &plain : w.mImpl;
			if (!old) dock = w.Dock();
			from->addDockWidget(Qt::RightDockWidgetArea, dock);
			from->resizeDocks({ dock }, { 270 }, Qt::Horizontal);
			QTRY_COMPARE(dock->width(), 270);
			if (floating)
			{
				dock->setFloating(true);
				QVERIFY(QTest::qWaitForWindowExposed(dock->windowHandle()));
			}
			if (closed) dock->close();
			layout = from->saveState(XWinQtImpl::layout_version).toBase64().toStdString();
		}
		struct NextWin : public PanelWin {
			NextWin(const string& layout) { fits = SetPanelLayout(layout); }
			bool fits;
		} next(layout);
		QVERIFY(next.fits);
		QVERIFY(QTest::qWaitForWindowExposed(next.Window()));
		QTRY_VERIFY(next.Fits(!closed, Qt::RightToolBarArea));
		if (closed) next.ClickButton();
		QTRY_VERIFY(next.Fits(true, Qt::RightToolBarArea));
		QCOMPARE(next.Dock()->isFloating(), floating);
		if (!floating) QCOMPARE(next.Dock()->width(), 270);
	}

	// On Wayland a panel that appears earlier than its window doesn't belong to it, and is behind it.
	// Elsewhere it must not be hidden and shown again: KWin on X11 then takes it off the screen, and neither Qt nor X11 knows
	void floatingPanelAppearsAfterItsWindow()
	{
		struct Log : public QObject {
			QWidget *		window;
			QList<bool>		shown;				// for each time the panel appeared, whether the window was there
			bool	eventFilter(QObject *, QEvent * e) override	{ if (e->type() == QEvent::Show) shown << window->isVisible(); return false; }
		} log;
		string layout;
		{
			PanelWin w;
			QVERIFY(w.Open());
			w.Dock()->setFloating(true);
			layout = w.GetPanelLayout();
		}
		PanelWin w(kStyle & ~xwin_style_visible);
		log.window = w.mImpl;
		const bool wayland = QGuiApplication::platformName().startsWith("wayland");
		if (!wayland) w.Dock()->installEventFilter(&log);
		QVERIFY(w.SetPanelLayout(layout));
		if (wayland) w.Dock()->installEventFilter(&log);
		w.SetVisible(true);
		QVERIFY(QTest::qWaitForWindowExposed(w.Dock()->windowHandle()));
		QVERIFY(w.Dock()->isFloating());
		QCOMPARE(log.shown, QList<bool>({ wayland }));
		QVERIFY(w.Dock()->windowHandle()->transientParent() == w.Window());
		QTRY_VERIFY(w.Fits(true, Qt::LeftToolBarArea));
	}

	void floatingPanelStaysHiddenIfItsWindowGoes()		// while that appears
	{
		struct Gone : public QObject {
			XWin *	window;
			bool	eventFilter(QObject *, QEvent * e) override
			{
				if (e->type() == QEvent::Show) { delete window; window = nullptr; }
				return false;
			}
		} gone;
		PanelWin * w = new PanelWin;
		QVERIFY(w->Open());
		w->Dock()->setFloating(true);
		w->SetVisible(false);
		QPointer<QDockWidget> dock = w->Dock();
		QVERIFY(dock->isVisible());
		gone.window = w;
		QList<bool> shown;
		QObject::connect(dock, &QDockWidget::visibilityChanged, dock, [&](bool on) { shown << on; });
		w->mImpl->installEventFilter(&gone);
		w->SetVisible(true);
		QVERIFY(!gone.window);
		QVERIFY(!shown.contains(true));
		QTRY_VERIFY(!dock);
	}

	void widePanelLeavesContentAndTakesFocus()
	{
		PanelWin w;
		QLineEdit * field = new QLineEdit;
		w.SetMinContentSize(300, 200);
		w.AddPanel("props", "Properties", xwin_panel_right, 1000, field);
		QVERIFY(QTest::qWaitForWindowActive(w.Window()));
		QTRY_VERIFY(w.mImpl->ready);
		QCOMPARE(w.Bounds().width(), 300);										// a wide panel leaves some content
		w.mImpl->content->setFocus();
		QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, w.Dock("props")->mapTo(w.mImpl, QPoint(40, 8)));
		QTRY_VERIFY(field->hasFocus());											// a click on the title
	}

	void roomForContent_data()
	{
		QTest::addColumn<int>("wide");						// what is at the right
		QTest::addColumn<QString>("where");
		QTest::addColumn<int>("least");
		QTest::addColumn<int>("library");					// the user has made it so wide; 150 at first
		QTest::addColumn<int>("gets");						// of 900 for all three. 0: nothing changes
		QTest::addColumn<int>("library_gets");
		QTest::newRow("wide") << 550 << "right" << 0 << 150 << 300 << 150;
		QTest::newRow("beside each other") << 525 << "beside" << 0 << 150 << 300 << 150;
		QTest::newRow("behind each other") << 550 << "tabs" << 0 << 150 << 300 << 150;
		QTest::newRow("wide, needs less") << 550 << "right" << 250 << 150 << 300 << 150;
		QTest::newRow("wide, needs more") << 550 << "right" << 360 << 150 << 360 << 150;
		QTest::newRow("wide, needs more, beside") << 525 << "beside" << 360 << 150 << 360 << 150;
		QTest::newRow("wide, needs more than half") << 550 << "right" << 500 << 150 << 300 << 150;
		QTest::newRow("wide library") << 500 << "right" << 360 << 250 << 360 << 180;		// it gives what is missing
		QTest::newRow("wide library, needs less") << 500 << "right" << 240 << 250 << 260 << 250;
		QTest::newRow("wide library, for nothing") << 500 << "right" << 500 << 250 << 260 << 250;		// all that it has over 150 isn't enough
		QTest::newRow("narrow") << 250 << "right" << 360 << 150 << 0 << 150;
		QTest::newRow("moved") << 550 << "left" << 360 << 150 << 0 << 0;
		QTest::newRow("floating") << 550 << "floating" << 360 << 150 << 0 << 150;
		QTest::newRow("closed") << 550 << "closed" << 360 << 150 << 0 << 150;
		QTest::newRow("wide, with tools") << 550 << "tools" << 360 << 150 << 360 << 150;		// what is beside the content counts as content
		QTest::newRow("wider than the content without its tools") << 360 << "tools" << 500 << 150 << 0 << 150;
	}
	void roomForContent()
	{
		QFETCH(int, wide);
		QFETCH(QString, where);
		QFETCH(int, least);
		QFETCH(int, library);
		QFETCH(int, gets);
		QFETCH(int, library_gets);
		struct Win : public TestWin { Win() : TestWin(kStyle, 1, 960, 600) { } } w;
		XWinQtImpl * im = w.mImpl;
		w.SetMinContentSize(100, 100);
		if (where == "tools") w.AddContentTools(Tools::Box(64, 0), nullptr);
		QWidget * const middle = im->centralWidget();		// the content, with the tools if there are some
		w.AddPanel("lib", "Library", xwin_panel_left, 150, new QWidget);
		w.AddPanel("a", "A", xwin_panel_right, wide, new QWidget);
		w.AddPanel("b", "B", xwin_panel_right, wide, new QWidget, 0.5);
		QDockWidget * lib = im->findChild<QDockWidget *>("lib"), * a = im->findChild<QDockWidget *>("a"), * b = im->findChild<QDockWidget *>("b");
		w.Resize(im->width() + 900 - lib->width() - middle->width() - b->width(), 600);		// the strips and lines are as wide as the system likes. Before it opens, see panelHeight
		QVERIFY(w.Open());
		if (where == "beside")		im->splitDockWidget(a, b, Qt::Horizontal);
		if (where == "tabs")		im->tabifyDockWidget(a, b);
		if (where == "left")		{ im->addDockWidget(Qt::LeftDockWidgetArea, a); im->addDockWidget(Qt::LeftDockWidgetArea, b); }
		for (QDockWidget * dock : { a, b })
		{
			if (where == "floating")	dock->setFloating(true);
			if (where == "closed")		dock->close();
		}
		QTest::qWait(50);
		const int line = im->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, im);
		auto right = [&] { return where == "beside" ? a->width() + line + b->width() : b->width(); };
		if (gets)
		{
			if (where == "beside")	im->resizeDocks({ lib, a, b }, { library, wide * 2 / 7, wide * 5 / 7 }, Qt::Horizontal);
			else					im->resizeDocks({ lib, b }, { library, wide }, Qt::Horizontal);
			QTest::qWait(50);
		}
		const int content = middle->width(), left = lib->width();
		const int all = left + content + right();
		if (gets) QVERIFY2(all == 900 && right() > content && abs(left - library) <= 2, qPrintable(QString("%1, %2, %3").arg(left).arg(content).arg(right())));
		w.LeaveRoomForContent(xwin_panel_right, least);
		const QByteArray now = QString("%1, %2, %3 of %4").arg(lib->width()).arg(middle->width()).arg(right()).arg(all).toUtf8();
		QVERIFY2(abs(lib->width() - (library_gets ? library_gets : left)) <= 3, now);
		if (gets)
		{
			QVERIFY2(abs(right() - gets) <= 3, now);
			QCOMPARE(lib->width() + right() + middle->width(), all);
			if (where == "beside") QVERIFY(abs(b->width() * 2 - a->width() * 5) <= 10);
		}
		else QCOMPARE(middle->width(), content);
		int width, height;
		w.GetBounds(&width, &height);
		QCOMPARE(width, im->content->width());				// the XWin knows it
	}

	void panelsKeepTheHeight()								// of the window, also if together they want more
	{
		PanelWin w;
		// Even, what the panels lack in height: Qt takes half of it from each, but forgets the odd pixel, as it gives that to the line between them (qGeomCalc)
		const QSize size(800, 400 + w.mImpl->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, w.mImpl) % 2);
		w.SetMinContentSize(200, 200);
		w.Resize(size.width(), size.height());
		for (const char * id : { "a", "b" })
		{
			QWidget * high = new QWidget;
			high->setMinimumHeight(250);
			w.AddPanel(id, id, xwin_panel_right, 200, high);
		}
		QVERIFY(w.Open());
		QTest::qWait(50);
		QCOMPARE(w.Client(), size);
		w.mImpl->addDockWidget(Qt::RightDockWidgetArea, w.Dock());		// as the user does it
		QTest::qWait(50);
		QCOMPARE(w.Client(), size);
		w.Dock("b")->setFloating(true);
		QTest::qWait(50);
		QVERIFY(w.Dock("b")->minimumHeight() >= 250);				// and the title, if Qt draws it. Docked it is 0
		w.ShowAllPanels();
		QTest::qWait(50);
		QCOMPARE(w.Client(), size);
		for (const char * id : { "a", "b" }) QVERIFY2(w.Dock(id)->geometry().bottom() < w.mImpl->height() && w.Dock(id)->height() > 50, QTest::toString(w.Dock(id)->geometry()));
		w.Resize(800, 100);
		QTRY_COMPARE(w.Client(), QSize(800, 200));
	}

	//-------------------------------------------------------------------------------------------------- widgets round the content

	static QRect	ContentRect(XWin& w)
	{
		int at[4], width, height;
		w.GetContentRect(at, width, height);
		return QRect(QPoint(at[0], at[1]), QPoint(at[2] - 1, at[3] - 1));
	}

	void contentTools_data()
	{
		QTest::addColumn<int>("style");
		QTest::newRow("visible") << kStyle;
		QTest::newRow("hidden") << (int) xwin_style_resizable;
	}
	void contentTools()										// one beside the content takes its width from it, and all coordinates are still those of the content
	{
		QFETCH(int, style);
		{
			TestWin alone(style);							// without panels
			Tools tools;
			tools.AddRound(alone);
			for (const QSize& size : { QSize(400, 300), QSize(500, 350) })
			{
				if (size.width() == 500) alone.Resize(500, 350);
				int width, height;
				alone.GetClientSize(&width, &height);
				QCOMPARE(QSize(width, height), size);
				alone.GetBounds(&width, &height);
				QCOMPARE(QSize(width, height), size - QSize(64, 0));
			}
		}
		Tools tools;
		PanelWin w(style, [&](XWin& to) { tools.AddRound(to); }), plain(style);
		for (PanelWin * to : { &w, &plain }) to->AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);
		XWinQtImpl * im = w.mImpl;
		auto check = [&](const QSize& size)
		{
			QCOMPARE(w.Client(), size);
			QCOMPARE(w.Bounds(), plain.Bounds() - QSize(64, 0));
			QCOMPARE(w.Bounds(), im->content->size());
			QCOMPARE(ContentRect(w), QRect(im->content->mapTo(im, QPoint(0, 0)), w.Bounds()));
			QCOMPARE(ContentRect(w).topRight(), ContentRect(plain).topRight());
			QCOMPARE(QRect(tools.left->mapTo(im, QPoint(0, 0)), tools.left->size()), QRect(ContentRect(plain).topLeft(), QSize(64, w.Bounds().height())));
		};
		check(QSize(800, 600));
		plain.Resize(900, 650);
		w.Resize(900, 650);
		check(QSize(900, 650));
		QVERIFY(w.Agrees());
		w.SetVisible(true);
		QVERIFY(w.Open());
		check(QSize(900, 650));
		QCOMPARE(im->focusWidget(), im->content);			// not QApplication's: the other window can be the active one

		const QPoint middle = im->content->rect().center();
		w.Press(Qt::LeftButton, Qt::NoModifier, ContentRect(w).center());
		w.Release(Qt::LeftButton, ContentRect(w).center());
		QCOMPARE(w.down_at, middle);
		QCOMPARE(w.up_at, middle);
		w.log.clear();
		QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, tools.left->mapTo(im, QPoint(60, 100)));
		QVERIFY(w.log.filter("down").isEmpty());

		tools.left->setMinimumWidth(90);					// it wants more
		QTRY_COMPARE(w.Bounds(), plain.Bounds() - QSize(90, 0));
		QTRY_VERIFY(w.Agrees());
	}

	void toolsKeepTheirWidth_data()		{ contentTools_data(); }
	void toolsKeepTheirWidth()								// beside a wide panel too, though what is at the left could be narrower, and also after it wants more
	{
		QFETCH(int, style);
		struct Hints : public QWidget {
			int		wants = 64;
			QSize	sizeHint(void) const override			{ return QSize(wants, 100); }
			QSize	minimumSizeHint(void) const override	{ return QSize(20, 20); }
		} * left = new Hints;
		TestWin w(style, 1, 800, 600);
		w.SetMinContentSize(200, 200);
		w.AddContentTools(left, nullptr);
		w.AddPanel("props", "Properties", xwin_panel_right, 2000, new QWidget);
		XWinQtImpl * im = w.mImpl;
		w.SetVisible(true);
		QVERIFY(w.Open());
		QDockWidget * props = im->findChild<QDockWidget *>("props");
		for (int wants : { 64, 90, 50 })
		{
			left->wants = wants;
			left->updateGeometry();
			QTRY_COMPARE(left->width(), wants);
			im->resizeDocks({ props }, { 2000 }, Qt::Horizontal);
			QTest::qWait(50);
			QCOMPARE(left->width(), wants);
			QCOMPARE(im->content->width(), 200);
			QCOMPARE(ContentRect(w).left(), left->mapTo(im, QPoint(wants, 0)).x());
			QVERIFY(props->geometry().right() < im->width());
			QCOMPARE(im->width(), 800);
		}
	}

	void cornerIsOnTop()									// of the content, and stays in its corner
	{
		Tools tools;
		PanelWin w(kStyle, [&](XWin& to) { tools.AddRound(to); });
		QVERIFY(w.Open());
		for (const QSize& size : { QSize(800, 600), QSize(950, 500) })
		{
			w.Resize(size.width(), size.height());
			QTest::qWait(50);
			const QRect corner(tools.corner->mapTo(w.mImpl, QPoint(0, 0)), tools.corner->size());
			QCOMPARE(corner.size(), QSize(60, 60));
			QCOMPARE(corner.topRight(), ContentRect(w).topRight());
			w.log.clear();
			QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, corner.center());
			QVERIFY(w.log.filter("down").isEmpty());
			QTest::mouseClick(w.Window(), Qt::LeftButton, Qt::NoModifier, QPoint(corner.left() - 5, corner.center().y()));
			QCOMPARE(w.log.count("down 0"), 1);
			QCOMPARE(w.down_at, QPoint(w.Bounds().width() - 65, 29));
		}
	}

	void topBar()											// above all, for good
	{
		Tools tools;
		auto add = [&](XWin& to) { tools.AddBar(to); };
		PanelWin w(kStyle, add), plain;
		w.AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);
		XWinQtImpl * im = w.mImpl;
		QCOMPARE(w.Client(), QSize(800, 600));
		QCOMPARE(w.Bounds().height(), 600 - tools.bar->sizeHint().height());
		QVERIFY(w.Open());
		QVERIFY(plain.Open());
		auto is_on_top = [&]
		{
			const int below = tools.bar->geometry().bottom();
			for (QToolBar * strip : im->strips) if (strip->y() <= below) return false;
			return tools.bar->isVisible() && tools.bar->pos() == QPoint(0, 0) && tools.bar->width() == im->width() && w.Dock()->y() > below && w.Dock("props")->y() > below &&
				   ContentRect(w).top() == below + 1 && w.Client() == QSize(800, 600);
		};
		QVERIFY(is_on_top());
		QVERIFY(!tools.bar->isMovable() && !tools.bar->isFloatable() && !tools.bar->toggleViewAction()->isVisible());
		QContextMenuEvent e(QContextMenuEvent::Mouse, QPoint(300, 10), tools.bar->mapToGlobal(QPoint(300, 10)));
		QCoreApplication::sendEvent(tools.bar, &e);
		QVERIFY(!QApplication::activePopupWidget());

		w.Dock()->close();
		const string layout = w.GetPanelLayout();
		w.ShowAllPanels();
		QVERIFY(w.Dock()->isVisible() && is_on_top());
		QVERIFY(w.SetPanelLayout(layout));
		QVERIFY(!w.Dock()->isVisible() && is_on_top());
		w.ShowAllPanels();
		const string without = plain.GetPanelLayout();		// of a window that has no bar. Qt then leaves it where it is
		for (const string& other : { without, layout.substr(0, layout.size() / 2), string("nonsense") })		// the others are damaged
		{
			QCOMPARE(w.SetPanelLayout(other), other == without);
			QTRY_VERIFY(is_on_top());
			QVERIFY(w.Dock()->isVisible());
		}
		im->addToolBar(Qt::BottomToolBarArea, tools.bar);
		const string below = w.GetPanelLayout();
		w.ShowAllPanels();
		QVERIFY(!w.SetPanelLayout(below));					// no user has made that
		QVERIFY(is_on_top());
	}

	void panelsStillTakeRoom_data()		{ contentTools_data(); }
	void panelsStillTakeRoom()
	{
		QFETCH(int, style);
		Tools tools;
		PanelWin w(style, [&](XWin& to) { tools.AddRound(to); tools.AddBar(to); });
		if (style & xwin_style_visible) QVERIFY(w.Open());
		const QSize before = w.Bounds();
		const int line = w.mImpl->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, w.mImpl);
		w.Dock()->hide();
		w.mImpl->PanelsChanged();
		QCOMPARE(w.Bounds(), before + QSize(200 + line, 0));
		QCOMPARE(w.Bounds(), w.mImpl->content->size());
		w.ShowAllPanels();
		QCOMPARE(w.Bounds(), before);
	}

	void leastHeightWithTools_data()
	{
		QTest::addColumn<bool>("first");
		QTest::newRow("told first") << true;
		QTest::newRow("told last") << false;
	}
	void leastHeightWithTools()								// The content keeps its own, also below a bar. What is beside it asks for none.
	{
		QFETCH(bool, first);
		Tools tools;
		PanelWin w(kStyle, [&](XWin& to)
		{
			if (first) to.SetMinContentSize(200, 200);
			tools.AddRound(to);
			tools.AddBar(to);
			if (!first) to.SetMinContentSize(200, 200);
			tools.left->setMinimumHeight(0);
			tools.left->layout()->addItem(new QSpacerItem(64, 450));
		});
		QVERIFY(w.Open());
		w.Resize(800, 100);
		QTRY_COMPARE(w.Client(), QSize(800, 200 + tools.bar->sizeHint().height()));
		QTRY_COMPARE(w.Bounds().height(), 200);
		QCOMPARE(ContentRect(w).bottom(), w.mImpl->height() - 1);
		QCOMPARE(tools.left->height(), 200);
	}

	void stripCantBeHidden()
	{
		TestWin none;
		QVERIFY(none.mImpl->findChildren<QToolBar *>().isEmpty());
		PanelWin w;
		QVERIFY(w.Open());
		QVERIFY(w.Button());
		std::unique_ptr<QMenu> menu(w.mImpl->createPopupMenu());
		QStringList items;
		for (QAction * a : menu->actions())
			if (a->isVisible() && !a->isSeparator()) items << a->text();
		QCOMPARE(items, QStringList("Library"));

		QToolBar * strip = static_cast<QToolBar *>(w.Button()->parentWidget());
		QVERIFY(!strip->isMovable() && !strip->isFloatable());
		w.ClickButton("lib", Qt::RightButton);
		for (QWidget * on : { (QWidget *) w.Button(), (QWidget *) strip })
		{
			const QPoint p = on == strip ? QPoint(5, 590) : on->rect().center();
			QContextMenuEvent e(QContextMenuEvent::Mouse, p, on->mapToGlobal(p));
			QCoreApplication::sendEvent(on, &e);
			QVERIFY(!QApplication::activePopupWidget());
		}
		QVERIFY(w.Fits(true, Qt::LeftToolBarArea));
	}

	void stripWaitsForOthers()
	{
		PanelWin w;
		QVERIFY(w.Open());
		QVERIFY(w.Button());
		{
			XWinQtLoop popup;
			w.ClickButton();
			QVERIFY(w.Dock()->isVisible());
		}
		QVERIFY(w.Fits(true, Qt::LeftToolBarArea));

		struct Gone : public PanelWin {								// as when an alert in there closes the document
			bool	in_button;
			Gone(bool b) : in_button(b) { }
			void	PanelButton(void)			{ if (in_button) delete this; }
			void	Resized(int x, int y) override	{ if (!in_button && Dock()->isHidden()) delete this; }
		};
		for (bool in_button : { true, false })
		{
			Gone * g = new Gone(in_button);
			QVERIFY(QTest::qWaitForWindowExposed(g->Window()));
			QTRY_VERIFY(g->mImpl->ready);
			QPointer<QWidget> widget = g->widget;
			QVERIFY(g->Button());
			g->ClickButton();
			QTRY_VERIFY(!widget);
		}
	}

	void panelGoesWithTheWindow_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void panelGoesWithTheWindow()
	{
		QFETCH(bool, floating);
		std::unique_ptr<PanelWin> w(new PanelWin);
		QVERIFY(w->Open());
		w->Dock()->setFloating(floating);
		QPointer<QWidget> widget = w->widget;
		{
			XWinQtKeep keep(w->mImpl);					// as in one of its callbacks
			w.reset();
			QVERIFY(widget && !widget->isVisible());
		}
		QTRY_VERIFY(!widget);

		struct Gone : public PanelWin {					// from the callback that a panel causes
			bool on = false;
			void Resized(int, int) override { if (on) delete this; }
		};
		for (int n = 0; n < 4; ++n)
		{
			Gone * g = new Gone;
			QVERIFY(QTest::qWaitForWindowExposed(g->Window()));
			QTRY_VERIFY(g->mImpl->ready);
			string layout = g->GetPanelLayout();
			if (n > 0)
			{
				const int before = g->mImpl->sent_size[0];
				g->Dock()->close();
				QTRY_VERIFY(g->mImpl->sent_size[0] != before);		// if the panel is back before that, the size is the old one, and nobody calls Resized
			}
			widget = g->widget;
			g->on = true;
			switch(n) {
			case 0:	g->AddPanel("props", "Properties", xwin_panel_right, 150, new QWidget);	break;
			case 1:	g->ShowAllPanels();				break;
			case 2:	QVERIFY(g->SetPanelLayout(layout));	break;
			case 3:	g->Resize(500, 400);			break;
			}
			QTRY_VERIFY(!widget);
		}
	}

	void panelMoveKeepsHeldKeys()			// without a drag
	{
		PanelWin w;
		QVERIFY(w.Open());
		QTest::keyPress(w.Window(), 'a');
		QVERIFY(XWin::IsKeyDown(GUI_VK_A));
		QMouseEvent move(QEvent::MouseMove, QPointF(60, 50), w.Dock()->mapToGlobal(QPointF(60, 50)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(w.Dock(), &move);
		QVERIFY(XWin::IsKeyDown(GUI_VK_A));
		QTest::keyRelease(w.Window(), 'a');
	}

	// On Wayland Qt moves a panel with a drag, and that is a nested event loop. No test can start one there, so this looks at
	// what is around the events that do.
	void panelDragCountsAsBusy()
	{
		PanelWin w;
		QVERIFY(w.Open());
		QPoint title(60, 8);
		bool busy = false, loop = false;
		// setFloating and dragging end in this signal, which comes inside the event of the mouse
		QObject::connect(w.Dock(), &QDockWidget::topLevelChanged, sTimers, [&] { busy = XWin::IsBusy(); loop = XWinQtLoop::IsRunning(); });
		if (w.HasKnownPosition())
		{
			QTest::mousePress(w.Dock(), Qt::LeftButton, Qt::NoModifier, title);
			QMouseEvent move(QEvent::MouseMove, title + QPoint(80, 80), w.Dock()->mapToGlobal(title + QPoint(80, 80)),
							 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(w.Dock(), &move);
			QVERIFY(w.Dock()->isFloating());
			QVERIFY(busy && loop);
			QVERIFY(!XWin::IsBusy());
			QTest::mouseRelease(w.Dock(), Qt::LeftButton, Qt::NoModifier, title);
		}
		QCOMPARE(w.Client(), QSize(800, 600));

		// The content leaves such a drag to the main window, or the panel can't be docked again there
		for (int dnd = 0; dnd < 2; ++dnd)
		{
			TestWin c(kStyle, dnd);
			QVERIFY(c.Open());
			QMimeData data;
			data.setData("application/x-qt-mainwindowdrag-window", "x");
			QDragEnterEvent enter(QPointF(kSpot), Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(c.mImpl->content, &enter);
			QVERIFY(!enter.isAccepted());
			COMPARE_LOG(c.log, { });
		}
	}
};

REGISTER_QT_TEST(XWinTests)
#include "test_xwin.moc"

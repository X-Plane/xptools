// Timers, deferred deletion, clipboard and drags (src/GUI/GUI_*.qt.cpp and the drag functions of XWin).

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include "XWin.qt.h"
#include "GUI_Clipboard.h"
#include "GUI_Defs.h"
#include "GUI_Destroyable.h"
#include "GUI_Timer.h"
#include <QtTest>
#include <thread>
#include <QAbstractEventDispatcher>
#include <QClipboard>
#include <QDir>
#include <QDrag>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QStyleHints>
#include <QWindow>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qplatformdrag.h>
#include <qpa/qwindowsysteminterface.h>

static const QPoint	kSpot(100, 100);
static const char *	kText = "Z\xC3\xBCrich \xE6\xBC\xA2\r\nline 2";
static const char *	kSelectionMime = "application/x-wed-wed_selection";

static void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }		// see test_xwin.cpp

static QObject *	sTimers = nullptr;		// owns the timers of the current test: they use its local variables
static void	Later(int ms, std::function<void()> f) { QTimer::singleShot(ms, sTimers, [f] { f(); WakeLoops(); }); }

class ServiceWin : public XWin {
public:
	ServiceWin() : XWin(0, "ServiceWin", xwin_style_resizable | xwin_style_visible, 50, 50, 400, 300) { }

	QStringList								log;
	std::function<void()>					on_down, on_up, on_leave;
	std::function<int(const XDragData&, int)>	answer;			// to enter, over and drop, given x
	int										allowed = 0;		// what the last drag allowed
	bool *									gone = nullptr;		// set when deleted inside ClickDown

	~ServiceWin()								{ if (gone) *gone = true; }

	void	Timer(void) override						{ }
	bool	Closed(void) override						{ return false; }
	void	Resized(int, int) override					{ }
	void	Update(XContext) override					{ }
	void	Activate(int) override						{ }
	void	ClickDown(int, int, int) override
	{
		bool deleted = false;
		gone = &deleted;
		log << "down";
		if (on_down) { auto copy = on_down; copy(); }
		if (deleted) return;
		gone = nullptr;
		log << "down end";
	}
	void	ClickUp(int, int, int) override				{ log << "up"; if (on_up) on_up(); }
	void	ClickDrag(int, int, int) override			{ log << "drag"; }
	void	ClickMove(int, int) override				{ }
	void	MouseWheel(int, int, int, int) override		{ }
	void	DragEnter(int, int) override				{ log << "file enter"; }
	void	DragOver(int, int) override					{ log << "file over"; }
	void	DragLeave(void) override					{ log << "file leave"; }
	void	ReceiveFiles(const vector<string>&, int, int) override	{ log << "files"; }
	int		KeyPressed(uint32_t, long, long, long) override			{ return 1; }
	int		HandleMenuCmd(xmenu, int) override			{ return 0; }

	int		DataDragEnter(const XDragData& d, int x, int y, int ops) override	{ return Data("enter", d, x, ops); }
	int		DataDragOver (const XDragData& d, int x, int y, int ops) override	{ return Data("over", d, x, ops); }
	void	DataDragLeave(void) override										{ log << "leave"; if (on_leave) { auto copy = on_leave; copy(); } }
	int		DataDrop     (const XDragData& d, int x, int y, int ops) override	{ return Data("drop", d, x, ops); }

	int		Data(const char * what, const XDragData& d, int x, int ops)
	{
		if (log.isEmpty() || log.last() != what) log << what;			// Qt repeats moves as it likes
		allowed = ops;
		auto copy = answer;						// it may delete us
		return copy ? copy(d, x) : 0;
	}

	QWindow *	Window(void)	{ return mImpl->windowHandle(); }
	bool	Open(void)
	{
		if (!QTest::qWaitForWindowActive(Window())) return false;
		if (!QTest::qWaitFor([this] { return mImpl->ready; })) return false;
		QTest::mouseMove(Window(), kSpot);
		QTest::qWait(50);
		log.clear();
		return true;
	}
	void	Press(void)			{ QTest::mousePress(Window(), Qt::LeftButton, Qt::NoModifier, kSpot); }
	void	Move(QPoint p)		{ QTest::mouseMove(Window(), p); }
	void	Release(QPoint p = kSpot)	{ QTest::mouseRelease(Window(), Qt::LeftButton, Qt::NoModifier, p); WakeLoops(); }
};

class TestTimer : public GUI_Timer {
public:
	std::function<void()>	f;
	int						count = 0;
	void	TimerFired(void) override	{ ++count; if (f) { auto copy = f; copy(); } }
};

class TestObject : public GUI_Destroyable {
public:
	TestObject(bool& inAlive) : alive(inAlive)	{ alive = true; }
	~TestObject()								{ alive = false; }
	bool&	alive;
};

static vector<char>	Bytes(const string& s)	{ return vector<char>(s.begin(), s.end()); }

static bool	SetClipboard(void)			// text and a private type with a zero in it
{
	GUI_ClipType types[2] = { GUI_GetTextClipType(), GUI_RegisterPrivateClipType("Test_Type") };
	int sizes[2] = { (int) strlen(kText), 5 };
	const void * ptrs[2] = { kText, "a\0b\xFF" "c" };
	return GUI_Clipboard_SetData(2, types, sizes, ptrs);
}

static string	ReadClipboard(void)		// "" if it is what SetClipboard wrote
{
	string text;
	if (!GUI_GetTextFromClipboard(text)) return "no text";
	string expected = kText;
#if IBM
	expected.erase(expected.find('\r'), 1);			// Qt does this to text from other programs
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
#endif
	if (text != expected) return "text: " + text;
	GUI_ClipType type = GUI_RegisterPrivateClipType("Test_Type");
	if (!GUI_Clipboard_HasClipType(type)) return "no private type";
	if (GUI_Clipboard_GetSize(type) != 5) return "wrong size";
	char buf[5];
	if (!GUI_Clipboard_GetData(type, 5, buf) || memcmp(buf, "a\0b\xFF" "c", 5)) return "wrong data";
	return "";
}

static vector<XDragItem>	DragItems(void)	{ return { { kSelectionMime, Bytes("12345678") }, { "text/plain", Bytes("text") } }; }

// As the hierarchy does: it only takes WED's selection, offers to move it, and calls the move a copy once it has done it itself.
static int	TakeSelection(const XDragData& d, bool dropped)
{
	GUI_DragData_Adapter drag(d);
	if (!drag.NthItemHasClipType(0, GUI_RegisterPrivateClipType("WED_Selection"))) return gui_Drag_None;
	return dropped ? gui_Drag_Copy : gui_Drag_Move;
}

// The other program in the tests with two, also used by drag_real_input.py. Ends when its input is closed.
int		ServicesChild(const string& mode)
{
	ServiceWin w;
	if (!QTest::qWaitForWindowExposed(w.Window())) return 3;
	w.Open();
	string result = "ready";
	if (mode == "set")
	{
		// Wayland takes the clipboard only from a program that has the focus and an input event newer than the last copy. The pointer
		// entering counts as one, so be under it, wherever it is. Then hide: we may not take the focus from another program, so the
		// test gets it back that way.
		const bool wayland = QGuiApplication::platformName().startsWith("wayland");
		if (wayland)
		{
			w.mImpl->hide();			// KWin looks for the window under the pointer when one is shown, not when it grows
			(void) QTest::qWaitFor([&] { return !w.Window()->isActive() && !w.mImpl->underMouse(); }, 3000);	// Qt still has the old state
			w.mImpl->showFullScreen();
		}
		(void) QTest::qWaitFor([&] { return w.Window()->isActive() && (!wayland || w.mImpl->underMouse()); }, 5000);
		if (!SetClipboard()) result = "SetData failed";
		if (wayland)
		{
			QTest::qWait(200);
			if (!QGuiApplication::clipboard()->ownsClipboard())
				result = QString("clipboard refused; active %1, pointer inside %2").arg(w.Window()->isActive()).arg(w.mImpl->underMouse()).toStdString();
			w.mImpl->hide();
		}
	}
	else if (mode == "get")
	{
		(void) QTest::qWaitFor([&] { return (result = ReadClipboard()).empty(); }, 3000);
		result = result.empty() ? "same" : result;
	}
	else if (mode == "target" || mode == "text-target")
	{
		if (w.HasKnownPosition()) w.MoveTo(700, 100);
		QTest::qWait(300);
		w.answer = [&](const XDragData& d, int) { return TakeSelection(d, w.log.last() == "drop"); };
		if (mode == "text-target")
			w.answer = [](const XDragData& d, int) { return d.Get("text/plain") == Bytes("text") ? gui_Drag_Move : gui_Drag_None; };
	}
	else if (mode == "source")
	{
		w.answer = [&](const XDragData& d, int) { return TakeSelection(d, w.log.last() == "drop"); };
		w.on_down = [&]
		{
			if (w.TrackDragClick(100, 100, 0))
				w.log << QString("result %1").arg(w.StartDrag(DragItems(), gui_Drag_Move));
		};
	}
	printf("> %s\n", result.c_str());
	fflush(stdout);
	if (mode == "get")
	{
		XQt_Shutdown();
		return 0;
	}

	QTimer watch;								// tells drag_real_input.py how far the drag is
	QString told;
	QObject::connect(&watch, &QTimer::timeout, [&]
	{
		QString now = w.log.join(" ");
		if (now == told) return;
		told = now;
		printf("log %s\n", now.toUtf8().constData());
		fflush(stdout);
	});
	watch.start(10);
	std::thread([] { while (getchar() != EOF) ; QMetaObject::invokeMethod(qApp, [] { XQt_Quit(); }, Qt::QueuedConnection); }).detach();
	XQt_Run();
	printf("> %s\n", w.log.join(" ").toUtf8().constData());
	fflush(stdout);
	_Exit(0);
}

struct Child : public QProcess {
	Child(const char * mode)
	{
		setProcessChannelMode(QProcess::ForwardedErrorChannel);
		start(QCoreApplication::applicationFilePath(), { "--services-child", mode });
	}
	~Child()	{ kill(); waitForFinished(); }
	QString	Line(void)
	{
		QString line;									// other lines are from the log
		while (!line.startsWith("> "))
		{
			if (!QTest::qWaitFor([this] { return canReadLine(); }, 15000)) return "no answer";
			line = QString::fromUtf8(readLine()).trimmed();
		}
		return line.mid(2);
	}
	QString	End(void)			// what happened in its window
	{
		closeWriteChannel();
		return Line();
	}
};

// On the Mac Qt needs a real mouse event to start a drag from. Without one it gives up at once.
#if APL
#define TRY_DRAG(x) if (!(x)) QSKIP("NOT TESTED: test input can't start a drag on the Mac. Do it by hand, see drag_real_input.py")
#else
#define TRY_DRAG(x) QVERIFY(x)
#endif

class ServiceTests : public QObject {
	Q_OBJECT

	QTimer	mWatchdog;

	// Through all of Qt's own handling
	static QPlatformDragQtResponse	SendDrag(ServiceWin& w, const QMimeData * data, QPoint p, Qt::DropActions ops = Qt::MoveAction)
	{
		return QWindowSystemInterface::handleDrag(w.Window(), data, QHighDpi::toNativeLocalPosition(p, w.Window()), ops, Qt::LeftButton, Qt::NoModifier);
	}
	// Why a test can't make a drag here, or null
	static const char *	NoTestDrags(void)
	{
#if IBM
		// QWindowsDrag::drag waits in GetMessage for a WM_MOUSEMOVE, and until then no Qt timer runs: not even mWatchdog
		return "NOT TESTED: Qt starts a drag on Windows only after a real mouse move. Do it by hand, see drag_real_input.py";
#else
		return QGuiApplication::platformName().startsWith("wayland") ?
			"NOT TESTED here: Wayland starts a drag only for a real mouse button. Run drag_real_input.py" : nullptr;
#endif
	}

private Q_SLOTS:

	void initTestCase()
	{
		GUI_InitClipboard();
		connect(&mWatchdog, &QTimer::timeout, []
		{
			fprintf(stderr, "FAIL!  : ServiceTests::%s() hangs in a nested event loop\n", QTest::currentTestFunction());
			fflush(nullptr);
			_Exit(1);
		});
	}
	void init()
	{
		mWatchdog.start(40000);
		sTimers = new QObject;
	}
	void cleanup()
	{
		mWatchdog.stop();
		delete sTimers;
		QTestPrivate::qtestMouseButtons = Qt::NoButton;
		QVERIFY(!XWin::IsBusy());
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	//-------------------------------------------------------------------------------------------------- timers

	void timerRepeatsUntilStopped()
	{
		TestTimer t;
		t.Stop();								// not started yet
		t.Start(0.03f);
		QCOMPARE(t.count, 0);
		QTRY_VERIFY(t.count >= 3);
		t.Stop();
		int n = t.count;
		QTest::qWait(100);
		QCOMPARE(t.count, n);
		t.Start(10);
		t.Start(0.01f);							// the new interval counts
		QTRY_VERIFY(t.count > n);
	}

	void timerDeletedInsideTimerFired_data()
	{
		QTest::addColumn<bool>("nested");
		QTest::newRow("at once") << false;
		QTest::newRow("then a nested loop") << true;
	}
	void timerDeletedInsideTimerFired()
	{
		QFETCH(bool, nested);
		TestTimer * t = new TestTimer;
		int count = 0;
		t->f = [&]
		{
			++count;
			delete t;
			if (nested) QTest::qWait(50);
		};
		t->Start(0.001f);
		QTest::qWait(150);
		QCOMPARE(count, 1);
	}

	void timerZeroRepeats()
	{
		TestTimer t;
		t.Start(0);
		QTRY_VERIFY(t.count >= 5);
		t.f = [&] { t.Stop(); };
		t.count = 0;
		QTest::qWait(50);
		QCOMPARE(t.count, 1);
	}

	void timerFiresInNestedLoop()
	{
		ServiceWin w;
		QVERIFY(w.Open());
		TestTimer t;
		int inside = 0;
		w.on_down = [&]
		{
			t.Start(0.01f);
			Later(200, [&] { w.Release(); });
			w.TrackDragClick(100, 100, 0);
			inside = t.count;
		};
		w.Press();
		QVERIFY2(inside >= 3, qPrintable(QString::number(inside)));
		QCOMPARE(w.log.join(" "), QString("down down end up"));
	}

	void doubleClickTimeOfTheSystem()
	{
		int old = QGuiApplication::styleHints()->mouseDoubleClickInterval();
		QCOMPARE(GUI_DoubleClickTime(), old * 0.001);
		QApplication::setDoubleClickInterval(730);
		double now = GUI_DoubleClickTime();
		QApplication::setDoubleClickInterval(old);
		QCOMPARE(now, 0.73);
	}

	//-------------------------------------------------------------------------------------------------- deferred deletion

	void destroyableWaitsForGesture()
	{
		ServiceWin w;
		QVERIFY(w.Open());
		bool alive = false, after_loop = false, in_up = false;
		TestObject * o = new TestObject(alive);
		w.on_down = [&]
		{
			o->AsyncDestroy();
			Later(200, [&] { w.Release(); });
			w.TrackDragClick(100, 100, 0);
			after_loop = alive;
		};
		w.on_up = [&] { QTest::qWait(100); in_up = alive; };
		w.Press();
		QVERIFY(after_loop);
		QVERIFY(in_up);
		QTRY_VERIFY(!alive);
	}

	void destroyableWithoutGesture()
	{
		bool a = false, b = false;
		(new TestObject(a))->AsyncDestroy();
		TestObject * o = new TestObject(b);
		o->AsyncDestroy();
		delete o;								// takes itself off the list
		QVERIFY(a);
		QTRY_VERIFY(!a);
	}

	void destroyableDoesNotSpinWhileBusy()		// a popup may stay open for minutes
	{
		bool alive = false;
		int wakes = 0;
		{
			XWinQtBusy busy;
			(new TestObject(alive))->AsyncDestroy();
			auto c = connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, [&] { ++wakes; });
			QEventLoop loop;
			Later(300, [&] { loop.exit(); });
			loop.exec();
			disconnect(c);
			QVERIFY(alive);
		}
		QTRY_VERIFY(!alive);
		QVERIFY2(wakes < 200, qPrintable(QString::number(wakes)));
	}

	//-------------------------------------------------------------------------------------------------- clipboard

	void clipboardTextRoundTrip()
	{
		ServiceWin w;							// on Wayland only the active program may use the clipboard
		QVERIFY(w.Open());
		QVERIFY(GUI_SetTextToClipboard(kText));
		QVERIFY(GUI_Clipboard_HasClipType(GUI_GetTextClipType()));
		string s;
		QVERIFY(GUI_GetTextFromClipboard(s));
		QCOMPARE(s, string(kText));

		QGuiApplication::clipboard()->clear();
		QTest::qWait(50);
		QVERIFY(!GUI_Clipboard_HasClipType(GUI_GetTextClipType()));
		s = "untouched";
		QVERIFY(!GUI_GetTextFromClipboard(s));
		QCOMPARE(s, string("untouched"));
		QVERIFY(GUI_SetTextToClipboard(""));
		QVERIFY(!GUI_GetTextFromClipboard(s));
		QCOMPARE(s, string("untouched"));

		QMimeData * files = new QMimeData;		// files copied in a file manager are no text
		files->setUrls({ QUrl::fromLocalFile("/tmp/x") });
		QGuiApplication::clipboard()->setMimeData(files);
		QVERIFY(!GUI_GetTextFromClipboard(s));
	}

	void privateTypeRoundTrip()
	{
		ServiceWin w;
		QVERIFY(w.Open());
		GUI_ClipType type = GUI_RegisterPrivateClipType("Test_Type"), other = GUI_RegisterPrivateClipType("Other_Type");
		QVERIFY(type != other && type != GUI_GetTextClipType());
		QCOMPARE(GUI_RegisterPrivateClipType("Test_Type"), type);
		QVERIFY(SetClipboard());
		QCOMPARE(ReadClipboard(), string());
		QVERIFY(QGuiApplication::clipboard()->mimeData()->hasFormat("application/x-wed-test_type"));

		char buf[8];
		QVERIFY(!GUI_Clipboard_HasClipType(other));
		QCOMPARE(GUI_Clipboard_GetSize(other), 0);
		QVERIFY(!GUI_Clipboard_GetData(other, 0, buf));
		QVERIFY(!GUI_Clipboard_GetData(type, 4, buf));		// not the right size
		vector<GUI_ClipType> all;
		GUI_Clipboard_GetTypes(all);
		QCOMPARE(all, (vector<GUI_ClipType>{ GUI_GetTextClipType(), type }));
	}

	void clipboardBetweenPrograms_data()
	{
		QTest::addColumn<bool>("we_set");
		QTest::newRow("copy here, paste there") << true;
		QTest::newRow("copy there, paste here") << false;
	}
	void clipboardBetweenPrograms()
	{
		QFETCH(bool, we_set);
		ServiceWin w;
		QVERIFY(w.Open());
		if (we_set)
		{
			QVERIFY(SetClipboard());
			Child child("get");
			QCOMPARE(child.Line(), QString("same"));
		}
		else
		{
			QGuiApplication::clipboard()->clear();
			Child child("set");
			QCOMPARE(child.Line(), QString("ready"));
			w.mImpl->activateWindow();					// without the focus Wayland may not show us the clipboard
			(void) QTest::qWaitForWindowActive(w.Window(), 3000);
			string result;
			(void) QTest::qWaitFor([&] { return (result = ReadClipboard()).empty(); }, 5000);
			QVERIFY2(result.empty(), qPrintable(QString("%1%2; formats: %3").arg(w.Window()->isActive() ? "" : "no focus, so no clipboard on Wayland: ",
				QString::fromStdString(result), QGuiApplication::clipboard()->mimeData()->formats().join(" "))));
		}
	}

	//-------------------------------------------------------------------------------------------------- drags that come in

	void foreignDragIsNotWedSelection()
	{
		ServiceWin w;
		QVERIFY(w.Open());
		GUI_ClipType selection = GUI_RegisterPrivateClipType("WED_Selection");
		int items = 0;
		bool is_selection = true, is_text = false;
		string text;
		w.answer = [&](const XDragData& d, int)
		{
			GUI_DragData_Adapter drag(d);
			items = drag.CountItems();
			is_selection = drag.NthItemHasClipType(0, selection);
			is_text = drag.NthItemHasClipType(0, GUI_GetTextClipType());
			vector<char> buf(drag.GetNthItemSize(0, GUI_GetTextClipType()));
			text = drag.GetNthItemData(0, GUI_GetTextClipType(), buf.size(), buf.data()) ? string(buf.begin(), buf.end()) : "failed";
			return is_selection ? gui_Drag_Move : gui_Drag_None;
		};
		QMimeData foreign;
		foreign.setText(QString::fromUtf8("Z\xC3\xBCrich"));
		QVERIFY(!SendDrag(w, &foreign, kSpot).isAccepted());
		QCOMPARE(items, 1);
		QVERIFY(!is_selection);
		QVERIFY(is_text);
		QCOMPARE(text, string("Z\xC3\xBCrich"));
		SendDrag(w, nullptr, QPoint());
		QCOMPARE(w.log.join(" "), QString("enter over leave"));

		QMimeData second;					// from another WED: its selection is not ours
		second.setData(kSelectionMime, "12345678");
		second.setText("x");
		is_selection = true;
		QVERIFY(!SendDrag(w, &second, kSpot).isAccepted());
		QVERIFY(!is_selection);
		QVERIFY(is_text);
		SendDrag(w, nullptr, QPoint());
	}

	void dragDataAdapter()
	{
		struct Fake : XDragData {
			bool			Has(const string& mime) const override		{ return mime == kSelectionMime; }
			vector<char>	Get(const string&) const override			{ return Bytes("12345678"); }
			vector<string>	Files() const override						{ return {}; }
		} fake;
		GUI_DragData_Adapter drag(fake);
		GUI_ClipType selection = GUI_RegisterPrivateClipType("WED_Selection");
		char buf[8];
		QVERIFY(drag.NthItemHasClipType(0, selection));
		QCOMPARE(drag.GetNthItemSize(0, selection), 8);
		QVERIFY(drag.GetNthItemData(0, selection, 8, buf));
		QVERIFY(!memcmp(buf, "12345678", 8));
		QVERIFY(!drag.GetNthItemData(0, selection, 7, buf));
		QVERIFY(!drag.NthItemHasClipType(1, selection));
		QVERIFY(!drag.NthItemHasClipType(0, GUI_GetTextClipType()));
		QVERIFY(!drag.NthItemHasClipType(0, gui_ClipType_Invalid));
		QVERIFY(!drag.NthItemHasClipType(0, 1000));
	}

	void dropActions_data()
	{
		const Qt::DropActions move = Qt::MoveAction, copy = Qt::CopyAction;
		QTest::addColumn<Qt::DropActions>("allowed");
		QTest::addColumn<int>("answer");
		QTest::addColumn<Qt::DropAction>("result");
		QTest::newRow("move, done by the receiver") << move << (int) gui_Drag_Copy << Qt::TargetMoveAction;		// GUI_Pane.h, drop result
		QTest::newRow("move, the sender deletes") << move << (int) gui_Drag_Move << Qt::MoveAction;
		QTest::newRow("both, copied") << (move | copy) << (int) gui_Drag_Copy << Qt::CopyAction;
		QTest::newRow("sender only copies") << copy << (int) gui_Drag_Move << Qt::CopyAction;
		QTest::newRow("refused") << move << (int) gui_Drag_None << Qt::IgnoreAction;
	}
	void dropActions()
	{
		QFETCH(Qt::DropActions, allowed);
		QFETCH(int, answer);
		QFETCH(Qt::DropAction, result);
		ServiceWin w;
		QVERIFY(w.Open());
		w.answer = [&](const XDragData&, int) { return answer; };
		QMimeData data;
		data.setText("x");
		SendDrag(w, &data, kSpot, allowed);
		QPlatformDropQtResponse d = QWindowSystemInterface::handleDrop(w.Window(), &data, QHighDpi::toNativeLocalPosition(kSpot, w.Window()), allowed,
																	   Qt::NoButton, Qt::NoModifier);
		QCOMPARE(d.isAccepted(), answer != gui_Drag_None);
		QCOMPARE(d.acceptedAction(), result);
	}

	void refusedPlaceDoesNotEndTheDrag()		// in over a toolbar, say, and then to the hierarchy
	{
		ServiceWin w;
		QVERIFY(w.Open());
		w.answer = [](const XDragData&, int x) { return x < 200 ? gui_Drag_None : gui_Drag_Move; };
		QMimeData data;
		data.setData(kSelectionMime, "12345678");
		const Qt::DropActions both = Qt::MoveAction | Qt::CopyAction;
		QVERIFY(!SendDrag(w, &data, QPoint(100, 100), both).isAccepted());
		QCOMPARE(w.allowed, gui_Drag_Move | gui_Drag_Copy);
		QPlatformDragQtResponse r = SendDrag(w, &data, QPoint(300, 100), both);
		QVERIFY(r.isAccepted());
		QCOMPARE(r.acceptedAction(), Qt::MoveAction);
		QVERIFY(!SendDrag(w, &data, QPoint(100, 100), both).isAccepted());		// Qt suggests the last answer
		QVERIFY(SendDrag(w, &data, QPoint(300, 100), both).isAccepted());
		QPlatformDropQtResponse d = QWindowSystemInterface::handleDrop(w.Window(), &data, QHighDpi::toNativeLocalPosition(QPoint(300, 100), w.Window()), both,
																	   Qt::NoButton, Qt::NoModifier);
		QVERIFY(d.isAccepted());
		QCOMPARE(d.acceptedAction(), Qt::MoveAction);
		SendDrag(w, nullptr, QPoint());			// too late: the drop was the end
		QCOMPARE(w.log.join(" "), QString("enter over drop"));
	}

	void answerOutsideAllowedIsRefused()		// a program that only copies must not be told to delete its data
	{
		ServiceWin w;
		QVERIFY(w.Open());
		w.answer = [](const XDragData&, int) { return gui_Drag_Move; };
		QMimeData data;
		data.setText("x");
		QVERIFY(!SendDrag(w, &data, kSpot, Qt::CopyAction).isAccepted());
		QCOMPARE(w.allowed, (int) gui_Drag_Copy);
		SendDrag(w, nullptr, QPoint());
	}

	void filesInDataDrag()
	{
		ServiceWin w;
		QVERIFY(w.Open());
		vector<string> files;
		w.answer = [&](const XDragData& d, int) { files = d.Files(); return 0; };
		QString path = QDir::tempPath() + QString::fromUtf8("/\xC3\xBC x.obj");
		QMimeData data;
		data.setUrls({ QUrl::fromLocalFile(path), QUrl("https://example.com/x") });
		SendDrag(w, &data, kSpot, Qt::CopyAction);
		QCOMPARE(files, vector<string>{ QDir::toNativeSeparators(path).toStdString() });
		SendDrag(w, nullptr, QPoint());
		QVERIFY(w.log.filter("file").isEmpty());
	}

	void deletedInsideDragCallbacks_data()
	{
		QTest::addColumn<QString>("where");
		for (const char * where : { "enter", "over", "leave", "drop" }) QTest::newRow(where) << where;
	}
	void deletedInsideDragCallbacks()
	{
		QFETCH(QString, where);
		ServiceWin * w = new ServiceWin;
		QVERIFY(w->Open());
		QPointer<QWindow> win = w->Window();
		QStringList log;
		auto die = [&](const char * now) { if (w) log << now; if (w && where == now) { delete w; w = nullptr; } };
		w->answer = [&](const XDragData&, int) { die(w->log.last() == "enter" ? "enter" : w->log.last() == "over" ? "over" : "drop"); return gui_Drag_Move; };
		w->on_leave = [&] { die("leave"); };
		QMimeData data;
		data.setText("x");
		SendDrag(*w, &data, kSpot);
		if (w && where == "leave")	SendDrag(*w, nullptr, QPoint());
		if (w && where == "drop")	QWindowSystemInterface::handleDrop(win, &data, QHighDpi::toNativeLocalPosition(kSpot, win.data()), Qt::MoveAction,
																	   Qt::NoButton, Qt::NoModifier);
		QVERIFY(!w);
		QCOMPARE(log.last(), where);
	}

	//-------------------------------------------------------------------------------------------------- our own drags

	void dragWithoutButton()					// it would wait for the next click
	{
		ServiceWin w;
		QVERIFY(w.Open());
		QCOMPARE(w.StartDrag({ { kSelectionMime, Bytes("1") } }, gui_Drag_Move), (int) gui_Drag_None);
		int result = -1;
		w.on_down = [&] { result = w.StartDrag({ { kSelectionMime, Bytes("1") } }, gui_Drag_Move); };
		w.ClickDown(100, 100, 0);				// as MCP does
		QCOMPARE(result, (int) gui_Drag_None);
		w.on_down = [&]
		{
			w.Release();
			result = w.StartDrag({ { kSelectionMime, Bytes("1") } }, gui_Drag_Move);
		};
		result = -1;
		w.log.clear();
		w.Press();
		QCOMPARE(result, (int) gui_Drag_None);
		QCOMPARE(w.log.join(" "), QString("down down end up"));
	}

	// Starts a drag in ClickDown, and does the rest from inside its loop. False if it never got into the loop.
	bool Drag(ServiceWin& w, std::function<void()> inside, int& result)
	{
		bool ran = false;
		w.on_down = [&]
		{
			Later(100, [&]
			{
				if (!w.log.contains("result")) { ran = true; inside(); }
			});
			result = w.StartDrag(DragItems(), gui_Drag_Move);
			w.log << "result";
		};
		w.Press();
		return ran;
	}

	void dragCancelledByEscape()
	{
		if (const char * why = NoTestDrags()) QSKIP(why);
		ServiceWin w;
		QVERIFY(w.Open());
		int result = -1;
		TRY_DRAG(Drag(w, [&] { w.Move(QPoint(150, 100)); QTest::keyClick(w.Window(), Qt::Key_Escape); }, result));
		QCOMPARE(result, (int) gui_Drag_None);
		w.Release();							// the real one, much later
		QTest::qWait(100);
		QCOMPARE(w.log.count("up"), 1);
		QCOMPARE(w.log.count("drop"), 0);
		QVERIFY(w.log.indexOf("up") > w.log.indexOf("down end"));
		QVERIFY(!w.log.contains("enter") || w.log.contains("leave"));
		QVERIFY(!XWin::IsBusy());
	}

	void dragDroppedInSameWindow_data()
	{
		QTest::addColumn<int>("answer");
		QTest::newRow("receiver did the whole move") << (int) gui_Drag_Copy;		// the hierarchy
		QTest::newRow("sender deletes") << (int) gui_Drag_Move;
	}
	void dragDroppedInSameWindow()
	{
		QFETCH(int, answer);
		if (const char * why = NoTestDrags()) QSKIP(why);
		ServiceWin w;
		QVERIFY(w.Open());
		w.answer = [&](const XDragData& d, int)
		{
			if (d.Get(kSelectionMime) != Bytes("12345678")) return 0;
			return w.log.last() == "drop" ? answer : (int) gui_Drag_Move;
		};
		int result = -1;
		TRY_DRAG(Drag(w, [&] { w.Move(QPoint(150, 100)); w.Move(QPoint(200, 150)); QTest::qWait(50); w.Release(QPoint(200, 150)); }, result));
		QCOMPARE(result, (int) gui_Drag_Move);
		QTest::qWait(100);
		QCOMPARE(w.log.join(" "), QString("down enter over drop result down end up"));
	}

	void dragToOtherWindowOfOurs()				// another document: it would move its own selected objects
	{
		if (const char * why = NoTestDrags()) QSKIP(why);
		ServiceWin w;
		QVERIFY(w.Open());
		w.MoveTo(100, 100);
		ServiceWin other;
		QVERIFY(other.Open());
		other.MoveTo(700, 100);
		QTest::qWait(300);
		bool seen = false;
		other.answer = [&](const XDragData& d, int) { seen |= d.Has(kSelectionMime); return 0; };
		int result = -1;
		TRY_DRAG(Drag(w, [&] {
			for (int x = 150; x <= 750; x += 50) { w.Move(QPoint(x, 120)); QTest::qWait(20); }
			w.Release(QPoint(750, 120));
		}, result));
		QTest::qWait(100);
		QVERIFY(other.log.contains("enter"));
		QVERIFY(!seen);
		QCOMPARE(result, (int) gui_Drag_None);
	}

	void keysReleasedDuringDrag()				// Qt keeps them to itself
	{
		if (const char * why = NoTestDrags()) QSKIP(why);
		ServiceWin w;
		QVERIFY(w.Open());
		QTest::keyPress(w.Window(), Qt::Key_Left);
		QVERIFY(XWin::IsKeyDown(GUI_VK_LEFT));
		int result = -1;
		TRY_DRAG(Drag(w, [&] { QTest::keyRelease(w.Window(), Qt::Key_Left); QTest::keyClick(w.Window(), Qt::Key_Escape); }, result));
		QVERIFY(!XWin::IsKeyDown(GUI_VK_LEFT));
		w.Release();
	}

	void deletedDuringOwnDrag()
	{
		if (const char * why = NoTestDrags()) QSKIP(why);
		ServiceWin * w = new ServiceWin;
		QVERIFY(w->Open());
		int result = -1;
		bool ran = false, finished = false;
		w->on_down = [&]
		{
			ServiceWin other;
			Later(100, [&] { if (finished) return; ran = true; delete w; w = nullptr; QTest::keyClick(other.Window(), Qt::Key_Escape); });
			result = w->StartDrag({ { kSelectionMime, Bytes("1") } }, gui_Drag_Move);
			finished = true;
		};
		QWindow * win = w->Window();
		QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, kSpot);
		if (!ran) delete w;
		TRY_DRAG(ran);
		QVERIFY(!w);
		QCOMPARE(result, (int) gui_Drag_None);
	}

	void dragToOtherProgram_data()
	{
		QTest::addColumn<QString>("target");
		QTest::addColumn<QString>("log");
		QTest::addColumn<int>("expected");
		QTest::newRow("the selection isn't there for another WED") << "target" << "enter over leave" << (int) gui_Drag_None;
		QTest::newRow("text is") << "text-target" << "enter over drop" << (int) gui_Drag_Move;
	}
	void dragToOtherProgram()
	{
		QFETCH(QString, target);
		QFETCH(QString, log);
		QFETCH(int, expected);
		if (const char * why = NoTestDrags()) QSKIP(why);
		Child child(qPrintable(target));
		QCOMPARE(child.Line(), QString("ready"));
		ServiceWin w;
		QVERIFY(w.Open());
		w.MoveTo(100, 100);
		QTest::qWait(300);
		int result = -1;
		TRY_DRAG(Drag(w, [&] {
			for (int x = 150; x <= 750; x += 50) { w.Move(QPoint(x, 120)); QTest::qWait(20); }
			QTest::qWait(200);						// for the answer of the other program
			w.Release(QPoint(750, 120));
		}, result));
		QTest::qWait(200);
		QCOMPARE(child.End(), log);
		QCOMPARE(result, expected);
		QCOMPARE(w.log.count("up"), 1);
	}
};

REGISTER_QT_TEST(ServiceTests)
#include "test_services.moc"

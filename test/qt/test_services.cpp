// Timers, deferred deletion and the clipboard (src/GUI/GUI_*.qt.cpp).

#include "XWinQtTest.h"
#include "NestedLoop.h"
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
#include <QMimeData>
#include <QProcess>
#include <QStyleHints>
#include <QWindow>

static const QPoint	kSpot(100, 100);
static const char *	kText = "Z\xC3\xBCrich \xE6\xBC\xA2\r\nline 2";

static void	WakeLoops(void) { QAbstractEventDispatcher::instance()->interrupt(); }		// see test_xwin.cpp

static QObject *	sTimers = nullptr;		// owns the timers of the current test: they use its local variables
static void	Later(int ms, std::function<void()> f) { QTimer::singleShot(ms, sTimers, [f] { f(); WakeLoops(); }); }

class ServiceWin : public XWin {
public:
	ServiceWin() : XWin(0, "ServiceWin", xwin_style_resizable | xwin_style_visible, 50, 50, 400, 300) { }

	QStringList								log;
	std::function<void()>					on_down, on_up;

	void	Timer(void) override						{ }
	bool	Closed(void) override						{ return false; }
	void	Resized(int, int) override					{ }
	void	Update(XContext) override					{ }
	void	Activate(void) override						{ }
	void	ClickDown(int, int, int) override
	{
		log << "down";
		if (on_down) on_down();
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
	void	Release(void)		{ QTest::mouseRelease(Window(), Qt::LeftButton, Qt::NoModifier, kSpot); WakeLoops(); }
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

// The other program in the tests with two. Ends when its input is closed.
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
	printf("> %s\n", result.c_str());
	fflush(stdout);
	if (mode == "get")
	{
		XQt_Shutdown();
		return 0;
	}

	std::thread([] { while (getchar() != EOF) ; QMetaObject::invokeMethod(qApp, [] { XQt_Quit(); }, Qt::QueuedConnection); }).detach();
	XQt_Run();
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
};

class ServiceTests : public QObject {
	Q_OBJECT

	QTimer	mWatchdog;

private Q_SLOTS:

	void initTestCase()
	{
		GUI_InitClipboard();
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
			RunUntilReleased(w.mImpl);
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
			RunUntilReleased(w.mImpl);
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

};

REGISTER_QT_TEST(ServiceTests)
#include "test_services.moc"

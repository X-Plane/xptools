// What only XGrinder and ObjView use of the platform layer: menus by index, text without OpenGL, quitting with the last window
// (src/UI/XWinTools.qt.cpp).

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include "XWin.qt.h"
#include <QtTest>
#include <QApplication>
#include <QImage>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPointer>

class ToolWin : public XWin {
public:
	ToolWin() : XWin(1, "ToolWin", xwin_style_resizable | xwin_style_visible, 50, 50, 400, 300) { }

	QStringList				log;
	xmenu					menu = nullptr;
	bool					close_result = true;
	std::function<void()>	on_pick;

	void	Timer(void) override						{ }
	bool	Closed(void) override						{ log << "closed"; return close_result; }
	void	Resized(int, int) override					{ }
	void	Update(XContext) override					{ }
	void	Activate(void) override						{ }
	void	ClickDown(int, int, int) override			{ }
	void	ClickUp(int, int, int) override				{ }
	void	ClickDrag(int, int, int) override			{ }
	void	ClickMove(int, int) override				{ }
	void	MouseWheel(int, int, int, int) override		{ }
	void	DragEnter(int, int) override				{ }
	void	DragOver(int, int) override					{ }
	void	DragLeave(void) override					{ }
	void	ReceiveFiles(const vector<string>&, int, int) override	{ }
	int		KeyPressed(uint32_t, long, long, long) override			{ return 1; }
	int		HandleMenuCmd(xmenu m, int item) override
	{
		log << QString("%1 %2").arg(m == menu ? "menu" : "other").arg(item);
		auto f = on_pick;			// it may delete us
		if (f) f();
		return 1;
	}

	// a, separator, b, Options...
	void	MakeMenu(void)
	{
		menu = CreateMenu(GetMenuBar(), -1, "Convert");
		AppendMenuItem(menu, "a");
		AppendSeparator(menu);
		AppendMenuItem(menu, "b");
		AppendMenuItem(menu, "Options...");
	}
	QAction *	Item(int n)		{ return mImpl->menuBar()->actions().first()->menu()->actions().at(n); }
};

class ToolTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void cleanup()
	{
		QApplication::setQuitOnLastWindowClosed(false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	void indexMenuDispatch()
	{
		ToolWin w;
		w.menu = XWin::CreateMenu(w.GetMenuBar(), -1, "Convert");
		QCOMPARE(XWin::AppendMenuItem(w.menu, "a"), 0);
		QCOMPARE(XWin::AppendSeparator(w.menu), 1);
		QCOMPARE(XWin::AppendMenuItem(w.menu, "b"), 2);
		QCOMPARE(XWin::AppendMenuItem(w.menu, "Options \xC3\xBC..."), 3);
		xmenu second = XWin::CreateMenu(w.GetMenuBar(), -1, "DDSTool");
		XWin::AppendMenuItem(second, "c");
		QCOMPARE(w.mImpl->menuBar()->actions().size(), 2);
		QCOMPARE(w.Item(3)->text(), QString::fromUtf8("Options \xC3\xBC..."));

		w.Item(3)->trigger();
		w.Item(0)->trigger();
		w.mImpl->menuBar()->actions().last()->menu()->actions().first()->trigger();
		QCOMPARE(w.log.join(","), "menu 3,menu 0,other 0");
	}

	void submenuOfAnItem()
	{
		ToolWin w;
		w.MakeMenu();
		xmenu sub = XWin::CreateMenu(w.menu, 2, "b");
		XWin::AppendMenuItem(sub, "x");
		QCOMPARE(w.Item(2)->menu()->actions().size(), 1);
		w.Item(2)->menu()->actions().first()->trigger();
		QCOMPARE(w.log.join(","), "other 0");
	}

	void checkAndEnable()
	{
		ToolWin w;
		w.MakeMenu();
		XWin::CheckMenuItem(w.menu, 2, true);
		QVERIFY(w.Item(2)->isChecked());
		QVERIFY(!w.Item(0)->isChecked());
		w.Item(2)->trigger();					// only the owner changes check marks
		QVERIFY(w.Item(2)->isChecked());
		w.Item(0)->trigger();
		QVERIFY(!w.Item(0)->isChecked());
		XWin::CheckMenuItem(w.menu, 2, false);
		QVERIFY(!w.Item(2)->isChecked());

		w.log.clear();
		XWin::EnableMenuItem(w.menu, 2, false);
		w.Item(2)->trigger();
		XWin::EnableMenuItem(w.menu, 2, true);
		w.Item(2)->trigger();
		QCOMPARE(w.log.join(","), "menu 2");
	}

	void noMacRoles()
	{
		ToolWin w;
		w.MakeMenu();
		QCOMPARE(w.Item(3)->menuRole(), QAction::NoRole);
		QCOMPARE(w.mImpl->menuBar()->actions().first()->menuRole(), QAction::NoRole);
	}

	void deleteWindowInsidePick()
	{
		ToolWin * w = new ToolWin;
		w->MakeMenu();
		w->on_pick = [&] { delete w; w = nullptr; };
		QPointer<QAction> item = w->Item(0);
		item->trigger();
		QVERIFY(!w);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QVERIFY(!item);
	}

	void closingLastWindowQuitsTool()
	{
		XQt_QuitAfterLastWindow();
		ToolWin a, b;
		b.close_result = false;
		bool b_stays = false;
		QTimer::singleShot(100, qApp, [&] { a.mImpl->close(); });
		QTimer::singleShot(300, qApp, [&] { b.mImpl->close(); });			// refuses
		QTimer::singleShot(500, qApp, [&] { b.close_result = true; b.mImpl->close(); });
		QTimer::singleShot(400, qApp, [&] { b_stays = !a.GetVisible() && b.GetVisible(); });
		bool late = false;
		QTimer timeout;
		connect(&timeout, &QTimer::timeout, qApp, [&] { late = true; XQt_Quit(); });
		timeout.start(5000);
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(!late);
		QVERIFY(b_stays);
		QCOMPARE(a.log.join(","), "closed");
		QCOMPARE(b.log.join(","), "closed,closed");
		QVERIFY(!b.GetVisible());
	}

	void otherProgramsStayWithoutWindows()
	{
		ToolWin w;
		bool still_running = false;
		QTimer::singleShot(100, qApp, [&] { w.mImpl->close(); });
		QTimer::singleShot(400, qApp, [&] { still_running = true; XQt_Quit(); });
		XQt_Run();
		QVERIFY(still_running);
		QVERIFY(!w.GetVisible());
	}

	void paintTextWrapsAndKeepsLines()
	{
		ToolWin w;
		auto rows = [&](const char * text)		// height of what isn't background
		{
			QImage image(200, 300, QImage::Format_RGB32);
			image.fill(Qt::magenta);
			{
				QPainter painter(&image);
				w.PaintText(&painter, 200, 300, text);
			}
			const QRgb back = image.pixel(199, 299);
			int last = 0;
			for (int y = 0; y < 300; ++y)
				for (int x = 0; x < 200; ++x)
				{
					if (image.pixel(x, y) == qRgb(255, 0, 255)) return -1;
					if (image.pixel(x, y) != back) last = y + 1;
				}
			return last;
		};
		QCOMPARE(rows(""), 0);
		const int one = rows("Mg");
		QVERIFY(one > 5);
		QVERIFY(rows("Mg\nMg") > one * 1.5);
		QVERIFY(rows("Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg Mg") > one * 1.5);
		QVERIFY(rows("/a/long/path/without/spaces/that/does/not/fit/in/the/window.Mg") > one * 1.5);
	}

};

REGISTER_QT_TEST(ToolTests)
#include "test_tools.moc"

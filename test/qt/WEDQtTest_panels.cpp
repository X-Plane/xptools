// Tests of WED: panels and windows. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void WEDTests::stateResetEachFrame()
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

	void WEDTests::keysArriveOnce()
	{
		TestWindow w;
		w.KeyPressed('a', GUI_VK_A, gui_DownFlag, 0);
		w.KeyPressed('a', GUI_VK_A, gui_UpFlag, 0);			// 16 is also VK_SHIFT on Windows
		QCOMPARE(w.keys, (vector<vector<int> >{ { 'a', GUI_VK_A, gui_DownFlag }, { 'a', GUI_VK_A, gui_UpFlag } }));
	}

	QString	WEDTests::Colors(const Picture& p)			// where they change, along the bottom, the top and the left edge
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
	void WEDTests::captureIsLogicalSize()
	{
		QString bad;							// all scales, to compare them
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		QTRY_VERIFY(w.mImpl->ready && w.mImpl->content->size() == QSize(400, 300));		// see scaleChangeRealigns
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
			// or the first few (more than four were seen), without an error. No user has that renderer. On all others the first picture must be right, and there at the later scales.
			w.SetGLContext();
			const bool drops = !strcmp((const char *) glGetString(GL_RENDERER), "Apple Software Renderer");
			int more = 0;
			for (; drops && s == 0 && more < 20 && !good(p); ++more) p = w.Capture();
			if (more) fprintf(stderr, "DROPS  : %d more pictures until one was %s\n", more, good(p) ? "right" : "given up");
			QCOMPARE(QSize(p.w, p.h), QSize(400, 300));
			if (!good(p)) bad += QString("scale %1: %2; again: %3\n   ").arg(s).arg(Colors(p), Colors(w.Capture()));
		}
		QVERIFY2(bad.isEmpty(), qPrintable(bad));
	}

	void WEDTests::hiddenWindowKeepsItsPlace()			// such as the 3D preview: the system's window is there, and speaks up before the first show()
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

	void WEDTests::sizeToStoreWithPanel()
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

	void WEDTests::fontMetricsUnchanged()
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

	void WEDTests::scaleChangeRealigns()
	{
		TestWindow w;
		ColorPane left(&w, 0, 0, 133, 300, 255, 0, 0), right(&w, 133, 0, 400, 300, 0, 0, 255);
		QTRY_VERIFY(w.mImpl->ready && w.mImpl->content->size() == QSize(400, 300));		// after a test with menus it has a bar, and on X11 grows for it
		const int top = ContentRect(w.mImpl).top();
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
				QTest::mousePress(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, top + 10));
				QTest::mouseRelease(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(x, top + 10));
			}
			QCOMPARE(left.hits, vector<QPoint>{ QPoint(132, 290) });
			QCOMPARE(right.hits, vector<QPoint>{ QPoint(133, 290) });
		}
	}

	void WEDTests::searchTable()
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

	void WEDTests::searchTableDoubleClick()							// only one that can't mean anything else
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

	void WEDTests::searchTableKeys()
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

	void WEDTests::searchTableWithAllSelected()						// Qt alone needs minutes for it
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

// Moves panels as a user does
struct Mover {
	const Panels&	p;
	void	Mouse(QEvent::Type type, const QPoint& at, QWindow * w = nullptr) const
	{
		if (!w) w = p.im->windowHandle();
		QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(w, at, w->mapToGlobal(at), type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,
			type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type);
		QTest::qWait(20);
	}
	// On a busy computer Qt's animation alone can take half a second
	void	Settle(void) const
	{
		QMainWindowLayout * layout = static_cast<QMainWindowLayout *>(p.im->layout());
		QTRY_VERIFY_WITH_TIMEOUT(!layout->savedState.isValid() && !p.im->moved, 20000);
		QTest::qWait(50);								// resizeDocks only asks for a new layout
	}
	void	Drag(const QPoint& from, const QPoint& to) const
	{
		Mouse(QEvent::MouseButtonPress, from);
		for (int n = 1; n <= 10; ++n) Mouse(QEvent::MouseMove, from + (to - from) * n / 10);
		QTest::qWait(400);								// Qt shows with an animation where it would go
		Mouse(QEvent::MouseMove, to);
		Mouse(QEvent::MouseButtonRelease, to);
		Settle();
	}
	// The same without the mouse, for all systems: what QDockWidget has Qt's layout do in a drag
	void	Move(QDockWidget * dock, const QPoint& to) const
	{
		QMainWindowLayout * layout = static_cast<QMainWindowLayout *>(p.im->layout());
		QLayoutItem * item = layout->unplug(dock, QDockWidgetPrivate::DragScope::Widget);
		layout->hover(item, p.im->mapToGlobal(to));
		QVERIFY(layout->plug(item));
		Settle();
	}
	// Begins to drag a floating panel by its title, and doesn't let go. Sends what the system would. Not on Wayland, where Qt waits in a loop.
	void	Hold(QDockWidget * dock, const QPoint& to) const
	{
		QMainWindowLayout * layout = static_cast<QMainWindowLayout *>(p.im->layout());
		const QPoint at(40, 8), goal = p.im->mapToGlobal(to);
		auto mouse = [&](QEvent::Type type, const QPoint& local, const QPoint& global, Qt::MouseButton button)
		{
			QMouseEvent e(type, local, global, button, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(dock, &e);
		};
		if (APL || IBM)									// the title is the system's, and moves the window
		{
			const QPoint title(40, -8);
			mouse(QEvent::NonClientAreaMouseButtonPress, title, dock->mapToGlobal(title), Qt::LeftButton);
			QMoveEvent e(goal - title, dock->pos());
			QCoreApplication::sendEvent(dock, &e);
		}
		else
		{
			const QPoint from = dock->mapToGlobal(at);
			mouse(QEvent::MouseButtonPress, at, from, Qt::LeftButton);
			mouse(QEvent::MouseMove, at + goal - from, goal, Qt::NoButton);
		}
		QVERIFY(dock->isFloating() && layout->savedState.isValid() && !layout->currentGapPos.isEmpty());
	}
	void	DoubleClick(QDockWidget * dock) const		// on its title. If it floats, that can be the system's
	{
		if (dock->isFloating())
		{
			QMouseEvent e(QEvent::NonClientAreaMouseButtonDblClick, QPointF(40, -8), dock->mapToGlobal(QPointF(40, -8)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(dock, &e);
		}
		else QTest::mouseDClick(dock, Qt::LeftButton, Qt::NoModifier, QPoint(40, 8));
		Settle();
	}
	QPoint	Title(QDockWidget * dock) const			{ return dock->mapTo(p.im, QPoint(40, 8)); }
	void	PressButton(QDockWidget * dock) const		// the one in its title
	{
		QTest::mouseClick(dock->findChild<QAbstractButton *>("qt_dockwidget_floatbutton"), Qt::LeftButton);
		Settle();
	}
	// At the left or right edge of a panel, or at its lower one. The hierarchy and the properties fill the whole side if the other one is taken out.
	QPoint	Spot(QDockWidget * dock, QDockWidget * target, const QString& edge) const
	{
		QRect at = target->geometry();
		if ((dock == p.tree && target == p.properties) || (dock == p.properties && target == p.tree)) at |= dock->geometry();
		if (edge == "below") return QPoint(at.center().x(), ContentRect(p.im).bottom() - 12);
		return QPoint(edge == "left" ? at.left() + 12 : at.right() - 12, at.center().y());
	}
};
static bool	AreBeside(const QDockWidget * left, const QDockWidget * right)
{
	const QRect a = left->geometry(), b = right->geometry();
	return a.right() < b.left() && a.top() <= b.bottom() && b.top() <= a.bottom();
}

#define VERIFY_PLACES(ok)	QVERIFY2(ok, qPrintable(Panels(doc).Places()))

	// Until the system has said all that it has to say to what the document's window has asked for, such as another size. False if that never ends.
	// Windows and the Mac have no sign for it, so there this only waits for so many ms.
	bool	RunningWEDTests::SystemHasAnswered(const Doc& doc, int ms)
	{
		const QString system = QGuiApplication::platformName();
		XWinQtImpl * im = ImplOf(doc.w);
		if (system == "xcb")								// once the window manager has shown a later window, as it takes one after the other
		{
			QWidget later(nullptr, Qt::Tool | Qt::WindowDoesNotAcceptFocus);
			later.setAttribute(Qt::WA_ShowWithoutActivating);
			later.setGeometry(0, 0, 50, 50);
			later.show();
			return QTest::qWaitForWindowExposed(&later, 20000);
		}
		if (!system.startsWith("wayland"))
		{
			QTest::qWait(ms);
			return true;
		}
		// It hears of a size with the frame that has it. KWin sends a new one only after it has answered other requests, so one round trip isn't enough.
		// What it has sent can lead to another frame.
		for (int n = 0; n < 20; ++n)
		{
			const QSize size = im->QWidget::size();
			const auto states = im->windowState();
			WaitForFrame(doc);
			if (QTest::currentTestFailed()) return false;
			for (int trip = 0; trip < 3; ++trip)
			{
				WaitForCompositor();
				QCoreApplication::processEvents();
			}
			if (im->QWidget::size() == size && im->windowState() == states) return true;
		}
		return false;
	}

	// In the first second a new size counts as the system's doing: see GUI_Window::GLReshaped. Once the system has answered, that second is taken off the clock.
	// That WED really waits for it is tested in sizeToStoreWithPanel.
	void	RunningWEDTests::WaitUntilOpened(const Doc& doc)
	{
		const std::chrono::steady_clock::time_point never;
		QTRY_VERIFY(DrawnAt(*doc.w) != never);
		QVERIFY(SystemHasAnswered(doc, 1000));
		DrawnEarlier(*doc.w, std::chrono::seconds(1));
	}

	void RunningWEDTests::panelFocusEndsOldEdit()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		const string before = doc.Content();

		EditOption(doc);
		doc.Type("X");
		QCOMPARE(OptionOf(doc, "Name").string_val, string("N"));
		p.Click(p.plain);
		QVERIFY(p.focus->IsFocused());
		QCOMPARE(OptionOf(doc, "Name").string_val, string("X"));

		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::focusReturnsToMap()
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

	void RunningWEDTests::otherWindowKeepsTypedOption()			// Qt saves it when another window gets the keyboard, and the field has it again after that
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		EditOption(doc);
		doc.Type("X");
		QCOMPARE(OptionOf(doc, "Name").string_val, string("N"));
		{												// a dialog, and with it the program's focus going to nothing
			QDialog dialog;
			QLineEdit field(&dialog);
			dialog.show();
			QVERIFY(QTest::qWaitForWindowFocused(&dialog));
			field.setFocus();
			QTRY_VERIFY(field.hasFocus());
		}
		Front(doc);
		QTRY_VERIFY(ControlOf(doc, "Name")->hasFocus());
		QCOMPARE(OptionOf(doc, "Name").string_val, string("X"));
		doc.Key(Qt::Key_End);
		doc.Type("Y");
		doc.Key(Qt::Key_Return);
		QCOMPARE(OptionOf(doc, "Name").string_val, string("XY"));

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

	void RunningWEDTests::panelsOfTwoDocuments()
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
	void RunningWEDTests::floatingPanelEndsEditOfItsDocument()
	{
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		TestPanel p(docs[0]);
		ImplOf(docs[0].w)->findChild<QDockWidget *>("test")->setFloating(true);
		QWidget * panel = p.box->window();
		QVERIFY(QTest::qWaitForWindowExposed(panel->windowHandle()));
		Front(docs[0]);
		EditOption(docs[0]);
		docs[0].Type("X");
		QCOMPARE(OptionOf(docs[0], "Name").string_val, string("N"));
		panel->activateWindow();							// a real click does it
		QVERIFY(QTest::qWaitForWindowActive(panel));
		p.Click(p.plain);
		QTRY_VERIFY(p.focus->IsFocused());
		QCOMPARE(OptionOf(docs[0], "Name").string_val, string("X"));
		ChooseTool(docs[1], "Roads");
		QCOMPARE(OptionOf(docs[1], "Name").string_val, string("N"));

		// The tree of the first document still works
		Front(docs[0]);
		Hierarchy(docs[0]).Click("Hangar");
		QVERIFY(WED_GetSelect(docs[0].d)->IsSelected(docs[0].Find("Hangar")));
	}

	void RunningWEDTests::closeFromPanel()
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

	void RunningWEDTests::doubleClickOpensPackage()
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
	void RunningWEDTests::startActivatedAfterNextDocument()
	{
		Doc doc = NewDoc();
		QWindow * win = ImplOf(doc.w)->windowHandle();
		for (QWindow * now : { (QWindow *) nullptr, ImplOf(mStart)->windowHandle(), win })
			QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(now);
		QVERIFY(HasFocus(ImplOf(doc.w)));
		QVERIFY(doc.w->IsFocusedChain() && !mStart->IsFocusedChain());		// else keys go to the start window
	}

	void RunningWEDTests::focusComesBackOnWayland_data()
	{
		QTest::addColumn<QString>("wrong");
		for (const char * wrong : { "none", "other window", "hidden popup" }) QTest::newRow(wrong) << wrong;
	}
	void RunningWEDTests::focusComesBackOnWayland()							// see RepairFocus in XQtApp.qt.cpp
	{
		QFETCH(QString, wrong);
		if (QGuiApplication::platformName() != "wayland") QSKIP("Only there does Qt lose track of the focus");
		Doc doc = NewDoc();
		QTRY_VERIFY2(HasFocus(ImplOf(doc.w)) && ImplOf(doc.w)->windowHandle()->handle()->isActive(), qPrintable(WhoHasFocus()));
		QMenu popup;
		popup.winId();										// makes the QWindow
		QWindow * to = wrong == "none" ? nullptr : wrong == "other window" ? ImplOf(mStart)->windowHandle() : popup.windowHandle();
		QVERIFY(wrong == "none" || (to && to->handle() && !to->handle()->isActive()));
		// What is left if the keyboard was away for a moment and Qt has dropped its return
		QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
		QTRY_VERIFY2(HasFocus(ImplOf(doc.w)), qPrintable(WhoHasFocus()));
		QVERIFY(QApplication::activeWindow() == ImplOf(doc.w) && doc.w->IsFocusedChain());
	}

	void RunningWEDTests::newAndOpenButtons()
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

	void RunningWEDTests::renamePackage()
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

	void RunningWEDTests::doubleClickEndsRename()								// the list gets the new name between the two clicks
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

	void RunningWEDTests::doubleClickAfterRename_data()						// a scan comes between its two clicks, as when the window becomes the active one
	{
		QTest::addColumn<bool>("rename");
		QTest::newRow("renamed") << true;
		QTest::newRow("new") << false;
	}
	void RunningWEDTests::doubleClickAfterRename()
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

	void RunningWEDTests::newFileInPackage_data()								// a scan sees what kind of package it is now
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<QString>("contents");
		QTest::newRow("saved") << "earth.wed.xml" << "WED Airport";
		QTest::newRow("exported") << "Earth nav data/apt.dat" << "Airport";
		QTest::newRow("library") << "library.txt" << "Library";
	}
	void RunningWEDTests::newFileInPackage()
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

	void RunningWEDTests::openEndsRename_data()
	{
		QTest::addColumn<bool>("import");
		QTest::addColumn<bool>("commands");						// while the question is shown
		QTest::newRow("empty") << false << false;
		QTest::newRow("import") << true << false;
		QTest::newRow("commands") << false << true;
	}

	void RunningWEDTests::openEndsRename()									// Ctrl+O while a name is typed. The question takes the focus, and its event loop runs.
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

	void RunningWEDTests::commandsEndRename()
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

	void RunningWEDTests::keysInPackageList()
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

	void RunningWEDTests::listStaysWhereItIs()									// it is filled again when a document opens or closes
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

	void RunningWEDTests::closeDuringPopup()
	{
		NEED_POPUPS();
		for (int way = 0; way < 1 + IBM; ++way)
		{
			sSavePrompts = 0;
			Doc doc = NewDoc();
			FILL(doc);
			doc.Select("Taxi");
			Properties p(doc);
			QTRY_VERIFY(p.IsRight());
			QVERIFY(p.Lists([&] { p.Click("Taxi", "Surface"); }));
			QPointer<QWindow> win = doc.Window();
			if (way == 0) QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(win);
#if IBM
			else
			{
				// Alt+F4 and the title bar. Qt drops it while a list is open, as nobody waits in that: decision 218
				const string before = doc.Content();
				PostMessageW((HWND) win->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
				QTest::qWait(300);
				QVERIFY(doc.IsOpen() && p.List());
				QCOMPARE(sSavePrompts, 0);
				QCOMPARE(doc.Content(), before);
				QTest::keyClick(p.List(), Qt::Key_Escape);
				QTRY_VERIFY(!QApplication::activePopupWidget());
				QVERIFY(doc.IsOpen());
				PostMessageW((HWND) win->winId(), WM_SYSCOMMAND, SC_CLOSE, 0);
			}
#endif
			QTRY_VERIFY(!doc.IsOpen());
			QCOMPARE(sSavePrompts, 1);
			QTRY_VERIFY(!win);
			QVERIFY(!QApplication::activePopupWidget());
			QVERIFY(!gApplication->IsDeferring());
		}
	}

	void RunningWEDTests::closeDuringCellEdit()
	{
		auto edit = [this](const Doc& doc)
		{
			EditName(doc, "Tower");
			QTest::keySequence(doc.Window(), QKeySequence::MoveToEndOfLine);		// on the Mac that isn't the End key
			doc.Type("x");
		};
		Doc doc = NewDoc();
		FILL(doc);
		edit(doc);
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(doc.Find("Towerx"));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Find("Tower"));

		// What is typed is saved before the question
		edit(doc);
		QVERIFY(doc.Find("Tower"));
		sSaveAnswers = { close_Save };
		string file = doc.File();
		CloseBox(doc.w);
		QTRY_VERIFY(!doc.IsOpen());
		QCOMPARE(sSavePrompts, 1);
		string xml = ReadFile(file);
		QVERIFY(xml.find("name=\"Tower\"") == string::npos);
		QVERIFY(xml.find("name=\"Towerx\"") != string::npos);
	}

	void RunningWEDTests::dialogEndsWithItsDocument_data()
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
	void RunningWEDTests::dialogEndsWithItsDocument()				// also in the middle of a download, and nothing is asked for after it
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

	void RunningWEDTests::aboutDialog()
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

	void RunningWEDTests::dialogGoesWithItsWindow()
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
	void RunningWEDTests::noCommandsUnderDialog()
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

	void RunningWEDTests::settingsApplyAtOnce()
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
		const float height = GUI_GetLineHeight(font_UI_Basic);
		QVERIFY(drawn([&] { d->findChild<QSpinBox *>("font_size")->setValue(16); }));
		QVERIFY(GUI_GetLineHeight(font_UI_Basic) > height);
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

	void	RunningWEDTests::OpenStored(Doc& doc, int width, int height, int split2, int prop_split, const char * layout, bool maximized)		// layout null: that of the last window
	{
		doc.d->Save();
		const string file = doc.File();
		CloseAll();
		if (layout) GUI_SetPrefString("qt", "document_panels", layout);
		SetPrefs(file, { { "window/x_loc", "20" }, { "window/y_loc", APL ? to_string(height + 40) : "20" }, { "window/width", to_string(width) }, { "window/height", to_string(height) }, { "window/maximized", maximized ? "1" : "0" },
						 { "window/main_split", "204" }, { "window/main_split2", to_string(split2) }, { "window/prop_split", to_string(prop_split) }, { "window/prev_split", "133" } });
		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		QTest::qWait(300);
	}
	void RunningWEDTests::rightPanels_data()
	{
		QTest::addColumn<QString>("layout");
		QTest::addColumn<QSize>("size");
		QTest::addColumn<int>("split2");
		QTest::addColumn<int>("prop_split");
		QTest::newRow("low properties") << "" << QSize(1750, 950) << 1100 << 300;
		QTest::newRow("layout from before the hierarchy had a panel") << "AAAA/wAAAAL9AAAAAQAAAAAAAAEsAAADhPwCAAAAAvsAAAAOAGwAaQBiAHIAYQByAHkBAAAAFwAAAbEAAACeAP////sAAAAeAGwAaQBiAHIAYQByAHkAXwBwAHIAZQB2AGkAZQB3AQAAAc4AAAHNAAAAeAD///8AAAQmAAADhAAAAAQAAAAEAAAACAAAAAj8AAAAAgAAAAAAAAABAAAAFABzAHQAcgBpAHAAXwBsAGUAZgB0AwAAAAD/////AAAAAAAAAAAAAAABAAAAAQAAABYAcwB0AHIAaQBwAF8AcgBpAGcAaAB0AgAAAAD/////AAAAAAAAAAA=" << QSize(1750, 950) << 1400 << 475;
		QTest::newRow("small, low properties") << "" << QSize(1000, 600) << 700 << 230;
	}
	void RunningWEDTests::rightPanels()										// of a document from an old WED
	{
		QFETCH(QString, layout);
		QFETCH(QSize, size);
		NEED_SCREEN(size.width(), size.height() + 50);
		QFETCH(int, split2);
		QFETCH(int, prop_split);
		Doc doc = NewDoc();
		OpenStored(doc, size.width(), size.height(), split2, prop_split, layout.toUtf8());
		if (QTest::currentTestFailed()) return;
		const Panels p(doc);
		const double share = double(prop_split) / size.height();
		VERIFY_PLACES(p.AtFirst(share));
		const int left = p.library->width();
		if (size.width() > 1100)	VERIFY_PLACES(left == 300 && p.IsWanted() && p.im->content->width() >= 780);
		else						VERIFY_PLACES(p.im->content->width() >= 200);
		const QString first = p.Places();
		for (QDockWidget * dock : p.All())
		{
			dock->close();
			QTest::qWait(50);
			QToolButton * b = StripButtonOf(dock);
			QVERIFY(b);
			Library::Click(b, b->rect().center());			// opens it
			QTRY_VERIFY(dock->isVisible());
			VERIFY_PLACES(p.AllInside() && p.library->width() == left);
			for (const char * how : { "closed", "floating", "moved" })
			{
				if (!strcmp(how, "closed"))		dock->close();
				if (!strcmp(how, "floating"))	dock->setFloating(true);
				if (!strcmp(how, "moved"))		p.im->addDockWidget(Qt::BottomDockWidgetArea, dock);
				QTest::qWait(50);
				doc.w->DispatchHandleCommand(wed_RestorePanes);
				QTRY_COMPARE(p.Places(), first);
			}
		}
	}

	void RunningWEDTests::layoutOnSmallerScreen_data()
	{
		QTest::addColumn<int>("width");
		QTest::addColumn<int>("height");
		QTest::addColumn<int>("library");					// so wide the user has made it, and the right side takes all but what the map and its tools need
		QTest::newRow("1366") << 1366 << 768 << 300;
		QTest::newRow("1366, wide library") << 1366 << 768 << 700;
		QTest::newRow("800") << 800 << 550 << 300;
	}
	void RunningWEDTests::layoutOnSmallerScreen()							// Qt shares out what there is. The window is only made as if the screen had that size.
	{
		QFETCH(int, width);
		QFETCH(int, height);
		QFETCH(int, library);
		NEED_SCREEN(1750, height);
		Doc doc = NewDoc();
		OpenStored(doc, 1750, height, 1167, height / 2, "");
		if (QTest::currentTestFailed()) return;
		{
			const Panels p(doc);
			p.im->resizeDocks({ p.library, p.properties }, { library, 1370 - library }, Qt::Horizontal);
			QTRY_VERIFY(p.library->width() == library && p.properties->width() == 1370 - library);
		}
		OpenStored(doc, width, height, width * 2 / 3, height / 2);
		if (QTest::currentTestFailed()) return;
		const Panels p(doc);
		auto fits = [&] { return p.AllInside() && p.im->QWidget::width() == width && p.im->content->width() >= 200; };
		VERIFY_PLACES(fits());
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QTest::qWait(50);
		VERIFY_PLACES(fits() && p.AtFirst());
	}

	void RunningWEDTests::newDocumentPanels_data()
	{
		QTest::addColumn<bool>("user");
		QTest::newRow("first start") << false;
		QTest::newRow("the user's layout") << true;
	}
	void RunningWEDTests::newDocumentPanels()								// the window is still small when it gets them, and is maximized later
	{
		QFETCH(bool, user);
		if (user) NEED_SCREEN(1366, 640);					// else its panel has no room to be wider
		SetDefaultWindow(0, 0);
		GUI_SetPrefString("qt", "document_panels", "");
		int preview = 0, properties = 0;
		Doc doc;
		if (user)
		{
			doc = NewDoc();
			QTRY_VERIFY(ImplOf(doc.w)->isMaximized() && ImplOf(doc.w)->width() >= ImplOf(doc.w)->screen()->availableGeometry().width() - 2);
			QTest::qWait(300);
			const Panels p(doc);
			p.tree->close();
			p.im->resizeDocks({ p.properties }, { p.Wanted() + 40 }, Qt::Horizontal);
			p.im->resizeDocks({ p.library, p.preview }, { 400, p.im->content->height() - 400 }, Qt::Vertical);
			QTest::qWait(100);
			preview = p.preview->height();
			properties = p.properties->width();
			QCOMPARE(properties, p.Wanted() + 40);
			CloseAll();
			SetDefaultWindow(0, 0);
		}
		doc = NewDoc();
		const Panels p(doc);
		QTRY_VERIFY(p.im->isMaximized() && p.im->width() >= p.im->screen()->availableGeometry().width() - 2);
		QTest::qWait(300);
		if (user)
		{
			VERIFY_PLACES(!p.tree->isVisible() && p.properties->width() == properties && abs(p.preview->height() - preview) <= 2);
			doc.w->DispatchHandleCommand(wed_RestorePanes);
			QTest::qWait(50);
		}
		if (p.im->width() >= 1366)	VERIFY_PLACES(p.AtFirst() && p.IsWanted());
		else						VERIFY_PLACES(p.AtFirst() && p.im->content->width() >= 200);
		doc.w->Resize(1000, 560);							// Restore Frames is for the window as it is now
		QTRY_VERIFY(!p.im->isMaximized() && p.im->QWidget::width() == 1000);
		QTest::qWait(100);
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QTest::qWait(50);
		VERIFY_PLACES(p.AtFirst() && p.im->content->width() >= 200);
	}

	void RunningWEDTests::maximizedPanels_data()
	{
		QTest::addColumn<int>("stored");
		QTest::addColumn<int>("right");						// the user has made it so wide. 0: he hasn't
		QTest::newRow("smaller, the user's layout") << 1280 << 600;
		QTest::newRow("larger") << 2560 << 0;
	}
	void RunningWEDTests::maximizedPanels()									// of a document that was stored as maximized, on another screen. What counts is the size that it gets here.
	{
		QFETCH(int, stored);
		QFETCH(int, right);
		NEED_SCREEN(1750, 800);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		if (right)
		{
			OpenStored(doc, 1740, 750, 1160, 375);
			if (QTest::currentTestFailed()) return;
			const Panels p(doc);
			p.im->resizeDocks({ p.properties }, { right }, Qt::Horizontal);
			QTRY_COMPARE(p.properties->width(), right);
		}
		OpenStored(doc, stored, 750, stored * 2 / 3, 375, nullptr, true);
		if (QTest::currentTestFailed()) return;
		const Panels p(doc);
		QTRY_VERIFY(p.im->isMaximized() && p.im->width() >= p.im->screen()->availableGeometry().width() - 2);
		QTest::qWait(100);
		if (right)	VERIFY_PLACES(p.AllInside() && p.properties->width() == right);
		else		VERIFY_PLACES(p.AtFirst() && p.IsWanted());
	}

	void RunningWEDTests::onlyTheUsersLayoutIsStored_data()
	{
		QTest::addColumn<bool>("wide");						// the user's panels, made on a larger screen. Else there is no layout yet.
		QTest::addColumn<QString>("does");
		for (bool wide : { false, true })
			for (const char * does : { "nothing", "resizes the window", "resizes the window before a layout", "looks at the texture", "closes the library at once",
									 "closes the library", "moves the preview" })
				QTest::addRow("%s, %s", wide ? "wide" : "first start", does) << wide << does;
		for (const char * does : { "clicks while Qt has its copy", "drags the preview while Qt has its copy" })
			QTest::addRow("wide, %s", does) << true << does;
	}
	void RunningWEDTests::onlyTheUsersLayoutIsStored()						// not what the system makes of the panels when it maximizes the window
	{
		QFETCH(bool, wide);
		QFETCH(QString, does);
		GUI_SetPrefString("qt", "document_panels", "");
		SetDefaultWindow(0, 0);
		Doc doc = NewDoc();
		auto fills = [&] { const XWinQtImpl * im = ImplOf(doc.w); return im->isMaximized() && im->width() >= im->screen()->availableGeometry().width() - 2; };
		QTRY_VERIFY(fills());
		string layout;
		const int library = 600, properties = max(1000, ImplOf(doc.w)->width() - 700);		// together too wide for this screen
		if (wide)
		{
			// No window can be that large here, so the numbers in Qt's data are changed: for each side which one it is, and its width
			QByteArray state = ImplOf(doc.w)->saveState(XWinQtImpl::layout_version);
			auto numbers = [](quint32 side, quint32 width) { const quint32 two[] = { qToBigEndian(side), qToBigEndian(width) }; return QByteArray((const char *) two, sizeof(two)); };
			const Panels p(doc);
			const QByteArray left = numbers(0, p.library->width()), right = numbers(1, p.properties->width());
			QVERIFY(state.count(left) == 1 && state.count(right) == 1);
			state.replace(left, numbers(0, library)).replace(right, numbers(1, properties));
			layout = state.toBase64().toStdString();
		}
		CloseAll();
		GUI_SetPrefString("qt", "document_panels", layout.c_str());

		doc.name = NewPackage();
		gPackageMgr->Rescan();
		mStart->OpenPackage(doc.name);
		string package;
		WED_StartWindow::GetNthOpenDocument(0, doc.d, doc.w, package);
		// Qt keeps a copy of a layout that is too wide, until a timer runs out. Each layout puts the panels back to it (decision 476).
		struct NoTimer : QObject { bool eventFilter(QObject *, QEvent * e) override { return e->type() == QEvent::Timer; } } no_timer;
		QMainWindowLayout * qt = static_cast<QMainWindowLayout *>(ImplOf(doc.w)->layout());
		const bool keeps = does.endsWith("while Qt has its copy");
		if (keeps) qt->installEventFilter(&no_timer);
		if (does == "closes the library at once") Panels(doc).library->close();
		QTRY_VERIFY(fills());
		QTest::qWait(300);
		{
			const Panels p(doc);
			if (wide && p.library->isVisible()) VERIFY_PLACES(p.AllInside() && p.library->width() < library);
			if (does == "closes the library") p.library->close();
			if (does == "moves the preview")
			{
				QTRY_VERIFY(!qt->restoredState);				// Qt would crash: this call deletes what the copy points to. A drag doesn't go this way.
				p.im->addDockWidget(Qt::RightDockWidgetArea, p.preview);
			}
			if (keeps)
			{
				QVERIFY(qt->restoredState);
				const Mover user{ p };
				const QString before = p.Places();
				p.library->updateGeometry();					// a layout waits too, and the press does it
				for (QEvent::Type t : { QEvent::MouseButtonPress, QEvent::MouseButtonRelease }) user.Mouse(t, { 5, 5 }, ImplOf(mStart)->windowHandle());
				QVERIFY(qt->restoredState);						// not by a click in another window: the second one of a double click that opens the package can come this late
				user.Mouse(QEvent::MouseButtonPress, user.Title(p.preview));
				user.Mouse(QEvent::MouseButtonRelease, user.Title(p.preview));
				QVERIFY(!qt->restoredState);
				QCOMPARE(p.Places(), before);
				if (does.startsWith("drags"))
				{
					p.preview->setFloating(true);
					QCOMPARE(p.preview->windowHandle()->transientParent(), p.im->windowHandle());		// so a press in there counts for the document
					p.preview->setFloating(false);
					user.Move(p.preview, user.Spot(p.preview, p.properties, "right"));
					p.im->layout()->invalidate();
				}
			}
			if (does == "looks at the texture")							// on Linux its editor needs more height than the table, so the panel's least size grows
			{
				p.properties->findChild<QTabBar *>("mode")->setCurrentIndex(tab_Texture);
				QTRY_VERIFY(ranges::any_of(p.properties->findChildren<QWidget *>(), [](QWidget * w) { return dynamic_cast<WED_TextureEditor *>(w) && w->isVisible(); }));
			}
			if (does.startsWith("resizes the window"))
			{
				if (does.endsWith("before a layout")) p.im->layout()->invalidate();		// as anything in a panel does that wants another size
				doc.w->Resize(1000, 560);
				QTRY_VERIFY(!p.im->isMaximized() && p.im->QWidget::width() == 1000);
			}
			QTest::qWait(50);
		}
		CloseAll();
		const string stored = GUI_GetPrefString("qt", "document_panels", "");
		if (does == "nothing" || does.startsWith("resizes the window") || does == "looks at the texture" || does.startsWith("clicks"))
		{
			QCOMPARE(stored, layout);
			return;
		}
		QVERIFY(stored != layout);
		doc = NewDoc();
		QTRY_VERIFY(fills());
		const Panels p(doc);
		if (does == "moves the preview" || keeps)	VERIFY_PLACES(p.library->isVisible() && p.im->dockWidgetArea(p.preview) == Qt::RightDockWidgetArea);
		else								VERIFY_PLACES(!p.library->isVisible() && p.preview->isVisible());
	}

	void RunningWEDTests::userLayoutComesBack_data()
	{
		QTest::addColumn<QString>("panel");
		for (const char * p : { "library", "properties" }) QTest::newRow(p) << p;
	}
	void RunningWEDTests::userLayoutComesBack()								// in the same window as it was, also if it leaves little for the map or the tabs
	{
		QFETCH(QString, panel);
		GUI_SetPrefString("qt", "document_panels", "");
		SetDefaultWindow(1000, 560);
		Doc doc = NewDoc();
		QTest::qWait(300);
		{
			const Panels p(doc);
			p.im->resizeDocks({ panel == "library" ? p.library : p.properties }, { 550 }, Qt::Horizontal);
			QTest::qWait(100);
		}
		const QString made = Panels(doc).Places();
		QVERIFY2(Panels(doc).im->content->width() < 250, qPrintable(made));
		doc.d->Save();
		for (int n = 0; n < 2; ++n)
		{
			CloseAll();
			Open(doc);
			QTest::qWait(300);
			QCOMPARE(Panels(doc).Places(), made);
		}
	}

	void RunningWEDTests::bottomPanelComesBack()								// below the map, with its height, and its button in the strip where it was
	{
		NEED_SCREEN(1300, 750);
		GUI_SetPrefString("qt", "document_panels", "");
		SetDefaultWindow(1200, 700);
		Doc doc = NewDoc();
		QTest::qWait(300);
		auto button_at = [](const Panels& p) { return p.im->toolBarArea(static_cast<QToolBar *>(StripButtonOf(p.preview)->parentWidget())); };
		QString made;
		{
			const Panels p(doc);
			const Mover user{ p };
			user.Move(p.preview, user.Spot(p.preview, p.properties, "below"));
			QTRY_COMPARE(button_at(p), Qt::RightToolBarArea);
			user.Move(p.preview, QPoint(ContentRect(p.im).center().x(), ContentRect(p.im).bottom() - 4));
			VERIFY_PLACES(p.im->dockWidgetArea(p.preview) == Qt::BottomDockWidgetArea && p.preview->y() > ContentRect(p.im).bottom() && p.AllInside());
			p.im->resizeDocks({ p.preview }, { 170 }, Qt::Vertical);
			QTRY_COMPARE(p.preview->height(), 170);
			QTest::qWait(50);
			made = p.Places();
		}
		doc.d->Save();
		for (int n = 0; n < 2; ++n)
		{
			CloseAll();
			Open(doc);
			QTest::qWait(300);
			const Panels p(doc);
			QCOMPARE(p.Places(), made);
			QCOMPARE(button_at(p), Qt::RightToolBarArea);
		}
	}

	void RunningWEDTests::panelsStayInTheSession_data()
	{
		QTest::addColumn<int>("stored");					// 0: a new document
		QTest::newRow("new") << 0;
		QTest::newRow("stored, maximized inside of Show()") << 900;
	}
	void RunningWEDTests::panelsStayInTheSession()							// The window can get other sizes later. That is no reason to put the panels back where they were at the opening.
	{
		QFETCH(int, stored);
		const bool early = stored != 0;
		if (IBM && early) QSKIP("NOT TESTED: here QWindow::geometry() is what Windows says, so a made-up size reaches no widget, and the real one is no news for Qt then");
		GUI_SetPrefString("qt", "document_panels", "");
		auto fills = [](const Doc& doc) { const XWinQtImpl * im = ImplOf(doc.w); return im->isMaximized() && im->width() >= im->screen()->availableGeometry().width() - 2; };
		// Smaller than any screen: a Mac doesn't tell a window that fills its room anyway that it isn't maximized any more, as for AppKit it still is
		const auto back = qScopeGuard([width = kDefaultDocSize[2], height = kDefaultDocSize[3]] { kDefaultDocSize[2] = width; kDefaultDocSize[3] = height; });
		kDefaultDocSize[2] = 800;
		kDefaultDocSize[3] = 500;
		SetDefaultWindow(0, 0);
		Doc doc = NewDoc();
		QTRY_VERIFY(fills(doc));
		QTest::qWait(300);
		// As the Mac does it, and Windows may: the size comes before Show() returns
		struct Early : QObject {
			QSize	size;
			int		sent = 0;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				QWindow * w = qobject_cast<QWindow *>(o);
				if (e->type() != QEvent::Show || !w || !w->isTopLevel() || !w->windowStates().testFlag(Qt::WindowMaximized)) return false;
				++sent;
				QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(w, QRect(w->position(), size));
				return false;
			}
		} maximize;
		maximize.size = ImplOf(doc.w)->QWidget::size();
		if (stored)
		{
			doc.d->Save();
			const string file = doc.File();
			CloseAll();
			SetPrefs(file, { { "window/width", to_string(stored) }, { "window/height", "500" }, { "window/prop_split", "250" }, { "window/maximized", "1" } });
		}
		else CloseAll();
		GUI_SetPrefString("qt", "document_panels", "");
		SetDefaultWindow(0, 0);
		if (early) qApp->installEventFilter(&maximize);
		if (stored)	Open(doc);
		else		doc = NewDoc();
		qApp->removeEventFilter(&maximize);
		QCOMPARE(maximize.sent, early ? 1 : 0);
		QTRY_VERIFY(fills(doc));
		QTest::qWait(300);
		const Panels p(doc);
		VERIFY_PLACES(p.AtFirst());
		p.library->close();
		QTest::qWait(50);
		if (early)											// the Mac and Windows tell another size before they say that the window isn't maximized any more
		{
			QWindow * w = p.im->windowHandle();
			QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(w, QRect(w->position(), maximize.size - QSize(300, 200)));
			QVERIFY(p.im->isMaximized() && !p.library->isVisible());
			QTest::qWait(50);
			QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(w, QRect(w->position(), maximize.size));		// the truth: a system says nothing if a normal window is as large
		}
		// The widget has the state that was asked for. A Mac takes a while to get there, and tells the window at the end. It can't be asked for the next one before.
		struct Told : QObject {
			Qt::WindowStates	now;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() == QEvent::WindowStateChange && e->spontaneous()) now = static_cast<QWindow *>(o)->windowStates();
				return false;
			}
		} told;
		told.now = p.im->windowHandle()->windowStates();
		p.im->windowHandle()->installEventFilter(&told);
		auto is = [&](Qt::WindowStates s) { return !APL || told.now == s; };
		p.im->showFullScreen();
		QTRY_VERIFY(p.im->isFullScreen() && is(Qt::WindowFullScreen));
		QTest::qWait(300);
		QVERIFY(!p.library->isVisible());
		if (APL)											// this only leaves the full screen: the system gives back the window as it was, maximized
		{
			p.im->showNormal();
			QTRY_VERIFY(!p.im->isFullScreen() && !is(Qt::WindowFullScreen));
			QTest::qWait(300);
			QVERIFY(!p.library->isVisible());
		}
		p.im->showNormal();
		QTRY_VERIFY(!p.im->isMaximized() && !p.im->isFullScreen() && is(Qt::WindowNoState));
		QTest::qWait(300);
		QVERIFY(!p.library->isVisible());
		p.im->showMaximized();
		QTRY_VERIFY(fills(doc) && is(Qt::WindowMaximized));
		QTest::qWait(300);
		QVERIFY(!p.library->isVisible());
	}

	void RunningWEDTests::wideLayoutMaximizedLate()							// The panels need more width than the stored window has. It fills the screen even so.
	{
		NEED_SCREEN(1750, 800);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		OpenStored(doc, 1740, 750, 1160, 375);
		if (QTest::currentTestFailed()) return;
		{
			const Panels p(doc);
			p.im->splitDockWidget(p.tree, p.properties, Qt::Horizontal);
			p.im->splitDockWidget(p.library, p.preview, Qt::Horizontal);
			p.im->resizeDocks({ p.library, p.preview, p.tree, p.properties }, { 150, 150, 300, 350 }, Qt::Horizontal);
			QTest::qWait(100);
		}
		OpenStored(doc, 300, 750, 200, 375, nullptr, true);
		if (QTest::currentTestFailed()) return;
		const Panels p(doc);
		const auto sizes = [&] { return QString("the window is %1 wide, for the system %2, the screen %3. ").arg(p.im->width()).arg(p.im->windowHandle()->width()).arg(p.im->screen()->availableGeometry().width()) + p.Places(); };
		QTRY_VERIFY2(p.im->isMaximized() && p.im->width() >= p.im->screen()->availableGeometry().width() - 2, qPrintable(sizes()));
		QTest::qWait(100);
		VERIFY_PLACES(p.AllInside());						// Qt gives back the widths only if this took less than 150 ms
	}

	void RunningWEDTests::maximizedBeforeQtKnows()							// Windows maximizes the window inside of Show(), but Qt gives it the new size only from the event loop. Until then nothing may resize it.
	{
		if (IBM) QSKIP("NOT TESTED: a made-up size reaches no widget here. The real one does it, see wideLayoutMaximizedLate");
		if (APL) QSKIP("NOT TESTED: AppKit gives the window its real size inside of Show(), after the made-up one, and Qt's widget has it at once");
		NEED_SCREEN(1750, 800);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		doc.d->Save();
		const string file = doc.File();
		CloseAll();
		SetPrefs(file, { { "window/x_loc", "20" }, { "window/y_loc", APL ? "790" : "20" }, { "window/width", "300" }, { "window/height", "750" }, { "window/maximized", "1" } });
		struct Queued : QObject {
			QSize	size;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				QWindow * w = qobject_cast<QWindow *>(o);
				if (e->type() != QEvent::Show || !w || !w->isTopLevel() || !w->windowStates().testFlag(Qt::WindowMaximized)) return false;
				size = w->screen()->availableSize() - QSize(10, 50);
				QWindowSystemInterface::handleGeometryChange(w, QRect(w->position(), size));
				return false;
			}
		} queued;
		qApp->installEventFilter(&queued);
		mStart->OpenPackage(doc.name);						// not Open, which waits for the system
		qApp->removeEventFilter(&queued);
		QVERIFY(!queued.size.isEmpty());
		string package;
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		WED_StartWindow::GetNthOpenDocument(0, doc.d, doc.w, package);
		const Panels p(doc);
		QCOMPARE(p.im->QWidget::size(), queued.size);
		QCOMPARE(p.im->windowHandle()->size(), queued.size);
		QVERIFY(p.im->isMaximized());
		VERIFY_PLACES(p.AllInside());
		Front(doc);
	}

	void RunningWEDTests::droppedBesideAnother_data()
	{
		QTest::addColumn<int>("width");
		QTest::addColumn<QString>("panel");
		QTest::addColumn<QString>("target");
		QTest::addColumn<QString>("edge");
		auto row = [&](int width, const char * panel, const char * target, const char * edge) { QTest::addRow("%s, %s of %s, %d", panel, edge, target, width) << width << panel << target << edge; };
		row(1750, "properties", "hierarchy", "right");
		row(1750, "properties", "library", "left");
		row(1750, "hierarchy", "properties", "left");
		row(1050, "properties", "hierarchy", "left");
	}
	void RunningWEDTests::droppedBesideAnother()								// the properties get what they need, and the map pays. When a panel leaves, all is Qt's.
	{
		QFETCH(int, width);
		QFETCH(QString, panel);
		QFETCH(QString, target);
		QFETCH(QString, edge);
		NEED_SCREEN(1750, 800);
		GUI_SetPrefString("qt", "document_panels", "");
		SetDefaultWindow(width, 700);
		Doc doc = NewDoc();
		const Panels p(doc);
		const Mover user{ p };
		QTRY_VERIFY2(p.AtFirst(), qPrintable(p.Places()));
		QDockWidget * dock = p.im->findChild<QDockWidget *>(panel), * other = p.im->findChild<QDockWidget *>(target);
		const int all = p.im->width(), before = other->width(), map = p.im->content->width();
		if (QGuiApplication::platformName() == "xcb")	user.Drag(user.Title(dock), user.Spot(dock, other, edge));
		else											user.Move(dock, user.Spot(dock, other, edge));		// elsewhere the system moves the panel
		VERIFY_PLACES(p.AllInside() && (edge == "left" ? AreBeside(dock, other) : AreBeside(other, dock)) && p.im->width() == all);
		if (width == 1750) VERIFY_PLACES(p.properties->width() >= p.Wanted() && p.TabsInView() && other->width() >= before - 1 && p.im->content->width() < map);

		const int left = p.im->content->width();
		for (int n = 0; n < 2; ++n)							// not less for the map each time
		{
			user.PressButton(dock);
			VERIFY_PLACES(dock->isFloating() && dock->isVisible() && other->isVisible() && p.im->width() == all);
			user.PressButton(dock);
			VERIFY_PLACES(p.AllInside() && p.im->width() == all && abs(p.im->content->width() - left) <= 1);
		}
		dock->close();
		QTest::qWait(50);
		VERIFY_PLACES(!dock->isVisible() && p.im->width() == all && p.im->rect().contains(other->geometry()));
		dock->show();
		QTest::qWait(50);
		VERIFY_PLACES(p.AllInside());
	}

	void RunningWEDTests::closedInADrag_data()
	{
		QTest::addColumn<QString>("restore");
		QTest::newRow("close") << "";
		for (const char * how : { "Restore Frames", "stored layout" }) QTest::addRow("%s, close", how) << how;
	}
	void RunningWEDTests::closedInADrag()									// a command can come while the user drags a panel, and Qt can miss the end of a drag
	{
		QFETCH(QString, restore);
		if (QGuiApplication::platformName().startsWith("wayland")) QSKIP("a drag is a loop there, and a close waits for its end");
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		QPointer<XWinQtImpl> window;
		{
			const Panels p(doc);
			const Mover user{ p };
			window = p.im;
			QTRY_VERIFY2(p.AtFirst(), qPrintable(p.Places()));
			const string layout = doc.w->GetPanelLayout();
			user.PressButton(p.preview);
			QTRY_VERIFY(p.preview->isFloating());
			user.Hold(p.preview, p.library->geometry().center());
			if (QTest::currentTestFailed()) return;
			if (!restore.isEmpty())
			{
				if (restore == "stored layout")	QVERIFY(doc.w->SetPanelLayout(layout));
				else							doc.w->DispatchHandleCommand(wed_RestorePanes);
				QTRY_VERIFY2(p.AtFirst(), qPrintable(p.Places()));
			}
		}
		doc.d->Save();
		CloseAll();
		QTRY_VERIFY(!window);								// Qt's window goes later than WED's
		Open(doc);
		const Panels p(doc);
		QTRY_VERIFY2(!restore.isEmpty() ? p.AtFirst() : p.preview->isFloating() && p.preview->isVisible() && p.library->height() > p.im->content->height() * 9 / 10, qPrintable(p.Places()));
		doc.w->DispatchHandleCommand(wed_RestorePanes);
		QTRY_VERIFY2(p.AtFirst(), qPrintable(p.Places()));
	}

	void RunningWEDTests::dragEndsBesideTheTitle()							// the Mac holds a window back at the edges of the screen, so the button can go up below or above the title. Qt doesn't hear of that.
	{
#if !APL
		QSKIP("only the Mac");
#endif
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		const Panels p(doc);
		const Mover user{ p };
		QTRY_VERIFY2(p.AtFirst(), qPrintable(p.Places()));
		user.PressButton(p.preview);
		QTRY_VERIFY(p.preview->isFloating());
		user.Hold(p.preview, p.library->geometry().center());
		if (QTest::currentTestFailed()) return;
		QWindowSystemInterface::handleNativeEvent(p.preview->windowHandle(), "NSEvent", nullptr, nullptr);		// any event, and no button is down
		QTRY_VERIFY2(!p.preview->isFloating(), qPrintable(p.Places()));
		user.Settle();
		VERIFY_PLACES(p.im->tabifiedDockWidgets(p.library).contains(p.preview));		// where it was dropped
	}

	void RunningWEDTests::dockedIntoTabs_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "double click", "button", "drop", "stored layout", "Restore Frames" }) QTest::newRow(how) << how;
	}
	void RunningWEDTests::dockedIntoTabs()									// a panel that the user docks is in front of the others, a layout has its own one in front
	{
		QFETCH(QString, how);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		const Panels p(doc);
		const Mover user{ p };
		auto in_front = [&](QDockWidget * dock) { return dock->widget()->isVisible() && p.im->tabifiedDockWidgets(p.tree).contains(p.properties) && !(dock == p.tree ? p.properties : p.tree)->widget()->isVisible(); };
		p.im->tabifyDockWidget(p.tree, p.properties);
		p.tree->raise();
		QTRY_VERIFY(in_front(p.tree));
		const string layout = doc.w->GetPanelLayout();
		p.im->first_layout = p.im->saveState(XWinQtImpl::layout_version);
		p.properties->raise();
		QTRY_VERIFY(in_front(p.properties));

		if (how == "button")	user.PressButton(p.properties);
		else					user.DoubleClick(p.properties);
		QTRY_VERIFY(p.properties->isFloating() && p.tree->widget()->isVisible());
		const bool restored = how == "stored layout" || how == "Restore Frames";
		if (how == "button")				user.PressButton(p.properties);
		else if (how == "double click")		user.DoubleClick(p.properties);
		else if (how == "drop")				user.Move(p.properties, p.tree->geometry().center());
		else if (how == "stored layout")	QVERIFY(doc.w->SetPanelLayout(layout));
		else								doc.w->DispatchHandleCommand(wed_RestorePanes);
		QTRY_VERIFY(!p.properties->isFloating() && in_front(restored ? p.tree : p.properties));
		QTest::qWait(50);									// nothing that comes later changes it
		QVERIFY(in_front(restored ? p.tree : p.properties));
	}

	void RunningWEDTests::lowWindowKeepsItsHeight_data()
	{
		QTest::addColumn<int>("height");
		for (int h : { 400, 500 }) QTest::addRow("%d", h) << h;
	}
	void RunningWEDTests::lowWindowKeepsItsHeight()							// also if the panels in one column need more
	{
		QFETCH(int, height);
		SetDefaultWindow(1000, height);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		const Panels p(doc);
		auto same = [&] { doc.d->Save(); int h; doc.w->GetClientSize(nullptr, &h); return h == height && Attribute(ReadFile(doc.File()), "window/height") == to_string(height); };
		QTest::qWait(300);
		VERIFY_PLACES(p.AtFirst() && same());
		p.im->addDockWidget(Qt::RightDockWidgetArea, p.preview);
		QTest::qWait(100);
		VERIFY_PLACES(p.AllInside() && same());
		p.im->addDockWidget(Qt::RightDockWidgetArea, p.library);
		QTest::qWait(100);
		VERIFY_PLACES(same());								// for four Qt forgets the lines between them, and the last one ends 2 pixels too low
		CloseAll();
		Open(doc);
		QTest::qWait(300);
		const Panels again(doc);
		VERIFY_PLACES(again.im->size[1] + again.im->top_bar->height() == height);
	}

	void RunningWEDTests::coveredEditorSaves()								// a name that is typed when another tab covers the tree, as one step
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.CoverLibrary();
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

	void RunningWEDTests::panelMapPanel()									// the focus goes back and forth, and each drag is one step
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

	void RunningWEDTests::alertTakesTheFocus()								// a click in a panel ends an edit, that asks, and the focus is somewhere else after it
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

	void RunningWEDTests::tabRing_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "docked", "texture", "library hidden", "library covered", "properties float", "hierarchy floats", "library floats" }) QTest::newRow(how) << how;
	}
	void RunningWEDTests::tabRing()											// Tab and Shift+Tab go through all panels and the map, and are held up by none
	{
		QFETCH(QString, how);
		Doc doc = NewDoc();
		RUNWAYS(doc);
		doc.Select("09/27");
		Front(doc);
		Properties p(doc);
		Hierarchy tree(doc);
		Library lib(doc);
		QTRY_VERIFY(p.IsRight());
		XWinQtImpl * im = ImplOf(doc.w);
		if (how == "texture")			p.Mode(tab_Texture);
		if (how == "library hidden")	lib.dock->hide();
		if (how == "library covered")	tree.CoverLibrary();
		if (how.endsWith(" float") || how.endsWith(" floats"))
		{
			QDockWidget * dock = how.startsWith("prop") ? p.dock.data() : how.startsWith("hier") ? tree.dock : lib.dock;
			dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(dock));
			Front(doc);
		}
		QTest::qWait(100);
		const std::pair<const char *, QWidget *> all[] = { { "map", im->content }, { "library search", lib.field }, { "libraries", lib.packs }, { "library", lib.list }, { "hierarchy search", tree.search },
			{ "hierarchy", tree.list }, { "tabs", p.mode }, { "table", p.table } };
		// From one widget on, until Tab comes there again
		const auto ring = [&](QWidget * from, bool back)
		{
			QStringList names;
			from->setFocus();
			for (int n = 0; n < 30; ++n)
			{
				QWidget * now = from->window()->focusWidget();
				if (!now || (n && now == from)) break;
				QString name = now->metaObject()->className();
				for (auto& [known, widget] : all) if (now == widget) name = known;
				if (p.texture->isAncestorOf(now)) name = "texture";
				if (im->top_bar->isAncestorOf(now)) name = "options";
				if (p.mode->isAncestorOf(now)) name = "tabs";						// it has buttons to scroll if it is narrow
				if (qobject_cast<QTabBar *>(now) && now->parent() == im) name = "titles";
				if (names.isEmpty() || names.last() != name) names << name;			// the texture editor has several
				if (now != QApplication::focusWidget()) names << "without the keyboard";
				qt_handleKeyEvent(from->window()->windowHandle(), QEvent::KeyPress, back ? Qt::Key_Backtab : Qt::Key_Tab, back ? Qt::ShiftModifier : Qt::NoModifier, "\t");
			}
			if (names.size() > 1 && names.last() == names[0]) names.removeLast();	// or was in the middle of several
			return names;
		};
		const auto is_ring = [&](const QStringList& names, QWidget * from)
		{
			QCOMPARE(ring(from, false), names);
			QStringList backwards = names;
			std::reverse(backwards.begin() + 1, backwards.end());
			QCOMPARE(ring(from, true), backwards);
		};
		if (APL) QSKIP("The system's settings say what Tab goes to");
		QStringList names, floating;
		QWidget * float_from = nullptr;
		for (auto& [name, widget] : all)
			if (widget->isVisible() && widget->window() == im)	names << name;
			else if (widget->isVisible())
			{
				floating << name;
				if (!float_from) float_from = widget;
			}
		if (how == "texture") names << "texture";
		names << "options";																// of the current tool
		if (how == "library covered") names << "titles";							// Qt's, of the panels behind each other
		QCOMPARE(names.size() + floating.size(), how.startsWith("library ") && how != "library floats" ? 6 + (how == "library covered") : 9);
		QTRY_VERIFY(HasFocus(im) || AskForFocus(im));
		is_ring(names, im->content);
		if (!float_from || QTest::currentTestFailed()) return;
		QTRY_VERIFY(HasFocus(float_from->window()) || AskForFocus(float_from->window()));
		is_ring(floating, float_from);
	}

	void RunningWEDTests::escapeGoesToTheMap_data()
	{
		QTest::addColumn<QString>("from");
		QTest::addColumn<bool>("floating");
		for (const char * from : { "library", "library search", "libraries", "preview", "hierarchy", "hierarchy search", "table", "tabs", "texture", "texture option",
								   "open libraries", "open name", "open sign in the hierarchy", "open number", "open list", "changed list", "open set", "open sign", "open texture option" })
			QTest::newRow(from) << from << false;
		for (const char * from : { "library", "hierarchy search", "table", "open libraries", "open name", "open sign in the hierarchy", "open number", "open list", "open set", "open sign" })
			QTest::newRow(qPrintable(QString("floating, ") + from)) << from << true;
	}
	void RunningWEDTests::escapeGoesToTheMap()								// from each panel. With something open or typed the first one only drops that.
	{
		NEED_POPUPS();
		QFETCH(QString, from);
		QFETCH(bool, floating);
		SetDefaultWindow(1400, 900);
		Doc doc;
		SETS(doc);
		const string sign = "{@L}A";
		SelectThings(doc, { from == "open number" ? "09/27" : from == "open set" ? "Zone" : sign.c_str() });
		Front(doc);
		Library lib(doc);
		Preview preview(doc);
		Hierarchy tree(doc);
		Properties p(doc);
		const EditorsIn<QTreeView> in = { tree.list };
		QTRY_VERIFY(p.IsRight());
		XWinQtImpl * im = ImplOf(doc.w);
		if (from.contains("texture")) p.Mode(tab_Texture);

		// A shape that isn't finished
		WED_MapPane * pane = doc.w->GetMapPane();
		ChooseTool(doc, "Taxiway");
		if (QTest::currentTestFailed()) return;
		const auto tool = [&] { return string(pane->GetNthTool(pane->GetCurrentTool())->GetToolName()); };
		const auto points = [&] { return dynamic_cast<IControlHandles *>(pane->GetNthTool(pane->GetCurrentTool()))->CountControlHandles(0) / 3; };
		int b[4];
		pane->GetMap()->GetBounds(b);
		for (int x : { 0, 80 }) QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, doc.At((b[0] + b[2]) / 2 + x, (b[1] + b[3]) / 2));
		QCOMPARE(points(), 2);

		QDockWidget * dock = from.contains("librar") ? lib.dock : from == "preview" ? preview.dock : from.contains("hierarchy") || from.endsWith("name") ? tree.dock : p.dock.data();
		if (floating)
		{
			dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(dock));
			dock->resize(400, 400);
			QTRY_VERIFY(IsActiveForAll(dock->windowHandle()) || AskForFocus(dock));
		}
		const auto window = [&] { return dock->window()->windowHandle(); };
		const auto focus = [&](QWidget * to)
		{
			to->setFocus();
			QTRY_VERIFY(QApplication::focusWidget() == to && HasFocus(dock->window()));
		};
		const auto key = [&](int k, const char * text = "", bool repeats = false)
		{
			QWidget * popup = QApplication::activePopupWidget();
			qt_handleKeyEvent(popup ? popup->windowHandle() : window(), QEvent::KeyPress, Qt::Key(k), Qt::NoModifier, text, repeats);
		};
		const int edit = APL ? Qt::Key_Return : Qt::Key_F2;
		QComboBox * snap = p.texture->findChild<QComboBox *>();
		if (from == "library")				focus(lib.list);
		if (from == "library search")		focus(lib.field);
		if (from.endsWith("libraries"))		focus(lib.packs);
		if (from == "preview")				focus(preview.view);
		if (from.startsWith("hierarchy"))	focus(from == "hierarchy" ? static_cast<QWidget *>(tree.list) : tree.search);
		if (from == "table")				focus(p.table);
		if (from == "tabs")					focus(p.mode);
		if (from == "texture")				focus(p.texture->findChild<QOpenGLWidget *>());
		if (from.endsWith("texture option"))
		{
			for (QToolButton * tool : p.texture->findChildren<QToolButton *>()) if (tool->text() == "Vertex Tool") tool->click();
			focus(snap);
		}
		if (QTest::currentTestFailed()) return;

		const bool open = from.contains("open") || from == "changed list", search = from.endsWith("search");
		const string before = doc.Content();
		const QString words = from == "library search" ? "obj" : "Han";
		if (search) for (QChar c : words) key(c.toUpper().unicode(), QByteArray(1, c.toLatin1()).constData());
		if (search) QCOMPARE(static_cast<QLineEdit *>(QApplication::focusWidget())->text(), words);
		KeepPopup keep;
		const auto has_popup = [&] { return QApplication::activePopupWidget() != nullptr; };
		QCOMPARE(NewSteps(doc, [&]
		{
			if (from == "open libraries" || from == "open texture option")
			{
				static_cast<QComboBox *>(QApplication::focusWidget())->showPopup();
				QVERIFY(PopupStays(has_popup));
				key(Qt::Key_Down);
			}
			if (from == "open name" || from == "open sign in the hierarchy")
			{
				tree.list->setCurrentIndex(tree.Row(from == "open name" ? "Hangar" : sign));
				tree.list->setFocus();
				QVERIFY(in.HasFocus());
				if (from == "open name")	key(edit);
				else						QVERIFY(in.Pops([&] { key(edit); }));
				if (from == "open name")	{ QVERIFY(tree.Editor()); key(Qt::Key_X, "x"); QCOMPARE(tree.Editor()->text(), QString("x")); }
				else						{ in.TypeSign("7"); QCOMPARE(in.Sign()->GetCode(), string("{@L}A7")); }
			}
			if (from == "open number")	QVERIFY(p.Type("09/27", "Width", "33"));
			if (from.endsWith(" list"))
			{
				QVERIFY(p.Lists([&] { p.Click(sign.c_str(), "Size"); }));
				key(p.Box()->currentIndex() ? Qt::Key_Up : Qt::Key_Down);
				if (from == "changed list")						// the box alone, with another value
				{
					keep.Stop();
					key(Qt::Key_Escape);
					QTRY_VERIFY(!has_popup() && !p.Box());
					p.table->setCurrentIndex(p.Find(sign.c_str(), "Size"));
					QVERIFY(p.HasFocus());
					p.table->edit(p.table->currentIndex());
					QVERIFY(p.Box() && !has_popup());
					key(p.Box()->currentIndex() ? Qt::Key_Up : Qt::Key_Down);
					QVERIFY(p.Box()->property("first").toInt() != p.Box()->currentIndex());
				}
			}
			if (from == "open set")
			{
				QVERIFY(p.Pops([&] { p.Click("Zone", "Exclusions"); }));
				key(Qt::Key_Space, " ");
				QVERIFY(p.Ticked() != QStringList("Objects"));
			}
			if (from == "open sign")
			{
				QVERIFY(p.Pops([&] { p.Click(sign.c_str(), "Name"); }));
				p.TypeSign("7");
				QCOMPARE(p.Sign()->GetCode(), string("{@L}A7"));
			}
			if (QTest::currentTestFailed()) return;
			keep.Stop();										// Qt closes a list as KeepPopup must not let the system do it
			if (open || search)
			{
				key(Qt::Key_Escape, "\x1b");
				QTRY_VERIFY(!has_popup() && !WED_GetCellEditor(tree.list) && !WED_GetCellEditor(p.table));
				QTRY_VERIFY(HasFocus(dock->window()));
				key(Qt::Key_Escape, "\x1b", true);				// still held
				QVERIFY2(dock->isAncestorOf(QApplication::focusWidget()), qPrintable(WhatIsOpen()));
				if (search) QCOMPARE(static_cast<QLineEdit *>(QApplication::focusWidget())->text(), QString());
				QCOMPARE(points(), 2);
			}
			QTRY_VERIFY(IsActiveForAll(window()));
			TellTimeOnX11();
			key(Qt::Key_Escape, "\x1b");
			QTRY_VERIFY2(QApplication::focusWidget() == im->content && IsActiveForAll(im->windowHandle()), qPrintable(WhatIsOpen()));
		}), open && from.endsWith("name") ? QStringList("Change Selection") : QStringList());
		if (QTest::currentTestFailed()) return;
		QVERIFY(doc.w->IsFocused());
		if (from != "open name") QVERIFY(doc.Content() == before);
		QVERIFY(doc.Find("Hangar") && doc.Find(sign));
		QCOMPARE(CellOf(doc.Find("09/27"), "Width").val.double_val, 45.0);

		// The points are for the next one, but not while it is held
		QCOMPARE(tool(), string("Taxiway"));
		QCOMPARE(points(), 2);
		qt_handleKeyEvent(doc.Window(), QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier, "\x1b", true);
		QCOMPARE(points(), 2);
		doc.Key(Qt::Key_Escape);
		QCOMPARE(points(), 0);
		doc.Type("r");
		QCOMPARE(tool(), string("Runway"));
	}

	void RunningWEDTests::heldReturnGoesToTheMap_data()
	{
		QTest::addColumn<int>("key");
		QTest::newRow("Return") << int(Qt::Key_Return);
		QTest::newRow("Enter") << int(Qt::Key_Enter);
	}
	void RunningWEDTests::heldReturnGoesToTheMap()							// from an option of the tool, with a shape that isn't finished
	{
		QFETCH(int, key);
		SetDefaultWindow(1400, 800);
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		ChooseTool(doc, "Taxiway");
		if (QTest::currentTestFailed()) return;
		WED_MapPane * pane = doc.w->GetMapPane();
		const auto points = [&] { return dynamic_cast<IControlHandles *>(pane->GetNthTool(pane->GetCurrentTool()))->CountControlHandles(0) / 3; };
		const QPoint c = ContentRect(ImplOf(doc.w)).center();
		for (QPoint p : { c, c + QPoint(80, 0), c + QPoint(80, 60) }) QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, p);
		QCOMPARE(points(), 3);
		EditOption(doc, "Heading");
		if (QTest::currentTestFailed()) return;
		doc.Type("42");
		const string before = doc.Content();
		const auto press = [&](bool repeats) { qt_handleKeyEvent(doc.Window(), QEvent::KeyPress, Qt::Key(key), Qt::NoModifier, "\r", repeats); };
		press(false);
		QCOMPARE(OptionOf(doc, "Heading").double_val, 42.0);
		QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());
		for (int n = 0; n < 3; ++n) press(true);
		QCOMPARE(points(), 3);
		QVERIFY(doc.Content() == before);
		QTest::keyRelease(doc.Window(), Qt::Key(key));
		doc.Key(key);
		QCOMPARE(points(), 0);
		QVERIFY(doc.Content() != before);
	}

	// The clicks of the MCP server
	void RunningWEDTests::mousePanel()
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

	void RunningWEDTests::mousePanelRefusesMenuButtons()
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

	// An agent's click or key in a cell opens a text field, but no popup and no dialog: on the Mac the list of a box runs an event loop inside the click
	void RunningWEDTests::syntheticClickOpensNoPopup()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}B", "point.latitude": 42.001, "point.longitude": -71.001}},
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Closed", "excluzions.exclusion": ["Facades"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.02}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]}])"), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		Properties p(doc);
		Front(doc);
		const auto click = [&](const QModelIndex& at) { const QPoint q = p.At(at); return doc.w->MousePanel({ { q.x(), q.y() } }, 0, 0); };
		const auto key = [&](int code, int vk) { return doc.w->KeyPanel(code, vk, 0); };
		const auto show = [&](const set<int>& ids)
		{
			WED_Archive * archive = doc.d->GetArchive();
			archive->StartCommand("Select");
			WED_GetSelect(doc.d)->Clear();
			for (int id : ids) WED_GetSelect(doc.d)->Insert(archive->Fetch(id));
			archive->CommitCommand();
			QTRY_VERIFY(p.IsRight());
			QVERIFY(p.LayOut());
		};
		const auto id = [&](const char * name) { return doc.Find(name)->GetID(); };

		map<string, int> tried;
		bool asks = false;
		const auto on_file = p.table->on_file;
		p.table->on_file = [&](const QModelIndex&, bool) { asks = true; };
		for (int thing : { id("09/27"), id("Lane"), id("{@L}B"), id("Closed"), id("Hill"), doc.Find("Lined")->GetNthChild(0)->GetNthChild(0)->GetID() })
		{
			show({ thing });
			if (QTest::currentTestFailed()) return;
			for (int row = 0; row < p.model->rowCount(); ++row)
			{
				const QModelIndex at = p.model->index(row, 0);
				WED_PropertyCell cell;
				if (!p.model->GetCell(at, cell) || !cell.can_edit || at.data(Qt::CheckStateRole).isValid()) continue;
				const int kind = cell.info.prop_kind;
				if (kind == prop_String || kind == prop_Int || kind == prop_Double) continue;
				const QByteArray what = p.model->GetName(row).c_str();
				++tried[kind == prop_FilePath ? "file" : kind == prop_TaxiSign ? "sign" : kind == prop_EnumSet ? (cell.info.domain == LinearFeature ? "line" : "set") : kind == prop_RoadType ? "road" : "choice"];
				const QStringList made = NewSteps(doc, [&]
				{
					QVERIFY2(click(at), what);
					QVERIFY2(!QApplication::activePopupWidget() && !WED_GetCellEditor(p.table), what);
					QCOMPARE(p.table->currentIndex(), at);
					QVERIFY(p.table->hasFocus());
					for (auto k : { make_pair(0, GUI_VK_F2), make_pair(int(GUI_KEY_RETURN), GUI_VK_RETURN), make_pair(int('a'), GUI_VK_A), make_pair(int(' '), GUI_VK_SPACE) })
					{
						const int used = key(k.first, k.second);
						QVERIFY2(used != xwin_key_refused, what);
						QVERIFY2(used != xwin_key_used || k.second == GUI_VK_SPACE, what);
						QVERIFY2(!QApplication::activePopupWidget() && !WED_GetCellEditor(p.table), what);
						QVERIFY2(p.table->currentIndex() == at, what);		// the next letter would open the field of another property
					}
					QTest::qWait(10);
				});
				QVERIFY2(made.isEmpty() && !QApplication::activePopupWidget() && !WED_GetCellEditor(p.table) && !asks, what);
			}
		}
		for (const char * kind : { "file", "sign", "line", "set", "road", "choice" }) QVERIFY2(tried[kind], kind);

		// Text and numbers have a field, and a box is just clicked
		show({ id("09/27") });
		QVERIFY(click(p.Find("09/27", "Width")));
		QVERIFY(p.Field() && p.Field()->hasFocus());
		QCOMPARE(NewSteps(doc, [&]
		{
			p.Field()->selectAll();
			key('3', '3');
			key('3', '3');
			key(GUI_KEY_RETURN, GUI_VK_RETURN);
			QTRY_VERIFY(!p.Field());
		}), QStringList("Change Width"));
		QCOMPARE(CellOf(doc.Find("09/27"), "Width").val.double_val, 33.0);
		p.table->setCurrentIndex(p.Find("09/27", "Width"));
		key(APL ? GUI_KEY_RETURN : 0, APL ? GUI_VK_RETURN : GUI_VK_F2);
		QVERIFY(p.Field());
		key(GUI_KEY_ESCAPE, GUI_VK_ESCAPE);
		QTRY_VERIFY(!p.Field());
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(click(p.Find("09/27", "Hidden"))); }), QStringList("Change Hidden"));
		QVERIFY(IsSet(doc.Find("09/27"), "Hidden"));

		// Tab goes on from a text to the next cell, which can be one with a list
		for (int row = 1; row < p.model->rowCount(); ++row)
		{
			const QModelIndex at = p.model->index(row, 0), before = p.model->index(row - 1, 0);
			WED_PropertyCell cell, text;
			if (!p.model->GetCell(at, cell) || !p.model->GetCell(before, text) || !cell.can_edit || cell.info.prop_kind != prop_Enum || !text.can_edit || text.info.prop_kind != prop_Double) continue;
			QVERIFY(click(before));
			QVERIFY(p.Field());
			key(GUI_KEY_TAB, GUI_VK_TAB);
			QTRY_VERIFY(!p.Field());
			QVERIFY(!QApplication::activePopupWidget() && !WED_GetCellEditor(p.table));
			++tried["Tab"];
		}
		QVERIFY(tried["Tab"]);

		// The same for a sign in the hierarchy, with a name in the row before it
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Group", "props": {"hierarchy.name": "Before"}},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@Y}C", "point.latitude": 42.002, "point.longitude": -71.001}}])"), string());
		Hierarchy tree(doc);
		QTRY_VERIFY(tree.model->HasRow(id("{@Y}C")));
		const int edit = APL ? GUI_VK_RETURN : GUI_VK_F2, edit_key = APL ? GUI_KEY_RETURN : 0;
		const auto click_row = [&](int thing)
		{
			const QModelIndex row = tree.model->Find(thing);
			tree.list->scrollTo(row);
			const QPoint q = tree.list->viewport()->mapTo(ImplOf(doc.w), Uncovered(tree.list, tree.list->visualRect(row)).center());
			return doc.w->MousePanel({ { q.x(), q.y() } }, 0, 0);
		};
		const auto closed = [&] { return !QApplication::activePopupWidget() && !WED_GetCellEditor(tree.list); };
		const int sign = id("{@Y}C"), group = id("Before");
		QVERIFY(click_row(sign));
		for (int n = 0; n < 2; ++n)
		{
			QCOMPARE(key(edit_key, edit), int(xwin_key_unused));
			QVERIFY(closed());
		}
		QVERIFY(click_row(sign) && click_row(sign));
		QTest::qWait(QApplication::doubleClickInterval() + 50);
		QVERIFY(closed());
		QVERIFY(click_row(group));
		key(edit_key, edit);
		QVERIFY(tree.Editor());								// a name has a field
		key('x', 'X');
		key(GUI_KEY_TAB, GUI_VK_TAB);
		QTRY_VERIFY(closed());
		QVERIFY(doc.Find("x") && doc.Find("{@Y}C"));

		// One that can't be read is a text, as in the table
		WED_WriteProperty({ doc.Find("{@Y}C") }, "Name", ValueFor(doc.Find("{@Y}C"), "Name", "no sign"));
		tree.list->setCurrentIndex(tree.model->Find(sign));
		key(edit_key, edit);
		QVERIFY(tree.Editor());
		key(GUI_KEY_ESCAPE, GUI_VK_ESCAPE);
		QTRY_VERIFY(closed());

		// No row at all, as in an empty document
		tree.list->setCurrentIndex(QModelIndex());
		tree.list->setFocus();
		QCOMPARE(key(0, GUI_VK_F2), int(xwin_key_unused));
		QVERIFY(closed());

		// A person's click after all that opens the list as ever
		show({ id("09/27") });
		QVERIFY(p.Lists([&] { p.Click("09/27", "Surface"); }));
		p.ListKey(Qt::Key_Escape);
		p.table->on_file = on_file;
	}

	// The keys of the MCP server
	void RunningWEDTests::keyPanel()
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
		QCOMPARE(key(GUI_KEY_TAB, GUI_VK_TAB), int(xwin_key_no_panel));		// the tool asks WED first
		QVERIFY(im->focusWidget() == im->content && !doc.w->LeaveContent(GUI_VK_TAB, gui_ControlFlag) && !doc.w->LeaveContent(GUI_VK_M, 0));
		QVERIFY(doc.w->LeaveContent(GUI_VK_TAB, 0));
		QVERIFY(im->focusWidget() != im->content);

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

	void RunningWEDTests::keyPanelBehindAnother()							// Qt runs the shortcuts of the window that is active, whatever widget gets the key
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

	void RunningWEDTests::mousePanelDrags()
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

	void RunningWEDTests::mousePanelEndsEachEdit()							// as the MCP server types into an option, and clicks elsewhere then
	{
		Doc doc = NewDoc();
		FILL(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		XWinQtImpl * im = ImplOf(doc.w);
		ChooseTool(doc, "Roads");
		QTRY_VERIFY(!FindOption(doc, "Name").isNull());
		for (const char * next : { "Q", "QZ" })
		{
			const QPoint field = FindOption(doc, "Name");
			QVERIFY(doc.w->MousePanel({ { field.x(), field.y() } }, 0, 0));
			QVERIFY(ControlOf(doc, "Name")->hasFocus());
			if (!next[1]) QCOMPARE(doc.w->KeyPanel(GUI_KEY_BACK, GUI_VK_BACK, gui_DownFlag), int(xwin_key_used));		// the N that it has at first
			QCOMPARE(doc.w->KeyPanel(next[strlen(next) - 1], next[strlen(next) - 1], gui_DownFlag), int(xwin_key_used));
			QVERIFY(OptionOf(doc, "Name").string_val != next);		// still being typed
			const QPoint row = lib.list->viewport()->mapTo(im, lib.Cell("Library").center());
			QVERIFY(doc.w->MousePanel({ { row.x(), row.y() } }, 0, 0));
			QCOMPARE(OptionOf(doc, "Name").string_val, string(next));
			QVERIFY(lib.list->hasFocus());
		}
	}

	void RunningWEDTests::stripLeavesKeysToMap_data()
	{
		QTest::addColumn<QString>("place");
		QTest::addColumn<QString>("focus");
		for (const char * place : { "left", "right", "floating" })
			for (const char * focus : { "map", "list", "search" })
				QTest::addRow("%s, %s", place, focus) << place << focus;
	}
	void RunningWEDTests::stripLeavesKeysToMap()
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

	void RunningWEDTests::closeWithPanelFocused_data()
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
	void RunningWEDTests::closeWithPanelFocused()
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

	void RunningWEDTests::libraryLayoutIsPerUser()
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

		// Restoring brings everything back
		const QDockWidget * properties = Properties(doc).dock;
		const int right = properties->width(), left = second.dock->width();
		for (const char * where : { "closed", "floating", "right" })
		{
			second.Place(where);
			doc.w->DispatchHandleCommand(wed_RestorePanes);
			QVERIFY(second.dock->isVisible() && !second.dock->isFloating());
			QCOMPARE(second.Side(), Qt::LeftDockWidgetArea);
			QVERIFY2(second.dock->width() == left && properties->width() == right,
				qPrintable(QString("%1: library %2, properties %3 before; %4").arg(where).arg(left).arg(right).arg(Panels(doc).Places())));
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
	void RunningWEDTests::documentAppearsAtItsSize()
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

	void RunningWEDTests::libraryLayoutOfLargerWindow()
	{
		const int width = min(1500, QGuiApplication::primaryScreen()->availableGeometry().width() - 50);
		GUI_SetPrefString("qt", "document_panels", "");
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
		QDockWidget * right = Properties(doc).dock;
		const int spare = wide.dock->width() + ImplOf(doc.w)->content->width() - ImplOf(doc.w)->content->minimumWidth();		// with all that the map can give
		const int panel = min(600, spare + right->width() - 240);				// on a small screen the panels at the right give some too
		QVERIFY(panel > 300);
		ImplOf(doc.w)->resizeDocks({ wide.dock, right }, { panel, right->width() - max(0, panel - spare) }, Qt::Horizontal);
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
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		QVERIFY2(b[2] - b[0] >= 100, qPrintable(QString("the map is %1 wide").arg(b[2] - b[0])));
	}

	void RunningWEDTests::oldWindowPrefsStay_data()
	{
		QTest::addColumn<QString>("panel");
		QTest::addColumn<QStringList>("stored");			// x, y, width, height, and the splitters
		const QStringList usual({ "200", APL ? "700" : "150", "700", "500", "150", "450", "200", "133" }),
			large({ "40", APL ? "700" : "30", "9000", "5000", "4000", "5000", "2500", "1666" }), wide({ "40", APL ? "900" : "30", "1300", "800", "260", "867", "400", "266" });
		for (const char * p : { "left", "right", "bottom", "closed", "floating" })
		{
			QTest::addRow("%s", p) << p << usual;
			QTest::addRow("%s, wide", p) << p << wide;
			QTest::addRow("%s, larger than the screen", p) << p << large;
			QTest::addRow("%s, hardly any map and list", p) << p << QStringList({ "40", APL ? "900" : "30", "1310", "800", "860", "867", "400", "795" });
		}
		QTest::newRow("low") << "left" << QStringList({ "200", APL ? "700" : "150", "700", "400", "150", "450", "200", "133" });
	}
	void RunningWEDTests::oldWindowPrefsStay()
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

		// What the user does with the panels isn't for older versions
		WaitUntilOpened(doc);
		doc.w->ShowAllPanels();
		for (const char * where : { "closed", "back", "floating", "back", "right", "bottom", "back" })
		{
			if (!strcmp(where, "back"))	doc.w->ShowAllPanels();
			else						lib.Place(where);
			QTest::qWait(30);
			QCOMPARE(saved(), stored);
		}
		for (const char * id : { "library_preview", "hierarchy", "properties" })
		{
			QDockWidget * dock = ImplOf(doc.w)->findChild<QDockWidget *>(id);
			for (const char * how : { "closed", "floating", "moved", "wider" })
			{
				if (!strcmp(how, "closed"))		dock->close();
				if (!strcmp(how, "floating"))	dock->setFloating(true);
				if (!strcmp(how, "moved"))		ImplOf(doc.w)->addDockWidget(Qt::LeftDockWidgetArea, dock);
				if (!strcmp(how, "wider"))		ImplOf(doc.w)->resizeDocks({ dock }, { dock->width() + 30 }, Qt::Horizontal);		// as with its separator
				QTest::qWait(30);
				QCOMPARE(saved(), stored);
				doc.w->ShowAllPanels();
			}
		}
		if (stored[2] != "1300" && stored[2] != "700") return;

		// At another size the right side keeps its width, and what is above the preview and the properties gives way. Each pane still gets 100 pixels, unless it had less
		const int before = stored[2].toInt();
		for (int wide : { before == 700 ? 800 : min(1200, ImplOf(doc.w)->width() - 50), 520, before })			// a small screen has less room than 1300
		{
			if (wide > ImplOf(doc.w)->screen()->availableGeometry().width() - 50) continue;
			ImplOf(doc.w)->resize(wide, ImplOf(doc.w)->height());
			QVERIFY(SystemHasAnswered(doc, 300));
			wide = ImplOf(doc.w)->width();					// the panels can need more
			const QStringList now = saved();
			QCOMPARE(now[2], QString::number(wide));
			const int right = max(100, wide - (before - stored[5].toInt()));
			QCOMPARE(now[5].toInt(), right);
			QCOMPARE(now[4].toInt(), min(stored[4].toInt(), right - 100));
			for (int n : { 6, 7 }) QCOMPARE(now[n].toInt(), min(stored[n].toInt(), now[3].toInt() - 100));
		}
	}

	void RunningWEDTests::uselessSplittersAreReplaced_data()
	{
		QTest::addColumn<QStringList>("splits");
		QTest::newRow("none") << QStringList({ "-1", "-1", "-1", "-1" });
		QTest::newRow("outside") << QStringList({ "3000", "5000", "4000", "4000" });
	}
	void RunningWEDTests::uselessSplittersAreReplaced()						// by ones that leave 100 pixels for each pane of an older version
	{
		QFETCH(QStringList, splits);
		Doc doc = NewDoc();
		const string file = doc.File();
		for (int width : { 1000, 700 })
		{
			doc.d->Save();
			CloseAll();
			map<string, string> prefs = { { "window/width", to_string(width) }, { "window/height", "400" } };
			const char * keys[] = { "window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
			for (int n = 0; n < 4; ++n) prefs[keys[n]] = splits[n].toStdString();
			SetPrefs(file, prefs);
			Open(doc);
			QTest::qWait(100);
			doc.d->Save();
			int now[4];
			for (int n = 0; n < 4; ++n) now[n] = atoi(Attribute(ReadFile(file), keys[n]).c_str());
			const string all = to_string(now[0]) + " " + to_string(now[1]) + " " + to_string(now[2]) + " " + to_string(now[3]);
			QVERIFY2(now[0] >= 100 && now[1] - now[0] >= 100 && width - now[1] >= 100, all.c_str());
			for (int n : { 2, 3 }) QVERIFY2(now[n] >= 100 && 400 - now[n] >= 100, all.c_str());
		}
	}

	void RunningWEDTests::oldHierarchySplitterStays()						// that of older versions, between the hierarchy and the properties. It gives the height at first, and nothing here changes it.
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
		auto client = [&] { int h; doc.w->GetClientSize(nullptr, &h); return h; };
		const int height = im->QWidget::height(), other = height - client();		// that is the menu bar
		resize(780 + other);
		QCOMPARE(client(), 780);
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

	void RunningWEDTests::offscreenPositionIsReachable()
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

	void RunningWEDTests::savedSizeStays()						// however often it is opened and saved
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

	void RunningWEDTests::storedPlaceStays_data()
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
	void RunningWEDTests::storedPlaceStays()						// until the user moves or resizes the window
	{
		QFETCH(QStringList, place);
		QFETCH(int, maximized);
		const char * keys[] = { "window/x_loc", "window/y_loc", "window/width", "window/height",
								"window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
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
		string before;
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
			const QWidget * table = Properties(doc).table;
			QVERIFY2(table->isVisible() && table->width() >= 60 && table->height() >= 50, qPrintable(QString("the properties are %1x%2").arg(table->width()).arg(table->height())));
			if (place[5].toInt() > w)				// of no use, so replaced by what the panel gets, with 100 for the map
			{
				place[5] = QString::number(max(200, w - Panels(doc).Wanted()));
				place[4] = QString::number(min(w / 5, place[5].toInt() - 100));
				place[6] = QString::number(h / 2);
			}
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

		Open(doc);
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		WaitUntilOpened(doc);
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

	void RunningWEDTests::maximizedOnTheSecondScreen()			// with a file whose window covers both (KWin makes it smaller at once): there it is as much where it was as on the first one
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

	void RunningWEDTests::maximizedAtOnceIsStored()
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

	void RunningWEDTests::maximizedComesBack_data()
	{
		QTest::addColumn<int>("stored");			// width before the user maximizes it, 0: a new document, which opens so
		QTest::newRow("new document") << 0;
		QTest::newRow("by the user") << 700;
	}
	void RunningWEDTests::maximizedComesBack()
	{
		QFETCH(int, stored);
		SetDefaultWindow(stored, stored ? 400 : 0);
		GUI_SetPrefString("qt", "document_panels", "");
		Doc doc = NewDoc();
		FILL(doc);
		const string file = doc.File();
		auto fills = [&]
		{
			XWinQtImpl * im = ImplOf(doc.w);
			return im->isMaximized() && im->width() >= im->screen()->availableGeometry().width() - 2 && im->size[0] == im->content->width();
		};
		auto where = [&]								// failed for a new document on the Mac of CI, see fullScreenComesBackMaximized
		{
			const XWinQtImpl * im = ImplOf(doc.w);
			QString all;
			QDebug(&all) << "maximized" << im->isMaximized() << "states" << im->windowState() << im->windowHandle()->windowStates() << "exposed" << im->windowHandle()->isExposed() << "geometry" << im->geometry()
				<< "frame" << im->frameGeometry() << "normal" << im->normalGeometry() << "size" << im->size[0] << im->size[1] << "content" << im->content->size()
				<< "available" << im->screen()->availableGeometry() << "of" << im->screen()->geometry();
			return all.toUtf8();
		};
		auto right = [&] { return Properties(doc).dock->width(); };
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
			QTRY_VERIFY(!static_cast<QMainWindowLayout *>(ImplOf(doc.w)->layout())->restoredState);		// Qt can lay out the panels again until then
		};
		QVERIFY(QTest::qWaitForWindowExposed(doc.Window()));
		if (stored) ImplOf(doc.w)->showMaximized();
		QTRY_VERIFY2(fills(), where().constData());
		WaitUntilOpened(doc);
		if (stored)									// the small window has made the panels narrow, not the user. So they have their first widths when it opens again
		{
			const QStringList size = save().mid(0, 2);
			reopen();
			QTRY_VERIFY2(fills(), where().constData());
			QCOMPARE(save().mid(0, 2), size);
			if (ImplOf(doc.w)->width() >= 1366) VERIFY_PLACES(Panels(doc).IsWanted());
		}
		const int panes = right();
		const QStringList prefs = save();
		if (!stored)								// what an older version makes of it is as wide as the panel wants to be. On a small screen it is narrower
		{
			const int old = prefs[0].toInt() - prefs[2].toInt(), line = qApp->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent);
			QVERIFY2(abs(old - Panels(doc).Wanted()) <= line, qPrintable(QString("%1 in an older version, %2 here").arg(old).arg(panes)));
			if (ImplOf(doc.w)->width() >= 1366) VERIFY_PLACES(Panels(doc).IsWanted());
		}
		for (int n = 0; n < 2; ++n)
		{
			reopen();
			QTRY_VERIFY2(fills(), where().constData());
			QCOMPARE(right(), panes);
			QCOMPARE(save(), prefs);
		}
		if (IBM)									// from the task bar it is maximized again
		{
			ImplOf(doc.w)->showMinimized();
			QTRY_VERIFY(!doc.Window()->isExposed());
			QCOMPARE(save(), prefs);
			reopen();
			QTRY_VERIFY2(fills(), where().constData());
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
		QTRY_VERIFY2(fills(), where().constData());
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

	// The green button of a Mac gives a full screen. Behind maximizedComesBack, as it was the first one to fail behind this on the Mac of CI: Qt gave room for 744 rows then, as in the full
	// screen, but the window got the 684 beside the Dock and wasn't maximized for Qt. That one follows from the other is only a guess, so this says what room there is at the end.
	void RunningWEDTests::fullScreenComesBackMaximized()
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
		const QSize room = QGuiApplication::primaryScreen()->availableGeometry().size();
		fprintf(stderr, "SCREEN : after the full screen room for %d x %d\n", room.width(), room.height());
	}

	void RunningWEDTests::missingPositionIsStoredAsShown()		// not as another document left it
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

	void RunningWEDTests::unknownPositionKeepsStoredValue()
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

// Tests of WED: the map, its tools and the frame with their options. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void WEDTests::zoomPanesIgnoreHorizontalWheel()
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

	void RunningWEDTests::gestureLeavesNothingBehind()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Hangar");
		QTest::qWait(50);
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		QPoint map = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		Hierarchy tree(doc);
		Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		const QPoint name = p.At(p.Find("Hangar", "Name"));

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

		// All cells of the properties, also those with popups
		QTRY_VERIFY(p.IsRight());
		QVERIFY(p.model->rowCount() > 5);
		for (int n = 0; n < p.model->rowCount(); ++n)
		{
			const QPoint cell = p.At(p.model->index(n, 0));
			Click(doc, cell);
			Gesture(doc, cell, cell + QPoint(20, 0), true);
			doc.Key(Qt::Key_Escape);
			QVERIFY(!QApplication::activePopupWidget());
		}
	}

	void RunningWEDTests::doubleClickFinishesShape()
	{
		SetDefaultWindow(1000, 640);						// room for the map beside the panels
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		WED_MapPane * pane = doc.w->GetMapPane();
		pane->ZoomShowSel(2.0);
		ChooseTool(doc, "Taxiway");
		RoomForMap(doc);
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

		// A press that only closes a popup counts for Qt, but the tool didn't get it
		qApp->installEventFilter(&presses);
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
			presses.doubles = 0;
			before = XWin::CountPresses();
			RunMenu(ImplOf(doc.w), { "One" });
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
		QCOMPARE(points(), 8);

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

	void RunningWEDTests::dragFromTheProperties()							// does nothing, and the next click edits as always
	{
		Doc doc = NewDoc();
		FILL(doc);
		Properties p(doc);
		set<int> tried;
		for (const char * what : { "Taxi", "Tower" })
		{
			doc.Select(what);
			QTRY_VERIFY(p.IsRight());
			const string before = doc.Content();
			for (int n = 0; n < p.model->rowCount(); ++n)
			{
				WED_PropertyCell cell;
				QVERIFY(p.model->GetCell(p.model->index(n, 0), cell));
				tried.insert(cell.info.prop_kind);
				for (QPoint by : { QPoint(20, 40), QPoint(-60, 0) })
				{
					const QPoint at = p.At(p.model->index(n, 0));
					QCOMPARE(NewSteps(doc, [&] { Gesture(doc, at, at + by, false); }), QStringList());
					QVERIFY(!XWin::IsBusy() && !gApplication->IsDeferring() && !QApplication::activePopupWidget());
					QVERIFY(doc.Content() == before);
				}
			}
		}
		for (int kind : { prop_String, prop_Bool, prop_Enum, prop_EnumSet, prop_Double }) QVERIFY2(tried.count(kind), QTest::toString(kind));
		doc.Select("Taxi");
		QCOMPARE(NewSteps(doc, [&] { EditName(doc, "Tower"); doc.Type("Mast"); doc.Key(Qt::Key_Return); QTRY_VERIFY(!p.Field()); }), QStringList({ "Select", "Change Name" }));
		QVERIFY(doc.Find("Mast") && !doc.Find("Tower"));
	}

	void RunningWEDTests::closeInSelection_data()
	{
		QTest::addColumn<bool>("tile");
		QTest::newRow("in the list") << false;
		QTest::newRow("with a click on a picture of a folder") << true;
	}
	void RunningWEDTests::closeInSelection()									// the window closes while the preview gets the new item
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

	// One of them in a window of its own, with a field for the focus. The keyboard stays where it is at on_leave.
	struct RunningWEDTests::OptionWindow {
		StOptions				tool;
		QWidget					window;
		QLineEdit *				away;
		QPointer<WED_ToolOption>	option;
		int						n, changes = 0, leaves = 0;

		explicit OptionWindow(const char * name) : away(new QLineEdit), n(tool.FindProperty(name))
		{
			option = new WED_ToolOption(&window, &tool, n);
			option->on_change = [this] { ++changes; };
			option->on_leave = [this] { ++leaves; };
			QVBoxLayout * column = new QVBoxLayout(&window);
			column->addWidget(away);
			column->addWidget(option);
			window.resize(400, 200);
		}
		QLineEdit *		Field(void) const		{ return option->findChild<QLineEdit *>(); }
		QComboBox *		Box(void) const			{ return option->findChild<QComboBox *>(); }
		QCheckBox *		Check(void) const		{ return option->findChild<QCheckBox *>(); }
		QToolButton *	Button(void) const		{ return option->findChild<QToolButton *>(); }
		PropertyVal_t&	Value(void)				{ return tool.all[n].val; }
		void		Click(QWidget * w) const	{ QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, w->mapTo(&window, QPoint(w->height() / 2, w->height() / 2))); }
		void		Key(Qt::Key key, Qt::KeyboardModifiers m = Qt::NoModifier) const	{ QTest::keyClick(window.windowHandle(), key, m); }
		void		Type(const char * text) const		// in place of what is there
		{
			Field()->setFocus();
			Field()->selectAll();
			if (!*text) Key(Qt::Key_Delete);
			for (; *text; ++text) QTest::keyClick(window.windowHandle(), *text);
		}
		static QWidget *	List(void)			{ return QApplication::activePopupWidget(); }
		[[nodiscard]] bool	Opens(void) const	// with a click
		{
			KeepPopup keep;
			Click(Box());
			if (!PopupStays([&] { return List() && Box()->view()->window() == List(); })) return false;
			Box()->view()->setCurrentIndex(Box()->model()->index(Box()->currentIndex(), 0));
			return true;
		}
		void		ListKey(Qt::Key key) const
		{
			qt_handleKeyEvent(List()->windowHandle(), QEvent::KeyPress, key, Qt::NoModifier);
			qt_handleKeyEvent(window.windowHandle(), QEvent::KeyRelease, key, Qt::NoModifier);
		}
		template<class Content> static Content *	In(void)	{ return List() ? List()->findChild<Content *>() : nullptr; }		// of an open popup
		static WED_SignWidget *	Sign(void)
		{
			for (QWidget * w : List() ? List()->findChildren<QWidget *>() : QList<QWidget *>())
				if (WED_SignWidget * sign = dynamic_cast<WED_SignWidget *>(w)) return sign;
			return nullptr;
		}
		[[nodiscard]] bool	Pops(void) const	// the same for the popup of a button
		{
			KeepPopup keep;
			Click(Button());
			return PopupStays([&] { return Sign() || In<QListWidget>(); });
		}
		static void	Tick(int row)
		{
			QListWidget * list = In<QListWidget>();
			QStyleOptionViewItem item;
			item.initFrom(list);
			item.widget = list;
			item.rect = list->visualItemRect(list->item(row));
			item.features |= QStyleOptionViewItem::HasCheckIndicator;
			const QPoint box = list->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &item, list).center();	// a click on the text needn't tick
			QTest::mouseClick(List()->windowHandle(), Qt::LeftButton, Qt::NoModifier, list->viewport()->mapTo(List(), box));
		}
		[[nodiscard]] bool	IsBack(void) const	// the keyboard, after a list
		{
			return QTest::qWaitFor([&] { return !List() && QGuiApplication::focusWindow() == window.windowHandle(); });
		}
	};

	void RunningWEDTests::optionWrites_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("typed");						// or picked
		QTest::addColumn<QString>("again");						// the same value
		QTest::newRow("yes/no") << "Center" << "" << "";
		QTest::newRow("choice") << "Surface" << "Concrete" << "Concrete";
		QTest::newRow("one of a set") << "Markings" << "Concrete" << "Concrete";
		QTest::newRow("whole number") << "Slop" << "12" << "12.0";
		QTest::newRow("number") << "Height" << "45,5" << "45.500";
		QTest::newRow("text") << "Resource" << "Alpha" << "Alpha";
	}
	void RunningWEDTests::optionWrites()
	{
		QFETCH(QString, name);
		QFETCH(QString, typed);
		QFETCH(QString, again);
		if (name == "Surface" || name == "Markings") NEED_POPUPS();
		OptionWindow o(name.toUtf8());
		OPTION(o);
		const auto enter = [&](const QString& to)
		{
			if (o.Check())
			{
				o.Click(o.Check());
				return;
			}
			if (o.Field())
			{
				o.Type(to.toUtf8());
				o.Key(Qt::Key_Return);
				return;
			}
			QVERIFY(o.Opens());
			o.Box()->view()->setCurrentIndex(o.Box()->model()->index(o.Box()->findText(to), 0));
			o.ListKey(Qt::Key_Return);
			QVERIFY(o.IsBack());
		};
		const auto stored = [&]
		{
			const PropertyVal_t& v = o.Value();
			switch (v.prop_kind) {
			case prop_Bool:		return v.int_val == 0;
			case prop_Enum:		return v.int_val == 11;
			case prop_EnumSet:	return v.set_val == set<int>({ 11 });
			case prop_Int:		return v.int_val == 12;
			case prop_Double:	return v.double_val == 45.5;
			default:			return v.string_val == "Alpha";
			}
		};
		enter(typed);
		QTRY_COMPARE(o.leaves, 1);
		QCOMPARE(o.tool.writes, 1);
		QCOMPARE(o.changes, 1);
		QCOMPARE(o.Value().prop_kind, o.tool.all[o.n].info.prop_kind);
		QVERIFY(stored());
		if (o.Check()) return;									// each click is another value
		enter(again);
		QTRY_COMPARE(o.leaves, 2);
		QTest::qWait(50);
		QVERIFY(stored());
		QCOMPARE(o.tool.writes, 1);
		QCOMPARE(o.changes, 1);
		QCOMPARE(o.leaves, 2);
		if (name == "Height") QCOMPARE(o.Field()->text(), QString("45.50"));
		if (name != "Markings") return;
		enter("None");
		QVERIFY(o.Value().set_val.empty());						// not { 0 }
		QCOMPARE(o.tool.writes, 2);
	}

	void RunningWEDTests::optionTyping()
	{
		OptionWindow o("Height");
		OPTION(o);
		QCOMPARE(o.option->findChild<QLabel *>()->text(), QString("Height (m)"));
		QCOMPARE(o.Field()->text(), QString("10.12"));
		QVERIFY(!o.option->HasTypedValue());

		// Only looked at: the digits that don't show stay
		o.Field()->setFocus();
		o.Key(Qt::Key_Return);
		QCOMPARE(o.leaves, 1);
		o.away->setFocus();
		QCOMPARE(o.tool.writes, 0);

		o.Type("20");
		QVERIFY(o.option->HasTypedValue());
		o.Key(Qt::Key_Return);
		QCOMPARE(o.Value().double_val, 20.0);
		QCOMPARE(o.leaves, 2);
		o.away->setFocus();
		QVERIFY(o.tool.writes == 1 && o.changes == 1 && o.leaves == 2);

		o.Type("30");
		o.Key(Qt::Key_Escape);
		QCOMPARE(o.Field()->text(), QString("20.00"));
		QCOMPARE(o.leaves, 3);
		o.away->setFocus();
		QCOMPARE(o.tool.writes, 1);

		o.Type("30");
		o.away->setFocus();
		QCOMPARE(o.Value().double_val, 30.0);
		QVERIFY(o.tool.writes == 2 && o.changes == 2 && o.leaves == 3);

		// No number: Return leaves the user in the field
		o.Type("");
		QVERIFY(!o.option->HasTypedValue());
		o.Key(Qt::Key_Return);
		QVERIFY(o.Field()->hasFocus() && o.Field()->text().isEmpty() && o.leaves == 3);
		o.option->Sync();
		QVERIFY(o.Field()->text().isEmpty());
		o.away->setFocus();
		QCOMPARE(o.Field()->text(), QString("30.00"));
		QCOMPARE(o.tool.writes, 2);

		// Something else changes the tool
		o.Type("40");
		o.Value().double_val = 35;
		o.option->Sync();
		QCOMPARE(o.Field()->text(), QString("40"));
		QVERIFY(o.option->HasTypedValue());
		o.option->EndEdit(false);
		QCOMPARE(o.Field()->text(), QString("35.00"));
		o.Type("40");
		o.option->EndEdit(true);
		QVERIFY(o.Value().double_val == 40 && o.tool.writes == 3 && o.leaves == 3 && !o.option->HasTypedValue());
		o.Field()->selectAll();
		o.option->Sync();
		QCOMPARE(o.Field()->selectedText(), QString("40.00"));
		o.tool.all[o.n].info.units = "ft";
		o.Value().double_val = 131.234;
		o.option->Sync();
		QCOMPARE(o.Field()->text(), QString("131.23"));
		QCOMPARE(o.option->findChild<QLabel *>()->text(), QString("Height (ft)"));

		// Gone from its tool
		o.Type("50");
		o.option->setEnabled(false);
		QVERIFY(!o.option->HasTypedValue());
		o.option->EndEdit(true);
		QCOMPARE(o.tool.writes, 3);
	}

	void RunningWEDTests::optionUnitChange()									// what is typed is saved before that, see unitChangeEndsOpenEdits
	{
		KeepSettings keep;
		gIsFeet = 0;
		OptionWindow o("Height");
		o.tool.all[o.n].is_length = true;
		o.option->Sync();
		OPTION(o);
		gApplication->HandleCommand(gui_Prefs);
		QVERIFY(ShownDialog());
		ShownDialog()->findChild<QRadioButton *>("feet")->click();
		QCOMPARE(gIsFeet, 1);
		QCOMPARE(o.Value().double_val, 10.123);
		QCOMPARE(o.option->findChild<QLabel *>()->text(), QString("Height (ft)"));
		QCOMPARE(o.Field()->text(), QString("33.21"));
		ShownDialog()->close();
		o.option->EndEdit(true);
		QCOMPARE(o.tool.writes, 0);
		QCOMPARE(o.changes, 0);
	}

	void RunningWEDTests::optionLists()
	{
		NEED_POPUPS();
		OptionWindow o("Surface");
		OPTION(o);
		QCOMPARE(o.Box()->count(), 3);
		StOptions::Option& stored = o.tool.all[o.n];
		stored.choices[9] = { "Above the others", true };
		stored.choices[13] = { "Water", false };
		o.option->Sync();
		QCOMPARE(o.Box()->count(), 5);
		QCOMPARE(o.Box()->currentText(), QString("Asphalt"));
		stored.val.int_val = 12;
		o.option->Sync();
		QCOMPARE(o.Box()->currentText(), QString("Transparent, with a long name"));
		QVERIFY(o.tool.writes == 0 && o.changes == 0);

		// A list that changes while it is open closes, as its rows mean something else now
		QVERIFY(o.Opens());
		o.option->Sync();
		QVERIFY(o.List());
		stored.choices.erase(9);
		o.option->Sync();
		QVERIFY(o.IsBack());
		QTest::qWait(50);
		QVERIFY(o.Box()->count() == 4 && o.leaves == 0 && o.tool.writes == 0);
		QVERIFY(o.Opens());
		o.ListKey(Qt::Key_Escape);
		QVERIFY(o.IsBack());
		QTRY_COMPARE(o.leaves, 1);
		QVERIFY(o.Opens());
		o.option->EndEdit(true);
		QVERIFY(o.IsBack());
		QTest::qWait(50);
		QVERIFY(o.leaves == 1 && o.tool.writes == 0);

		// Keys on the closed box change it, and one stays there
		o.Box()->setFocus();
		o.Key(Qt::Key_Up);
		QVERIFY(stored.val.int_val == 11 && o.tool.writes == 1 && o.changes == 1);
		o.Key(Qt::Key_Up);
		QTest::qWait(50);
		QVERIFY(stored.val.int_val == 10 && o.tool.writes == 2 && o.leaves == 1);
		o.Key(Qt::Key_Escape);
		QCOMPARE(o.leaves, 2);

		// What the tool doesn't take
		o.tool.on_write = [&](int) { stored.val.int_val = 12; };
		o.Key(Qt::Key_Down);
		QCOMPARE(o.Box()->currentText(), QString("Transparent, with a long name"));
	}

	void RunningWEDTests::optionListClosedByAClick()							// outside of it. What was clicked keeps the keyboard.
	{
		NEED_POPUPS();
		OptionWindow o("Surface");
		o.option->on_leave = [&] { ++o.leaves; o.window.setFocus(); };		// as if the window were the map
		OPTION(o);
		o.Box()->setFocus();
		QVERIFY(o.Opens());
		o.Click(o.away);
		QVERIFY(o.IsBack());
		if (!o.away->hasFocus()) o.Click(o.away);				// on X11 and the Mac the first click only closes the list
		QTest::qWait(50);
		QCOMPARE(o.leaves, 0);
		QVERIFY(o.away->hasFocus());
		QVERIFY(o.tool.writes == 0 && o.changes == 0);
	}

	void RunningWEDTests::optionShowsWhatIsNotInTheList()					// and doesn't write another value for it
	{
		StOptions tool;
		const int set_of = tool.FindProperty("Markings"), one = tool.FindProperty("Surface");
		tool.all[set_of].val.set_val = { 10, 11 };
		tool.all[one].val.int_val = 99;							// has no name
		for (int n : { set_of, one })
		{
			WED_ToolOption option(nullptr, &tool, n);
			QComboBox * box = option.findChild<QComboBox *>();
			for (int times = 0; times < 2; ++times)
			{
				QCOMPARE(box->currentIndex(), -1);
				QCOMPARE(box->placeholderText().trimmed(), QString(n == one ? "" : "Asphalt, Concrete"));
				QFont larger = option.font();
				larger.setPointSizeF(larger.pointSizeF() * 1.5);
				const int before = option.sizeHint().width();
				option.setFont(larger);
				QTRY_VERIFY(option.sizeHint().width() > before);
				option.Sync();
			}
			QCOMPARE(tool.writes, 0);
			box->setCurrentIndex(0);
			QCOMPARE(tool.writes, 1);
			tool.writes = 0;
		}
		QVERIFY(tool.all[set_of].val.set_val.empty() && tool.all[one].val.int_val == 10);
	}

	void RunningWEDTests::optionPopup()
	{
		NEED_POPUPS();
		OptionWindow o("Departure");
		OPTION(o);
		StOptions::Option& stored = o.tool.all[o.n];
		stored.choices = { { 10, { "09", true } }, { 11, { "18", true } }, { 12, { "27", true } } };
		stored.val.set_val.clear();
		o.option->Sync();
		QCOMPARE(o.Button()->text(), QString("None"));
		QVERIFY(o.Button()->isEnabled());

		// A click elsewhere saves, and what was clicked keeps the keyboard
		QVERIFY(o.Pops());
		QVERIFY(!o.option->HasTypedValue());
		o.Tick(0);
		o.Tick(2);
		QVERIFY(o.option->HasTypedValue());
		o.option->Sync();
		QVERIFY(o.List() && o.tool.writes == 0);
		o.Click(o.away);
		QVERIFY(o.IsBack());
		if (!o.away->hasFocus()) o.Click(o.away);				// see optionListClosedByAClick
		QTRY_COMPARE(o.tool.writes, 1);
		QCOMPARE(stored.val.set_val, set<int>({ 10, 12 }));
		QCOMPARE(stored.val.prop_kind, int(prop_EnumSet));
		QCOMPARE(o.Button()->text(), QString("09, 27"));
		QTest::qWait(50);
		QVERIFY(o.tool.writes == 1 && o.changes == 1 && o.leaves == 0 && o.away->hasFocus());
		QVERIFY(!o.option->HasTypedValue());

		// Keys
		QVERIFY(o.Pops());
		o.Tick(1);
		o.ListKey(Qt::Key_Escape);
		QVERIFY(!o.option->HasTypedValue());
		o.option->EndEdit(true);								// too late, it was given up
		QVERIFY(o.IsBack());
		QTRY_COMPARE(o.leaves, 1);
		QVERIFY(o.tool.writes == 1 && o.Button()->text() == "09, 27");
		QVERIFY(o.Pops());
		o.Tick(1);
		o.ListKey(Qt::Key_Return);
		QVERIFY(o.IsBack());
		QTRY_COMPARE(o.leaves, 2);
		QCOMPARE(stored.val.set_val, set<int>({ 10, 11, 12 }));
		QVERIFY(o.tool.writes == 2 && o.changes == 2);
		QVERIFY(o.Pops());
		o.ListKey(Qt::Key_F4);
		QVERIFY(o.IsBack());
		QTest::qWait(50);
		QVERIFY(o.tool.writes == 2 && o.leaves == 2);

		// A click on the button closes it, and it stays closed
		QVERIFY(o.Pops());
		o.Tick(1);
		const QPoint at = o.List()->mapFromGlobal(o.Button()->mapToGlobal(o.Button()->rect().center()));
		QTest::mouseClick(o.List()->windowHandle(), Qt::LeftButton, Qt::NoModifier, at);
		QVERIFY(o.IsBack());
		QTest::qWait(50);
		QVERIFY(!o.List());
		QVERIFY(o.tool.writes == 3 && o.leaves == 2);
		QCOMPARE(stored.val.set_val, set<int>({ 10, 12 }));

		// Something else ends it
		QVERIFY(o.Pops());
		o.Tick(1);
		o.option->EndEdit(false);
		QVERIFY(o.IsBack());
		QCOMPARE(o.tool.writes, 3);
		QVERIFY(o.Pops());
		o.Tick(1);
		o.option->EndEdit(true);
		QVERIFY(o.IsBack());
		QVERIFY(o.tool.writes == 4 && o.changes == 4);
		QVERIFY(o.Pops());
		o.Tick(1);
		o.option->hide();
		QTRY_COMPARE(o.tool.writes, 5);
		QVERIFY(!o.option->HasTypedValue());
		o.option->show();
		QVERIFY(o.IsBack());
		QVERIFY(o.Pops());
		stored.val.set_val = { 11 };							// seen once the popup is closed
		o.ListKey(Qt::Key_Escape);
		QVERIFY(o.IsBack());
		QCOMPARE(o.Button()->text(), QString("18"));
		QVERIFY(o.Pops());
		o.Tick(0);
		o.option->setEnabled(false);
		QVERIFY(o.IsBack());
		QTest::qWait(50);
		QCOMPARE(o.tool.writes, 5);
		QTRY_COMPARE(o.leaves, 3);
	}

	void RunningWEDTests::optionPopupInANarrowBar()							// in the second row of a QToolBar, that ">>" opens and that closes when the mouse is gone
	{
		NEED_POPUPS();
		StOptions tool;
		QMainWindow window;
		window.setCentralWidget(new QWidget);
		QToolBar * bar = window.addToolBar("Options");
		for (int n = 0; n < tool.CountProperties(); ++n) bar->addWidget(new WED_ToolOption(bar, &tool, n));
		window.resize(300, 400);
		window.show();
		QTRY_VERIFY2((HasFocus(&window) && QApplication::activeWindow() == &window) || AskForFocus(&window), qPrintable(WhoHasFocus()));
		QToolButton * more = bar->findChild<QToolButton *>("qt_toolbar_ext_button");
		QToolButton * button = nullptr;
		for (QToolButton * b : bar->findChildren<QToolButton *>()) if (b->text() == "Asphalt, Transparent, with a long name") button = b;
		QVERIFY(more && more->isVisible() && button && !button->isVisible());
		const auto click = [&](QWidget * w) { QTest::mouseClick(window.windowHandle(), Qt::LeftButton, Qt::NoModifier, w->mapTo(&window, w->rect().center())); };
		click(more);
		QTRY_VERIFY(button->isVisible());
		QTest::qWait(300);										// it rolls out
		KeepPopup keep;
		click(button);
		QVERIFY(PopupStays([] { return OptionWindow::In<QListWidget>(); }));
		OptionWindow::Tick(1);
		QEvent leave(QEvent::Leave);
		QCoreApplication::sendEvent(bar, &leave);				// as the mouse is in the popup now
		QTest::qWait(700);										// Qt looks every 500 ms
		QVERIFY(OptionWindow::List() && button->isVisible());
		qt_handleKeyEvent(OptionWindow::List()->windowHandle(), QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
		QTRY_COMPARE(tool.writes, 1);
		QCOMPARE(tool.all[tool.FindProperty("Departure")].val.set_val, set<int>({ 10, 11, 12 }));
	}

	void RunningWEDTests::optionSign()
	{
		NEED_POPUPS();
		OptionWindow o("Text");
		OPTION(o);
		const auto shown = [&] { return o.Button()->icon().pixmap(o.Button()->iconSize(), o.Button()->devicePixelRatioF()).toImage().convertToFormat(QImage::Format_RGB32); };
		const auto picture = [&](const char * code) { return WED_SignPicture(code, o.Button()->iconSize().height(), o.Button()->devicePixelRatioF()).toImage().convertToFormat(QImage::Format_RGB32); };
		QVERIFY(!shown().isNull());
		QCOMPARE(shown(), picture("{@L}A"));
		QVERIFY(o.Button()->toolTip().contains("{@L}A"));
		QVERIFY(o.Pops());
		QTest::keyClick(o.List()->windowHandle(), Qt::Key_End);
		QTest::keyClick(o.List()->windowHandle(), 'B');
		QVERIFY(o.option->HasTypedValue());
		o.ListKey(Qt::Key_Return);
		QVERIFY(o.IsBack());
		QTRY_COMPARE(o.leaves, 1);
		QVERIFY(o.tool.writes == 1 && o.changes == 1);
		QCOMPARE(QString::fromStdString(o.Value().string_val), QString("{@L}AB"));
		QCOMPARE(shown(), picture("{@L}AB"));

		// Nothing on it
		o.Value().string_val.clear();
		o.option->Sync();
		QVERIFY(o.option->Matches() && o.Button()->icon().isNull());
		QCOMPARE(o.Button()->text(), QString("None"));

		// A code that can't be read is a text, so this isn't the option for it any more
		o.Value().string_val = "no {sign";
		QVERIFY(!o.option->Matches());
		o.option->Sync();
		o.Click(o.Button());
		QTest::qWait(50);
		QVERIFY(!o.List() && !o.option->HasTypedValue());
		QCOMPARE(o.Button()->text(), QString("no {sign"));

		WED_ToolOption text(nullptr, &o.tool, o.n);
		QLineEdit * field = text.findChild<QLineEdit *>();
		QVERIFY(field && !text.findChild<QToolButton *>() && text.Matches());
		QCOMPARE(field->text(), QString("no {sign"));
		QVERIFY(field->minimumWidth() >= 20 * field->fontMetrics().averageCharWidth());
		field->setText("{@Y}C");
		QVERIFY(text.HasTypedValue());
		text.EndEdit(true);
		QCOMPARE(QString::fromStdString(o.Value().string_val), QString("{@Y}C"));
		QCOMPARE(o.tool.writes, 2);
		QVERIFY(!text.HasTypedValue() && !text.Matches() && field->text() == "{@Y}C");
	}

	void RunningWEDTests::optionPopupIsLost_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("how");
		for (const char * name : { "Departure", "Text" })
			for (const char * how : { "option", "window", "hidden window", "while the tool writes" }) QTest::addRow("%s, %s", name, how) << name << how;
	}
	void RunningWEDTests::optionPopupIsLost()
	{
		NEED_POPUPS();
		QFETCH(QString, name);
		QFETCH(QString, how);
		StOptions tool;
		QPointer<QWidget> window(new QWidget);
		WED_ToolOption * option = new WED_ToolOption(window, &tool, tool.FindProperty(name.toLatin1()));
		(new QVBoxLayout(window))->addWidget(option);
		window->resize(400, 200);
		window->show();
		QTRY_VERIFY2((HasFocus(window) && QApplication::activeWindow() == window) || AskForFocus(window), qPrintable(WhoHasFocus()));
		QToolButton * button = option->findChild<QToolButton *>();
		{
			KeepPopup keep;
			QTest::mouseClick(window->windowHandle(), Qt::LeftButton, Qt::NoModifier, button->mapTo(window, button->rect().center()));
			QVERIFY(PopupStays([] { return OptionWindow::Sign() || OptionWindow::In<QListWidget>(); }));
		}
		if (name == "Text")	QTest::keyClick(OptionWindow::List()->windowHandle(), 'B');
		else				OptionWindow::Tick(1);
		QVERIFY(option->HasTypedValue());
		int written = 0;
		if (how == "option")	delete option;
		else if (how.startsWith("while"))						// a dialog that asks something, and then the option goes from the event loop
		{
			tool.on_write = [&](int)
			{
				QDialog question;
				QTimer::singleShot(100, &question, &QDialog::accept);
				option->Sync();
				option->EndEdit(true);
				question.exec();
			};
			option->EndEdit(true);
			written = 1;
			delete option;
		}
		else
		{
			if (how.startsWith("hidden")) window->hide();
			delete window;
		}
		QTest::qWait(50);
		QVERIFY(!OptionWindow::List());
		QCOMPARE(tool.writes, written);
		delete window;
	}

	void RunningWEDTests::optionClickOfAnAgent()								// opens no popup
	{
		StOptions tool;
		Doc doc = NewDoc();
		TestPanel p(doc);
		for (const char * name : { "Departure", "Text" })
		{
			WED_ToolOption * option = new WED_ToolOption(nullptr, &tool, tool.FindProperty(name));
			p.box->layout()->addWidget(option);
			QTest::qWait(50);
			QToolButton * button = option->findChild<QToolButton *>();
			const QPoint at = button->mapTo(ImplOf(doc.w), button->rect().center());
			QVERIFY(doc.w->MousePanel({ { at.x(), at.y() } }, 0, 0));
			QTest::qWait(50);
			QVERIFY(!QApplication::activePopupWidget() && !option->HasTypedValue());
			delete option;
		}
	}

	void RunningWEDTests::optionMatches()
	{
		StOptions tool;
		const int n = tool.FindProperty("Surface");
		WED_ToolOption option(nullptr, &tool, n);
		const StOptions::Option before = tool.all[n];
		QVERIFY(option.Matches());
		tool.all[n].val.int_val = 11;
		tool.all[n].choices.erase(12);
		QVERIFY(option.Matches());
		const std::function<void(PropertyInfo_t&)> changes[] = { [](PropertyInfo_t& i) { i.prop_kind = prop_RoadType; }, [](PropertyInfo_t& i) { i.prop_name = "."; }, [](PropertyInfo_t& i) { i.domain = 2; } };
		for (auto& change : changes)
		{
			change(tool.all[n].info);
			QVERIFY(!option.Matches());
			tool.all[n] = before;
			QVERIFY(option.Matches());
		}
		tool.all.resize(n);
		QVERIFY(!option.Matches());
		tool.all.push_back(before);
		QVERIFY(WED_ToolOption::IsShown(&tool, n));
		for (const char * name : { ".", "" })
		{
			tool.all[n].info.prop_name = name;
			QVERIFY(!WED_ToolOption::IsShown(&tool, n));
		}
	}

	void RunningWEDTests::optionCheckKeepsTheFocus()							// after Space, but a click leaves
	{
		OptionWindow o("Center");
		OPTION(o);
		o.Click(o.Check());
		QVERIFY(o.leaves == 1 && o.Value().int_val == 0 && o.away->hasFocus());
		o.Check()->setFocus();
		o.Key(Qt::Key_Space);
		QVERIFY(o.leaves == 1 && o.Value().int_val == 1 && o.Check()->hasFocus());
		o.Key(Qt::Key_Escape);
		QCOMPARE(o.leaves, 2);
		QCOMPARE(o.tool.writes, 2);
	}

	void RunningWEDTests::optionIsLost_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<bool>("in_the_tool");
		for (const char * name : { "Height", "Surface", "Center" })
			for (bool in_the_tool : { false, true }) QTest::addRow("%s, %s", name, in_the_tool ? "while the tool writes" : "after it") << name << in_the_tool;
	}
	void RunningWEDTests::optionIsLost()										// from the event loop, while a dialog asks something about the new value
	{
		QFETCH(QString, name);
		QFETCH(bool, in_the_tool);
		OptionWindow o(name.toUtf8());
		OPTION(o);
		int before = 0;
		const auto ask = [&]
		{
			++before;
			QDialog question;
			QTimer::singleShot(100, &question, &QDialog::accept);
			o.option->Sync();
			o.option->EndEdit(true);
			question.exec();
		};
		if (in_the_tool)	o.tool.on_write = [&](int) { ask(); };
		else				o.option->on_change = ask;
		if (o.Field())		o.Type("20");
		else				(o.Box() ? static_cast<QWidget *>(o.Box()) : o.Check())->setFocus();
		o.Key(o.Field() ? Qt::Key_Return : o.Box() ? Qt::Key_Down : Qt::Key_Space);
		QCOMPARE(before, 1);
		QCOMPARE(o.tool.writes, 1);
		QVERIFY(o.option);
		delete o.option;
		QTest::qWait(50);
		QCOMPARE(o.tool.writes, 1);
	}
	struct RunningWEDTests::StoredOptions : public IDocPrefs {					// prefs without a document
		map<string, string>		all;
		int		ReadIntPref(const char * key, int def, unsigned) override						{ return all.count(key) ? atoi(all[key].c_str()) : def; }
		void	WriteIntPref(const char * key, int value, unsigned) override					{ all[key] = to_string(value); }
		double	ReadDoublePref(const char * key, double def, unsigned) override					{ return all.count(key) ? atof(all[key].c_str()) : def; }
		void	WriteDoublePref(const char * key, double value, unsigned) override				{ all[key] = to_string(value); }
		string	ReadStringPref(const char * key, const string& def, unsigned) override			{ return all.count(key) ? all[key] : def; }
		void	WriteStringPref(const char * key, const string& value, unsigned) override		{ all[key] = value; }
		void	ReadIntSetPref(const char *, set<int>&) override								{ }
		void	WriteIntSetPref(const char *, const set<int>&) override							{ }
	};
	void	RunningWEDTests::SetOption(const Doc& doc, const char * tool, const char * name, std::function<void(PropertyVal_t& val)> change)
	{
		PropertyVal_t val = OptionOf(doc, tool, name);
		change(val);
		WED_MapToolNew * t = doc.w->GetMapPane()->GetNthTool(doc.w->GetMapPane()->GetCurrentTool());
		t->SetNthProperty(t->FindProperty(name), val);
	}
	void RunningWEDTests::optionPrefs_data()
	{
		QTest::addColumn<bool>("changed");
		QTest::newRow("defaults") << false;
		QTest::newRow("others") << true;
	}
	void RunningWEDTests::optionPrefs()										// the keys and values of older versions
	{
		QFETCH(bool, changed);
		KeepSettings keep;
		gIsFeet = 0;
		DefaultOptions defaults;
		Doc doc = NewDoc();
		StoredOptions prefs;
		QStringList before, after;
		for (auto& o : OptionsInFile())
		{
			if (changed) prefs.all[string("map_") + o.key] = o.other;
			if (changed || strcmp(o.key, "Truck Parking_Baggage Cars"))		// hidden
				before << QString("map_%1=%2").arg(o.key, changed ? o.other : o.usual);
		}
		doc.w->GetMapPane()->FromPrefs(&prefs);
		prefs.all.clear();
		doc.w->GetMapPane()->ToPrefs(&prefs);
		for (auto& p : prefs.all)
		{
			const QString key = QString::fromStdString(p.first);
			QString value = QString::fromStdString(p.second);
			if (!key.startsWith("map_") || key.endsWith("_.")) continue;		// for those see optionPrefsHidden
			if (QStringList({ "map_Autogen_Autogen Height", "map_Facades_Height", "map_Strings_Spacing" }).contains(key) && value.endsWith(" m")) value.chop(2);
			after << key + "=" + value;
		}
		before.sort();
		after.sort();
		QCOMPARE(after, before);
	}

	void RunningWEDTests::optionPrefsUnits_data()
	{
		QTest::addColumn<int>("saved");
		QTest::addColumn<int>("opened");
		for (int saved : { 0, 1 })
			for (int opened : { 0, 1 }) QTest::addRow("%s, then %s", saved ? "feet" : "meters", opened ? "feet" : "meters") << saved << opened;
	}
	void RunningWEDTests::optionPrefsUnits()									// a number of a tool is the same one in the next session
	{
		QFETCH(int, saved);
		QFETCH(int, opened);
		KeepSettings keep;
		auto locale = qScopeGuard([old = QLocale()] { QLocale::setDefault(old); });
		QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
		gIsFeet = 0;
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		SetOption(doc, "Facades", "Height", [](PropertyVal_t& v) { v.double_val = 10; });
		SetOption(doc, "Strings", "Spacing", [](PropertyVal_t& v) { v.double_val = 7.5; });
		SetOption(doc, "Autogen", "Autogen Height", [](PropertyVal_t& v) { v.double_val = 12.5; });
		SetOption(doc, "Polygons", "Heading", [](PropertyVal_t& v) { v.double_val = 45.5; });
		gIsFeet = saved;
		doc.d->Save();
		const string xml = ReadFile(doc.File());
		CloseAll();
		gIsFeet = opened;
		Open(doc);
		const auto is = [](double a, double b) { return fabs(a - b) < 0.0001; };
		const Doc fresh = NewDoc();								// takes them from the preferences of WED
		for (const Doc& d : { doc, fresh })
		{
			QCOMPARE(OptionOf(d, "Polygons", "Heading").double_val, 45.5);
			if (opened) QVERIFY(is(OptionOf(d, "Facades", "Height").double_val, 32.8084));
			gIsFeet = 0;
			QVERIFY(is(OptionOf(d, "Facades", "Height").double_val, 10));
			QVERIFY(is(OptionOf(d, "Strings", "Spacing").double_val, 7.5));
			QVERIFY(is(OptionOf(d, "Autogen", "Autogen Height").double_val, 12.5));
			gIsFeet = opened;
		}
		QCOMPARE(Attribute(xml, "map_Polygons_Heading"), string("45.500000"));
		QCOMPARE(Attribute(xml, "map_Facades_Height"), string(saved ? "32.808400 ft" : "10.000000 m"));
	}

	void RunningWEDTests::optionPrefsText_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::addColumn<int>("feet");
		QTest::addColumn<double>("height");						// in the present unit
		QTest::addColumn<double>("heading");					// has no unit
		for (int feet : { 0, 1 })
		{
			const char * unit = feet ? "feet" : "meters";
			QTest::addRow("older version, %s", unit) << "32.808399" << feet << 32.808399 << 32.808399;
			QTest::addRow("whole, %s", unit) << "10" << feet << 10.0 << 10.0;
			QTest::addRow("m, %s", unit) << "10.000000 m" << feet << (feet ? 32.8084 : 10.0) << 10.0;
			QTest::addRow("ft, %s", unit) << "32.808399 ft" << feet << (feet ? 32.808399 : 10.0) << 32.808399;
			QTest::addRow("another unit, %s", unit) << "20.5 km" << feet << 20.5 << 20.5;
		}
		QTest::newRow("comma") << "45,5" << 0 << 45.0 << 45.0;
		QTest::newRow("negative") << "-3.5 m" << 0 << -3.5 << -3.5;
		QTest::newRow("empty") << "" << 0 << 10.0 << 0.0;		// the defaults
		for (const char * s : { "nan", "-nan(ind)", "inf m", "-inf", "1e999", "m", "ft 5" }) QTest::newRow(s) << s << 0 << 0.0 << 0.0;
		QTest::newRow("large") << "1000000000000000000000.000000 m" << 0 << 1e21 << 1e21;
		QTest::newRow("largest") << QString::number(1e300, 'f', 6) + " m" << 0 << 1e300 << 1e300;
	}
	void RunningWEDTests::optionPrefsText()									// whatever is in the file, and it is the same after saving it again
	{
		QFETCH(QString, stored);
		QFETCH(int, feet);
		QFETCH(double, height);
		QFETCH(double, heading);
		KeepSettings keep;
		gIsFeet = feet;
		DefaultOptions defaults;
		Doc doc = NewDoc();
		StoredOptions prefs;
		for (const char * key : { "map_Facades_Height", "map_Polygons_Heading", "map_Facades_No Such Option", "map_No Such Tool_Height" }) prefs.all[key] = stored.toStdString();
		const auto is = [](double a, double b) { return fabs(a - b) <= 0.0001 + fabs(b) * 1e-6; };
		for (int n = 0; n < 2; ++n)
		{
			doc.w->GetMapPane()->FromPrefs(&prefs);
			const double now[2] = { OptionOf(doc, "Facades", "Height").double_val, OptionOf(doc, "Polygons", "Heading").double_val };
			QVERIFY2(is(now[0], height), qPrintable(QString::number(now[0])));
			QVERIFY2(is(now[1], heading), qPrintable(QString::number(now[1])));
			doc.w->GetMapPane()->ToPrefs(&prefs);
		}
	}

	void RunningWEDTests::optionPrefsHidden_data()
	{
		QTest::addColumn<bool>("older");
		QTest::newRow("this version") << false;
		QTest::newRow("older version") << true;					// it wrote all that are hidden with one key
	}
	void RunningWEDTests::optionPrefsHidden()
	{
		QFETCH(bool, older);
		KeepSettings keep;
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		const char * hidden[] = { "Runway", "Departure", "Arrival", "ILS", "Size" };
		vector<PropertyVal_t> usual;
		for (const char * name : hidden) usual.push_back(OptionOf(doc, "Taxi Routes", name));
		const PropertyVal_t cars = OptionOf(doc, "Truck Parking", "Baggage Cars");
		SetOption(doc, "Taxi Routes", "Name", [](PropertyVal_t& v) { v.string_val = "B 2"; });
		SetOption(doc, "Taxi Routes", "Slop", [](PropertyVal_t& v) { v.int_val = 15; });
		SetOption(doc, "Taxi Routes", "Oneway", [](PropertyVal_t& v) { v.int_val = 0; });
		SetOption(doc, "Taxi Routes", "Allowed Vehicles", [](PropertyVal_t& v) { v.int_val = atc_Vehicle_Ground_Trucks; });
		doc.d->Save();
		const string file = doc.File();
		if (!older) QVERIFY(ReadFile(file).find("_.\" value=") == string::npos);
		CloseAll();
		if (older) SetPrefs(file, { { "map_Taxi Routes_.", "4" }, { "map_Truck Parking_.", "4" } });
		Open(doc);
		QCOMPARE(OptionOf(doc, "Taxi Routes", "Allowed Vehicles").int_val, int(atc_Vehicle_Ground_Trucks));
		QCOMPARE(OptionOf(doc, "Taxi Routes", "Name").string_val, string("B 2"));
		QCOMPARE(OptionOf(doc, "Taxi Routes", "Slop").int_val, 15);
		QCOMPARE(OptionOf(doc, "Taxi Routes", "Oneway").int_val, 0);
		SetOption(doc, "Taxi Routes", "Allowed Vehicles", [](PropertyVal_t& v) { v.int_val = atc_Vehicle_Aircraft; });
		for (int n = 0; n < 5; ++n) QVERIFY2(WED_SameValue(OptionOf(doc, "Taxi Routes", hidden[n]), usual[n]), hidden[n]);
		QVERIFY(WED_SameValue(OptionOf(doc, "Truck Parking", "Baggage Cars"), cars));
	}
	double	RunningWEDTests::Contrast(const QColor& a, const QColor& b)		// 1 to 21, as in WCAG. Pictures and signs should have 3.
	{
		const auto light = [](const QColor& c)
		{
			const auto linear = [](double v) { return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); };
			return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
		};
		return (max(light(a), light(b)) + 0.05) / (min(light(a), light(b)) + 0.05);
	}

	void RunningWEDTests::toolGrid()
	{
		vector<WED_MapFrame::Tool> more;
		for (int n = 3; n < 30; ++n) more.push_back({ n == 8 ? "" : "Tool " + to_string(n), char(n == 28 ? 'r' : 0), nullptr });
		FrameWindow f(more, 700, 750);
		FRAME(f);
		int count = 0;
		for (QToolButton * b : f.im->findChildren<QToolButton *>()) count += b->autoRaise() && b->isCheckable() && b->isVisible();
		QCOMPARE(count, 29);
		const auto center = [&](int n) { QToolButton * b = f.Button(f.tools[n].name); return b ? b->mapTo(f.im, b->rect().center()) : QPoint(); };
		const QPoint top = center(28);
		const int across = center(29).x() - top.x(), down = center(26).y() - top.y();
		QVERIFY(top.x() > 0 && across > 20 && down > 20);
		for (int n = 0; n < 30; ++n)
			if (n != 8) QCOMPARE(center(n), top + QPoint(n % 2 * across, (14 - n / 2) * down));
		QVERIFY(center(29).x() < f.im->content->mapTo(f.im, QPoint(0, 0)).x());
		QCOMPARE(f.Button("Tool 28")->toolTip(), QString("Tool 28 [R]"));
		QCOMPARE(f.Button("Tool 27")->toolTip(), QString("Tool 27"));
		QCOMPARE(QAccessible::queryAccessibleInterface(f.Button("Tool 28"))->text(QAccessible::Name), QString("Tool 28"));

		const auto checked = [&] { QStringList l; for (QToolButton * b : f.im->findChildren<QToolButton *>()) if (b->isChecked()) l << b->text(); return l; };
		QCOMPARE(checked(), QStringList());
		for (int n : { 28, 0, 0 })
		{
			f.Show(n);
			QCOMPARE(checked(), QStringList(QString::fromStdString(f.tools[n].name)));
			QVERIFY(f.clicked.empty());
		}
		// The first click comes while a field has the keyboard, which then goes to the map
		QLineEdit * field = f.Option("Slop")->findChild<QLineEdit *>();
		field->setFocus();
		QVERIFY(!f.HasMapFocus());
		f.Click(f.Button("Tool 28"));
		QCOMPARE(f.clicked, vector<int>({ 28 }));
		QVERIFY(f.HasMapFocus());
		f.Click(f.Button("Tool 28"));
		QCOMPARE(f.clicked, vector<int>({ 28, 28 }));

		// Lower than all tools: the wheel brings the last ones
		f.w.Resize(700, 300);
		QToolButton * last = f.Button("Ten");
		QTRY_VERIFY(last->visibleRegion().isEmpty());
		const QPoint at = center(28);
		for (int n = 0; n < 20; ++n) QTest::wheelEvent(f.im->windowHandle(), at, QPoint(0, -120));
		QTRY_COMPARE(last->visibleRegion().boundingRect(), last->rect());
		f.Click(last);
		QCOMPARE(f.clicked.back(), 0);
	}

	void RunningWEDTests::chosenToolIsSeen()										// in a low window, also if a key has chosen it
	{
		vector<WED_MapFrame::Tool> more;
		for (int n = 3; n < 30; ++n) more.push_back({ "Tool " + to_string(n), 0, nullptr });
		FrameWindow f(more, 700, 300);
		FRAME(f);
		for (int n : { 28, 0, 29 })
		{
			const QToolButton * button = f.Button(f.tools[n].name);
			if (n != 28) QVERIFY(button->visibleRegion().isEmpty());
			f.Show(n);
			QTRY_COMPARE(button->visibleRegion().boundingRect(), button->rect());
		}
		QToolButton * cut = f.Button(f.tools[14].name);				// half of it is in view: a double click must not reach another one
		QScrollArea * grid = nullptr;
		for (QWidget * w = cut; w && !grid; w = w->parentWidget()) grid = qobject_cast<QScrollArea *>(w);
		QVERIFY(grid);
		grid->verticalScrollBar()->setValue(cut->mapTo(grid->widget(), QPoint(0, cut->height() / 2)).y());
		const QPoint mouse = cut->mapTo(f.im, QPoint(cut->width() / 2, cut->height() - 3));
		QCOMPARE(f.im->childAt(mouse), cut);
		f.Show(14);
		QTRY_COMPARE(cut->visibleRegion().boundingRect(), cut->rect());
		QCOMPARE(f.im->childAt(mouse), cut);
	}

	void RunningWEDTests::toolIcons()
	{
		KeepLook keep;
		vector<WED_MapFrame::Tool> more;
		for (int n = 3; n < 30; ++n) more.push_back({ "Tool " + to_string(n), 0, nullptr });
		FrameWindow f(more, 700, 750);
		FRAME(f);
		f.Show(28);
		for (const QColor color : { QColor(20, 40, 60), QColor(250, 240, 230) })
		{
			QPalette p = QApplication::palette();
			p.setColor(QPalette::ButtonText, color);
			const QColor marked(color.blue(), color.red(), color.green()), ground(200, 30, 90);
			p.setColor(QPalette::HighlightedText, marked);
			p.setColor(QPalette::Highlight, ground);
			p.setColor(QPalette::Button, color.lightness() > 128 ? Qt::black : Qt::white);
			QApplication::setPalette(p);
			QCoreApplication::processEvents();
			for (int n : { 28, 27 })									// the current one, and another one
			{
				QToolButton * b = f.Button("Tool " + to_string(n));
				const QColor pen = b->isChecked() ? marked : color;
				const double scale = b->devicePixelRatioF();
				const QImage icon = b->icon().pixmap(b->iconSize(), scale, QIcon::Normal, b->isChecked() ? QIcon::On : QIcon::Off).toImage().convertToFormat(QImage::Format_ARGB32);
				QCOMPARE(icon.size(), (QSizeF(b->iconSize()) * scale).toSize());
				int drawn = 0;
				for (int y = 0; y < icon.height(); ++y)
					for (int x = 0; x < icon.width(); ++x)
					{
						drawn += icon.pixel(x, y) == pen.rgb();
						QVERIFY(b->isChecked() || qAlpha(icon.pixel(x, y)) < 255 || icon.pixel(x, y) == pen.rgb());
					}
				QVERIFY(drawn > 0 && drawn < icon.width() * icon.height() / 2);
				QCOMPARE(icon.pixel(0, 0), b->isChecked() ? ground.rgb() : 0u);
				const QImage seen = b->grab().toImage().convertToFormat(QImage::Format_RGB32);
				bool found = false;
				for (int y = 0; y < seen.height(); ++y)
					for (int x = 0; x < seen.width(); ++x) found |= QColor(seen.pixel(x, y)).name() == pen.name();
				QVERIFY(found);
			}
		}
	}

	void RunningWEDTests::currentToolStandsOut_data()
	{
		QTest::addColumn<bool>("dark");
		QTest::newRow("light") << false;
		QTest::newRow("dark") << true;
	}
	void RunningWEDTests::currentToolStandsOut()									// also while another window is active, as a panel's own one: the Mac's style draws a checked button like any other then
	{
		QFETCH(bool, dark);
		KeepLook keep;
		const QColor ground = dark ? QColor(50, 50, 50) : QColor(240, 240, 240), text = dark ? Qt::white : Qt::black, faint = dark ? QColor(70, 70, 70) : QColor(220, 220, 220);
		QPalette p;
		for (QPalette::ColorRole role : { QPalette::Window, QPalette::Button }) p.setColor(role, ground);
		for (QPalette::ColorRole role : { QPalette::WindowText, QPalette::ButtonText }) p.setColor(role, text);
		p.setColor(QPalette::Highlight, QColor(90, 150, 255));
		p.setColor(QPalette::HighlightedText, QColor(250, 240, 230));
		p.setColor(QPalette::Inactive, QPalette::Highlight, faint);		// as on the Mac
		p.setColor(QPalette::Inactive, QPalette::HighlightedText, text);
		QApplication::setPalette(p);
		FrameWindow f({ { "Next", 0, nullptr } });
		FRAME(f);
		f.Show(2);
		const auto looks = [&](const char * name)				// what is behind the picture, and all colors in it
		{
			QToolButton * b = f.Button(name);
			const QImage seen = b->grab().toImage().convertToFormat(QImage::Format_RGB32);
			QRect icon(QPoint(), b->iconSize());
			icon.moveCenter(b->rect().center());
			icon.adjust(2, 2, -2, -2);
			const double scale = seen.devicePixelRatio();
			set<QRgb> colors;
			for (int y = icon.top() * scale; y < icon.bottom() * scale; ++y)
				for (int x = icon.left() * scale; x < icon.right() * scale; ++x) colors.insert(seen.pixel(x, y));
			return pair(QColor(seen.pixel(QPointF(icon.topLeft() * scale).toPoint())), colors);
		};
		const auto check = [&]
		{
			const auto [current, colors] = looks("Plain");
			const auto [other, others] = looks("Next");
			QVERIFY2(Contrast(current, other) > 1.5, qPrintable(current.name() + " " + other.name()));
			QVERIFY(colors.count(QColor(250, 240, 230).rgb()) && !others.count(QColor(250, 240, 230).rgb()));
		};
		check();
		QWidget panel;
		panel.show();
		QTRY_VERIFY(HasFocus(&panel) || AskForFocus(&panel));
		QTRY_VERIFY(!f.im->isActiveWindow());
		check();
	}

	void RunningWEDTests::narrowOptions_data()
	{
		QTest::addColumn<double>("text");
		QTest::addColumn<int>("height");
		QTest::newRow("as it is") << 1.0 << 400;
		QTest::newRow("large text") << 2.0 << 400;
		QTest::newRow("low window") << 1.0 << 0;
		QTest::newRow("large text, low window") << 2.0 << 0;
	}
	void RunningWEDTests::narrowOptions()										// what has no room is behind ">>"
	{
		QFETCH(double, text);
		QFETCH(int, height);
		KeepLook keep;
		keep.Larger(text);
		FrameWindow f({}, 600, 400);
		FRAME(f);
		f.Show(0);
		QCOMPARE(f.Options().size(), 10);
		QVERIFY(f.More() && f.More()->isVisible() && f.More()->isEnabled());
		if (!height) f.w.Resize(600, 1);
		QTRY_VERIFY(height ? f.im->height() >= height : f.im->height() == f.im->minimumHeight());
		f.Settle();
		int client[2] = { };
		f.w.GetClientSize(client, client + 1);
		for (int n = 1; text > 1 && !f.More()->isEnabled() && n <= 5; ++n)		// Qt needs room for all rows of the bar in the window. In the Mac's style that is a bit more than the least height.
		{
			const int before = f.im->height();
			f.w.Resize(600, client[1] + n * 10);
			QTRY_VERIFY(f.im->height() > before);
			f.Settle();
		}
		QVERIFY(f.im->minimumSizeHint().width() < 200 + 2 * f.Button("Ten")->width() + 171);
		QVERIFY(f.More()->isVisible() && f.More()->isEnabled());
		QCheckBox * last = f.Option("Last")->findChild<QCheckBox *>();
		QVERIFY(!last->isVisible());
		f.Click(f.More());
		QTRY_VERIFY(last->isVisible());
		QTest::qWait(400);										// it rolls out
		QCOMPARE(last->visibleRegion().boundingRect(), last->rect());
		f.Click(last, 8);
		QCOMPARE(f.ten.writes, 1);
		QCOMPARE(f.ten.all.back().val.int_val, 1);
		if (!last->isVisible()) f.Click(f.More());
		QTest::qWait(400);

		// The option under the mouse goes, with the second row open
		f.ten.on_write = [&](int) { f.ten.all.back().info.prop_name = "."; };
		f.Click(last, 8);
		QTRY_COMPARE(f.Options().size(), 9);
	}

	void RunningWEDTests::moreComesByItself()									// see Settle
	{
		KeepLook keep;
		FrameWindow f({}, 1000, 400);
		FRAME(f);
		f.Only({ "Center", "Surface", "Markings", "Slop", "Height", "Text", "Last" });		// all of them need more than 1024 in the Mac's style, and no window gets wider than the screen there
		f.Show(0);
		QVERIFY(!f.More()->isVisible());
		keep.Larger(2.5);
		f.Settle();
		QVERIFY(f.More()->isVisible() && f.More()->isEnabled());
		keep.Larger(1);
		f.Settle();
		QVERIFY(!f.More()->isVisible());

		FrameWindow narrow({}, 600, 400);
		FRAME(narrow);
		const auto show = [&](bool shown)						// all but the first
		{
			for (size_t n = 1; n < narrow.ten.all.size(); ++n)
			{
				string& name = narrow.ten.all[n].info.prop_name;
				name = shown ? name.substr(1) : "." + name;
			}
			narrow.frame->Sync();
			narrow.Settle();
		};
		show(false);
		narrow.Show(0);
		QVERIFY(narrow.Options().size() == 1 && !narrow.More()->isVisible());
		show(true);
		QVERIFY(narrow.Options().size() == 10 && narrow.More()->isVisible());

		narrow.Show(1);
		QVERIFY(!narrow.More()->isVisible());
		narrow.im->hide();
		narrow.Show(0);											// made while nobody sees it
		narrow.im->show();
		narrow.Settle();
		QVERIFY(narrow.More()->isVisible() && narrow.More()->isEnabled());
	}

	void RunningWEDTests::typeBehindMore_data()
	{
		QTest::addColumn<bool>("list");
		QTest::newRow("the mouse goes") << false;
		QTest::newRow("a list was open") << true;
	}
	void RunningWEDTests::typeBehindMore()										// Qt closes the row of ">>" when the mouse goes. Not while something is typed there, or the rest of it would go to the map
	{
		QFETCH(bool, list);
		if (list) NEED_POPUPS();
		FrameWindow f({}, 600, 400);
		FRAME(f);
		f.ten.all[f.ten.Add(prop_Int, "Behind")].val.int_val = 0;
		f.Show(0);
		QLineEdit * field = f.Option("Behind")->findChild<QLineEdit *>();
		QComboBox * box = f.Option("Shoulder")->findChild<QComboBox *>();
		QVERIFY(!field->isVisible() && !box->isVisible());
		struct Keys : QObject {
			int		count = 0;
			bool	eventFilter(QObject *, QEvent * e) override	{ count += e->type() == QEvent::KeyPress; return false; }
		} map_keys;
		f.im->content->installEventFilter(&map_keys);
		const auto move = [&](QWidget * to) { QTest::mouseMove(f.im->windowHandle(), to->mapTo(f.im, to->rect().center() + QPoint(0, to == f.im->content ? 100 : 0))); };

		QTRY_VERIFY(f.More()->isVisible());
		move(f.More());
		f.Click(f.More());
		QTRY_VERIFY(field->isVisible() && box->isVisible());
		QTest::qWait(400);										// it rolls out
		if (list)												// Qt then looks every 500 ms if it is still open
		{
			KeepPopup keep;
			f.Click(box);
			QVERIFY(PopupStays([] { return QApplication::activePopupWidget(); }));
			QEvent leave(QEvent::Leave);
			QCoreApplication::sendEvent(f.Bar(), &leave);
			keep.Stop();
			box->hidePopup();
			field->setFocus();									// at once: the system's own mouse is elsewhere, and the row would close
			QTRY_VERIFY(HasFocus(f.im) && !QApplication::activePopupWidget());		// on the Mac the chosen row blinks first, for about 90 ms, and the list still takes the keys
		}
		else
		{
			move(field);
			f.Click(field);
		}
		QTRY_VERIFY(field->hasFocus());
		field->selectAll();
		QTest::keyClick(f.im->windowHandle(), '4');
		move(f.im->content);
		QVERIFY(!f.Bar()->underMouse());
		QTest::qWait(700);
		QTest::keyClick(f.im->windowHandle(), '2');
		QCOMPARE(map_keys.count, 0);
		QVERIFY(field->isVisible() && field->hasFocus());
		QCOMPARE(field->text(), QString("42"));
		QCOMPARE(f.ten.writes, 0);
		QTest::keyClick(f.im->windowHandle(), Qt::Key_Return);
		QCOMPARE(f.ten.all.back().val.int_val, 42);
		QVERIFY(f.HasMapFocus());
		QTRY_VERIFY(!field->isVisible());						// closed now, as the mouse is gone
		QCOMPARE(map_keys.count, 0);
	}

	void RunningWEDTests::moreClosesWithoutTheKeyboard()							// also if the bar has lost it while another window was active: Qt sends no signal for that
	{
		FrameWindow f({}, 600, 400);
		FRAME(f);
		f.ten.all[f.ten.Add(prop_Int, "Behind")].val.int_val = 0;
		f.Show(0);
		QLineEdit * field = f.Option("Behind")->findChild<QLineEdit *>();
		QTRY_VERIFY(f.More()->isVisible());
		f.Click(f.More());
		QTRY_VERIFY(field->isVisible());
		field->setFocus();
		QTest::mouseMove(f.im->windowHandle(), f.im->content->mapTo(f.im, f.im->content->rect().center() + QPoint(0, 100)));
		QTRY_VERIFY(field->hasFocus() && !f.Bar()->underMouse());
		QWidget other;
		other.show();
		QTRY_VERIFY(HasFocus(&other) || AskForFocus(&other));
		QVERIFY(field->isVisible());
		f.im->content->setFocus();
		other.close();
		QTRY_VERIFY(HasFocus(f.im) || AskForFocus(f.im));
		QTRY_VERIFY(!field->isVisible());
	}

	void RunningWEDTests::moreClosesAfterAList()									// also if Qt never heard that the mouse left the bar: the Mac doesn't always say so when a list opens under it
	{
		NEED_POPUPS();
		FrameWindow f({}, 600, 400);
		FRAME(f);
		f.Show(0);
		QComboBox * box = f.Option("Shoulder")->findChild<QComboBox *>();
		QTRY_VERIFY(f.More()->isVisible());
		for (const QWidget * to : { static_cast<QWidget *>(f.im->content), static_cast<QWidget *>(f.More()) }) QTest::mouseMove(f.im->windowHandle(), to->mapTo(f.im, to->rect().center()));
		f.Click(f.More());
		QTRY_VERIFY(box->isVisible());
		QTest::qWait(400);										// it rolls out
		if (f.Bar()->rect().contains(f.Bar()->mapFromGlobal(QCursor::pos()))) QSKIP("NOT TESTED: for Qt the mouse is over the bar");
		QVERIFY(f.Bar()->underMouse());
		{
			KeepPopup keep;
			f.Click(box);
			QVERIFY(PopupStays([] { return QApplication::activePopupWidget(); }));
			QVERIFY(box->isVisible());
		}
		box->hidePopup();
		QTRY_VERIFY(!QApplication::activePopupWidget());
		QTRY_VERIFY(!box->isVisible());
	}

	void RunningWEDTests::optionsComeWhileMoreCloses_data()
	{
		QTest::addColumn<bool>("click");
		QTest::newRow("the mouse is gone") << false;
		QTest::newRow("a click on >>") << true;
	}
	void RunningWEDTests::optionsComeWhileMoreCloses()							// another tool is chosen while something is typed in the second row, which closes then
	{
		QFETCH(bool, click);
		FrameWindow f({}, 600, 400);
		FRAME(f);
		const int behind = f.ten.Add(prop_Int, "Behind");
		f.ten.all[behind].val.int_val = 0;
		f.Show(0);
		QLineEdit * field = f.Option("Behind")->findChild<QLineEdit *>();
		if (field->isVisible()) QSKIP("NOT TESTED: the bar has room for all options here");
		QTRY_VERIFY(f.More()->isVisible());
		const auto move = [&](QWidget * to) { QTest::mouseMove(f.im->windowHandle(), to->mapTo(f.im, to->rect().center())); };
		move(f.More());
		f.Click(f.More());
		QTRY_VERIFY(field->isVisible());
		QTest::qWait(400);										// it rolls out
		move(field);
		f.Click(field);
		QTRY_VERIFY(field->hasFocus());
		field->selectAll();
		QTest::keyClick(f.im->windowHandle(), '4');
		if (click)
		{
			move(f.More());
			f.Click(f.More());
			QVERIFY(!f.More()->isChecked());
		}
		else move(f.im->content);
		f.Show(1);
		QCOMPARE(f.ten.all[behind].val.int_val, 4);
		QCOMPARE(f.Options().size(), 1);
		QTRY_VERIFY(f.Options()[0]->isVisible() && !f.More()->isVisible());
	}

	void RunningWEDTests::tabThroughOptions()									// in the order that one sees, also if some have come back in the middle
	{
		QStyleHints * hints = QGuiApplication::styleHints();		// on a Mac Tab goes to texts only, unless the user has set it otherwise
		const auto restore = qScopeGuard([hints, was = hints->tabFocusBehavior()] { hints->setTabFocusBehavior(was); });
		hints->setTabFocusBehavior(Qt::TabFocusAllControls);
		FrameWindow f({}, APL ? 1800 : 1500, 400);
		FRAME(f);
		f.Show(0);
		QStringList names({ "Center", "Surface", "Markings", "Slop", "Height", "Resource", "Departure", "Text", "Shoulder", "Last" });
		if (APL && f.Bar()->width() < f.Bar()->sizeHint().width())		// no window gets wider than the screen there
		{
			for (const char * wide : { "Resource", "Departure", "Shoulder" }) names.removeOne(wide);
			f.Only(names);
			f.frame->Sync();
			f.Settle();
		}
		const auto show = [&](bool shown)
		{
			for (const char * name : { "Center", "Slop", "Height" })
				for (auto& o : f.ten.all)
					if (o.info.prop_name == (shown ? "." + string(name) : string(name))) o.info.prop_name = shown ? name : "." + string(name);
			f.frame->Sync();
			f.Settle();
		};
		show(false);
		QCOMPARE(f.Options().size(), names.size() - 3);
		show(true);
		QCOMPARE(f.Options().size(), names.size());
		QVERIFY(!f.More()->isVisible());
		const auto name = [&]
		{
			for (WED_ToolOption * o : f.Options())
				if (o->isAncestorOf(f.im->focusWidget())) return o->findChild<QLabel *>() ? o->findChild<QLabel *>()->text() : o->findChild<QCheckBox *>()->text();
			return QString("none");
		};
		QStringList there, back;
		f.Option("Center")->findChild<QCheckBox *>()->setFocus();
		for (int n = 0; n < names.size(); ++n) { there << name(); if (n < names.size() - 1) QTest::keyClick(f.im->windowHandle(), Qt::Key_Tab); }
		QCOMPARE(there.join(','), names.join(',').replace("Height", "Height (m)"));
		for (int n = 0; n < names.size(); ++n) { back.prepend(name()); if (n < names.size() - 1) QTest::keyClick(f.im->windowHandle(), Qt::Key_Backtab, Qt::ShiftModifier); }
		QCOMPARE(back, there);
	}

#if LIN
	void RunningWEDTests::moreOptionsInTheDark()									// Qt's ">>" is a dark picture, so XQtStyle draws it in the color of the text
	{
		KeepLook keep;
		QPalette p = QApplication::style()->standardPalette();
		p.setColor(QPalette::ButtonText, QColor(240, 230, 220));
		p.setColor(QPalette::Button, QColor(40, 40, 40));
		p.setColor(QPalette::Window, QColor(40, 40, 40));
		QApplication::setPalette(p);
		FrameWindow f({}, 600, 400);
		FRAME(f);
		f.Show(0);
		QTRY_VERIFY(f.More()->isVisible());
		const QImage seen = f.More()->grab().toImage();
		int bright = 0;
		for (int y = 0; y < seen.height(); ++y)
			for (int x = 0; x < seen.width(); ++x) bright += seen.pixelColor(x, y).lightness() > 140;
		QVERIFY(bright > 5);
	}
#endif

	void RunningWEDTests::optionsLeaveTheMapItsSize_data()
	{
		QTest::addColumn<double>("text");
		for (double text : { 1.0, 1.5, 2.0 }) QTest::addRow("%.1f", text) << text;
	}
	void RunningWEDTests::optionsLeaveTheMapItsSize()							// whatever the tool has
	{
		QFETCH(double, text);
		KeepLook keep;
		FrameWindow f({}, 700, 500);
		FRAME(f);
		struct Sizes : QObject {								// each one that a user would see
			int		count = 0;
			bool	eventFilter(QObject *, QEvent * e) override	{ count += e->type() == QEvent::Resize; return false; }
		} sizes;
		f.im->content->installEventFilter(&sizes);
		keep.Larger(text);										// while the window is there
		f.Settle();
		QVERIFY(f.Bar()->height() >= max(QComboBox().sizeHint().height(), QLineEdit().sizeHint().height()));
		QVERIFY(sizes.count <= 1);
		sizes.count = 0;
		const QSize before = f.im->content->size();
		QVERIFY(before.height() < f.im->height() - 20);
		for (int n : { 1, 0, 2, 0 })
		{
			f.Show(n);
			QCOMPARE(f.Options().size(), n == 0 ? 10 : n == 1 ? 1 : 0);
			QCOMPARE(f.im->content->size(), before);
		}
		QCOMPARE(sizes.count, 0);								// also not another one and back
		int highest = 0;
		for (WED_ToolOption * o : f.Options()) highest = max(highest, o->sizeHint().height());
		QVERIFY(f.Bar()->height() >= highest);
	}

	void RunningWEDTests::optionsRebuildLater()									// a new value can hide another option or bring one
	{
		FrameWindow f;
		FRAME(f);
		f.Show(0);
		const int slop = f.ten.FindProperty("Slop");
		const QPointer<QWidget> check(f.Option("Center")), other(f.Option("Slop")), third(f.Option("Surface"));
		QVERIFY(check && other && third);
		bool both = false;
		f.ten.on_write = [&](int)
		{
			f.ten.all[slop].info.prop_name = f.ten.all[0].val.int_val ? "Slop" : ".";
			f.frame->Sync();
			both = check && other;
		};
		f.Click(check->findChild<QCheckBox *>(), 8);
		QCOMPARE(f.ten.writes, 1);
		QVERIFY(both && check);
		QVERIFY(f.HasMapFocus());
		QTRY_VERIFY(!other);
		QVERIFY(check && third && f.Options().size() == 9);		// those that stay are the same ones
		f.Click(check->findChild<QCheckBox *>(), 8);
		QTRY_COMPARE(f.Options().size(), 10);
		QVERIFY(check && third);
		QStringList order;										// that of the properties
		for (QAction * a : f.Bar()->actions())
			for (WED_ToolOption * o : f.Options())
				if (f.Bar()->widgetForAction(a) == o) order << (o->findChild<QLabel *>() ? o->findChild<QLabel *>()->text() : o->findChild<QCheckBox *>()->text());
		QCOMPARE(order.join(','), QString("Center,Surface,Markings,Slop,Height (m),Resource,Departure,Text,Shoulder,Last"));

		// The one that goes had the keyboard, and one that stays keeps it
		f.ten.on_write = nullptr;
		f.Option("Slop")->findChild<QLineEdit *>()->setFocus();
		f.ten.all[slop].info.prop_kind = prop_Double;
		f.frame->Sync();
		QTRY_VERIFY(f.HasMapFocus());
		third->findChild<QComboBox *>()->setFocus();
		f.ten.all[slop].info.prop_kind = prop_Int;
		f.frame->Sync();
		f.Settle();
		QVERIFY(third && third->findChild<QComboBox *>()->hasFocus());
		QCOMPARE(f.ten.writes, 2);

		// A value from elsewhere
		f.ten.all[slop].val.int_val = 33;
		f.frame->Sync();
		QCOMPARE(f.Option("Slop")->findChild<QLineEdit *>()->text(), QString("33"));
	}

	void RunningWEDTests::typedOptions()											// what happens to a value that is being typed
	{
		FrameWindow f;
		FRAME(f);
		f.Show(0);
		const int slop = f.ten.FindProperty("Slop");
		const auto type = [&](const char * text)
		{
			QLineEdit * field = f.Option("Slop")->findChild<QLineEdit *>();
			field->setFocus();
			field->selectAll();
			for (; *text; ++text) QTest::keyClick(f.im->windowHandle(), *text);
		};
		QVERIFY(!f.frame->HasTypedValue());
		type("12");
		QVERIFY(f.frame->HasTypedValue());
		f.frame->EndEdit(false);
		QVERIFY(!f.frame->HasTypedValue());
		QCOMPARE(f.ten.writes, 0);
		type("13");
		f.frame->EndEdit(true);
		QCOMPARE(f.ten.all[slop].val.int_val, 13);
		type("14");
		f.frame->ShowTool(1);									// it is written at once, to its own tool
		QCOMPARE(f.ten.all[slop].val.int_val, 14);
		QTRY_COMPARE(f.Options().size(), 1);
		QVERIFY(f.HasMapFocus() && f.one.writes == 0);
		f.Show(0);
		type("15");
		QTest::keyClick(f.im->windowHandle(), Qt::Key_Return);
		QVERIFY(f.ten.all[slop].val.int_val == 15 && f.HasMapFocus());
	}

	void RunningWEDTests::frameIsLost_data()
	{
		QTest::addColumn<QString>("open");
		for (const char * open : { "nothing", "Slop", "Surface", "Departure" }) QTest::newRow(open) << open;
	}
	void RunningWEDTests::frameIsLost()											// its widgets stay with the window, and do nothing
	{
		QFETCH(QString, open);
		if (open == "Surface" || open == "Departure") NEED_POPUPS();
		FrameWindow f({}, 1000, 400);
		FRAME(f);
		f.Only({ "Slop", "Surface", "Departure" });				// see moreComesByItself
		f.Show(0);
		if (open == "Slop")
		{
			f.Option("Slop")->findChild<QLineEdit *>()->setFocus();
			QTest::keyClick(f.im->windowHandle(), '5');
			QVERIFY(f.frame->HasTypedValue());
		}
		else if (open != "nothing")
		{
			KeepPopup keep;
			WED_ToolOption * o = f.Option(open.toLatin1());
			QVERIFY(o->isVisible());
			f.Click(open == "Surface" ? static_cast<QWidget *>(o->findChild<QComboBox *>()) : o->findChild<QToolButton *>());
			QVERIFY(PopupStays([] { return QApplication::activePopupWidget(); }));
			if (open == "Departure") OptionWindow::Tick(1);
		}
		f.frame->Sync();
		f.frame->ShowTool(1);									// something is to be made later
		f.frame->ShowTool(0);
		const int writes = f.ten.writes;
		f.frame.reset();
		QVERIFY(!QApplication::activePopupWidget());
		QTest::qWait(50);
		QCOMPARE(f.Options().size(), 0);
		f.Click(f.Button("Plain"));
		QTest::qWait(20);
		QVERIFY(f.clicked.empty() && f.ten.writes == writes);
	}

	void RunningWEDTests::tiltButtons()
	{
		FrameWindow f;
		FRAME(f);
		const pair<Qt::ArrowType, pair<float, float> > all[] = { { Qt::UpArrow, { 0.f, 0.6f } }, { Qt::LeftArrow, { -0.6f, 0.f } }, { Qt::DownArrow, { 0.f, -0.6f } }, { Qt::RightArrow, { 0.6f, 0.f } } };
		QList<QToolButton *> buttons;
		for (auto& [arrow, to] : all)
			for (QToolButton * b : f.im->findChildren<QToolButton *>()) if (b->arrowType() == arrow) buttons << b;
		QCOMPARE(buttons.size(), 4);
		const QRect map(f.im->content->mapTo(f.im, QPoint(0, 0)), f.im->content->size());
		for (int n = 0; n < 4; ++n)
		{
			QVERIFY(map.contains(QRect(buttons[n]->mapTo(f.im, QPoint(0, 0)), buttons[n]->size())));
			f.Click(buttons[n]);
			QCOMPARE(int(f.tilted.size()), n + 1);
			QVERIFY(f.tilted.back() == all[n].second);
			for (int m = 0; m < 4; ++m) QCOMPARE(buttons[m]->isChecked(), m == n);
			QVERIFY(buttons[n]->toolTip().startsWith("Tilt "));
		}
		QVERIFY(buttons[0]->y() < buttons[2]->y() && buttons[1]->x() < buttons[3]->x());
		f.Click(buttons[3]);
		QVERIFY(f.tilted.size() == 5 && f.tilted.back() == make_pair(0.f, 0.f) && !buttons[3]->isChecked());
		QVERIFY(f.HasMapFocus() && f.clicked.empty());
	}

	void RunningWEDTests::tiltArrowsStandOut_data()
	{
		QTest::addColumn<bool>("dark");
		QTest::newRow("light") << false;
		QTest::newRow("dark") << true;
	}
	void RunningWEDTests::tiltArrowsStandOut()									// from their button, whatever the map shows behind it: the Mac's dark buttons are see-through by themselves
	{
		QFETCH(bool, dark);
		struct Asked { ~Asked() { QGuiApplication::styleHints()->unsetColorScheme(); } } asked;
		QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
		if (APL) QTRY_COMPARE(QApplication::palette().color(QPalette::Window).lightness() < 128, dark);
		FrameWindow f;
		FRAME(f);
		const auto button = [&](Qt::ArrowType arrow)
		{
			for (QToolButton * b : f.im->findChildren<QToolButton *>()) if (b->arrowType() == arrow) return b;
			return static_cast<QToolButton *>(nullptr);
		};
		for (const char * map : { "white", "black", "photo" })
			for (auto [one, other] : { pair(Qt::UpArrow, Qt::DownArrow), pair(Qt::LeftArrow, Qt::RightArrow) })
			{
				QImage seen[2];
				for (int n = 0; n < 2; ++n)
				{
					QToolButton * b = button(n ? other : one);
					QVERIFY(b);
					seen[n] = QImage(b->size(), QImage::Format_RGB32);
					for (int y = 0; y < b->height(); ++y)
						for (int x = 0; x < b->width(); ++x)
						{
							const int light = ((x * 7 + y * 13) ^ (x * y / 9)) % 110;
							seen[n].setPixelColor(x, y, *map == 'p' ? QColor(90 + light, 100 + light, 70 + light / 2) : QColor(map));
						}
					b->render(&seen[n], QPoint(), QRegion(), QWidget::DrawChildren);
				}
				QCOMPARE(seen[0].size(), seen[1].size());
				int count[2] = {};								// where they differ, one shows its arrow and the other one its ground. The arrows of Fusion are small: 4 pixels
				double best = 1;
				for (int y = 0; y < seen[0].height(); ++y)
					for (int x = 0; x < seen[0].width(); ++x)
					{
						const QColor a = seen[0].pixelColor(x, y), b = seen[1].pixelColor(x, y);
						best = max(best, Contrast(a, b));
						if (Contrast(a, b) >= 3) ++count[a.lightness() < b.lightness()];
					}
				QVERIFY2(min(count[0], count[1]) >= 3, qPrintable(QString("%1: %2 and %3 pixels, contrast %4").arg(map).arg(count[0]).arg(count[1]).arg(best)));
			}
	}
	void RunningWEDTests::optionEditsLikeProperties()						// for each tool: a value from its widget is the one that code would set
	{
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.d->Save();
		const string before = doc.Content();
		set<int> kinds;
		int count = 0;
		QCOMPARE(NewSteps(doc, [&]
		{
			for (int t = 0; t < pane->CountTools(); ++t)
			{
				WED_MapToolNew * tool = pane->GetNthTool(t);
				if (!tool) continue;
				pane->SetCurrentTool(t);
				QTest::qWait(10);
				QCOMPARE(Shown(doc).isEmpty(), string(tool->GetToolName()) == "Marquee");
				for (int n = 0; n < tool->CountProperties(); ++n)
				{
					if (!WED_ToolOption::IsShown(tool, n)) continue;
					PropertyInfo_t info;
					PropertyVal_t old, want, now;
					PropertyDict_t dict;
					tool->GetNthPropertyInfo(n, info);
					tool->GetNthProperty(n, old);
					const QByteArray what = QByteArray(tool->GetToolName()) + ": " + info.prop_name.c_str();
					QWidget * control = ControlOf(doc, info.prop_name);
					QVERIFY2(control, what);
					QComboBox * list = qobject_cast<QComboBox *>(control);
					QLineEdit * field = qobject_cast<QLineEdit *>(control);
					want = old;
					QString typed;
					if (info.prop_kind == prop_Bool) want.int_val = !old.int_val;
					else if (field && info.prop_kind == prop_Int)		typed = QString::number(want.int_val = old.int_val == 3 ? 4 : 3);
					else if (field && info.prop_kind == prop_Double)	typed = QString::number(want.double_val = old.double_val == 5 ? 6 : 5);
					else if (field)										typed = QString::fromStdString(want.string_val = "new/one.obj");
					else if (list)
					{
						tool->GetNthPropertyDict(n, dict);
						for (auto& [value, name] : dict)			// one that isn't there, and has a name of its own
						{
							const bool is_old = info.prop_kind == prop_EnumSet ? old.set_val.count(value) : old.int_val == value;
							if (is_old || !name.second || list->findText(QString::fromStdString(name.first)) < 0) continue;
							typed = QString::fromStdString(name.first);
							want.int_val = value;
							want.set_val = { value };
							break;
						}
						if (typed.isEmpty()) { QCOMPARE(list->count(), 1); continue; }		// no runways
					}
					else											// a set of several, or a sign: the popups are tested above
					{
						QVERIFY2(qobject_cast<QToolButton *>(control), what);
						continue;
					}
					tool->SetNthProperty(n, want);
					tool->GetNthProperty(n, want);
					tool->SetNthProperty(n, old);
					pane->SyncOptions();

					if (QCheckBox * check = qobject_cast<QCheckBox *>(control))	check->click();
					else if (list)
					{
						list->setCurrentIndex(list->findText(typed));
						Q_EMIT list->activated(list->currentIndex());
					}
					else
					{
						field->setFocus();
						field->selectAll();
						doc.Type(typed.toUtf8());
						doc.Key(Qt::Key_Return);
					}
					QTest::qWait(1);
					tool->GetNthProperty(n, now);
					QVERIFY2(WED_SameValue(now, want), what);
					QVERIFY2(!WED_SameValue(now, old), what);
					tool->SetNthProperty(n, old);			// it can hide others
					pane->SyncOptions();
					QTest::qWait(1);
					kinds.insert(info.prop_kind);
					++count;
				}
			}
		}), QStringList());
		if (QTest::currentTestFailed()) return;
		QCOMPARE(kinds.size(), size_t(6));						// bool, enum, set, int, double, string
		QVERIFY2(count > 45, QByteArray::number(count));
		QVERIFY(doc.Content() == before && !doc.d->IsDirty());

		// Those that hide others
		ChooseTool(doc, "Taxi Routes");
		const QStringList all({ "Allowed Vehicles", "Oneway", "Runway", "Departure", "Arrival", "ILS", "Size", "Name", "Slop" });
		QTRY_COMPARE(Shown(doc).size(), all.size());
		for (const QString& name : all) QVERIFY2(Shown(doc).contains(name), qPrintable(name));
		QComboBox * vehicles = qobject_cast<QComboBox *>(ControlOf(doc, "Allowed Vehicles"));
		vehicles->setCurrentText("Ground Trucks");
		Q_EMIT vehicles->activated(vehicles->currentIndex());
		QTRY_COMPARE(Shown(doc), QStringList({ "Allowed Vehicles", "Oneway", "Name", "Slop" }));
		ChooseTool(doc, "Truck Parking");
		QTRY_COMPARE(Shown(doc), QStringList({ "Truck Type" }));
		QComboBox * type = qobject_cast<QComboBox *>(ControlOf(doc, "Truck Type"));
		type->setCurrentText("Baggage Train");
		Q_EMIT type->activated(type->currentIndex());
		QTRY_COMPARE(Shown(doc).size(), 2);
	}

	void RunningWEDTests::optionsFollowTheTool()								// whatever changes it
	{
		NEED_POPUPS();
		SetDefaultWindow(1400, 800);
		KeepSettings keep;
		ExtraLibrary extra({
			{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/t/photo.pol photo.pol\nEXPORT test/t/tiles.pol tiles.pol\n" },
			{ "photo.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP photo.png\nSCALE 10 10\n" },
			{ "tiles.pol",		"A\n850\nDRAPED_POLYGON\n\nTEXTURE photo.png\nSCALE 10 10\n" } });
		Doc doc = NewDoc();
		FILL(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		const auto text = [&](const char * name) { QLineEdit * f = qobject_cast<QLineEdit *>(ControlOf(doc, name)); return f ? f->text() : QString("no field"); };
		Library lib(doc);
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();

		// A click in the library, first with something half typed
		ChooseTool(doc, "Taxi Routes");
		EditOption(doc, "Name");
		doc.Type("B2");
		lib.Pick("three.fac");
		QCOMPARE(ToolName(doc), QString("Facades"));
		QTRY_COMPARE(text("Resource"), QString("test/b/three.fac"));
		QVERIFY(!ControlOf(doc, "Name"));
		QVERIFY(ToolButton(doc, "Facades")->isChecked());
		ChooseTool(doc, "Taxi Routes");
		QCOMPARE(OptionOf(doc, "Name").string_val, string("B2"));
		for (auto [name, on] : { pair("photo.pol", true), pair("tiles.pol", false), pair("photo.pol", true) })
		{
			lib.Pick(name);
			QCOMPARE(ToolName(doc), QString("Polygons"));
			QTRY_COMPARE(text("Resource"), QString("test/t/") + name);
			QCOMPARE(qobject_cast<QCheckBox *>(ControlOf(doc, "Use Texture Map - Orthophoto"))->isChecked(), on);
		}

		// What is picked wins over what is half typed in the same option
		ChooseTool(doc, "Facades");
		EditOption(doc, "Resource");
		doc.Type("half");
		pane->SetResource("test/b/three.fac", res_Facade);
		QCOMPARE(OptionOf(doc, "Resource").string_val, string("test/b/three.fac"));
		QTRY_COMPARE(text("Resource"), QString("test/b/three.fac"));
		ToolButton(doc, "Vertex")->click();
		QCOMPARE(OptionOf(doc, "Facades", "Resource").string_val, string("test/b/three.fac"));

		// The list of runways
		const auto runways = [&]
		{
			QStringList names;
			if (QComboBox * list = qobject_cast<QComboBox *>(ControlOf(doc, "Runway")))
				for (int n = 0; n < list->count(); ++n) if (list->itemText(n).contains('/')) names << list->itemText(n);
			return names;
		};
		ChooseTool(doc, "Taxi Routes");
		QTRY_VERIFY(ControlOf(doc, "Runway"));
		QCOMPARE(runways(), QStringList());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Runway("09/27", 42.0) + "]").c_str()), string());
		QTRY_COMPARE(runways(), QStringList("09/27"));
		QCOMPARE(AddTo(WED_GetWorld(doc.d), (R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Other"}, "children": [)" + Runway("18/36", 43.0) + "]}]").c_str()), string());
		doc.Select("Other");
		doc.w->HandleCommand(wed_EditApt);
		QTRY_COMPARE(runways(), QStringList("18/36"));
		doc.w->HandleCommand(gui_Undo);
		QTRY_COMPARE(runways(), QStringList("09/27"));

		// The unit
		gIsFeet = 0;
		pane->SyncOptions();
		ChooseTool(doc, "Facades");
		QTRY_COMPARE(text("Height"), QString("10.00"));
		gApplication->HandleCommand(gui_Prefs);
		QVERIFY(ShownDialog());
		ShownDialog()->findChild<QRadioButton *>("feet")->click();
		QTRY_COMPARE(text("Height"), QString("32.81"));
		QVERIFY(ControlOf(doc, "Height")->parentWidget()->findChild<QLabel *>()->text().contains("ft"));
		ShownDialog()->close();
		Front(doc);

#if HAS_GATEWAY
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		EditOption(doc, "Resource");
		doc.Type("half");
		Json::Value answer = mcp.Call("set_tool", R"({"name": "Facades", "props": {"Resource": "test/x.fac"}})");
		QCOMPARE(answer["props"]["Resource"].asString(), string("test/x.fac"));
		QCOMPARE(text("Resource"), QString("test/x.fac"));
		ToolButton(doc, "Vertex")->click();
		QCOMPARE(OptionOf(doc, "Facades", "Resource").string_val, string("test/x.fac"));

		// With a popup open
		ChooseTool(doc, "Taxi Routes");
		ShowOption(doc, "Departure");
		QVERIFY(!FindOption(doc, "Departure").isNull());
		{
			KeepPopup open;
			ClickOn(doc, ControlOf(doc, "Departure"));
			QVERIFY(PopupStays([] { return QApplication::activePopupWidget(); }));
		}
		answer = mcp.Call("set_tool", R"({"name": "Runway"})");
		if (answer["error"].asString() == "busy") QVERIFY(QApplication::activePopupWidget());	// a user is choosing
		else
		{
			QCOMPARE(answer["name"].asString(), string("Runway"));
			QVERIFY(!QApplication::activePopupWidget() && ControlOf(doc, "Surface"));
		}
		if (QApplication::activePopupWidget())
		{
			ChooseTool(doc, "Runway");
			QTRY_VERIFY(!QApplication::activePopupWidget() && ControlOf(doc, "Surface"));
		}
#endif
	}

	void RunningWEDTests::commitKeepsMapMode()
	{
		Doc doc = NewDoc();
		FILL(doc);
		for (int command : { wed_Map3D, wed_MapATC, wed_MapPavement, wed_MapSelection, wed_MapLights, wed_MapExclusions, wed_MapTexture })
		{
			doc.w->HandleCommand(command);
			const int mode = doc.w->GetMapPane()->GetTabFilterMode();
			doc.Select("Tower");
			for (int then : { gui_Clear, gui_Undo, gui_Redo, gui_Undo })
			{
				doc.w->HandleCommand(then);
				QTest::qWait(5);
				QCOMPARE(doc.w->GetMapPane()->GetTabFilterMode(), mode);
			}
		}
	}

	void RunningWEDTests::lettersAfterOptions()								// pick tools again, and don't search in the list
	{
		NEED_POPUPS();
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		const auto runway = [&]
		{
			ChooseTool(doc, "Runway");
			QTRY_VERIFY(!FindOption(doc, "Surface").isNull());
			WaitForFrame(doc);
		};
		runway();
		QComboBox * list = qobject_cast<QComboBox *>(ControlOf(doc, "Surface"));
		{
			KeepPopup open;
			ClickOn(doc, list);
			QVERIFY(PopupStays([&] { return QApplication::activePopupWidget() == list->view()->window(); }));
		}
		list->view()->setCurrentIndex(list->model()->index(1, 0));
		qt_handleKeyEvent(list->view()->window()->windowHandle(), QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
		QTRY_VERIFY(!QApplication::activePopupWidget() && HasFocus(ImplOf(doc.w)) && ImplOf(doc.w)->content->hasFocus());
		QCOMPARE(list->currentIndex(), 1);
		doc.Type("t");
		QCOMPARE(ToolName(doc), QString("Taxiway"));

		runway();
		ClickOn(doc, ControlOf(doc, "Center"));
		QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());
		doc.Type("t");
		QCOMPARE(ToolName(doc), QString("Taxiway"));

		ChooseTool(doc, "Facades");
		EditOption(doc, "Resource");
		doc.Type("t");
		QCOMPARE(ToolName(doc), QString("Facades"));
		doc.Key(Qt::Key_Return);
		QCOMPARE(OptionOf(doc, "Resource").string_val, string("t"));
		QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());
		doc.Type("t");
		QCOMPARE(ToolName(doc), QString("Taxiway"));

		Hierarchy(doc).Click("Hangar");
		QVERIFY(!ImplOf(doc.w)->content->hasFocus());
		ClickOn(doc, ToolButton(doc, "Runway"));
		QCOMPARE(ToolName(doc), QString("Runway"));
		doc.Type("t");
		QCOMPARE(ToolName(doc), QString("Taxiway"));
		QVERIFY(ToolButton(doc, "Taxiway")->isChecked());
	}

	void RunningWEDTests::sameToolAgain()									// drops what it had begun
	{
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		const string before = doc.Content();
		const QPoint c = ContentRect(ImplOf(doc.w)).center();
		const auto shape = [&](bool click)
		{
			for (QPoint at : { c, c + QPoint(80, 0) }) { QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at); QTest::qWait(QApplication::doubleClickInterval() / 4); }
			if (click) ClickOn(doc, ToolButton(doc, "Taxiway"));
			for (QPoint at : { c + QPoint(80, 80), c + QPoint(0, 80) }) QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			doc.Key(Qt::Key_Return);
		};
		ClickOn(doc, ToolButton(doc, "Taxiway"));
		QCOMPARE(ToolName(doc), QString("Taxiway"));
		shape(true);
		QVERIFY(doc.Content() == before);						// two points are no taxiway
		ClickOn(doc, ToolButton(doc, "Taxiway"));
		shape(false);
		QVERIFY(doc.Content() != before);						// four are
	}

	void RunningWEDTests::mapKeepsItsSize()									// with every tool
	{
		Doc doc = NewDoc();
		WED_MapPane * pane = doc.w->GetMapPane();
		QTest::qWait(300);
		const QRect rect = ContentRect(ImplOf(doc.w));
		for (int n = 0; n < pane->CountTools(); ++n)
		{
			if (!pane->GetNthTool(n)) continue;
			pane->SetCurrentTool(n);
			QTest::qWait(30);
			QCOMPARE(ContentRect(ImplOf(doc.w)), rect);
		}
	}

	void RunningWEDTests::besideTheWorldIsGrey()								// also in a light theme, as the map's texts are white
	{
		Doc doc = NewDoc();
		doc.w->HandleCommand(wed_ZoomWorld);
		QOpenGLWidget * canvas = qobject_cast<QOpenGLWidget *>(ImplOf(doc.w)->content);
		QVERIFY(canvas);
		const QImage image = canvas->grabFramebuffer();
		for (int y : { image.height() / 6, image.height() * 5 / 6 })		// the map is higher than the world there
		{
			const QColor c = image.pixelColor(image.width() / 2, y);
			QVERIFY2(c.lightness() > 20 && c.lightness() < 130, qPrintable(QString("row %1 of %2: %3").arg(y).arg(image.height()).arg(c.name())));
		}
	}

	void RunningWEDTests::mapWithoutScroller_data()
	{
		QTest::addColumn<bool>("airport");
		QTest::addColumn<bool>("least");
		QTest::newRow("empty") << false << false;
		QTest::newRow("airport") << true << false;
		QTest::newRow("airport, least window") << true << true;
	}
	void RunningWEDTests::mapWithoutScroller()								// the first frame with the map that a user sees shows the world, and the map fills its area
	{
		QFETCH(bool, airport);
		QFETCH(bool, least);
		Doc doc = NewDoc();
		if (airport) { FILL(doc); }
		doc.d->Save();
		const string file = doc.File();
		CloseAll();
		SetPrefs(file, { { "map/world_map_vis", "1" } });
		if (least) SetPrefs(file, { { "window/width", "100" }, { "window/height", "100" } });

		mStart->OpenPackage(doc.name);
		WED_StartWindow::GetNthOpenDocument(0, doc.d, doc.w, doc.name);
		QOpenGLWidget * canvas = qobject_cast<QOpenGLWidget *>(ImplOf(doc.w)->content);
		QVERIFY(canvas);
		const std::chrono::steady_clock::time_point never;
		QVERIFY(DrawnAt(*doc.w) == never);
		// Qt has just put this frame on the screen, and it is still in the framebuffer. grabFramebuffer would draw a new one.
		double first = -1;
		QObject context;
		connect(canvas, &QOpenGLWidget::frameSwapped, &context, [&]
		{
			if (first >= 0 || DrawnAt(*doc.w) == never) return;			// before the window is ready its frames have only the colour of a window
			canvas->makeCurrent();
			const QSize pixels = canvas->size() * canvas->devicePixelRatioF();
			QImage image(pixels, QImage::Format_RGBA8888);
			glPixelStorei(GL_PACK_ALIGNMENT, 1);
			glReadPixels(0, 0, pixels.width(), pixels.height(), GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
			XQt_MakeSharedCurrent();
			image = image.flipped(Qt::Vertical);
			image.setDevicePixelRatio(canvas->devicePixelRatioF());
			first = World(doc, image);
		});
		QTRY_VERIFY(first >= 0);
		QVERIFY2(first > 0.5, QByteArray::number(first));
		Front(doc);

		WED_Map * map = doc.w->GetMapPane()->GetMap();
		const auto fills = [&]
		{
			int b[4], c[4];
			map->GetBounds(b);
			static_cast<GUI_Pane *>(doc.w)->GetBounds(c);
			const QSize content = ImplOf(doc.w)->content->size();
			return equal(b, b + 4, c) && b[0] == 0 && b[1] == 0 && b[2] == content.width() && b[3] == content.height();
		};
		const auto see = [&]
		{
			double v[4];
			map->GetMapVisibleBounds(v[0], v[1], v[2], v[3]);
			return v[0] < v[2] && v[1] < v[3] && std::isfinite(v[0] + v[1] + v[2] + v[3]);
		};
		QTRY_VERIFY(fills());
		QVERIFY(see());
		int b[4];
		map->GetBounds(b);
		int flat[4] = { b[0], b[1], b[2], b[1] };
		map->SetBounds(flat);
		doc.w->GetMapPane()->ZoomShowAll();
		QVERIFY(see());
		map->SetBounds(b);
		doc.w->GetMapPane()->ZoomShowAll();
		QVERIFY(see());
		const double again = World(doc, canvas->grabFramebuffer());
		QVERIFY2(again > 0.5, QByteArray::number(again));
		if (!least)
		{
			doc.w->Resize(900, 600);
			QTRY_VERIFY(fills());
			ImplOf(doc.w)->findChild<QDockWidget *>("library")->close();
			QTest::qWait(50);
			QTRY_VERIFY(fills() && see());
		}
	}

	void RunningWEDTests::viewStaysTheSame_data()
	{
		QTest::addColumn<QSize>("window");
		QTest::newRow("wide") << QSize(1400, 600);
		QTest::newRow("high") << QSize(800, 900);
	}
	void RunningWEDTests::viewStaysTheSame()									// after save, close and open, and for new packages
	{
		QFETCH(QSize, window);
		SetDefaultWindow(window.width(), window.height());
		struct View { double lon, lat, ppm; };
		const auto view = [](const Doc& doc)
		{
			WED_Map * map = doc.w->GetMapPane()->GetMap();
			double l, b, r, t;
			map->GetPixelBounds(l, b, r, t);
			return View{ map->XPixelToLon((l + r) / 2), map->YPixelToLat((b + t) / 2), map->GetPPM() };
		};
		const auto same = [](const View& a, const View& b)			// the file has 6 decimals
		{
			const bool is = fabs(a.lon - b.lon) < 1.1e-6 && fabs(a.lat - b.lat) < 1.1e-6 && fabs(a.ppm / b.ppm - 1) < 0.003;
			if (!is) qWarning("%f %f %g, not %f %f %g", b.lon, b.lat, b.ppm, a.lon, a.lat, a.ppm);
			return is;
		};
		Doc doc = NewDoc();
		WED_MapPane * pane = doc.w->GetMapPane();
		WED_Map * map = pane->GetMap();
		pane->ZoomShowAll();
		const View world = view(doc);

		struct { double lon, lat, zoom; } places[] = { { 0, 0, 1 }, { 60, 40, 1 }, { -170, 0, 1.2 }, { 10, 50, 1.7 }, { 10, 50, 3 }, { 100, -89, 1.5 }, { 100, 89, 100 },
			{ 179.9, 0.001, 1000 }, { -71, 42, 5000 }, { 10, 78, 200000 }, { -71, 0, 200000 } };		// the last show about 100 m
		for (auto& p : places)
		{
			map->ZoomShowArea(p.lon - 180 / p.zoom, p.lat - 90 / p.zoom, p.lon + 180 / p.zoom, p.lat + 90 / p.zoom);
			const View before = view(doc);
			for (int n = 0; n < 10; ++n)
			{
				pane->ToPrefs(doc.d);
				map->ZoomShowArea(1, 1, 2, 2);
				pane->FromPrefs(doc.d);
			}
			QVERIFY2(same(before, view(doc)), qPrintable(QString("%1 %2, zoom %3").arg(p.lon).arg(p.lat).arg(p.zoom)));
			pane->CenterOnPoint(Point2(20, 30));
			QVERIFY(same({ 20, 30, before.ppm }, view(doc)));
		}

		pane->ZoomShowAll();
		for (int n = 0; n < 2; ++n)
		{
			doc.d->Save();
			CloseAll();
			Open(doc);
			QVERIFY(same(world, view(doc)));
		}
		const string file = doc.File();
		CloseAll();
		Doc other;
		other.name = NewPackage();
		gPackageMgr->Rescan();
		Open(other);
		QVERIFY(same(world, view(other)));
		CloseAll();
		SetPrefs(file, { { "map/west", "-1435" }, { "map/east", "1435" }, { "map/south", "-90" }, { "map/north", "90" } });		// from an older WED
		Open(doc);
		QVERIFY(same(world, view(doc)));
	}

	void RunningWEDTests::cornerButtonsTilt()
	{
		SetDefaultWindow(1000, 700);
		Doc doc = NewDoc();
		FILL(doc);
		QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, "Resource", ValueFor(doc.Find("Hangar"), "Resource", "test/b/three.fac")));
		QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, "Height", ValueFor(doc.Find("Hangar"), "Height", "20")));
		doc.Select("Hangar");
		doc.w->GetMapPane()->ZoomShowSel(1.5);
		doc.w->HandleCommand(gui_SelectNone);
		doc.w->HandleCommand(wed_Map3D);
		QOpenGLWidget * canvas = qobject_cast<QOpenGLWidget *>(ImplOf(doc.w)->content);
		QVERIFY(canvas);
		const auto look = [&] { return canvas->grabFramebuffer().convertToFormat(QImage::Format_RGBA8888); };		// without the buttons on it
		const auto same = [](const QImage& a, const QImage& b)		// but for rounding: at a scale of 1.5 one pixel differed by 1
		{
			return a.size() == b.size() && equal(a.constBits(), a.constBits() + a.sizeInBytes(), b.constBits(), [](int p, int q) { return abs(p - q) <= 2; });
		};
		vector<QImage> all({ look() });
		QVERIFY(!all[0].isNull());
		for (const char * name : { "Tilt up", "Tilt left", "Tilt right", "Tilt down" })
		{
			QVERIFY(ToolButton(doc, name));
			ClickOn(doc, ToolButton(doc, name));
			all.push_back(look());
		}
		for (size_t n = 0; n < all.size(); ++n)
			for (size_t m = 0; m < n; ++m) QVERIFY2(!same(all[n], all[m]), QByteArray::number(int(n)) + " and " + QByteArray::number(int(m)));
		ClickOn(doc, ToolButton(doc, "Tilt down"));				// again: from above
		QVERIFY(same(look(), all[0]));
	}

	void RunningWEDTests::cornerLeavesTheMapTheRest()						// what is no button there
	{
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		const QRect up = QRect(ToolButton(doc, "Tilt up")->mapTo(im, QPoint()), ToolButton(doc, "Tilt up")->size()), left = QRect(ToolButton(doc, "Tilt left")->mapTo(im, QPoint()), ToolButton(doc, "Tilt left")->size());
		const QPoint gap(left.center().x(), up.center().y());
		QCOMPARE(im->childAt(gap), im->content);
		for (const char * name : { "Tilt up", "Tilt left", "Tilt right", "Tilt down" })
		{
			const QWidget * button = ToolButton(doc, name);
			for (QPoint at : { button->rect().topLeft(), button->rect().bottomRight() }) QCOMPARE(im->childAt(button->mapTo(im, at)), button);
		}
		double before[4], after[4];
		doc.w->GetMapPane()->GetMap()->GetMapVisibleBounds(before[0], before[1], before[2], before[3]);
		QTest::wheelEvent(doc.Window(), gap, QPoint(0, 120));
		doc.w->GetMapPane()->GetMap()->GetMapVisibleBounds(after[0], after[1], after[2], after[3]);
		QVERIFY(after[2] - after[0] < before[2] - before[0]);
		ChooseTool(doc, "Ramp Start");
		const string content = doc.Content();
		Click(doc, gap);
		QVERIFY(doc.Content() != content);
	}

	void RunningWEDTests::optionRedrawsMap()									// "Show Node Numbers" is seen at once
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Taxi");
		doc.w->GetMapPane()->ZoomShowSel(1.5);
		QTRY_VERIFY(!FindOption(doc, "Show Node Numbers").isNull());
		Paints paints;
		ImplOf(doc.w)->content->installEventFilter(&paints);
		QVERIFY(WaitUntilStill({ &paints }));
		qobject_cast<QCheckBox *>(ControlOf(doc, "Show Node Numbers"))->click();
		QTRY_VERIFY(paints.count);
	}
	void	RunningWEDTests::AllAirlines(WED_Thing * in, QStringList& all)	// of the ramp starts
	{
		const int n = in->FindProperty("Airlines");
		PropertyVal_t val;
		if (n != -1) { in->GetNthProperty(n, val); all << QString::fromStdString(val.string_val); }
		for (int c = 0; c < in->CountChildren(); ++c) AllAirlines(in->GetNthChild(c), all);
	}
	string	RunningWEDTests::Taken(const Doc& doc, const char * name, const char * text)		// what the current tool makes of a text. It keeps its own
	{
		WED_MapToolNew * tool = ToolOf(doc);
		const int n = tool->FindProperty(name);
		PropertyVal_t old, val;
		tool->GetNthProperty(n, old);
		val = old;
		val.string_val = text;
		tool->SetNthProperty(n, val);
		tool->GetNthProperty(n, val);
		tool->SetNthProperty(n, old);
		return val.string_val;
	}
	void RunningWEDTests::typedOptionIsUsed_data()
	{
		QTest::addColumn<QString>("then");
		for (const char * then : { "click", "agent's click", "agent's click behind another window", "Ctrl+S", "another tool" }) QTest::newRow(then) << then;
	}
	void RunningWEDTests::typedOptionIsUsed()								// without Return, also for what the next click makes
	{
		QFETCH(QString, then);
		SetDefaultWindow(1400, 800);
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		ChooseTool(doc, "Ramp Start");
		const string want = Taken(doc, "Airlines", "BAW");
		QVERIFY(!want.empty() && OptionOf(doc, "Airlines").string_val != want);
		QStringList before, after;
		AllAirlines(doc.d->GetRoot(), before);
		const QPoint middle = ContentRect(ImplOf(doc.w)).center();
		if (then.startsWith("agent"))
		{
#if HAS_GATEWAY
			MCP mcp(mStart);
			QVERIFY(mcp.port);
			const auto click = [&](QPoint at) { return mcp.Call("mouse", "{\"space\": \"full\", \"doc\": \"" + doc.name + "\", \"points\": [{\"x\": " + to_string(at.x()) + ", \"y\": " + to_string(at.y()) + "}]}"); };
			QTRY_VERIFY(!FindOption(doc, "Airlines").isNull());
			Doc other;
			if (then.contains("behind")) { other = NewDoc(); Front(other); }
			QVERIFY(!click(FindOption(doc, "Airlines")).isMember("error"));
			for (const char * key : { "B", "A", "W" })
			{
				const Json::Value r = mcp.Call("key", string("{\"key\": \"") + key + "\", \"modifiers\": [\"shift\"], \"doc\": \"" + doc.name + "\"}");
				QVERIFY2(r["handled"].asBool(), r.toStyledString().c_str());
			}
			QCOMPARE(qobject_cast<QLineEdit *>(ControlOf(doc, "Airlines"))->text(), QString("BAW"));
			QVERIFY(OptionOf(doc, "Airlines").string_val != want);
			QVERIFY(!click(middle).isMember("error"));
#else
			QSKIP("no MCP server in this build");
#endif
		}
		else
		{
			EditOption(doc, "Airlines");
			doc.Type("BAW");
			QVERIFY(OptionOf(doc, "Airlines").string_val != want);
			if (then == "click")		Click(doc, middle);
			if (then == "Ctrl+S")		doc.Key(Qt::Key_S, Qt::ControlModifier);
			if (then == "another tool")	ClickOn(doc, ToolButton(doc, "Runway"));
		}
		AllAirlines(doc.d->GetRoot(), after);
		if (then.contains("click"))
		{
			QCOMPARE(after.size(), before.size() + 1);
			QCOMPARE(after.count(QString::fromStdString(want)), before.count(QString::fromStdString(want)) + 1);
		}
		else QCOMPARE(after, before);
		if (then == "Ctrl+S")		QCOMPARE(Attribute(ReadFile(doc.File()), "map_Ramp Start_Airlines"), want);
		if (then == "another tool")	QCOMPARE(ToolName(doc), QString("Runway"));
		QCOMPARE(OptionOf(doc, "Ramp Start", "Airlines").string_val, want);
	}

	void RunningWEDTests::closeWithOpenOption_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<QString>("what");
		QTest::addColumn<bool>("changed");						// the document
		for (const char * how : { "close box", "agent", "quit" })
			for (const char * what : { "typed", "popup", "new options" })
				for (bool changed : { false, true }) QTest::addRow("%s, %s%s", how, what, changed ? ", changed" : "") << how << what << changed;
	}
	void RunningWEDTests::closeWithOpenOption()								// An option doesn't change the document. If that is saved, it goes with it, as one that was entered with Return.
	{
		QFETCH(QString, how);
		QFETCH(QString, what);
		QFETCH(bool, changed);
		NEED_POPUPS();
		SetDefaultWindow(1400, 800);
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Runway("09/27", 42.0) + "]").c_str()), string());		// for Departure
		doc.d->Save();
		const char * tool = what == "typed" ? "Ramp Start" : "Taxi Routes", * option = what == "typed" ? "Airlines" : what == "popup" ? "Departure" : "Allowed Vehicles";
		const PropertyVal_t old = OptionOf(doc, tool, option);
		if (changed) WED_WriteProperty({ doc.Find("Tower") }, "Name", ValueFor(doc.Find("Tower"), "Name", "Changed"));
		QCOMPARE(doc.d->IsDirty(), changed);
		QTRY_VERIFY(!FindOption(doc, option).isNull());
		KeepPopup keep;
		if (what == "typed")
		{
			EditOption(doc, option);
			doc.Type("BAW");
		}
		else if (what == "popup")
		{
			ClickOn(doc, ControlOf(doc, option));
			QVERIFY(PopupStays([] { return OptionWindow::In<QListWidget>(); }));
			OptionWindow::Tick(0);
			QVERIFY(doc.w->HasTyped());
			QVERIFY(OptionWindow::List());
		}
		else qobject_cast<QComboBox *>(ControlOf(doc, option))->setCurrentText("Ground Trucks");		// no event loop from here on
		QCOMPARE(WED_SameValue(OptionOf(doc, option), old), what != "new options");
		keep.Stop();

		if (changed) sSaveAnswers = { close_Save };
		if (how == "close box")		CloseBox(doc.w);
		else if (how == "quit")		QVERIFY(WED_Document::TryCloseAll());
		else
		{
#if HAS_GATEWAY
			MCP mcp(mStart);
			QVERIFY(mcp.port);
			const Json::Value r = mcp.Call("close_document", "{\"doc\": \"" + doc.name + (changed ? "\", \"if_dirty\": \"save\"}" : "\"}"));
			QVERIFY2(!r.isMember("error"), r.toStyledString().c_str());
#else
			QSKIP("no MCP server in this build");
#endif
		}
		QTRY_VERIFY(!doc.IsOpen());
		QVERIFY(!OptionWindow::List() && !XWin::IsBusy());
		QCOMPARE(sSavePrompts, changed && how != "agent" ? 1 : 0);

		mStart->OpenPackage(doc.name);
		WED_StartWindow::GetNthOpenDocument(0, doc.d, doc.w, doc.name);
		QCOMPARE(!WED_SameValue(OptionOf(doc, tool, option), old), changed);
	}

	void RunningWEDTests::undoLeavesOptions()								// they aren't in the document
	{
		SetDefaultWindow(1400, 800);
		DefaultOptions defaults;
		Doc doc = NewDoc();
		FILL(doc);
		const string before = doc.Content();
		WED_WriteProperty({ doc.Find("Tower") }, "Name", ValueFor(doc.Find("Tower"), "Name", "Changed"));
		ChooseTool(doc, "Ramp Start");
		const string want = Taken(doc, "Airlines", "BAW");
		EditOption(doc, "Airlines");
		doc.Type("BAW");
		doc.w->FocusContent();
		QVERIFY(doc.Content() != before);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(doc.Content() == before);
		QCOMPARE(OptionOf(doc, "Airlines").string_val, want);
		QCOMPARE(qobject_cast<QLineEdit *>(ControlOf(doc, "Airlines"))->text(), QString::fromStdString(want));
	}

	void RunningWEDTests::mapModes()											// each has a command and a line in the View menu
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

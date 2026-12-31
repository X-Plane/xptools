// Tests of WED: MCP. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void WEDTests::agentDoubleClicks()					// the clicks of the MCP server don't pass through Qt, so the window has a rule of its own for them
	{
		struct Pane : public GUI_Pane {
			int		MouseDown(int, int, int) override		{ doubles += IsDoubleClickNow(press); return 1; }
			int		press = 0, doubles = 0;
		};
		TestWindow w;
		Pane pane;
		QTRY_VERIFY(w.mImpl->ready);
		pane.SetBounds(0, 0, 400, 300);
		pane.SetParent(&w);
		pane.Show();
		const auto click = [&](int x, int y, int drag = 0)
		{
			w.SynthMouse(GUI_Window::synth_down, x, y, 0);
			if (drag)
				for (int to : { x + drag, x }) w.SynthMouse(GUI_Window::synth_drag, to, y, 0);
			w.SynthMouse(GUI_Window::synth_up, x, y, 0);
		};
		const auto doubles = [&] { const int n = pane.doubles; pane.doubles = 0; return n; };

		click(150, 150); click(151, 151);
		QCOMPARE(doubles(), 1);
		click(151, 151);										// the third one is a first one again
		QCOMPARE(doubles(), 0);
		click(250, 150); QTest::qWait(QApplication::doubleClickInterval() + 50); click(250, 150);
		QCOMPARE(doubles(), 0);
		click(150, 150); click(150, 160);
		QCOMPARE(doubles(), 0);
		click(50, 50, 30); click(50, 50);						// a drag that comes back
		QCOMPARE(doubles(), 0);
	}

	void RunningWEDTests::agentSeesMinimizedWindow()							// as it is now, though the system draws nothing of it
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		const auto look = [&](const char * region)
		{
			const QString path = QDir(sScratch).filePath("minimized.png");
			const Json::Value r = mcp.Call("capture_screenshot", string("{\"max_width\": 0, \"region\": \"") + region + "\", \"path\": \"" + path.toStdString() + "\"}");
			if (r.isMember("error")) qWarning("%s", r.toStyledString().c_str());
			QImage image(path);
			QFile::remove(path);
			return image;
		};
		const QImage window = look("window"), full = look("full");
		QVERIFY(!window.isNull() && !full.isNull());
		ImplOf(doc.w)->showMinimized();
		QTRY_VERIFY(ImplOf(doc.w)->isMinimized());
		QTest::qWait(300);
		QCOMPARE(look("window").size(), window.size());
		QCOMPARE(look("full").size(), full.size());
		doc.Select("Taxi");
		doc.w->GetMapPane()->ZoomShowSel(1.5);
		const QImage now = look("window");
		QVERIFY(now.size() == window.size() && now != window);
#endif
	}

	void RunningWEDTests::agentClicksRoundTheMap()							// tools, options and the buttons on the map, in both ways to count
	{
#if HAS_GATEWAY
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		const string before = doc.Content();
		const auto send = [&](const char * action, QPoint at, bool full, QPoint to = QPoint())
		{
			const QPoint origin = full ? QPoint(0, 0) : ContentRect(ImplOf(doc.w)).topLeft();
			const auto point = [&](QPoint p) { return "{\"x\": " + to_string(p.x() - origin.x()) + ", \"y\": " + to_string(p.y() - origin.y()) + "}"; };
			return mcp.Call("mouse", string(R"({"action": ")") + action + R"(", "space": ")" + (full ? "full" : "canvas") + R"(", "points": [)" + point(at) + (to.isNull() ? "" : ", " + point(to)) + "]}");
		};
		const auto middle = [&](const QWidget * w) { return w->mapTo(ImplOf(doc.w), w->rect().center()); };
		QToolButton * tilt = ToolButton(doc, "Tilt up");
		for (bool full : { false, true, false })
		{
			const bool was = tilt->isChecked();
			QVERIFY(!send("click", middle(tilt), full).isMember("error"));
			QCOMPARE(tilt->isChecked(), !was);
			QCOMPARE(send("drag", middle(tilt), full, ContentRect(ImplOf(doc.w)).center())["error"].asString(), string("not_possible"));
			QVERIFY(!XWin::IsBusy());
		}
		QVERIFY(!send("click", middle(ToolButton(doc, "Runway")), true).isMember("error"));
		QCOMPARE(ToolName(doc), QString("Runway"));
		const bool was = OptionOf(doc, "Center").int_val;
		QVERIFY(!send("click", QPoint(ControlOf(doc, "Center")->mapTo(ImplOf(doc.w), QPoint(8, ControlOf(doc, "Center")->height() / 2))), true).isMember("error"));
		QCOMPARE(bool(OptionOf(doc, "Center").int_val), !was);
		QCOMPARE(send("click", middle(ControlOf(doc, "Surface")), true)["error"].asString(), string("not_possible"));		// a list
		QVERIFY(!QApplication::activePopupWidget());
		QVERIFY(doc.Content() == before);

		mcp.Call("set_tool", R"({"name": "Tower Viewpoint"})");
		QVERIFY(!send("click", ContentRect(ImplOf(doc.w)).center(), false).isMember("error"));			// the map gets the others
		QVERIFY(doc.Content() != before);
#endif
	}

	void RunningWEDTests::mcpLeavesDialogsToTheUser_data()
	{
		QTest::addColumn<int>("button");
		QTest::newRow("Save") << int(close_Save);
		QTest::newRow("Discard") << int(close_Discard);
		QTest::newRow("Cancel") << int(close_Cancel);
	}
	void RunningWEDTests::mcpLeavesDialogsToTheUser()						// with the server on, the user closes a changed document
	{
#if HAS_GATEWAY
		QFETCH(int, button);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		const auto file = doc.File();								// the document is gone later
		const string saved = ReadFile(file);
		WED_WriteProperty({ doc.Find("Tower") }, "Name", ValueFor(doc.Find("Tower"), "Name", "Changed"));
		QVERIFY(doc.d->IsDirty());
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		QVERIFY(!mcp.Call("set_dialog_answers", R"({"answers": [{"answer": "discard"}, {"kind": "save_discard", "answer": "discard"}]})").isMember("error"));

		const int logged = mcp.Call("get_alerts")["alerts"].size();
		bool pinged = false;
		string busy = "not asked";
		int boxes = 0;
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible() || !box->isWindow()) return;
			watch.stop();
			++boxes;
			if (button == close_Cancel)						// only once, as it takes 10 seconds
			{
				pinged = mcp.Ask("ping", "{}").isObject();
				const Json::Value state = mcp.Call("get_state");
				busy = state["error"].asString() + (state["message"].asString().find("dialog") == string::npos ? ", without a reason" : "");
			}
			for (QAbstractButton * b : box->buttons())
				if (box->buttonRole(b) == (button == close_Save ? QMessageBox::AcceptRole : button == close_Discard ? QMessageBox::DestructiveRole : QMessageBox::RejectRole)) b->click();
		});
		connect(&watch, &QTimer::timeout, WakeLoops);
		watch.start(50);
		const bool native = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
		if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);		// see renameAsks
		CloseBox(doc.w);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native);
		QCOMPARE(boxes, 1);
		if (button == close_Cancel)
		{
			QVERIFY(pinged);
			QCOMPARE(busy, string("busy"));
			QVERIFY(doc.IsOpen() && doc.d->IsDirty());
		}
		else QTRY_VERIFY(!doc.IsOpen());
		QVERIFY(!saved.empty());
		QCOMPARE(ReadFile(file).find("Changed") != string::npos, button == close_Save);
		if (button != close_Save) QVERIFY(ReadFile(file) == saved);
		QCOMPARE(mcp.Queued(), 2);
		QCOMPARE(int(mcp.Call("get_alerts")["alerts"].size()), logged);
#endif
	}

	void RunningWEDTests::mcpLeavesClosingToTheUser_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "close box", "Ctrl+W", "Exit" }) QTest::newRow(how) << how;
	}
	void RunningWEDTests::mcpLeavesClosingToTheUser()						// while a job is current, but WED is in its event loop
	{
#if HAS_GATEWAY
		QFETCH(QString, how);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		WED_WriteProperty({ doc.Find("Tower") }, "Name", ValueFor(doc.Find("Tower"), "Name", "Changed"));
		Front(doc);
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		QVERIFY(!mcp.Call("set_dialog_answers", R"({"answers": [{"kind": "save_discard", "answer": "discard"}]})").isMember("error"));

		int boxes = 0;
		bool closed = false;
		QTimer watch, close;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			++boxes;
			box->escapeButton()->click();
		});
		connect(&watch, &QTimer::timeout, WakeLoops);
		watch.start(20);
		const auto native = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had); });
		if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
		connect(&close, &QTimer::timeout, [&]
		{
			if (closed || !gPlatformModalHooks) return;			// the tool has replied, and its result isn't delivered yet
			closed = true;
			close.stop();
			if (how == "close box")		CloseBox(doc.w);
			else if (how == "Ctrl+W")	doc.Key(Qt::Key_W, Qt::ControlModifier);
			else						doc.w->DispatchHandleCommand(gui_Quit);		// it has no key: Ctrl+Q is Orthogonalize
		});
		close.start(1);
		const Json::Value r = mcp.Call("get_state");
		QVERIFY(closed);
		QTRY_COMPARE(boxes, 1);
		QVERIFY(doc.IsOpen() && doc.d->IsDirty());
		QVERIFY2(!r.isMember("error") && !r.isMember("alerts"), r.toStyledString().c_str());
		QCOMPARE(mcp.Queued(), 1);
#endif
	}

	void RunningWEDTests::mcpGestureIsNotInterrupted_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<bool>("changed");
		for (const char * how : { "close box", "Ctrl+W", "server stops" })
			for (bool changed : { false, true }) QTest::addRow("%s, %s", how, changed ? "changed" : "clean") << how << changed;
	}
	void RunningWEDTests::mcpGestureIsNotInterrupted()						// between the press and the release of the agent's mouse. Until that is there, all commands of WED only wait
	{
#if HAS_GATEWAY
		QFETCH(QString, how);
		QFETCH(bool, changed);
		Doc other = NewDoc();
		FILL(other);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		if (changed) WED_WriteProperty({ doc.Find("Tower") }, "Name", ValueFor(doc.Find("Tower"), "Name", "Changed"));
		QCOMPARE(doc.d->IsDirty(), changed);
		RoomForMap(doc);
		Front(doc);
		LogCatcher log;
		Json::Value r;
		int boxes = 0, after = 0;
		bool done = false, dragging = false;
		{
			MCP mcp(mStart);
			QVERIFY(mcp.port);
			mcp.Call("set_dialog_answers", R"({"answers": [{"kind": "save_discard", "answer": "cancel"}]})");
			QTimer watch, act;
			connect(&watch, &QTimer::timeout, [&]
			{
				QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (!box || !box->isVisible()) return;
				if (!boxes++) after = !doc.d->GetUndoMgr()->IsCommandOpen();
				for (QAbstractButton * b : box->buttons())
					if (box->buttonRole(b) == QMessageBox::DestructiveRole) b->click();
			});
			connect(&watch, &QTimer::timeout, WakeLoops);
			watch.start(20);
			const auto native = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had); });
			if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
			connect(&act, &QTimer::timeout, [&]
			{
				if (done || !gApplication->IsDeferring()) return;
				done = true;
				act.stop();
				if (how == "close box")		CloseBox(doc.w);
				else if (how == "Ctrl+W")	doc.Key(Qt::Key_W, Qt::ControlModifier);
				else						WED_MCP_Stop();
				dragging = doc.IsOpen() && gApplication->IsDeferring();
			});
			act.start(1);
			r = mcp.Call("mouse", R"({"action": "drag", "steps": 30, "points": [{"x": 200, "y": 200}, {"x": 260, "y": 240}, {"x": 220, "y": 260}], "doc": ")" + doc.name + "\"}");
			QVERIFY(done);
			QCOMPARE(dragging, how != "server stops");
			if (how != "server stops")
			{
				QVERIFY2(!r.isMember("error"), r.toStyledString().c_str());
				QCOMPARE(r["events"].asInt(), 62);
				QTRY_VERIFY(!doc.IsOpen());
				QVERIFY(boxes == after && (boxes || !changed));		// only the user is asked, and after the gesture
				QCOMPARE(mcp.Queued(), 1);
			}
			else QVERIFY(doc.IsOpen() && !boxes);
		}
		QVERIFY(!gApplication->IsDeferring() && !XWin::IsBusy());
		QVERIFY(!log.Text().contains("E/MCP"));
		Front(other);
		SelectThings(other, { "Tower" });
		QVERIFY(NewSteps(other, [&] { other.w->DispatchHandleCommand(gui_Clear); }).size() == 1 && !other.Find("Tower"));
#endif
	}

	void RunningWEDTests::mcpGestureWaitsForTheUser_data()
	{
		QTest::addColumn<bool>("answers");
		QTest::addColumn<bool>("moves");						// the map, before the answer
		QTest::newRow("answered") << true << false;
		QTest::newRow("not answered") << false << false;
		QTest::newRow("the map has moved") << true << true;
	}
	void RunningWEDTests::mcpGestureWaitsForTheUser()						// who has closed a changed document between the tool's begin and the press
	{
#if HAS_GATEWAY
		QFETCH(bool, answers);
		QFETCH(bool, moves);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		WED_Thing * tower = doc.Find("Tower");
		WED_WriteProperty({ tower }, "Name", ValueFor(tower, "Name", "Changed"));
		SelectThings(doc, { });
		RoomForMap(doc);
		Front(doc);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		Point2 place;
		dynamic_cast<IGISPoint *>(tower)->GetLocation(gis_Geo, place);
		map->ZoomShowArea(place.x() - 0.004, place.y() - 0.004, place.x() + 0.004, place.y() + 0.004);
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		int boxes = 0;
		bool closed = false, pressed = false;
		QElapsedTimer open;
		QTimer watch, act;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			if (!boxes++)
			{
				open.start();
				if (moves) map->PanPixels(0, 0, 90, 60);
			}
			pressed |= gApplication->IsDeferring();
			if (open.elapsed() > (answers ? 300 : 12000)) box->escapeButton()->click();
		});
		connect(&watch, &QTimer::timeout, WakeLoops);
		watch.start(20);
		const auto native = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had); });
		if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
		connect(&act, &QTimer::timeout, [&]
		{
			if (closed || !gPlatformModalHooks) return;			// the tool has begun
			closed = true;
			act.stop();
			QVERIFY(!gApplication->IsDeferring());
			CloseBox(doc.w);
		});
		act.start(0);
		std::ostringstream click;
		click << std::setprecision(17) << R"({"points": [{"lat": )" << place.y() << R"(, "lon": )" << place.x() << R"(}], "doc": ")" << doc.name << "\"}";
		const Json::Value r = mcp.Call("mouse", moves ? click.str() : R"({"action": "drag", "points": [{"x": 200, "y": 200}, {"x": 260, "y": 240}], "doc": ")" + doc.name + "\"}");
		QVERIFY(closed && boxes > 1 && doc.IsOpen());
		QVERIFY(!pressed);
		if (moves)
		{
			QVERIFY2(!r.isMember("error"), r.toStyledString().c_str());
			vector<ISelectable *> selected;
			WED_GetSelect(doc.d)->GetSelectionVector(selected);
			QVERIFY(selected.size() == 1 && selected[0] == tower);
		}
		else if (answers)	QVERIFY2(!r.isMember("error") && r["events"].asInt() == 6, r.toStyledString().c_str());
		else				QCOMPARE(r["error"].asString(), string("busy"));
		QTRY_VERIFY(!XWin::IsBusy() && !gApplication->IsDeferring());
		QVERIFY(!mcp.Call("get_state").isMember("error"));
#endif
	}

	void RunningWEDTests::mcpKeepsTheWorldsName()							// WED finds the world, the selection and the choices by their names. So nothing leads to the last two, or beside them.
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		Front(doc);
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		const string content = doc.Content();
		WED_Thing * root = static_cast<WED_Thing *>(WED_GetWorld(doc.d)->GetParent());
		QCOMPARE(root->CountChildren(), 3);
		for (int n = 0; n < 3; ++n)
		{
			string name;
			root->GetNthChild(n)->GetName(name);
			const string start = "{\"id\": " + to_string(root->GetNthChild(n)->GetID()) + ", \"props\": {\"hierarchy.name\": \"";
			const Json::Value r = mcp.Call("set_properties", start + "Earth\"}}");
			QCOMPARE(r["error"].asString(), string("not_possible"));
			QTest::qWait(50);								// WED draws
			QVERIFY(WED_GetWorld(doc.d) && WED_GetSelect(doc.d));
			QVERIFY(!mcp.Call("set_properties", start + name + "\"}}").isMember("error"));		// as in a dump that comes back
		}
		QVERIFY(doc.Content() == content);

		const string world = to_string(WED_GetWorld(doc.d)->GetID());
		QCOMPARE(NewSteps(doc, [&]
		{
			for (WED_Thing * t : { root, static_cast<WED_Thing *>(root->GetNamedChild("selection")), static_cast<WED_Thing *>(root->GetNamedChild("choices")) })
			{
				const string id = to_string(t->GetID());
				QCOMPARE(mcp.Call("set_selection", "{\"ids\": [" + world + ", " + id + "]}")["error"].asString(), string("not_possible"));
				QCOMPARE(mcp.Call("inject_fixture", R"({"position": 0, "objects": [{"class": "WED_Group", "props": {"hierarchy.name": "world"}}], "parent_id": )" + id + "}")["error"].asString(), string("not_possible"));
			}
		}), QStringList());
		QCOMPARE(root->CountChildren(), 3);
		QVERIFY(!mcp.Call("inject_fixture", R"({"objects": [{"class": "WED_Group", "props": {"hierarchy.name": "New"}}], "parent_id": )" + world + "}").isMember("error"));
		QVERIFY(doc.Find("New"));
#endif
	}

	void RunningWEDTests::mcpSaysThatItWasClosed_data()
	{
		QTest::addColumn<string>("tool");
		QTest::addColumn<string>("arguments");
		QTest::newRow("mouse") << string("mouse") << string(R"("action": "drag", "points": [{"x": 200, "y": 200}, {"x": 260, "y": 240}])");
		QTest::newRow("tool") << string("set_tool") << string(R"("name": "Runway")");
	}
	void RunningWEDTests::mcpSaysThatItWasClosed()							// before the first event, or before the bar has the options
	{
#if HAS_GATEWAY
		QFETCH(string, tool);
		QFETCH(string, arguments);
		Doc other = NewDoc();
		Doc doc = NewDoc();
		doc.d->Save();
		RoomForMap(doc);
		Front(doc);
		LogCatcher log;
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		bool closed = false;
		QTimer act;
		connect(&act, &QTimer::timeout, [&]
		{
			if (closed || !gPlatformModalHooks) return;			// the tool has begun
			closed = true;
			act.stop();
			CloseBox(doc.w);
		});
		act.start(0);
		const Json::Value r = mcp.Call(tool, "{" + arguments + R"(, "doc": ")" + doc.name + "\"}");
		QVERIFY(closed && !doc.IsOpen());
		QCOMPARE(r["error"].asString(), string("closed"));
		QVERIFY(!mcp.Call("get_state").isMember("error"));
		QVERIFY2(!log.Text().contains("E/MCP"), log.Text());
#endif
	}

	void RunningWEDTests::mcpAnswersWhatToolsCause()							// also what they cause only later, from the event loop
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		MCP mcp(mStart);
		QVERIFY(mcp.port);
		int boxes = 0;
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			++boxes;
			box->escapeButton()->click();
		});
		connect(&watch, &QTimer::timeout, WakeLoops);
		watch.start(20);
		const auto native = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had); });
		if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);

		// The panel saves what is typed when it gets other objects, which is after the tool. That asks.
		for (bool other_window : { false, true })
		{
			Doc other;
			EditName(doc, "09/27");
			doc.Type("Main");
			Json::Value r;
			if (other_window)	r = mcp.Call("new_package", R"({"name": "Other of MCP"})");		// the first one is no longer active then, and Qt saves
			else				r = mcp.Call("set_selection", R"({"ids": [)" + to_string(doc.Find("Tower")->GetID()) + "]}");
			QVERIFY2(!r.isMember("error"), r.toStyledString().c_str());
			QCOMPARE(r["alerts"].size(), 1u);
			QCOMPARE(r["alerts"][0]["kind"].asString(), string("confirm"));
			QVERIFY(doc.Find("09/27"));
			QTest::qWait(300);
			QCOMPARE(boxes, 0);
		}

		const string close = R"({"name": "gui_Close", "doc": ")" + doc.name + "\"}";
		Json::Value r = mcp.Call("execute_command", close);
		QCOMPARE(r["alerts"].size(), 1u);
		QCOMPARE(r["alerts"][0]["answer"].asString(), string("cancel"));
		QVERIFY(doc.IsOpen());
		Front(doc);
		Hierarchy(doc).Click("Tower");						// a shortcut in a panel is Qt's
		r = mcp.Call("key", R"({"key": "w", "modifiers": ["ctrl"], "doc": ")" + doc.name + "\"}");
		QVERIFY2(r["alerts"].size() == 1, r.toStyledString().c_str());
		QVERIFY(doc.IsOpen());
		mcp.Call("set_dialog_answers", R"({"answers": [{"kind": "save_discard", "answer": "discard"}]})");
		r = mcp.Call("execute_command", close);
		QCOMPARE(r["alerts"].size(), 1u);
		QCOMPARE(r["alerts"][0]["answer"].asString(), string("discard"));
		QTRY_VERIFY(!doc.IsOpen());
		QCOMPARE(mcp.Queued(), 0);
		QCOMPARE(boxes, 0);
#endif
	}

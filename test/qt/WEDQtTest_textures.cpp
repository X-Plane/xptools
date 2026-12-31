// Tests of WED: the texture editor. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void RunningWEDTests::textureEditor()
	{
		TEXTURE(t);
		const QColor window_color = t.editor->palette().color(QPalette::Window);
		QCOMPARE(t.Hint(), QString());

		// Vertex tool
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.25, 0.25), t.UV(0.4, 0.35)); }), QStringList("UVmap Modification"));
		QVERIFY(!IsCommandOpen());
		QVERIFY2(abs(StoredS(t.doc) - 0.4) < 0.02, qPrintable(QString::number(StoredS(t.doc))));
		QVERIFY(abs(StoredIn(t.doc.Find("photo"), "texture_node.t").asDouble() - 0.35) < 0.02);
		QComboBox * snap = t.editor->findChild<QComboBox *>();
		QCheckBox * subtexture = t.editor->findChild<QCheckBox *>();
		QVERIFY(snap->isVisible() && !subtexture->isVisible());
		QCOMPARE(subtexture->text(), QString("Click selects Subtexture"));
		QVERIFY(snap->findText("4x4") > 0);
		QCOMPARE(NewSteps(t.doc, [&] { snap->setCurrentText("4x4"); }), QStringList());
		t.Drag(t.UV(0.4, 0.35), t.UV(0.45, 0.45));
		QCOMPARE(StoredS(t.doc), 0.5);
		t.doc.w->HandleCommand(gui_Undo);
		t.doc.w->HandleCommand(gui_Undo);
		QCOMPARE(StoredS(t.doc), 0.25);

		// Marquee tool. The box of the part that is clicked is taken, or with the option off, only what is on the marquee counts
		t.Tool("Marquee Tool")->click();
		QVERIFY(!snap->isVisible() && subtexture->isVisible() && subtexture->isChecked());
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.25, 0.25), t.UV(0.1, 0.1)); }), QStringList("UVbounds Modification"));
		QVERIFY(abs(StoredS(t.doc) - 0.1) < 0.02);
		t.doc.w->HandleCommand(gui_Undo);
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.1, 0.4), t.UV(0.13, 0.4)); }), QStringList("UVbounds Modification"));
		QCOMPARE(StoredS(t.doc), 0.0);
		t.doc.w->HandleCommand(gui_Undo);
		subtexture->click();
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.1, 0.4), t.UV(0.13, 0.4)); }), QStringList());

		// The view
		const string before = t.doc.Content();
		QImage last = t.canvas->grabFramebuffer();
		QCOMPARE(NewSteps(t.doc, [&]
		{
			const QPointF at = t.canvas->rect().center();
			QWheelEvent wheel(at, t.canvas->mapToGlobal(at), QPoint(), QPoint(0, 2 * QWheelEvent::DefaultDeltasPerStep), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
			QCoreApplication::sendEvent(t.canvas, &wheel);
		}), QStringList());
		QImage now = t.canvas->grabFramebuffer();
		QVERIFY(now != last);
		last = now;
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.5, 0.5), t.UV(0.7, 0.6), Qt::RightButton); }), QStringList());
		now = t.canvas->grabFramebuffer();
		QVERIFY(now != last);
		QCOMPARE(t.doc.Content(), before);

		// Nothing selected, and gone from WED
		SelectThings(t.doc, { });
		QTRY_COMPARE(t.Hint(), QString("Select a draped orthophoto"));
		QTRY_COMPARE(t.canvas->grabFramebuffer().pixelColor(5, 5), window_color);
		SelectThings(t.doc, { "photo" });
		t.away->update();									// with something else to draw, Qt leaves out what is covered
		QTRY_COMPARE(t.Hint(), QString());
		t.editor->Detach();
		QCOMPARE(t.canvas->grabFramebuffer().pixelColor(5, 5), window_color);
		t.Drag(t.UV(0.25, 0.25), t.UV(0.4, 0.35));
		t.Tool("Vertex Tool")->click();
		snap->setCurrentIndex(0);
		t.editor->EndDrag();
		SelectThings(t.doc, { });
	}

	QList<QPointF>	RunningWEDTests::Corners(const Doc& doc, const string& name)
	{
		QList<QPointF> all;
		WED_Thing * ring = doc.Find(name)->GetNthChild(0);
		for (int n = 0; n < ring->CountChildren(); ++n)
			all << QPointF(StoredIn(ring->GetNthChild(n), "texture_node.s").asDouble(), StoredIn(ring->GetNthChild(n), "texture_node.t").asDouble());
		return all;
	}

	void RunningWEDTests::textureClickChangesNothing_data()
	{
		QTest::addColumn<QPointF>("at");
		QTest::newRow("corner") << QPointF(0.75, 0.75);
		QTest::newRow("side") << QPointF(0.6, 0.75);
		QTest::newRow("inside") << QPointF(0.6, 0.6);
	}
	void RunningWEDTests::textureClickChangesNothing()						// with the vertex tool, if the texture has bounds and is draped automatically
	{
		QFETCH(QPointF, at);
		TEXTURE(t);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("draped", "test/t/photo.pol", 0.25, 0.75, -71.04, true).c_str()), string());
		SelectThings(t.doc, { "draped" });
		t.canvas->grabFramebuffer();
		t.doc.d->Save();
		const string before = t.doc.Content();
		QCOMPARE(NewSteps(t.doc, [&] { QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, t.UV(at.x(), at.y())); }), QStringList());
		QVERIFY(!IsCommandOpen());
		QCOMPARE(t.doc.Content(), before);
		QVERIFY(!t.doc.d->IsDirty());
	}

	void RunningWEDTests::textureDragMovesOneCorner()						// and switches the draping off, which has set all four
	{
		TEXTURE(t);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("draped", "test/t/photo.pol", 0.25, 0.75, -71.04, true).c_str()), string());
		SelectThings(t.doc, { "draped" });
		t.canvas->grabFramebuffer();
		const string before = t.doc.Content();
		const QList<QPointF> corners = Corners(t.doc, "draped");
		QCOMPARE(corners, QList<QPointF>({ { 0.25, 0.25 }, { 0.75, 0.25 }, { 0.75, 0.75 }, { 0.25, 0.75 } }));
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.25, 0.25), t.UV(0.4, 0.35)); }), QStringList("UVmap Modification"));
		const QList<QPointF> now = Corners(t.doc, "draped");
		QVERIFY(QLineF(now[0], QPointF(0.4, 0.35)).length() < 0.02);
		QCOMPARE(now.mid(1), corners.mid(1));
		QCOMPARE(StoredIn(t.doc.Find("draped"), "draped_orthophoto.tex_top").asDouble(), 0.0);
		t.doc.w->HandleCommand(gui_Undo);
		QCOMPARE(t.doc.Content(), before);
	}

	void RunningWEDTests::textureWithoutParts_data()
	{
		QTest::addColumn<bool>("bounds");
		QTest::addColumn<bool>("drag");
		for (bool bounds : { false, true })
			for (bool drag : { false, true }) QTest::addRow("%s, %s", bounds ? "bounds" : "no bounds", drag ? "drag" : "click") << bounds << drag;
	}
	void RunningWEDTests::textureWithoutParts()								// "Click selects Subtexture" with a .pol that has none: a click has nothing to select, and a drag moves all of it
	{
		QFETCH(bool, bounds);
		QFETCH(bool, drag);
		TEXTURE(t);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("plain", "test/t/plain.pol", 0.25, 0.75, -71.04, bounds).c_str()), string());
		SelectThings(t.doc, { "plain" });
		t.Tool("Marquee Tool")->click();
		QTRY_VERIFY(TextureWindow::IsPhoto(t.At(0.5, 0.6)));
		t.doc.d->Save();
		const string before = t.doc.Content();
		const QList<QPointF> corners = Corners(t.doc, "plain");
		for (const QPointF at : { QPointF(0.1, 0.9), QPointF(0.5, 0.6), QPointF(0.5, 0.5) })		// beside the marquee, inside, and its handle in the middle
		{
			const bool moves = drag && at.x() == 0.5;
			t.doc.d->Save();
			QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(at.x(), at.y()), t.UV(at.x() + 0.1 * drag, at.y() + 0.05 * drag)); }), moves ? QStringList("UVbounds Modification") : QStringList());
			QVERIFY(!IsCommandOpen());
			if (!moves) continue;
			const QList<QPointF> after = Corners(t.doc, "plain");
			for (int n = 0; n < 4; ++n) QVERIFY(QLineF(after[n], corners[n] + QPointF(0.1, 0.05)).length() < 0.02);
			t.doc.w->HandleCommand(gui_Undo);
		}
		if (drag)												// one that began beside it stays without effect also where it crosses the marquee
			QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(0.1, 0.5), t.UV(0.9, 0.5)); }), QStringList());
		QCOMPARE(t.doc.Content(), before);
		QVERIFY(drag || !t.doc.d->IsDirty());
	}

	void RunningWEDTests::textureHandleClick()								// with the marquee tool, without a move: no step, and nothing to save
	{
		TEXTURE(t);
		t.Tool("Marquee Tool")->click();
		QTRY_VERIFY(TextureWindow::IsPhoto(t.At(0.5, 0.6)));
		t.doc.d->Save();
		const string before = t.doc.Content();
		t.editor->findChild<QCheckBox *>()->click();			// else a click inside selects
		for (const QPointF at : { QPointF(0.25, 0.25), QPointF(0.75, 0.6), QPointF(0.4, 0.6) })		// a corner, a side, inside
			QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(at.x(), at.y()), t.UV(at.x(), at.y())); }), QStringList());
		QCOMPARE(t.doc.Content(), before);
		QVERIFY(!t.doc.d->IsDirty());
	}

	void RunningWEDTests::textureDragIsKept_data()
	{
		QTest::addColumn<QPointF>("from");
		QTest::addColumn<QList<int>>("moved");
		QTest::newRow("corner") << QPointF(0.25, 0.25) << QList<int>({ 0 });
		QTest::newRow("side") << QPointF(0.6, 0.75) << QList<int>({ 2, 3 });
		QTest::newRow("inside") << QPointF(0.6, 0.6) << QList<int>({ 0, 1, 2, 3 });
	}
	void RunningWEDTests::textureDragIsKept()								// when a property changes, if the texture had bounds and was draped automatically
	{
		QFETCH(QPointF, from);
		QFETCH(QList<int>, moved);
		TEXTURE(t);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("draped", "test/t/photo.pol", 0.25, 0.75, -71.04, true).c_str()), string());
		SelectThings(t.doc, { "draped" });
		t.canvas->grabFramebuffer();
		const QList<QPointF> before = Corners(t.doc, "draped");
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(t.UV(from.x(), from.y()), t.UV(from.x() + 0.1, from.y() + 0.1)); }), QStringList("UVmap Modification"));
		const QList<QPointF> after = Corners(t.doc, "draped");
		for (int n = 0; n < 4; ++n) QVERIFY(QLineF(after[n], before[n] + (moved.contains(n) ? QPointF(0.1, 0.1) : QPointF())).length() < 0.02);
		WED_SetProperty(t.doc.Find("draped"), "Locked", 1);
		QCOMPARE(Corners(t.doc, "draped"), after);
	}

	void RunningWEDTests::textureFillsTheEditor()							// also if the first frame comes at another size, until the user looks at something else
	{
		TEXTURE(t);
		for (const QSize size : { QSize(300, 260), QSize(520, 440) })
		{
			t.window.resize(size);
			QTRY_COMPARE(t.window.size(), size);
			for (const QPointF at : { QPointF(0.02, 0.02), QPointF(0.98, 0.98) }) QTRY_VERIFY(TextureWindow::IsPhoto(t.At(at.x(), at.y())));
			QVERIFY(!TextureWindow::IsPhoto(t.At(1.03, 0.5)));
		}
		t.window.resize(150, 440);
		QTRY_VERIFY(t.editor->findChild<QComboBox *>()->mapTo(t.editor, QPoint()).y() > t.Tool("Vertex Tool")->geometry().bottom());		// below the tools
	}

	void RunningWEDTests::textureStaysWhereItWasMoved()						// with the wheel or the right button. Then a new size doesn't show the whole texture again
	{
		TEXTURE(t);
		for (bool wheel : { false, true })
		{
			WED_TCE tce(t.doc.d);
			tce.SetBounds(0, 0, 200, 200);
			t.canvas->makeCurrent();
			GUI_GraphState g;
			g.BeginFrame(200, 200, 1);
			tce.Draw(&g);
			QVERIFY(tce.HasTexture());
			auto width = [&]
			{
				double b[4];
				tce.GetMapVisibleBounds(b[0], b[1], b[2], b[3]);
				return b[2] - b[0];
			};
			tce.SetBounds(0, 0, 100, 100);
			const double all = width();
			tce.SetBounds(0, 0, 200, 200);
			QVERIFY(abs(width() - all) < all * 0.1);			// fits
			if (wheel) tce.ScrollWheel(100, 100, 1, 0);
			else
			{
				tce.MouseDown(100, 100, 1);
				tce.MouseDrag(120, 100, 1);
				tce.MouseUp(120, 100, 1);
			}
			tce.SetBounds(0, 0, 100, 100);
			QVERIFY(width() < all * 0.6);						// has the scale it had
		}
	}

	void RunningWEDTests::textureNamesAreGivenBack()							// a file that can't be loaded is tried again in each frame
	{
		TEXTURE(t);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("lost", "test/t/lost.pol", 0.2, 0.8, -71.06).c_str()), string());
		SelectThings(t.doc, { "lost" });
		// Which names a driver gives out is its own business: some never use one again. And glIsTexture doesn't know a name that was never bound, as those here.
		t.canvas->makeCurrent();
		auto exists = [](GLuint name)
		{
			GLboolean resident;
			while (glGetError() != GL_NO_ERROR) { }
			glAreTexturesResident(1, &name, &resident);			// an error, if there is no such name
			return glGetError() == GL_NO_ERROR;
		};
		auto count = [&]
		{
			t.canvas->grabFramebuffer();
			t.canvas->makeCurrent();
			GLuint newest = 0;
			glGenTextures(1, &newest);
			int all = 0;
			for (GLuint name = 1; name < newest; ++name) all += exists(name);
			glDeleteTextures(1, &newest);
			return all;
		};
		GLuint probe = 0;
		glGenTextures(1, &probe);
		const bool before = exists(probe);
		glDeleteTextures(1, &probe);
		if (!before || exists(probe)) QSKIP("this driver doesn't tell which names are taken");
		count();
		const int first = count();
		for (int n = 0; n < 5; ++n) t.canvas->grabFramebuffer();
		QCOMPARE(count(), first);
	}

	void RunningWEDTests::textureOfOthers_data()								// what is selected, without a crash and without an open operation
	{
		QTest::addColumn<QStringList>("selected");
		QTest::addColumn<QString>("hint");
		QTest::newRow("no orthophoto")					<< QStringList("Tower") << "Select a draped orthophoto";
		QTest::newRow("texture is missing")				<< QStringList("lost") << "Can't load the texture of test/t/lost.pol";
		QTest::newRow("polygon is missing")				<< QStringList("unknown") << "Can't load the texture of test/t/unknown.pol";
		QTest::newRow("two")							<< QStringList({ "photo", "second" }) << "";
		QTest::newRow("another object first")			<< QStringList({ "Tower", "photo" }) << "";
		QTest::newRow("a missing polygon first")		<< QStringList({ "unknown", "photo" }) << "";
		QTest::newRow("a missing polygon last")			<< QStringList({ "photo", "unknown" }) << "";
		QTest::newRow("a missing texture first")		<< QStringList({ "lost", "photo" }) << "";
		QTest::newRow("outside 0 to 1")					<< QStringList("outside") << "";
	}
	void RunningWEDTests::textureOfOthers()
	{
		QFETCH(QStringList, selected);
		QFETCH(QString, hint);
		TEXTURE(t);
		for (const string& more : { TextureWindow::Photo("second", "test/t/photo.pol", 0.3, 0.6, -71.04), TextureWindow::Photo("lost", "test/t/lost.pol", 0.2, 0.8, -71.06),
									TextureWindow::Photo("unknown", "test/t/unknown.pol", 0.2, 0.8, -71.08), TextureWindow::Photo("outside", "test/t/photo.pol", -0.5, 1.5, -71.1) })
			QCOMPARE(AddTo(WED_GetWorld(t.doc.d), more.c_str()), string());
		for (const char * tool : { "Vertex Tool", "Marquee Tool" })
		{
			t.Tool(tool)->click();
			SelectThings(t.doc, selected);
			QTRY_COMPARE(t.Hint(), hint);
			const QColor color = t.At(0.5, 0.9);				// in a new frame
			QVERIFY(hint.isEmpty() ? TextureWindow::IsPhoto(color) : color == t.editor->palette().color(QPalette::Window));
			const QPoint middle = t.UV(0.5, 0.5);
			const QStringList steps = NewSteps(t.doc, [&]
			{
				QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, middle);
				t.Drag(middle, middle + QPoint(40, 30));
			});
			QVERIFY(!IsCommandOpen());
			QStringList expected;									// the click with the marquee takes a subtexture of photo.pol, and then the drag another one. lost.pol comes later in the world, and has none: only the drag moves it
			if (hint.isEmpty() && tool[0] == 'V') expected << "UVmap Modification";
			if (hint.isEmpty() && tool[0] == 'M') expected = QStringList(selected.contains("lost") ? 1 : 2, "UVbounds Modification");
			QCOMPARE(steps, expected);
		}
	}

	void RunningWEDTests::textureLostInADrag()								// then the old editor doesn't tell the tool of the release
	{
		TEXTURE(t);
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		t.Press(from);
		t.Move(from, to);
		QVERIFY(IsCommandOpen());
		WED_GetSelect(t.doc.d)->Clear();						// in the operation of the drag
		t.canvas->grabFramebuffer();
		QTRY_VERIFY(!t.Hint().isEmpty());
		t.Release(to);
		QVERIFY(!IsCommandOpen());
	}

	void RunningWEDTests::textureDragIsInterrupted_data()
	{
		QTest::addColumn<bool>("moved");
		for (const char * how : { "a command", "a command, and the message hides the editor", "EndDrag", "hide", "move without a button", "window loses the focus", "focus goes to another widget",
								  "the other tool", "right button", "second press without a release", "a popup opens", "a dialog opens" })
			QTest::newRow(how) << true;
		QTest::newRow("EndDrag, marquee") << true;
		QTest::newRow("a command, marquee") << true;
		QTest::newRow("EndDrag, marquee, not moved") << false;
		QTest::newRow("a command, not moved") << false;
		QTest::newRow("EndDrag, not moved") << false;
	}
	void RunningWEDTests::textureDragIsInterrupted()							// what was dragged so far is one step, and the rest of the drag does nothing
	{
		QFETCH(bool, moved);
		const QString how = QString(QTest::currentDataTag()).remove(", not moved").remove(", marquee");
		const bool marquee = QString(QTest::currentDataTag()).contains("marquee");
		if (how == "a popup opens") NEED_POPUPS();
		TEXTURE(t);
		const QStringList one = moved ? QStringList(marquee ? "UVbounds Modification" : "UVmap Modification") : QStringList();
		if (marquee) t.Tool("Marquee Tool")->click();
		t.doc.d->Save();
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		const string before = t.doc.Content();
		QWidget other;
		QMenu menu;
		menu.addAction("Nothing");
		QDialog dialog;
		dialog.setModal(true);
		struct Hider : public GUI_Listener {
			QWidget *	what;
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override		{ if (msg == msg_ArchiveChanged) what->hide(); }
		} hider;
		hider.what = t.editor;

		QStringList steps = NewSteps(t.doc, [&]
		{
			t.Press(from);
			if (moved) t.Move(from, to);
			QVERIFY(IsCommandOpen());
			if (how == "a command")								t.doc.w->DispatchHandleCommand(wed_ZoomAll);
			else if (how.startsWith("a command,"))
			{
				t.doc.d->GetArchive()->AddListener(&hider);
				t.doc.w->DispatchHandleCommand(wed_ZoomAll);
				t.doc.d->GetArchive()->RemoveListener(&hider);
			}
			else if (how == "EndDrag")							t.editor->EndDrag();
			else if (how == "hide")								t.editor->hide();
			else if (how == "move without a button")
			{
				const QPoint at = t.canvas->mapFrom(&t.window, t.UV(0.6, 0.6));
				QMouseEvent move(QEvent::MouseMove, at, t.canvas->mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
				QCoreApplication::sendEvent(t.canvas, &move);
			}
			else if (how == "window loses the focus")
			{
				other.show();
				other.activateWindow();
				QVERIFY(QTest::qWaitForWindowActive(&other));
			}
			else if (how == "focus goes to another widget")		t.away->setFocus();
			else if (how == "the other tool")					t.Tool("Marquee Tool")->click();
			else if (how == "right button")						t.Press(to, Qt::RightButton);
			else if (how == "second press without a release")
			{
				const QPoint at = t.canvas->mapFrom(&t.window, t.UV(0.6, 0.05));			// not on a corner
				QMouseEvent press(QEvent::MouseButtonPress, at, t.canvas->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
				QCoreApplication::sendEvent(t.canvas, &press);
			}
			else if (how == "a popup opens")
			{
				menu.popup(t.window.mapToGlobal(QPoint(10, 10)));
				QCOMPARE(QApplication::activePopupWidget(), &menu);
			}
			else if (how == "a dialog opens")					dialog.show();
			QVERIFY(!IsCommandOpen());
		});
		if (QTest::currentTestFailed()) return;
		QCOMPARE(steps, one);
		menu.hide();
		dialog.hide();
		other.hide();
		const string after = t.doc.Content();
		QCOMPARE(after != before, moved);
		QCOMPARE(t.doc.d->IsDirty() != 0, moved);

		QCOMPARE(NewSteps(t.doc, [&]							// late, and it may not come at all
		{
			t.Move(to, t.UV(0.6, 0.5));
			if (how == "right button") t.Release(t.UV(0.6, 0.5), Qt::RightButton);
			t.Release(t.UV(0.6, 0.5));
		}), QStringList());
		QVERIFY(!IsCommandOpen());
		QCOMPARE(t.doc.Content(), after);
		if (moved)
		{
			t.doc.w->HandleCommand(gui_Undo);
			QCOMPARE(t.doc.Content(), before);
		}

		t.editor->show();										// and the next drag is as any other
		t.window.activateWindow();
		QVERIFY(QTest::qWaitForWindowActive(&t.window));
		t.Tool("Vertex Tool")->click();
		QTRY_VERIFY(TextureWindow::IsPhoto(t.At(0.5, 0.6)));
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(from, to); }), QStringList("UVmap Modification"));
		QVERIFY(!IsCommandOpen());
	}

	void RunningWEDTests::textureIsGoneInADrag()								// the document and the editor's window can go at any time
	{
		TEXTURE(t);
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		for (bool deleted : { false, true })
		{
			QCOMPARE(NewSteps(t.doc, [&]
			{
				t.Press(from);
				t.Move(from, to);
				if (deleted)	delete t.editor;
				else			t.editor->Detach();
				QVERIFY(!IsCommandOpen());
				t.Release(to);
			}), QStringList("UVmap Modification"));
			t.doc.w->DispatchHandleCommand(wed_ZoomAll);		// would call a tool that is still registered
			if (deleted) break;
			delete t.editor;
			t.editor = new WED_TextureEditor(t.doc.d->GetArchive(), t.doc.d);
			t.window.layout()->addWidget(t.editor);
			t.canvas = t.editor->findChild<QOpenGLWidget *>();
			t.doc.w->HandleCommand(gui_Undo);
			QTRY_VERIFY(TextureWindow::IsPhoto(t.At(0.5, 0.6)));
			t.Tool("Vertex Tool")->click();
		}
	}

	void RunningWEDTests::textureDoubleClick()								// its second press is one as any other
	{
		TEXTURE(t);
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, from);
		QCOMPARE(NewSteps(t.doc, [&]
		{
			const QPoint at = t.canvas->mapFrom(&t.window, from);
			QMouseEvent press(QEvent::MouseButtonDblClick, at, t.canvas->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(t.canvas, &press);
			for (const QPoint& p : { from + (to - from) / 2, to })
			{
				const QPoint on = t.canvas->mapFrom(&t.window, p);
				QMouseEvent move(QEvent::MouseMove, on, t.canvas->mapToGlobal(on), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
				QCoreApplication::sendEvent(t.canvas, &move);
			}
			QVERIFY(IsCommandOpen());
			const QPoint on = t.canvas->mapFrom(&t.window, to);
			QMouseEvent release(QEvent::MouseButtonRelease, on, t.canvas->mapToGlobal(on), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
			QCoreApplication::sendEvent(t.canvas, &release);
		}), QStringList("UVmap Modification"));
		QVERIFY(!IsCommandOpen());
	}

	void RunningWEDTests::textureUndoInADrag()								// the command ends the drag, and then takes it back
	{
		TEXTURE(t);
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		const string before = t.doc.Content();
		QCOMPARE(NewSteps(t.doc, [&]
		{
			t.Press(from);
			t.Move(from, to);
			t.doc.w->DispatchHandleCommand(gui_Undo);
			QVERIFY(!IsCommandOpen());
			QCOMPARE(t.doc.Content(), before);
			t.Move(to, t.UV(0.6, 0.5));
			t.Release(t.UV(0.6, 0.5));
		}), QStringList());
		QCOMPARE(t.doc.Content(), before);
		t.doc.w->HandleCommand(gui_Redo);
		QVERIFY(abs(StoredS(t.doc) - 0.4) < 0.02);
	}

	void RunningWEDTests::texturePressWithoutRelease()						// the press ends an edit that asks something, and the user lets go in the question
	{
		TEXTURE(t);
		QLineEdit * edit = new QLineEdit;
		t.window.layout()->addWidget(edit);
		QTRY_VERIFY(edit->isVisible());
		edit->setFocus();
		QTest::keyClick(t.window.windowHandle(), Qt::Key_A);		// else Qt doesn't say editingFinished
		int asked = 0;
		connect(edit, &QLineEdit::editingFinished, &t.window, [&]
		{
			QDialog question(&t.window);
			QTimer::singleShot(100, &question, &QDialog::accept);
			++asked;
			question.exec();
		});
		t.canvas->grabFramebuffer();
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		QCOMPARE(NewSteps(t.doc, [&]
		{
			t.Press(from);
			QCOMPARE(asked, 1);
			QVERIFY(!IsCommandOpen());
			t.Move(from, to);
			t.Release(to);
		}), QStringList());
		QVERIFY(!IsCommandOpen());
		QCOMPARE(NewSteps(t.doc, [&] { t.Drag(from, to); }), QStringList("UVmap Modification"));
	}

	void RunningWEDTests::textureDetachedByItsStep_data()
	{
		QTest::addColumn<QString>("tool");
		QTest::addColumn<bool>("release");
		QTest::newRow("release") << "Vertex Tool" << true;
		QTest::newRow("release, marquee") << "Marquee Tool" << true;
		QTest::newRow("EndDrag") << "Vertex Tool" << false;
	}
	void RunningWEDTests::textureDetachedByItsStep()							// what hears of it takes the editor from WED, while its tool is still at work
	{
		QFETCH(QString, tool);
		QFETCH(bool, release);
		TEXTURE(t);
		t.Tool(tool.toUtf8())->click();
		struct Detacher : public GUI_Listener {
			WED_TextureEditor *	editor;
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override		{ if (msg == msg_ArchiveChanged) editor->Detach(); }
		} detacher;
		detacher.editor = t.editor;
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		QCOMPARE(NewSteps(t.doc, [&]
		{
			t.Press(from);
			t.Move(from, to);
			t.doc.d->GetArchive()->AddListener(&detacher);
			if (!release) t.editor->EndDrag();
			t.Release(to);
			t.doc.d->GetArchive()->RemoveListener(&detacher);
		}).size(), 1);
		QVERIFY(!IsCommandOpen());
		QCOMPARE(t.canvas->grabFramebuffer().pixelColor(5, 5), t.editor->palette().color(QPalette::Window));
		t.doc.w->DispatchHandleCommand(wed_ZoomAll);
	}

	void RunningWEDTests::textureHover()										// the marquee looks different while Alt is held, without a move and without the focus. Nothing else depends on the mouse
	{
		TEXTURE(t);
		const string before = t.doc.Content();
		t.Tool("Marquee Tool")->click();
		QTest::mouseMove(t.window.windowHandle(), t.UV(0.5, 0.4));		// Qt drops a move to where the mouse is already, from the test before
		t.away->setFocus();									// the keys go there
		QVERIFY(WaitUntilStill({ &t.paints }));
		const QImage plain = t.canvas->grabFramebuffer();
		t.paints.count = 0;
		QTest::keyPress(t.window.windowHandle(), Qt::Key_Alt, Qt::AltModifier);
		QTRY_VERIFY(t.paints.count > 0);
		QVERIFY(t.canvas->grabFramebuffer() != plain);
		t.paints.count = 0;
		QTest::keyRelease(t.window.windowHandle(), Qt::Key_Alt);
		QTRY_VERIFY(t.paints.count > 0);
		QCOMPARE(t.canvas->grabFramebuffer(), plain);

		QVERIFY(WaitUntilStill({ &t.paints }));
		t.paints.count = 0;
		QTest::mouseMove(t.window.windowHandle(), t.UV(0.25, 0.25));
		QTest::qWait(50);
		QCOMPARE(t.paints.count, 0);
		QCOMPARE(t.doc.Content(), before);
	}

	void RunningWEDTests::toolIsStoppedBeforeAMove()							// on the map: a press on a corner that ends without a move doesn't change the document
	{
		Doc doc = NewDoc();
		FILL(doc);
		SelectThings(doc, { "Taxi" });
		doc.w->GetMapPane()->ZoomShowSel(2);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		WED_GISChain * ring = dynamic_cast<WED_GISChain *>(doc.Find("Taxi")->GetNthChild(0));
		Point2 corner;
		ring->GetNthPoint(0)->GetLocation(gis_Geo, corner);
		const Point2 at = map->LLToPixel(corner);
		doc.d->Save();
		for (bool command : { false, true })
		{
			WED_VertexTool tool("Vertex", map, map, doc.d, 0);
			MapFilter_t none;
			tool.SetFilter(&none, &none);
			QVERIFY(tool.HandleClickDown(at.x(), at.y(), 0, 0));
			QVERIFY(IsCommandOpen());
			if (command)	tool.PreCommandNotification(nullptr, wed_ZoomAll);
			else			tool.KillOperation(true);
			QVERIFY(!IsCommandOpen());
			QVERIFY(!doc.d->IsDirty());
		}
	}

	void RunningWEDTests::toolForgetsWhatWasGivenUp_data()
	{
		QTest::addColumn<bool>("marquee");
		QTest::newRow("vertex") << false;
		QTest::newRow("marquee") << true;
	}
	void RunningWEDTests::toolForgetsWhatWasGivenUp()						// on the map: a turn with Alt that ends without a move. The handles are as before.
	{
		QFETCH(bool, marquee);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		doc.w->GetMapPane()->ZoomShowSel(2);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		std::unique_ptr<WED_HandleToolBase> tool;
		if (marquee)	tool.reset(new WED_MarqueeTool("Marquee", map, map, doc.d));
		else			tool.reset(new WED_VertexTool("Vertex", map, map, doc.d, 0));
		MapFilter_t none;
		tool->SetFilter(&none, &none);
		IControlHandles * handles = dynamic_cast<IControlHandles *>(tool.get());
		auto look = [&]
		{
			QStringList all;
			for (int e = 0; e < handles->CountEntities(); ++e)
				for (int n = 0; n < handles->CountControlHandles(handles->GetNthEntityID(e)); ++n)
				{
					bool active = true;
					HandleType_t type = handle_None;
					Point2 at;
					handles->GetNthControlHandle(handles->GetNthEntityID(e), n, &active, &type, &at, nullptr, nullptr);
					all << QString("%1 %2 %3 %4").arg(active).arg(type).arg(at.x(), 0, 'f', 6).arg(at.y(), 0, 'f', 6);
				}
			return all;
		};
		const QStringList before = look();
		Point2 corner;
		bool active;
		HandleType_t type;
		handles->GetNthControlHandle(handles->GetNthEntityID(0), 0, &active, &type, &corner, nullptr, nullptr);
		const Point2 at = map->LLToPixel(corner);
		QTest::keyPress(doc.Window(), Qt::Key_Alt, Qt::AltModifier);
		QVERIFY(look() != before);
		QVERIFY(tool->HandleClickDown(at.x(), at.y(), 0, 0));
		tool->HandleClickDrag(at.x(), at.y(), 0, 0);
		tool->KillOperation(true);
		QTest::keyRelease(doc.Window(), Qt::Key_Alt);
		QVERIFY(!IsCommandOpen());
		QCOMPARE(look(), before);
	}

	void RunningWEDTests::textureForgetsWhatWasGivenUp()						// the same for the marquee of the texture editor: a press inside that moves nothing and is given up. Alt still shows the handles to turn it
	{
		TEXTURE(t);
		t.Tool("Marquee Tool")->click();
		QTest::keyPress(t.window.windowHandle(), Qt::Key_Alt, Qt::AltModifier);
		const QImage before = t.canvas->grabFramebuffer();
		const QPoint at = t.UV(0.6, 0.6);
		t.Press(at);
		QVERIFY(IsCommandOpen());
		const QPoint on = t.canvas->mapFrom(&t.window, at);
		QMouseEvent move(QEvent::MouseMove, on, t.canvas->mapToGlobal(on), Qt::NoButton, Qt::LeftButton, Qt::AltModifier);
		QCoreApplication::sendEvent(t.canvas, &move);
		t.Press(at, Qt::RightButton);
		t.Release(at, Qt::RightButton);
		t.Release(at);
		QVERIFY(!IsCommandOpen());
		QTest::keyPress(t.window.windowHandle(), Qt::Key_Alt, Qt::AltModifier);		// the clicks have said that it is up
		QCOMPARE(t.canvas->grabFramebuffer(), before);
		QTest::keyRelease(t.window.windowHandle(), Qt::Key_Alt);
		QVERIFY(t.canvas->grabFramebuffer() != before);
	}

	void RunningWEDTests::toolIsStoppedByItsStep()							// on the map: who hears of the release's step ends all gestures. The step isn't committed twice.
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		doc.w->GetMapPane()->ZoomShowSel(2);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		WED_VertexTool tool("Vertex", map, map, doc.d, 0);
		MapFilter_t none;
		tool.SetFilter(&none, &none);
		Point2 corner;
		bool active;
		HandleType_t type;
		tool.GetNthControlHandle(tool.GetNthEntityID(0), 0, &active, &type, &corner, nullptr, nullptr);
		const Point2 at = map->LLToPixel(corner);
		struct Stopper : public GUI_Listener {
			WED_VertexTool *	tool;
			int					heard = 0;
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override		{ if (msg == msg_ArchiveChanged && ++heard < 5) tool->KillOperation(true); }
		} stopper;
		stopper.tool = &tool;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(tool.HandleClickDown(at.x(), at.y(), 0, 0));
			tool.HandleClickDrag(at.x() + 20, at.y() + 10, 0, 0);
			doc.d->GetArchive()->AddListener(&stopper);
			tool.HandleClickUp(at.x() + 20, at.y() + 10, 0, 0);
			doc.d->GetArchive()->RemoveListener(&stopper);
		}), QStringList("Vertex Modification"));
		QCOMPARE(stopper.heard, 1);
		QVERIFY(!IsCommandOpen());
	}

	void RunningWEDTests::textureDragAndMap()
	{
		TEXTURE(t);
		const QPoint from = t.UV(0.25, 0.25), to = t.UV(0.4, 0.4);
		QCOMPARE(NewSteps(t.doc, [&]
		{
			t.Press(from);
			t.Move(from, to);
			t.editor->EndDrag();
			t.Release(to);
		}), QStringList("UVmap Modification"));
		SelectThings(t.doc, { "Tower" });
		ImplOf(t.doc.w)->activateWindow();
		t.doc.Type("v");
		t.doc.w->GetMapPane()->ZoomShowSel(2);
		int b[4];
		t.doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint middle = t.doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const string before = t.doc.Content();
		QCOMPARE(NewSteps(t.doc, [&]
		{
			QTest::mousePress(t.doc.Window(), Qt::LeftButton, Qt::NoModifier, middle);
			for (int n = 1; n <= 4; ++n) QTest::mouseMove(t.doc.Window(), middle + QPoint(10 * n, 5 * n));
			QTest::mouseRelease(t.doc.Window(), Qt::LeftButton, Qt::NoModifier, middle + QPoint(40, 20));
		}).size(), 1);
		QVERIFY(t.doc.Content() != before && !IsCommandOpen());
	}

// Tests of WED: the library and its preview. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void RunningWEDTests::libraryPicksTool()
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

	void RunningWEDTests::libraryTellsMapAndPreview()						// folders and the two top rows reach only the preview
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

	void RunningWEDTests::previewWithoutResource_data()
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
	void RunningWEDTests::previewWithoutResource()							// drawing it and using the mouse in it used to crash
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

	void RunningWEDTests::previewLongTextIsCut()								// WED puts it together in buffers of 120 bytes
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

	void RunningWEDTests::previewDrag()										// left turns the object, right changes its size: up is higher, right is wider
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

	void RunningWEDTests::previewZoomsAsMap()								// see wheelTurnedFast in test_xwin.cpp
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

	void RunningWEDTests::previewFollowsLibrary()							// while its item stays selected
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

	void RunningWEDTests::previewClickOnTile_data()							// five columns of four rows, and the last three places are empty
	{
		QTest::addColumn<double>("x");						// 0 to 1, from the left and the bottom
		QTest::addColumn<double>("y");
		QTest::addColumn<QString>("picks");
		QTest::newRow("empty tile") << 0.9 << 0.1 << "";
		QTest::newRow("first") << 0.0 << 1.0 << "a.obj";
		QTest::newRow("last column") << 1.0 << 1.0 << "e.obj";
		QTest::newRow("last") << 0.3 << 0.0 << "q.obj";
	}
	void RunningWEDTests::previewClickOnTile()
	{
		QFETCH(double, x);
		QFETCH(double, y);
		QFETCH(QString, picks);
		string library = "A\n800\nLIBRARY\n\n";
		for (char c = 'a'; c <= 'q'; ++c) library += string("EXPORT test/c/") + c + ".obj " + c + ".obj\n";
		ExtraLibrary extra({ { "library.txt", library.c_str() } });
		SetDefaultWindow(1000, 640);
		Doc doc = NewDoc();
		RoomForMap(doc);
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");
		lib.list->expandAll();
		lib.Pick("c");
		Preview preview(doc);
		const int width = 300, height = 220;
		ImplOf(doc.w)->resizeDocks({ preview.dock }, { width }, Qt::Horizontal);		// the window has made it narrower for those at the right, and doesn't make it wider again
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

	void RunningWEDTests::previewIsDrawnForEachSelection()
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

	void RunningWEDTests::previewIsDrawnInNewWindow()						// on X11 it was black after a drag out of the window, and after one back into it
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

	void RunningWEDTests::previewBackgroundKeepsColor()						// also after the coloured box round a part of a texture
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

	void RunningWEDTests::previewPanel_data()
	{
		QTest::addColumn<QString>("stored");
		QTest::newRow("new") << "";
		QTest::newRow("layout from before the preview had a panel") << "AAAA/wAAAAH9AAAAAQAAAAAAAAEsAAADhPwCAAAAAfsAAAAOAGwAaQBiAHIAYQByAHkBAAAAFwAAA4QAAACeAP///wAABCYAAAOEAAAABAAAAAQAAAAIAAAACPwAAAACAAAAAAAAAAEAAAAUAHMAdAByAGkAcABfAGwAZQBmAHQDAAAAAP////8AAAAAAAAAAAAAAAEAAAABAAAAFgBzAHQAcgBpAHAAXwByAGkAZwBoAHQCAAAAAP////8AAAAAAAAAAA==";
	}
	void RunningWEDTests::previewPanel()										// under the library, and the map has all of the rest
	{
		QFETCH(QString, stored);
		GUI_SetPrefString("qt", "document_panels", stored.toUtf8());
		SetDefaultWindow(1200, 760);
		Doc doc = NewDoc();
		Library lib(doc);
		Preview preview(doc);
		QVERIFY(preview.view);
		XWinQtImpl * im = ImplOf(doc.w);
		QTest::qWait(300);
		QVERIFY(lib.dock->isVisible() && preview.dock->isVisible());		// before Restore Frames: what the user sees first
		QVERIFY(preview.dock->y() > lib.dock->geometry().bottom());
		QCOMPARE(preview.dock->width(), lib.dock->width());
		QVERIFY2(abs(preview.dock->height() - im->content->height() * 2 / 5) <= 10, qPrintable(QString::number(preview.dock->height())));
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
			doc.w->GetMapPane()->GetMap()->GetBounds(b);
			QCOMPARE(b[0], 0);
			QVERIFY(b[2] >= 80);
		}
		QVERIFY(abs(preview.dock->height() - im->content->height() * 2 / 5) <= 10);
	}

	void RunningWEDTests::previewSmallPanel()								// the text leaves room for the picture, and lies below it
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

	void RunningWEDTests::previewTextIsBelowPicture()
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

	void RunningWEDTests::previewCloseInDrag_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void RunningWEDTests::previewCloseInDrag()								// commands work while its button is down, as it changes no document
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

	void RunningWEDTests::libraryTakesArrows()
	{
		Doc doc = NewDoc();
		Library lib(doc);
		QVERIFY(lib.IsThere());
		lib.packs->setCurrentText("All Libraries");

		// From the Tab key the first row is the current one, as in all of Qt's lists, but no more happens
		Preview preview(doc);
		WED_MapPane * pane = doc.w->GetMapPane();
		const int tool = pane->GetCurrentTool();
		auto comes = [&]
		{
			lib.packs->setFocus();
			lib.list->setFocus(Qt::TabFocusReason);
			QTest::qWait(50);
			return lib.list->hasFocus() && lib.list->currentIndex() == lib.Index("Local") && !lib.list->selectionModel()->hasSelection() && preview.Shows().empty() && pane->GetCurrentTool() == tool;
		};
		Front(doc);
		QVERIFY(!lib.list->currentIndex().isValid() && comes());
		lib.Pick("Library");
		QVERIFY(lib.IsSelected("Library"));
		lib.Pick("Library", Qt::ControlModifier);
		lib.packs->setCurrentText("TestLib");				// fills the list again
		lib.packs->setCurrentText("All Libraries");
		QVERIFY(!lib.list->currentIndex().isValid() && comes());

		// What the user picks in the preview and the list doesn't show leaves no current row there
		lib.field->setText("one.obj");
		lib.Pick("one.obj");
		QVERIFY(lib.IsSelected("one.obj") && lib.list->currentIndex() == lib.Index("one.obj"));
		static_cast<WED_LibraryPreviewWidget *>(ImplOf(doc.w)->findChild<QDockWidget *>("library_preview")->widget())->on_pick("test/a/two.obj");
		QVERIFY(!lib.list->currentIndex().isValid() && !lib.list->selectionModel()->hasSelection());
		QCOMPARE(preview.Shows(), string("test/a/two.obj"));
		lib.field->clear();
		lib.list->collapseAll();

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

	void RunningWEDTests::libraryModelIsSound()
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

	void RunningWEDTests::libraryFilter()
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

	void RunningWEDTests::libraryKeepsItsStateOverRebuild_data()
	{
		QTest::addColumn<QString>("why");
		for (const char * w : { "scan", "other library" }) QTest::newRow(w) << w;
	}
	void RunningWEDTests::libraryKeepsItsStateOverRebuild()				// and the map and the preview keep theirs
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

	void RunningWEDTests::librarySearchLeavesSelectedItemInView()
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

	void RunningWEDTests::libraryShowsTips()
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

	void RunningWEDTests::libraryShowsIcons()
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

	void RunningWEDTests::previewClickMarksRow()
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

	// Wherever in the panel: a name is saved, a line choice is cancelled
	void RunningWEDTests::clickInLibraryEndsEdit_data()
	{
		QTest::addColumn<QString>("where");
		for (const char * w : { "row", "below the rows", "scroll bar", "search", "libraries", "margin", "title", "strip", "strip, floating", "preview", "preview's title", "hierarchy" })
			QTest::newRow(w) << w;
	}
	void RunningWEDTests::clickInLibraryEndsEdit()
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

		const string before = doc.Content();
		EditOption(doc);
		doc.Type("X");
		QCOMPARE(OptionOf(doc, "Name").string_val, string("N"));
		click();
		QCOMPARE(OptionOf(doc, "Name").string_val, string("X"));

		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::libraryKeepsKeysFromScenery()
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

	void RunningWEDTests::libraryKeepsUnusedKeys_data()
	{
		QTest::addColumn<QString>("place");
		QTest::newRow("docked") << "left";
		QTest::newRow("floating") << "floating";
	}
	void RunningWEDTests::libraryKeepsUnusedKeys()					// only shortcuts of the menus go to the document
	{
		QFETCH(QString, place);
		SetDefaultWindow(1000, 640);
		Doc doc = NewDoc();
		FILL(doc);
		RoomForMap(doc);									// for a shape, beside the library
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
			for (Qt::Key k : { Qt::Key_Delete, Qt::Key_Backspace, Qt::Key_Return, Qt::Key_V })		// Escape: see escapeGoesToTheMap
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

	void RunningWEDTests::libraryFollowsPackages_data()
	{
		QTest::addColumn<QString>("place");
		QTest::newRow("shown") << "left";
		QTest::newRow("closed") << "closed";
	}
	void RunningWEDTests::libraryFollowsPackages()							// their numbers change with every new one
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
		if (!APL)										// there the list is a menu, and has the font of menus whatever the box has
		{
			const QFont font = lib.packs->font();
			const int width = lib.packs->view()->minimumWidth();
			QFont large = font;
			large.setPixelSize(lib.packs->screen()->availableGeometry().width() / 8);		// as names that are too long for the screen
			lib.packs->setFont(large);								// some styles measure with the font of the box, others with that of the list
			lib.packs->view()->setFont(large);
			gPackageMgr->Rescan(true);
			QCOMPARE(lib.packs->view()->minimumWidth(), lib.packs->screen()->availableGeometry().width());
			lib.packs->setFont(font);
			lib.packs->view()->setFont(font);
			gPackageMgr->Rescan(true);
			QCOMPARE(lib.packs->view()->minimumWidth(), width);
		}
		QCOMPARE(lib.Rows(), rows);
		lib.packs->setCurrentText("AAA");
		QVERIFY(QDir(dir.filePath("AAA")).removeRecursively());
		gPackageMgr->Rescan(true);
		QCOMPARE(lib.packs->findText("AAA"), -1);
		QCOMPARE(lib.packs->currentText(), QString("Laminar Library"));
		QCOMPARE(lib.Rows(), QStringList());
		QCOMPARE(lib.field->text(), QString("obj"));
	}

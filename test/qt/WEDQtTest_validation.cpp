// Tests of WED: validation. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

struct AllButtonLayouts {											// also of dialogs that open while this lives: a later change would arrange their buttons again
	static inline ButtonLayout * sStyle = nullptr;					// stays: the style below can't go back to a life without it
	AllButtonLayouts(int layout)
	{
		if (!sStyle) qApp->setStyle(sStyle = new ButtonLayout(-1, qApp->style()));
		sStyle->layout = layout;
	}
	~AllButtonLayouts()		{ sStyle->layout = -1; }
};

	QStringList	RunningWEDTests::TabOrder(QDialog * dialog)				// of the buttons in the last row
	{
		QStringList out;
		for (QWidget * w = dialog->nextInFocusChain(); w != dialog; w = w->nextInFocusChain())
			if (QPushButton * b = qobject_cast<QPushButton *>(w); b && qobject_cast<QDialogButtonBox *>(b->parentWidget())) out << b->text();
		return out;
	}
	bool	RunningWEDTests::CancelIsLeftOfDefault(QDialog * dialog)
	{
		QDialogButtonBox * box = dialog->findChild<QDialogButtonBox *>();
		for (QAbstractButton * b : box->buttons())
			if (box->buttonRole(b) == QDialogButtonBox::AcceptRole) return box->button(QDialogButtonBox::Cancel)->x() < b->x();
		return false;
	}
	void RunningWEDTests::tabComesToCancelLast_data()		{ EachButtonLayout("layout"); }
	void RunningWEDTests::tabComesToCancelLast()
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
	void RunningWEDTests::tabComesToCancelLastGateway_data()		{ EachButtonLayout("layout"); }
	void RunningWEDTests::tabComesToCancelLastGateway()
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

	void RunningWEDTests::validateRowSelectsAndZooms()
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

	void RunningWEDTests::validateRowAfterEdits()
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

	void RunningWEDTests::validateClickKeepsTypedText_data()
	{
		QTest::addColumn<bool>("other_window");					// was active since
		QTest::newRow("at once") << false;
		QTest::newRow("after another document") << true;
	}
	void RunningWEDTests::validateClickKeepsTypedText()
	{
		QFETCH(bool, other_window);
		Doc other = NewDoc(), doc = NewDoc();
		FILL(doc);
		QPointer<QDialog> dialog = ShowProblems(doc);
		QVERIFY(dialog);
		Front(doc);
		EditName(doc, "Tower");
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QVERIFY(!doc.Find("Typed"));
		if (other_window) Front(other);
		dialog->activateWindow();
		QVERIFY(QTest::qWaitForWindowFocused(dialog));
		ClickProblem(dialog, "Odd taxiway");
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
		QCOMPARE(Selected(doc), string("Taxi"));
		Front(doc);
		doc.Key(Qt::Key_D, Qt::ControlModifier);				// the keys go to the document again
		QCOMPARE(Selected(doc), string());
	}

	void RunningWEDTests::validateAgain()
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

	void RunningWEDTests::validateAgainKeepsTheList()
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

	void RunningWEDTests::validateFocusStaysInList_data()						// when the zoom button that has it is disabled
	{
		QTest::addColumn<bool>("again");
		QTest::newRow("objects gone") << false;
		QTest::newRow("validated again") << true;
	}
	void RunningWEDTests::validateFocusStaysInList()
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

	void RunningWEDTests::validateAgainWhileMinimized()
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

	void RunningWEDTests::validateKeys()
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

	void RunningWEDTests::validateOnExport()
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

	void RunningWEDTests::gatewayAndValidateWindowsClose_data()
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

	void RunningWEDTests::gatewayAndValidateWindowsClose()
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

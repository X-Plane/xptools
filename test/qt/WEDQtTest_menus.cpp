// Tests of WED: keys, menus and commands. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

class CommandWindow : public GUI_Window {
public:
	CommandWindow(int style = xwin_style_resizable) : GUI_Window("Commands", style | xwin_style_visible, kBounds, gApplication) { }

	int		HandleCommand(int cmd) override		{ log << QString("command %1").arg(cmd); return 1; }
	int		CanHandleCommand(int cmd, string& ioName, int& ioCheck) override
	{
		if (cmd == gui_Undo) ioName = "Undo it";
		ioCheck = cmd == cmd_Sub;
		return cmd == gui_Save || cmd == cmd_Sub;
	}
	void	Type(int key, Qt::KeyboardModifiers m = Qt::ControlModifier)
	{
		QTest::keyClick(mImpl->windowHandle(), Qt::Key(key), m);
	}
	QMenuBar *	Bar(void)	{ return qobject_cast<QMenuBar *>(mImpl->menuWidget()); }

	QStringList	log;
};

	void WEDTests::menusAndCommands()
	{
		static const GUI_MenuItem_t edit_menu[] = {
			{ "&Undo",	'Z',	gui_ControlFlag,	0,	gui_Undo },
			{ "-",		0,		0,					0,	0 },
			{ "More",	0,		0,					0,	0 },
			{ "&Save",	'S',	gui_ControlFlag,	0,	gui_Save },
			{ NULL,		0,		0,					0,	0 } };
		static const GUI_MenuItem_t more_menu[] = {
			{ "Sub",	'U',	gui_ControlFlag,	0,	cmd_Sub },
			{ NULL,		0,		0,					0,	0 } };

		// The start window exists before the menus do
		CommandWindow w;
		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QVERIFY2(!w.Bar(), "a test before this one has made menus, and they stay until the program ends. It has to be the first one that does");
		GUI_Menu edit = gApplication->CreateMenu("&Edit", edit_menu, gApplication->GetMenuBar(), 0);
		gApplication->CreateMenu("More", more_menu, edit, 2);
		QVERIFY(w.Bar());
		QTRY_COMPARE(w.mImpl->content->size(), QSize(400, 300));
		QMenu * menu = w.Bar()->actions()[0]->menu();
		QCOMPARE(menu->actions().size(), 4);
		QVERIFY(menu->actions()[2]->menu());

		QTRY_VERIFY(w.mImpl->ready);						// or the menus don't ask
		emit menu->aboutToShow();
		QCOMPARE(menu->actions()[0]->text(), QString("Undo it"));
		QVERIFY(!menu->actions()[0]->isEnabled());
		QVERIFY(menu->actions()[3]->isEnabled());
		emit menu->actions()[2]->menu()->aboutToShow();
		QVERIFY(menu->actions()[2]->menu()->actions()[0]->isChecked());
		emit menu->actions()[2]->menu()->aboutToHide();
		emit menu->aboutToHide();

		w.Type('S');
		w.Type('U');
		w.Type('Z');
		QCOMPARE(w.log, (QStringList{ QString("command %1").arg(gui_Save), QString("command %1").arg(cmd_Sub) }));

		// GUI keeps a command until the button is up
		w.log.clear();
		{
			ColorPane pane(&w, 0, 0, 400, 300, 0, 0, 0);
			QTest::mousePress(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
			w.Type('S');
			QCOMPARE(w.log, QStringList());
			QTest::mouseRelease(w.mImpl->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
			QCOMPARE(w.log, QStringList(QString("command %1").arg(gui_Save)));
		}

		// Dialogs have no menu bar, except on the Mac, but the shortcuts work
		{
			CommandWindow dialog(xwin_style_modal);
			QVERIFY(QTest::qWaitForWindowActive(dialog.mImpl->windowHandle()));
			QTRY_VERIFY(dialog.mImpl->ready && QApplication::activeWindow() == dialog.mImpl);	// or it gets no shortcuts
			QCOMPARE(dialog.Bar() != nullptr, bool(APL));
			dialog.Type('S');
			QCOMPARE(dialog.log.size(), 1);
		}

		QEvent quit(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &quit);
		QCOMPARE(static_cast<TestApp *>(gApplication)->log, QStringList("can quit?"));
		QVERIFY(!quit.isAccepted());
	}

	// On the Mac all windows share the items for these, so they can come from any of them. Like the 3D preview, this window has no
	// way to the application, not even through its commander.
	void WEDTests::appCommandsReachTheApplication_data()
	{
		QTest::addColumn<bool>("hidden");
		QTest::newRow("active") << false;
		QTest::newRow("hidden") << true;
	}
	void WEDTests::appCommandsReachTheApplication()
	{
		QFETCH(bool, hidden);
		TestWindow w;
		if (hidden)	w.SetVisible(false);
		else		QVERIFY(QTest::qWaitForWindowActive(w.mImpl->windowHandle()));
		QStringList& log = static_cast<TestApp *>(gApplication)->log;
		log.clear();
		for (int cmd : { gui_About, gui_Prefs, gui_Quit })
		{
			string name;
			int check = 0;
			QVERIFY2(w.MenuQuery(cmd, name, check), QTest::toString(cmd));
			w.MenuPicked(cmd);
		}
		QCOMPARE(log, (QStringList{ "about", "prefs", "can quit?" }));
		string name;
		int check = 0;
		QVERIFY(!w.MenuQuery(gui_Save, name, check));
	}

// A window with a text field, alone or in another widget
struct FieldWindow : public XWin, public GUI_Commander {
	QLineEdit *		field = new QLineEdit("text");
	GUI_QtFocus *	focus;

	explicit FieldWindow(bool alone) : XWin(0, "Field", xwin_style_visible | xwin_style_resizable, 50, 50, 400, 300), GUI_Commander(gApplication)
	{
		QWidget * all = field;
		if (!alone) (new QVBoxLayout(all = new QWidget))->addWidget(field);
		SetWidget(all);
		focus = new GUI_QtFocus(this, all);
		FocusChain();
	}
	~FieldWindow()						{ delete focus; }
	bool	Closed(void) override		{ return false; }
	void	Activate(void) override	{ FocusChain(); }
	int		AcceptTakeFocus(void) override	{ return 1; }
	XWinQtImpl *	Impl(void) const	{ return mImpl; }
};

	void	RunningWEDTests::EveryShortcut(const Doc& doc)
	{
		int count = 0;
		ForEachKey(gApplication->GetMenus(), [&](const XMenuEntry& e)
		{
			if (QTest::currentTestFailed()) return;
			QVERIFY2(e.flags & (gui_ControlFlag | gui_OptionAltFlag), ("a plain key would also do this from a panel: " + e.label).c_str());
			string name;
			int check = 0;
			bool allowed = doc.w->MenuQuery(e.cmd, name, check);
			if (e.cmd == gui_Quit || e.cmd == gui_Close || e.cmd == gui_Save || e.cmd == wed_ExportToGateway ||
				e.cmd == wed_ImportGateway || e.cmd == wed_UpdateMetadata || e.cmd == wed_ExportGateway)
				return;
			vector<XWinQtImpl *> before_windows = Windows();
			vector<bool> visible;
			for (XWinQtImpl * im : before_windows) visible.push_back(im->isVisible());
			string before = doc.Content();
			int dirty = doc.d->GetArchive()->IsDirty();

			QWidgetList shown;
			for (QWidget * w : QApplication::topLevelWidgets()) if (w->isVisible()) shown << w;
			int key = e.key == GUI_KEY_UP ? Qt::Key_Up : e.key == GUI_KEY_DOWN ? Qt::Key_Down : e.key;
			doc.Key(key, Modifiers(e.flags));
			QTest::qWait(20);
			++count;

			QVERIFY2(doc.IsOpen(), e.label.c_str());
			bool changed = doc.Content() != before || doc.d->GetArchive()->IsDirty() != dirty;
			QVERIFY2(!changed || allowed, ("changes the document without being allowed: " + e.label).c_str());
			QVERIFY2(!gApplication->IsDeferring(), e.label.c_str());

			QList<QPointer<QWidget>> now;		// the waiting can delete some
			for (QWidget * w : QApplication::topLevelWidgets()) now << w;
			for (const QPointer<QWidget>& w : now)
				if (w && w->isVisible() && w->windowType() != Qt::Popup && !shown.contains(w.data())) WaitForSystem(w);
			CloseExtraWindows(before_windows);
			for (size_t n = 0; n < before_windows.size(); ++n)
				if (ImplOf(before_windows[n]->owner) == before_windows[n] && before_windows[n]->isVisible() && !visible[n])
					before_windows[n]->hide();
			if (WED_StartWindow::CountOpenDocuments() > 1)		// Open Package
				for (int n = WED_StartWindow::CountOpenDocuments() - 1; n >= 0; --n)
				{
					WED_Document * d; WED_DocumentWindow * w; string package;
					WED_StartWindow::GetNthOpenDocument(n, d, w, package);
					if (d != doc.d) d->TryClose();
				}
			QTest::qWait(20);
			WED_UndoMgr * um = doc.d->GetUndoMgr();
			while (doc.d->GetArchive()->IsDirty() > dirty && um->HasUndo()) um->Undo();
			while (doc.d->GetArchive()->IsDirty() < dirty && um->HasRedo()) um->Redo();
			QVERIFY2(doc.Content() == before, ("can't be undone: " + e.label).c_str());
			Front(doc);
			if (QTest::currentTestFailed()) fprintf(stderr, "after %s\n", e.label.c_str());
		});
		QVERIFY(QTest::currentTestFailed() || count > 30);
	}

	void RunningWEDTests::everyShortcutWithEmptySelection()
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Key(Qt::Key_D, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 0);
		EveryShortcut(doc);
	}

	void RunningWEDTests::everyShortcutWithWrongSelection()
	{
		Doc doc = NewDoc();
		FILL(doc);
		for (const char * what : { "Taxi", "Hangar" })
		{
			doc.Select(what);
			QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 1);
			string before = doc.Content();
			int dirty = doc.d->GetArchive()->IsDirty();
			doc.Key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
			QTest::qWait(20);
			QVERIFY(doc.Content() == before);
			QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
			EveryShortcut(doc);
		}
	}

	// Ctrl+Down is Select Children: if refused, Qt gives it to the tree, where it selects nothing. But the preview moves with it.
	void RunningWEDTests::refusedArrowsInWED()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Hangar");
		ISelection * sel = WED_GetSelect(doc.d);
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(doc.Find("Hangar")));
		doc.Key(Qt::Key_Down, Qt::ControlModifier);
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(doc.Find("Hangar")));
		doc.Key(Qt::Key_Down);
		QVERIFY(!sel->IsSelected(doc.Find("Hangar")));

		doc.w->DispatchHandleCommand(wed_TogglePreviewWindow);
		WED_MapPreviewWindow * preview = FindWindow_<WED_MapPreviewWindow>();
		QVERIFY(preview);
		QTRY_COMPARE(QApplication::activeWindow(), ImplOf(preview));
		auto height = [&]
		{
			preview->MapPreviewPane()->ToPrefs(doc.d);
			return doc.d->ReadDoublePref("map_preview_window/camera_agl", 0, IDocPrefs::pref_type_doc);
		};
		const double before = height();
		QTest::keyPress(ImplOf(preview)->windowHandle(), Qt::Key_Up, Qt::ControlModifier);
		QTRY_VERIFY(height() > before);
		QTest::keyRelease(ImplOf(preview)->windowHandle(), Qt::Key_Up, Qt::ControlModifier);
		QTest::qWait(1000);									// it slows down first
		const double after = height();
		QTest::qWait(200);
		QCOMPARE(height(), after);
		preview->Hide();
	}

	void RunningWEDTests::previewTakesItsOwnCommands()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_MapPreviewWindow * preview = FindWindow_<WED_MapPreviewWindow>();
		QVERIFY(preview);
		string name;
		int check = 0;
		QVERIFY(doc.w->DispatchCanHandleCommand(gui_Save, name, check));		// refused below, though the document would take it
		for (bool visible : { false, true })
		{
			if (visible) preview->Show(); else preview->Hide();
			vector<int> taken;
			for (int cmd = gui_About; cmd <= wed_ESRIUses; ++cmd)
			{
				check = 0;
				if (preview->DispatchCanHandleCommand(cmd, name, check)) taken.push_back(cmd);
				QCOMPARE(check, int(visible && cmd == wed_TogglePreviewWindow));		// the answer of the document's window
			}
			QCOMPARE(taken, (vector<int>{ wed_TogglePreviewWindow, wed_ShowMapAreaInPreviewWindow, wed_CenterMapOnPreviewCamera }));
			for (int cmd : { gui_About, gui_Prefs, gui_Quit })
				QVERIFY2(preview->MenuQuery(cmd, name, check), QTest::toString(cmd));
		}
		preview->Hide();
	}

	void RunningWEDTests::textFieldKeepsItsKeys()
	{
		SetDefaultWindow(1000, 640);
		Doc doc = NewDoc();
		RoomForMap(doc);
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);					// so that an undo in the document would show
		QVERIFY(!doc.Find("Hangar"));
		WED_MapPane * pane = doc.w->GetMapPane();
		const int tool = pane->GetCurrentTool();
		const string before = doc.Content();
		const int dirty = doc.d->GetArchive()->IsDirty();
		p.Click(p.field);
		QVERIFY(p.field->hasFocus());
		// Also with nothing to undo
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::ControlModifier), Qt::ControlModifier | Qt::ShiftModifier })
		{
			doc.Key(Qt::Key_Z, m);
			QVERIFY(doc.Content() == before);
		}
		doc.Type("ab");
		QCOMPARE(p.field->text(), QString("ab"));
		doc.Key(Qt::Key_Backspace);
		QCOMPARE(p.field->text(), QString("a"));
		doc.Key(Qt::Key_Delete);
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QCOMPARE(p.field->text(), QString("ab"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QCOMPARE(p.field->text(), QString("a"));
		doc.Type("v");
		QCOMPARE(p.field->text(), QString("av"));
		QVERIFY(doc.Content() == before);
		QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
		QCOMPARE(pane->GetCurrentTool(), tool);

		// Return, which the field has no use for: Qt offers it to the widgets around it, and in the map it finishes a shape
		for (int n = 0; n < pane->CountTools(); ++n)
			if (pane->GetNthTool(n) && string(pane->GetNthTool(n)->GetToolName()) == "Taxiway") pane->SetCurrentTool(n);
		int b[4];
		pane->GetMap()->GetBounds(b);
		const QPoint c = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		for (QPoint at : { c, c + QPoint(80, 0), c + QPoint(80, 60) })
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		for (QWidget * w : { (QWidget *) p.field, p.plain })
		{
			p.Click(w);
			doc.Key(Qt::Key_Return);
			QVERIFY(doc.Content() == before);
		}
		ImplOf(doc.w)->content->setFocus();
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Content() != before);
	}

	void RunningWEDTests::textFieldGetsEditCommands()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Taxi");
		const string before = doc.Content();
		string name;
		int check = 0;
		p.Click(p.field);
		doc.Type("ab");
		p.field->selectAll();
		QGuiApplication::clipboard()->setText("old");
		QVERIFY(doc.w->MenuQuery(gui_Copy, name, check));
		doc.w->MenuPicked(gui_Copy);
		QCOMPARE(QGuiApplication::clipboard()->text(), QString("ab"));
		doc.w->MenuPicked(gui_Clear);
		QCOMPARE(p.field->text(), QString());
		QVERIFY(doc.Find("Taxi"));

		// Also when there is nothing to do for the field
		QVERIFY(doc.w->MenuQuery(gui_Clear, name, check));
		doc.w->MenuPicked(gui_Clear);
		doc.Type("cd");
		doc.Key(Qt::Key_Home);
		doc.w->MenuPicked(gui_Clear);
		QCOMPARE(p.field->text(), QString("cd"));
		doc.w->MenuPicked(gui_SelectAll);
		QCOMPARE(p.field->selectedText(), QString("cd"));
		doc.w->MenuPicked(gui_Cut);
		doc.w->MenuPicked(gui_Paste);
		doc.w->MenuPicked(gui_Paste);
		QCOMPARE(p.field->text(), QString("cdcd"));
		QVERIFY(doc.Content() == before);

		// The menu bar takes Qt's focus when it is used with the keyboard
		QMenuBar * bar = qobject_cast<QMenuBar *>(ImplOf(doc.w)->menuWidget());
		if (bar && !APL)
		{
			bar->setFocus(Qt::MenuBarFocusReason);
			doc.w->MenuPicked(gui_SelectAll);
			QCOMPARE(p.field->selectedText(), QString("cdcd"));
			p.field->setFocus(Qt::MenuBarFocusReason);
		}
		// Other commands are for the document
		QVERIFY(doc.w->MenuQuery(gui_SelectNone, name, check));
		doc.w->MenuPicked(gui_SelectNone);
		QCOMPARE(WED_GetSelect(doc.d)->GetSelectionCount(), 0);
	}

	void RunningWEDTests::menuLettersAreUnique()								// Alt+F, P only marks one of two items with a P
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		int seen = 0;
		QStringList doubles;
		std::function<void(const QList<QAction *>&, const QString&)> look = [&](const QList<QAction *>& actions, const QString& menu)
		{
			map<QChar, QString> letters;
			for (QAction * a : actions)
			{
				const QString text = a->text(), plain = QString(text).remove("&&");		// not QKeySequence::mnemonic, which finds none on the Mac
				if (const qsizetype at = plain.indexOf('&'); at >= 0 && at + 1 < plain.size())
				{
					++seen;
					QString& first = letters[plain[at + 1].toUpper()];
					if (!first.isEmpty()) doubles << menu + ": " + first + ", " + text;
					first = text;
				}
				if (!a->menu()) continue;
				emit a->menu()->aboutToShow();				// gives them their names
				look(a->menu()->actions(), text);
				emit a->menu()->aboutToHide();
			}
		};
		look(qobject_cast<QMenuBar *>(ImplOf(doc.w)->menuWidget())->actions(), "bar");
		QVERIFY(seen > 80);
		QCOMPARE(doubles, QStringList());
	}

	void RunningWEDTests::undoFromMenuGoesToFieldFirst()
	{
		Doc doc = NewDoc();
		FILL(doc);
		TestPanel p(doc);
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		QVERIFY(!doc.Find("Hangar"));
		p.Click(p.field);
		doc.Type("a");
		string name;
		int check = 0;
		QVERIFY(doc.w->MenuQuery(gui_Undo, name, check));
		QCOMPARE(name, string("&Undo"));				// not that of the document
		doc.w->MenuPicked(gui_Undo);
		QCOMPARE(p.field->text(), QString());
		QVERIFY(!doc.Find("Hangar"));
		doc.w->MenuPicked(gui_Redo);
		QCOMPARE(p.field->text(), QString("a"));
		doc.w->MenuPicked(gui_Undo);
		doc.w->MenuPicked(gui_Undo);
		QVERIFY(doc.Find("Hangar"));
		p.field->setText("");							// forgets its undo and redo
		doc.w->MenuPicked(gui_Redo);
		QVERIFY(!doc.Find("Hangar"));
	}

	void RunningWEDTests::editMenuInRename()										// GUI_QtFocus gives the Edit menu to the editor
	{
		Start s(mStart);
		const string a = NewPackage();
		auto can = [](int cmd) { string name; int check = 0; return gApplication->DispatchCanHandleCommand(cmd, name, check) != 0; };
		s.StartEdit(a);
		QVERIFY(s.Editor());
		QVERIFY(can(gui_SelectAll) && can(gui_Paste));
		s.Editor()->deselect();
		gApplication->DispatchHandleCommand(gui_SelectAll);
		QCOMPARE(s.Editor()->selectedText().toStdString(), a);
		QTest::keyClick(s.Editor(), Qt::Key_Escape);
		QTRY_VERIFY(!s.Editor() && !can(gui_Paste));
		QVERIFY(s.IsFolder(a));
	}

	void RunningWEDTests::editMenuInWidgetWindow_data()
	{
		QTest::addColumn<bool>("alone");
		QTest::addColumn<bool>("before");					// the field has the focus before there is a GUI_QtFocus
		QTest::newRow("in a widget") << false << false;
		QTest::newRow("alone") << true << false;
		QTest::newRow("in a widget, focus first") << false << true;
		QTest::newRow("alone, focus first") << true << true;
	}
	void RunningWEDTests::editMenuInWidgetWindow()								// also if the widget of the window takes the focus itself
	{
		QFETCH(bool, alone);
		QFETCH(bool, before);
		FieldWindow w(alone);
		QVERIFY(QTest::qWaitForWindowActive(w.Impl()->windowHandle()));
		w.field->setFocus();
		QTRY_VERIFY(w.field->hasFocus());
		if (before)											// on the Mac so already in the constructor
		{
			delete w.focus;
			w.focus = new GUI_QtFocus(&w, w.Impl()->content);
		}
		w.field->deselect();
		string name;
		int check = 0;
		QTRY_VERIFY(gApplication->DispatchCanHandleCommand(gui_SelectAll, name, check));
		gApplication->DispatchHandleCommand(gui_SelectAll);
		QCOMPARE(w.field->selectedText(), QString("text"));
	}

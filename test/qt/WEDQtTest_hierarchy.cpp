// Tests of WED: the hierarchy. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

struct Heard : public GUI_Listener {					// what the archive tells, and what the document is then
	const Doc&				doc;
	int						changed = 0;
	vector<string>			ephemeral;
	bool					open = false;				// a command, at the last one
	explicit Heard(const Doc& d) : doc(d)				{ doc.d->GetArchive()->AddListener(this); }
	void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override
	{
		changed += msg == msg_ArchiveChanged;
		if (msg != msg_ArchiveChangedEphemerally) return;
		ephemeral.push_back(doc.Content());
		open = doc.d->GetUndoMgr()->IsCommandOpen();
	}
};

// Without a real drag, so on all systems. Qt refuses events without a source in InternalMove. Its rule that nothing can be dropped on what is dragged
// needs a source, so only a real drag shows that.
struct FakeDrag {
	const Hierarchy&			tree;
	std::unique_ptr<QMimeData>	data;

	explicit FakeDrag(const Hierarchy& t) : tree(t), data(t.model->mimeData({}))
	{
		tree.list->setDragDropMode(QAbstractItemView::DragDrop);
		QDragEnterEvent e(QPointF(5, 5), Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
	}
	~FakeDrag()
	{
		QDragLeaveEvent e;
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		tree.list->setDragDropMode(QAbstractItemView::InternalMove);
	}
	bool	Move(QPoint at) const							// true if it could be dropped there
	{
		QDragMoveEvent e(QPointF(at), Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		return e.isAccepted();
	}
	bool	Drop(QPoint at) const
	{
		QDropEvent e(at, Qt::MoveAction, data.get(), Qt::NoButton, Qt::NoModifier);
		QCoreApplication::sendEvent(tree.list->viewport(), &e);
		return e.isAccepted();
	}
};

// Who asks for the frames of widgets that should be still: what happens between two of them, and from where each widget is marked as dirty
class FrameTrace : public QObject {
public:
	FrameTrace(const QWidgetList& watched) : mWatched(watched)
	{
		sTrace = this;
		QLoggingCategory::setFilterRules("qt.widgets.painting.info=true");		// "Marking ... dirty", straight from QWidget::update
		mBefore = qInstallMessageHandler(Message);
		qApp->installEventFilter(this);
	}
	~FrameTrace()
	{
		qInstallMessageHandler(mBefore);
		QLoggingCategory::setFilterRules(QString());
		sTrace = nullptr;
	}
	QString	Text(void) const			// a line each, as CI shows only three more
	{
		return QString("%1 frames, the last of %2; before it: %3").arg(mFrames).arg(mRegion, mEvents.join(", ")).left(1100) + "\n   " + mStacks.join("\n   ");
	}

private:

	bool	eventFilter(QObject * o, QEvent * e) override
	{
		if (e->type() == QEvent::Paint && mWatched.contains(o))
		{
			++mFrames;
			mRegion = QString("%1 with ").arg(o->metaObject()->className()) + QTest::toString(static_cast<QPaintEvent *>(e)->region().boundingRect());
			mEvents.swap(mSince);
			mSince.clear();
		}
		const QString what = QString("%1 of %2 %3").arg(QMetaEnum::fromType<QEvent::Type>().valueToKey(e->type()), o->metaObject()->className(), o->objectName());
		if (mSince.size() < 40 && !mSince.contains(what)) mSince << what;
		return false;
	}
	static void	Message(QtMsgType type, const QMessageLogContext& at, const QString& text)
	{
		if (!sTrace || !at.category || strcmp(at.category, "qt.widgets.painting"))
		{
			if (sTrace) sTrace->mBefore(type, at, text);
			return;
		}
		if (!text.startsWith("Marking") || !text.contains("dirty") || sTrace->mStacks.size() == 3) return;
		QString line = text.left(300) + ": ";
#if !IBM
		void * frames[40];
		const int count = backtrace(frames, 40);
		char ** names = backtrace_symbols(frames, count);
		for (int n = 2; n < count; ++n)
		{
			const QStringList words = QString(names[n]).replace('(', ' ').replace('+', " + ").simplified().split(' ');
			const int plus = words.indexOf("+");
			const QByteArray name = plus > 0 ? words[plus - 1].toLatin1() : QByteArray();
			char * plain = abi::__cxa_demangle(name.data(), nullptr, nullptr, nullptr);
			line += QString(plain ? plain : name.data()).section('(', 0, 0).left(60) + " < ";
			free(plain);
		}
		free(names);
#endif
		line = line.left(1100);
		if (!sTrace->mStacks.contains(line)) sTrace->mStacks << line;
	}

	static inline FrameTrace *	sTrace = nullptr;
	QWidgetList			mWatched;
	QtMessageHandler	mBefore;
	int					mFrames = 0;
	QString				mRegion;
	QStringList			mEvents, mSince, mStacks;
};

	// "G(A M(B))" is a group with an object and another group in it. New groups get their name from a counter, so it's left out.
	string	RunningWEDTests::Tree(WED_Thing * t)
	{
		string s, n;
		for (int i = 0; i < t->CountChildren(); ++i)
		{
			WED_Thing * c = t->GetNthChild(i);
			c->GetName(n);
			if (n.compare(0, 6, "Group ") == 0) n = "new";
			s += (i ? " " : "") + n;
			if (c->CountChildren()) s += "(" + Tree(c) + ")";
		}
		return s;
	}
	void	RunningWEDTests::SelectAll(const Doc& doc, const string& names)
	{
		ISelection * sel = WED_GetSelect(doc.d);
		doc.d->GetArchive()->StartCommand("Select");
		sel->Clear();
		for (const QString& n : QString::fromStdString(names).split(' ')) sel->Insert(doc.Find(n.toStdString()));
		doc.d->GetArchive()->CommitCommand();
	}

	void RunningWEDTests::groupNestedSelection_data()
	{
		QTest::addColumn<QString>("select");
		QTest::addColumn<bool>("group");						// or ungroup
		QTest::addColumn<QString>("tree");
		QTest::addColumn<QString>("selected");
		QTest::addColumn<bool>("inner_first");					// the inner objects have the smaller numbers
		auto row = [](const char * name, const char * select, bool group, const char * tree, const char * selected = "new")
		{
			for (bool inner_first : { false, true })
				QTest::addRow("%s, %s numbers inside", name, inner_first ? "small" : "large") << select << group << tree << selected << inner_first;
		};
		row("group with its object",	"G A",		true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("group with one deeper",	"G B",		true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("all three levels",			"G M B",	true, "new(G(A M(B))) K(1 2 3 4 5) C");
		row("and one beside it",		"G A C",	true, "new(G(A M(B)) C) K(1 2 3 4 5)");
		row("in another group",			"M B",		true, "G(A new(M(B))) K(1 2 3 4 5) C");
		row("from two groups",			"M B 2",	true, "new(M(B) 2) G(A) K(1 3 4 5) C");
		row("from the end of a group",	"5 C",		true, "G(A M(B)) new(5 C) K(1 2 3 4)");
		row("nothing nested",			"A M",		true, "G(new(A M(B))) K(1 2 3 4 5) C");
		row("ungroup both",				"G M",		false, "A B K(1 2 3 4 5) C", "A B");
		row("ungroup one",				"G",		false, "A M(B) K(1 2 3 4 5) C", "A M");
	}
	void RunningWEDTests::groupNestedSelection()									// what is in a selected group stays there
	{
		QFETCH(QString, select);
		QFETCH(bool, group);
		QFETCH(QString, tree);
		QFETCH(QString, selected);
		QFETCH(bool, inner_first);
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		map<string, WED_Thing *> t;
		vector<string> names = { "G", "M", "K", "A", "B", "C", "1", "2", "3", "4", "5" };
		if (inner_first) std::reverse(names.begin(), names.end());
		world->StartCommand("Make");
		for (const string& n : names)
		{
			if (n == "G" || n == "M" || n == "K")	t[n] = WED_Group::CreateTyped(world->GetArchive());
			else									t[n] = WED_ObjPlacement::CreateTyped(world->GetArchive());
			t[n]->SetName(n);
		}
		auto put = [&](const char * what, WED_Thing * in) { t[what]->SetParent(in, in->CountChildren()); };
		put("G", world); put("K", world); put("C", world);
		put("A", t["G"]); put("M", t["G"]); put("B", t["M"]);
		for (const char * n : { "1", "2", "3", "4", "5" }) put(n, t["K"]);
		world->CommitCommand();
		QCOMPARE(Tree(world), string("G(A M(B)) K(1 2 3 4 5) C"));
		SelectAll(doc, select.toStdString());
		const string before = doc.Content();

		string label;
		int check = 0;
		const int cmd = group ? wed_Group : wed_Ungroup;
		QVERIFY(doc.w->MenuQuery(cmd, label, check));
		doc.w->MenuPicked(cmd);
		QCOMPARE(Tree(world), tree.toStdString());
		QCOMPARE(Selected(doc), selected.toStdString());
		const string after = doc.Content();
		doc.w->UpdateNow();
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);
		doc.d->GetUndoMgr()->Redo();
		QVERIFY(doc.Content() == after);
	}

	void RunningWEDTests::groupAirportWithItsParts()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = doc.Find("Taxi")->GetParent();
		string label, name;
		int check = 0;
		apt->GetName(name);
		SelectAll(doc, "Taxi");
		QVERIFY(doc.w->MenuQuery(wed_Group, label, check));		// stays in the airport

		apt->StartCommand("Select");
		WED_GetSelect(doc.d)->Insert(apt);
		apt->CommitCommand();
		const int parts = apt->CountChildren();
		QVERIFY(doc.w->MenuQuery(wed_Group, label, check));
		doc.w->MenuPicked(wed_Group);
		QCOMPARE(Selected(doc), string("new"));
		QCOMPARE(apt->GetParent()->GetParent(), WED_GetWorld(doc.d));
		QCOMPARE(apt->CountChildren(), parts);
		QCOMPARE(doc.Find("Taxi")->GetParent(), apt);

		// Without its airport it can't go into a group of the world
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Make");
		WED_ObjPlacement * beside = WED_ObjPlacement::CreateTyped(world->GetArchive());
		beside->SetName("Beside");
		beside->SetParent(world, 0);
		world->CommitCommand();
		SelectAll(doc, "Taxi Beside");
		QVERIFY(!doc.w->MenuQuery(wed_Group, label, check));
	}

	void RunningWEDTests::changedState_data()
	{
		QTest::addColumn<QString>("steps");
		QTest::addColumn<QString>("changed");					// after each step
		// e: edit, n: a command that does nothing, a: aborted command, u: undo, r: redo, s: save, R: Revert
		// m: edits that are taken back with UndoToMark, as the Gateway export does, p: no redo steps any more, E: more edits than undo steps, U: undo all
		auto row = [](const char * steps, const char * changed) { QTest::newRow(steps) << steps << changed; };
		row("s e u r u",		"0 1 0 1 0");
		row("s e s u r",		"0 1 0 1 0");					// back to what was saved
		row("s e s u e",		"0 1 0 1 1");					// what was saved is gone for good
		row("s e s u e u r u",	"0 1 0 1 1 1 1 1");
		row("s e s u e s u r",	"0 1 0 1 1 0 1 0");
		row("s e e s u u e e",	"0 1 1 0 1 1 1 1");
		row("s e s u p e",		"0 1 0 1 1 1");
		row("s e R u e",		"0 1 0 1 1");
		row("s e R u r",		"0 1 0 1 0");
		row("s e e R u u e e e","0 1 1 0 1 1 1 1 1");
		row("s a",				"0 0");
		row("s e s u a r",		"0 1 0 1 1 0");
		row("s e s u n",		"0 1 0 1 1");
		row("s e s n u",		"0 1 0 1 1");
		row("s n s",			"0 1 0");						// not all edits are known to undo, so an empty command counts as one
		row("s m",				"0 0");
		row("s e s u m e",		"0 1 0 1 1 1");
		row("s E U",			"0 1 1");
	}
	void RunningWEDTests::changedState()											// if this is wrong, WED closes without asking and the work is gone
	{
		QFETCH(QString, steps);
		QFETCH(QString, changed);
		Doc doc = NewDoc();
		WED_Archive * arch = doc.d->GetArchive();
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		int count = 0;
		arch->StartCommand("Make");
		WED_Thing * t = WED_Group::CreateTyped(arch);
		t->SetParent(WED_GetWorld(doc.d), 0);
		const int id = t->GetID();
		arch->CommitCommand();
		auto rename = [&] { static_cast<WED_Group *>(arch->Fetch(id))->SetName("Name " + to_string(++count)); };
		auto edit = [&] { arch->StartCommand("Edit"); rename(); arch->CommitCommand(); };
		const QStringList want = changed.split(' ');
		int n = 0;
		string kept;											// what was last saved or loaded
		for (const QString& step : steps.split(' '))
		{
			switch (step[0].toLatin1()) {
			case 'e':	edit();	break;
			case 'E':	for (int i = 0; i < 110; ++i) edit();	break;
			case 'n':	arch->StartCommand("Nothing"); arch->CommitCommand();	break;
			case 'a':	arch->StartCommand("Aborted"); rename(); arch->AbortCommand();	break;
			case 'u':	um->Undo();	break;
			case 'U':	while (um->HasUndo()) um->Undo();	break;
			case 'r':	um->Redo();	break;
			case 'p':	um->PurgeRedo();	break;
			case 'm':	um->MarkUndo(); edit(); edit(); QVERIFY(!um->UndoToMark());	break;
			case 's':	doc.d->Save(); break;
			case 'R':	sAnswers = { 1 }; doc.d->Revert();	break;
			}
			if (step == "s" || step == "R") kept = doc.Content();
			const QByteArray where = "after step " + QByteArray::number(n + 1) + ", " + step.toLatin1();
			QVERIFY2(doc.d->IsDirty() == (want[n] == "1"), where);
			QVERIFY2(doc.d->IsDirty() || doc.Content() == kept, where);
			++n;
		}
		QCOMPARE(n, want.size());
		QVERIFY(sAlerts.isEmpty());

		string label;
		int check = 0;
		QCOMPARE(doc.w->MenuQuery(gui_Save, label, check), want.last() == "1");
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, int(want.last() == "1"));
	}

	void RunningWEDTests::treeModel()
	{
		Doc doc = NewDoc();
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
		model.Fill("");
		QCOMPARE(model.rowCount(), 0);								// the world isn't a row
		FILL(doc);
		QVERIFY(model.Fill(""));
		QVERIFY(!model.Fill(""));
		WED_Thing * taxi = doc.Find("Taxi"), * hangar = doc.Find("Hangar"), * apt = taxi->GetParent();
		QCOMPARE(model.rowCount(), 1);
		const QModelIndex a = model.index(0, 0);
		QCOMPARE(model.GetID(a), apt->GetID());
		QCOMPARE(model.GetID(QModelIndex()), WED_GetWorld(doc.d)->GetID());
		QCOMPARE(model.rowCount(a), 3);
		QCOMPARE(model.Find(hangar->GetID()).data().toString(), QString("Hangar"));
		QCOMPARE(model.Find(hangar->GetID()).parent(), a);
		QCOMPARE(model.rowCount(model.Find(taxi->GetID())), 0);		// it has a ring with points, but isn't a folder
		QVERIFY(!model.HasRow(taxi->GetNthChild(0)->GetID()));
		QCOMPARE(model.GetFolders(), vector<int>{ apt->GetID() });

		// Name and resource, upper or lower case; and the folders above
		QVERIFY(model.Fill("hang"));
		QVERIFY(model.HasRow(apt->GetID()) && model.HasRow(hangar->GetID()) && !model.HasRow(taxi->GetID()));
		QCOMPARE(model.Find(hangar->GetID()).row(), 0);				// the taxiway before it isn't counted
		apt->StartCommand("Resource");								// else it is empty, and "^$" finds everything that has none
		dynamic_cast<IHasResource *>(hangar)->SetResource("lib/test.fac");
		apt->CommitCommand();
		model.Fill("^LIB/test.fac$");
		QCOMPARE(model.rowCount(model.Find(apt->GetID())), 1);
		PropertyVal_t line;											// the same marking at all its points: IHasAttr
		line.prop_kind = prop_EnumSet;
		line.set_val = { line_SolidYellow };
		apt->StartCommand("Marking");
		taxi->SetNthProperty(taxi->FindProperty("Line Attributes"), line);
		apt->CommitCommand();
		model.Fill("^solid yellow$");
		QVERIFY(model.HasRow(taxi->GetID()) && !model.HasRow(hangar->GetID()));
		model.Fill("nothing has this name");
		QCOMPARE(model.rowCount(), 0);
		QVERIFY(model.IsSearching());
		QVERIFY(model.Fill(""));
		QVERIFY(!model.IsSearching());
		QVERIFY(!model.Fill("$") && model.IsSearching());			// is in "^resource$", so all stay
		model.Fill("");

		const int id = hangar->GetID();
		doc.Select("Hangar");
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!model.Find(id).data().isValid());					// not filled again yet
		QCOMPARE(model.Find(id).flags() & Qt::ItemIsEditable, Qt::ItemFlags());
		QVERIFY(model.Fill("") && !model.HasRow(id));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(model.Fill("") && model.HasRow(id));
		model.Detach();
		QCOMPARE(model.rowCount(), 0);
		QCOMPARE(model.GetID(QModelIndex()), 0);
		QVERIFY(!model.Fill(""));
	}

	void RunningWEDTests::treeModelFlagsAndIcons()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QTreeView view;
		view.ensurePolished();										// else it gets the colors of its class, which the Mac has, only at the first setPalette
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		WED_Thing * hangar = doc.Find("Hangar"), * apt = hangar->GetParent();
		const QModelIndex h = model.Find(hangar->GetID()), a = model.Find(apt->GetID());
		QVERIFY(h.flags() & Qt::ItemIsEditable && h.flags() & Qt::ItemIsDragEnabled && !(h.flags() & Qt::ItemIsDropEnabled));
		QVERIFY(a.flags() & Qt::ItemIsDropEnabled);
		QVERIFY(!(h.siblingAtColumn(1).flags() & Qt::ItemIsEditable));
		auto icon = [&](const QModelIndex& row, int column, QIcon::Mode mode = QIcon::Normal)
		{
			return row.siblingAtColumn(column).data(Qt::DecorationRole).value<QIcon>().pixmap(QSize(16, 16), view.devicePixelRatioF(), mode).toImage();
		};
		auto alpha = [](const QImage& i)							// of its strongest pixel
		{
			int most = 0;
			for (int y = 0; y < i.height(); ++y) for (int x = 0; x < i.width(); ++x) most = max(most, i.pixelColor(x, y).alpha());
			return most;
		};
		auto lock = [&](int on) { WED_SetProperty(apt, "Locked", on); };
		const QImage open = icon(h, 1);
		QVERIFY(!open.isNull() && open != icon(h, 2));
		QVERIFY(alpha(open) > 40 && alpha(icon(h, 1, QIcon::Selected)) > alpha(open) + 30);		// it would be lost in a selected row
		lock(1);
		const QImage inherited = icon(h, 1), locked = icon(a, 1);
		QVERIFY(open != inherited && inherited != locked && open != locked);
		QCOMPARE(h.siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Locked by a group above it"));
		QCOMPARE(a.siblingAtColumn(1).data(Qt::ToolTipRole).toString(), QString("Locked"));
		QCOMPARE(a.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Click to hide"));
		// In a selected row it has the color of the name. Not tinted, as Qt does if there is no picture for it.
		QPalette colors = view.palette();
		colors.setColor(QPalette::HighlightedText, QColor(255, 0, 0));
		view.setPalette(colors);
		const bool windows = view.style()->inherits("QWindowsVistaStyle");		// has the same names in all rows
		const QImage selected = icon(a, 1, QIcon::Selected);
		QCOMPARE(selected.pixelColor((QPointF(8, 10) * selected.devicePixelRatio()).toPoint()), windows ? colors.color(QPalette::Text) : QColor(255, 0, 0));
		QCOMPARE(icon(a, 1), locked);
		const bool dark = view.palette().color(QPalette::Text).lightness() > 128;
		view.setPalette(QPalette(dark ? Qt::white : Qt::black));	// text turns black, or white
		QVERIFY(icon(a, 1) != locked);
		lock(0);
		WED_SetProperty(WED_GetWorld(doc.d), "Hidden", 1);			// it has no row, but counts
		QCOMPARE(h.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Hidden by a group above it"));
		const QImage by_world = icon(h, 2);
		WED_SetProperty(hangar, "Hidden", 1);						// a struck eye, at full strength
		QCOMPARE(h.siblingAtColumn(2).data(Qt::ToolTipRole).toString(), QString("Hidden"));
		QVERIFY(icon(h, 2) != by_world && alpha(icon(h, 2)) == 255);

		// What has neither shows nothing there, whatever is above it
		QCOMPARE(AddTo(apt, R"([{"class": "WED_ATCFrequency", "props": {"hierarchy.name": "Ground"}}])"), string());
		QVERIFY(model.Fill(""));
		WED_Thing * atc = doc.Find("Ground");
		QVERIFY(atc->FindProperty(model.PropertyOf(1)) == -1 && atc->FindProperty(model.PropertyOf(2)) == -1);
		for (int column : { 1, 2 })
			for (int role : { Qt::DecorationRole, Qt::ToolTipRole }) QVERIFY(!model.Find(atc->GetID(), column).data(role).isValid());
		QCOMPARE(model.Find(atc->GetID()).data().toString(), QString("Ground"));
	}

	void RunningWEDTests::treeModelNames()
	{
		Doc doc = NewDoc();
		doc.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "09/27", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.0, "point.longitude": -70.99}}]},
			{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"hierarchy.name": "A1", "point.latitude": 42.001, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"hierarchy.name": "A2", "point.latitude": 42.002, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "props": {"hierarchy.name": "A"}, "sources": ["a", "b"]},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@L}A", "point.latitude": 42.001, "point.longitude": -71.001}}])"), string());
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		auto row = [&](const char * name) { return model.Find(doc.Find(name)->GetID()); };

		QVERIFY(row("A").flags() & Qt::ItemIsEditable);
		QVERIFY(row("{@L}A").flags() & Qt::ItemIsEditable);		// in the sign editor
		QCOMPARE(row("{@L}A").data().toString(), QString("{@L}A"));
		WED_Thing * route = doc.Find("A");
		const int runway = route->FindProperty("Runway");
		PropertyDict_t runways;
		route->GetNthPropertyDict(runway, runways);
		PropertyVal_t val;
		val.prop_kind = prop_Enum;
		val.int_val = 0;
		for (auto& [value, name] : runways) if (name.first == "09/27") val.int_val = value;
		QVERIFY(val.int_val);
		route->StartCommand("Runway");
		route->SetNthProperty(runway, val);
		route->CommitCommand();
		const QModelIndex on_runway = model.Find(route->GetID());
		QVERIFY(!(on_runway.flags() & Qt::ItemIsEditable));			// now it has the name of the runway
		QCOMPARE(on_runway.data().toString(), QString("09/27"));

		WED_Thing * node = doc.Find("A1");
		const QModelIndex at = model.Find(node->GetID());
		QVERIFY(!model.setData(at, "nobody listens"));
		QStringList renamed;
		model.on_rename = [&](int id, const string& name) { renamed << QString("%1 %2").arg(id).arg(name.c_str()); };
		node->StartCommand("Name");
		node->SetName("Caf\xe9");									// from an old file: no UTF-8
		node->CommitCommand();
		QVERIFY(model.setData(at, at.data(Qt::EditRole)));
		QCOMPARE(renamed, QStringList());
		QVERIFY(model.setData(at, "Bar"));
		QCOMPARE(renamed, QStringList(QString("%1 Bar").arg(node->GetID())));
		QVERIFY(!model.setData(at.siblingAtColumn(1), "Bar"));
	}

	void RunningWEDTests::treeModelRangesAndDrops()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QTreeView view;
		WED_HierarchyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill("");
		WED_Thing * taxi = doc.Find("Taxi"), * hangar = doc.Find("Hangar"), * tower = doc.Find("Tower"), * apt = taxi->GetParent();
		const int world = WED_GetWorld(doc.d)->GetID(), a = apt->GetID();
		QItemSelection rows = model.GetRows({ taxi->GetID(), hangar->GetID(), tower->GetID(), world, taxi->GetNthChild(0)->GetID() });
		QCOMPARE(rows.size(), 1);
		QCOMPARE(rows[0], QItemSelectionRange(model.index(0, 0, model.Find(a)), model.index(2, 2, model.Find(a))));
		QCOMPARE(model.GetRows({ taxi->GetID(), tower->GetID(), a }).size(), 3);
		QVERIFY(model.IsFolder(a) && !model.IsFolder(taxi->GetID()) && !model.HasRow(world) && !model.Find(world).isValid());

		std::unique_ptr<QMimeData> drag(model.mimeData({}));
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, model.Find(a)));		// nobody listens
		vector<int> asked, dropped;
		model.can_drop = [&](int row, int parent) { asked = { row, parent }; return parent == a; };
		model.on_drop = [&](int row, int parent) { dropped = { row, parent }; return true; };
		QVERIFY(model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, model.Find(a)));
		QCOMPARE(asked, vector<int>({ 1, a }));
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, -1, -1, QModelIndex()));
		QCOMPARE(asked, vector<int>({ -1, world }));
		QVERIFY(model.dropMimeData(drag.get(), Qt::MoveAction, 2, 0, model.Find(a)));
		QCOMPARE(dropped, vector<int>({ 2, a }));
		QMimeData other;
		other.setText("not ours");
		asked.clear();
		QVERIFY(!model.canDropMimeData(&other, Qt::MoveAction, 1, 0, model.Find(a)));
		QVERIFY(!model.dropMimeData(&other, Qt::MoveAction, 1, 0, model.Find(a)));
		QVERIFY(asked.empty());

		// A folder in a folder
		QCOMPARE(AddTo(apt, R"([{"class": "WED_Group", "props": {"hierarchy.name": "Outer"}, "children": [
			{"class": "WED_Group", "props": {"hierarchy.name": "Inner"}, "children": [
				{"class": "WED_TowerViewpoint", "props": {"hierarchy.name": "Deep", "point.latitude": 42.0, "point.longitude": -71.0}}]}]}])"), string());
		QVERIFY(model.Fill(""));
		const int outer = doc.Find("Outer")->GetID(), inner = doc.Find("Inner")->GetID(), deep = doc.Find("Deep")->GetID();
		vector<int> folders = model.GetFolders();
		QCOMPARE(set<int>(folders.begin(), folders.end()), set<int>({ a, outer, inner }));
		QCOMPARE(model.Find(deep).parent(), model.Find(inner));
		QCOMPARE(model.Find(inner).parent(), model.Find(outer));
		QCOMPARE(model.GetRows({ outer, inner, deep }).size(), 3);
		model.Fill("deep");
		QVERIFY(model.HasRow(deep) && model.HasRow(outer) && !model.HasRow(taxi->GetID()));

		const QModelIndex row = model.Find(deep);
		model.on_rename = [&](int, const string&) { asked = { 1 }; };
		model.Detach();												// whoever listened can be gone
		asked.clear();
		dropped.clear();
		QVERIFY(!model.canDropMimeData(drag.get(), Qt::MoveAction, 1, 0, QModelIndex()));
		QVERIFY(!model.dropMimeData(drag.get(), Qt::MoveAction, 1, 0, QModelIndex()));
		QVERIFY(!model.setData(row, "New"));
		QVERIFY(asked.empty() && dropped.empty());
	}

	void RunningWEDTests::treeSelects_data()
	{
		QTest::addColumn<bool>("tab");
		QTest::newRow("at the right") << false;
		QTest::newRow("as a tab with the library") << true;
	}
	void RunningWEDTests::treeSelects()										// each click is one step, and so are keys that follow each other. Tree and document agree.
	{
		QFETCH(bool, tab);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (tab) tree.CoverLibrary();
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Taxi", "Hangar", "Tower" }));
		const QStringList one("Change Selection");
		auto does = [&](std::function<void(void)> what, const QStringList& steps, const vector<string>& names)
		{
			const QStringList made = NewSteps(doc, what);
			QCOMPARE(made, steps);
			set<int> ids;
			for (const string& n : names) ids.insert(doc.Find(n)->GetID());
			QCOMPARE(tree.Marked(), Hierarchy::Names(doc, ids));
			QCOMPARE(tree.Selected(), tree.Marked());
		};
#define DOES(...)	do { does(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		QTRY_VERIFY(tree.list->hasFocus());
		DOES([&] { tree.Click("Taxi"); }, QStringList(), { "Taxi" });
		DOES([&] { tree.Click("Tower", 0, Qt::ControlModifier); }, one, { "Taxi", "Tower" });
		DOES([&] { tree.Click("Taxi", 0, Qt::ControlModifier); }, one, { "Tower" });
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		DOES([&] { tree.Click("Tower", 0, Qt::ShiftModifier); }, one, { "Taxi", "Hangar", "Tower" });
		DOES([&] { tree.Click("Taxi"); }, one, { "Taxi" });
		DOES([&] { doc.Key(Qt::Key_Down); }, one, { "Hangar" });
		DOES([&] { doc.Key(Qt::Key_Down, Qt::ShiftModifier); }, QStringList(), { "Hangar", "Tower" });
		DOES([&] { doc.Type("to"); }, QStringList(), { "Tower" });							// a letter goes to a name
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(tree.IsOnly("Taxi"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QVERIFY(tree.IsOnly("Tower"));
		DOES([&] { QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(50)); }, one, { });
		DOES([&] { tree.Click("Hangar", 1); tree.Click("Hangar", 2); }, QStringList({ "Change Locked", "Change Hidden" }), { });		// the icons
		DOES([&] { QVERIFY(WithMenu([&] { tree.Click("Hangar", 0, Qt::NoModifier, Qt::RightButton); })); }, one, { "Hangar" });
	}

	void	RunningWEDTests::Send(QTreeView * list, QWidget * window, QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons, Qt::KeyboardModifiers m)
	{
		const QPoint p = list->viewport()->mapFrom(window, at);
		QMouseEvent e(type, p, list->viewport()->mapToGlobal(p), button, buttons, m);
		QCoreApplication::sendEvent(list->viewport(), &e);
	}
	void	RunningWEDTests::DragTo(QTreeView * list, QWidget * window, QPoint from, QPoint to, Qt::KeyboardModifiers m)		// not QTest::mouseMove, which knows no keys
	{
		for (int n = 1; n <= 5; ++n) Send(list, window, QEvent::MouseMove, from + (to - from) * n / 5, Qt::NoButton, Qt::LeftButton, m);
	}

	void RunningWEDTests::treeSelectsWithTheMouse_data()
	{
		QTest::addColumn<bool>("icons");
		QTest::newRow("over the names") << false;
		QTest::newRow("over the icons") << true;
	}
	void RunningWEDTests::treeSelectsWithTheMouse()							// a selection that is drawn is one step, when the button goes up
	{
		QFETCH(bool, icons);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const int x = icons ? tree.list->viewport()->width() - 10 : 60;
		const QPoint from = tree.BelowRows(x), to(from.x(), tree.At("Taxi").y());
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
			for (int n = 1; n <= 8; ++n) QTest::mouseMove(doc.Window(), from + (to - from) * n / 8);
			QCOMPARE(tree.Marked().size(), size_t(3));
		}), QStringList());
		QCOMPARE(tree.Selected().size(), size_t(0));
		QCOMPARE(NewSteps(doc, [&] { QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to); }), QStringList("Change Selection"));
		QCOMPARE(tree.Selected().size(), size_t(3));
		QCOMPARE(tree.Marked(), tree.Selected());

		// With something else selected. From a row it would drag that.
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			tree.Click("Taxi");
			const QPoint end(from.x(), tree.At("Hangar").y());
			const QStringList made = NewSteps(doc, [&]
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
				DragTo(tree.list, ImplOf(doc.w), from, end, m);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, end);
			});
			QCOMPARE(made, QStringList("Change Selection"));
			QCOMPARE(tree.Selected().size(), size_t(m ? 3 : 2));
			QCOMPARE(tree.Marked(), tree.Selected());
		}
		tree.Click("Taxi");
		tree.Click("Tower", 0, Qt::ShiftModifier);

		// It can't begin on an icon
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Tower", 1));
			for (const char * name : { "Hangar", "Taxi" }) QTest::mouseMove(doc.Window(), tree.At(name, 1));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Taxi", 1));
		}), QStringList());
		QCOMPARE(tree.Marked().size(), size_t(3));
	}

	void RunningWEDTests::treeSelectsInOneStep_data()
	{
		QTest::addColumn<QString>("what");
		for (const char * what : { "Ctrl", "Shift", "a letter", "an arrow", "right button", "double click" }) QTest::newRow(what) << what;
	}
	void RunningWEDTests::treeSelectsInOneStep()								// what else is pressed while the mouse draws a selection makes no steps
	{
		QFETCH(QString, what);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		for (bool ctrl : { false, true })					// how the gesture began decides what becomes of a selected thing without a row
		{
			if (ctrl && what == "double click") break;
			doc.w->HandleCommand(gui_SelectNone);
			if (what == "double click") QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));		// the first one
			node->StartOperation("Select");
			WED_GetSelect(doc.d)->Insert(node);
			node->CommitOperation();
			const Qt::KeyboardModifiers m = ctrl ? Qt::ControlModifier : Qt::NoModifier;
			const QPoint from = tree.BelowRows(60), mid = tree.At("Hangar"), to = tree.At("Taxi");
			int before_release = -1;
			const QStringList made = NewSteps(doc, [&]
			{
				const int undos = CountUndos(doc);
				const bool twice = what == "double click";		// its second press. QTest sends that only with a release.
				if (twice)	Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonDblClick, from, Qt::LeftButton, Qt::LeftButton, m);
				else		QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
				DragTo(tree.list, ImplOf(doc.w), from, mid, m);
				if (what == "Ctrl")			QTest::keyPress(doc.Window(), Qt::Key_Control, m);
				if (what == "Shift")		QTest::keyPress(doc.Window(), Qt::Key_Shift, m);
				if (what == "a letter")		QTest::keyPress(doc.Window(), Qt::Key_T);
				if (what == "an arrow")		QTest::keyPress(doc.Window(), Qt::Key_Down);
				if (what == "right button")	QTest::mousePress(doc.Window(), Qt::RightButton, m, mid);
				DragTo(tree.list, ImplOf(doc.w), mid, to, m);
				if (what == "right button")	QTest::mouseRelease(doc.Window(), Qt::RightButton, m, to);
				before_release = CountUndos(doc) - undos;
				if (twice)	Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, m);
				else		QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, to);
				if (what == "Ctrl")			QTest::keyRelease(doc.Window(), Qt::Key_Control);
				if (what == "Shift")		QTest::keyRelease(doc.Window(), Qt::Key_Shift);
				if (what == "a letter")		QTest::keyRelease(doc.Window(), Qt::Key_T);
				if (what == "an arrow")		QTest::keyRelease(doc.Window(), Qt::Key_Down);
			});
			QCOMPARE(before_release, 0);
			QCOMPARE(made, QStringList("Change Selection"));
			QCOMPARE(WED_GetSelect(doc.d)->IsSelected(node), ctrl);
			QCOMPARE(tree.Marked().size(), size_t(3));
			QCOMPARE(tree.Selected().size(), tree.Marked().size() + ctrl);
		}
	}

	void RunningWEDTests::treeWithoutRelease_data()
	{
		QTest::addColumn<QString>("then");
		for (const char * then : { "key", "shortcut while it is down", "focus goes", "panel closes" }) QTest::newRow(then) << then;
	}
	void RunningWEDTests::treeWithoutRelease()								// the button's release never comes. A command then still goes to what is marked.
	{
		QFETCH(QString, then);
		struct Eater : public QObject {
			bool	eventFilter(QObject *, QEvent * e) override { return e->type() == QEvent::MouseButtonRelease; }
		} eater;
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Tower");
		tree.list->viewport()->installEventFilter(&eater);
		const QPoint at = tree.At("Hangar");
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (then == "shortcut while it is down")	QTest::keyClick(doc.Window(), Qt::Key_F12, Qt::ControlModifier);
			else										QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (then == "key")							QTest::keyClick(doc.Window(), Qt::Key_Q);
			if (then == "focus goes")					ImplOf(doc.w)->content->setFocus();
			if (then == "panel closes")					tree.dock->close();
		}), QStringList("Change Selection"));
		QVERIFY(tree.IsOnly("Hangar"));
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!doc.Find("Hangar") && doc.Find("Tower"));
		if (then == "shortcut while it is down") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
	}

	void RunningWEDTests::treeDropsNodesOnce_data()
	{
		QTest::addColumn<bool>("undo");
		QTest::newRow("no release") << false;
		QTest::newRow("undo, then the release") << true;
	}
	void RunningWEDTests::treeDropsNodesOnce()								// what is selected but has no row goes with the click. A shortcut in the middle of it does that at once, and the release then nothing more.
	{
		QFETCH(bool, undo);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		tree.Click(undo ? "Tower" : "Hangar");				// Hangar is marked already then, so Qt sends no signal for the click
		node->StartOperation("Select");
		sel->Insert(node);
		node->CommitOperation();
		const set<string> before = tree.Selected();
		const QPoint at = tree.At("Hangar");
		const QStringList made = NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			doc.Key(undo ? Qt::Key_Z : Qt::Key_F12, Qt::ControlModifier);
			if (undo) QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		});
		QCOMPARE(made, undo ? QStringList() : QStringList("Change Selection"));
		if (undo)
		{
			QCOMPARE(tree.Selected(), before);
			QVERIFY(doc.d->GetUndoMgr()->HasRedo());
			return;
		}
		QVERIFY(tree.IsOnly("Hangar"));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);		// else QTest thinks that it is still down
	}

	void RunningWEDTests::treeLocks()										// a click on the lock or the eye is one step and changes no selection
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		enum { lock = WED_HierarchyModel::LockColumn, eye = WED_HierarchyModel::HideColumn };
		const QStringList locks("Change Locked"), hides("Change Hidden");
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto is = [&](const char * name, const char * property) { return IsSet(doc.Find(name), property); };
		tree.Click("Tower");
		QCOMPARE(steps([&] { tree.Click("Hangar", lock); }), locks);
		QVERIFY(is("Hangar", "Locked") && !is("Hangar", "Hidden") && !is("Tower", "Locked"));
		QVERIFY(tree.IsOnly("Tower"));
		QCOMPARE(steps([&] { tree.Click("Hangar", lock); }), locks);
		QVERIFY(!is("Hangar", "Locked"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(is("Hangar", "Locked"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);
		QVERIFY(!is("Hangar", "Locked") && tree.IsOnly("Tower"));

		// The second of two quick clicks is a double click for Qt
		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar", eye)); }), hides + hides);
		QVERIFY(!is("Hangar", "Hidden"));
		WED_Thing * apt = doc.Find("Hangar")->GetParent();
		const QModelIndex folder = tree.model->Find(apt->GetID(), lock);
		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.list->viewport()->mapTo(ImplOf(doc.w), tree.list->visualRect(folder).center())); }), locks + locks);
		QVERIFY(tree.list->isExpanded(folder.siblingAtColumn(0)) && !IsSet(apt, "Locked"));

		// With Ctrl or Alt all that is selected gets what the clicked one gets
		tree.Click("Tower", 0, Qt::ControlModifier);
		tree.Click("Tower");
		tree.Click("Hangar", 0, Qt::ControlModifier);
		QCOMPARE(steps([&] { tree.Click("Hangar", eye, Qt::ControlModifier); }), hides);
		QVERIFY(is("Hangar", "Hidden") && is("Tower", "Hidden") && !is("Taxi", "Hidden"));
		QCOMPARE(tree.Selected().size(), size_t(2));
		QCOMPARE(steps([&] { tree.Click("Hangar", eye, Qt::AltModifier); }), hides);
		QVERIFY(!is("Hangar", "Hidden") && !is("Tower", "Hidden"));
		const QPoint p = tree.At("Hangar", eye);
		for (int hidden : { 1, 0 })							// from the MCP server, which sends its events itself
		{
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QCOMPARE(steps([&] { QVERIFY(doc.w->MousePanel({ { p.x(), p.y() } }, 0, gui_ControlFlag)); }), hides);
			QVERIFY(is("Hangar", "Hidden") == hidden && is("Tower", "Hidden") == hidden);
		}
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), hides);
		QVERIFY(is("Hangar", "Hidden") && is("Tower", "Hidden") && !is("Taxi", "Hidden"));		// it isn't selected
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), QStringList());	// they are hidden already
		doc.w->HandleCommand(gui_Undo);
		doc.w->HandleCommand(gui_SelectNone);
		QCOMPARE(steps([&] { tree.Click("Taxi", eye, Qt::ControlModifier); }), hides);			// nothing is
		QVERIFY(is("Taxi", "Hidden") && !is("Hangar", "Hidden"));
		doc.w->HandleCommand(gui_Undo);

		// The right button changes nothing. Nor does one that goes down there and up elsewhere, but a hand may shake.
		tree.Click("Tower");
		const QPoint at = tree.At("Hangar", lock);
		for (int moved : { 40, 2 })
		{
			const QPoint to = at - QPoint(moved, 0);
			QCOMPARE(steps([&]
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
				DragTo(tree.list, ImplOf(doc.w), at, to, Qt::NoModifier);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
			}), moved == 2 ? locks : QStringList());
			QCOMPARE(is("Hangar", "Locked"), moved == 2);
			QVERIFY(tree.IsOnly("Tower"));
		}
		// Rings can be selected on the map, but must never be locked or hidden
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(!is("Hangar", "Locked"));
		WED_Thing * ring = doc.Find("Taxi")->GetNthChild(0);
		ISelection * sel = WED_GetSelect(doc.d);
		tree.Click("Hangar");
		ring->StartOperation("Select");
		sel->Insert(ring);
		ring->CommitOperation();
		QCOMPARE(steps([&] { tree.Click("Hangar", lock, Qt::ControlModifier); }), locks);
		QVERIFY(is("Hangar", "Locked") && !IsSet(ring, "Locked"));
		QCOMPARE(sel->GetSelectionCount(), 2);

		// A name that is being typed is saved first
		tree.Edit("Tower");
		doc.Type("Mast");
		QCOMPARE(steps([&] { tree.Click("Tower", lock); }), QStringList({ "Change Name", "Change Locked" }));
		QVERIFY(is("Mast", "Locked") && !tree.Editor());
	}

	void RunningWEDTests::treeDeletes_data()
	{
		QTest::addColumn<int>("key");
		QTest::newRow("Delete") << int(Qt::Key_Delete);
		QTest::newRow("Backspace") << int(Qt::Key_Backspace);
	}
	void RunningWEDTests::treeDeletes()										// exactly what the tree marks, and one undo brings it back
	{
		QFETCH(int, key);
		const Qt::Key other = key == Qt::Key_Delete ? Qt::Key_Backspace : Qt::Key_Delete;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		const QStringList clear("Clear"), none, all = tree.Rows();
		QCOMPARE(all.mid(1), QStringList({ "Group", "In0", "In1", "In2", "Taxi", "Hangar", "Tower" }));
		const string before = doc.Content();
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto press = [&] { doc.Key(key); };
		auto undo = [&]
		{
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(tree.Rows(), all);
			QVERIFY(doc.Content() == before);
		};
		auto current = [&] { return tree.list->currentIndex().data().toString(); };
#define UNDO()	do { undo(); if (QTest::currentTestFailed()) return; } while (0)

		tree.list->setFocus();
		QCOMPARE(steps(press), none);						// nothing is selected
		tree.Click("Hangar");
		tree.Click("In1", 0, Qt::ControlModifier);
		QCOMPARE(steps([&] { for (Qt::KeyboardModifier m : { Qt::ShiftModifier, Qt::ControlModifier, Qt::AltModifier }) doc.Key(key, m); }), none);
		QCOMPARE(steps(press), clear);
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Group", "In0", "In2", "Taxi", "Tower" }));
		// The row that takes its place is where the keyboard goes on, but it isn't selected. So the key again, or held down, removes nothing more.
		QCOMPARE(current(), QString("In2"));
		QVERIFY(tree.Marked().empty() && tree.Selected().empty() && tree.list->hasFocus());
		QCOMPARE(steps(press), none);
		UNDO();
		QCOMPARE(tree.Marked(), Hierarchy::Names(doc, { doc.Find("Hangar")->GetID(), doc.Find("In1")->GetID() }));
		QCOMPARE(tree.Selected(), tree.Marked());

		if (key == Qt::Key_Delete)
		{
			tree.Click("Tower");								// the last one: the one before it
			press();
			QCOMPARE(current(), QString("Hangar"));
			UNDO();
			tree.Click("In0");									// the only ones in their group: the group
			tree.Click("In2", 0, Qt::ShiftModifier);
			press();
			QCOMPARE(current(), QString("Group"));
			QCOMPARE(steps([&] { doc.Key(Qt::Key_Down); }), QStringList("Change Selection"));
			QVERIFY(tree.IsOnly("Taxi"));
			doc.w->HandleCommand(gui_Undo);
			UNDO();
			tree.Click("In1");									// a group with what is in it
			tree.Click("Group");
			press();
			QCOMPARE(tree.Rows().mid(1), QStringList({ "Taxi", "Hangar", "Tower" }));
			QCOMPARE(current(), QString("Taxi"));
			UNDO();
			tree.Click("In1");									// marked, and then its folder is closed: it is deleted all the same, as it is still selected
			tree.list->collapse(tree.Row("Group"));
			QVERIFY(tree.IsOnly("In1"));
			const QStringList closed({ all[0], "Group", "Taxi", "Hangar", "Tower" });
			QCOMPARE(steps(press), clear);
			QCOMPARE(tree.Rows(), closed);						// the folder stays closed
			QCOMPARE(doc.Find("Group")->CountChildren(), 2);
			QVERIFY(!doc.Find("In1"));
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(tree.Rows(), closed);
			QVERIFY(doc.Content() == before && tree.IsOnly("In1"));
			tree.list->expand(tree.Row("Group"));
			QCOMPARE(tree.Rows(), all);

			tree.Click("Hangar");								// what was current before a search is gone when it ends
			tree.search->setText("a");
			tree.list->setFocus();
			QCOMPARE(steps(press), clear);
			QCOMPARE(current(), QString("Taxi"));
			tree.search->clear();
			QCOMPARE(current(), QString("Taxi"));
			UNDO();
		}

		// Keys that belong to a text
		tree.Edit("Hangar");
		for (Qt::Key k : { Qt::Key(key), other })
			for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ShiftModifier), Qt::KeyboardModifiers(Qt::ControlModifier), Qt::KeyboardModifiers(Qt::AltModifier), Qt::ControlModifier | Qt::ShiftModifier })
				for (const char * text : { "Hangar", "" })		// also if there is nothing left
				{
					const QString pressed = QKeySequence(m | k).toString() + " in \"" + text + "\"";
					tree.Editor()->setText(text);				// also forgets what could be undone: Alt+Backspace does that on Windows
					tree.Editor()->selectAll();
					doc.Key(k, m);
					QVERIFY2(tree.Editor() && tree.Editor()->hasFocus(), qPrintable(pressed));
					QVERIFY2(doc.Content() == before && tree.Rows() == all, qPrintable(pressed));
					if (!m) QVERIFY2(tree.Editor()->text().isEmpty(), qPrintable(pressed));
				}
		doc.Key(Qt::Key_Escape);
		QVERIFY(!tree.Editor() && doc.Content() == before && tree.IsOnly("Hangar"));
		QKeyEvent held(QEvent::KeyPress, key, Qt::NoModifier, QString(), true);		// still down since the text
		QCoreApplication::sendEvent(tree.list, &held);
		QVERIFY(doc.Content() == before);
		tree.search->setFocus();
		doc.Type("hang");
		QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
		for (int n = 0; n < 6; ++n) doc.Key(Qt::Key_Backspace);
		doc.Key(Qt::Key_Delete);
		QVERIFY(tree.search->text().isEmpty() && doc.Content() == before);
		if (key != Qt::Key_Delete) return;

		// What is selected but isn't marked stays
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		auto select = [&](std::initializer_list<WED_Thing *> things)
		{
			node->StartOperation("Select");
			sel->Clear();
			for (WED_Thing * t : things) sel->Insert(t);
			node->CommitOperation();
		};
		const QStringList dropped({ "Change Selection", "Clear" });
		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			select({ node, doc.Find("Hangar") });
			if (m)	tree.Click("Tower", 0, m);
			else	QTest::mouseMove(doc.Window(), tree.At("Tower"));
			tree.list->setFocus();
			QCOMPARE(steps(press), dropped);
			QCOMPARE(tree.Rows().size(), all.size() - (m ? 2 : 1));
			QCOMPARE(doc.Find("Taxi")->GetNthChild(0)->CountChildren(), 4);
			UNDO();
		}
		select({ node });									// and if nothing is marked, nothing happens
		QCOMPARE(steps(press), none);
		QVERIFY(sel->IsSelected(node));
		doc.Select("Tower");
		tree.search->setText("hang");						// the search hides what is selected
		tree.list->setFocus();
		QCOMPARE(steps(press), none);
		tree.search->clear();
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
#undef UNDO

		// The mouse has marked a row and never came up again
		QCOMPARE(steps([&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar"));
			press();
		}), dropped);
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Taxi"));		// else QTest thinks that it is still down
		QVERIFY(!doc.Find("Hangar") && doc.Find("Tower"));
	}
	// Behind what Fill makes: a group "Shed" with the objects "One" and "Two"
	string	RunningWEDTests::AddShed(const Doc& doc)
	{
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		return AddTo(apt, ("[" + GroupOf("Shed", Objects({ "One", "Two" })) + "]").c_str(), apt->CountChildren());
	}

	// In the view. height: 0 is the top of the row, 1 its lower edge
	QPoint	RunningWEDTests::InRow(const Hierarchy& tree, const string& name, double height)
	{
		const QRect r = tree.list->visualRect(name == "airport" ? tree.model->Find(WED_GetCurrentAirport(tree.doc.d)->GetID()) : tree.Row(name));
		return QPoint(r.center().x(), r.top() + int((r.height() - 1) * height));
	}

	void RunningWEDTests::treeDrops_data()
	{
		QTest::addColumn<QStringList>("selected");
		QTest::addColumn<QString>("target");				// none: the empty area
		QTest::addColumn<double>("height");
		QTest::addColumn<QString>("setup");
		QTest::addColumn<QString>("expected");				// none: refused
		const QString none;
		auto row = [](const char * what, const QStringList& selected, const QString& target, double height, const QString& setup, const QString& expected)
		{
			QTest::newRow(what) << selected << target << height << setup << expected;
		};
		row("above", { "Tower" }, "Taxi", 0.1, none, "A(Tower Taxi Hangar Shed(One Two))");
		row("below", { "Taxi" }, "Hangar", 0.9, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("upper half of what is no folder", { "Tower" }, "Hangar", 0.4, none, "A(Taxi Tower Hangar Shed(One Two))");
		row("lower half of what is no folder", { "Taxi" }, "Hangar", 0.6, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("into a folder", { "Taxi" }, "Shed", 0.5, none, "A(Hangar Tower Shed(One Two Taxi))");
		row("into a closed folder", { "Taxi" }, "Shed", 0.5, "close", "A(Hangar Tower Shed(One Two Taxi))");
		row("under an open folder's line", { "Taxi" }, "Shed", 0.97, none, "A(Hangar Tower Shed(Taxi One Two))");
		row("under a closed folder", { "Taxi" }, "Shed", 0.97, "close", "A(Hangar Tower Shed(One Two) Taxi)");
		row("under the last one in a folder", { "Taxi" }, "Two", 0.97, none, "A(Hangar Tower Shed(One Two Taxi))");
		row("several, in the tree's order", { "Tower", "Taxi" }, "One", 0.9, none, "A(Hangar Shed(One Taxi Tower Two))");
		row("several, round the place", { "Taxi", "Tower" }, "Hangar", 0.9, none, "A(Hangar Taxi Tower Shed(One Two))");
		row("from two folders", { "Two", "Taxi" }, "Tower", 0.1, none, "A(Hangar Taxi Two Tower Shed(One))");
		row("folder with what is in it", { "Shed" }, "Taxi", 0.1, none, "A(Shed(One Two) Taxi Hangar Tower)");
		row("folder into itself", { "Shed" }, "One", 0.1, none, none);
		row("a group and its child", { "Shed", "One" }, "Taxi", 0.1, none, none);
		row("airport into its group", { "airport" }, "Shed", 0.5, none, none);
		row("airport member out", { "Taxi" }, none, 0, none, none);
		row("airport member out, above the airport", { "Taxi" }, "airport", 0.05, none, none);
		row("scenery out", { "One" }, none, 0, none, none);
		row("scenery out, under a closed airport", { "One" }, "airport", 0.97, "shut", none);
		row("scenery out, under what is outside", { "One" }, "W1", 0.97, "outside", none);
		row("scenery out, above what is outside", { "One" }, "W1", 0.05, "outside", "A(Taxi Hangar Tower Shed(Two)) W0 One W1");
		row("some of it is outside", { "One", "W0" }, none, 0, "outside", none);
		row("outside, to the end", { "W0" }, none, 0, "outside", "A(Taxi Hangar Tower Shed(One Two)) W1 W0");
		row("outside, under the last one", { "W0" }, "W1", 0.97, "outside", "A(Taxi Hangar Tower Shed(One Two)) W1 W0");
		row("scenery out, above the airport", { "One" }, "airport", 0.05, none, "One A(Taxi Hangar Tower Shed(Two))");
		row("scenery into the airport", { "One" }, "airport", 0.5, none, "A(Taxi Hangar Tower Shed(Two) One)");
		row("grouped airport, scenery out, under it", { "One" }, "airport", 0.97, "grouped", none);
		row("grouped airport, scenery out, under the last one", { "One" }, "W0", 0.97, "grouped", none);
		row("grouped airport, scenery out, under the group's line", { "One" }, "Group", 0.97, "grouped", none);
		row("grouped airport, scenery out, above it", { "One" }, "airport", 0.05, "grouped", "Group(One A(Taxi Hangar Tower Shed(Two)) W0)");
		row("grouped airport, scenery into the group", { "One" }, "Group", 0.5, "grouped", "Group(A(Taxi Hangar Tower Shed(Two)) W0 One)");
		row("grouped airport to the end", { "airport" }, none, 0, "grouped", "Group(W0) A(Taxi Hangar Tower Shed(One Two))");
		row("out of a group, to the end", { "W0" }, none, 0, "grouped", "Group(A(Taxi Hangar Tower Shed(One Two))) W0");
		row("into another airport, under a row", { "One" }, "B0", 0.97, "second", "A(Taxi Hangar Tower Shed(Two)) A(B0 One B1)");
		row("search hides the one behind it", { "Tower" }, "Taxi", 0.9, "t", "A(Taxi Tower Hangar Shed(One Two))");
		row("search hides those before it", { "Shed" }, "Tower", 0.1, "e", "A(Taxi Hangar Shed(One Two) Tower)");
		row("search hides the last ones", { "Taxi" }, "airport", 0.5, "tax", "A(Hangar Tower Shed(One Two) Taxi)");
		row("where it is, above", { "Hangar" }, "Tower", 0.1, none, "A(Taxi Hangar Tower Shed(One Two))");
		row("where it is, below", { "Hangar", "Tower" }, "Taxi", 0.9, none, "A(Taxi Hangar Tower Shed(One Two))");
	}
	void RunningWEDTests::treeDrops()										// where the line is drawn. One step, and one undo brings everything back.
	{
		QFETCH(QStringList, selected);
		QFETCH(QString, target);
		QFETCH(double, height);
		QFETCH(QString, setup);
		QFETCH(QString, expected);
		SetDefaultWindow(1000, 800);							// all rows and empty space below them
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		if (setup == "outside") QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + Objects({ "W0", "W1" }) + "]").c_str(), 1), string());
		if (setup == "second") QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[{\"class\": \"WED_Airport\", \"props\": {\"hierarchy.name\": \"Second\"}, \"children\": [" + Objects({ "B0", "B1" }) + "]}]").c_str(), 1), string());
		if (setup == "grouped")
		{
			QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Group", Objects({ "W0" })) + "]").c_str(), 1), string());
			WED_Thing * airport = WED_GetCurrentAirport(doc.d);
			airport->StartCommand("Group");
			airport->SetParent(doc.Find("Group"), 0);
			airport->CommitCommand();
		}
		const QString before = Outline(doc), airport_only = "A(Taxi Hangar Tower Shed(One Two))";
		QCOMPARE(before, setup == "outside" ? airport_only + " W0 W1" : setup == "grouped" ? "Group(" + airport_only + " W0)" : setup == "second" ? airport_only + " A(B0 B1)" : airport_only);
		if (setup == "close")			tree.list->collapse(tree.Row("Shed"));
		else if (setup == "shut")		tree.list->collapse(tree.model->index(0, 0));
		else if (setup == "outside")	QVERIFY(tree.Rows().contains("W1"));
		else if (setup == "second")		QVERIFY(tree.Rows().contains("B1"));
		else if (setup == "grouped")
		{
			QVERIFY(tree.Rows().contains("W0"));
			if (target == "airport" && height > 0.5) tree.list->collapse(tree.model->Find(WED_GetCurrentAirport(doc.d)->GetID()));		// under an open one is in front of its first child
		}
		else if (!setup.isEmpty())		tree.search->setText(setup);
		if (setup == "t" || setup == "e")	QVERIFY(!tree.Rows().contains("Hangar") && tree.Rows().contains(target));
		QCOMPARE(tree.Rows().contains("Taxi"), setup != "e" && setup != "shut" && !(setup == "grouped" && target == "airport" && height > 0.5));
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		ISelection * sel = WED_GetSelect(doc.d);
		const bool stays = expected.isEmpty() || expected == before;
		apt->StartOperation("Select");
		sel->Clear();
		for (const QString& name : selected) sel->Insert(name == "airport" ? apt : doc.Find(name.toStdString()));
		apt->CommitOperation();
		QCOMPARE(tree.Marked(), tree.Selected());
		const set<string> marked = tree.Marked();
		const string content = doc.Content();
		bool open = tree.list->isExpanded(tree.Row("Shed"));
		if (stays)											// what was undone before can still be done again
		{
			apt->StartCommand("Name");
			doc.Find("Tower")->SetName("Again");
			apt->CommitCommand();
			doc.w->HandleCommand(gui_Undo);
			QVERIFY(doc.Content() == content);
		}

		const QPoint at = target.isEmpty() ? InEmptyArea(tree) : InRow(tree, target.toStdString(), height);
		const QStringList made = NewSteps(doc, [&]
		{
			FakeDrag drag(tree);
			QCOMPARE(drag.Move(at), !expected.isEmpty());
			QVERIFY(doc.Content() == content);
			QCOMPARE(drag.Drop(at), !expected.isEmpty());
		});
		QCOMPARE(tree.Marked(), marked);
		QCOMPARE(tree.Selected(), marked);
		QCOMPARE(Outline(doc), expected.isEmpty() ? before : expected);
		if (stays)
		{
			QCOMPARE(made, QStringList());
			QVERIFY(doc.Content() == content);
			doc.w->HandleCommand(gui_Redo);
			QVERIFY(doc.Find("Again"));
			return;
		}
		QCOMPARE(made, QStringList("Reorder"));
		if (setup == "close" && height == 0.5) open = true;		// what was dropped into it must not vanish
		QCOMPARE(tree.list->isExpanded(tree.Row("Shed")), open);
		tree.search->clear();
		if (open)											// the tree shows the new order
		{
			QStringList rows = expected.replace('(', ' ').remove(')').split(' ');
			rows[rows.indexOf("A")] = tree.model->Find(apt->GetID()).data().toString();
			if (setup == "second") rows[rows.indexOf("A")] = "Second";
			QCOMPARE(tree.Rows(), rows);
		}
		const string after = doc.Content();
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == content);
		QCOMPARE(Outline(doc), before);
		QCOMPARE(tree.Marked(), marked);
		doc.w->HandleCommand(gui_Redo);
		QVERIFY(doc.Content() == after);
	}

	void RunningWEDTests::treeEditsWhatIsSeen_data()
	{
		QTest::addColumn<bool>("search");
		QTest::addColumn<QString>("how");
		QTest::newRow("in a closed folder") << false << "click";
		QTest::newRow("picked on the map") << false << "pick";
		QTest::newRow("scrolled away") << false << "scroll";
		QTest::newRow("search, in a closed folder") << true << "click";
		QTest::newRow("search, picked on the map") << true << "pick";
	}
	void RunningWEDTests::treeEditsWhatIsSeen()								// the current row can be in a closed folder. Else one types a name into a field without height.
	{
		QFETCH(bool, search);
		QFETCH(QString, how);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "," + Towers(100, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		if (search) tree.search->setText("in");
		if (how != "pick") tree.Click("In1");
		if (how == "scroll")	tree.list->scrollToBottom();
		else					tree.list->collapse(tree.Row("Group"));
		if (how == "pick") doc.Select("In1");
		QVERIFY(tree.IsOnly("In1") && !tree.IsInView("In1"));
		QVERIFY(tree.list->currentIndex() == tree.Row("In1"));
		const int id = doc.Find("In1")->GetID();
		tree.list->setFocus();
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(tree.Editor());
		QVERIFY(tree.Editor()->height() > 8 && tree.list->viewport()->rect().contains(tree.Editor()->geometry()));
		doc.Type("xyz");
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(doc.Find("xyz"));
		QCOMPARE(doc.Find("xyz")->GetID(), id);
	}

	void RunningWEDTests::searchMarksOnlyHits()								// a folder that is listed only for what is in it isn't selected with that: it has things in it that the search hides
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Group", Towers(3, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		const string before = doc.Content();
		const QString airport = tree.Rows()[0];
		auto undo = [&] { while (doc.Content() != before && doc.d->GetUndoMgr()->HasUndo()) doc.w->HandleCommand(gui_Undo); };
		auto color = [&](const char * name) { return tree.Row(name).data(Qt::ForegroundRole); };
		QVERIFY(!color("Group").isValid());
		tree.search->setText("in1");
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group", "In1" }));

		tree.Click("In1");
		tree.Click("Group", 0, Qt::ShiftModifier);
		QVERIFY(tree.IsOnly("In1"));
		tree.list->selectAll();
		QVERIFY(tree.IsOnly("In1"));
		tree.Click("In1", WED_HierarchyModel::LockColumn, Qt::ControlModifier);
		QVERIFY(IsSet(doc.Find("In1"), "Locked") && !IsSet(doc.Find("Group"), "Locked"));
		undo();
		{
			tree.list->selectAll();
			FakeDrag drag(tree);
			const QPoint at = InRow(tree, "airport", 0.5);
			QVERIFY(drag.Move(at) && drag.Drop(at));
		}
		QCOMPARE(Outline(doc), QString("A(Group(In0 In2) Taxi Hangar Tower Shed(One Two) In1)"));
		undo();
		tree.Click("In1");
		tree.Click("Group", 0, Qt::ShiftModifier);
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Delete); }), QStringList("Clear"));
		QCOMPARE(Outline(doc), QString("A(Group(In0 In2) Taxi Hangar Tower Shed(One Two))"));
		undo();
		QVERIFY(doc.Content() == before);
		QVERIFY(color("Group").isValid() && !color("In1").isValid());

		// It still opens and closes, and a click on it selects nothing
		tree.Click("In1");
		tree.Click("Group");
		QVERIFY(tree.Marked().empty() && tree.Selected().empty());
		doc.Key(Qt::Key_Left);
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group" }));
		doc.Key(Qt::Key_Right);
		QCOMPARE(tree.Rows(), QStringList({ airport, "Group", "In1" }));

		// One that is selected stays so, but isn't marked. So Delete spares it, alone and with others
		doc.Select("Group");
		QVERIFY(tree.Marked().empty());
		QCOMPARE(tree.Selected(), Hierarchy::Names(doc, { doc.Find("Group")->GetID() }));
		QCOMPARE(NewSteps(doc, [&] { tree.Click("In1", WED_HierarchyModel::LockColumn, Qt::ControlModifier); }), QStringList("Change Locked"));
		QVERIFY(IsSet(doc.Find("In1"), "Locked") && !IsSet(doc.Find("Group"), "Locked"));	// nor does it get what a click on an icon does to all that are marked
		doc.w->HandleCommand(gui_Undo);
		tree.list->setFocus();
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Delete); }), QStringList());
		tree.Click("In1", 0, Qt::ControlModifier);
		QCOMPARE(tree.Selected().size(), size_t(2));
		doc.Key(Qt::Key_Delete);
		QVERIFY(doc.Find("Group") && !doc.Find("In1"));
		undo();
		doc.Select("Group");
		tree.search->clear();
		QVERIFY(tree.IsOnly("Group"));

		// A folder that is found itself is like all others
		tree.search->setText("gro");
		QVERIFY(tree.IsOnly("Group") && !color("Group").isValid());
		tree.search->setText("in");								// the same rows, but another reason for one of them
		QVERIFY(tree.Rows().contains("Group") && tree.Marked().empty());
		doc.Find("Group")->StartCommand("Name");
		doc.Find("Group")->SetName("In all");
		doc.Find("In all")->CommitCommand();
		tree.search->setText("i");
		tree.search->setText("in");
		QVERIFY(tree.IsOnly("In all") && !color("In all").isValid());
	}

	// As the system sends them. A held key repeats, on X11 with a release each time.
	void	RunningWEDTests::SendKey(const Doc& doc, QEvent::Type type, int key, bool repeats, Qt::KeyboardModifiers m)
	{
		qt_handleKeyEvent(doc.Window(), type, key, m, QString(key == Qt::Key_Space ? " " : ""), repeats);
	}
	void	RunningWEDTests::HoldKey(const Doc& doc, int key, int repeats, Qt::KeyboardModifiers m)
	{
		SendKey(doc, QEvent::KeyPress, key, false, m);
		for (int n = 0; n < repeats; ++n)
		{
			SendKey(doc, QEvent::KeyRelease, key, true, m);
			SendKey(doc, QEvent::KeyPress, key, true, m);
		}
	}
	void RunningWEDTests::heldKeyIsOneStep()									// else a walk through a long tree pushes all else out of the undo list
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(100, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		const QStringList one("Change Selection");
		tree.Click("T0");
		QCOMPARE(NewSteps(doc, [&]
		{
			HoldKey(doc, Qt::Key_Down, 9);
			QVERIFY(tree.IsOnly("T10"));
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Down);
		}), one);
		QCOMPARE(NewSteps(doc, [&]							// several are added, in the same walk
		{
			HoldKey(doc, Qt::Key_Down, 4, Qt::ShiftModifier);
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Down, false, Qt::ShiftModifier);
		}), QStringList());
		QCOMPARE(tree.Selected().size(), size_t(6));
		QCOMPARE(tree.Marked(), tree.Selected());

		// Another key comes before the release
		tree.Click("T0");
		QCOMPARE(NewSteps(doc, [&] { HoldKey(doc, Qt::Key_Down, 4); doc.Key(Qt::Key_Delete); }), QStringList({ "Change Selection", "Clear" }));
		QVERIFY(!doc.Find("T5") && doc.Find("T4") && doc.Find("T6"));
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Down);

		// What has no row stays if the key was pressed with Ctrl. The next key drops it.
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		ISelection * sel = WED_GetSelect(doc.d);
		tree.Click("T0");
		node->StartOperation("Select");
		sel->Insert(node);
		node->CommitOperation();
		tree.list->selectionModel()->setCurrentIndex(tree.Row("T1"), QItemSelectionModel::NoUpdate);
		SendKey(doc, QEvent::KeyPress, Qt::Key_Control, false);
		SendKey(doc, QEvent::KeyPress, Qt::Key_Space, false, Qt::ControlModifier);
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Control, false);
		SendKey(doc, QEvent::KeyRelease, Qt::Key_Space, false);
		QVERIFY(sel->IsSelected(node) && tree.Marked().size() == 2);
		QCOMPARE(tree.Selected().size(), size_t(3));
		doc.Key(Qt::Key_Down);
		QVERIFY(tree.IsOnly("T2"));

		// Ctrl is let go before the button, as people do
		const QPoint at = tree.At("T4");
		SendKey(doc, QEvent::KeyPress, Qt::Key_Control, false);
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::ControlModifier, at);
			SendKey(doc, QEvent::KeyRelease, Qt::Key_Control, false);
			QCOMPARE(tree.Selected().size(), size_t(1));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		}), one);
		QCOMPARE(tree.Selected().size(), size_t(2));
	}

	// A walk with the keys through the hierarchy or a list of problems
	void RunningWEDTests::walkIsOneStep()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(20, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		const QString one("Change Selection");
		auto menu = [&](int command)
		{
			string name;
			int check = 0;
			doc.w->MenuQuery(command, name, check);
			return QString::fromStdString(name).remove('&');
		};
		QCOMPARE(NewSteps(doc, [&]
		{
			tree.Click("T5");
			doc.Key(Qt::Key_Down);
			doc.Key(Qt::Key_Down);
			QVERIFY(tree.IsOnly("T7"));
			doc.Type("h");
			QVERIFY(tree.IsOnly("Hangar"));
			doc.Key(Qt::Key_Down, Qt::ShiftModifier);
		}), QStringList({ one, one }));
		const set<string> end = tree.Selected();
		QCOMPARE(Selected(doc), string("Hangar Tower"));
		QCOMPARE(menu(gui_Undo), "Undo " + one);
		um->Undo();
		QVERIFY(tree.IsOnly("T5"));
		QCOMPARE(menu(gui_Undo), "Undo " + one);				// the click
		QCOMPARE(menu(gui_Redo), "Redo " + one);
		um->Redo();
		QCOMPARE(tree.Selected(), end);
		QVERIFY(!um->HasRedo());

		// A press that selects nothing new makes no step, and doesn't take the click before it into the walk
		for (const char * from : { "Hangar", "Tower" })			// the last but one, and the last
		{
			tree.Click("T0");
			QCOMPARE(NewSteps(doc, [&]
			{
				tree.Click(from);
				doc.Key(Qt::Key_Down);
				doc.Key(Qt::Key_Down);
				doc.Key(Qt::Key_Up);
			}), QStringList({ one, one }));
			QVERIFY(tree.IsOnly("Hangar"));
			um->Undo();
			QVERIFY(tree.IsOnly(from));
			um->Undo();
			QVERIFY(tree.IsOnly("T0"));
		}

		validation_error_vector msgs;
		const char * texts[] = { "a", "ab", "abc", "abcd", "abcde" };
		for (int n = 0; n < 5; ++n) msgs.push_back(validation_error_t(texts[n], err_truck_custom, doc.Find("T" + to_string(n)), nullptr));
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		QCOMPARE(NewSteps(doc, [&] { for (int n = 0; n < 5; ++n) QTest::keyClick(list, Qt::Key_Down); }), QStringList("Select Invalid"));
		QCOMPARE(Selected(doc), string("T4"));
		QCOMPARE(um->GetUndoName(), string("&Undo Select Invalid"));
		um->Undo();
		QVERIFY(tree.IsOnly("T0"));
		um->Redo();
		QVERIFY(tree.IsOnly("T4"));

		list->selectAll();
		QCOMPARE(Selected(doc), string("T0 T1 T2 T3 T4"));
		doc.Select("Taxi");
		QLineEdit * search = dialog->findChild<QLineEdit *>("search");
		QCOMPARE(NewSteps(doc, [&]								// each letter hides one more
		{
			QTest::keyClicks(search, "abc");
			QCOMPARE(Selected(doc), string("T2 T3 T4"));
			QTest::keyClicks(search, "de");
		}), QStringList("Select Invalid"));
		QCOMPARE(Selected(doc), string("T4"));
		um->Undo();
		QVERIFY(tree.IsOnly("Taxi"));
	}

	void RunningWEDTests::clicksInProblemsAreSteps()								// only keys walk
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(5, "T") + "]").c_str()), string());
		doc.Select("Taxi");
		validation_error_vector msgs;
		for (int n = 0; n < 5; ++n) msgs.push_back(validation_error_t("row " + to_string(n), err_truck_custom, doc.Find("T" + to_string(n)), nullptr));
		WED_ShowValidateList(doc.d, doc.w->GetMapPane(), msgs, validate_only);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		QCOMPARE(NewSteps(doc, [&]
		{
			ClickProblem(dialog, "row 0");
			ClickProblem(dialog, "row 1", Qt::ControlModifier);
			QTest::keyClick(list, Qt::Key_Down);
			QTest::keyClick(list, Qt::Key_Down);
			QCOMPARE(Selected(doc), string("T3"));
			ClickProblem(dialog, "row 4");
		}).size(), 4);
		for (const char * before : { "T3", "T0 T1", "T0", "Taxi" })
		{
			doc.d->GetUndoMgr()->Undo();
			QCOMPARE(Selected(doc), string(before));
		}

		// The zoom button selects the row's objects again. No key did that.
		QTest::keyClick(list, Qt::Key_Up);
		QCOMPARE(NewSteps(doc, [&]
		{
			doc.Select("Taxi");
			QTest::mouseClick(Button(dialog, "Zoom to Issue"), Qt::LeftButton);
			QTest::keyClick(list, Qt::Key_Up);
		}).size(), 3);
	}

	void RunningWEDTests::walkEnds_data()
	{
		QTest::addColumn<int>("steps");							// that what comes between two walks makes
		QTest::newRow("rename") << 1;
		QTest::newRow("click") << 1;
		QTest::newRow("click with Ctrl") << 1;
		QTest::newRow("pick on the map") << 1;
		QTest::newRow("an edit that is undone") << 0;
		QTest::newRow("undo and redo") << 0;
	}
	void RunningWEDTests::walkEnds()
	{
		QFETCH(int, steps);
		const QString what = QTest::currentDataTag();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(20, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		doc.Select("Tower");
		doc.w->GetMapPane()->ZoomShowSel(2);					// in the middle of the map
		tree.Click("T4");
		auto rename = [&]
		{
			WED_Thing * t = doc.Find("T15");
			t->StartCommand("Change Name");
			t->SetName("Else");
			t->CommitCommand();
		};
		auto walk = [&]
		{
			tree.list->setFocus();
			const set<string> before = tree.Selected();
			doc.Key(Qt::Key_Up);
			doc.Key(Qt::Key_Up);
			doc.Key(Qt::Key_Down);
			QVERIFY(tree.Selected() != before && tree.Marked() == tree.Selected());
		};
		const set<string> first = tree.Selected();
		set<string> second, third;
		QCOMPARE(NewSteps(doc, [&]
		{
			walk();
			second = tree.Selected();
			if (what == "rename")					rename();
			if (what == "click")					tree.Click("T8");
			if (what == "click with Ctrl")			tree.Click("T8", 0, Qt::ControlModifier);
			if (what == "pick on the map")			ClickMap(doc);
			if (what == "an edit that is undone")	{ rename(); um->Undo(); }
			if (what == "undo and redo")			{ um->Undo(); um->Redo(); }
			third = tree.Selected();
			walk();
		}).size(), 2 + steps);
		QCOMPARE(third != second, steps && what != "rename");
		QCOMPARE(um->GetUndoName(), string("&Undo Change Selection"));
		um->Undo();
		QCOMPARE(tree.Selected(), third);
		if (steps) um->Undo();
		QCOMPARE(tree.Selected(), second);
		um->Undo();
		QCOMPARE(tree.Selected(), first);
	}

	void RunningWEDTests::walkKeepsTheRest()										// the edits before it, what was saved, and a mark
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(200, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		WED_Archive * archive = doc.d->GetArchive();
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		auto rename = [&](const string& from, const string& to, const string& step)
		{
			WED_Thing * t = doc.Find(from);
			t->StartCommand(step);
			t->SetName(to);
			t->CommitCommand();
		};
		auto press = [&](int times) { while (times--) doc.Key(Qt::Key_Down); };
		vector<string> names;

		tree.Click("T0");
		rename("Tower", "Mast", "Edit");
		press(150);
		QVERIFY(tree.IsOnly("T150"));
		um->Undo();
		QVERIFY(tree.IsOnly("T0"));
		QCOMPARE(um->GetUndoName(), string("&Undo Edit"));
		um->Undo();
		QVERIFY(doc.Find("Tower") && !doc.Find("Mast"));

		// The first press takes away what could be redone
		QVERIFY(um->HasRedo());
		press(1);
		QVERIFY(!um->HasRedo());

		// A full list: it loses one for the walk, not one for each press
		for (int n = 0; n < 100; ++n) rename(n % 2 ? "Mast" : "Tower", n % 2 ? "Tower" : "Mast", "Edit " + to_string(n));
		press(20);
		um->GetUndoNames(names);
		QCOMPARE(names.size(), size_t(100));
		QCOMPARE(names[0], string("Change Selection"));
		QCOMPARE(names[1], string("Edit 99"));
		QCOMPARE(names[99], string("Edit 1"));

		// Saved in the middle of a walk: the document counts as saved exactly when it is what was saved
		press(2);
		doc.d->Save();
		const set<string> saved = tree.Selected();
#define SAVED(is)	do { QCOMPARE(archive->IsDirty() == 0, is); QCOMPARE(tree.Selected() == saved, is); } while (0)
		SAVED(true);
		press(1);
		SAVED(false);
		press(2);
		SAVED(false);
		um->Undo();
		SAVED(true);
		um->Undo();
		SAVED(false);
		um->Redo();
		SAVED(true);
		um->Redo();
		SAVED(false);
#undef SAVED
		// What was saved is gone: no count is that of a saved document, so nothing has to be kept apart
		um->PurgeUndo();
		tree.Click("T10");
		rename("Taxi", "Way", "Edit");
		doc.d->Save();
		um->Undo();
		QCOMPARE(NewSteps(doc, [&] { press(4); }), QStringList("Change Selection"));
		while (um->HasUndo())
		{
			QVERIFY(archive->IsDirty());
			um->Undo();
		}

		// A mark in the middle of a walk
		tree.Click("T20");
		press(2);
		const string content = doc.Content();
		const set<string> marked = tree.Selected();
		const int undos = CountUndos(doc);
		um->MarkUndo();
		press(3);
		QCOMPARE(CountUndos(doc), undos + 1);
		QVERIFY(!um->UndoToMark());
		QCOMPARE(tree.Selected(), marked);
		QCOMPARE(doc.Content(), content);
		QCOMPARE(CountUndos(doc), undos);
	}

	void RunningWEDTests::joinWalkRefuses()										// what isn't a step of a walk directly after another one
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Archive * archive = doc.d->GetArchive();
		WED_UndoMgr * um = doc.d->GetUndoMgr();
		ISelection * sel = WED_GetSelect(doc.d);
		auto select = [&](const char * what, const char * step = "Walk", bool rename = false)
		{
			WED_Thing * t = doc.Find(what);
			t->StartOperation(step);
			sel->Select(t);
			if (rename) t->SetName(string(what) + "2");
			t->CommitOperation();
		};
		auto joined = [&](const char * what, const char * step = "Walk", bool rename = false) { select(what, step, rename); archive->JoinWalk(); };
		doc.Select("Tower");
		QCOMPARE(NewSteps(doc, [&] { joined("Taxi"); joined("Hangar"); joined("Tower"); }), QStringList("Walk"));
		QCOMPARE(NewSteps(doc, [&] { joined("Taxi", "Other"); joined("Hangar", "Other"); }), QStringList("Other"));
		QCOMPARE(NewSteps(doc, [&] { select("Taxi", "Other"); joined("Hangar", "Other"); }).size(), 2);		// the first isn't of a walk
		QCOMPARE(NewSteps(doc, [&] { joined("Taxi", "Other", true); joined("Hangar", "Other"); }).size(), 2);	// it does more than select
		QCOMPARE(NewSteps(doc, [&] { joined("Taxi2", "Other", true); joined("Hangar", "Other"); joined("Tower", "Other"); }).size(), 2);
		um->Undo();
		QCOMPARE(Selected(doc), string("Taxi22"));

		// An empty command, or an undo: nothing was made that could be marked
		select("Hangar");
		doc.Find("Tower")->StartCommand("Nothing");
		doc.Find("Tower")->CommitCommand();
		archive->JoinWalk();
		QCOMPARE(NewSteps(doc, [&] { joined("Tower"); }), QStringList("Walk"));
		select("Hangar");
		select("Tower");
		um->Undo();
		archive->JoinWalk();
		QCOMPARE(NewSteps(doc, [&] { joined("Tower"); }), QStringList("Walk"));
		um->PurgeUndo();
		archive->JoinWalk();
		QVERIFY(!um->HasUndo());

		joined("Taxi22");
		um->ReleaseMemory();									// takes the only step
		archive->JoinWalk();
		QVERIFY(!um->HasUndo());
		joined("Hangar");
		um->Undo();
		QCOMPARE(Selected(doc), string("Taxi22"));
		um->PurgeUndo();

		// Somebody who hears of the step makes one too: that is the newest then, and none of a walk
		struct Answers : public GUI_Listener {
			std::function<void(void)>	f;
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override
			{
				if (msg == msg_ArchiveChanged && f) std::exchange(f, nullptr)();
			}
		} answers;
		archive->AddListener(&answers);
		answers.f = [&] { select("Taxi22"); };
		joined("Hangar");
		QCOMPARE(CountUndos(doc), 2);
		joined("Tower");
		QCOMPARE(CountUndos(doc), 3);
	}

	void RunningWEDTests::treeDropLine()										// is where a drop goes
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		tree.Click("Taxi");
		tree.list->clearFocus();
		QTest::mouseMove(doc.Window(), QPoint(300, 5));		// no hover
		QTest::qWait(50);
		auto look = [&] { return tree.list->viewport()->grab().toImage(); };
		auto lines = [&]									// the rows of pixels that Qt's line changes. The style can mark the row under the mouse too, as on Windows.
		{
			const QImage is = look();
			tree.list->setDropIndicatorShown(false);
			const QImage was = look();
			tree.list->setDropIndicatorShown(true);
			QList<int> all;
			for (int y = 0; y < is.height(); ++y)
				if (memcmp(was.constScanLine(y), is.constScanLine(y), is.bytesPerLine())) all << int(y / is.devicePixelRatio());
			return all;
		};
		const QImage plain = look();
		{
			FakeDrag drag(tree);
			for (const char * name : { "Hangar", "Shed" })
			{
				QVERIFY(drag.Move(InRow(tree, name, 0.97)));
				const QList<int> line = lines();
				const int edge = tree.list->visualRect(tree.Row(name)).bottom();
				QVERIFY(!line.isEmpty());
				QVERIFY2(line.first() >= edge - 3 && line.last() <= edge + 3, qPrintable(QString("%1 to %2, not at %3").arg(line.first()).arg(line.last()).arg(edge)));
			}
		}
		QVERIFY(look() == plain);
	}

	void RunningWEDTests::dropShowsWhereItWent()								// in a closed folder with more than fits
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Many", Towers(100, "T")) + "]").c_str()), string());
		Hierarchy tree(doc);
		tree.list->collapse(tree.Row("Many"));
		tree.Click("Hangar");
		QCOMPARE(NewSteps(doc, [&]
		{
			FakeDrag drag(tree);
			const QPoint at = InRow(tree, "Many", 0.5);
			QVERIFY(drag.Move(at) && drag.Drop(at));
		}), QStringList("Reorder"));
		QVERIFY(tree.list->isExpanded(tree.Row("Many")) && tree.IsInView("Hangar") && tree.IsOnly("Hangar"));
	}

	void RunningWEDTests::dragOpensFolder()									// a closed one that it waits over, and that stays open
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		auto open = [&] { return tree.list->isExpanded(tree.Row("Shed")); };
		tree.list->collapse(tree.Row("Shed"));
		{
			FakeDrag drag(tree);
			drag.Move(InRow(tree, "Shed", 0.5));
			drag.Move(InRow(tree, "Hangar", 0.5));			// only passes over it
			QTest::qWait(1200);
			QVERIFY(!open());
			drag.Move(InRow(tree, "Shed", 0.5));
		}
		QTest::qWait(1200);									// it has left
		QVERIFY(!open());
		{
			FakeDrag drag(tree);
			drag.Move(InRow(tree, "Shed", 0.5));
			QVERIFY(!open());
			QTRY_VERIFY(open());
		}
		tree.search->setText("tow");
		tree.search->clear();								// closes again what counts as closed
		QVERIFY(open());
	}
#define DRAG(...)	do { DragRow(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
#define NEED_DRAGS()	do { if (!SyntheticDrags()) QSKIP("NOT TESTED: this system wants a real mouse button for a drag, see treeDragsWithARealMouse"); } while (0)

	void RunningWEDTests::openTimerEndsWithTheDrag()							// else the next press opens the folder that the drag was over
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		for (int n = 0; n < 10; ++n)						// it must still wait when the drag ends. On a machine that stalls the folder opens before that.
		{
			tree.list->collapse(tree.Row("Shed"));
			DRAG(doc.Window(), tree.At("Tower"), tree.At("Shed"), Qt::NoModifier, true);
			if (!tree.list->isExpanded(tree.Row("Shed"))) break;
		}
		QVERIFY2(!tree.list->isExpanded(tree.Row("Shed")), "each drag took longer than a folder waits");
		const QPoint at = tree.At("Hangar");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
		Move(doc.Window(), at + QPoint(2, 0));				// too little for a drag, but Qt gets ready for it
		QTest::qWait(1000);
		QVERIFY(!tree.list->isExpanded(tree.Row("Shed")));
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
	}

	void RunningWEDTests::dropInHierarchy_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void RunningWEDTests::dropInHierarchy()
	{
		NEED_DRAGS();
		QFETCH(bool, floating);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		if (floating)
		{
			tree.dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(tree.dock->windowHandle()));
			tree.dock->windowHandle()->setPosition(ImplOf(doc.w)->mapToGlobal(QPoint(450, 0)));
			QTest::qWait(200);
		}
		QWindow * win = tree.list->window()->windowHandle();
		auto at = [&](const char * name, double height = 0.5) { return tree.list->viewport()->mapTo(tree.list->window(), InRow(tree, name, height)); };
		auto click = [&](const char * name) { QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, at(name)); };
		const QStringList none, select("Change Selection"), move("Reorder");
		QStringList made;
#define MAKES(what, steps)	do { made = NewSteps(doc, [&] { what; }); if (QTest::currentTestFailed()) return; QCOMPARE(made, steps); } while (0)
		auto works = [&]									// after a drag the mouse and the keys do what they always do
		{
			click("Taxi");
			QCOMPARE(NewSteps(doc, [&] { QTest::keyClick(win, Qt::Key_Down); }), QStringList("Change Selection"));
			QCOMPARE(tree.Marked(), tree.Selected());
			QCOMPARE(NewSteps(doc, [&] { click("Two"); }), QStringList("Change Selection"));
			QVERIFY(tree.IsOnly("Two"));
		};

		// A row that wasn't selected. The drag gets the release that would have told the document.
		click("Taxi");
		MAKES(DragRow(win, at("Tower"), at("Taxi", 0.1)), select + move);
		QCOMPARE(Outline(doc), QString("A(Tower Taxi Hangar Shed(One Two))"));
		QVERIFY(tree.IsOnly("Tower"));
		MAKES(QTest::keyClick(win, Qt::Key_Up), select);	// without a click before it
		QCOMPARE(tree.Marked(), tree.Selected());
		works();
		QVERIFY(!QTest::currentTestFailed());

		// On what is dragged, and next to it: Qt refuses
		const string before = doc.Content();
		if (!floating)										// nothing in here depends on that
		{
			click("Shed");
			for (double height : { 0.1, 0.5, 0.97 }) MAKES(DragRow(win, at("Shed"), at("Shed", height) + QPoint(30, 0)), none);
			MAKES(DragRow(win, at("Shed"), at("One")), none);
			QVERIFY(doc.Content() == before && tree.IsOnly("Shed"));
		}

		// Escape. The row stays selected, as after a click.
		MAKES(DragRow(win, at("Hangar"), at("Tower", 0.1), Qt::NoModifier, true), select);
		QVERIFY(doc.Content() == before && tree.IsOnly("Hangar"));
		MAKES(QTest::keyClick(win, Qt::Key_Down), select);
		QCOMPARE(tree.Marked(), tree.Selected());
		works();
		QVERIFY(!QTest::currentTestFailed());

		if (floating) return;

		// Several, begun on one of them
		click("Hangar");
		QTest::mouseClick(win, Qt::LeftButton, Qt::ControlModifier, at("Two"));
		MAKES(DragRow(win, at("Two"), at("Tower", 0.1)), move);
		QCOMPARE(Outline(doc), QString("A(Hangar Two Tower Taxi Shed(One))"));
		QCOMPARE(tree.Selected().size(), size_t(2));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);

		// A drag that begins on an icon is none
		MAKES(QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, tree.list->viewport()->mapTo(tree.list->window(), tree.list->visualRect(tree.Row("Two", 1)).center()));
			Move(win, at("Taxi", 0.1)); QVERIFY(!XWin::IsBusy()); QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, at("Taxi", 0.1)), none);
		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::onlyTheLeftButtonDrags()							// Qt drags with any. A press of the right one that slips a little must still be a menu.
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Click("Taxi");
		struct Drags : public QObject {						// a QDrag of the view is its child
			int		count = 0;
			bool	eventFilter(QObject *, QEvent * e) override	{ count += e->type() == QEvent::ChildAdded; return false; }
		} drags;
		tree.list->installEventFilter(&drags);
		QWidget * view = tree.list->viewport();
		const QPoint from = InRow(tree, "Taxi", 0.5), to = InRow(tree, "Tower", 0.5);
		for (Qt::MouseButton b : { Qt::RightButton, Qt::MiddleButton })
		{
			auto send = [&](QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons)		// no menu comes from these
			{
				QMouseEvent e(type, at, view->mapToGlobal(at), button, buttons, Qt::NoModifier);
				QCoreApplication::sendEvent(view, &e);
			};
			QTimer::singleShot(1000, view, [] { if (XWin::IsBusy()) QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); });
			send(QEvent::MouseButtonPress, from, b, b);
			for (int n = 1; n <= 4; ++n) send(QEvent::MouseMove, from + (to - from) * n / 4, Qt::NoButton, b);
			send(QEvent::MouseButtonRelease, to, b, Qt::NoButton);
			QCOMPARE(drags.count, 0);
			QVERIFY(tree.IsOnly("Taxi"));
		}
	}

	void	RunningWEDTests::LoseRelease(const Doc& doc, QPoint at)			// a box takes it
	{
		QMessageBox box(ImplOf(doc.w));
		box.addButton(QMessageBox::Ok);
		QTimer::singleShot(100, &box, [&]
		{
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			box.accept();
			WakeLoops();								// the Mac's own box waits for an event
		});
		box.exec();
	}
	QPoint	RunningWEDTests::TriangleOfAirport(const Hierarchy& tree)
	{
		const QRect airport = tree.list->visualRect(tree.model->index(0, 0));
		return tree.list->viewport()->mapTo(ImplOf(tree.doc.w), QPoint(airport.left() - tree.list->indentation() / 2, airport.center().y()));
	}
	void RunningWEDTests::triangleAfterLostRelease()							// while a selection was drawn. The next click on a triangle works.
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const QPoint from = tree.BelowRows(60), to = tree.At("Tower");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
		DragTo(tree.list, ImplOf(doc.w), from, to, Qt::NoModifier);
		QVERIFY(tree.Marked().size() > 0);
		LoseRelease(doc, to);
		const QPoint triangle = TriangleOfAirport(tree);
		for (bool open : { false, true })
		{
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, triangle);
			QCOMPARE(tree.list->isExpanded(tree.model->index(0, 0)), open);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
		}
	}

	void RunningWEDTests::noDragAfterLostRelease()							// a press on a triangle begins none, and must not go on with the one before it
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		int drags = 0;
		struct Drags : public QObject {						// a QDrag of the view is its child
			int *	count;
			bool	eventFilter(QObject *, QEvent * e) override	{ *count += e->type() == QEvent::ChildAdded; return false; }
		} filter;
		filter.count = &drags;
		const QPoint from = tree.At("Tower");
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, from);
		Move(doc.Window(), from + QPoint(1, 0));			// too little for a drag, but Qt gets ready for it
		LoseRelease(doc, from);
		const QPoint triangle = TriangleOfAirport(tree);
		tree.list->installEventFilter(&filter);
		QTimer escape;
		connect(&escape, &QTimer::timeout, [] { if (XWin::IsBusy()) QWindowSystemInterface::handleKeyEvent(nullptr, QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); });
		escape.start(1000);
		QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, triangle);
		const QPoint beside = triangle + QPoint(tree.list->indentation() / 2 + 3, 0);		// Qt drops moves on the triangle itself
		Move(doc.Window(), beside);
		QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, beside);
		QCOMPARE(drags, 0);
		QCOMPARE(tree.Marked(), tree.Selected());			// Qt draws a selection there, as always
	}

	void RunningWEDTests::dropMovesWhatIsMarked()							// and nothing that is selected but has no row, also if Ctrl was down
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		const string before = doc.Content();
		struct Way { Qt::KeyboardModifiers m; bool shortcut; };		// that comes while the button is down
		for (bool search : { true, false })
			for (auto [m, shortcut] : { Way{ Qt::NoModifier, false }, Way{ Qt::ControlModifier, false }, Way{ Qt::ControlModifier, true } })
			{
				WED_Thing * hidden = search ? doc.Find("Hangar") : node;
				hidden->StartOperation("Select");
				sel->Select(hidden);
				hidden->CommitOperation();
				tree.search->setText(search ? "t" : "");
				QVERIFY(tree.Marked().empty());
				if (shortcut) Later(5, [&] { doc.Key(Qt::Key_F12, Qt::ControlModifier); });
				DRAG(doc.Window(), tree.At("Tower"), tree.At("Two"), m);
				QCOMPARE(Outline(doc), QString("A(Taxi Hangar Shed(One Two Tower))"));
				QVERIFY(tree.IsOnly("Tower"));
				doc.w->HandleCommand(gui_Undo);
				QVERIFY(doc.Content() == before);
			}
	}

	void RunningWEDTests::dropFromOtherDocument()							// a tree takes only what comes from itself
	{
		NEED_DRAGS();
		NEED_SCREEN(1650, 700);
		Doc docs[2];
		for (Doc& d : docs)
		{
			d = NewDoc();
			FILL(d);
			ImplOf(d.w)->move(&d == docs ? 10 : 830, 50);
		}
		Hierarchy from(docs[0]), to(docs[1]);
		to.Click("Hangar");
		from.Click("Hangar");
		QTest::qWait(300);
		const string before[2] = { docs[0].Content(), docs[1].Content() };
		const QPoint target = ImplOf(docs[0].w)->mapFromGlobal(ImplOf(docs[1].w)->mapToGlobal(to.At("Taxi") - QPoint(0, 6)));
		struct Arrivals : public QObject {
			int		count = 0, accepted = 0;
			bool	eventFilter(QObject * o, QEvent * e) override
			{
				if (e->type() != QEvent::DragEnter && e->type() != QEvent::DragMove) return false;		// no moves come once the first is refused
				++count;
				o->removeEventFilter(this);
				QCoreApplication::sendEvent(o, e);
				accepted += e->isAccepted();
				o->installEventFilter(this);
				return true;
			}
		} arrivals;
		to.list->viewport()->installEventFilter(&arrivals);
		const QStringList made = NewSteps(docs[1], [&] { DragRow(docs[0].Window(), from.At("Tower"), target); });
		QCOMPARE(made, QStringList());
		QVERIFY2(arrivals.count > 0, "it never got there");
		QCOMPARE(arrivals.accepted, 0);
		QVERIFY(docs[0].Content() == before[0] && docs[1].Content() == before[1]);
		QVERIFY(from.IsOnly("Tower") && to.IsOnly("Hangar"));
		DRAG(docs[0].Window(), from.At("Tower"), from.At("Taxi") - QPoint(0, 6));		// the next one works
		QCOMPARE(Outline(docs[0]), QString("A(Tower Taxi Hangar)"));

		// Nor does the map or anything else in its own window
		const string after = docs[0].Content();
		int b[4];
		docs[0].w->GetMapPane()->GetMap()->GetBounds(b);
		DRAG(docs[0].Window(), from.At("Hangar"), docs[0].At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2));
		DRAG(docs[0].Window(), from.At("Hangar"), from.search->mapTo(ImplOf(docs[0].w), from.search->rect().center()));
		QVERIFY(docs[0].Content() == after && from.search->text().isEmpty());
	}

	double RunningWEDTests::WorkOfThisThread(void)						// in ms
	{
#if LIN
		timespec t;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
		return t.tv_sec * 1000.0 + t.tv_nsec / 1000000.0;
#else
		return 0.0;
#endif
	}

	void RunningWEDTests::treeDragsWithARealMouse()							// on Wayland, where a drag needs one. In KWin 6 without a screen, with drag_real_input.py.
	{
		if (QGuiApplication::platformName() != "wayland") QSKIP("dropInHierarchy tests it");
		QProcess mouse;
		mouse.start("python3", { QFileInfo(__FILE__).dir().filePath("drag_real_input.py"), "--commands" });
		auto answer = [&](const char * end)
		{
			QByteArray said;
			(void) QTest::qWaitFor([&]
			{
				while (mouse.canReadLine() && !said.endsWith(end)) said += mouse.readLine();
				return said.endsWith(end) || mouse.state() == QProcess::NotRunning;
			}, 30000);
			return said;
		};
		auto end = qScopeGuard([&]
		{
			mouse.closeWriteChannel();
			if (!mouse.waitForFinished(5000)) mouse.kill();
		});
		if (!answer("ready\n").endsWith("ready\n")) QSKIP(qPrintable("NOT TESTED: no real mouse here: " + QString::fromLocal8Bit(mouse.readAllStandardError().trimmed().split('\n').last())));

		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		Hierarchy tree(doc);
		XWinQtImpl * im = ImplOf(doc.w);
		im->showFullScreen();								// else nobody knows where the window is
		QTRY_COMPARE(im->geometry().size(), im->screen()->size());
		QTest::qWait(500);
		auto at = [&](const char * name, double height = 0.5) { return QPoint(100, InRow(tree, name, height).y()); };
		auto place = [&](QPoint in_view)
		{
			const QPoint p = tree.list->viewport()->mapTo(im, in_view);
			return QString("%1 %2").arg(p.x()).arg(p.y());
		};
		auto told = [&](const QString& what)				// and WED has all events that come of it. No pauses: a busy compositor can take a second for one step.
		{
			mouse.write(what.toUtf8() + "\n");
			if (!answer("done\n").endsWith("done\n")) return false;
			WaitForCompositor();
			QCoreApplication::processEvents();
			return true;
		};
		auto clicks = [&](const char * name) { return NewSteps(doc, [&] { QVERIFY(told("move " + place(at(name)) + "; down; up")); }); };
		// The button goes up, or Escape down, only once the drag is there and the compositor has WED's answer to that. Before, it would take the drop back.
		auto drags = [&](const char * name, QPoint to, const QString& end = "up", int stay = 0)
		{
			struct Arrival : public QObject {
				QPoint		to;
				bool		there = false;
				double		moved = 0.0, work = -1.0;		// WED's own work from the move that starts the drag until there is a QDrag, in ms of processor time: neither the compositor nor other programs count
				bool	eventFilter(QObject *, QEvent * e) override
				{
					if (e->type() == QEvent::MouseMove) moved = WorkOfThisThread();
					if (e->type() == QEvent::ChildAdded && work < 0.0) work = WorkOfThisThread() - moved;		// a QDrag of the view is its child
					if (e->type() == QEvent::DragMove) there = (static_cast<QDragMoveEvent *>(e)->position().toPoint() - to).manhattanLength() <= 2;
					return false;
				}
			} arrival;
			arrival.to = to;
			tree.list->viewport()->installEventFilter(&arrival);
			tree.list->installEventFilter(&arrival);
			bool ended = false;
			QTimer watch;									// the event loop of the drag runs inside of ours
			connect(&watch, &QTimer::timeout, [&]
			{
				if (!arrival.there) return;
				watch.stop();
				Later(stay, [&]
				{
					WaitForCompositor();
					mouse.write(end.toUtf8() + "\n");
					ended = true;
				});
			});
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			return NewSteps(doc, [&]
			{
				watch.start(5);
				mouse.write(QString("move %1; down; glide %2 12\n").arg(place(at(name)), place(to)).toUtf8());
				QVERIFY(answer("done\n").endsWith("done\n"));
				QVERIFY(QTest::qWaitFor([&] { return ended && !XWin::IsBusy(); }, 30000));
				QVERIFY(answer("done\n").endsWith("done\n"));
				QVERIFY(told(end == "up" ? "" : "up"));
				QVERIFY2(arrival.work >= 0.0 && arrival.work < 200.0, qPrintable(QString("WED worked for %1 ms before the drag").arg(arrival.work)));
			});
		};
		const QString escape("key 1");
		const QStringList none, select("Change Selection"), move("Reorder");
		auto works = [&]									// the next click, and a key
		{
			clicks("Two");
			QCOMPARE(clicks("Taxi"), select);
			QVERIFY(tree.IsOnly("Taxi"));
			QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Down); }), select);
			QCOMPARE(tree.Marked(), tree.Selected());
		};
#define WORKS()	do { works(); if (QTest::currentTestFailed()) return; } while (0)

		QCOMPARE(drags("Tower", at("Taxi", 0.1)), select + move);
		QCOMPARE(Outline(doc), QString("A(Tower Taxi Hangar Shed(One Two))"));
		QVERIFY(tree.IsOnly("Tower"));
		WORKS();
		const string before = doc.Content();
		clicks("Tower");
		QCOMPARE(drags("Tower", at("Two"), escape), none);
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
		WORKS();
		clicks("Tower");
		QCOMPARE(drags("Tower", InEmptyArea(tree)), none);			// refused
		QVERIFY(doc.Content() == before && tree.IsOnly("Tower"));
		WORKS();

		// A closed folder opens when the drag waits over it, and the one that is dragged stays closed
		tree.list->collapse(tree.Row("Shed"));
		drags("Shed", at("Taxi"), escape, 1200);
		QVERIFY(!tree.list->isExpanded(tree.Row("Shed")));
		drags("Tower", at("Shed"), escape, 1200);
		QVERIFY(tree.list->isExpanded(tree.Row("Shed")));
		QVERIFY(doc.Content() == before);
		WORKS();

		// A selected node has no row, so it doesn't come along
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0);
		node->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(node);
		node->CommitOperation();
		QCOMPARE(drags("Tower", at("Two")), select + move);
		QCOMPARE(Outline(doc), QString("A(Taxi Hangar Shed(One Two Tower))"));
		QVERIFY(tree.IsOnly("Tower"));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);
		WORKS();

		// At the edge of a long tree it scrolls
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(200, "T") + "]").c_str(), 4), string());
		tree.list->scrollToTop();
		QScrollBar * bar = tree.list->verticalScrollBar();
		QCOMPARE(bar->value(), 0);
		QCOMPARE(drags("Tower", QPoint(100, tree.list->viewport()->height() - 5), escape, 1500), select);
		QVERIFY2(bar->value() > 20, qPrintable(QString::number(bar->value())));
		const int there = bar->value();
		QTest::qWait(300);
		QCOMPARE(bar->value(), there);						// and stops
		QVERIFY(told("move " + place(QPoint(100, 60)) + "; down; up"));
		QCOMPARE(tree.Marked().size(), size_t(1));
		QCOMPARE(tree.Marked(), tree.Selected());
	}

	void RunningWEDTests::closeDuringTreeDrag_data()
	{
		QTest::addColumn<bool>("escape");
		QTest::newRow("drop") << false;
		QTest::newRow("escape") << true;
	}
	void RunningWEDTests::closeDuringTreeDrag()								// it closes once the drag is over
	{
		NEED_DRAGS();
		QFETCH(bool, escape);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		DRAG(doc.Window(), tree.At("Tower"), tree.At("Taxi") - QPoint(0, 6), Qt::NoModifier, escape, [&]
		{
			CloseBox(doc.w);
			QVERIFY(doc.IsOpen() && list);
		});
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
	}

	void RunningWEDTests::quitDuringTreeDrag()								// the menu refuses, and what the start window's close box asks comes once the drag is over
	{
		NEED_DRAGS();
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		sSaveAnswers = { close_Cancel };
		DRAG(doc.Window(), tree.At("Tower"), tree.At("Taxi") - QPoint(0, 6), Qt::NoModifier, false, [&]
		{
			string name;
			int check = 0;
			QVERIFY(!gApplication->MenuQuery(doc.w, gui_Quit, name, check));
			CloseBox(mStart);
			QCOMPARE(sSavePrompts, 0);
		});
		QTRY_COMPARE(sSavePrompts, 1);
		QVERIFY(doc.IsOpen() && tree.IsOnly("Tower"));
		QCOMPARE(tree.Rows().mid(1), QStringList({ "Tower", "Taxi", "Hangar" }));
		tree.Click("Taxi");
		QVERIFY(tree.IsOnly("Taxi"));
	}

	void RunningWEDTests::treeCommands_data()
	{
		QTest::addColumn<bool>("shortcut");
		QTest::newRow("shortcut") << true;
		QTest::newRow("menu") << false;
	}
	void RunningWEDTests::treeCommands()										// with the focus in the tree they act on the document
	{
		QFETCH(bool, shortcut);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(2, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		auto command = [&](int cmd, Qt::Key key, Qt::KeyboardModifiers m)
		{
			return NewSteps(doc, [&] { if (shortcut) doc.Key(key, m); else doc.w->DispatchHandleCommand(cmd); });
		};
		const Qt::KeyboardModifiers both = Qt::ControlModifier | Qt::ShiftModifier;
		WED_MapPane * pane = doc.w->GetMapPane();
		doc.Key(Qt::Key_V);
		const int undos = CountUndos(doc);
		tree.Click("Hangar");
		QTRY_VERIFY(tree.list->hasFocus());
		const auto tool = pane->GetCurrentTool();
		for (const char * k : { "m", "v", "b" }) doc.Type(k);
		QCOMPARE(pane->GetCurrentTool(), tool);
		while (CountUndos(doc) > undos) doc.w->HandleCommand(gui_Undo);

		tree.Click("Hangar");
		const int rows = tree.Rows().size();
		QCOMPARE(command(gui_Duplicate, Qt::Key_D, both), QStringList("Duplicate"));
		QCOMPARE(tree.Rows().size(), rows + 1);
		doc.w->HandleCommand(gui_Undo);
		tree.Click("Tower");
		QCOMPARE(command(wed_MoveFirst, Qt::Key_BracketLeft, both), QStringList("Reorder"));
		QCOMPARE(tree.Rows()[1], QString("Tower"));
		tree.Click("Hangar", 0, Qt::ControlModifier);
		QCOMPARE(command(wed_Group, Qt::Key_G, Qt::ControlModifier), QStringList("Group"));
		QCOMPARE(tree.Rows().size(), rows + 1);
		QVERIFY(tree.list->hasFocus());
		QCOMPARE(command(gui_SelectAll, Qt::Key_A, Qt::ControlModifier), QStringList("Select All"));
		QCOMPARE(tree.Selected().size(), size_t(1));		// the top level, not Qt's own that marks each row
		QCOMPARE(tree.Marked(), tree.Selected());

		tree.Edit("Taxi");
		tree.Editor()->deselect();
		QCOMPARE(command(gui_SelectAll, Qt::Key_A, Qt::ControlModifier), QStringList());
		QVERIFY(tree.Editor());
		QCOMPARE(tree.Editor()->selectedText(), QString("Taxi"));
		QVERIFY(tree.IsOnly("Taxi"));
	}

	void RunningWEDTests::treeExpandCollapse()								// in the context menu
	{
		SetDefaultWindow(1400, 900);						// room below the rows
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[" + GroupOf("One", GroupOf("Two", Towers(2, "a"))) + "," + GroupOf("Empty", "") + "]").c_str()), string());
		Hierarchy tree(doc);
		const string before = doc.Content();
		const int folders = tree.model->GetFolders().size();
		QCOMPARE(folders, 4);
		const QStringList all = tree.Rows();
		auto closed = [&]
		{
			doc.d->Save();
			return int(ClosedIn(doc.File()).size());
		};
		QPoint at;
		auto press = [&]
		{
			for (int n = 1; n >= 0; --n) QTest::mouseMove(doc.Window(), at - QPoint(n, 0));		// a real one gets there first, and Qt sends the menu to the widget that had it last
			if (IBM)	QTest::mouseClick(doc.Window(), Qt::RightButton, Qt::NoModifier, at);
			else		QTest::mousePress(doc.Window(), Qt::RightButton, Qt::NoModifier, at);
		};
		auto right = [&] { at = tree.At("Hangar"); press(); };
		auto up = [&] { if (!IBM) QTest::mouseRelease(doc.Window(), Qt::RightButton, Qt::NoModifier, at); };	// where the press opens the menu, the menu gets this
		auto choose = [&](int n)
		{
			return WithMenu(right, [&](QMenu * menu)
			{
				up();
				QCOMPARE(menu->actions().size(), qsizetype(2));
				QCOMPARE(menu->actions()[0]->text(), QString("Expand All"));
				QCOMPARE(menu->actions()[1]->text(), QString("Collapse All"));
				for (int i = 0; i <= n; ++i) QTest::keyClick(menu, Qt::Key_Down);
				QTest::keyClick(menu, Qt::Key_Return);
			});
		};
		tree.Click("Hangar");
		QCOMPARE(closed(), 0);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(choose(1)); }), QStringList());
		QCOMPARE(tree.Rows(), QStringList(all[0]));
		QCOMPARE(closed(), folders);
		QVERIFY(tree.IsOnly("Hangar"));
		tree.list->expand(tree.model->index(0, 0));			// only that one
		QCOMPARE(tree.Rows(), QStringList({ all[0], "One", "Empty", "Taxi", "Hangar", "Tower" }));
		QVERIFY(WithMenu(press, [&](QMenu *) { up(); }));	// beside the rows by now
		tree.Click("Hangar");
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(choose(0)); }), QStringList());
		QCOMPARE(tree.Rows(), all);
		QCOMPARE(closed(), 0);
		QPointer<QMenu> opened;
		QVERIFY(WithMenu(right, [&](QMenu * menu) { opened = menu; QVERIFY(!XWin::IsBusy()); up(); QTest::keyClick(menu, Qt::Key_Escape); }));
		QTRY_VERIFY(!opened);
		QTRY_COMPARE(QApplication::focusWidget(), tree.list);		// on Wayland only later
		QCOMPARE(tree.Rows(), all);

		// A search opens all anyway
		tree.search->setText("hang");
		QVERIFY(WithMenu(right, [&](QMenu * menu) { up(); for (QAction * a : menu->actions()) QVERIFY(!a->isEnabled()); }));
		tree.search->clear();

		// The menu key: at the current row
		tree.Click("Tower");
		QTRY_COMPARE(QApplication::focusWidget(), tree.list);
		QVERIFY(WithMenu([&]
		{
			QWindowSystemInterface::handleContextMenuEvent<QWindowSystemInterface::SynchronousDelivery>(doc.Window(), false, QPoint(5, 5), doc.Window()->mapToGlobal(QPoint(5, 5)), Qt::NoModifier);
		}, [&](QMenu * menu)
		{
			for (QAction * a : menu->actions()) QVERIFY(a->isEnabled());
			if (QGuiApplication::platformName() == "wayland") return;		// Qt doesn't know there where a popup is
			const QPoint at = tree.list->viewport()->mapFromGlobal(menu->pos());
			QVERIFY2(QRect(0, tree.list->visualRect(tree.Row("Tower")).top(), tree.list->viewport()->width(), 40).contains(at), qPrintable(QString("%1 %2").arg(at.x()).arg(at.y())));
		}));

		// No keys and no commands reach the document meanwhile
		QVERIFY(WithMenu(right, [&](QMenu * menu)
		{
			up();
			QTest::keyClick(menu, Qt::Key_Delete);
			QTest::keyClick(menu, Qt::Key_Z, Qt::ControlModifier);
		}));
		QVERIFY(doc.Content() == before);

		// Not while the left button draws a selection
		QVERIFY(!WithMenu([&]
		{
			QVERIFY(ImplOf(doc.w)->childAt(tree.BelowRows(60)) == tree.list->viewport());		// there is room
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
			QTest::mouseClick(doc.Window(), Qt::RightButton, Qt::NoModifier, tree.At("Hangar"));
			QTest::qWait(100);
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
		}));

		// The window closes under it
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		QVERIFY(WithMenu(right, [&](QMenu *) { up(); CloseBox(doc.w); }));
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
	}

	void RunningWEDTests::barsFadeFromLastRow()								// on a Mac without a mouse: what they have covered can be clicked then
	{
		Doc doc = NewDoc();
		WithRunways(doc);
		if (QTest::currentTestFailed()) return;
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(100, "T") + "]").c_str()), string());
		doc.Select("09/27");
		WED_Thing * second = doc.Find("04/22");				// one column has room in the panel, so there would be no bar over the last row
		second->StartOperation("Select");
		WED_GetSelect(doc.d)->Insert(second);
		second->CommitOperation();
		Hierarchy tree(doc);
		const Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		QStyleOptionSlider option;
		if (!p.table->style()->styleHint(QStyle::SH_ScrollBar_Transient, &option, p.table->verticalScrollBar())) QSKIP("NOT TESTED: here the scroll bars are beside the views, see WEDQTTEST_BARS");
		XWinQtImpl * im = ImplOf(doc.w);
		auto covered = [&](const QAbstractItemView * view, const QPoint& at) { return qobject_cast<QScrollBar *>(im->childAt(view->viewport()->mapTo(im, at))) != nullptr; };
		auto faded = [&](const QAbstractItemView * view, const QPoint& at)		// what Qt has round a bar goes only after it, and takes clicks until then
		{
			return !view->verticalScrollBar()->isVisible() && !view->horizontalScrollBar()->isVisible() && im->childAt(view->viewport()->mapTo(im, at)) == view->viewport();
		};
		auto click = [&](const QAbstractItemView * view, const QPoint& at) { QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, view->viewport()->mapTo(im, at)); };
		QTest::mouseMove(doc.Window(), QPoint(im->width() / 2, im->height() / 2));		// under the pointer they don't fade

		const QModelIndex width = p.Find("09/27", "Width");
		QTRY_VERIFY(p.table->horizontalScrollBar()->maximum() > 0);
		p.table->scrollToTop();
		p.table->scrollTo(width);
		const QRect row = p.table->visualRect(width) & p.table->viewport()->rect();
		const QPoint low(row.left() + 20, row.bottom() - 2);
		QTRY_VERIFY(covered(p.table, low));
		QTRY_VERIFY(faded(p.table, low));
		click(p.table, low);
		QVERIFY(p.Field());
		doc.Key(Qt::Key_Escape);

		const QModelIndex eye = tree.Row("T90", WED_HierarchyModel::HideColumn);
		tree.list->scrollToTop();
		tree.list->scrollTo(eye);
		const QPoint right(tree.list->visualRect(eye).right() - 2, tree.list->visualRect(eye).center().y());
		QTRY_VERIFY(covered(tree.list, right));
		QTRY_VERIFY(faded(tree.list, right));
		QCOMPARE(NewSteps(doc, [&] { click(tree.list, right); }), QStringList("Change Hidden"));
		QVERIFY(IsSet(doc.Find("T90"), "Hidden"));
	}

	void RunningWEDTests::treeFollowsMap()									// marks what is selected there, and scrolls if none of it can be seen
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QCOMPARE(NewSteps(doc, [&] { doc.Select("Tower"); }), QStringList("Select"));
		QVERIFY(tree.IsOnly("Tower"));
		tree.list->setFocus();
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Up); }), QStringList("Change Selection"));		// from what was picked there
		QVERIFY(tree.IsOnly("Hangar"));

		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[" + Towers(200, "T") + "]").c_str()), string());
		QScrollBar * bar = tree.list->verticalScrollBar();
		bar->setValue(0);
		QVERIFY(!tree.IsInView("T199"));
		doc.Select("T199");
		QVERIFY(tree.IsInView("T199") && tree.IsOnly("T199"));
		bar->setValue(100);
		const QString seen = tree.list->indexAt(QPoint(0, 0)).siblingAtRow(tree.list->indexAt(QPoint(0, 0)).row() + 3).data().toString();
		doc.Select(seen.toStdString());
		QCOMPARE(bar->value(), 100);						// it can be seen already
		doc.Select("T5");
		tree.Click("T100", 0, Qt::ControlModifier);
		const int place = bar->value();
		QVERIFY(!tree.IsInView("T5"));
		tree.Click("T100", 0, Qt::ControlModifier);
		QVERIFY(tree.IsOnly("T5"));
		QCOMPARE(bar->value(), place);						// the user is here, not there
		doc.Select("T6");
		tree.list->collapse(tree.model->Find(apt->GetID()));
		doc.Select("T5");
		QVERIFY(!tree.list->isExpanded(tree.model->Find(apt->GetID())));
		QCOMPARE(tree.Rows().size(), 1);
		QVERIFY(tree.IsOnly("T5"));
		tree.list->expandAll();

		// While the library covers it, or the panel is closed, it waits
		tree.CoverLibrary();
		for (bool closed : { false, true })
		{
			bar->setValue(0);
			if (closed) tree.dock->close(); else ToFront(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
			QTRY_VERIFY(!tree.list->isVisible());
			doc.Select(closed ? "T150" : "T199");
			QTest::qWait(50);
			if (closed) tree.dock->show();
			tree.dock->raise();
			QTRY_VERIFY(tree.list->isVisible());
			QTest::qWait(100);
			QVERIFY(tree.IsInView(closed ? "T150" : "T199"));
		}
		bar->setValue(0);									// if nothing was selected meanwhile, the user's place stays
		ToFront(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
		ToFront(tree.dock);
		QTest::qWait(100);
		QCOMPARE(bar->value(), 0);

		Doc other = NewDoc();								// whose tree nobody has touched yet
		FILL(other);
		QCOMPARE(AddTo(WED_GetCurrentAirport(other.d), ("[" + Towers(200, "T") + "]").c_str()), string());
		other.Select("T120");
		Hierarchy unseen(other);
		QTest::qWait(100);
		QVERIFY(unseen.IsOnly("T120") && unseen.IsInView("T120"));
	}

	void RunningWEDTests::clickDropsWhatHasNoRow()							// else Delete would remove something that nobody sees
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		ISelection * sel = WED_GetSelect(doc.d);
		WED_Thing * node = doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0), * hangar = doc.Find("Hangar");
		auto only_node = [&] { node->StartOperation("Select"); sel->Clear(); sel->Insert(node); node->CommitOperation(); };
		auto both = [&] { node->StartOperation("Select"); sel->Clear(); sel->Insert(node); sel->Insert(hangar); node->CommitOperation(); };
		both();
		tree.Click("Tower", 0, Qt::ControlModifier);
		QCOMPARE(sel->GetSelectionCount(), 3);						// Ctrl adds
		both();
		tree.Click("Hangar");										// is marked already, so Qt sends no signal
		QVERIFY(sel->GetSelectionCount() == 1 && sel->IsSelected(hangar));
		both();
		tree.Click("Tower", 1);										// an icon: changes no selection
		QCOMPARE(sel->GetSelectionCount(), 2);
		QVERIFY(WithMenu([&] { tree.Click("Hangar", 0, Qt::NoModifier, Qt::RightButton); }));
		QCOMPARE(sel->GetSelectionCount(), 2);

		// The triangle of a folder selects nothing either
		const QModelIndex apt = tree.model->Find(hangar->GetParent()->GetID());
		const QRect r = tree.list->visualRect(apt);
		for (bool open : { false, true })
		{
			QCOMPARE(NewSteps(doc, [&] { Library::Click(tree.list->viewport(), QPoint(r.left() - tree.list->indentation() / 2, r.center().y())); }), QStringList());
			QCOMPARE(tree.list->isExpanded(apt), open);
			QCOMPARE(sel->GetSelectionCount(), 2);
		}

		for (Qt::KeyboardModifiers m : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ControlModifier) })
		{
			only_node();
			QCOMPARE(tree.Marked().size(), size_t(0));
			const QPoint from = tree.BelowRows(60), to(from.x(), tree.At("Hangar").y());
			QTest::mousePress(doc.Window(), Qt::LeftButton, m, from);
			DragTo(tree.list, ImplOf(doc.w), from, to, m);
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, m, to);
			QCOMPARE(tree.Marked().size(), size_t(2));
			QCOMPARE(sel->IsSelected(node), bool(m));
			QCOMPARE(sel->GetSelectionCount(), m ? 3 : 2);
		}
		only_node();												// a click beside the rows drops it too
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));
		QCOMPARE(sel->GetSelectionCount(), 0);
	}

	void RunningWEDTests::treeFollowsDocument()								// keeps open folders and the place, and makes no steps of its own
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ("[{\"class\": \"WED_Group\", \"props\": {\"hierarchy.name\": \"Shut\"}, \"children\": [" + Towers(3, "In") + "]}," + Towers(80, "T") + "]").c_str()), string());
		Hierarchy tree(doc);
		const int shut = doc.Find("Shut")->GetID();
		tree.list->collapse(tree.Row("Shut"));
		doc.d->Save();										// with the closed folder, as reverting brings back what is in the file
		doc.d->Revert();									// it has fewer decimals
		tree.list->verticalScrollBar()->setValue(30);
		QCOMPARE(NewSteps(doc, [&] { tree.Click("T40"); tree.Click("T41", 0, Qt::ControlModifier); }), QStringList({ "Change Selection", "Change Selection" }));

		std::function<void(WED_Thing *, QStringList&)> walk = [&](WED_Thing * in, QStringList& rows)
		{
			for (int n = 0; n < in->CountChildren(); ++n)
			{
				WED_Thing * t = in->GetNthChild(n);
				PropertyVal_t name;
				t->GetNthProperty(t->FindProperty("Name"), name);
				rows << QString::fromStdString(name.string_val);
				if (WED_IsFolder(t) && t->GetID() != shut) walk(t, rows);
			}
		};
		auto after = [&](const char * what, int command, const QStringList& steps, bool stays = true)
		{
			const int first = tree.model->GetID(tree.list->indexAt(QPoint(0, 0)));
			const int undos = CountUndos(doc);
			const QStringList made = NewSteps(doc, [&] { doc.w->HandleCommand(command); });
			QVERIFY2(made == steps, qPrintable(QString("%1: %2").arg(what, made.join(", "))));
			if (command == gui_Undo) QCOMPARE(CountUndos(doc), undos - 1);
			QStringList rows;
			walk(WED_GetWorld(doc.d), rows);
			QVERIFY2(tree.Rows() == rows, what);
			if (tree.model->HasRow(shut)) QVERIFY2(!tree.list->isExpanded(tree.model->Find(shut)), what);
			QVERIFY2(tree.Marked() == tree.Selected(), what);
			if (stays && tree.model->HasRow(first)) QVERIFY2(tree.model->GetID(tree.list->indexAt(QPoint(0, 0))) == first, what);
		};
#define AFTER(...)	do { after(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		AFTER("delete", gui_Clear, { "Clear" });
		QVERIFY(!doc.Find("T40"));
		AFTER("undo delete", gui_Undo, { });
		QCOMPARE(tree.Marked().size(), size_t(2));
		AFTER("redo delete", gui_Redo, { "Clear" });
		AFTER("undo delete again", gui_Undo, { });
		AFTER("group", wed_Group, { "Group" });
		AFTER("ungroup", wed_Ungroup, { "Ungroup" });
		AFTER("undo ungroup", gui_Undo, { });
		AFTER("undo group", gui_Undo, { });
		AFTER("move first", wed_MoveFirst, { "Reorder" });
		AFTER("undo move", gui_Undo, { });
		tree.Click("Shut");
		AFTER("delete the closed one", gui_Clear, { "Clear" });
		AFTER("undo that", gui_Undo, { }, false);			// it is selected again, but just above the first row
		QVERIFY(tree.IsInView("Shut"));
		QVERIFY(tree.model->HasRow(shut));
		tree.Click("T50");
		AFTER("delete before revert", gui_Clear, { "Clear" });
		sAnswers = { 1 };									// "Are you sure ..."
		AFTER("revert", gui_Revert, { "Revert from Saved." });
		QVERIFY(doc.Find("T50"));
		AFTER("undo revert", gui_Undo, { });
		QCOMPARE(NewSteps(doc, [&] { tree.Click("T51"); doc.Key(Qt::Key_Down); }), QStringList({ "Change Selection", "Change Selection" }));
	}
	void	RunningWEDTests::SetClosedIn(const string& file, int id)		// 0: the file doesn't say
	{
		string xml = ReadFile(file);
		if (const size_t old = xml.find("<pref name=\"PropertyPane0/Closed\">"); old != string::npos) xml.erase(old, xml.find("</pref>", old) + 7 - old);
		if (id) xml.insert(xml.find("<prefs>") + 7, "\n<pref name=\"PropertyPane0/Closed\"><item value=\"" + to_string(id) + "\"/></pref>");
		QFile f(QString::fromStdString(file));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write(xml.data(), xml.size());
	}

	void RunningWEDTests::closedFoldersAreStored()							// by their IDs, as in older versions
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("One", Towers(2, "a")) + "," + GroupOf("Two", Towers(2, "b")) + "]").c_str()), string());
		const string file = doc.File();
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>());
		CloseAll();
		Open(doc);
		const int one = doc.Find("One")->GetID(), two = doc.Find("Two")->GetID();
		CloseAll();
		SetClosedIn(file, one);
		Open(doc);
		doc.d->Save();										// the library covers the tree, which nobody has seen yet
		QCOMPARE(ClosedIn(file), set<int>{ one });
		optional<Hierarchy> tree(doc);
		auto closed = [&]
		{
			set<int> ids;
			for (int id : tree->model->GetFolders())
				if (!tree->list->isExpanded(tree->model->Find(id))) ids.insert(id);
			return ids;
		};
		QCOMPARE(closed(), set<int>{ one });
		QVERIFY(!doc.d->IsDirty());

		tree->list->expand(tree->Row("One"));
		tree->list->collapse(tree->Row("Two"));
		QVERIFY(!doc.d->IsDirty());							// nobody is asked to save that
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });

		// A search opens everything, and none of that is stored
		tree->search->setText("b1");
		QCOMPARE(closed(), set<int>());
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });
		tree->list->collapse(tree->list->model()->index(0, 0));
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });
		tree->search->clear();
		QCOMPARE(closed(), set<int>{ two });

		// What is new is open. What is gone isn't stored, but is closed again if undo brings it back.
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Three", Towers(2, "c")) + "]").c_str()), string());
		QCOMPARE(closed(), set<int>{ two });
		tree->Click("Two");
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(!doc.Find("Two"));
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(closed(), set<int>{ two });
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ two });

		// Reverting takes it from the file, also during a search
		tree->list->expand(tree->Row("Two"));
		tree->list->collapse(tree->Row("One"));
		sAnswers = { 1, 1, 1, 1, 1 };						// if it asks "Are you sure ..."
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>{ two });
		SetClosedIn(file, one);
		tree->search->setText("b1");
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());
		tree->search->clear();
		QCOMPARE(closed(), set<int>{ one });
		SetClosedIn(file, 0);
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());

		// Older versions can have the world closed, which has no row here
		const int world = WED_GetWorld(doc.d)->GetID();
		SetClosedIn(file, world);
		doc.w->HandleCommand(gui_Revert);
		QCOMPARE(closed(), set<int>());
		doc.d->Save();
		QCOMPARE(ClosedIn(file), set<int>{ world });
		SetClosedIn(file, 0);
		doc.w->HandleCommand(gui_Revert);

		tree->list->collapse(tree->Row("One"));
		doc.d->Save();
		CloseAll();
		Open(doc);
		tree.emplace(doc);
		QCOMPARE(closed(), set<int>{ one });
	}

	void RunningWEDTests::closeNewFolders()									// as an import does. For all of it see gatewayImportOne.
	{
		for (bool before : { true, false })					// before or after the tree has heard of them
		{
			Doc doc = NewDoc();
			FILL(doc);
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Shut", Towers(2, "a")) + "," + GroupOf("Open", Towers(2, "b")) + "]").c_str()), string());
			Hierarchy tree(doc);
			auto open = [&](const char * name) { return tree.list->isExpanded(tree.Row(name)); };
			tree.list->collapse(tree.Row("Shut"));
			WED_Thing * world = WED_GetWorld(doc.d);
			world->StartCommand("Make");
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive()), * inner = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetName("New");
			group->SetParent(world, world->CountChildren());
			inner->SetName("Inner");
			inner->SetParent(group, 0);
			if (before) doc.w->GetHierarchy()->Close({ group->GetID() });
			world->CommitCommand();
			if (!before)
			{
				QVERIFY(open("New"));
				doc.w->GetHierarchy()->Close({ group->GetID() });
			}
			QVERIFY(!open("New") && !open("Shut") && open("Open"));
			doc.d->Save();
			QCOMPARE(ClosedIn(doc.File()), (set<int>{ group->GetID(), doc.Find("Shut")->GetID() }));
		}
	}

	void RunningWEDTests::treeSearch()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + GroupOf("Shut", Towers(2, "In")) + "]").c_str()), string());
		Hierarchy tree(doc);
		tree.list->collapse(tree.Row("Shut"));
		const QStringList all = tree.Rows();
		QCOMPARE(all.mid(1), QStringList({ "Shut", "Taxi", "Hangar", "Tower" }));
		tree.Click("Hangar");
		QTRY_VERIFY(tree.IsOnly("Hangar"));
		const string before = doc.Content();

		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.search->mapTo(ImplOf(doc.w), tree.search->rect().center()));
		QTRY_VERIFY(tree.search->hasFocus());
		QCOMPARE(NewSteps(doc, [&]
		{
			doc.Type("hang");
			QCOMPARE(tree.search->text(), QString("hang"));
			QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
			QCOMPARE(tree.Marked(), tree.Selected());
			doc.Key(Qt::Key_Return);
			doc.Key(Qt::Key_Enter, Qt::KeypadModifier);
			QVERIFY(tree.search->hasFocus());
			QCOMPARE(tree.search->text(), QString("hang"));
			doc.Key(Qt::Key_Escape);							// clears it
			QVERIFY(tree.search->hasFocus());
			QCOMPARE(tree.search->text(), QString());
			QCOMPARE(tree.Rows(), all);
			QVERIFY(tree.IsOnly("Hangar"));
			doc.Type("hang");
			for (int n = 0; n < 4; ++n) doc.Key(Qt::Key_Backspace);
			QCOMPARE(tree.Rows(), all);
			QVERIFY(tree.IsOnly("Hangar"));
			doc.Type("IN1");								// in a closed folder. Upper case is the same.
			QCOMPARE(tree.Rows(), QStringList({ all[0], "Shut", "In1" }));
			QCOMPARE(tree.Marked().size(), size_t(0));
			tree.search->clear();
			QCOMPARE(tree.Rows(), all);
			QVERIFY(tree.IsOnly("Hangar"));
			tree.search->setText("zzz");
			QCOMPARE(tree.Rows(), QStringList());
			tree.search->clear();
			QCOMPARE(tree.Rows(), all);
		}), QStringList());
		QVERIFY(doc.Content() == before);
		QVERIFY(tree.IsOnly("Hangar"));

		// If everything is found, the rows are the same as before, but not what is open
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Qa", Towers(2, "Qb")) + "]").c_str()), string());
		doc.Select(all[0].toStdString());
		doc.w->HandleCommand(gui_Clear);
		QCOMPARE(tree.Rows(), QStringList({ "Qa", "Qb0", "Qb1" }));
		tree.list->collapse(tree.Row("Qa"));
		tree.search->setText("q");
		QCOMPARE(tree.Rows(), QStringList({ "Qa", "Qb0", "Qb1" }));
		tree.search->clear();
		QCOMPARE(tree.Rows(), QStringList("Qa"));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(tree.Rows().mid(2), all.mid(1));

		// Changes of the document leave the search on
		tree.search->setText("hang");
		tree.Click("Hangar");
		doc.w->HandleCommand(gui_Clear);
		QCOMPARE(tree.Rows(), QStringList());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(tree.Rows(), QStringList({ all[0], "Hangar" }));
		QVERIFY(tree.IsOnly("Hangar"));

		// What was picked among the results can be seen when they go
		tree.search->clear();
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(200, "T") + "]").c_str()), string());
		tree.search->setText("t17");
		tree.Click("T177");
		tree.search->clear();
		QVERIFY(tree.IsOnly("T177") && tree.IsInView("T177"));

		// also if it is in a closed folder, which then stays open. Others don't open.
		QCOMPARE(AddTo(doc.Find("Shut"), ("[" + GroupOf("Inner", Towers(1, "Deep")) + "," + GroupOf("Side", Towers(1, "Sd")) + "]").c_str()), string());
		for (const char * name : { "Inner", "Side", "Shut" }) tree.list->collapse(tree.Row(name));
		tree.search->setText("deep");
		tree.Click("Deep0");
		tree.search->setText("dee");
		tree.search->clear();
		QVERIFY(tree.IsOnly("Deep0") && tree.IsInView("Deep0"));
		QVERIFY(tree.list->isExpanded(tree.Row("Shut")) && tree.list->isExpanded(tree.Row("Inner")) && !tree.list->isExpanded(tree.Row("Side")));
		doc.Select("T50");
		doc.w->HandleCommand(gui_Clear);					// the tree is filled again
		QVERIFY(tree.list->isExpanded(tree.Row("Inner")) && !tree.list->isExpanded(tree.Row("Side")));

		// If nothing is selected, the tree goes back to where it was
		doc.w->HandleCommand(gui_SelectNone);
		tree.list->selectionModel()->setCurrentIndex(tree.Row("T80"), QItemSelectionModel::NoUpdate);
		tree.list->verticalScrollBar()->setValue(70);
		const int first = tree.model->GetID(tree.list->indexAt(QPoint(0, 0)));
		QVERIFY(first != tree.model->GetID(QModelIndex()));
		for (const char * text : { "h", "ha", "hang", "h" }) tree.search->setText(text);
		tree.search->clear();
		QCOMPARE(tree.model->GetID(tree.list->indexAt(QPoint(0, 0))), first);
		QVERIFY(tree.list->currentIndex() == tree.Row("T80"));

		// Upper and lower case are the same in all languages
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(1, "\u00c4rger") + "]").c_str()), string());
		tree.search->setText(QString::fromUtf8("\xc3\xa4RGER"));
		QCOMPARE(tree.Rows(), QStringList({ all[0], QString::fromUtf8("\xc3\x84rger0") }));
	}

	void RunningWEDTests::bigHierarchy_data()
	{
		QTest::addColumn<int>("groups");
		QTest::newRow("15 groups") << 15;
		QTest::newRow("2000 groups") << 2000;
	}
	void RunningWEDTests::bigHierarchy()										// 50000 objects make nobody wait
	{
		QFETCH(int, groups);
		const int count = 50000;
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		WED_Archive * archive = doc.d->GetArchive();
		const int bounds[4] = { 50, 50, 650, 850 };
		TestWindow window(bounds);
		window.AddPanel("library", "Library", xwin_panel_left, 300, new QWidget);
		WED_HierarchyPanel panel(&window, doc.w, archive, doc.d);		// one that does only what is timed here. The document's window has more panels.
		archive->RemoveListener(&panel);
		QDockWidget * dock = ImplOf(&window)->findChild<QDockWidget *>("hierarchy");
		QTreeView * list = dock->findChild<QTreeView *>();
		QLineEdit * search = dock->findChild<QLineEdit *>();
		WED_HierarchyModel * model = static_cast<WED_HierarchyModel *>(list->model());
		QTRY_VERIFY(list->viewport()->height() > 300);

		QTreeView plain;
		plain.resize(list->size());
		plain.setUniformRowHeights(true);
		plain.setSelectionMode(QAbstractItemView::ExtendedSelection);
		auto measure = [&]									// ms for a fixed piece of work of the same kind, only with Qt
		{
			QElapsedTimer clock;
			clock.start();
			QStandardItemModel filled;
			for (int n = 0; n < 20000; ++n) filled.appendRow(new QStandardItem("Object " + QString::number(n)));
			plain.setModel(&filled);
			plain.viewport()->grab();
			plain.setModel(nullptr);
			return clock.nsecsElapsed() / 1e6;
		};
		Timing timing(measure, to_string(groups) + " groups", [&] { list->viewport()->grab(); });
		auto timed = [&](const string& what, double usual, std::function<void(void)> f) { timing.Time(what, usual, f); };
		auto changed = [&](intptr_t what) { panel.ReceiveMessage(archive, msg_ArchiveChanged, what); };
		auto rows = [&] { int n = 0; for (QModelIndex i = model->index(0, 0); i.isValid(); i = list->indexBelow(i)) ++n; return n; };
		auto marked = [&] { return int(model->GetIDs(list->selectionModel()->selection()).size()); };

		vector<int> objects;
		QElapsedTimer clock;
		clock.start();
		world->StartCommand("Make");
		for (int g = 0; g < groups; ++g)
		{
			WED_Group * group = WED_Group::CreateTyped(archive);
			group->SetName("Group " + to_string(g));
			group->SetParent(world, g);
			for (int n = 0; n < count / groups + (g < count % groups); ++n)
			{
				WED_Thing * o;
				if (objects.size() % 5000 == 3)				// a few signs, one of them in view
				{
					o = WED_AirportSign::CreateTyped(archive);
					o->SetName("{@Y}O" + to_string(objects.size()));		// an O, as the searches below want one in each name
				}
				else
				{
					WED_ObjPlacement * shed = WED_ObjPlacement::CreateTyped(archive);
					shed->SetName("Object " + to_string(objects.size()));
					shed->SetResource("lib/test/shed.obj");
					o = shed;
				}
				o->SetParent(group, n);
				objects.push_back(o->GetID());
			}
		}
		world->CommitCommand();
		fprintf(stderr, "TIME   : %6lld ms in the whole window: make them, %d groups\n", (long long) clock.elapsed(), groups);
		QCOMPARE(int(objects.size()), count);

		for (int round = 0; timing.Again(round); ++round)
		{
			if (round)
			{
				doc.w->HandleCommand(gui_Undo);
				changed(wed_Change_Any);
				QCOMPARE(rows(), 0);
				doc.w->HandleCommand(gui_Redo);
			}
			timed("everything is new", 3.2, [&] { changed(wed_Change_CreateDestroy | int(wed_Change_Topology)); });
			QCOMPARE(rows(), count + groups);
			timed("nothing has changed", 1, [&] { changed(wed_Change_Topology); });
			for (int each : { 1, 2 })							// not committed: the document's window would need long for so many
			{
				const string which = each == 1 ? " (all are selected)" : " (every second one is selected)";
				ISelection * sel = WED_GetSelect(doc.d);
				world = WED_GetWorld(doc.d);
				world->StartOperation("Select");
				sel->Clear();
				for (int n = 0; n < count; n += each) sel->Insert(dynamic_cast<ISelectable *>(archive->Fetch(objects[n])));
				timed("select" + which, each == 1 ? 2.9 : 10, [&] { changed(wed_Change_Selection); });
				QCOMPARE(marked(), count / each);
				timed("search, many are found" + which, each == 1 ? 4.2 : 6.9, [&] { search->setText("7"); });
				QVERIFY(marked() > count / each / 5 && marked() < count / each);
				timed("search ends" + which, each == 1 ? 6.2 : 12.3, [&] { search->clear(); });
				QCOMPARE(marked(), count / each);
				qsizetype can = 0;
				timed("a drag starts" + which, each == 1 ? 3.9 : 8, [&] { for (const QModelIndex& i : list->selectionModel()->selectedIndexes()) can += i.flags().testFlag(Qt::ItemIsDragEnabled); });
				QCOMPARE(can, qsizetype(count) / each * WED_HierarchyModel::ColumnCount);
				world->AbortOperation();
			}
			timed("select none", 1.9, [&] { changed(wed_Change_Selection); });
			QCOMPARE(marked(), 0);
			timed("search, many are found", 3.4, [&] { search->setText("1"); });
			QVERIFY(rows() > count / 3 && rows() < count);
			timed("search, few are found", 3.1, [&] { search->setText("777"); });
			QVERIFY(rows() > 0 && rows() < count / 100);
			timed("search, none is found", 2.7, [&] { search->setText("777q"); });
			QCOMPARE(rows(), 0);
			timed("search ends", 3, [&] { search->clear(); });
			QCOMPARE(rows(), count + groups);

			const vector<int> folders = model->GetFolders();
			doc.d->WriteIntSetPref("PropertyPane0/Closed", set<int>(folders.begin(), folders.end()));
			timed("all folders close", 0.5, [&] { panel.FromPrefs(doc.d); });
			QCOMPARE(rows(), groups);
			timed("search, all are found, in closed folders", 3.8, [&] { search->setText("o"); });
			QCOMPARE(rows(), count + groups);
			timed("search ends, all folders close", 1.3, [&] { search->clear(); });
			QCOMPARE(rows(), groups);
			doc.d->WriteIntSetPref("PropertyPane0/Closed", set<int>());
			timed("all folders open", 2.4, [&] { panel.FromPrefs(doc.d); });
			QCOMPARE(rows(), count + groups);
		}

		QVERIFY2(timing.Slow().isEmpty(), qPrintable(timing.Slow().join(", ")));
		if (!qEnvironmentVariableIsSet("WEDQTTEST_TIMES")) return;

		// The whole window, only to look at
		Hierarchy tree(doc);
		auto look = [&](const char * what, std::function<void(void)> f)
		{
			clock.start();
			f();
			QCoreApplication::processEvents();
			fprintf(stderr, "TIME   : %6lld ms in the whole window: %s, %d groups\n", (long long) clock.elapsed(), what, groups);
		};
		look("first repaint", [&] { doc.w->Refresh(); });
		look("click", [&] { tree.Click("Object 5"); });
		QVERIFY(tree.IsOnly("Object 5"));
		look("another click", [&] { tree.Click("Object 7"); });
		look("Shift+End, all rows below it", [&] { doc.Key(Qt::Key_End, Qt::ShiftModifier); });
		QVERIFY(tree.Selected().size() > size_t(count - 10));
		look("Select All", [&] { doc.w->HandleCommand(gui_SelectAll); });
		QCOMPARE(int(tree.Selected().size()), groups);
		look("letter in the search", [&] { tree.search->setText("7"); });
		look("search ends", [&] { tree.search->clear(); });
		look("undo of the four selections", [&] { for (int n = 0; n < 4; ++n) doc.w->HandleCommand(gui_Undo); });
		look("undo of all", [&] { doc.w->HandleCommand(gui_Undo); });
		QCOMPARE(tree.Rows(), QStringList());
	}

	void RunningWEDTests::missingObjectIsLookedForOnce()						// not for each object that uses it, at each redraw. For 50000 a redraw took 10 s.
	{
#if LIN
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/gone.obj gone.obj\n" } });
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Make");
		for (int n = 0; n < 500; ++n)
		{
			WED_ObjPlacement * o = WED_ObjPlacement::CreateTyped(doc.d->GetArchive());
			o->SetResource("lib/test/gone.obj");
			o->SetParent(world, n);
		}
		world->CommitCommand();
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-0.0001, -0.0001, 0.0001, 0.0001);
		FolderReads reads(lib.dir.path());
		QVERIFY2(reads.error.isEmpty(), reads.error);
		QElapsedTimer clock;
		clock.start();
		for (int n = 0; n < 5; ++n)
		{
			doc.w->Refresh();
			doc.w->UpdateNow();
		}
		const int looks = reads.Count(), most = 10 + 2 * int(clock.elapsed() / 1000);		// some at first, then once a second as .obj and as .agp
		QVERIFY2(looks > 0 && looks <= most, qPrintable(QString("%1, not %2").arg(looks).arg(most)));
#else
		QSKIP("Only Linux tells how often a folder is read");
#endif
	}

	void RunningWEDTests::bigTreeDrag()										// thousands of taxiways can be dragged without waiting
	{
		const int count = 10000, points = 20;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddShed(doc), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Outside", "") + "]").c_str()), string());
		Hierarchy tree(doc);
		WED_Archive * archive = doc.d->GetArchive();
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		ISelection * sel = WED_GetSelect(doc.d);
		apt->StartCommand("Make");
		sel->Clear();
		for (int t = 0; t < count; ++t)
		{
			WED_Taxiway * taxi = WED_Taxiway::CreateTyped(archive);
			WED_AirportChain * chain = WED_AirportChain::CreateTyped(archive);
			taxi->SetName("Big " + to_string(t));
			taxi->SetParent(apt, apt->CountChildren());
			chain->SetParent(taxi, 0);
			for (int n = 0; n < points; ++n)
			{
				WED_AirportNode * node = WED_AirportNode::CreateTyped(archive);
				node->SetLocation(gis_Geo, Point2(-71.0 + 0.0001 * cos(n * 2 * M_PI / points), 42.01 + 0.0001 * sin(n * 2 * M_PI / points)));
				node->SetParent(chain, n);
			}
			chain->SetClosed(true);
			sel->Insert(taxi);
		}
		apt->CommitCommand();
		QCOMPARE(int(tree.Marked().size()), count);
		tree.list->scrollToTop();

		auto time = [&](const char * what, std::function<void(void)> f)
		{
			qint64 best = 0;
			for (int round = 0; round < 3; ++round)			// it can be the machine
			{
				QElapsedTimer clock;
				clock.start();
				f();
				const qint64 ms = clock.elapsed();
				fprintf(stderr, "TIME   : %6lld ms: %s\n", (long long) ms, what);
				best = round ? min(best, ms) : ms;
			}
			return best;
		};
		// Only for a move over a folder where the mouse was before. The first one over each, and what Qt does at each move, take longer: they are only printed.
		const int limit = qEnvironmentVariableIsSet("CI") ? 40 : 20;
		time("Qt looks whether something is dropped on itself, at each move", [&] { (void) tree.list->selectionModel()->selectedIndexes().contains(tree.Row("Hangar")); });
		FakeDrag drag(tree);
		int n = 0;
		time("first move over a folder", [&] { ++n; (void) tree.model->can_drop(-1, n == 1 ? apt->GetID() : n == 2 ? doc.Find("Outside")->GetID() : tree.model->GetID(QModelIndex())); });
		const qint64 again = time("next move", [&] { drag.Move(InRow(tree, "Hangar", 0.1)); });
		QVERIFY(drag.Move(InRow(tree, "Hangar", 0.1)));
		QVERIFY(!drag.Move(InRow(tree, "Outside", 0.5)));
		QVERIFY2(again <= limit, qPrintable(QString::number(again)));

		// The answer isn't kept for longer than it is true
		doc.Select("Shed");
		QVERIFY(drag.Move(InRow(tree, "Outside", 0.5)));
	}

	void RunningWEDTests::hiddenTreeGetsNoKeys()								// Delete there would remove what nobody can see
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.CoverLibrary();
		tree.Click("Hangar");
		QTRY_VERIFY(tree.list->hasFocus());
		XWinQtImpl * im = ImplOf(doc.w);
		QTabBar * tabs = nullptr;
		for (QTabBar * bar : im->findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
			if (bar->isVisible() && bar->count() == 2) tabs = bar;
		QVERIFY(tabs);
		QCOMPARE(tabs->tabText(0), QString("Library"));
		Library::Click(tabs, tabs->tabRect(0).center());
		QTRY_VERIFY(!tree.list->isVisible());
		QTreeView * lib = im->findChild<QDockWidget *>("library")->findChild<QTreeView *>();
		QVERIFY(lib->hasFocus());
		const string before = doc.Content();
		QCOMPARE(NewSteps(doc, [&]
		{
			doc.Key(Qt::Key_Delete);
			doc.Type("xt");
			for (Qt::Key key : { Qt::Key_Tab, Qt::Key_Backtab })
				for (int n = 0; n < 12; ++n)
				{
					doc.Key(key, key == Qt::Key_Tab ? Qt::NoModifier : Qt::ShiftModifier);
					QWidget * now = im->focusWidget();
					QVERIFY2(now && !tree.dock->isAncestorOf(now), now ? now->metaObject()->className() : "nowhere");
				}
			lib->setFocus();
			doc.Key(Qt::Key_Delete);
			doc.Type("t");
		}), QStringList());
		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::treeRenames()
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		const QStringList change("Change Name");
		auto steps = [&](std::function<void(void)> what) { return NewSteps(doc, what); };
		auto edits = [&](const char * name) { QLineEdit * e = tree.Editor(); return e && e->hasFocus() && e->text() == name && e->selectedText() == name; };

		QCOMPARE(steps([&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar")); }), QStringList("Change Selection"));
		QVERIFY(edits("Hangar"));
		QCOMPARE(steps([&] { doc.Type("Shed"); }), QStringList());
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), change);
		QVERIFY(doc.Find("Shed") && !doc.Find("Hangar") && !tree.Editor() && tree.list->hasFocus());
		QVERIFY(tree.IsOnly("Shed"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier);				// right after it
		QVERIFY(doc.Find("Hangar") && !doc.Find("Shed") && !tree.Editor());
		QCOMPARE(tree.Row("Hangar").data().toString(), QString("Hangar"));
		doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
		QVERIFY(doc.Find("Shed"));

		tree.Edit("Shed");
		QVERIFY(edits("Shed"));
		QCOMPARE(steps([&] { doc.Type("Hut"); doc.Key(Qt::Key_Return); }), change);
		QVERIFY(doc.Find("Hut"));
		tree.Edit("Hut");
		QCOMPARE(steps([&] { doc.Type("x"); doc.Key(Qt::Key_Escape); }), QStringList());
		QVERIFY(doc.Find("Hut") && !tree.Editor());
		tree.Edit("Hut");
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), QStringList());
		QVERIFY(!tree.Editor());
		tree.Edit("Hut");
		doc.Type("xy");
		doc.Key(Qt::Key_Z, Qt::ControlModifier);				// that is for the text
		QVERIFY(tree.Editor() && doc.Find("Hut"));
		doc.Key(Qt::Key_Escape);

		WED_Thing * tower = doc.Find("Tower");
		tower->StartCommand("Name");
		tower->SetName("Caf\xe9");								// from an old file: no UTF-8
		tower->CommitCommand();
		tree.Edit("Caf\xe9");
		QCOMPARE(steps([&] { doc.Key(Qt::Key_Return); }), QStringList());
		QVERIFY(doc.Find("Caf\xe9") && !tree.Editor());

		// Tab goes on with the next one, and at the last there is none
		tree.Edit("Taxi");
		QCOMPARE(steps([&] { doc.Type("T1"); doc.Key(Qt::Key_Tab); }), QStringList({ "Change Name", "Change Selection" }));
		QVERIFY(doc.Find("T1") && edits("Hut"));
		QVERIFY(tree.IsOnly("Hut"));
		QCOMPARE(steps([&] { doc.Type("H1"); doc.Key(Qt::Key_Backtab, Qt::ShiftModifier); }), QStringList({ "Change Name", "Change Selection" }));
		QVERIFY(doc.Find("H1") && edits("T1"));
		doc.Key(Qt::Key_Escape);

		// After a click on an icon the keys are for the row's name too
		tree.Click("H1", 1);
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(edits("H1"));
		doc.Type("H2");
		doc.Key(Qt::Key_Backtab, Qt::ShiftModifier);
		QVERIFY(doc.Find("H2") && edits("T1"));
		doc.Key(Qt::Key_Escape);

		// What opens nothing: a slow second click, a letter, a double click on an icon
		tree.Click("T1");
		tree.Click("T1");
		QTest::qWait(QApplication::doubleClickInterval() + 50);
		QVERIFY(!tree.Editor());
		doc.Type("h");
		QVERIFY(!tree.Editor());
		QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("H2", 1));
		QVERIFY(!tree.Editor());

		// With a shaky hand it still edits, and draws no selection
		tree.Click("T1");
		QCOMPARE(steps([&]
		{
			const QPoint from = tree.At("T1");
			Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonDblClick, from, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			DragTo(tree.list, ImplOf(doc.w), from, tree.At("H2"), Qt::NoModifier);
			Send(tree.list, ImplOf(doc.w), QEvent::MouseButtonRelease, tree.At("H2"), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
		}), QStringList());
		QVERIFY(edits("T1") && tree.IsOnly("T1"));

		QStringList made = steps([&] { doc.Type("T2"); ClickMap(doc); });
		QCOMPARE(made.value(0), change[0]);
		QCOMPARE(made.count(change[0]), 1);
		QVERIFY(doc.Find("T2") && !tree.Editor() && ImplOf(doc.w)->content->hasFocus());
		tree.CoverLibrary();
		tree.Edit("T2");
		QCOMPARE(steps([&] { doc.Type("T3"); ClickTab(ImplOf(doc.w)->findChild<QDockWidget *>("library")); }), change);
		QVERIFY(doc.Find("T3"));
		QTRY_VERIFY(!tree.list->isVisible());
		QVERIFY(!tree.Editor());
	}

	void RunningWEDTests::editorSurvivesTheMouse()							// a command would end the edit, so WED sends none when it moves
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Taxi");
		doc.Type("Lane");
		struct Watch : public GUI_Commander_Notifiable {
			void	PreCommandNotification(GUI_Commander *, int command) override { all.insert(command); }
			set<int>	all;
		} watch;
		GUI_Commander::RegisterNotifiable(&watch);
		QCOMPARE(NewSteps(doc, [&]
		{
			const QRect map = ContentRect(ImplOf(doc.w));
			for (int n = 1; n < 40; ++n) QTest::mouseMove(doc.Window(), QPoint(map.left() + map.width() * n / 40, map.center().y()));
		}), QStringList());
		GUI_Commander::UnregisterNotifiable(&watch);
		QVERIFY(watch.all.empty());
		QVERIFY(tree.Editor() && tree.Editor()->hasFocus() && doc.Find("Taxi"));
		doc.Type("s");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Lanes"));
	}

	void RunningWEDTests::typedNameIsKept_data()
	{
		QTest::addColumn<bool>("saved_before");
		QTest::addColumn<QString>("then");						// what becomes of the document
		QTest::newRow("Ctrl+S")					<< false << "saved";
		QTest::newRow("Ctrl+S, saved before")	<< true << "saved";
		QTest::newRow("close box")				<< false << "saved and closed";
		QTest::newRow("close box, saved before")	<< true << "saved and closed";
		QTest::newRow("quit")					<< true << "saved and closed";
		QTest::newRow("close box, cancelled")	<< true << "";
		QTest::newRow("close box, discarded")	<< true << "closed";
#if !IBM
		QTest::newRow("close box, can't save")	<< true << "";
#endif
		for (const char * what : { "Duplicate", "strip", "library strip", "library", "search", "panel's X", "Restore Frames", "problems", "metadata", "upload", "import apt.dat", "import from the Gateway" }) QTest::newRow(what) << false << "";
		if (QTest::currentTestFunction() != QByteArray("typedNameIsKept")) return;		// ticksAreKept has the signs in the table
		QTest::newRow("sign, Save")				<< false << "saved";
		QTest::newRow("sign, close box")		<< true << "saved and closed";
		QTest::newRow("sign, quit")				<< true << "saved and closed";
		for (const char * what : { "sign, Duplicate", "sign, panel's X" }) QTest::newRow(what) << false << "";
	}
	void RunningWEDTests::typedNameIsKept()		{ TypedIsKept(false); }
	void RunningWEDTests::typedValueIsKept_data()
	{
		typedNameIsKept_data();
		for (const char * what : { "map", "tree", "mode", "tab in front", "floating, Ctrl+S", "floating, map" }) QTest::newRow(what) << false << (QString(what).endsWith("Ctrl+S") ? "saved" : "");
		QTest::newRow("close box, illegal name") << true << "saved and closed";		// of a runway: that asks, and then comes the question about saving
	}
	void RunningWEDTests::typedValueIsKept()		{ TypedIsKept(true); }
	void	RunningWEDTests::TypedIsKept(bool table)							// without Return
	{
		QFETCH(bool, saved_before);
		QFETCH(QString, then);
		QString what = QTest::currentDataTag();
		auto unit = qScopeGuard([before = gIsFeet] { gIsFeet = before; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		if (table) WithRunways(doc);
		if (QTest::currentTestFailed()) return;
		const bool sign = what.startsWith("sign, ");			// in the tree
		if (sign)
		{
			NEED_POPUPS();
			what.remove("sign, ");
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		}
		XWinQtImpl * im = ImplOf(doc.w);
		string name = table ? "09/27" : sign ? "{@Y}C" : "Taxi", prop = table && !what.endsWith("illegal name") ? "Width" : "Name";
		QTemporaryDir dir;
		QPointer<QDialog> problems;
		if (what == "problems")
		{
			problems = ShowProblems(doc);
			QVERIFY(problems);
			Front(doc);
		}
		if (what == "import apt.dat") sFilesAnswer << AptFile(dir);
		if (what == "metadata" || what == "upload" || what == "import from the Gateway")
		{
#if HAS_GATEWAY
			prop = "Name";									// an airport has no width
			SELECT_AIRPORT(doc, "XTST");
			WED_Thing * apt = WED_GetCurrentAirport(doc.d);
			name = "Airfield";								// more than one thing has the name from before
			apt->StartCommand("Name");
			apt->SetName(name);
			apt->CommitCommand();
#else
			return;
#endif
		}
		Hierarchy tree(doc);
		if (what == "library strip" && !table) tree.CoverLibrary();
		const string file = doc.File();
		optional<Properties> p;
		const EditorsIn<QTreeView> in = { tree.list };
		KeepPopup keep;
		if (sign)
		{
			tree.Click(name);
			doc.d->Save();
			QVERIFY(in.Pops([&] { doc.Key(APL ? Qt::Key_Return : Qt::Key_F2); }));
		}
		else if (table)
		{
			doc.Select(name);
			p.emplace(doc);
			if (what == "tab in front")
			{
				CoverWithLibrary(*p);
				ToFront(p->dock);
			}
			if (what.startsWith("floating, "))
			{
				p->dock->setFloating(true);
				QTRY_VERIFY(p->dock->isFloating() && p->dock->windowHandle() && p->dock->windowHandle()->isExposed());
				p->dock->resize(400, 400);
				QTest::qWait(300);
				p->dock->activateWindow();
				QTRY_COMPARE(QApplication::activeWindow(), p->dock.data());
			}
			p->Edit(name.c_str(), prop);
		}
		else tree.Edit(name);
		if (QTest::currentTestFailed()) return;
		QWindow * window = table ? p->Window() : doc.Window();
		QDockWidget * dock = table ? p->dock.data() : tree.dock;
		auto editor = [&] { return table ? p->Field() : tree.Editor(); };
		if (saved_before && !sign)
		{
			doc.Key(Qt::Key_Escape);
			doc.d->Save();									// with the row that is selected now
			doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		}
		const string typed = prop == "Width" ? "33" : sign ? "{@Y}C7" : "Typed", in_xml = prop == "Width" ? "width=\"33." : "\"" + typed + "\"";
		std::function<int(WED_Thing *)> count = [&](WED_Thing * in)		// things with what was typed
		{
			WED_PropertyCell cell;
			int n = WED_ReadProperty(in, prop, cell) && (prop == "Width" ? cell.val.double_val == 33.0 : cell.val.string_val == typed);
			for (int k = 0; k < in->CountChildren(); ++k) n += count(in->GetNthChild(k));
			return n;
		};
		if (sign)
		{
			in.TypeSign("7");
			QVERIFY(in.Sign() && in.Sign()->GetCode() == typed && !count(doc.d->GetRoot()));
			keep.Stop();
		}
		else
		{
			QVERIFY(editor());
			for (char c : typed) QTest::keyClick(window, c);
			QVERIFY(editor() && editor()->text().toStdString() == typed && !count(doc.d->GetRoot()));
		}
		if (saved_before) QVERIFY(!doc.d->IsDirty());
		if (what.startsWith("floating, ")) what.remove("floating, ");
		if (what.endsWith("illegal name")) sAnswers = { 1 };

		const QString step = QString::fromStdString("Change " + prop);
		QStringList made;
		auto does = [&](std::function<void(void)> f) { made = then.contains("closed") ? (f(), QStringList(step)) : NewSteps(doc, f); };
		if (what == "map")					does([&] { if (window != doc.Window()) Front(doc); ClickMap(doc); });		// from a floating panel: a system activates the window first
		if (what == "tree")					does([&] { tree.Click("Tower"); });
		if (what == "mode")					does([&] { doc.w->DispatchHandleCommand(wed_MapPavement); });
		if (what == "tab in front")			does([&] { ClickTab(im->findChild<QDockWidget *>("library")); });
		if (what == "Save")					does([&] { doc.w->HandleCommand(gui_Save); });			// a popup keeps Ctrl+S
		if (what.startsWith("Ctrl+S"))		does([&] { QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier); });
		if (what.startsWith("close box"))
		{
			sSaveAnswers = { what.endsWith("cancelled") ? close_Cancel : what.endsWith("discarded") ? close_Discard : close_Save };
#if !IBM
			std::optional<FailingDisk> failing;
			if (what.endsWith("can't save")) failing.emplace("full in the middle", QStringList());
#endif
			if (what.endsWith("can't save"))
			{
				vector<string> before, after;					// no event loop here
				doc.d->GetUndoMgr()->GetUndoNames(before);
				doc.d->TryClose();
				doc.d->GetUndoMgr()->GetUndoNames(after);
				QCOMPARE(after.size(), before.size() + 1);
				made << QString::fromStdString(after[0]);
			}
			else does([&] { CloseBox(doc.w); });
		}
		if (what == "quit")
		{
			sSaveAnswers = { close_Save };
			does([&] { QVERIFY(WED_Document::TryCloseAll()); });
		}
		if (what == "Duplicate" && sign)	does([&] { doc.w->HandleCommand(gui_Duplicate); });
		else if (what == "Duplicate")		does([&] { doc.Key(Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier); });
		if (what == "strip")				does([&] { QToolButton * b = StripButtonOf(dock); Library::Click(b, b->rect().center()); });
		if (what == "library strip")		does([&] { QToolButton * b = StripButtonOf(im->findChild<QDockWidget *>("library")); Library::Click(b, b->rect().center()); });
		if (what == "library")				does([&] { Library lib(doc); Library::Click(lib.list->viewport(), QPoint(50, 5)); });
		if (what == "search")				does([&] { Library::Click(tree.search, tree.search->rect().center()); });
		if (what == "panel's X")			does([&] { dock->close(); });
		if (what == "Restore Frames")		does([&] { doc.w->DispatchHandleCommand(wed_RestorePanes); });
		if (what == "problems")				does([&] { problems->activateWindow(); QVERIFY(QTest::qWaitForWindowFocused(problems)); ClickProblem(problems, "Two are wrong"); });
		// These only open their dialog here
		if (what == "metadata")				does([&] { gApplication->MenuPicked(doc.w, wed_UpdateMetadata); });
		if (what == "upload")				does([&] { gApplication->MenuPicked(doc.w, wed_ExportToGateway); });
		if (what == "import apt.dat")		does([&] { gApplication->MenuPicked(doc.w, wed_ImportApt); });
		if (what == "import from the Gateway")	does([&] { gApplication->MenuPicked(doc.w, wed_ImportGateway); });
		if (QTest::currentTestFailed()) return;

		QCOMPARE(made.value(0), step);
		QCOMPARE(made.count(step), 1);
		QCOMPARE(sQuestions.size(), int(what.endsWith("illegal name")));
		QCOMPARE(sSavePrompts, what.startsWith("close box") || what == "quit" ? 1 : 0);
		if (then.contains("closed"))	QTRY_VERIFY(!doc.IsOpen());
		else
		{
			QCOMPARE(count(doc.d->GetRoot()), what == "Duplicate" ? 2 : 1);
			QVERIFY(!editor());
			if (sign) QTRY_VERIFY(!in.List() && !WED_GetCellEditor(tree.list));
		}
		const bool in_file = ReadFile(file).find(in_xml) != string::npos;
		if (then.contains("saved")) QVERIFY(in_file && (then.contains("closed") || !doc.d->IsDirty()));
		if (what.endsWith("discarded")) QVERIFY(!in_file);
		if (what == "problems") QCOMPARE(Selected(doc), string("Hangar Tower"));
	}

	void RunningWEDTests::ticksAreKept_data()
	{
		QTest::addColumn<bool>("sign");
		for (bool sign : { false, true })
			for (const char * what : { "Save", "Duplicate", "Undo", "strip", "X", "tab in front", "close box", "quit", "other window" }) QTest::addRow("%s, %s", sign ? "sign" : "set", what) << sign;
	}
	void RunningWEDTests::ticksAreKept()										// of an open popup, as what is typed. The popup isn't in the panel, so what hides or ends that doesn't end it by itself.
	{
		QFETCH(bool, sign);
		const QByteArray what = QByteArray(QTest::currentDataTag()).mid(sign ? 6 : 5);
		NEED_POPUPS();
		Doc other = NewDoc(), doc;
		WithSets(doc);
		if (QTest::currentTestFailed()) return;
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		const char * thing = sign ? "{@L}A" : "Zone";
		const string prop = sign ? "Name" : "Exclusions", file = doc.File();
		const int id = doc.Find(thing)->GetID();
		doc.Select("Tower");
		doc.Select(thing);
		Front(doc);
		Properties p(doc);
		if (what == "tab in front")
		{
			CoverWithLibrary(p);
			ToFront(p.dock);
		}
		QTRY_VERIFY(p.IsRight());
		doc.d->Save();
		const QByteArray before = JsonOf(doc.Find(thing));
		KeepPopup keep;
		QVERIFY(p.Pops([&] { p.Click(thing, prop); }));
		if (sign)	p.TypeSign("5");
		else		p.Tick("Beaches");
		QVERIFY(p.List() && JsonOf(doc.Find(thing)) == before);
		string name;
		int check = 0;
		QVERIFY(doc.w->DispatchCanHandleCommand(gui_Save, name, check));
		keep.Stop();
		const bool closes = what == "close box" || what == "quit";
		const QStringList change(QString::fromStdString("Change " + prop));
		if (closes) sSaveAnswers = { close_Save };
		auto does = [&]
		{
			if (what == "Save")				doc.w->HandleCommand(gui_Save);
			if (what == "Duplicate")		doc.w->HandleCommand(gui_Duplicate);
			if (what == "Undo")				doc.w->HandleCommand(gui_Undo);
			if (what == "strip")			StripButtonOf(p.dock)->click();
			if (what == "X")				p.dock->close();
			if (what == "tab in front")		ImplOf(doc.w)->findChild<QDockWidget *>("library")->raise();
			if (what == "close box")		CloseBox(doc.w);
			if (what == "quit")				QVERIFY(WED_Document::TryCloseAll());
			if (what == "other window")		{ KeyboardTo(nullptr); KeyboardTo(other.Window()); }		// on X11 none can become active below a popup
		};
		if (closes)
		{
			does();
			QTRY_VERIFY(!doc.IsOpen());
			QCOMPARE(sSavePrompts, 1);
			const string xml = ReadFile(file);
			QVERIFY(xml.find(sign ? "A5" : "Beaches") != string::npos);
			return;
		}
		const QStringList steps = NewSteps(doc, does);
		if (what == "Duplicate")	QVERIFY(steps.size() == 2 && steps[0] == change[0]);
		else						QCOMPARE(steps, what == "Undo" ? QStringList() : change);
		if (what == "Undo")			QCOMPARE(Selected(doc), string("Tower"));		// not the ticks, saved and undone
		if (what == "Save")			QVERIFY(!doc.d->IsDirty() && ReadFile(file).find(sign ? "A5" : "Beaches") != string::npos);
		QTRY_VERIFY(!p.List() && !WED_GetCellEditor(p.table));
		WED_Thing * t = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id));
		QCOMPARE(JsonOf(t) == before, what == "Undo");
		if (what == "Duplicate")
		{
			WED_Thing * copy = SAFE_CAST(WED_Thing, WED_GetSelect(doc.d)->GetNthSelection(0));
			const WED_PropertyCell mine = CellOf(t, prop.c_str()), its = CellOf(copy, prop.c_str());
			QVERIFY(copy != t && mine.val.set_val == its.val.set_val && mine.val.string_val == its.val.string_val);
		}
		QVERIFY(!XWin::IsBusy());
	}

	void RunningWEDTests::shortcutUnderPopup_data()
	{
		QTest::addColumn<QString>("editor");
		QTest::addColumn<bool>("undo");
		QTest::addColumn<bool>("to_window");					// as the Mac sends keys, and a Wayland compositor may
		for (const char * e : { "list", "set", "sign" })
			for (bool undo : { false, true })
				for (bool to_window : { false, true }) QTest::addRow("%s, %s%s", e, undo ? "Ctrl+Z" : "Ctrl+S", to_window ? ", to the window" : "") << e << undo << to_window;
	}
	void RunningWEDTests::shortcutUnderPopup()								// Either it does what it does with an open field, or nothing
	{
		QFETCH(QString, editor);
		QFETCH(bool, undo);
		QFETCH(bool, to_window);
		NEED_POPUPS();
		Doc doc;
		WithSets(doc);
		if (QTest::currentTestFailed()) return;
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		const char * thing = editor == "list" ? "Taxi" : editor == "set" ? "Zone" : "{@L}A";
		const string prop = editor == "list" ? "Surface" : editor == "set" ? "Exclusions" : "Name";
		doc.Select("Tower");
		doc.Select(thing);
		Front(doc);
		Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		doc.d->Save();
		const QByteArray before = JsonOf(doc.Find(thing));
		const int id = doc.Find(thing)->GetID();
		KeepPopup keep;
		auto open = [&] { p.Click(thing, prop); };
		if (editor == "list")
		{
			QVERIFY(p.Lists(open));
			p.Box()->view()->setCurrentIndex(p.Box()->model()->index(3, 0));		// marked, but not chosen
		}
		else QVERIFY(p.Pops(open));
		if (editor == "set")	p.Tick("Beaches");
		if (editor == "sign")	p.TypeSign("5");
		QVERIFY(p.List());
		const QStringList steps = NewSteps(doc, [&]
		{
			const int key = undo ? Qt::Key_Z : Qt::Key_S;
			QWindow * to = to_window ? p.Window() : p.List()->windowHandle();
			qt_handleKeyEvent(to, QEvent::KeyPress, key, Qt::ControlModifier, undo ? "\x1a" : "\x13");
			qt_handleKeyEvent(p.Window(), QEvent::KeyRelease, key, Qt::ControlModifier);
		});
		const bool came = !WED_GetCellEditor(p.table);
		qInfo("%s: the command %s", qPrintable(QGuiApplication::platformName()), came ? "comes" : "doesn't come");
		WED_Thing * t = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id));
		if (!came || undo || editor == "list") QVERIFY(JsonOf(t) == before);
		else
		{
			QCOMPARE(steps, QStringList(QString::fromStdString("Change " + prop)));
			QVERIFY(JsonOf(t) != before && !doc.d->IsDirty());
		}
		if (came && undo)
		{
			QCOMPARE(Selected(doc), string("Tower"));
			QVERIFY(doc.d->GetUndoMgr()->HasRedo());
		}
		if (!came)
		{
			QVERIFY(steps.isEmpty() && Selected(doc) != "Tower" && !doc.d->IsDirty());
			keep.Stop();
			doc.w->HandleCommand(gui_Undo);
		}
		QTRY_VERIFY(!p.List());
		QVERIFY(!XWin::IsBusy());
	}

	void RunningWEDTests::nameIsKeptWhenRowsChange_data()
	{
		QTest::addColumn<QString>("edits");
		for (const char * how : { "new", "gone", "it goes", "in a gesture", "in a gesture that is kept", "in a gesture, after Escape" }) QTest::newRow(how) << "Hangar";
		QTest::newRow("new, and the name is refused") << "09/27";
	}
	void RunningWEDTests::nameIsKeptWhenRowsChange()							// by something that is no command of the window and takes no focus, as the MCP server does it
	{
		QFETCH(QString, edits);
		const QByteArray how = QTest::currentDataTag(), name = edits.toLatin1();
		Doc doc = NewDoc();
		WithRunways(doc);
		if (QTest::currentTestFailed()) return;
		Hierarchy tree(doc);
		tree.Edit(name.constData());
		doc.Type("Typed");
		WED_Archive * archive = doc.d->GetArchive();
		sAnswers = { 0 };
		const QStringList steps = NewSteps(doc, [&]
		{
			archive->StartCommand("Other");
			if (how.contains("go"))
			{
				WED_Thing * t = doc.Find(how == "gone" ? "Tower" : "Hangar");
				WED_GetSelect(doc.d)->Clear();
				t->SetParent(nullptr, 0);
				t->Delete();
			}
			else
			{
				WED_Group * group = WED_Group::CreateTyped(archive);
				group->SetName("New");
				group->SetParent(WED_GetWorld(doc.d), 0);
			}
			archive->CommitCommand();
			if (!how.startsWith("in a gesture")) return;
			archive->StartCommand("Gesture");					// before the tree has saved the name
			QTest::qWait(50);
			QVERIFY(tree.Editor() && archive->IsCommandOpen());
			if (how.endsWith("kept"))
			{
				doc.Find("Tower")->SetName("Tower 2");			// makes no rows
				archive->CommitCommand();
			}
			else
			{
				if (how.contains("Escape")) doc.Key(Qt::Key_Escape);
				archive->AbortCommand();
				QVERIFY(!tree.Rows().contains("New"));			// not in the message: that of Undo comes while things are half restored
			}
			QTRY_VERIFY(!tree.Editor() && (how.contains("go") || tree.Rows().contains("New")));
		});
		const bool kept = how != "it goes" && !how.contains("refused") && !how.contains("Escape");
		QStringList want("Other");
		if (how.endsWith("kept"))	want << "Gesture";
		if (kept)					want << "Change Name";
		QCOMPARE(steps, want);
		QVERIFY(!tree.Editor());
		QCOMPARE(doc.Find("Typed") != nullptr, kept);
		QCOMPARE(tree.Rows().contains(how.endsWith("kept") ? "Tower 2" : "Tower"), how != "gone");
		QCOMPARE(tree.Rows().contains("New"), !how.contains("go"));
		QCOMPARE(tree.Rows().contains("Typed"), kept);
		QCOMPARE(QApplication::focusWidget(), tree.list);
	}

	void RunningWEDTests::redoUnderEditor_data()
	{
		QTest::addColumn<bool>("table");
		QTest::newRow("tree") << false;
		QTest::newRow("table") << true;
	}
	void RunningWEDTests::redoUnderEditor()									// saving what is typed would empty the redo list
	{
		QFETCH(bool, table);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		Properties p(doc);
		auto editor = [&] { return table ? p.Field() : tree.Editor(); };
		if (table)	EditName(doc, "Hangar");
		else		tree.Edit("Hangar");
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		doc.w->DispatchHandleCommand(gui_Undo);
		QVERIFY(doc.Find("Hangar"));
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(editor() && editor()->text() == "Hangar");
		doc.Type("Other");
		doc.w->DispatchHandleCommand(gui_Redo);
		QVERIFY(!editor());
		QTest::qWait(50);
		QVERIFY(doc.Find("Shed") && !doc.Find("Hangar") && !doc.Find("Other"));
	}

	void RunningWEDTests::undoUnderEditor_data()
	{
		QTest::addColumn<bool>("redo");
		QTest::newRow("undo") << false;
		QTest::newRow("redo") << true;
	}
	void RunningWEDTests::undoUnderEditor()									// takes away what is being renamed
	{
		QFETCH(bool, redo);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (redo)
		{
			doc.Select("Tower");
			doc.w->HandleCommand(gui_Clear);
			doc.w->HandleCommand(gui_Undo);
		}
		tree.list->selectionModel()->setCurrentIndex(tree.Row("Tower"), QItemSelectionModel::NoUpdate);
		tree.list->edit(tree.Row("Tower"));
		QVERIFY(tree.Editor() && doc.Find("Tower"));
		doc.Type("Typed");
		if (redo) doc.d->GetUndoMgr()->Redo(); else while (doc.Find("Tower")) doc.d->GetUndoMgr()->Undo();		// not as commands, which would end the edit
		QVERIFY(!tree.Editor());
		QTest::qWait(50);
		QVERIFY(!doc.Find("Tower") && !doc.Find("Typed"));
		QVERIFY(tree.list->hasFocus());							// not whatever comes after the editor
		if (redo) doc.d->GetUndoMgr()->Undo(); else doc.d->GetUndoMgr()->Redo();
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Taxi"); }), QStringList("Change Selection"));
		QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.At("Hangar"));
		QVERIFY(tree.Editor());
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Shed"));
	}

	void RunningWEDTests::undoDropsTypedValue_data()		{ undoUnderEditor_data(); }
	void RunningWEDTests::undoDropsTypedValue()								// as undoUnderEditor, but by the command: what is typed in the table is dropped
	{
		QFETCH(bool, redo);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Group", "props": {"hierarchy.name": "New"}}])"), string());
		if (redo)
		{
			doc.Select("New");
			doc.w->HandleCommand(gui_Clear);
			doc.w->HandleCommand(gui_Undo);
		}
		else doc.Select("New");
		Properties p(doc);
		p.Edit("New", "Name");
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		for (int n = 0; n < (redo ? 1 : 2); ++n) QCOMPARE(doc.w->HandleCommand(redo ? gui_Redo : gui_Undo), 1);		// without one it's the selection first
		QVERIFY(!p.Field());
		QTRY_VERIFY(p.IsRight());
		QTest::qWait(50);
		QVERIFY(!doc.Find("New") && !doc.Find("Typed"));
		QVERIFY(redo ? doc.d->GetUndoMgr()->HasUndo() : doc.d->GetUndoMgr()->HasRedo());
		doc.w->HandleCommand(redo ? gui_Undo : gui_Redo);
		QVERIFY(doc.Find("New") && !doc.Find("Typed"));
	}

	void RunningWEDTests::selectionUnderEditor()								// something else selects, without a command of the window
	{
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		WED_Thing * taxi = doc.Find("Taxi");
		QCOMPARE(NewSteps(doc, [&]
		{
			taxi->StartOperation("Select");
			WED_GetSelect(doc.d)->Select(taxi);
			taxi->CommitOperation();
		}), QStringList("Select"));
		QVERIFY(tree.Editor() && tree.Editor()->hasFocus() && tree.IsOnly("Taxi"));
		QCOMPARE(tree.list->currentIndex().data().toString(), QString("Hangar"));
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_S, Qt::ControlModifier); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Shed") && doc.Find("Taxi") && !tree.Editor() && tree.IsOnly("Taxi"));
	}

	void RunningWEDTests::closeWithEditor_data()
	{
		QTest::addColumn<bool>("typed");
		QTest::newRow("typed") << true;
		QTest::newRow("only open") << false;
	}
	void RunningWEDTests::closeWithEditor()									// another document stays as it is
	{
		QFETCH(bool, typed);
		Doc other = NewDoc();
		FILL(other);
		other.d->Save();
		const string before = other.Content();
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		QPointer<QWidget> list(tree.list);
		doc.d->Save();
		tree.list->selectionModel()->setCurrentIndex(tree.Row("Tower"), QItemSelectionModel::NoUpdate);
		tree.list->edit(tree.Row("Tower"));
		QVERIFY(tree.Editor());
		if (typed) doc.Type("Typed");
		QVERIFY(!doc.d->IsDirty());
		sSaveAnswers = { close_Discard };
		QVERIFY(doc.d->TryClose());
		QVERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
		QCOMPARE(sSavePrompts, typed ? 1 : 0);
		QVERIFY(other.Content() == before && !other.d->IsDirty());
	}

	void RunningWEDTests::quitWithTypedName()								// the first document has closed, and the second one has a typed name
	{
		Doc a = NewDoc();
		FILL(a);
		Doc b = NewDoc();
		FILL(b);
		Doc& first = a.d < b.d ? a : b, & doc = a.d < b.d ? b : a;		// the order in which they are asked
		first.d->Save();
		Front(doc);
		Hierarchy tree(doc);
		tree.Edit("Hangar");
		doc.Key(Qt::Key_Escape);
		doc.d->Save();
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		doc.Type("Shed");
		QVERIFY(tree.Editor() && !doc.d->IsDirty());
		sSaveAnswers = { close_Cancel };
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_Document::TryCloseAll()); }), QStringList("Change Name"));
		QCOMPARE(sSavePrompts, 1);
		QVERIFY(!first.IsOpen() && doc.IsOpen());
		QVERIFY(doc.Find("Shed") && doc.d->IsDirty() && !tree.Editor());
		tree.Edit("Shed");										// it goes on as before
		doc.Type("Hut");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Hut"));
	}

	void RunningWEDTests::namesNotToEdit()									// a route on a runway has the runway's name
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		RouteOnRunway(doc);
		Hierarchy tree(doc);
		const QModelIndex route = tree.model->Find(IdOf(doc, "WED_TaxiRoute"));
		QCOMPARE(route.data().toString(), QString("09/27"));
		tree.list->scrollTo(route);
		const QPoint at = tree.list->viewport()->mapTo(ImplOf(doc.w), Uncovered(tree.list, tree.list->visualRect(route)).center());
		QCOMPARE(NewSteps(doc, [&] { QTest::mouseDClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at); }), QStringList("Change Selection"));
		QVERIFY(!WED_GetCellEditor(tree.list));
		doc.Key(APL ? Qt::Key_Return : Qt::Key_F2);
		QVERIFY(!WED_GetCellEditor(tree.list));
	}

	void RunningWEDTests::treeSigns()										// their picture in place of the code, and their editor
	{
		NEED_POPUPS();
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		Hierarchy tree(doc);
		const EditorsIn<QTreeView> in = { tree.list };
		const int yellow = doc.Find("{@Y}C")->GetID(), red = doc.Find("{@R,no-entry}ILS")->GetID(), broken = doc.Find("not a sign")->GetID();
		const auto row = [&](int id) { return tree.model->Find(id); };
		const auto at = [&](int id)
		{
			tree.list->scrollTo(row(id));
			return tree.list->viewport()->mapTo(ImplOf(doc.w), Uncovered(tree.list, tree.list->visualRect(row(id))).center());
		};
		const auto stored = [&](int id) { return CellOf(dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id)), "Name").val.string_val; };
		const auto code = [&] { return in.Sign() ? in.Sign()->GetCode() : string("closed"); };
		const auto can_save = [&]
		{
			string name;
			int check = 0;
			return doc.w->DispatchCanHandleCommand(gui_Save, name, check) != 0;
		};
		const int edit = APL ? Qt::Key_Return : Qt::Key_F2;
		const QStringList none, change("Change Name"), select("Change Selection");

		// What the row shows
		const auto picture = [&](int id) { return row(id).data(Qt::DecorationRole).value<QPixmap>(); };
		QCOMPARE(picture(yellow).height(), qRound((tree.list->fontMetrics().height() - 2) * tree.list->devicePixelRatioF()));
		QVERIFY(picture(broken).isNull() && !tree.Row("Hangar").data(Qt::DecorationRole).isValid());
		QCOMPARE(row(yellow).data(Qt::ToolTipRole).toString(), QString("{@Y}C"));
		for (int id : { yellow, broken }) QCOMPARE(tree.list->sizeHintForIndex(row(id)).height(), tree.list->sizeHintForIndex(tree.Row("Hangar")).height());
		for (int n = 0; n < 2; ++n)							// dot for dot, also in the marked row, and nothing else
		{
			const int marked = n % 2 ? yellow : red;
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at(marked));
			QVERIFY(tree.list->hasFocus());
			ArrowsAndCells style;
			tree.list->setStyle(&style);
			const QPixmap cell = tree.list->viewport()->grab(tree.list->visualRect(row(yellow)));
			tree.list->viewport()->grab();
			tree.list->setStyle(nullptr);
			const QString wrong = NotInCell(cell, picture(yellow));
			if (tree.list->devicePixelRatioF() == qRound(tree.list->devicePixelRatioF())) QVERIFY2(wrong.isEmpty() || (IBM && n), qPrintable(QString("%1: %2").arg(n).arg(wrong)));		// the frame of Windows 10 goes through it
			QMap<int, QString> texts;
			for (const QStyleOptionViewItem& c : style.cells) if (c.index.column() == WED_HierarchyModel::NameColumn) texts[tree.model->GetID(c.index)] = c.text;
			QVERIFY(texts.contains(yellow) && texts.contains(red));
			QCOMPARE(texts[yellow] + texts[red], QString());
			QCOMPARE(texts[broken], QString("not a sign"));
		}

		// One finds it by its code
		tree.search->setText("ils");
		QVERIFY(row(red).isValid() && !row(yellow).isValid());
		tree.search->clear();
		tree.Click("Hangar");
		doc.Type("{@R");
		QCOMPARE(tree.model->GetID(tree.list->currentIndex()), red);

		// A double click. The release that belongs to it goes to the popup.
		tree.Click("Hangar");
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(in.Pops([&] { in.DoubleClick(at(yellow)); })); }), select);
		QVERIFY(in.Sign());
		QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(in.Sign()));
		QCOMPARE(in.Popup()->geometry(), tree.list->visualRect(row(yellow)));
		QVERIFY(!tree.Editor());
		doc.d->Save();
		QVERIFY(!can_save());
		QCOMPARE(NewSteps(doc, [&]
		{
			in.TypeSign("a");
			QCOMPARE(code(), string("{@Y}CA"));
			QVERIFY(can_save());
			QCOMPARE(stored(yellow), string("{@Y}C"));
			in.ListKey(Qt::Key_Return);
			QVERIFY(in.IsClosed());
		}), change);
		QCOMPARE(stored(yellow), string("{@Y}CA"));
		QVERIFY(in.HasFocus());
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Down); }), select);

		// The key. Escape drops, and one that is only looked at makes no step. Ctrl means nothing here.
		const auto open = [&](int id)
		{
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at(id));
			return in.Pops([&] { doc.Key(edit); });
		};
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at(yellow));
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			in.TypeSign("b");
			in.ListKey(Qt::Key_Escape);
			QVERIFY(in.IsClosed());
			QVERIFY(open(yellow));
			in.ListKey(Qt::Key_Return);
			QVERIFY(in.IsClosed());
		}), none);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			in.TypeSign("b");
			in.ListKey(Qt::Key_Return, Qt::ControlModifier);
			QVERIFY(in.IsClosed());
		}), change);
		QCOMPARE(stored(yellow), string("{@Y}CAB"));

		// Commands save, Undo drops, and so do a click elsewhere and another program
		QVERIFY(open(yellow));
		in.TypeSign("1");
		QCOMPARE(NewSteps(doc, [&] { doc.w->HandleCommand(gui_Save); }), change);
		QVERIFY(in.IsClosed());
		QVERIFY(stored(yellow) == "{@Y}CAB1" && !doc.d->IsDirty());
		QVERIFY(open(yellow));
		in.TypeSign("2");
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(in.IsClosed());
		QCOMPARE(stored(yellow), string("{@Y}CAB"));
		doc.w->HandleCommand(gui_Redo);
		QCOMPARE(stored(yellow), string("{@Y}CAB1"));
		QVERIFY(open(yellow));
		in.TypeSign("2");
		QCOMPARE(NewSteps(doc, [&]
		{
			// Windows also gives the click to what is there: in the left corner that opens the menu File, at the right end the menu bar is empty
			QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, QPoint(IBM ? doc.Window()->width() - 2 : 1, 1));
			QVERIFY(in.IsClosed());
		}), change);
		QCOMPARE(stored(yellow), string("{@Y}CAB12"));
		QVERIFY(open(yellow));
		in.TypeSign("3");
		QCOMPARE(NewSteps(doc, [&]
		{
			KeyboardTo(nullptr);
			QTRY_VERIFY(!in.List() && !WED_GetCellEditor(tree.list));
		}), change);
		KeyboardTo(doc.Window());
		QCOMPARE(stored(yellow), string("{@Y}CAB123"));
		Front(doc);

		// Tab saves and goes on with the next row, whatever editor that has, and back
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, at(broken));
		doc.Key(edit);
		QVERIFY(tree.Editor());
		QCOMPARE(tree.Editor()->text(), QString("not a sign"));
		QCOMPARE(NewSteps(doc, [&]
		{
			tree.Editor()->selectAll();
			doc.Type("{@Y");									// still none
			QVERIFY(can_save());
			QVERIFY(in.Pops([&] { doc.Key(Qt::Key_Backtab, Qt::ShiftModifier); }));
		}), QStringList({ "Change Name", "Change Selection" }));
		QCOMPARE(stored(broken), string("{@Y"));
		QCOMPARE(tree.model->GetID(tree.list->currentIndex()), red);
		QCOMPARE(code(), string("{@R,no-entry}ILS"));
		QCOMPARE(NewSteps(doc, [&]
		{
			in.TypeSign("4");
			QVERIFY(in.Pops([&] { in.ListKey(Qt::Key_Backtab, Qt::ShiftModifier); }));
			QCOMPARE(code(), string("{@Y}CAB123"));
			in.TypeSign("4");
			QVERIFY(in.Pops([&] { in.ListKey(Qt::Key_Tab); }));
			in.ListKey(Qt::Key_Tab);
			QTRY_VERIFY(!in.List() && tree.Editor());
			QCOMPARE(tree.Editor()->text(), QString("{@Y"));
		}), QStringList({ "Change Name", "Change Selection", "Change Name", "Change Selection", "Change Selection" }));
		QCOMPARE(stored(red), string("{no-entry,@R}ILS4"));
		QCOMPARE(stored(yellow), string("{@Y}CAB1234"));
		doc.Key(Qt::Key_Escape);

		// New rows close the editor. What is typed is saved first, and the tree keeps the keyboard.
		for (bool typed : { false, true })
		{
			QVERIFY(open(red));
			if (typed) in.TypeSign("5");
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ("[" + Towers(1, typed ? "New" : "Newer") + "]").c_str()), string());
			QTRY_VERIFY(!WED_GetCellEditor(tree.list));
			QVERIFY(in.IsClosed() && in.HasFocus());
			QVERIFY(tree.Rows().contains(typed ? "New0" : "Newer0"));
			QCOMPARE(stored(red), string(typed ? "{no-entry,@R}ILS45" : "{no-entry,@R}ILS4"));
		}

		// So does a new search, also if the sign isn't in it. The click into the field ends the edit.
		QVERIFY(open(red));
		in.TypeSign("6");
		QCOMPARE(NewSteps(doc, [&]
		{
			const QPoint to = tree.search->mapTo(ImplOf(doc.w), tree.search->rect().center());
			for (int n = 0; n < 2 && !tree.search->hasFocus(); ++n)	// the first one can go into closing the popup
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
				QTest::qWait(50);
			}
			QVERIFY(tree.search->hasFocus());
			doc.Type("tower");
			QTRY_VERIFY(in.IsClosed() && !WED_GetCellEditor(tree.list));
		}), change);
		QCOMPARE(stored(red), string("{no-entry,@R}ILS456"));
		QVERIFY(!row(red).isValid() && tree.Rows().contains("Tower"));
		tree.search->clear();

		// A click on the triangle of a folder or on a lock. Of the airport, as that row isn't under the popup.
		for (bool lock : { false, true })
		{
			QVERIFY(open(red));
			in.TypeSign(lock ? "8" : "7");
			const QRect cell = tree.list->visualRect(tree.model->index(0, WED_HierarchyModel::LockColumn));
			const QPoint to = lock ? tree.list->viewport()->mapTo(ImplOf(doc.w), Uncovered(tree.list, cell).center()) : TriangleOfAirport(tree);
			const QStringList did = NewSteps(doc, [&]
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
				QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, to);
				QTRY_VERIFY(in.IsClosed() && !WED_GetCellEditor(tree.list));
				QTest::qWait(50);
			});
			QCOMPARE(did.mid(0, 1), change);
			if (LIN)											// here that click only closes the popup. Windows sends it on.
			{
				QCOMPARE(did, change);
				QVERIFY(!IsSet(WED_GetCurrentAirport(doc.d), "Locked") && tree.list->isExpanded(tree.model->index(0, 0)));
			}
			QCOMPARE(stored(red), string(lock ? "{no-entry,@R}ILS45678" : "{no-entry,@R}ILS4567"));
		}
		QVERIFY(!XWin::IsBusy());
	}

	#define NAME_ILLEGAL	"New runway name is illegal, Smart Runway Rename can not be applied. Really use new name ?"
	void RunningWEDTests::runwayRename_data()
	{
		QTest::addColumn<QString>("to");
		QTest::addColumn<int>("answer");
		QTest::addColumn<bool>("used");							// a route and a sign refer to it
		QTest::addColumn<QStringList>("steps");					// These three as in the old WED, but there "Keep old" was a step
		QTest::addColumn<QStringList>("alerts");
		QTest::addColumn<QStringList>("questions");
		QTest::addColumn<QStringList>("names");					// of the runway, the route and the sign
		const QStringList none, change("Change Name"), ask(NAME_ILLEGAL);
		QTest::newRow("illegal, Rename")		<< "Main" << 1 << true << change << none << ask << QStringList({ "Main", "09/27", "{@R}09-27" });
		QTest::newRow("illegal, Keep old")		<< "Main" << 0 << true << none << none << ask << QStringList({ "09/27", "09/27", "{@R}09-27" });
		QTest::newRow("smart")					<< "10/28" << 0 << true << QStringList({ "Change Name", "Smart Runway Rename" })
			<< QStringList("Smart Runway Rename completed:\n1 taxi route edges\n0 ATC flows\n1 taxi signs\nrefering to this runway were updated.") << none << QStringList({ "10/28", "10/28", "{@R}10-28" });
		QTest::newRow("nothing refers to it")	<< "10/28" << 0 << false << change << none << none << QStringList("10/28");
		QTest::newRow("name of another")		<< "13/31" << 0 << true << change << QStringList("Another runway of same name already exists, Smart Runway Rename will not be applied.") << none
			<< QStringList({ "13/31", "09/27", "{@R}09-27" });
	}
	void RunningWEDTests::runwayRename()										// it asks and tells while it is written
	{
		QFETCH(QString, to);
		QFETCH(int, answer);
		QFETCH(bool, used);
		QFETCH(QStringList, steps);
		QFETCH(QStringList, alerts);
		QFETCH(QStringList, questions);
		QFETCH(QStringList, names);
		Doc doc = NewDoc();
		FILL(doc);
		string things = RunwayInUse();
		if (!used) things = things.substr(0, things.find(",\n\t\t\t{\"class\": \"WED_TaxiRouteNode\"")) + "]";
		if (to == "13/31")									// before the other, which then comes first
			QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_Runway", "props": {"hierarchy.name": "13/31", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]}])"), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), things.c_str()), string());
		if (used) RouteOnRunway(doc);
		Hierarchy tree(doc);
		const int runway = IdOf(doc, "WED_Runway"), route = IdOf(doc, "WED_TaxiRoute"), sign = IdOf(doc, "WED_AirportSign");
		auto thing = [&](int id) { return dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id)); };
		tree.Edit(runway);
		doc.Key(Qt::Key_Escape);
		doc.d->Save();
		const string before = doc.Content();
		string after[2];
		for (bool in_tree : { false, true })
		{
			sAnswers = { answer };
			sAlerts.clear();
			sQuestions.clear();
			if (in_tree) tree.Edit(runway);
			QCOMPARE(NewSteps(doc, [&]
			{
				if (in_tree)
				{
					doc.Type(to.toLatin1().constData());
					doc.Key(Qt::Key_Return);
				}
				else QCOMPARE(WED_WriteProperty({ thing(runway) }, "Name", ValueFor(thing(runway), "Name", to)), !steps.isEmpty());
			}), steps);
			QCOMPARE(sAlerts, alerts);
			QCOMPARE(sQuestions, questions);
			QCOMPARE(QString::fromStdString(WED_PropertyText(thing(runway), CellOf(thing(runway), "Name"), false)), names[0]);
			if (used)
			{
				QCOMPARE(QString::fromStdString(WED_PropertyText(thing(route), CellOf(thing(route), "Name"), false)), names[1]);
				QCOMPARE(QString::fromStdString(WED_PropertyText(thing(sign), CellOf(thing(sign), "Name"), false)), names[2]);
			}
			QVERIFY(!tree.Editor());
			QCOMPARE(tree.model->Find(runway).data().toString(), names[0]);
			QCOMPARE(doc.d->IsDirty() != 0, !steps.isEmpty());
			after[in_tree] = doc.Content();
			for (int n = 0; n < steps.size(); ++n) doc.w->HandleCommand(gui_Undo);
			QVERIFY(doc.Content() == before);
		}
		QVERIFY(after[0] == after[1]);
	}

	void RunningWEDTests::runwayRenameAsks()									// WED_WriteProperty, while the question has an event loop and a command is open. For the alert see treeWaitsForTheAlert.
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "4/22", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]},
			{"class": "WED_Runway", "props": {"hierarchy.name": "18", "line.width": 45.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.03, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.03, "point.longitude": -70.99}}]}])", apt->CountChildren()), string());
		RouteOnRunway(doc);
		SelectThings(doc, { "09/27", "4/22", "18", "Hangar" });
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto undo = [&](int steps) { for (int n = 0; n < steps; ++n) doc.w->HandleCommand(gui_Undo); };
		auto name = [&](const char * to) { return ValueFor(apt, "Name", QString(to)); };
		const QStringList change("Change Name");
		vector<bool> writing;
		sWhileAsked = [&] { writing.push_back(WED_IsWriting()); };
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });

		struct { const char * to; QStringList steps, changes; } renames[] = {		// what the old WED wrote
			{ "10/28", { "Change Name", "Smart Runway Rename" }, { "09/27: hierarchy.name = \"10/28\"", "09/27: hierarchy.name = \"10/28\"", "09/27: taxi_route.runway = \"10/28\"", "{@R}09-27: hierarchy.name = \"{@R}10-28\"" } },
			{ "Main", { "Change Name" }, { "09/27: hierarchy.name = \"Main\"" } } };
		for (const auto& rename : renames)
		{
			sAnswers = { 1 };
			writing.clear();
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", name(rename.to))); }), rename.steps);
			QCOMPARE(Changes(before, JsonOf(WED_GetWorld(doc.d))), rename.changes);
			QVERIFY(!WED_IsWriting() && !doc.d->GetUndoMgr()->IsCommandOpen());
			QVERIFY(writing == vector<bool>(string(rename.to) == "Main" ? 1 : 0, true));
			undo(rename.steps.size());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		}

		for (const char * runway : { "09/27", "4/22", "18" })	// the last two aren't written as WED does it
		{
			doc.d->Save();
			sAnswers = { 0 };
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_WriteProperty({ doc.Find(runway) }, "Name", name("Main"))); }), QStringList());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty() && !WED_IsWriting());
		}

		sAnswers = { 0, 1 };									// one of two is kept
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27"), doc.Find("4/22") }, "Name", name("Main"))); }), change);
		QVERIFY(doc.Find("09/27") && doc.Find("Main") && !doc.Find("4/22"));
		undo(1);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// The first ends the command. What comes after it is in the second one.
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("Hangar"), doc.Find("09/27"), doc.Find("Tower") }, "Name", name("10/28"))); }), QStringList({ "Change Name", "Smart Runway Rename" }));
		QVERIFY(!doc.Find("Hangar") && !doc.Find("09/27") && !doc.Find("Tower"));
		undo(2);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// In the loop of the question something is deleted, and something else writes
		const int hangar = doc.Find("Hangar")->GetID();
		bool wrote = true;
		int later = 0;
		sWhileAsked = [&]
		{
			set<WED_Thing *> gone = { doc.Find("Hangar") };
			WED_RecursiveDelete(gone);
			wrote = WED_WriteProperty({ doc.Find("Taxi") }, "Name", name("Lane"));
			WED_AfterWriting([&] { later += WED_IsWriting() || doc.d->GetUndoMgr()->IsCommandOpen() ? 100 : 1; });
		};
		sAnswers = { 1 };
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27"), doc.Find("Hangar"), doc.Find("Tower") }, "Name", name("Main"))); }), change);
		QVERIFY(!wrote && doc.Find("Taxi") && !doc.Find("Tower") && !doc.d->GetArchive()->Fetch(hangar));
		QCOMPARE(later, 1);
		undo(1);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		sWhileAsked = nullptr;
		WED_AfterWriting([&] { ++later; });						// at once
		QCOMPARE(later, 2);
		QVERIFY(WED_WriteProperty({ doc.Find("Taxi") }, "Name", name("Lane")));
		QCOMPARE(later, 2);										// only once
	}

	void RunningWEDTests::stillWindowDrawsNothing_data()
	{
		QTest::addColumn<bool>("clicked");
		QTest::newRow("as opened") << false;
		QTest::newRow("tree clicked") << true;
	}
	void RunningWEDTests::stillWindowDrawsNothing()							// else it costs a laptop's battery
	{
		QFETCH(bool, clicked);
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (clicked) tree.Click("Taxi");
		QWidget * content = ImplOf(doc.w)->content, * rows = tree.list->viewport();
		Paints map_draws, tree_draws;
		content->installEventFilter(&map_draws);
		rows->installEventFilter(&tree_draws);
		const bool rests = WaitUntilStill({ &map_draws, &tree_draws }, 700);		// longer than a scroll bar waits before it fades
		FrameTrace trace({ content, rows });
		map_draws.count = tree_draws.count = 0;
		QTest::qWait(1000);
		QVERIFY2(rests && !map_draws.count && !tree_draws.count, qPrintable(QString("%1; in the next second the map drew %2 times and the tree %3 times. ")
			.arg(rests ? "it was still for 700 ms" : "never still for 700 ms").arg(map_draws.count).arg(tree_draws.count) + trace.Text()));
	}

	void RunningWEDTests::treeHearsOfOtherWrites()							// names and icons are read when they are drawn, so what counts is that it draws, and that it has the rows
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		tree.Click("Taxi");
		Paints paints;
		tree.list->viewport()->installEventFilter(&paints);
		QVERIFY(tree.IsInView("Hangar"));
		paints.all_of = tree.list->visualRect(tree.Row("Hangar")) & tree.list->viewport()->rect();
		PropertyVal_t yes = CellOf(doc.Find("Hangar"), "Locked").val;
		yes.int_val = 1;
		for (const char * property : { "Name", "Locked" })
		{
			const PropertyVal_t value = string(property) == "Name" ? ValueFor(doc.Find("Hangar"), "Name", QString("Shed")) : yes;
			QVERIFY(WaitUntilStill({ &paints }));
			paints.count = 0;
			QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, property, value));
			QTRY_VERIFY(paints.count);
			doc.w->HandleCommand(gui_Undo);
		}

		// In the question the tree must not change. What it has missed comes before the write returns.
		Doc other = NewDoc();
		FILL(other);
		QPointer<QWidget> others(Hierarchy(other).list);
		int id = 0;
		bool early = true, closed = false;
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetName("Meanwhile");
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());
			id = group->GetID();
			for (int n = 0; n < 2; ++n) doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			early = tree.model->HasRow(id);
			other.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);		// its tree waits too, and is gone when the write is done
			closed = other.d->TryClose();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		int resets = 0;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelReset, &counter, [&] { ++resets; });
		sAnswers = { 1 };
		QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(!early && closed && !other.IsOpen());
		QVERIFY(tree.model->HasRow(id));
		QCOMPARE(resets, 1);
		QTRY_VERIFY(!others);

		// The same, but the write is given up, and with it what was made meanwhile
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
		};
		doc.w->HandleCommand(gui_Undo);
		const QStringList rows = tree.Rows();
		sAnswers = { 0 };
		QVERIFY(!WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(!doc.d->GetArchive()->Fetch(id) && !tree.model->HasRow(id));
		QCOMPARE(tree.Rows(), rows);
	}

	void RunningWEDTests::treeWaitsForTheAlert()								// that ends "Smart Runway Rename". The first step has sent its message by then, and the second command is open.
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		RouteOnRunway(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartCommand("City");
		apt->AddMetaDataKey("city", "Leiden");
		apt->CommitCommand();
		QVERIFY(CellOf(apt, "City|Locality").info.can_delete);
		Hierarchy tree(doc);
		const int runway = doc.Find("09/27")->GetID();
		const string before = doc.Content();
		int resets = 0, told = 0, id = 0;
		bool writing = false, early = true;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelReset, &counter, [&] { ++resets; });
		sWhileTold = [&]
		{
			++told;
			writing = WED_IsWriting() && doc.d->GetUndoMgr()->IsCommandOpen();
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			WED_DeleteProperty(WED_GetCurrentAirport(doc.d), "City|Locality");
			QTest::qWait(50);
			early = tree.model->HasRow(id) || resets;
		};
		auto hook = qScopeGuard([] { sWhileTold = nullptr; });
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("10/28"))));
			QVERIFY(told == 1 && writing && !early && !WED_IsWriting());
			QCOMPARE(resets, 1);
			QVERIFY(tree.model->HasRow(id));
			QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue("city"), string("Leiden"));
			QCOMPARE(tree.model->Find(runway).data().toString(), QString("10/28"));
		}), QStringList({ "Change Name", "Smart Runway Rename" }));
		for (int n = 0; n < 2; ++n) doc.w->HandleCommand(gui_Undo);
		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::refusedNameIsNotShown()							// the views have drawn it behind the question
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		Paints map, rows;
		ImplOf(doc.w)->content->installEventFilter(&map);
		tree.list->viewport()->installEventFilter(&rows);
		QVERIFY(tree.IsInView("09/27"));
		rows.all_of = tree.list->visualRect(tree.Row("09/27")) & tree.list->viewport()->rect();
		const PropertyVal_t value = ValueFor(doc.Find("Hangar"), "Name", QString("Main"));
		QVERIFY(WaitUntilStill({ &map, &rows }));
		map.count = rows.count = 0;
		bool drawn = false;
		sWhileAsked = [&]
		{
			doc.w->Refresh();
			tree.list->viewport()->update();
			QTRY_VERIFY(map.count && rows.count);
			QVERIFY(WaitUntilStill({ &map, &rows }));
			drawn = true;
			map.count = rows.count = 0;							// what comes now is WED's own
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 0 };										// Keep old
		QVERIFY(!WED_WriteProperty({ doc.Find("09/27") }, "Name", value));
		QVERIFY(drawn);
		QTRY_VERIFY(map.count);
		QTRY_VERIFY(rows.count);
	}

	void RunningWEDTests::writeEndsWithException()							// then what waits for its end is dropped, as it could find anything, and the next write works
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		int later = 0;
		struct Thrower : public GUI_Listener {
			int&	later;
			explicit Thrower(int& l) : later(l) { }
			void	ReceiveMessage(GUI_Broadcaster *, intptr_t msg, intptr_t) override
			{
				if (msg != msg_ArchiveChanged) return;
				WED_AfterWriting([this] { ++later; });
				throw 1;
			}
		};
		auto write = [&] { return WED_WriteProperty({ doc.Find("Taxi") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Lane"))); };
		{
			Thrower thrower(later);
			doc.d->GetArchive()->AddListener(&thrower);
			bool caught = false;
			try { write(); } catch (int) { caught = true; }
			QVERIFY(caught && !WED_IsWriting());
		}
		QVERIFY(doc.Find("Lane"));
		int id = 0;												// The tree still knows of the message that it has missed, and gets the next one in a write too
		sWhileAsked = [&]
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());		// a part of the open command
			group->SetParent(WED_GetWorld(doc.d), 0);
			id = group->GetID();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Main"))));
		QVERIFY(id && tree.model->HasRow(id));
		for (int n = 0; n < 2; ++n) doc.w->HandleCommand(gui_Undo);
		QVERIFY(write());
		QCOMPARE(later, 0);
	}

	void RunningWEDTests::abortTellsTheViews()								// else they show for good what was moved or typed before it was given up
	{
		Doc doc = NewDoc();
		FILL(doc);
		const string before = doc.Content();
		Heard heard(doc);
		WED_Thing * hangar = doc.Find("Hangar");
		hangar->StartCommand("Test");
		hangar->SetName("Shed");
		WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
		group->SetParent(WED_GetWorld(doc.d), 0);
		const size_t count = heard.ephemeral.size();
		QVERIFY(count && heard.open);
		QVERIFY(doc.Content() != before);
		hangar->AbortCommand();
		QCOMPARE(heard.ephemeral.size(), count + 1);
		QVERIFY(heard.ephemeral.back() == before);
		QVERIFY(!heard.open);
		QCOMPARE(heard.changed, 0);
	}

	void RunningWEDTests::abortedWriteKeepsTheEditor()						// a value that isn't taken, while a name is being typed
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		Hierarchy tree(doc);
		doc.d->Save();
		tree.Edit("Hangar");
		doc.d->Save();
		doc.Type("Shed");
		QPointer<QLineEdit> editor(tree.Editor());
		int resets = 0;
		QObject counter;										// ends with the test
		connect(tree.model, &QAbstractItemModel::modelAboutToBeReset, &counter, [&] { ++resets; });
		Heard heard(doc);
		PropertyVal_t none = CellOf(doc.Find("Taxi"), "Line Attributes").val;
		const vector<set<int>> nothing = { {}, { 0 } };
		QCOMPARE(NewSteps(doc, [&]
		{
			for (const set<int>& is : nothing)
			{
				none.set_val = is;
				QVERIFY(!WED_WriteProperty({ doc.Find("Taxi") }, "Line Attributes", none));
			}
			QCOMPARE(heard.ephemeral.size(), size_t(0));		// not even a command
			QVERIFY(!WED_WriteProperty({ doc.Find("Ground") }, "Frequency", ValueFor(doc.Find("Ground"), "Frequency", 123.02)));
			QVERIFY(!heard.ephemeral.empty() && !heard.open);	// that one is given up
		}), QStringList());
		QCOMPARE(heard.changed, 0);
		QCOMPARE(resets, 0);
		QVERIFY(!doc.d->IsDirty());
		QVERIFY(editor && editor == tree.Editor() && editor->hasFocus());
		QCOMPARE(editor->text(), QString("Shed"));
		QCOMPARE(NewSteps(doc, [&] { doc.Key(Qt::Key_Return); }), QStringList("Change Name"));
		QVERIFY(doc.Find("Shed"));
	}

	void RunningWEDTests::closeWithTree_data()
	{
		QTest::addColumn<bool>("floating");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void RunningWEDTests::closeWithTree()									// a document closes while the mouse draws a selection. That of another one stays as it is.
	{
		QFETCH(bool, floating);
		Doc other = NewDoc();
		FILL(other);
		other.Select("Hangar");
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		if (floating)
		{
			tree.dock->setFloating(true);
			QVERIFY(QTest::qWaitForWindowExposed(tree.dock->windowHandle()));
		}
		QWindow * window = tree.list->window()->windowHandle();
		auto at = [&](const char * name) { return tree.list->viewport()->mapTo(tree.list->window(), tree.list->visualRect(tree.Row(name)).center()); };
		QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at("Tower") + QPoint(0, 3 * tree.list->visualRect(tree.Row("Tower")).height()));		// beside the rows
		QTest::mouseMove(window, at("Hangar"));
		QTest::mouseMove(window, at("Taxi"));
		QPointer<QWidget> list(tree.list);
		sSaveAnswers = { close_Discard };
		doc.w->DispatchHandleCommand(gui_Close);
		QVERIFY(!doc.IsOpen());
		QTRY_VERIFY(!list);
		QTest::mouseRelease(ImplOf(other.w)->windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));		// else QTest thinks that it is still down
		Hierarchy left(other);
		QVERIFY(left.IsOnly("Hangar"));
	}

	void RunningWEDTests::treeInModeratorMode()								// the map goes to what is selected
	{
		KeepSettings keep;
		gModeratorMode = 1;
		Doc doc = NewDoc();
		FILL(doc);
		Hierarchy tree(doc);
		WED_Map * map = doc.w->GetMapPane()->GetMap();
		double before[4], after[4];
		map->GetMapVisibleBounds(before[0], before[1], before[2], before[3]);
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Hangar"); }), QStringList("Change Selection"));
		map->GetMapVisibleBounds(after[0], after[1], after[2], after[3]);
		QVERIFY(after[2] - after[0] < (before[2] - before[0]) / 10);
		QTest::mouseClick(doc.Window(), Qt::LeftButton, Qt::NoModifier, tree.BelowRows(60));		// then nothing is selected
		QCOMPARE(tree.Selected().size(), size_t(0));
		QVERIFY(doc.IsOpen());
	}

	void RunningWEDTests::treeCommandsOfModerator_data()
	{
		QTest::addColumn<bool>("key");
		QTest::newRow("mouse") << false;
		QTest::newRow("key") << true;
	}
	void RunningWEDTests::treeCommandsOfModerator()							// which tab the map gets, and the window goes away in the first command
	{
		QFETCH(bool, key);
		KeepSettings keep;
		struct Commands : public GUI_Commander {
			Commands(void) : GUI_Commander(nullptr) { }
			int		HandleCommand(int command) override
			{
				all.push_back(command);
				if (on_command) std::exchange(on_command, nullptr)();
				return 1;
			}
			int		CanHandleCommand(int, string&, int&) override	{ return 1; }
			vector<int>					all;
			std::function<void(void)>	on_command;
		} commands;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Group", "props": {"hierarchy.name": "Ramp Starts"}},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Gate", "point.latitude": 42.0, "point.longitude": -71.0}}])"), string());
		const int bounds[4] = { 50, 50, 650, 850 };
		TestWindow * window = new TestWindow(bounds);
		window->AddPanel("library", "Library", xwin_panel_left, 300, new QWidget);
		WED_HierarchyPanel * panel = new WED_HierarchyPanel(window, &commands, doc.d->GetArchive(), doc.d);
		QPointer<QDockWidget> dock = ImplOf(window)->findChild<QDockWidget *>("hierarchy");
		QTreeView * list = dock->findChild<QTreeView *>();
		WED_HierarchyModel * model = static_cast<WED_HierarchyModel *>(list->model());
		auto click = [&](const char * name) { Library::Click(list->viewport(), list->visualRect(model->Find(doc.Find(name)->GetID())).center()); };
		click("Hangar");
		QVERIFY(commands.all.empty());						// only a moderator's
		gModeratorMode = 1;
		for (const char * name : { "Gate", "Ramp Starts" })
		{
			commands.all.clear();
			click(name);
			QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection, wed_MapATC }));
		}
		commands.all.clear();
		click("Hangar");
		QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection, wed_MapSelection }));

		commands.all.clear();
		commands.on_command = [&] { delete panel; delete window; };
		if (key)
		{
			QTRY_VERIFY(list->hasFocus());
			QTest::keyClick(list, Qt::Key_Down);
		}
		else click("Taxi");
		QCOMPARE(commands.all, vector<int>({ wed_ZoomSelection }));
		QTRY_VERIFY(!dock);
	}

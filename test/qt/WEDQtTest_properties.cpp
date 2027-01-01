// Tests of WED: properties and signs. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

// On the Mac what is picked from a list blinks before QComboBox::hidePopup closes it
struct Blinking : QProxyStyle {
	int	styleHint(StyleHint h, const QStyleOption * o, const QWidget * w, QStyleHintReturn * r) const override { return h == SH_Menu_FlashTriggeredItem ? 1 : QProxyStyle::styleHint(h, o, w, r); }
};

	void RunningWEDTests::unitChangeEndsOpenEdits_data()
	{
		QTest::addColumn<QString>("title");
		QTest::addColumn<bool>("to_feet");
		for (const char * title : { "Width", "Length" })
		{
			QTest::addRow("%s, to feet", title) << title << true;
			QTest::addRow("%s, to meters", title) << title << false;
		}
		QTest::newRow("Width, still open, to feet") << "Width" << true;
		QTest::newRow("Width, still open, to meters") << "Width" << false;
		QTest::newRow("option of a tool, still open, to feet") << "" << true;
		QTest::newRow("option of a tool, to feet") << "" << true;		// the height of a facade
		QTest::newRow("option of a tool, to meters") << "" << false;
	}
	void RunningWEDTests::unitChangeEndsOpenEdits()							// their text is meant in the old unit
	{
		QFETCH(QString, title);
		QFETCH(bool, to_feet);
		const bool option = title.isEmpty(), open = QByteArray(QTest::currentDataTag()).contains("still open");
		const int typed = open ? 2 : 0;						// in which document
		KeepSettings keep;
		gIsFeet = !to_feet;
		Doc docs[3] = { NewDoc(), NewDoc(), NewDoc() };		// the last one is in front. In the others Qt has saved what was typed when they lost the keyboard
		auto length = [&](const Doc& d)						// in meters
		{
			PropertyVal_t v;
			if (option) v = OptionOf(d, "Height");
			else
			{
				WED_Thing * t = d.Find("09/27");
				t->GetNthProperty(t->FindProperty(title.toLatin1()), v);
			}
			return v.double_val * (gIsFeet ? 0.3048 : 1.0);
		};
		double want[3], before = 0;
		for (int n = 0; n < 3; ++n)
		{
			Front(docs[n]);
			FILL(docs[n]);
			Json::Value rwy, end, all;
			rwy["class"] = "WED_Runway";
			rwy["props"]["hierarchy.name"] = "09/27";
			rwy["props"]["line.width"] = 45.0;
			end["class"] = "WED_RunwayNode";
			end["props"]["point.latitude"] = 42.0;
			for (double lon : { -71.01, -70.99 }) { end["props"]["point.longitude"] = lon; rwy["children"].append(end); }
			all.append(rwy);
			map<string, int> refs;
			vector<int> ids;
			WED_MCPError err;
			WED_Thing * apt = WED_GetCurrentAirport(docs[n].d);
			apt->StartCommand("Runway");
			QVERIFY(WED_MCP_InjectObjects(apt, 0, all, refs, ids, err));
			apt->CommitCommand();
			if (option)	ChooseTool(docs[n], "Facades");
			else		docs[n].Select("09/27");
			QTest::qWait(50);
			want[n] = length(docs[n]);
			if (option) EditOption(docs[n], "Height");
			else Properties(docs[n]).Edit("09/27", title.toStdString());
			if (QTest::currentTestFailed()) return;
			if (n == typed) { docs[n].Type("30"); before = want[n]; want[n] = to_feet ? 30 : 30 * 0.3048; }
		}
		gApplication->HandleCommand(gui_Prefs);
		QVERIFY(ShownDialog());
		if (open)											// no event yet that tells of the dialog. The Mac and Windows may tell it at once
		{
			if (option ? !docs[2].w->HasTyped() : !Properties(docs[2]).Field()) qInfo("the dialog has closed the field already");
		}
		else		WaitForSystem(ShownDialog());			// as for a user: then a document becomes active after it, and Qt has saved by itself
		Paints paints[3];
		if (!option)
			for (int n = 0; n < 3; ++n) Properties(docs[n]).table->viewport()->installEventFilter(&paints[n]);
		if (!open && !option) QVERIFY(WaitUntilStill({ &paints[0], &paints[1], &paints[2] }));
		ShownDialog()->findChild<QRadioButton *>(to_feet ? "feet" : "meters")->click();
		QCOMPARE(gIsFeet, int(to_feet));
		if (!option)
			for (int n = 0; n < 3; ++n)
			{
				const Properties p(docs[n]);
				QVERIFY(!p.Field());
				QVERIFY(p.Find("09/27", title.toStdString()).data().toString().endsWith(to_feet ? "ft" : "m"));
				if (docs[n].Window()->isExposed()) QTRY_VERIFY2(paints[n].count, qPrintable(QString("document %1").arg(n)));
			}
		ShownDialog()->close();
		for (int n = 2; n >= 0; --n)
		{
			Front(docs[n]);
			if (option) docs[n].Key(Qt::Key_Return);		// in a table it opens the field again on the Mac
			QVERIFY2(fabs(length(docs[n]) - want[n]) < 0.06, qPrintable(QString("document %1: %2 m, not %3").arg(n).arg(length(docs[n])).arg(want[n])));
		}
		if (option) return;									// a pref of the document, so no step
		if (open) Front(docs[typed]);
		docs[typed].Key(Qt::Key_Z, Qt::ControlModifier);	// one step, and only in this document
		want[typed] = before;
		for (int n = 0; n < 3; ++n)
			QVERIFY2(fabs(length(docs[n]) - want[n]) < 0.06, qPrintable(QString("document %1 after undo: %2 m, not %3").arg(n).arg(length(docs[n])).arg(want[n])));
	}

	void RunningWEDTests::orthophotoEditIsUndone_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<bool>("drapes");						// moves the texture
		QTest::newRow("Texture Top")	<< "Texture Top" << QVariant(0.5) << true;
		QTest::newRow("Resource")		<< "Resource" << QVariant(QString("photo.pol")) << false;
		QTest::newRow("Name")			<< "Name" << QVariant(QString("Field")) << false;
		QTest::newRow("Locked")			<< "Locked" << QVariant(true) << false;
	}
	void RunningWEDTests::orthophotoEditIsUndone()
	{
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(bool, drapes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("\"photo.png\"", "\"photo.png\", \"draped_orthophoto.tex_top\": 1.0, \"draped_orthophoto.tex_right\": 1.0").constData()), string());
		WED_Thing * photo = doc.Find("photo");
		WED_Thing * corner = photo->GetNthChild(0)->GetNthChild(2);
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		QVERIFY(IsStored(corner, "texture_node.t", "1.0"));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ photo }, name.toStdString(), ValueFor(photo, name.toStdString(), value))); }), QStringList("Change " + name));
		QVERIFY(IsStored(corner, "texture_node.t", drapes ? "0.5" : "1.0"));
		const QByteArray after = JsonOf(WED_GetWorld(doc.d));
		QVERIFY(after != before);
		for (int n = 0; n < 2; ++n)
		{
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty());
			doc.w->HandleCommand(gui_Redo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), after);
		}
	}

	void RunningWEDTests::hiddenPropertiesAreDuplicated()						// a value that isn't shown now still counts when the user goes back to the other kind
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_TruckParkingLocation", "props": {"hierarchy.name": "Fuel", "truck_parking_spot.number_of_cars": 5, "point.latitude": 42.001, "point.longitude": -71.0}},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Mast", "obj_placement.resource": "lib/test/mast.obj", "obj_placement.msl": 120.5, "point.latitude": 42.002, "point.longitude": -71.0}},
			{"class": "WED_AutogenPlacement", "props": {"hierarchy.name": "Houses", "autogen_placement.resource": "lib/test/houses.ags", "autogen_placement.spelling": 7}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.001, "point.longitude": -71.001, "autogen_node.spawn_tiles": false}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.001, "point.longitude": -71.002}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.002, "point.longitude": -71.002}}]}]},
			{"class": "WED_AutogenPlacement", "props": {"hierarchy.name": "Block", "autogen_placement.resource": "lib/test/block.agb"}, "children": [
				{"class": "WED_Ring", "children": [
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.003, "point.longitude": -71.001, "autogen_node.spawn_tiles": false}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.003, "point.longitude": -71.002}},
					{"class": "WED_AutogenNode", "props": {"point.latitude": 42.004, "point.longitude": -71.002}}]}]}])"), string());
		for (const char * name : { "Fuel", "Mast", "Houses", "Block" })
		{
			WED_Thing * thing = doc.Find(name);
			thing->StartCommand("Clone");
			WED_Thing * clone = dynamic_cast<WED_Thing *>(thing->Clone());
			clone->SetParent(apt, 0);
			thing->CommitCommand();
			QCOMPARE(JsonOf(clone), JsonOf(thing));
		}
	}

	void RunningWEDTests::unknownKeyIsDuplicated()							// a metadata key of a newer WED
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Future"}, "extra": {"meta_data": {"city": "Leiden", "from_the_future": "1", "state": "ZH"}}}])"), string());
		const int original = doc.Find("Future")->GetID();
		SelectThings(doc, { "Future" });
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto check = [&]										// the duplicate is what is selected
		{
			vector<ISelectable *> selected;
			WED_GetSelect(doc.d)->GetSelectionVector(selected);
			QCOMPARE(selected.size(), size_t(1));
			WED_Airport * apt = dynamic_cast<WED_Airport *>(doc.d->GetArchive()->Fetch(original)), * copy = dynamic_cast<WED_Airport *>(selected[0]);
			QVERIFY(apt && copy && copy != apt);
			QCOMPARE(JsonOf(copy), JsonOf(apt));
			QCOMPARE(copy->CountMetaDataKeys(), 3);
			QCOMPARE(copy->GetMetaDataValue("from_the_future"), string("1"));
		};
		QCOMPARE(NewSteps(doc, [&] { doc.w->HandleCommand(gui_Duplicate); }), QStringList("Duplicate"));
		check();
		if (QTest::currentTestFailed()) return;
		const QByteArray after = JsonOf(WED_GetWorld(doc.d));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		doc.w->HandleCommand(gui_Redo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), after);
		check();
		if (QTest::currentTestFailed()) return;
		doc.d->Save();
		CloseAll();
		Open(doc);
		if (QTest::currentTestFailed()) return;
		check();												// not the whole document: coordinates can come back with another last digit
	}
	bool	RunningWEDTests::IsStored(WED_Thing * in, const QString& key, const QByteArray& json)
	{
		Json::Value wanted;
		Json::Reader().parse("[" + json.toStdString() + "]", wanted);
		const Json::Value found = StoredIn(in, key.toStdString());
		if (wanted[0].isDouble()) return found.isNumeric() && fabs(found.asDouble() - wanted[0].asDouble()) < 1e-9;
		return found == wanted[0];
	}

	void RunningWEDTests::propertyWrites_data()
	{
		QTest::addColumn<QString>("thing");
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<bool>("feet");
		QTest::addColumn<QString>("key");						// in earth.wed.xml. "" = it isn't in there itself.
		QTest::addColumn<QByteArray>("stored");
		QTest::addColumn<QString>("text");
		QTest::newRow("whole number")	<< "Road" << "End Layer" << QVariant(1) << false << "road_edge.end_layer" << QByteArray("1") << "1";
		QTest::newRow("number")			<< "Apron" << "Heading" << QVariant(30.5) << false << "polygon_placement.heading" << QByteArray("30.5") << "30.50";
		QTest::newRow("meters")			<< "09/27" << "Width" << QVariant(50.5) << false << "line.width" << QByteArray("50.5") << "50.50 m";
		QTest::newRow("feet")			<< "09/27" << "Width" << QVariant(100.0) << true << "line.width" << QByteArray("30.48") << "100.00 ft";
		QTest::newRow("frequency")		<< "Ground" << "Frequency" << QVariant(119.705) << false << "atc_frequency.freq" << QByteArray("119.705") << "119.705 (8.3k)";
		QTest::newRow("length")			<< "09/27" << "Length" << QVariant(1500.0) << false << "" << QByteArray() << "1500.0 m";
		QTest::newRow("yes/no")			<< "09/27" << "Centerline Lights" << QVariant(false) << false << "runway.center_lites" << QByteArray("false") << "";
		QTest::newRow("text")			<< "Hangar" << "Name" << QVariant(QString::fromUtf8(" Hangar \u00dc ")) << false << "hierarchy.name" << QByteArray("\" Hangar \u00dc \"") << QString::fromUtf8(" Hangar \u00dc ");
		QTest::newRow("sign")			<< "{@L}A" << "Name" << QVariant(QString("{@Y}B")) << false << "hierarchy.name" << QByteArray("\"{@Y}B\"") << "{@Y}B";
		QTest::newRow("metadata")		<< "Test" << "City|Locality" << QVariant(QString("Delft")) << false << "" << QByteArray() << "Delft";
		QTest::newRow("choice")			<< "09/27" << "Surface" << QVariant(QStringList("Concrete")) << false << "runway.surface" << QByteArray("\"Concrete\"") << "Concrete";
		QTest::newRow("choices")		<< "Zone" << "Exclusions" << QVariant(QStringList({ "Objects", "Facades" })) << false << "excluzions.exclusion" << QByteArray(R"(["Objects", "Facades"])") << "Objects, Facades";
		QTest::newRow("choices, bits")	<< "Ramp" << "Equipment Type" << QVariant(QStringList({ "Heavy Jets", "Jets" })) << false << "ramp_start.traffic" << QByteArray(R"(["Heavy Jets", "Jets"])") << "Heavy Jets, Jets";
		QTest::newRow("no choice")		<< "Zone" << "Exclusions" << QVariant(QStringList()) << false << "excluzions.exclusion" << QByteArray("[]") << "None";
		QTest::newRow("line")			<< "Taxi" << "Line Attributes" << QVariant(QStringList("Solid Yellow")) << false << "markings.marking" << QByteArray(R"(["Solid Yellow"])") << "Solid Yellow";
		QTest::newRow("no line")		<< "Marked" << "Line Attributes" << QVariant(QStringList("None")) << false << "markings.marking" << QByteArray(R"JSON(["Taxiway Centerline Lights (Green)"])JSON") << "None";
		QTest::newRow("road type")		<< "Road" << "Type" << QVariant(QStringList("primary")) << false << "road_edge.sub_type" << QByteArray("5") << "primary";
		QTest::newRow("file")			<< "Hill" << "Resource" << QVariant(QString("other.tif")) << false << "ter_placement.Resource" << QByteArray("\"other.tif\"") << "other.tif";
		QTest::newRow("line of the library")	<< "Line" << "= Airport Line" << QVariant(QStringList("Solid Yellow")) << false << "line_placement.resource" << QByteArray("\"lib/airport/lines/1_solid_yellow.lin\"") << "Solid Yellow";
		QTest::newRow("Locked")			<< "Hangar" << "Locked" << QVariant(true) << false << "hierarchy.locked" << QByteArray("true") << "";
	}
	#define LINES_LIBRARY	{ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/airport/lines/1_solid_yellow.lin line.lin\nEXPORT lib/test/roads.net roads.net\n" }, { "line.lin", "A\n850\nLINE_PAINT\n" }, \
							  { "roads.net", "A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n#VROAD local\nROAD_DRAPED 0 3 0 0\nROAD_DRAPE_CHOICE 0 7\n#VROAD primary\nROAD_DRAPED 0 5 0 0\nROAD_DRAPE_CHOICE 0 7\n" } }, \
							"Resources/default scenery/TestDefault"
	void RunningWEDTests::propertyWrites()									// for each kind, and nothing else changes
	{
		QFETCH(QString, thing);
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(bool, feet);
		QFETCH(QString, key);
		QFETCH(QByteArray, stored);
		QFETCH(QString, text);
		ExtraLibrary lib(LINES_LIBRARY);
		auto unit = qScopeGuard([before = gIsFeet] { gIsFeet = before; });
		gIsFeet = feet;
		const Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		apt->StartCommand("Name");
		apt->SetName("Test");
		apt->AddMetaDataKey("city", "Leiden");
		apt->CommitCommand();
		SelectThings(doc, { thing });
		WED_Thing * t = doc.Find(thing.toStdString());
		const int id = t->GetID();
		const PropertyVal_t val = ValueFor(t, name.toStdString(), value);
		QVERIFY(val.prop_kind != -1);
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ t }, name.toStdString(), val)); }), QStringList("Change " + name));

		// What the old WED wrote. Most kinds change one value of the object itself.
		const QMap<QString, QStringList> others = {
			{ "length",		{ "09/27 [0]: point.longitude = -71.00907759", "09/27 [1]: point.longitude = -70.99092241" } },
			{ "metadata",	{ "Test: city = \"Delft\"" } },
			{ "line",		ForNodes("Taxi", 4, "markings.marking = [\"Solid Yellow\"]") },
			{ "no line",	{ "Marked [0] [0]: markings.marking = [\"Taxiway Centerline Lights (Green)\"]" } } };
		Json::Value wanted;
		Json::Reader().parse("[" + stored.toStdString() + "]", wanted);
		QCOMPARE(Changes(before, JsonOf(WED_GetWorld(doc.d))), others.value(QTest::currentDataTag(), { thing + ": " + key + " = " + ShortJson(wanted[0]) }));
		t = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id));
		if (!key.isEmpty()) QVERIFY2(IsStored(t, key, stored), StoredIn(t, key.toStdString()).toStyledString().c_str());
		QCOMPARE(QString::fromStdString(WED_PropertyText(t, CellOf(t, name.toStdString()), true)), text);
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
	}
	QStringList	RunningWEDTests::ForNodes(const QString& taxiway, int count, const QString& change)		// of its outer ring, as in Changes
	{
		QStringList all;
		for (int n = 0; n < count; ++n) all << taxiway + QString(" [0] [%1]: ").arg(n) + change;
		return all;
	}

	void RunningWEDTests::propertyWritesToAll_data()
	{
		QTest::addColumn<QStringList>("things");
		QTest::addColumn<QString>("name");
		QTest::addColumn<QVariant>("value");
		QTest::addColumn<QString>("key");
		QTest::addColumn<QStringList>("stored");				// for each of them
		QTest::addColumn<QStringList>("changes");				// all of them, as the old WED made them
		const QString line = "markings.marking = [\"Double Solid Yellow\"]";
		QTest::newRow("text, not for a sign")	<< QStringList({ "Hangar", "Apron", "{@L}A" }) << "Name" << QVariant(QString("Same")) << "hierarchy.name" << QStringList({ "\"Same\"", "\"Same\"", "\"{@L}A\"" })
												<< QStringList({ "Apron: hierarchy.name = \"Same\"", "Hangar: hierarchy.name = \"Same\"" });
		QTest::newRow("number, one has none")	<< QStringList({ "Apron", "09/27", "Tower" }) << "Heading" << QVariant(30.0) << "polygon_placement.heading" << QStringList({ "30.0", "null", "null" })
												<< QStringList({ "09/27 [0]: point.latitude = 42.00356519", "09/27 [0]: point.longitude = -71.005", "09/27 [1]: point.latitude = 42.01643481", "09/27 [1]: point.longitude = -70.995", "Apron: polygon_placement.heading = 30" });
		QTest::newRow("choice, one has none")	<< QStringList({ "09/27", "Marked", "Hangar" }) << "Surface" << QVariant(QStringList("Concrete")) << "runway.surface" << QStringList({ "\"Concrete\"", "null", "null" })
												<< QStringList({ "09/27: runway.surface = \"Concrete\"", "Marked: taxiway.surface = \"Concrete\"" });
		QTest::newRow("line")					<< QStringList({ "Taxi", "Marked", "Hangar" }) << "Line Attributes" << QVariant(QStringList("Double Solid Yellow")) << "markings.marking"
												<< QStringList({ R"(["Double Solid Yellow"])", R"JSON(["Double Solid Yellow", "Taxiway Centerline Lights (Green)"])JSON", "null" })
												<< QStringList("Marked [0] [0]: markings.marking = [\"Double Solid Yellow\",\"Taxiway Centerline Lights (Green)\"]") + ForNodes("Marked", 3, line).mid(1) + ForNodes("Taxi", 4, line);
		QTest::newRow("line, two there")		<< QStringList({ "Mixed", "Taxi" }) << "Line Attributes" << QVariant(QStringList("Double Solid Yellow")) << "markings.marking"
												<< QStringList({ R"(["Double Solid Yellow"])", R"(["Double Solid Yellow"])" })
												<< ForNodes("Mixed", 3, line) + ForNodes("Taxi", 4, line);
		QTest::newRow("Locked")					<< QStringList({ "Hangar", "09/27", "Tower" }) << "Locked" << QVariant(true) << "hierarchy.locked" << QStringList({ "true", "true", "true" })
												<< QStringList({ "09/27: hierarchy.locked = true", "Hangar: hierarchy.locked = true", "Tower: hierarchy.locked = true" });
	}
	void RunningWEDTests::propertyWritesToAll()
	{
		QFETCH(QStringList, things);
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(QString, key);
		QFETCH(QStringList, stored);
		QFETCH(QStringList, changes);
		const Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		SelectThings(doc, things);
		vector<WED_Thing *> all;
		for (const QString& thing : things) all.push_back(doc.Find(thing.toStdString()));
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const PropertyVal_t val = ValueFor(all[0], name.toStdString(), value);
		QVERIFY(val.prop_kind != -1);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty(all, name.toStdString(), val)); }), QStringList("Change " + name));
		QCOMPARE(Changes(before, JsonOf(WED_GetWorld(doc.d))), changes);
		for (int i = 0; i < things.size(); ++i) QVERIFY2(IsStored(all[i], key, stored[i].toUtf8()), qPrintable(things[i]));
		if (name == "Heading") QCOMPARE(WED_PropertyText(all[1], CellOf(all[1], "Heading"), false), string("30.00"));		// the runway stores only its ends
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
	}

	void	RunningWEDTests::AllIn(WED_Thing * in, vector<WED_Thing *>& all)
	{
		all.push_back(in);
		for (int n = 0; n < in->CountChildren(); ++n) AllIn(in->GetNthChild(n), all);
	}

	void RunningWEDTests::writeChangesNothing()
	{
		ExtraLibrary lib(LINES_LIBRARY);
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
		apt->StartCommand("City");
		apt->AddMetaDataKey("city", "Leiden");
		apt->CommitCommand();
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		vector<WED_Thing *> all;
		AllIn(WED_GetWorld(doc.d), all);
		for (int feet : { 0, 1 })
		{
			auto unit = qScopeGuard([was = gIsFeet] { gIsFeet = was; });
			gIsFeet = feet;
			int looked = 0;
			QCOMPARE(NewSteps(doc, [&]
			{
				for (WED_Thing * t : all)
					for (const string& name : WED_PropertyNames({ t }))
					{
						WED_PropertyCell cell;
						QVERIFY2(WED_ReadProperty(t, name, cell), name.c_str());
						QVERIFY2(!WED_WriteProperty({ t }, name, cell.val), name.c_str());
						++looked;
					}
			}), QStringList());
			if (QTest::currentTestFailed()) return;
			QVERIFY(looked > 300);
		}
		QVERIFY(!doc.d->IsDirty());
		auto write = [&](const char * thing, const char * name, PropertyVal_t val) { return WED_WriteProperty({ doc.Find(thing) }, name, val); };

		WED_Thing * ground = doc.Find("Ground");				// is rounded to what it was
		QVERIFY(!write("Ground", "Frequency", ValueFor(ground, "Frequency", 123.02)));
		QVERIFY(!write("Line", "= Airport Line", ValueFor(doc.Find("Line"), "= Airport Line", QStringList("None"))));
		QVERIFY(!write("Lights", "= Airport Light", ValueFor(doc.Find("Lights"), "= Airport Light", QStringList("None"))));
		PropertyVal_t none = CellOf(doc.Find("Line"), "= Airport Line").val;
		none.set_val.clear();
		QVERIFY(!write("Line", "= Airport Line", none));
		QVERIFY(!write("Lights", "= Airport Light", none));
		QVERIFY(!write("Taxi", "Line Attributes", none));				// it has none
		PropertyVal_t two = none;
		two.set_val = { line_SolidYellow, line_BrokenYellow };
		QVERIFY(!write("Taxi", "Line Attributes", two));				// takes one only
		QVERIFY(!write("Taxi", "Line Attributes", CellOf(doc.Find("Line"), "= Airport Line").val));		// unknown
		QVERIFY(!write("Marked", "Line Attributes", CellOf(doc.Find("Line"), "= Airport Line").val));	// its own line would be gone
		PropertyVal_t wrong = CellOf(doc.Find("09/27"), "Surface").val;
		wrong.int_val = line_SolidYellow;
		QVERIFY(!write("09/27", "Surface", wrong));
		QVERIFY(!WED_WriteProperty({}, "Name", CellOf(ground, "Name").val));
		QVERIFY(!doc.d->IsDirty());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("Hangar"), doc.Find("Tower"), doc.Find("Apron") }, "Name", CellOf(doc.Find("Tower"), "Name").val)); }), QStringList("Change Name"));
		QVERIFY(!doc.Find("Hangar") && !doc.Find("Apron"));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(!doc.d->IsDirty());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		PropertyVal_t facades = CellOf(doc.Find("Zone"), "Exclusions").val;		// 0 is none, and no reason to refuse the others
		facades.set_val = { 0, exclude_Fac };
		QVERIFY(write("Zone", "Exclusions", facades));
		QVERIFY(IsStored(doc.Find("Zone"), "excluzions.exclusion", R"(["Facades"])"));
	}

	void RunningWEDTests::linesAreCopied()									// from one taxiway to others
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		WED_Thing * taxi = doc.Find("Taxi"), * marked = doc.Find("Marked"), * mixed = doc.Find("Mixed");
		const string name = "Line Attributes";
		auto lines = [&](WED_Thing * t) { return CellOf(t, name).val.set_val; };
		const PropertyVal_t one = CellOf(marked, name).val, two = CellOf(mixed, name).val;
		QCOMPARE(one.set_val, set<int>({ 0, line_SolidYellow }));			// shown as one line
		QCOMPARE(two.set_val, set<int>({ line_SolidYellow, line_BrokenYellow }));

		PropertyVal_t three = two;								// which one is meant?
		three.set_val.insert(0);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(!WED_WriteProperty({ taxi, marked }, name, two));
			QVERIFY(!WED_WriteProperty({ taxi, marked }, name, three));
		}), QStringList());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QVERIFY(!doc.d->IsDirty());

		const vector<vector<WED_Thing *>> targets = { { taxi }, { mixed }, { taxi, taxi, mixed }, { taxi, taxi->GetNthChild(0) }, { taxi->GetNthChild(0), taxi } };
		for (const vector<WED_Thing *>& all : targets)
		{
			QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty(all, name, one)); }), QStringList("Change Line Attributes"));
			for (WED_Thing * t : all) QCOMPARE(lines(t), set<int>({ line_SolidYellow }));		// on all of its sides
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		}

		// What reads the same already stays as it is, the source too. The line alone fills all sides.
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!WED_WriteProperty({ marked }, name, one)); }), QStringList());
		QCOMPARE(lines(marked), one.set_val);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ marked, taxi }, name, one)); }), QStringList("Change Line Attributes"));
		QCOMPARE(lines(marked), one.set_val);
		QCOMPARE(lines(taxi), set<int>({ line_SolidYellow }));
		doc.w->HandleCommand(gui_Undo);
		PropertyVal_t alone = one;
		alone.set_val.erase(0);
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ marked }, name, alone)); }), QStringList("Change Line Attributes"));
		QCOMPARE(lines(marked), set<int>({ line_SolidYellow }));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
	}

	void RunningWEDTests::writeRespectsRules()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").constData()), string());
		RouteOnRunway(doc);
		WED_Thing * ring = doc.Find("Hangar")->GetNthChild(0), * photo = doc.Find("photo"), * world = WED_GetWorld(doc.d);
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		const PropertyVal_t yes = [] { PropertyVal_t v; v.prop_kind = prop_Bool; v.int_val = 1; return v; }();
		const PropertyVal_t text = [] { PropertyVal_t v; v.prop_kind = prop_String; v.string_val = "New"; return v; }();
		PropertyVal_t size = CellOf(route, "Size").val;
		QCOMPARE(size.int_val, int(width_E));
		size.int_val = width_A;

		for (const char * name : { "Locked", "Hidden" })
		{
			const WED_PropertyCell cell = CellOf(ring, name);
			QVERIFY(!cell.can_edit && cell.inherited && !cell.val.int_val);
			QVERIFY(CellOf(doc.Find("Hangar"), name).can_edit && !CellOf(doc.Find("Hangar"), name).inherited);
			QVERIFY(!CellOf(world, name).can_edit);
		}
		QVERIFY(photo->FindProperty("Decal") != -1);
		WED_PropertyCell cell;
		QVERIFY(!WED_ReadProperty(photo, "Decal", cell) && cell.index == -1);
		const vector<string> names = WED_PropertyNames({ photo });
		QVERIFY(std::count(names.begin(), names.end(), "Resource") && !std::count(names.begin(), names.end(), "Decal"));
		QVERIFY(!CellOf(route, "Name").can_edit && !CellOf(route, "Size").can_edit);

		doc.d->Save();
		const string before = doc.Content();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(!WED_WriteProperty({ ring, world }, "Locked", yes));
			QVERIFY(!WED_WriteProperty({ ring, world }, "Hidden", yes));
			QVERIFY(!WED_WriteProperty({ photo }, "Decal", text));
			QVERIFY(!WED_WriteProperty({ route, sign, world }, "Name", text));		// the sign's is of another kind
			QVERIFY(!WED_WriteProperty({ route }, "Size", size));
			QVERIFY(!WED_WriteProperty({ route }, "Class", text));
			QVERIFY(!WED_WriteProperty({ route }, "No such thing", text));
		}), QStringList());
		QVERIFY(doc.Content() == before && !doc.d->IsDirty());

		QVERIFY(WED_WriteProperty({ WED_GetCurrentAirport(doc.d) }, "Hidden", yes));		// counts for all that is in it
		QVERIFY(CellOf(doc.Find("Hangar"), "Hidden").inherited && !CellOf(doc.Find("Hangar"), "Locked").inherited);
		QVERIFY(WED_WriteProperty({ doc.Find("Hangar") }, "Hidden", yes));
		QVERIFY(!CellOf(doc.Find("Hangar"), "Hidden").inherited && CellOf(ring, "Hidden").inherited);
	}

	QString	RunningWEDTests::PlainTip(const QAbstractItemModel& model, const QModelIndex& at)		// as one reads it
	{
		return QTextDocumentFragment::fromHtml(model.data(at, Qt::ToolTipRole).toString()).toPlainText();
	}

	void RunningWEDTests::propertyModel()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Shut", Towers(1, "In")) + "]").c_str()), string());
		RouteOnRunway(doc);
		WED_SetProperty(doc.Find("Shut"), "Hidden", 1);
		WED_Thing * runway = doc.Find("09/27"), * hangar = doc.Find("Hangar"), * tower = doc.Find("In0"), * apt = WED_GetCurrentAirport(doc.d);
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		QVERIFY(!model.rowCount() && !model.columnCount());
		SelectAt(doc, {});
		QVERIFY(!model.WouldChange());
		model.Fill();
		QVERIFY(!model.rowCount() && !model.columnCount());

		// In the order of the tree, not in that of the selection or the IDs
		SelectAt(doc, { hangar, runway });
		QVERIFY(model.WouldChange() && !model.columnCount());
		model.Fill();
		QVERIFY(!model.WouldChange());
		QCOMPARE(model.columnCount(), 2);
		QVERIFY(model.GetID(0) == runway->GetID() && model.GetID(1) == hangar->GetID());
		const vector<string> names = WED_PropertyNames({ runway, hangar });
		QCOMPARE(model.rowCount(), int(names.size()));
		int empty = 0, checks = 0, units = 0;
		for (int row = 0; row < model.rowCount(); ++row)
		{
			QCOMPARE(model.GetName(row), names[row]);
			QCOMPARE(model.headerData(row, Qt::Vertical).toString(), QString::fromStdString(names[row]));
			for (int column = 0; column < 2; ++column)
			{
				WED_Thing * t = column ? hangar : runway;
				const QModelIndex at = model.index(row, column);
				QVERIFY(model.Find(t->GetID(), names[row]) == at && model.GetThing(at) == t);
				WED_PropertyCell cell, own;
				const bool has = WED_ReadProperty(t, names[row], cell);
				QCOMPARE(model.GetCell(at, own), has);
				if (!has)
				{
					++empty;
					QCOMPARE(at.flags(), Qt::NoItemFlags);
					for (int role : { Qt::DisplayRole, Qt::EditRole, Qt::ToolTipRole, Qt::CheckStateRole }) QVERIFY(!at.data(role).isValid());
					continue;
				}
				QCOMPARE(own.index, cell.index);
				const bool yes_no = cell.info.prop_kind == prop_Bool;
				QCOMPARE(at.data(Qt::CheckStateRole).isValid(), yes_no);
				QCOMPARE(at.data().isValid(), !yes_no);
				QCOMPARE(at.data().toString(), QString::fromStdString(WED_PropertyText(t, cell, true)));
				QCOMPARE(at.data(Qt::EditRole).toString(), QString::fromStdString(WED_PropertyText(t, cell, false)));
				QCOMPARE(PlainTip(model, at), at.data().toString());
				QCOMPARE(at.flags().testFlag(Qt::ItemIsUserCheckable), yes_no && cell.can_edit);
				QCOMPARE(at.flags().testFlag(Qt::ItemIsEditable), !yes_no && cell.can_edit);
				QVERIFY(at.flags().testFlag(Qt::ItemIsEnabled));
				checks += yes_no;
				units += at.data() != at.data(Qt::EditRole);
			}
		}
		QVERIFY(empty > 5 && checks > 3 && units > 1);
		QVERIFY(!model.Find(tower->GetID(), "Name").isValid() && !model.Find(runway->GetID(), "No such thing").isValid());

		// The name of the route is the runway's
		SelectAt(doc, { runway, route, sign, tower });
		model.Fill();
		QCOMPARE(model.columnCount(), 4);
		auto at = [&](WED_Thing * t, const char * name) { return model.Find(t->GetID(), name); };
		QVERIFY(at(runway, "Name").flags().testFlag(Qt::ItemIsEditable) && !at(route, "Name").flags().testFlag(Qt::ItemIsEditable));
		for (auto& [t, title] : { pair(runway, "09/27"), pair(route, "09/27"), pair(sign, "{@R}09-27"), pair(tower, "In0") })
			QCOMPARE(model.headerData(at(t, "Name").column(), Qt::Horizontal).toString(), QString(title));

		// A group above it is hidden, but not locked
		QCOMPARE(at(tower, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QCOMPARE(at(tower, "Locked").data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
		QCOMPARE(at(runway, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
		WED_SetProperty(tower, "Hidden", 1);
		QCOMPARE(at(tower, "Hidden").data(Qt::CheckStateRole).toInt(), int(Qt::Checked));

		// Text that looks like HTML is text
		tower->StartCommand("Name");
		tower->SetName("<b>A</b>  & B");
		tower->CommitCommand();
		QCOMPARE(at(tower, "Name").data().toString(), QString("<b>A</b>  & B"));
		QCOMPARE(PlainTip(model, at(tower, "Name")).replace(QChar::Nbsp, ' '), QString("<b>A</b>  & B"));

		// What has no row in the tree has a column too. Rings can't be locked.
		WED_Thing * chain = doc.Find("Taxi")->GetNthChild(0), * node = chain->GetNthChild(2);
		SelectAt(doc, { node, chain, apt });
		model.Fill();
		QCOMPARE(model.columnCount(), 3);
		QVERIFY(model.GetID(0) == apt->GetID() && model.GetID(1) == chain->GetID() && model.GetID(2) == node->GetID());
		QVERIFY(at(node, "latitude").data().isValid());
		QCOMPARE(at(chain, "Locked").data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QVERIFY(!at(chain, "Locked").flags().testFlag(Qt::ItemIsUserCheckable));

		// Something else is selected: nothing of the model has changed until it is filled
		SelectAt(doc, {});
		QCOMPARE(model.columnCount(), 3);
		model.Fill();
		QVERIFY(!model.rowCount() && !model.columnCount());
		SelectAt(doc, { apt });
		model.Fill();
		QCOMPARE(model.columnCount(), 1);

		// The same object with one property more
		const int rows = model.rowCount();
		QVERIFY(!at(apt, "City|Locality").isValid());
		apt->StartCommand("Metadata");
		static_cast<WED_Airport *>(apt)->AddMetaDataKey("city", "Delft");
		apt->CommitCommand();
		QVERIFY(model.WouldChange());
		model.Fill();
		QCOMPARE(model.rowCount(), rows + 1);
		QCOMPARE(at(apt, "City|Locality").data().toString(), QString("Delft"));
		model.Detach();
		QVERIFY(!model.rowCount() && !model.columnCount() && !model.WouldChange());
	}

	void RunningWEDTests::propertyModelWrites()
	{
		ExtraLibrary lib(LINES_LIBRARY);
		Doc doc = NewDoc();
		FILL(doc);
		WED_Thing * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.01}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.0}}]},
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Other zone"}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.02}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]},
			{"class": "WED_RoadNode", "ref": "c", "props": {"hierarchy.name": "R1", "point.latitude": 42.013, "point.longitude": -71.0}},
			{"class": "WED_RoadNode", "ref": "d", "props": {"hierarchy.name": "R2", "point.latitude": 42.014, "point.longitude": -71.0}},
			{"class": "WED_RoadEdge", "props": {"hierarchy.name": "Road", "road_edge.resource": "lib/test/roads.net", "road_edge.sub_type": 3}, "sources": ["c", "d"]},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj", "point.latitude": 42.002, "point.longitude": -71.0, "point.heading": 91.256789}}])"), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		RouteOnRunway(doc);
		WED_Thing * other_zone = doc.Find("Other zone"), * road = doc.Find("Road"), * hill = doc.Find("Hill");
		WED_Thing * runway = doc.Find("09/27"), * zone = doc.Find("Zone"), * shed = doc.Find("Shed"), * hangar = doc.Find("Hangar");
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		SelectAt(doc, { runway, zone, other_zone, road, shed, hangar, route, sign, apt, hill });
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill();
		int resets = 0;
		connect(&model, &QAbstractItemModel::modelReset, &view, [&] { ++resets; });
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		auto at = [&](WED_Thing * t, const char * name) { return model.Find(t->GetID(), name); };
		auto refused = [&](WED_Thing * t, const char * name, const QVariant& value, int role = Qt::EditRole)
		{
			QVERIFY(at(t, name).isValid());
			QCOMPARE(NewSteps(doc, [&] { QVERIFY2(!model.setData(at(t, name), value, role), qPrintable(name + (" " + value.toString()))); }), QStringList());
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			QVERIFY(!doc.d->IsDirty());
		};
		auto taken = [&](WED_Thing * t, const char * name, const QVariant& value, int role, std::function<bool(void)> good)
		{
			QVERIFY(at(t, name).isValid());
			QCOMPARE(NewSteps(doc, [&] { QVERIFY2(model.setData(at(t, name), value, role), name); }), QStringList(QString("Change ") + name));
			QVERIFY(good());
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		};
		#define MODEL_REFUSES(...)	do { refused(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		#define MODEL_TAKES(...)		do { taken(__VA_ARGS__); if (QTest::currentTestFailed()) return; } while (0)
		auto number = [&](WED_Thing * t, const char * name) { return CellOf(t, name).val.double_val; };

		// Numbers. An editor makes a point of the comma. Here it must never vanish.
		const bool feet = gIsFeet;
		auto unit = qScopeGuard([feet] { gIsFeet = feet; });
		gIsFeet = 0;
		MODEL_TAKES(runway, "Width", "50.505", Qt::EditRole, [&] { return fabs(number(runway, "Width") - 50.505) < 1e-5; });
		MODEL_TAKES(shed, "heading", "-1.5e1", Qt::EditRole, [&] { return number(shed, "heading") == -15 || number(shed, "heading") == 345; });
		for (const char * text : { "45,5", "1,234", "1,234.5", "45.5 m", "abc", "", "nan", "inf", "-inf", "1e999" }) MODEL_REFUSES(runway, "Width", QString(text));
		MODEL_REFUSES(runway, "Width", QVariant());
		MODEL_REFUSES(runway, "Width", QString("50"), Qt::DisplayRole);
		MODEL_REFUSES(runway, "Width", QString("50"), Qt::CheckStateRole);
		const char * whole = nullptr;							// a property that is a whole number
		for (const string& name : WED_PropertyNames({ apt }))
			if (CellOf(apt, name).info.prop_kind == prop_Int && CellOf(apt, name).can_edit) whole = model.GetName(at(apt, name.c_str()).row()).c_str();
		QVERIFY(whole);
		MODEL_TAKES(apt, whole, "1234", Qt::EditRole, [&] { return CellOf(apt, whole).val.int_val == 1234; });
		for (const char * text : { "1,234", "12.5", "12a", "", "99999999999" }) MODEL_REFUSES(apt, whole, QString(text));

		// Texts
		MODEL_TAKES(hangar, "Name", "Halle \u00fc", Qt::EditRole, [&] { return hangar == doc.Find("Halle \xc3\xbc"); });
		MODEL_TAKES(sign, "Name", "{@Y}B", Qt::EditRole, [&] { return CellOf(sign, "Name").val.string_val == "{@Y}B"; });
		MODEL_REFUSES(hangar, "Name", QString("Hangar"));				// is that already
		MODEL_REFUSES(hangar, "Name", 5);
		MODEL_REFUSES(route, "Name", QString("Main"));				// can't be edited

		// Choices
		const int concrete = ValueFor(runway, "Surface", QStringList("Concrete")).int_val, facades = ValueFor(zone, "Exclusions", QStringList("Facades")).int_val;
		MODEL_TAKES(runway, "Surface", concrete, Qt::EditRole, [&] { return CellOf(runway, "Surface").val.int_val == concrete; });
		for (const QVariant& wrong : { QVariant("Concrete"), QVariant("52"), QVariant(2.7), QVariant(true), QVariant(facades), QVariant() }) MODEL_REFUSES(runway, "Surface", wrong);
		QCOMPARE(CellOf(road, "Type").info.prop_kind, int(prop_RoadType));
		MODEL_TAKES(road, "Type", 5, Qt::EditRole, [&] { return CellOf(road, "Type").val.int_val == 5; });
		for (const QVariant& wrong : { QVariant("5"), QVariant(5.2), QVariant(true) }) MODEL_REFUSES(road, "Type", wrong);
		MODEL_TAKES(zone, "Exclusions", QVariantList { facades }, Qt::EditRole, [&] { return CellOf(zone, "Exclusions").val.set_val == set<int>({ facades }); });
		MODEL_TAKES(zone, "Exclusions", QVariantList(), Qt::EditRole, [&] { return CellOf(zone, "Exclusions").val.set_val.empty(); });
		MODEL_REFUSES(zone, "Exclusions", facades);
		MODEL_REFUSES(zone, "Exclusions", QString("Facades"));
		for (const QVariant& wrong : { QVariant("x"), QVariant(QString::number(facades)), QVariant(facades + 0.2), QVariant(true), QVariant(concrete) })
			MODEL_REFUSES(zone, "Exclusions", QVariantList({ facades, wrong }));

		// A file
		MODEL_TAKES(hill, "Resource", "other.tif", Qt::EditRole, [&] { return CellOf(hill, "Resource").val.string_val == "other.tif"; });
		MODEL_REFUSES(hill, "Resource", 5);

		// Yes and no
		MODEL_TAKES(hangar, "Locked", Qt::Checked, Qt::CheckStateRole, [&] { return CellOf(hangar, "Locked").val.int_val == 1; });
		MODEL_REFUSES(hangar, "Locked", Qt::Unchecked, Qt::CheckStateRole);
		MODEL_REFUSES(hangar, "Locked", Qt::PartiallyChecked, Qt::CheckStateRole);
		for (const QVariant& wrong : { QVariant(true), QVariant(2.7), QVariant("52"), QVariant(3), QVariant() })
		{
			MODEL_REFUSES(hangar, "Locked", wrong, Qt::CheckStateRole);
			if (wrong.isValid()) MODEL_REFUSES(hangar, "Locked", wrong, WED_PropertyModel::AllRole);
		}
		MODEL_REFUSES(hangar, "Locked", Qt::Checked);				// not a text

		// All columns, one step. An invalid value is the exact one of the cell, also if that can't be edited itself. Other kinds stay as they are.
		MODEL_TAKES(hangar, "Locked", Qt::Checked, WED_PropertyModel::AllRole, [&]
		{
			for (WED_Thing * t : { runway, zone, other_zone, road, shed, hangar, route, sign, apt, hill }) if (!CellOf(t, "Locked").val.int_val) return false;
			return true;
		});
		MODEL_TAKES(shed, "heading", QVariant(), WED_PropertyModel::AllRole, [&] { return number(sign, "heading") == number(shed, "heading") && fabs(number(sign, "heading") - 91.256789) < 1e-9; });
		MODEL_TAKES(route, "Name", QVariant(), WED_PropertyModel::AllRole, [&] { return CellOf(hangar, "Name").val.string_val == "09/27" && CellOf(sign, "Name").val.string_val == "{@R}09-27"; });
		MODEL_TAKES(zone, "Exclusions", QVariant(), WED_PropertyModel::AllRole, [&] { return CellOf(other_zone, "Exclusions").val.set_val == CellOf(zone, "Exclusions").val.set_val; });
		MODEL_REFUSES(runway, "Width", QVariant(), WED_PropertyModel::AllRole);		// no other has it
		MODEL_REFUSES(runway, "Width", QString("1,234"), WED_PropertyModel::AllRole);

		// Partly checked is no value, also where it would be a change
		QVERIFY(model.setData(at(hangar, "Locked"), Qt::Checked, Qt::CheckStateRole));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!model.setData(at(hangar, "Locked"), Qt::PartiallyChecked, Qt::CheckStateRole)); }), QStringList());
		QCOMPARE(CellOf(hangar, "Locked").val.int_val, 1);
		doc.w->HandleCommand(gui_Undo);

		// Nothing is written while something else asks
		bool nested = true;
		sWhileAsked = [&] { nested = model.setData(at(hangar, "Name"), "Nested", Qt::EditRole); };
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		MODEL_TAKES(runway, "Name", "Main", Qt::EditRole, [&] { return doc.Find("Main") && doc.Find("Hangar"); });
		QVERIFY(!nested);

		// A name that isn't valid UTF-8 is still the same after its editor was open, and is copied as it is
		const string odd = "Caf\xe9";
		hangar->StartCommand("Name");
		hangar->SetName(odd);
		hangar->CommitCommand();
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(!model.setData(at(hangar, "Name"), at(hangar, "Name").data(Qt::EditRole), Qt::EditRole)); }), QStringList());
		QVERIFY(CellOf(hangar, "Name").val.string_val == odd);
		QVERIFY(model.setData(at(hangar, "Name"), at(hangar, "Name").data(Qt::EditRole), WED_PropertyModel::AllRole));
		QVERIFY(CellOf(shed, "Name").val.string_val == odd && CellOf(hangar, "Name").val.string_val == odd);
		QCOMPARE(resets, 0);									// it never fills itself
	}

	void RunningWEDTests::propertyModelIsSound()								// also between a change and the next Fill
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
		auto look = [&]											// at all of it
		{
			int found = 0;
			for (int column = 0; column < model.columnCount(); ++column)
			{
				(void) model.headerData(column, Qt::Horizontal);
				for (int row = 0; row < model.rowCount(); ++row)
				{
					const QModelIndex at = model.index(row, column);
					for (int role : { Qt::DisplayRole, Qt::EditRole, Qt::ToolTipRole, Qt::CheckStateRole }) found += at.data(role).isValid();
					found += at.flags() != Qt::NoItemFlags;
				}
			}
			return found;
		};
		auto fill = [&](int columns)
		{
			look();
			model.Fill();
			QCOMPARE(model.columnCount(), columns);
			QVERIFY(!model.WouldChange());
			QCOMPARE(look() > 0, columns > 0);
		};
		vector<WED_Thing *> all;
		AllIn(WED_GetWorld(doc.d), all);
		SelectAt(doc, all);
		fill(all.size());
		SelectThings(doc, { "Hangar", "09/27", "Tower" });
		fill(3);
		QVERIFY(model.setData(model.Find(doc.Find("Tower")->GetID(), "Name"), "Mast"));
		fill(3);
		doc.w->HandleCommand(gui_Undo);
		fill(3);
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(model.columnCount() == 3 && !look());			// all gone
		QVERIFY(!model.GetThing(model.index(0, 0)) && !model.setData(model.index(0, 0), "New"));
		fill(0);
		doc.w->HandleCommand(gui_Undo);
		fill(3);
		doc.w->HandleCommand(gui_Redo);
		QVERIFY(model.columnCount() == 3 && !look());
		fill(0);
		doc.w->HandleCommand(gui_Undo);
		doc.w->HandleCommand(gui_Undo);
		model.Fill();
		look();
		model.Detach();
		QVERIFY(!look() && !model.columnCount());
	}
	#define SHOW(table)	do { Show(table); if (QTest::currentTestFailed()) return; } while (0)

	void RunningWEDTests::paleTextHasColorOfTable()								// the box round it gets its palette later when the desktop changes from light to dark
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectAt(doc, { doc.Find("09/27") });
		PropertyTable t(doc, QSize(400, 700));
		SHOW(t);
		QPalette colors = t.table->palette();
		for (QPalette::ColorRole role : { QPalette::Base, QPalette::AlternateBase }) colors.setColor(role, Qt::white);
		colors.setColor(QPalette::Text, Qt::red);
		t.table->setPalette(colors);
		t.table->setCurrentIndex(QModelIndex());
		auto strongest = [&](const char * name)					// how far the text is from white
		{
			const QRect cell = t.table->visualRect(t.Find(name)).adjusted(2, 2, -2, -2);
			const QImage image = t.table->viewport()->grab(cell).toImage();
			QColor most = Qt::white;
			for (int y = 0; y < image.height(); ++y)
				for (int x = 0; x < image.width(); ++x)
					if (image.pixelColor(x, y).green() < most.green()) most = image.pixelColor(x, y);
			return most;
		};
		const QColor normal = strongest("Name"), pale = strongest("Class");
		QVERIFY2(normal.red() > 200 && normal.green() < 80, qPrintable(normal.name()));
		QVERIFY2(pale.red() > 200 && pale.green() > normal.green() + 40 && pale.green() < 180, qPrintable(pale.name()));
	}

	void RunningWEDTests::openedFieldSavesNothing_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("text");						// in the field
		QTest::addColumn<QString>("end");
		for (const char * end : { "Return", "Tab", "click elsewhere", "Escape", "same text, Return" })
		{
			QTest::addRow("number, %s", end) << "Width" << "45.12" << end;
			QTest::addRow("name, %s", end) << "Name" << QString("Caf") + QChar(QChar::ReplacementCharacter) << end;
		}
		QTest::newRow("feet") << "Width" << "148.04" << "Return";
	}
	void RunningWEDTests::openedFieldSavesNothing()							// the number has more digits than one sees, and the name a byte that isn't UTF-8
	{
		QFETCH(QString, name);
		QFETCH(QString, text);
		QFETCH(QString, end);
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		WED_Thing * runway = doc.Find("09/27");
		QVERIFY(WED_WriteProperty({ runway }, "Width", ValueFor(runway, "Width", 45.1234)));
		WED_Thing * hangar = doc.Find("Hangar");
		hangar->StartCommand("Name");
		hangar->SetName("Caf\xe9");
		hangar->CommitCommand();
		SelectAt(doc, { name == "Name" ? hangar : runway });
		gIsFeet = QTest::currentDataTag() == QByteArray("feet");
		doc.d->Save();
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		PropertyTable t(doc, QSize(400, 700));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell(name.toStdString());
			QVERIFY(t.Editor() && t.Editor()->hasFocus());
			QCOMPARE(t.Editor()->text(), text);
			QCOMPARE(t.Editor()->selectedText(), text);
			if (end == "click elsewhere")	t.Leave();
			else if (end.startsWith("same"))
			{
				t.Editor()->insert(text);
				t.Key(Qt::Key_Return);
			}
			else							t.Key(end == "Tab" ? Qt::Key_Tab : end == "Escape" ? Qt::Key_Escape : Qt::Key_Return);
			if (end != "Tab") QTRY_VERIFY(!t.Editor());
		}), QStringList());
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QVERIFY(!doc.d->IsDirty());
		if (end == "click elsewhere") QVERIFY(t.away->hasFocus());
		else if (end != "Tab") QVERIFY(t.table->hasFocus());
	}

	void RunningWEDTests::numbersAsTyped_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("typed");
		QTest::addColumn<QString>("end");						// "paste" stands for the way in, and Return
		QTest::addColumn<double>("value");						// the old one: no step
		QTest::addColumn<QString>("field");						// what is in the field before the end
		QTest::addColumn<bool>("stays");						// it is still open after Return
		QTest::addColumn<bool>("german");
		for (bool german : { false, true })
		{
			const char * lang = german ? "de" : "C";
			auto row = [&](const char * what) -> QTestData& { return QTest::addRow("%s, %s", what, lang); };
			row("point")				<< "Width" << "50.505" << "Return" << 50.505 << "50.505" << false << german;
			row("comma")				<< "Width" << "45,5" << "Return" << 45.5 << "45.5" << false << german;
			row("comma, pasted")		<< "Width" << "45,5" << "paste" << 45.5 << "45.5" << false << german;
			row("comma, focus")			<< "Width" << "45,5" << "focus" << 45.5 << "45.5" << false << german;
			row("comma, Tab")			<< "Width" << "45,5" << "Tab" << 45.5 << "45.5" << false << german;
			row("spaces, pasted")		<< "Width" << " 45.5\t" << "paste" << 45.5 << "45.5" << false << german;
			row("letters")				<< "Width" << "12ab" << "Return" << 12.0 << "12" << false << german;
			row("many digits")			<< "Width" << "12.3456789" << "Return" << 12.3456789 << "12.3456789" << false << german;
			row("dropped")				<< "Width" << "50" << "Escape" << 45.0 << "50" << false << german;
			row("empty, Return")		<< "Width" << "" << "Return" << 45.0 << "" << true << german;
			row("empty, focus")			<< "Width" << "" << "focus" << 45.0 << "" << false << german;
			row("sign only, Return")	<< "Width" << "-" << "Return" << 45.0 << "-" << true << german;
			row("whole")				<< "End Layer" << "2" << "Return" << 2.0 << "2" << false << german;
			row("whole, letters")		<< "End Layer" << "1ab" << "Return" << 1.0 << "1" << false << german;
			row("whole, point")			<< "End Layer" << "2.9" << "Return" << 2.0 << "2.9" << false << german;
			row("whole, comma")			<< "End Layer" << "2,9" << "Return" << 2.0 << "2.9" << false << german;
			row("whole, comma, focus")	<< "End Layer" << "2,9" << "focus" << 2.0 << "2.9" << false << german;
			row("whole, spaces, pasted")	<< "End Layer" << " 2 " << "paste" << 2.0 << "2" << false << german;
			row("whole, negative")		<< "End Layer" << "-12.9" << "Return" << -12.0 << "-12.9" << false << german;
			row("whole, only a fraction")	<< "End Layer" << "0.5" << "Return" << 0.0 << "0.5" << false << german;
			row("whole, too large")		<< "End Layer" << "2147483648" << "Return" << 0.0 << "2147483648" << true << german;
		}
	}
	void RunningWEDTests::numbersAsTyped()
	{
		QFETCH(QString, name);
		QFETCH(QString, typed);
		QFETCH(QString, end);
		QFETCH(double, value);
		QFETCH(QString, field);
		QFETCH(bool, stays);
		QFETCH(bool, german);
		auto unit = qScopeGuard([feet = gIsFeet, locale = QLocale()] { gIsFeet = feet; QLocale::setDefault(locale); });
		gIsFeet = 0;
		QLocale::setDefault(german ? QLocale(QLocale::German, QLocale::Germany) : QLocale::c());
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		WED_Thing * thing = doc.Find(name == "Width" ? "09/27" : "Road");
		SelectAt(doc, { thing });
		PropertyTable t(doc, QSize(400, 700));
		SHOW(t);
		auto now = [&] { const WED_PropertyCell c = CellOf(thing, name.toStdString()); return c.info.prop_kind == prop_Int ? c.val.int_val : c.val.double_val; };
		const double before = now();
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell(name.toStdString());
			QVERIFY(t.Editor());
			if (end == "paste")
			{
				QGuiApplication::clipboard()->setText(typed);
				t.Key(Qt::Key_V, Qt::ControlModifier);
			}
			else if (typed.isEmpty())	t.Key(Qt::Key_Delete);
			else						t.Type(typed.toLatin1().constData());
			QCOMPARE(t.Editor()->text(), field);
			if (end == "focus")			t.Leave();
			else						t.Key(end == "Tab" ? Qt::Key_Tab : end == "Escape" ? Qt::Key_Escape : Qt::Key_Return);
			QTest::qWait(50);									// Qt saves from the event loop
			if (end != "Tab") QCOMPARE(t.Editor() != nullptr, stays);
			if (stays) QCOMPARE(t.Editor()->text(), field);
			if (stays) t.Key(Qt::Key_Escape);
		}), fabs(value - before) < 1e-6 ? QStringList() : QStringList("Change " + name));
		QVERIFY2(fabs(now() - value) < 1e-6, qPrintable(QString::number(now(), 'g', 12)));
	}

	void RunningWEDTests::checkBoxCells()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), ("[" + GroupOf("Shut", Towers(1, "In")) + "]").c_str()), string());
		WED_SetProperty(doc.Find("Shut"), "Hidden", 1);
		WED_Thing * hangar = doc.Find("Hangar"), * ring = hangar->GetNthChild(0), * tower = doc.Find("In0");
		SelectAt(doc, { hangar, ring, tower });
		PropertyTable t(doc, QSize(700, 500));
		SHOW(t);
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const int h = column(hangar), r = column(ring), in = column(tower);
		QWindow * w = t.window.windowHandle();
		const QStringList none, locked("Change Locked");
		auto key = [&](QEvent::Type type, bool repeat) { qt_handleKeyEvent(w, type, Qt::Key_Space, Qt::NoModifier, " ", repeat); };

		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked", h); }), locked);
		QVERIFY(IsSet(hangar, "Locked") && !t.Editor());
		QCOMPARE(t.Current(), string("Locked"));
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), locked);
		QVERIFY(!IsSet(hangar, "Locked"));
		QCOMPARE(NewSteps(doc, [&]
		{
			key(QEvent::KeyPress, false);
			for (int n = 0; n < 3; ++n) key(QEvent::KeyPress, true);
			key(QEvent::KeyRelease, false);
		}), locked);
		QVERIFY(IsSet(hangar, "Locked"));
		QCOMPARE(t.Current(), string("Locked"));

		// Both clicks of a double click count, as in the tree
		QCOMPARE(NewSteps(doc, [&] { QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Locked", h)); }), locked + locked);
		QVERIFY(IsSet(hangar, "Locked"));

		// Beside the box, and what isn't a click on one cell
		const QPoint box = t.At("Locked", h), other = t.At("Hidden", h), beside = box + QPoint(60, 0);
		QCOMPARE(t.table->indexAt(t.table->viewport()->mapFrom(&t.window, beside)), t.Find("Locked", h));
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, beside);
			for (const QPoint& to : { other, beside })
			{
				QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box);
				QTest::mouseMove(w, to);
				QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, to);
			}
			QTest::mouseClick(w, Qt::RightButton, Qt::NoModifier, box);
		}), none);

		// The rings of a polygon stay as they are. Of what only a group above has the thing gets its own, as in the tree.
		QCOMPARE(NewSteps(doc, [&]
		{
			for (const char * name : { "Locked", "Hidden" })
			{
				t.Cell(name, r);
				t.Key(Qt::Key_Space);
			}
		}), none);
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Hidden", in); }), QStringList("Change Hidden"));
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::Checked));
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), QStringList("Change Hidden"));
		QCOMPARE(t.Find("Hidden", in).data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));
	}

	void RunningWEDTests::keysInTheTable()
	{
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_Runway", "props": {"hierarchy.name": "13/31", "line.width": 30.0, "runway.surface": "Asphalt"}, "children": [
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
				{"class": "WED_RunwayNode", "props": {"point.latitude": 42.02, "point.longitude": -70.99}}]}])"), string());
		SelectThings(doc, { "13/31", "09/27" });
		PropertyTable t(doc, QSize(500, 250));
		SHOW(t);
		const int f2 = APL ? Qt::Key_Return : Qt::Key_F2;
		QWindow * w = t.window.windowHandle();
		auto in_view = [&] { return t.table->viewport()->rect().contains(t.table->visualRect(t.table->currentIndex())); };
		auto is_current = [&](const char * name, int column) { return t.table->currentIndex() == t.Find(name, column) && t.table->selectionModel()->selectedIndexes() == QModelIndexList({ t.Find(name, column) }); };

		// Tab goes into the table: one sees where, also after other things were selected
		for (const QStringList& things : { QStringList({ "13/31", "09/27" }), QStringList("09/27"), QStringList({ "13/31", "09/27" }) })
		{
			SelectThings(doc, things);
			t.model->Fill();
			t.away->setFocus();
			QVERIFY(!t.table->currentIndex().isValid());
			t.Key(Qt::Key_Tab);
			QVERIFY(t.table->hasFocus() && is_current("Name", 0));
		}
		const string before = doc.Content();

		// Arrows. The current cell is marked, also after a click with Ctrl, and after Ctrl+Space.
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("Name"));
		QCOMPARE(NewSteps(doc, [&]
		{
			for (int key : { Qt::Key_Down, Qt::Key_Right, Qt::Key_Down, Qt::Key_Left }) t.Key(key);
			QVERIFY(is_current("Heading", 0));
			t.Key(Qt::Key_Up);
			QVERIFY(is_current("Length", 0));
			for (int n = 0; n < 2; ++n)
			{
				t.Cell("Length", 0, Qt::ControlModifier);
				QVERIFY(t.Editor());
				t.Key(Qt::Key_Escape);
				QVERIFY(is_current("Length", 0) && !t.Editor());
			}
			t.table->setCurrentIndex(t.Find("Class"));
			QTest::keyClick(t.table, Qt::Key_Space, Qt::ControlModifier);		// Qt would deselect it
			QVERIFY(is_current("Class", 0) && !t.Editor());
			QTest::qWait(QApplication::keyboardInputInterval() + 50);			// that was the first letter of a search
			t.Key(Qt::Key_A);													// not to be edited: Qt searches the column, for "Asphalt"
			QVERIFY(is_current("Surface", 0) && !t.Editor());
		}), QStringList());

		// F2 and a letter scroll to the cell before one types into it
		QScrollBar * bar = t.table->verticalScrollBar();
		QVERIFY(bar->maximum() > 5);
		for (bool letter : { false, true })
		{
			t.table->setCurrentIndex(t.Find("Width", 1));
			bar->setValue(bar->maximum());
			QVERIFY(!in_view());
			if (letter)	t.Type("5");
			else		t.Key(f2);
			QVERIFY(t.Editor() && t.Editor()->hasFocus() && in_view());
			QCOMPARE(t.Editor()->geometry(), t.table->visualRect(t.table->currentIndex()));
			QCOMPARE(t.Editor()->text(), letter ? QString("5") : t.Find("Width", 1).data(Qt::EditRole).toString());
			t.Key(Qt::Key_Escape);
			QVERIFY(!t.Editor() && t.table->hasFocus());
		}

		// Moved away from a cell, no click: nothing opens
		QCOMPARE(NewSteps(doc, [&]
		{
			const QPoint from = t.At("Width"), to = t.At("Width", 1);
			QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, from);
			QTest::mouseMove(w, to);
			QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, to);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QVERIFY(!t.Editor());
			QTest::mouseClick(w, Qt::RightButton, Qt::NoModifier, from);
			QVERIFY(!t.Editor() && is_current("Width", 0));
		}), QStringList());

		// A double click is one edit
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Width"));
			QPointer<QLineEdit> editor(t.Editor());
			QVERIFY(editor);
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QVERIFY(editor && t.Editor() == editor && editor->hasFocus());
			t.Key(Qt::Key_Escape);
		}), QStringList());
		QVERIFY(doc.Content() == before);

		// Tab saves and goes to the next object, then to the next row, and Shift+Tab back. It stops at a check box.
		t.Cell("Width");
		t.Type("50");
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Tab); }), QStringList("Change Width"));
		QVERIFY(is_current("Width", 1) && t.Editor() && t.Editor()->hasFocus());
		QCOMPARE(t.Editor()->selectedText(), t.Find("Width", 1).data(Qt::EditRole).toString());
		t.Key(Qt::Key_Backtab, Qt::ShiftModifier);
		QVERIFY(is_current("Width", 0) && t.Editor());
		t.Key(Qt::Key_Escape);
		t.Cell("Roughness", 1);
		t.Key(Qt::Key_Tab);
		QVERIFY(is_current("Centerline Lights", 0) && !t.Editor() && t.table->hasFocus());
		QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space); }), QStringList("Change Centerline Lights"));

		// Another cell while a value is typed: that is saved, and the other one opens
		t.Cell("Width");
		t.Type("60");
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Width", 1); }), QStringList("Change Width"));
		QVERIFY(is_current("Width", 1) && t.Editor() && t.Editor()->hasFocus());
		QCOMPARE(t.Find("Width").data(Qt::EditRole).toString(), QString("60.00"));
		t.Key(Qt::Key_Escape);

		// A change from outside doesn't take what is typed
		t.Cell("Width");
		t.Type("70");
		emit t.model->dataChanged(t.Find("Width"), t.Find("Width"));
		QCOMPARE(t.Editor()->text(), QString("70"));
		t.Key(Qt::Key_Escape);

		// Larger text, as when the user changes that of the system
		const int row = t.table->rowHeight(0), width = t.table->columnWidth(0);
		QFont font = t.table->font();
		font.setPointSizeF(font.pointSizeF() * 2);
		t.table->setFont(font);
		QCOMPARE(t.table->rowHeight(0), t.table->fontMetrics().height() + 8);
		QVERIFY(t.table->rowHeight(0) > row && t.table->columnWidth(0) > width);
	}

	void RunningWEDTests::pressEndsEditThatAsks()							// in the table. The release goes to the question, and the box changes all the same, once.
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const QPoint box = t.At("Locked");
		bool kept = false;
		sWhileAsked = [&]
		{
			QPointer<QLineEdit> editor(t.Editor());
			QDialog question(&t.window);
			QTimer::singleShot(100, &question, [&]
			{
				QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, box);
				if (editor) t.table->closeEditor(editor, QAbstractItemDelegate::NoHint);	// as Qt does if Return has begun the write
				kept = editor && !editor->isHidden();
				question.accept();
			});
			question.exec();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		t.Cell("Name");
		t.Type("Main");
		QCOMPARE(NewSteps(doc, [&] { QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box); }), QStringList({ "Change Name", "Change Locked" }));
		QVERIFY(kept && doc.Find("Main") && IsSet(doc.Find("Main"), "Locked") && !t.Editor());
		sWhileAsked = nullptr;
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked"); }), QStringList("Change Locked"));
	}

	void RunningWEDTests::endCellEdit()
	{
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		WED_Thing * runway = doc.Find("09/27");
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		auto width = [&] { return CellOf(runway, "Width").val.double_val; };
		QVERIFY(!WED_GetCellEditor(t.table) && !WED_EndCellEdit(t.table, true) && !WED_EndCellEdit(t.table, false));

		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Width");
			t.Type("50");
			QVERIFY(t.Editor());
			QCOMPARE(WED_GetCellEditor(t.table), static_cast<QWidget *>(t.Editor()));
			QVERIFY(WED_EndCellEdit(t.table, true));
			QCOMPARE(width(), 50.0);							// not only from the event loop
			QVERIFY(!t.Editor() && !WED_GetCellEditor(t.table) && t.table->hasFocus());
			QVERIFY(!WED_EndCellEdit(t.table, true));
		}), QStringList("Change Width"));
		for (const char * typed : { "60", "", "-", "same" })	// dropped, no number, and only looked at
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("Width");
				if (!*typed)						t.Key(Qt::Key_Delete);
				else if (typed != string("same"))	t.Type(typed);
				QVERIFY(WED_EndCellEdit(t.table, typed != string("60")));
				QVERIFY(!t.Editor());
			}), QStringList());
		QCOMPARE(width(), 50.0);

		// A sign, in its popup
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@Y}C", "point.latitude": 42.011, "point.longitude": -71.001}}])"), string());
		WED_Thing * sign = doc.Find("{@Y}C");
		SelectThings(doc, { "{@Y}C" });
		t.model->Fill();
		for (bool save : { false, true })
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.Pops([&] { t.Cell("Name"); }));
				t.TypeSign("D");
				QVERIFY(WED_EndCellEdit(t.table, save));
				QCOMPARE(CellOf(sign, "Name").val.string_val, string(save ? "{@Y}CD" : "{@Y}C"));
				QVERIFY(!t.List() && !WED_GetCellEditor(t.table));
				QVERIFY(t.IsClosed());
			}), save ? QStringList("Change Name") : QStringList());

		// In the tree
		Hierarchy tree(doc);
		Front(doc);
		tree.Edit("Hangar");
		doc.Type("Shed");
		QCOMPARE(WED_GetCellEditor(tree.list), static_cast<QWidget *>(tree.Editor()));
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(WED_EndCellEdit(tree.list, true));
			QVERIFY(doc.Find("Shed") && !tree.Editor() && !WED_EndCellEdit(tree.list, true));
		}), QStringList("Change Name"));

		// An editor that is no text field, in a view of Qt
		QTableView plain;
		QStandardItemModel numbers(1, 1);
		numbers.setData(numbers.index(0, 0), 5);
		plain.setModel(&numbers);
		plain.setCurrentIndex(numbers.index(0, 0));
		plain.edit(numbers.index(0, 0));
		QSpinBox * box = qobject_cast<QSpinBox *>(WED_GetCellEditor(&plain));
		QVERIFY(box);
		box->setValue(7);
		QVERIFY(WED_EndCellEdit(&plain, true));
		QCOMPARE(numbers.index(0, 0).data().toInt(), 7);
	}

	void RunningWEDTests::keysThatLeaveAField_data()
	{
		QTest::addColumn<int>("key");
		QTest::addColumn<QString>("typed");
		QTest::addColumn<bool>("saves");
		QTest::addColumn<bool>("stays");
		const std::pair<const char *, int> keys[] = { { "Down", Qt::Key_Down }, { "Up", Qt::Key_Up }, { "PageDown", Qt::Key_PageDown }, { "PageUp", Qt::Key_PageUp } };
		for (auto& [name, key] : keys)
		{
			const bool caret = APL && (key == Qt::Key_Down || key == Qt::Key_Up);		// there they go to the end or the start of the text
			QTest::addRow("%s", name) << key << "50" << !caret << caret;
			QTest::addRow("%s, no number", name) << key << "-" << false << caret;
		}
		QTest::newRow("Tab, no number") << int(Qt::Key_Tab) << "-" << false << true;
		QTest::newRow("Backtab, no number") << int(Qt::Key_Backtab) << "-" << false << true;
	}
	void RunningWEDTests::keysThatLeaveAField()
	{
		QFETCH(int, key);
		QFETCH(QString, typed);
		QFETCH(bool, saves);
		QFETCH(bool, stays);
		auto unit = qScopeGuard([feet = gIsFeet] { gIsFeet = feet; });
		gIsFeet = 0;
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Width");
			t.Type(typed.toLatin1().constData());
			t.Key(key, key == Qt::Key_Backtab ? Qt::ShiftModifier : Qt::NoModifier);
			QTest::qWait(50);
			QCOMPARE(t.Editor() != nullptr, stays);
			QCOMPARE(t.Current() == "Width", stays);
			if (stays)
			{
				QCOMPARE(t.Editor()->text(), typed);
				t.Key(Qt::Key_Escape);
				QTRY_VERIFY(!t.Editor());
			}
		}), saves ? QStringList("Change Width") : QStringList());
		QCOMPARE(CellOf(doc.Find("09/27"), "Width").val.double_val, saves ? 50.0 : 45.0);
	}

	void RunningWEDTests::applyToAll()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, RunwayInUse().c_str()), string());
		QCOMPARE(AddTo(apt, R"([{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Shed", "obj_placement.resource": "lib/test/shed.obj",
			"point.latitude": 42.002, "point.longitude": -71.0, "point.heading": 91.256789}}])"), string());
		RouteOnRunway(doc);
		WED_Thing * runway = doc.Find("09/27"), * taxi = doc.Find("Taxi"), * shed = doc.Find("Shed");
		WED_Thing * sign = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_AirportSign")));
		WED_Thing * route = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(IdOf(doc, "WED_TaxiRoute")));
		const vector<WED_Thing *> all = { runway, taxi, sign, shed, route };
		SelectAt(doc, all);
		PropertyTable t(doc, QSize(700, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const auto heading = [&](WED_Thing * thing) { return CellOf(thing, "heading").val.double_val; };
		const auto locked = [&] { return std::count_if(all.begin(), all.end(), [](WED_Thing * thing) { return IsSet(thing, "Locked"); }); };
		const double turned = heading(shed), straight = heading(sign);
		QVERIFY(turned != straight && fabs(turned - 91.256789) < 1e-9);
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const QStringList one("Change heading"), lock("Change Locked");
		const Qt::KeyboardModifiers none = Qt::NoModifier, ctrl = Qt::ControlModifier, alt = Qt::AltModifier;
		auto undo = [&]
		{
			WED_EndCellEdit(t.table, false);					// Tab has opened the next one
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		};
		auto type = [&](const char * text)
		{
			t.Cell("heading", column(shed));
			QVERIFY(t.Editor());
			t.Type(text);
		};

		// Keys, with a new value and with the one that is there: all its digits. That only at Return, as with Tab one goes through fields.
		const struct { int key; Qt::KeyboardModifiers m; bool all; } keys[] = { { Qt::Key_Return, none, false }, { Qt::Key_Return, ctrl, true }, { Qt::Key_Return, alt, true },
			{ Qt::Key_Enter, ctrl | Qt::KeypadModifier, true }, { Qt::Key_Tab, none, false }, { Qt::Key_Tab, ctrl, true }, { Qt::Key_Backtab, ctrl | Qt::ShiftModifier, true },
			{ Qt::Key_Backtab, Qt::ShiftModifier, false } };
		for (auto& k : keys)
		{
			QCOMPARE(NewSteps(doc, [&] { type("12.5"); t.Key(k.key, k.m); QTRY_COMPARE(heading(shed), 12.5); }), one);
			QCOMPARE(heading(sign), k.all ? 12.5 : straight);
			undo();
			const bool copies = k.all && (k.key == Qt::Key_Return || k.key == Qt::Key_Enter);
			QCOMPARE(NewSteps(doc, [&] { t.Cell("heading", column(shed)); t.Key(k.key, k.m); }), copies ? one : QStringList());
			QCOMPARE(heading(sign), copies ? turned : straight);
			QCOMPARE(heading(shed), turned);
			if (copies) undo();
			WED_EndCellEdit(t.table, false);
		}

		// Only the same kind, and only what may be edited: not a sign, nor a route with the runway's name
		sAnswers = { 1 };
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Name", column(taxi));
			t.Type("Main");
			t.Key(Qt::Key_Return, ctrl);
			QTRY_VERIFY(!t.Editor());
		}), QStringList("Change Name"));
		for (WED_Thing * thing : { runway, taxi, shed }) QCOMPARE(CellOf(thing, "Name").val.string_val, string("Main"));
		QCOMPARE(CellOf(route, "Name").val.string_val, string("09/27"));
		QCOMPARE(CellOf(sign, "Name").val.string_val, string("{@R}09-27"));
		undo();

		// A sign, and only to signs
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Name", column(sign)); }));
			t.TypeSign("L");
			t.ListKey(Qt::Key_Return, ctrl);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Name"));
		QCOMPARE(CellOf(sign, "Name").val.string_val, string("{@R}09-27L"));
		for (WED_Thing * thing : { runway, taxi, shed }) QVERIFY(CellOf(thing, "Name").val.string_val != "{@R}09-27L");
		undo();

		// What counts is the key itself, not what is down when the value is written
		auto key = [&](QEvent::Type type, int code, Qt::KeyboardModifiers m, const char * text)
		{
			qt_handleKeyEvent(w, type, code, m, text);
		};
		for (bool first : { true, false })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				type("12.5");
				if (first)
				{
					key(QEvent::KeyPress, Qt::Key_Control, ctrl, "");
					key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
					key(QEvent::KeyRelease, Qt::Key_Control, none, "");
				}
				else
				{
					key(QEvent::KeyPress, Qt::Key_Return, none, "\r");
					key(QEvent::KeyPress, Qt::Key_Control, ctrl, "");
				}
				QVERIFY(t.Editor() && heading(shed) == turned);	// nothing is written yet
				QTRY_VERIFY(!t.Editor());
			}), one);
			key(QEvent::KeyRelease, Qt::Key_Return, none, "\r");
			if (!first) key(QEvent::KeyRelease, Qt::Key_Control, none, "");
			QCOMPARE(heading(shed), 12.5);
			QCOMPARE(heading(sign), first ? 12.5 : straight);
			undo();
		}

		// Held, and again and again: what comes after the typed value stays as it is
		auto repeat = [&](int code, Qt::KeyboardModifiers m)
		{
			for (int n = 0; n < 5; ++n)
			{
				qt_handleKeyEvent(w, QEvent::KeyPress, code, m, code == Qt::Key_Return ? "\r" : "\t", true);
				if (n) QTest::qWait(10);						// the first one comes before Qt saves
			}
		};
		for (WED_Thing * thing : { sign, shed })				// the fields of this one come next, with other values than the other has
			for (int code : { Qt::Key_Tab, Qt::Key_Backtab, Qt::Key_Return })
				for (bool held : { true, false })
				{
					const Qt::KeyboardModifiers m = code == Qt::Key_Backtab ? ctrl | Qt::ShiftModifier : ctrl;
					if (code == Qt::Key_Return && !held) continue;		// each one copies, as asked for
					QCOMPARE(NewSteps(doc, [&]
					{
						t.Cell("heading", column(thing));
						t.Type("12.5");
						if (held)
						{
							key(QEvent::KeyPress, code, m, code == Qt::Key_Return ? "\r" : "\t");
							const string next = t.Current();
							repeat(code, m);
							QCOMPARE(t.Current(), next);			// it goes on by one
							key(QEvent::KeyRelease, code, m, "");
						}
						else for (int n = 0; n < 12; ++n) t.Key(code, m);
					}), one);
					QVERIFY(heading(sign) == 12.5 && heading(shed) == 12.5);
					if (code == Qt::Key_Return) QVERIFY(!t.Editor());
					undo();
				}

		// Ctrl is let go before Return, which repeats once more before Qt saves
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("heading", column(shed));
			t.Type("12.5");
			key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
			qt_handleKeyEvent(w, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r", true);
			key(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
			QTRY_VERIFY(!t.Editor());
		}), one);
		QVERIFY(heading(sign) == 12.5 && heading(shed) == 12.5);
		undo();

		// A second key before Qt saves changes nothing: neither who gets the value, nor which cell is open
		for (int code : { Qt::Key_Return, Qt::Key_Tab })
			for (bool first : { true, false })						// Ctrl with the first key, or with the second
			{
				QCOMPARE(NewSteps(doc, [&]
				{
					t.Cell("heading", column(shed));
					t.Type("12.5");
					key(QEvent::KeyPress, Qt::Key_Return, first ? ctrl : none, "\r");
					key(QEvent::KeyPress, code, first ? none : ctrl, code == Qt::Key_Return ? "\r" : "\t");
					QVERIFY(t.Editor() && heading(shed) == turned);
					key(QEvent::KeyRelease, code, none, "");
					QTRY_VERIFY(!t.Editor());
					QVERIFY(t.Current() == "heading");
				}), one);
				QVERIFY(heading(sign) == (first ? 12.5 : straight) && heading(shed) == 12.5);
				undo();
			}

		// Something that is no value any more when Qt comes to save it
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("heading", column(shed));
			key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
			t.Editor()->clear();
			key(QEvent::KeyRelease, Qt::Key_Return, ctrl, "\r");
			QTRY_VERIFY(!t.Editor());
		}), QStringList());

		// A key that is held opens nothing. On the Mac Return opens a field, and it would open again what it has just ended.
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("heading", column(shed)));
		key(QEvent::KeyRelease, Qt::Key_F2, Qt::NoModifier, "");
		qt_handleKeyEvent(w, QEvent::KeyPress, APL ? Qt::Key_Return : Qt::Key_F2, Qt::NoModifier, "", true);
		QVERIFY(!t.Editor());

		// What has Ctrl or Alt for something else gives the value to nobody else, whether it ends the edit or not
		const std::pair<int, Qt::KeyboardModifiers> others[] = { { Qt::Key_Down, ctrl }, { Qt::Key_Up, ctrl }, { Qt::Key_Down, Qt::AltModifier }, { Qt::Key_Up, Qt::AltModifier }, { Qt::Key_A, ctrl },
			{ Qt::Key_Space, ctrl }, { Qt::Key_Space, Qt::AltModifier }, { 0, ctrl }, { 0, Qt::AltModifier } };		// 0: a click on another cell
		for (auto& [code, m] : others)
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Type("12.5");
				if (code)	t.Key(code, m);
				else		t.Cell("Name", column(sign), m);
				t.Leave();
				QTRY_VERIFY(!t.Editor());
			}), one);
			QVERIFY(heading(sign) == straight && heading(shed) == 12.5);
			undo();
		}

		// AltGr is Ctrl and Alt on Windows: only the one value
		for (int code : { Qt::Key_Return, Qt::Key_Tab })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Type("12.5");
				t.Key(code, ctrl | Qt::AltModifier);
				t.Leave();
				QTRY_VERIFY(!t.Editor());
			}), one);
			QVERIFY(heading(sign) == straight && heading(shed) == 12.5);
			undo();
		}

		// Alt+Tab is a key of the system. If it comes to WED after all, it ends the edit as a change of program does: saved for this one, and no other cell opens.
		for (int code : { Qt::Key_Tab, Qt::Key_Backtab })
			for (const char * typed : { "12.5", "" })
			{
				const Qt::KeyboardModifiers m = code == Qt::Key_Tab ? alt : alt | Qt::ShiftModifier;
				QCOMPARE(NewSteps(doc, [&]
				{
					t.Cell("heading", column(shed));
					if (*typed) t.Type(typed);
					key(QEvent::KeyPress, code, m, "\t");
					QVERIFY(!t.Editor() && t.Current() == "heading" && t.table->currentIndex().column() == column(shed));
					key(QEvent::KeyRelease, code, m, "");
					QTest::qWait(50);
					QVERIFY(!t.Editor() && t.HasFocus());
				}), *typed ? one : QStringList());
				QVERIFY(heading(sign) == straight && heading(shed) == (*typed ? 12.5 : turned));
				if (*typed) undo();
			}

		// A key that didn't end the edit says nothing about how it ends later
		for (const char * then : { "30", "" })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				t.Cell("heading", column(shed));
				t.Key(Qt::Key_Delete);
				t.Key(Qt::Key_Return, ctrl);
				QTest::qWait(50);
				QVERIFY(t.Editor());
				t.Type(then);
				if (*then)	t.Leave();
				else		QVERIFY(WED_EndCellEdit(t.table, true));
				QVERIFY(!t.Editor());
			}), *then ? one : QStringList());
			QCOMPARE(heading(sign), straight);
			if (*then) undo();
		}
		// Nor does one whose edit was dropped before it was written. What Qt has queued at Return then finds no editor, and Qt says so.
		QTest::ignoreMessage(QtWarningMsg, "QAbstractItemView::commitData called with an editor that does not belong to this view");
		type("40");
		key(QEvent::KeyPress, Qt::Key_Return, ctrl, "\r");
		QVERIFY(WED_EndCellEdit(t.table, false));
		key(QEvent::KeyRelease, Qt::Key_Return, ctrl, "\r");
		QTest::qWait(50);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
		QCOMPARE(NewSteps(doc, [&] { type("30"); t.Leave(); }), one);
		QCOMPARE(heading(sign), straight);
		undo();

		// Check boxes
		t.table->setFocus();
		for (auto m : { none, ctrl, alt })
		{
			QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked", column(taxi), m); }), lock);
			QVERIFY(IsSet(taxi, "Locked"));
			QCOMPARE(locked(), m ? int(all.size()) : 1);
			QCOMPARE(NewSteps(doc, [&] { t.Key(Qt::Key_Space, m); }), lock);
			QCOMPARE(locked(), 0);
			doc.w->HandleCommand(gui_Undo);
			undo();
		}
		QCOMPARE(NewSteps(doc, [&]								// a click beside the box, and one that opens a field
		{
			QTest::mouseClick(w, Qt::LeftButton, ctrl, t.At("Locked", column(taxi)) + QPoint(60, 0));
			t.Cell("heading", column(shed), ctrl);
			QVERIFY(t.Editor());
			t.Leave();
		}), QStringList());
	}

	void RunningWEDTests::choices()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27", "Apron", "Road", "Unknown" });
		PropertyTable t(doc, QSize(700, 600));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const int runway = column("09/27"), apron = column("Apron"), road = column("Road"), unknown = column("Unknown");
		const auto text = [&](const char * name, int c) { return t.Find(name, c).data().toString(); };
		const QStringList none, surface("Change Surface");
		const QPoint outside(1, 1);								// the margin: a long list can cover all else
		QWindow * w = t.window.windowHandle();

		// Each way in opens the list and changes nothing, nor does each way out without a choice
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (const char * in : { "click", "F2", "letter", "Space" })
			for (const char * out : { "Escape", "outside", "Return" })
			{
				const QByteArray what = QByteArray(in) + ", " + out;
				QCOMPARE(NewSteps(doc, [&]
				{
					t.At("Surface", runway);						// scrolls
					t.table->setFocus();
					if (in != string("click")) t.table->setCurrentIndex(t.Find("Surface", runway));
					QVERIFY2(t.Lists([&]
					{
						if (in == string("click"))				t.Cell("Surface", runway);
						else if (in == string("F2"))			t.Key(APL ? Qt::Key_Return : Qt::Key_F2);
						else if (in == string("letter"))		t.Key(Qt::Key_C);
						else									t.Key(Qt::Key_Space);
					}), what);
					QCOMPARE(t.Box()->currentText(), QString("Asphalt"));
					QCOMPARE(t.Box()->geometry(), t.table->visualRect(t.Find("Surface", runway)));
					if (out == string("outside"))	QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, outside);
					else							t.ListKey(out == string("Return") ? Qt::Key_Return : Qt::Key_Escape);
					QVERIFY2(t.IsClosed(), what);
					if (out != string("outside")) QVERIFY2(t.HasFocus(), what);
					QCOMPARE(t.Current(), string("Surface"));
				}), none);
				if (QTest::currentTestFailed()) return;
			}
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// A choice, with keys and with the mouse
		QString next;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface", runway); }));
			next = t.Box()->itemText(t.Box()->currentIndex() + 1);
			t.ListKey(Qt::Key_Down);
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), surface);
		QVERIFY(!next.isEmpty() && next != "Asphalt");
		QCOMPARE(text("Surface", runway), next);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface", runway); }));
			t.Pick(t.Box()->findText("Asphalt"));
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), surface);
		QCOMPARE(text("Surface", runway), QString("Asphalt"));

		// Tab opens the box without its list. The arrows change what is in it, and nothing is written before the edit ends. The wheel is the table's.
		for (const char * out : { "Escape", "Return", "Tab", "focus", "list, Escape, Escape", "list, outside, Return" })
		{
			const QString what = out;
			const bool saves = !what.startsWith("Escape") && !what.endsWith("Escape");
			QCOMPARE(NewSteps(doc, [&]
			{
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Surface", runway));
				QVERIFY(t.HasFocus());
				t.table->edit(t.table->currentIndex());				// as Qt does it for Tab
				QVERIFY(t.Box() && t.Box()->hasFocus() && !t.List());
				QWheelEvent wheel(QPointF(5, 5), t.Box()->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
				QCoreApplication::sendEvent(t.Box(), &wheel);
				QCOMPARE(t.Box()->currentText(), QString("Asphalt"));
				t.Key(Qt::Key_Down);
				QTest::qWait(20);
				QVERIFY(t.Box() && !t.List());
				QCOMPARE(t.Box()->currentText(), next);
				QCOMPARE(text("Surface", runway), QString("Asphalt"));
				if (what.startsWith("list"))						// it closes, and the box keeps what is in it
				{
					QVERIFY(t.Lists([&] { t.Key(Qt::Key_Down, Qt::AltModifier); }));
					if (what.contains("outside"))	QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));		// the margin, which takes no focus
					else							t.ListKey(Qt::Key_Escape);
					QVERIFY(QTest::qWaitFor([&] { return !t.List(); }));
					QTest::qWait(50);
					QVERIFY2(t.Box() && t.Box()->currentText() == next, out);
				}
				if (what.endsWith("Escape"))		t.Key(Qt::Key_Escape);
				else if (what.endsWith("Return"))	t.Key(Qt::Key_Return);
				else if (what == "Tab")				t.Key(Qt::Key_Tab);
				else								t.away->setFocus();
				QTest::qWait(50);
				QVERIFY(!t.List());
				if (what == "Tab") WED_EndCellEdit(t.table, false);
				QVERIFY(t.IsClosed());
			}), saves ? surface : none);
			if (QTest::currentTestFailed()) return;
			QCOMPARE(text("Surface", runway), saves ? next : QString("Asphalt"));
			if (saves) doc.w->HandleCommand(gui_Undo);
		}

		// What the library hasn't can't be chosen. The names are there all the same.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("= Taxi Surface", apron); }));
			const QAbstractItemModel * list = t.Box()->model();
			PropertyDict_t all;
			WED_PropertyChoices(doc.Find("Apron"), CellOf(doc.Find("Apron"), "= Taxi Surface"), all);
			QCOMPARE(list->rowCount(), int(all.size()));
			int off = 0;
			for (int n = 0; n < list->rowCount(); ++n)
			{
				const auto& choice = all.at(t.Box()->itemData(n).toInt());
				QCOMPARE(t.Box()->itemText(n).toStdString(), choice.first);
				QCOMPARE(bool(list->index(n, 0).flags() & Qt::ItemIsEnabled), choice.second);
				if (!choice.second) off = n;
			}
			QVERIFY(off);
			t.Pick(off);
			QTest::qWait(50);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// Roads are sorted by name. One that isn't in the list shows its number, and leaving it changes nothing.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Type", road); }));
			QStringList names;
			for (int n = 0; n < t.Box()->count(); ++n) names << t.Box()->itemText(n);
			QCOMPARE(names, QStringList({ "local", "primary", "secondary" }));
			QCOMPARE(t.Box()->currentText(), QString("secondary"));
			t.ListKey(Qt::Key_Up);
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Type"));
		QCOMPARE(CellOf(doc.Find("Road"), "Type").val.int_val, 5);
		QCOMPARE(NewSteps(doc, [&]
		{
			QCOMPARE(text("Type", unknown), QString("99"));
			QVERIFY(t.Lists([&] { t.Cell("Type", unknown); }));
			QCOMPARE(t.Box()->currentIndex(), -1);
			QCOMPARE(t.Box()->placeholderText(), QString("99"));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Type", unknown); }));
			t.Pick(0);
			QVERIFY(t.IsClosed());
		}), QStringList("Change Type"));
		QCOMPARE(text("Type", unknown), QString("local"));

		// Tab from a field, here backwards, and on from there: no list, and no step
		SelectThings(doc, { "09/27" });
		t.model->Fill();
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Roughness");
			int boxes = 0;
			for (int n = 0; n < 3; ++n)
			{
				t.Key(Qt::Key_Backtab, Qt::ShiftModifier);
				QVERIFY2(WED_GetCellEditor(t.table) && WED_GetCellEditor(t.table)->hasFocus() && !t.List(), t.Current().c_str());
				boxes += t.Box() != nullptr;
			}
			QVERIFY(boxes > 0 && boxes < 3);
			t.Key(Qt::Key_Escape);
		}), none);

		// A letter of an input method opens the list too, but only once it is one
		QCOMPARE(NewSteps(doc, [&]
		{
			t.table->setFocus();
			t.table->setCurrentIndex(t.Find("Surface", column("09/27")));
			t.Compose("^", "");
			QVERIFY(!WED_GetCellEditor(t.table));
			QVERIFY(t.Lists([&] { t.Compose("", "c"); }));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// A box that was only looked at doesn't write its old value back over a newer one
		{
			const QModelIndex at = t.Find("Surface", column("09/27"));
			t.table->setCurrentIndex(at);
			t.table->edit(at);
			QVERIFY(t.Box());
			const int next = t.Box()->currentIndex() + 1;
			const QString name = t.Box()->itemText(next);
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.model->setData(at, t.Box()->itemData(next)));
				QVERIFY(t.Box() && t.Box()->currentIndex() == next - 1);
				t.Key(Qt::Key_Return);
				QVERIFY(t.IsClosed());
			}), surface);
			QCOMPARE(t.Find("Surface", at.column()).data().toString(), name);
		}

		// The table is filled again, or goes, while the list is open
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Surface"); }));
			SelectThings(doc, { "Road" });
			t.model->Fill();
			QVERIFY(t.IsClosed());
		}), QStringList("Select"));
		QVERIFY(t.Lists([&] { t.Cell("Type"); }));
	}

	void RunningWEDTests::roadsWithoutSidewalks()							// the text says so, and the document has the number only
	{
		string roads = "A\n800\nROADS\n\nROAD_TYPE 7 10 20 0 1 1 1\n";
		for (const auto& [number, name] : map<int, string> { { 3, "local/wet" }, { 5, "hwy_4/city/wet" }, { 8, "local/left_sidewalk" }, { 9, "wetland" } })
			roads += "#VROAD " + name + "\nROAD_DRAPED 0 " + to_string(number) + " 0 0\nROAD_DRAPE_CHOICE 0 7\n";
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/test/roads.net roads.net\n" }, { "roads.net", roads.c_str() } }, "Resources/default scenery/TestDefault");
		Doc doc;
		CHOICES(doc);
		auto road = dynamic_cast<WED_RoadEdge *>(doc.Find("Road"));
		QVERIFY(road);
		QCOMPARE(road->GetSubtype(), 3);
		const WED_PropertyCell type = CellOf(road, "Type");
		PropertyDict_t choices;
		WED_PropertyChoices(road, type, choices);
		map<int, string> names;
		for (const auto& [number, choice] : choices) names[number] = choice.first;
		const map<int, string> wanted = { { 3, "local <no sidewalk>" }, { 5, "hwy_4/city <no sidewalk>" }, { 8, "local/left_sidewalk" }, { 9, "wetland" } };
		QVERIFY(names == wanted);
		QCOMPARE(WED_PropertyText(road, type, false), wanted.at(3));

		SelectThings(doc, { "Road" });
		PropertyTable t(doc, QSize(400, 400));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell("Type"); }));
			t.Pick(t.Box()->findText("hwy_4/city <no sidewalk>"));
			QVERIFY(t.IsClosed());
		}), QStringList("Change Type"));
		QCOMPARE(road->GetSubtype(), 5);
		doc.w->HandleCommand(gui_Save);
		const QByteArray saved = ReadAll(gPackageMgr->ComputePath(doc.name, "earth.wed.xml"));
		QCOMPARE(saved.count("sub_type=\"5\""), 2);							// "Lane" has it from the start
		QVERIFY(!saved.contains("sub_type=\"3\"") && !saved.contains("sidewalk"));
	}

	void RunningWEDTests::signModel_data()
	{
		QTest::addColumn<QString>("code");
		QTest::addColumn<bool>("good");
		QTest::addColumn<QString>("after");					// from_code and to_code. What WED wrote before this code was taken out of the sign editor
		QTest::addColumn<int>("front");
		QTest::addColumn<int>("back");
		const auto row = [](const char * code, const char * after, int front, int back = 0) { QTest::newRow(*code ? code : "empty") << code << true << after << front << back; };
		const auto bad = [](const char * code) { QTest::newRow(code) << code << false << "" << 0 << 0; };
		row("{@L}A", "{@L}A", 32);
		row("{@L}A{@Y,^r}B-C", "{@L}A{@Y,^r}B-C", 136);
		row("{@L}B{@Y}TEST{@@,@R}18-22{@B}1", "{@L}B{@Y}TEST{@@,@R}18-22{@B}1", 136, 160);
		row("{@R}09-27", "{@R}09-27", 128);
		row("{@R}18{critical}", "{@R}18{critical}", 120);
		row("{hazard,@Y}A{^lu,^u,^ru,^l,^r,^ld,^d,^rd}", "{hazard,@Y}A{^lu,^u,^ru,^l,^r,^ld,^d,^rd}", 288);
		row("{@Y}A|B|{^r}", "{@Y}A|B|{^r}", 128);
		row("{@B}5{@@,@B}6", "{@B}5{@@}6", 32, 32);
		row("{@R,no-entry}ILS{r2,r3}", "{no-entry,@R}ILS{r2,r3}", 160);
		row("{@Y}A,B{comma}C*D./_E", "{@Y}A,B,C*D./_E", 272);
		row("{safety}{@L}Z9|8", "{safety,@L}Z9|8", 168);
		row("{@Y}A{hazard}B", "{@Y}A{hazard}B", 128);
		row("{@Y}|A||B|", "{@Y}A|B", 80);
		row("{@Y}A|{@R}B", "{@Y}A", 32);
		row("{@Y,A,B,@Y}C", "{@Y}ABC", 80);
		row("{@Y}{@R}A", "{@R}A", 32);
		row("{@Y}A{@@}", "{@Y}A", 32);
		row("{@@,@Y}A", "{@@,@Y}A", 0, 32);
		row("{@Y}A{@@}B{@Y}C", "{@Y}A{@@}BC", 32, 56);
		row("{@Y,A,@@,@Y,A}", "{@Y}A{@@}A", 32, 32);
		row("{@Y}", "", 0);
		row("", "", 0);
		bad("A");
		bad("{@Y}a");
		bad("{@B}A");
		bad("{@L}-");
		bad("{@Y}A{@@}B{@@}C");
		bad("{@Y}A}");
		bad("{@Y}A{hazard");
		bad("{@Y}A{^r");
		bad("{@Y}A{");
		bad("{@Y}A{foo}");
		bad("no {sign");
		bad("{@Y}A|{@@}B");
		bad("{@G}A");
		bad("{@YA}");
		bad("{@Y}A,,B{,C}");
		bad("{@Y}@A");
		bad("{@Y} A");
	}

	void RunningWEDTests::signModel()
	{
		QFETCH(QString, code);
		QFETCH(bool, good);
		sign_data sign;
		QCOMPARE(sign.from_code(code.toStdString()), good);
		QFETCH(QString, after);
		QCOMPARE(QString::fromStdString(sign.to_code()), after);
		QTEST(sign.calc_width(0), "front");
		QTEST(sign.calc_width(1), "back");
		for (auto * side : { &sign.front, &sign.back })
			for (const sign_token& t : *side) QVERIFY(lookup_glyph(t.glyph, t.color));

		// What can't be read leaves the sign as it was
		QVERIFY(sign.from_code("{@L}A"));
		QCOMPARE(sign.from_code(code.toStdString()), good);
		QCOMPARE(QString::fromStdString(sign.to_code()), good ? after : QString("{@L}A"));
	}

	void RunningWEDTests::signEdits()										// the results are from before this code was taken out of the sign editor, too
	{
		const char * const code = "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}";
		const struct { const char * name, * code; int side, start, end; char what; parser_glyph_t glyph; char color; const char * after; int start_after, end_after; char color_after; } edits[] = {
			{ "beyond both ends", code, 0, -1, 99, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 5, 'Y' },
			{ "color of the glyph before", code, 0, 1, 1, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 1, 1, 'L' },
			{ "nothing before keeps the color", code, 0, 0, 0, 'M', glyph_Invalid, 'B',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 0, 'B' },
			{ "selection backwards", code, 0, 3, 1, 'M', glyph_Invalid, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 1, 'Y' },
			{ "hazard has no color", code, 1, 3, 3, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "back is shorter", code, 1, 4, 5, 'M', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "erase nothing", code, 0, 2, 2, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 2, 2, 'Y' },
			{ "erase", code, 0, 1, 3, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y}-C{@@,@R}18{hazard}", 1, 1, 'Y' },
			{ "erase backwards", code, 0, 3, 1, 'E', glyph_Invalid, 'R',  "{@L}A{@Y}-C{@@,@R}18{hazard}", 1, 1, 'R' },
			{ "erase the back", code, 1, 0, 3, 'E', glyph_Invalid, 'Y',  "{@L}A{@Y,^r}B-C", 0, 0, 'Y' },
			{ "insert", code, 0, 1, 1, 'I', glyph_D, 'Y',  "{@L}A{@Y}D{^r}B-C{@@,@R}18{hazard}", 2, 2, 'Y' },
			{ "insert at the end", code, 1, 3, 3, 'I', glyph_leftup, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard,^lu}", 4, 4, 'R' },
			{ "insert in place of a selection", code, 0, 4, 1, 'I', glyph_X, 'R',  "{@L}A{@R}X{@Y}C{@@,@R}18{hazard}", 2, 2, 'R' },
			{ "insert without a color", code, 0, 3, 3, 'I', glyph_critical, 'I',  "{@L}A{@Y,^r}B{critical}-C{@@,@R}18{hazard}", 4, 4, 'I' },
			{ "insert into nothing", "", 1, 0, 0, 'I', glyph_7, 'B',  "{@@,@B}7", 1, 1, 'B' },
			{ "separator", code, 0, 3, 3, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B|-C{@@,@R}18{hazard}", 4, 4, 'Y' },
			{ "separator in place of a selection", code, 0, 3, 4, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B|C{@@,@R}18{hazard}", 4, 4, 'Y' },
			{ "separator at the start", code, 0, 0, 0, 'I', glyph_separator, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 0, 0, 'L' },
			{ "separator at the end", code, 0, 5, 5, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 5, 5, 'Y' },
			{ "separator in place of the end", code, 0, 3, 5, 'I', glyph_separator, 'Y',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 5, 'Y' },
			{ "separator of another color", code, 0, 3, 3, 'I', glyph_separator, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 3, 3, 'R' },
			{ "separator between two colors", code, 0, 1, 1, 'I', glyph_separator, 'L',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 1, 1, 'L' },
			{ "separator before a hazard", code, 1, 2, 2, 'I', glyph_separator, 'R',  "{@L}A{@Y,^r}B-C{@@,@R}18{hazard}", 2, 2, 'R' },
			{ "separator between black ones", "{@B}12", 0, 1, 1, 'I', glyph_separator, 'B',  "{@B}12", 1, 1, 'B' },
			{ "two separators", "{@Y}A|B", 0, 2, 2, 'I', glyph_separator, 'Y',  "{@Y}A||B", 3, 3, 'Y' },
		};
		for (const auto& k : edits)
		{
			sign_edit e;
			QVERIFY(e.data.from_code(k.code));
			e.side = k.side;
			e.start = k.start;
			e.end = k.end;
			e.color = parser_color_t(k.color);
			if (k.what == 'M')		e.Moved();
			else if (k.what == 'E')	e.Erase();
			else					e.Insert(k.glyph, parser_color_t(k.color));
			QVERIFY2(e.data.to_code() == k.after && e.side == k.side && e.start == k.start_after && e.end == k.end_after && e.color == k.color_after,
				qPrintable(QString("%1: %2, %3 to %4, %5").arg(k.name, e.data.to_code().c_str()).arg(e.start).arg(e.end).arg(QChar(char(e.color)))));
		}
	}

	void RunningWEDTests::signPicture()
	{
		const string code = "{@L}A{@Y,^r}B-C";
		const QPixmap one = WED_SignPicture(code, 16, 2);
		sign_data sign;
		QVERIFY(sign.from_code(code));
		QCOMPARE(one.size(), QSize(sign.calc_width(0), 32));
		QCOMPARE(one.deviceIndependentSize(), QSizeF(sign.calc_width(0) / 2.0, 16));
		const auto count = [](const QPixmap& p, std::function<bool(const QColor& c)> match)
		{
			const QImage dots = p.toImage();
			int n = 0;
			for (int y = 0; y < dots.height(); ++y) for (int x = 0; x < dots.width(); ++x) n += match(dots.pixelColor(x, y));
			return n;
		};
		const auto yellow = [](const QColor& c) { return c.red() > 150 && c.green() > 120 && c.blue() < 110; };
		const auto black = [](const QColor& c) { return c.red() < 60 && c.green() < 60 && c.blue() < 60; };
		const auto red = [](const QColor& c) { return c.red() > 120 && c.green() < 90 && c.blue() < 90; };
		const auto clear = [](const QColor& c) { return c.alpha() < 255; };
		QVERIFY(count(one, yellow) > 500 && count(one, black) > 500);
		QCOMPARE(count(one, red), 0);
		QCOMPARE(count(one, clear), 0);						// no seams between the glyphs
		QCOMPARE(count(WED_SignPicture(code, 17, 1.5), clear), 0);

		// The border goes round both letters, and not between them
		const QImage two = WED_SignPicture("{@Y}BC", 32, 1).toImage();
		QCOMPARE(two.width(), 56);
		for (int x : { 26, 27, 28, 29 }) QVERIFY(yellow(two.pixelColor(x, 16)));
		QVERIFY(!yellow(two.pixelColor(0, 16)) && !yellow(two.pixelColor(55, 16)));

		// Other sizes keep the shape, and the ratio of the screen is that which was asked for
		for (int height : { 13, 16, 21, 40 })
			for (qreal scale : { 1.0, 1.5, 2.0 })
			{
				const QPixmap p = WED_SignPicture(code, height, scale);
				QCOMPARE(p.height(), qRound(height * scale));
				QCOMPARE(p.width(), qRound(qRound(sign.calc_width(0) * height / 32.0) * scale));		// whole logical pixels, else a view scales it again
				QCOMPARE(p.devicePixelRatio(), scale);
			}

		// The back is behind the front, with a gap
		const QPixmap both = WED_SignPicture(code + "{@@,@R}18", 16, 2), back = WED_SignPicture("{@R}18", 16, 2);
		QVERIFY(count(both, red) > 200 && both.width() > one.width() + back.width());
		const auto dots = [](const QPixmap& p) { return p.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied); };		// what is clear nowhere has another one
		QCOMPARE(dots(both.copy(0, 0, one.width(), 32)), dots(one));
		QCOMPARE(dots(both.copy(both.width() - back.width(), 0, back.width(), 32)), dots(back));
		QCOMPARE(count(both, clear), (both.width() - one.width() - back.width()) * 32);

		// All that can be on a sign has a picture of its own
		QSet<QByteArray> seen;
		int all = 0;
		for (int g = glyph_A; g <= glyph_r3; ++g)
			for (parser_color_t c : { sign_color_yellow, sign_color_red, sign_color_location, sign_color_black, sign_color_independent })
			{
				if (!parser_is_color_legal(parser_glyph_t(g), c) || g == glyph_separator) continue;		// a separator can't be alone
				const string name = parser_name_for_glyph(parser_glyph_t(g));
				const QImage dots = WED_SignPicture(c == sign_color_independent ? "{" + name + "}" : string("{@") + char(c) + "," + name + "}", 32, 1).toImage().convertToFormat(QImage::Format_RGB32);
				QVERIFY2(!dots.isNull(), name.c_str());
				seen << QByteArray(reinterpret_cast<const char *>(dots.constBits()), dots.sizeInBytes());
				++all;
			}
		QCOMPARE(seen.size(), all);

		for (const char * none : { "no {sign", "", "{@Y}", "{@B}A" }) QVERIFY2(WED_SignPicture(none, 16, 2).isNull(), none);
	}

	void RunningWEDTests::signsInTheTable()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "{@R}09-27{@@,@Y}B", "point.latitude": 42.011, "point.longitude": -71.001}},
			{"class": "WED_AirportSign", "props": {"hierarchy.name": "not a sign", "point.latitude": 42.012, "point.longitude": -71.001}}])"), string());
		SelectThings(doc, { "{@R}09-27{@@,@Y}B", "not a sign" });
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const QModelIndex good = t.Find("Name", column("{@R}09-27{@@,@Y}B")), bad = t.Find("Name", column("not a sign"));
		QVERIFY(!good.data().isValid());
		QCOMPARE(good.data(Qt::EditRole).toString(), QString("{@R}09-27{@@,@Y}B"));
		QVERIFY(good.data(Qt::ToolTipRole).toString().contains("09-27"));
		QCOMPARE(good.data(Qt::AccessibleTextRole).toString(), QString("{@R}09-27{@@,@Y}B"));		// for a screen reader
		QCOMPARE(bad.data().toString(), QString("not a sign"));
		QVERIFY(!bad.data(Qt::DecorationRole).isValid());

		const QPixmap picture = good.data(Qt::DecorationRole).value<QPixmap>();
		QCOMPARE(picture.height(), qRound(t.table->fontMetrics().height() * t.table->devicePixelRatioF()));
		QVERIFY(picture.deviceIndependentSize().height() < t.table->rowHeight(good.row()));

		// The table draws it dot for dot, also in the marked cell
		if (t.table->devicePixelRatioF() == qRound(t.table->devicePixelRatioF()))
			for (int n = 0; n < (IBM ? 1 : 2); ++n)			// the frame of Windows 10 goes through that of the current cell
			{
				t.table->setCurrentIndex(n % 2 ? good : bad);
				t.table->setFocus();
				QTRY_VERIFY(t.table->hasFocus());
				const QPixmap cell = t.table->viewport()->grab(t.table->visualRect(good));
				const QString wrong = NotInCell(cell, picture.copy(0, 0, 40, picture.height()));
				QVERIFY2(wrong.isEmpty(), qPrintable(QString("%1: %2").arg(n).arg(wrong)));
			}
	}

	void RunningWEDTests::wideSign_data()
	{
		QTest::addColumn<bool>("table");
		QTest::addColumn<QString>("how");
		QTest::newRow("table") << true << "";
		QTest::newRow("table, narrow column") << true << "narrow";
		QTest::newRow("table, cell partly out of view") << true << "out";
		QTest::newRow("tree") << false << "";
		QTest::newRow("tree, no room beside the indentation") << false << "narrow";
	}
	void RunningWEDTests::wideSign()											// its picture fills the cell and more. Wayland ends a program whose popup belongs to a place without a size.
	{
		NEED_POPUPS();
		QFETCH(bool, table);
		QFETCH(QString, how);
		Doc doc = NewDoc();
		FILL(doc);
		const string wide = "{@Y}ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ";
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), QString(SIGNS).replace("{@Y}C", QString::fromStdString(wide)).toUtf8().constData()), string());
		const int id = doc.Find(wide)->GetID();
		const auto check = [&](const auto& in, const QAbstractItemView * view, const QModelIndex& at, const QRect& cell)
		{
			QVERIFY(at.data(Qt::DecorationRole).value<QPixmap>().deviceIndependentSize().width() > cell.width());
			QVERIFY(in.Popup());
			if (cell.width() > 0) QCOMPARE(in.Popup()->geometry(), view->visualRect(at));
			QTest::qWait(300);									// the compositor's answer
			QVERIFY(in.Sign() && in.List()->isVisible());
			in.ListKey(Qt::Key_Escape);
			QVERIFY(in.IsClosed());
		};
		if (table)
		{
			SelectThings(doc, { QString::fromStdString(wide), "{@R,no-entry}ILS", "Hangar" });
			PropertyTable t(doc, QSize(500, 500));
			SHOW(t);
			const int column = t.model->Find(id, "Name").column();
			if (how == "narrow") t.table->horizontalHeader()->resizeSection(column, 0);		// as narrow as the header lets it be
			if (how == "out")
			{
				t.table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
				t.table->scrollTo(t.Find("Name", column));
				t.table->horizontalScrollBar()->setValue(t.table->horizontalScrollBar()->value() + (column ? -30 : 30));
			}
			const QModelIndex at = t.Find("Name", column);
			QVERIFY(t.Pops([&] { t.Cell("Name", column); }));
			check(t, t.table, at, t.table->visualRect(at));
			return;
		}
		Hierarchy tree(doc);
		const EditorsIn<QTreeView> in = { tree.list };
		const QModelIndex at = tree.model->Find(id);
		if (how == "narrow") tree.list->setIndentation(tree.list->width());				// as deep in groups as that
		tree.list->setFocus();
		tree.list->setCurrentIndex(at);
		tree.list->scrollTo(at);
		QVERIFY(in.Pops([&] { doc.Key(APL ? Qt::Key_Return : Qt::Key_F2); }));
		check(in, tree.list, at, tree.list->visualRect(at));
	}

	void RunningWEDTests::signEditor()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		SelectThings(doc, { "{@Y}C", "{@R,no-entry}ILS", "not a sign" });
		WED_Thing * yellow = doc.Find("{@Y}C"), * red = doc.Find("{@R,no-entry}ILS"), * broken = doc.Find("not a sign");
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](WED_Thing * thing) { return t.model->Find(thing->GetID(), "Name").column(); };
		const auto open = [&](WED_Thing * thing) { return t.Pops([&] { t.Cell("Name", column(thing)); }); };
		const auto stored = [](WED_Thing * thing) { return CellOf(thing, "Name").val.string_val; };
		const auto code = [&] { return t.Sign() ? t.Sign()->GetCode() : string("closed"); };
		const QStringList none, step("Change Name");
		const Qt::KeyboardModifiers alt = Qt::AltModifier, shift = Qt::ShiftModifier, ctrl = Qt::ControlModifier;

		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(t.Sign()));
			QCOMPARE(t.Popup()->geometry(), t.table->visualRect(t.Find("Name", column(yellow))));
			t.TypeSign("a");										// at the end, in the color of what is there
			t.TypeSign("b");
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_R, alt);								// only the color
			QCOMPARE(code(), string("{@Y}CAB"));
			t.TypeSign("3");
			QCOMPARE(code(), string("{@Y}CAB{@R}3"));
			t.ListKey(Qt::Key_Left, alt);
			t.ListKey(Qt::Key_Down, alt);
			t.ListKey(Qt::Key_9, Qt::KeypadModifier);
			QCOMPARE(code(), string("{@Y}CAB{@R}3{^l,^d,^ru}"));
			t.ListKey(Qt::Key_Left);
			t.ListKey(Qt::Key_Left, shift);
			t.ListKey(Qt::Key_Left, shift);
			t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@Y}CAB{@R}3{^ru}"));
			t.ListKey(Qt::Key_Delete);
			t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_L, alt);
			t.TypeSign("-");										// there is no such hyphen
			QCOMPARE(code(), string("{@Y}CAB"));
			t.ListKey(Qt::Key_Down);								// the back
			t.ListKey(Qt::Key_Y, alt);
			t.TypeSign("x y");
			QCOMPARE(code(), string("{@Y}CAB{@@}X_Y"));
			t.ListKey(Qt::Key_Up);
			t.TypeSign("z");
			QCOMPARE(code(), string("{@Y}CABZ{@@}X_Y"));
			// Ctrl and Alt together are AltGr: they type what the key has there, and nothing else. Ctrl alone types nothing.
			t.ListKey(Qt::Key_R, ctrl | alt);
			t.ListKey(Qt::Key_Left, ctrl | alt);
			t.ListKey(Qt::Key_V, ctrl);
			QTest::sendKeyEvent(QTest::Press, t.List()->windowHandle(), Qt::Key_B, QString("\x02"), ctrl);
			t.TypeSign("w");
			QCOMPARE(code(), string("{@Y}CABZW{@@}X_Y"));
			QCOMPARE(stored(yellow), string("{@Y}C"));				// nothing is written yet
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(yellow), string("{@Y}CABZW{@@}X_Y"));
		if (!APL)													// where AltGr is that
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(open(yellow));
				t.ListKey(Qt::Key_Left);
				QTest::sendKeyEvent(QTest::Click, t.List()->windowHandle(), Qt::Key_Bar, QString("|"), ctrl | alt);
				QCOMPARE(code(), string("{@Y}CABZ|W{@@}X_Y"));
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed());
			}), none);

		// The keys that it uses do nothing else, not even as a shortcut. The others can.
		{
			QVERIFY(open(yellow));
			const auto takes = [&](int key, Qt::KeyboardModifiers m, const char * text = "")
			{
				QKeyEvent e(QEvent::ShortcutOverride, key, m, text);
				e.ignore();
				QCoreApplication::sendEvent(t.Sign(), &e);
				return e.isAccepted();
			};
			for (int key : { Qt::Key_R, Qt::Key_L, Qt::Key_Y, Qt::Key_B, Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down }) QVERIFY(takes(key, alt));
			for (int key : { Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down, Qt::Key_Backspace, Qt::Key_Delete }) QVERIFY(takes(key, Qt::NoModifier));
			QVERIFY(takes(Qt::Key_A, Qt::NoModifier, "a") && takes(Qt::Key_Escape, Qt::NoModifier));
			QCOMPARE(takes(Qt::Key_F, alt, "f"), bool(APL));		// Option types what the key has there
			QCOMPARE(takes(Qt::Key_L, alt | shift, "|"), bool(APL));	// so does it with Shift: that is "|" on a French Mac, and no color
			QVERIFY(takes(Qt::Key_A, ctrl) && takes(Qt::Key_Home, Qt::NoModifier) && takes(Qt::Key_End, shift));
			if (!APL) QVERIFY(!takes(Qt::Key_R, alt | shift));
			QVERIFY(!takes(Qt::Key_R, ctrl) && !takes(Qt::Key_R, ctrl | alt) && !takes(Qt::Key_F5, Qt::NoModifier));
			QCOMPARE(code(), stored(yellow));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}

		// As in a text field: Home, End, with Shift too, Ctrl+A, and a click with Shift
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(red));
			t.ListKey(Qt::Key_Home);
			t.TypeSign("1");
			t.ListKey(Qt::Key_End);
			t.TypeSign("2");
			QCOMPARE(code(), string("{@R}1{no-entry}ILS2"));
			t.ListKey(Qt::Key_Left);
			t.ListKey(Qt::Key_Left);
			t.ListKey(Qt::Key_End, shift);
			t.TypeSign("3");
			QCOMPARE(code(), string("{@R}1{no-entry}IL3"));
			t.ListKey(Qt::Key_Left);
			t.ListKey(Qt::Key_Home, shift);
			t.ListKey(Qt::Key_Delete);
			QCOMPARE(code(), string("{@R}3"));
			t.TypeSign("ab");
			t.ListKey(Qt::Key_A, ctrl);
			t.TypeSign("7");
			QCOMPARE(code(), string("{@R}7"));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// With the mouse: a glyph of the palette in place of a selection, then twice quickly
		doc.d->GetUndoMgr()->Undo();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			t.TypeSign("ab");
			const auto fields = [&](int side)
			{
				vector<QWidget *> all;
				for (QWidget * w : t.Sign()->findChildren<QWidget *>()) if (w->cursor().shape() == Qt::IBeamCursor) all.push_back(w);
				std::sort(all.begin(), all.end(), [](QWidget * a, QWidget * b) { return a->y() < b->y(); });
				return all.size() == 2 ? all[side] : nullptr;
			};
			QVERIFY(fields(0) && fields(1));
			QWindow * popup = t.List()->windowHandle();
			const auto at = [&](QWidget * w, const QPoint& p) { return w->mapTo(t.List(), p); };
			const QPoint begin = at(fields(0), QPoint(3, 20)), end = at(fields(0), QPoint(fields(0)->width() - 5, 20));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, begin);
			QTest::mouseClick(popup, Qt::LeftButton, shift, end);
			t.TypeSign("x");
			QCOMPARE(code(), string("{@Y}X"));
			const QPoint back = at(fields(1), QPoint(fields(1)->width() - 5, 20));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, back);
			t.TypeSign("cd");
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, end);
			QTest::mouseClick(popup, Qt::LeftButton, shift, back);		// marks nothing, as the caret was on the other side
			t.TypeSign("e");
			QCOMPARE(code(), string("{@Y}X{@@}CDE"));
			t.ListKey(Qt::Key_A, ctrl);
			t.ListKey(Qt::Key_Delete);
			QCOMPARE(code(), string("{@Y}X"));
			QTest::mousePress(popup, Qt::LeftButton, Qt::NoModifier, begin);
			QTest::mouseMove(popup, begin + QPoint(50, 0));
			QTest::mouseMove(popup, end);
			QTest::mouseRelease(popup, Qt::LeftButton, Qt::NoModifier, end);
			// Without the left button the selection stays
			QTest::mousePress(popup, Qt::RightButton, Qt::NoModifier, end);
			QTest::mouseMove(popup, begin);
			QTest::mouseRelease(popup, Qt::RightButton, Qt::NoModifier, begin);
			const auto glyph = [&](const char * name, int nth)
			{
				QListWidget * list = t.Sign()->findChild<QListWidget *>();
				for (int n = 0; n < list->count(); ++n)
					if (list->item(n)->toolTip() == name && nth-- == 0) return at(list->viewport(), list->visualItemRect(list->item(n)).center());
				return QPoint();
			};
			for (Qt::MouseButton other : { Qt::RightButton, Qt::MiddleButton })
			{
				QTest::mouseClick(popup, other, Qt::NoModifier, glyph("7", 1));
				QTest::mouseDClick(popup, other, Qt::NoModifier, glyph("7", 1));
				QCOMPARE(code(), string("{@Y}X"));
			}
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("7", 1));
			QCOMPARE(code(), string("{@R}7"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("critical", 0));
			t.TypeSign("a");										// that one has no color, so the red one stays
			QCOMPARE(code(), string("{@R}7{critical}A"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(fields(1), QPoint(50, 20)));
			QTest::mouseDClick(popup, Qt::LeftButton, Qt::NoModifier, glyph("B", 0));
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB"));
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(t.Sign(), QPoint(2, 2)));	// beside the parts
			for (QAbstractButton * b : t.Sign()->findChildren<QAbstractButton *>()) if (b->text() == "Black") QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(b, b->rect().center()));
			t.TypeSign("a5");										// there is no black A
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB{@B}5"));
			// One that is wider than its field: what is seen is the end, where the caret is
			t.TypeSign("0123456789012345678901234567890123456789");
			t.ListKey(Qt::Key_Left);
			QVERIFY(t.List()->grab().width() > 0);
			QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, at(fields(1), QPoint(fields(1)->width() - 5, 20)));
			for (int n = 0; n < 39; ++n) t.ListKey(Qt::Key_Backspace);
			QCOMPARE(code(), string("{@R}7{critical}A{@@,@Y}BB{@B}50"));
			t.ListKey(Qt::Key_Backspace);
			QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(yellow), string("{@R}7{critical}A{@@,@Y}BB{@B}5"));
		doc.d->GetUndoMgr()->Undo();

		// A letter opens it too, and is typed. Return and F2 only open it.
		for (int key : { int(Qt::Key_D), int(APL ? Qt::Key_Return : Qt::Key_F2) })
			QCOMPARE(NewSteps(doc, [&]
			{
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Name", column(yellow)));
				QVERIFY(t.HasFocus());
				QVERIFY(t.Pops([&] { t.Key(key); }));
				QCOMPARE(code(), string(key == Qt::Key_D ? "{@Y}CD" : "{@Y}C"));
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed() && t.HasFocus());
			}), none);

		// So is one that an input method hands over, at once or after it was composed, on a sign and in a field for text
		for (bool composed : { false, true })
			QCOMPARE(NewSteps(doc, [&]
			{
				const auto letter = [&]
				{
					if (composed) t.Compose("^", "");
					t.Compose("", "d");
				};
				t.table->setFocus();
				t.table->setCurrentIndex(t.Find("Name", column(yellow)));
				QVERIFY(t.HasFocus());
				QVERIFY(t.Pops(letter));
				QCOMPARE(code(), string("{@Y}CD"));
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed() && t.HasFocus());
				t.table->setCurrentIndex(t.Find("Name", column(broken)));
				letter();
				QVERIFY(t.Editor());
				QCOMPARE(t.Editor()->text(), QString("d"));
				t.Key(Qt::Key_Escape);
				QVERIFY(t.IsClosed());
			}), none);

		// For a screen reader
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			QCOMPARE(t.Sign()->accessibleName(), QString("Taxi sign"));
			QCOMPARE(t.Sign()->accessibleDescription(), QString("{@Y}C"));
			t.TypeSign("a");
			QCOMPARE(t.Sign()->accessibleDescription(), QString("{@Y}CA"));
			QStringList names;
			QListWidget * list = t.Sign()->findChild<QListWidget *>();
			for (int n = 0; n < list->count(); ++n) names << list->item(n)->data(Qt::AccessibleTextRole).toString();
			for (const char * name : { "Yellow A", "Red A", "Location separator", "Black 0", "hazard" }) QCOMPARE(names.count(name), 1);
			names.removeDuplicates();
			QCOMPARE(int(names.size()), list->count());
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// A change from outside doesn't take what is typed
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open(yellow));
			t.TypeSign("a");
			emit t.model->dataChanged(t.Find("Name", column(yellow)), t.Find("Name", column(yellow)));
			QCOMPARE(code(), string("{@Y}CA"));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// What can't be read is a text
		QCOMPARE(NewSteps(doc, [&]
		{
			t.Cell("Name", column(broken));
			QVERIFY(t.Editor() && !t.Popup());
			QCOMPARE(t.Editor()->text(), QString("not a sign"));
			t.Type("{@B}5");
			t.Key(Qt::Key_Return);
			QTRY_VERIFY(!t.Editor());
			QVERIFY(open(broken));									// and now a sign
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(stored(broken), string("{@B}5"));
		QCOMPARE(stored(red), string("{@R,no-entry}ILS"));
	}

	void RunningWEDTests::signEnds_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<bool>("typed");
		QTest::addColumn<QString>("changes");					// "", "one" or "all"
		const std::pair<const char *, const char *> ends[] = { { "Return", "one" }, { "Enter", "one" }, { "Escape", "" }, { "Tab", "one" }, { "Shift+Tab", "one" }, { "outside", "one" }, { "F4", "one" }, { "end, save", "one" },
			{ "end, drop", "" }, { "Ctrl+Return", "all" }, { "Alt+Return", "all" }, { "Ctrl+Alt+Return", "one" }, { "Ctrl+Tab", "all" }, { "Alt+Tab", "one" } };
		const QStringList back = { "Return", "Escape", "Tab", "outside", "Ctrl+Return", "Alt+Return", "Ctrl+Tab" };		// one for each way to FOR_ALL. An end never asks whether the sign is changed.
		for (auto& [by, changes] : ends)
		{
			QTest::addRow("%s", by) << by << true << changes;
			if (back.contains(by)) QTest::addRow("%s, and back", by) << by << false << (QString(changes) == "all" && QString(by).endsWith("Return") ? "all" : "");
		}
	}
	void RunningWEDTests::signEnds()											// how the edit of a sign ends, and who gets it. The code is one that to_code writes in another way.
	{
		QFETCH(QString, by);
		QFETCH(bool, typed);
		QFETCH(QString, changes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		SelectThings(doc, { "{@Y}C", "{@R,no-entry}ILS" });
		WED_Thing * sign = doc.Find("{@R,no-entry}ILS"), * other = doc.Find("{@Y}C");
		PropertyTable t(doc, QSize(600, 500));
		SHOW(t);
		const auto stored = [](WED_Thing * thing) { return CellOf(thing, "Name").val.string_val; };
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Name", t.model->Find(sign->GetID(), "Name").column()); }));
			t.TypeSign("5");
			if (!typed) t.ListKey(Qt::Key_Backspace);
			Qt::KeyboardModifiers m;
			if (by.contains("Ctrl")) m |= Qt::ControlModifier;
			if (by.contains("Alt")) m |= Qt::AltModifier;
			if (by.contains("Shift")) m |= Qt::ShiftModifier;
			if (by.startsWith("end"))	QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
			else if (by == "outside")	QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			else t.ListKey(by.endsWith("Return") ? Qt::Key_Return : by == "Enter" ? Qt::Key_Enter : by == "Shift+Tab" ? Qt::Key_Backtab : by.endsWith("Tab") ? Qt::Key_Tab : by == "F4" ? Qt::Key_F4 : Qt::Key_Escape, m);
			QTest::qWait(50);
			if (by.endsWith("Tab")) WED_EndCellEdit(t.table, false);		// the next one
			QVERIFY(t.IsClosed());
		}), changes.isEmpty() ? QStringList() : QStringList("Change Name"));
		const string now = typed && !changes.isEmpty() ? "{no-entry,@R}ILS5" : "{@R,no-entry}ILS";
		QCOMPARE(stored(sign), now);
		QCOMPARE(stored(other), changes == "all" ? now : string("{@Y}C"));
	}

	void RunningWEDTests::signPalette()										// all glyphs once, sorted by color, in full rows
	{
		QWidget parent;
		WED_SignWidget sign(&parent);
		parent.show();
		sign.show();
		QListWidget * list = sign.findChild<QListWidget *>();
		QVERIFY(list);
		QSet<QPair<int, int>> seen;
		for (int n = 0; n < list->count(); ++n) seen << qMakePair(list->item(n)->data(Qt::UserRole).toInt(), list->item(n)->data(Qt::UserRole + 1).toInt());
		int legal = 0;
		for (int g = glyph_A; g <= glyph_r3; ++g)
			for (parser_color_t c : { sign_color_yellow, sign_color_red, sign_color_location, sign_color_black, sign_color_independent }) legal += parser_is_color_legal(parser_glyph_t(g), c);
		QCOMPARE(list->count(), legal);
		QCOMPARE(int(seen.size()), legal);

		QMap<int, int> right;								// of each row
		for (int n = 0; n < list->count(); ++n)
		{
			const QRect cell = list->visualItemRect(list->item(n));
			QVERIFY(list->viewport()->rect().contains(cell));
			right[cell.top()] = max(right.value(cell.top()), cell.right());
		}
		QCOMPARE(int(right.size()), 9);
		for (int edge : right) QCOMPARE(edge, right.first());

		auto spoken = [&](parser_glyph_t g, parser_color_t c)	// for a screen reader
		{
			for (int n = 0; n < list->count(); ++n)
				if (list->item(n)->data(Qt::UserRole).toInt() == g && list->item(n)->data(Qt::UserRole + 1).toInt() == c) return list->item(n)->data(Qt::AccessibleTextRole).toString();
			return QString();
		};
		QCOMPARE(spoken(glyph_9, sign_color_black), QString("Black 9"));
		QCOMPARE(spoken(glyph_dash, sign_color_red), QString("Red hyphen"));
		QCOMPARE(spoken(glyph_leftup, sign_color_yellow), QString("Yellow arrow up left"));
		QCOMPARE(spoken(glyph_safety, sign_color_independent), QString("safety area"));
		QCOMPARE(spoken(glyph_r3, sign_color_yellow), QString("Yellow Roman 3"));

		// A code that can't be read changes nothing. The other one stays to the letter as it was set, also after a change that is taken back, though to_code writes
		// this sign as {@Y}AB.
		QVERIFY(sign.SetCode("{@Y}A{@Y}B") && !sign.IsChanged());
		QVERIFY(!sign.SetCode("no {sign"));
		QCOMPARE(sign.GetCode(), string("{@Y}A{@Y}B"));
		QTest::keyClick(&sign, Qt::Key_Backspace);
		QVERIFY(sign.IsChanged());
		QCOMPARE(sign.GetCode(), string("{@Y}A"));
		QTest::keyClick(&sign, 'b');
		QVERIFY(!sign.IsChanged());
		QCOMPARE(sign.GetCode(), string("{@Y}A{@Y}B"));
	}

	void RunningWEDTests::lines()
	{
		QVERIFY(WED_LinePicture({}, 20, 1).isNull() && WED_LinePicture({ 0 }, 20, 1).isNull() && WED_LinePicture({ -1 }, 20, 1).isNull());
		for (int line = line_SolidYellow; line <= line_BoundaryEdge; ++line)
			if (ENUM_Domain(line) == LinearFeature) QVERIFY2(!WED_LinePicture({ line }, 20, 1).isNull(), ENUM_Name(line));
		const QPixmap one = WED_LinePicture({ 0, line_SolidYellow }, 20, 2), two = WED_LinePicture({ line_SolidYellow, line_BrokenYellow }, 20, 2);
		QCOMPARE(one.size(), QSize(40, 40));
		QCOMPARE(one.deviceIndependentSize(), QSizeF(20, 20));
		QVERIFY(two.height() == 40 && two.width() > 80);
		QCOMPARE(two.copy(0, 0, 40, 40).toImage(), one.toImage());
		QVERIFY(two.copy(two.width() - 40, 0, 40, 40).toImage() != one.toImage());

		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "Taxi", "Mixed", "Marked", "Line" });
		PropertyTable t(doc, QSize(800, 500));
		SHOW(t);
		const auto column = [&](const char * name) { return t.model->Find(doc.Find(name)->GetID(), "Name").column(); };
		const int taxi = column("Taxi"), mixed = column("Mixed"), marked = column("Marked"), line = column("Line");
		const char * const name = "Line Attributes";
		const QStringList none, step("Change Line Attributes");
		const auto width = [&](int c) { return t.Find(name, c).data(Qt::DecorationRole).value<QPixmap>().deviceIndependentSize().width(); };
		const auto line_of = [&](const char * thing) { return CellOf(doc.Find(thing), name).val.set_val; };

		QCOMPARE(t.Find(name, taxi).data().toString(), QString("None"));
		QVERIFY(!t.Find(name, taxi).data(Qt::DecorationRole).isValid());
		QVERIFY(t.Find("= Airport Line", line).data().toString().isEmpty() && !t.Find("= Airport Line", line).data(Qt::DecorationRole).isValid());
		for (int c : { mixed, marked })
		{
			QVERIFY(!t.Find(name, c).data().isValid() && width(c) > 0);
			QVERIFY(t.Find(name, c).data(Qt::ToolTipRole).toString().contains("Solid Yellow"));
			QVERIFY(t.Find(name, c).data(Qt::AccessibleTextRole).toString().contains("Solid Yellow"));
			QVERIFY(t.Find(name, c).data(Qt::DecorationRole).value<QPixmap>().deviceIndependentSize().height() < t.table->rowHeight(0));
		}
		QVERIFY(width(mixed) > 2 * width(marked));

		// The marked cell shows them in their own colours. Qt would tint them.
		t.table->setCurrentIndex(t.Find(name, marked));
		{
			const QPixmap picture = t.Find(name, marked).data(Qt::DecorationRole).value<QPixmap>();
			const QColor middle = picture.toImage().pixelColor(picture.width() / 2, picture.height() / 2);
			const QImage cell = t.table->viewport()->grab(t.table->visualRect(t.Find(name, marked))).toImage();
			int found = 0;
			for (int x = 0; x < cell.width(); ++x) found += cell.pixelColor(x, cell.height() / 2) == middle;
			QVERIFY(found && middle.red() > middle.blue() + 50);
		}

		// Several lines, or one on only some sides: none of them is the chosen one, and a look changes nothing. A double click takes none by accident.
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (int c : { mixed, marked })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.Lists([&] { t.Cell(name, c); }));
				QCOMPARE(t.Box()->currentIndex(), -1);
				QCOMPARE(t.Box()->placeholderText(), QString(c == mixed ? "Solid Yellow, Broken Yellow" : "Solid Yellow"));
				QCOMPARE(t.Box()->geometry(), t.table->visualRect(t.Find(name, c)));
				QCOMPARE(t.Box()->itemText(0), QString("None"));
				QVERIFY(t.Box()->itemIcon(0).isNull() && !t.Box()->itemIcon(1).isNull());
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed());
			}), none);
			QCOMPARE(NewSteps(doc, [&]
			{
				t.DoubleClick(name, c);
				if (t.List()) t.ListKey(Qt::Key_Escape);		// as on the Mac, where it covers the cell
				QVERIFY(t.IsClosed());
			}), none);
		}
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// The line that some sides have already goes to all
		for (int c : { mixed, marked })
		{
			QCOMPARE(NewSteps(doc, [&]
			{
				QVERIFY(t.Lists([&] { t.Cell(name, c); }));
				t.Pick(t.Box()->findText("Solid Yellow"));
				QVERIFY(t.IsClosed());
			}), step);
			QCOMPARE(line_of(c == mixed ? "Mixed" : "Marked"), set<int>({ line_SolidYellow }));
		}
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Lists([&] { t.Cell(name, mixed); }));
			QCOMPARE(t.Box()->currentText(), QString("Solid Yellow"));
			t.Pick(0);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(t.Find(name, mixed).data().toString(), QString("None"));
	}

	void RunningWEDTests::longListsFit_data()
	{
		QTest::addColumn<QString>("window");
		QTest::addColumn<QString>("cell");
		for (const char * window : { "maximized", "small" })
			for (const char * cell : { "high", "middle", "low" }) QTest::addRow("%s, %s", window, cell) << window << cell;
	}
	// With X-Plane's library there are more lines than the screen has room for. On Wayland no program knows how much of the screen a panel of the desktop takes, so the
	// list must be a good deal lower than the screen. What isn't there can be reached.
	void RunningWEDTests::longListsFit()
	{
		QFETCH(QString, window);
		QFETCH(QString, cell);
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "Lined" });
		const string name = "Line Attributes";
		PropertyTable t(doc, QSize(500, 400));
		QVBoxLayout * column = static_cast<QVBoxLayout *>(t.window.layout());
		t.table->setFixedHeight(110);
		if (cell != "high") column->insertStretch(1);
		if (cell != "low") column->addStretch();
		const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
		if (window == "maximized")	t.window.setWindowState(Qt::WindowMaximized);
		else						t.window.move(screen.left() + 50, cell == "high" ? screen.top() + 40 : cell == "low" ? screen.bottom() - 420 : screen.center().y() - 200);
		SHOW(t);
		if (window == "maximized") QTRY_VERIFY(t.window.height() > screen.height() * 3 / 4);
		QVERIFY(t.LayOut());

		int shown = 0;												// the row that the box shows when its list opens
		const auto whole = [&](int row)
		{
			QAbstractItemView * view = t.Box()->view();
			const QRect r = view->visualRect(view->model()->index(row, 0));
			return r.isValid() && r.top() >= 0 && r.bottom() < view->viewport()->height();
		};
		const auto seen = [&](int row) { return APL || whole(row); };		// there Qt lets the arrows at the ends cover a part of it
		const auto opens = [&]										// not with Lists, which scrolls to the current row
		{
			KeepPopup keep;
			t.table->setCurrentIndex(t.Find(name));
			t.table->edit(t.Find(name));							// only the box, as Tab does it
			if (!t.Box()) return false;
			for (int n = 0; n < 100; ++n) t.Box()->insertItem(t.Box()->count() - 1, QString("Another line %1").arg(n), -2);		// new kinds of lines would stay for the other tests
			t.Cell(name);
			if (!PopupStays([&] { return t.Box() && t.Box()->view()->window() == t.List(); })) return false;
			shown = t.Box()->currentIndex();
			return true;
		};
		QVERIFY(opens());
		QAbstractItemView * view = t.Box()->view();
		const int count = t.Box()->count();
		const QRect list = t.List()->geometry(), at(t.table->viewport()->mapToGlobal(t.table->visualRect(t.Find(name)).topLeft()), t.table->visualRect(t.Find(name)).size());
		const QByteArray where = QString("%1 rows of %2 in a list at %3, %4, %5 x %6; the cell is at %7, the screen has %8").arg(view->viewport()->height() / view->visualRect(view->currentIndex()).height()).arg(count)
			.arg(list.x()).arg(list.y()).arg(list.width()).arg(list.height()).arg(at.y()).arg(screen.height()).toUtf8();
		qInfo("%s", where.constData());
		QVERIFY2(count * view->visualRect(view->currentIndex()).height() > screen.height(), where.constData());
		if (!APL)													// there the list covers the cell, as each menu of a button, and Qt knows about the Dock
		{
			QVERIFY2(list.height() <= screen.height() * 85 / 100, where.constData());
			QVERIFY(view->verticalScrollBar()->isVisible());
			if (list.height() < (screen.height() - at.height()) / 2 - 40) QVERIFY2(!list.intersects(at.adjusted(0, 1, 0, -1)), where.constData());
		}
		const QRect all = QGuiApplication::primaryScreen()->geometry();		// on Windows a list may cover the taskbar, as menus do there: UseFullScreenForPopupMenu
		if (QGuiApplication::platformName() != "wayland") QVERIFY2((IBM ? all : screen).contains(list), where.constData());
		QVERIFY(whole(shown) && shown == 1);

		// With the keyboard
		const auto current = [&] { return view->currentIndex().row(); };
		t.ListKey(Qt::Key_Home);
		QVERIFY(current() == 0 && whole(0));
		t.ListKey(Qt::Key_Down);
		QCOMPARE(current(), 1);
		t.ListKey(Qt::Key_PageDown);
		const int page = current();
		QVERIFY(page > 5 && page < count - 1 && seen(page));
		t.ListKey(Qt::Key_PageUp);
		QVERIFY(current() < page && seen(current()));
		QTest::keyClick(t.List()->windowHandle(), 'n');
		QCOMPARE(view->currentIndex().data().toString(), QString("None"));
		t.ListKey(Qt::Key_End);
		QVERIFY(current() == count - 1 && seen(count - 1));
		t.ListKey(Qt::Key_Return);
		QVERIFY(t.IsClosed());
		QCOMPARE(CellOf(doc.Find("Lined"), name).val.set_val.size(), size_t(1));

		// Now the last one is chosen, and is there as soon as the list opens. The wheel goes to the first one and back.
		QVERIFY(opens());
		view = t.Box()->view();
		QVERIFY(shown == count - 1 && seen(shown));
		const auto turn = [&](int by, int to)
		{
			for (int n = 0; n < count && !whole(to); ++n)
				QTest::wheelEvent(t.List()->windowHandle(), view->viewport()->mapTo(t.List(), view->viewport()->rect().center()), QPoint(0, by * QWheelEvent::DefaultDeltasPerStep));
			return whole(to);
		};
		QVERIFY(!whole(0) && turn(1, 0) && !whole(count - 1) && turn(-1, count - 1));
		QCOMPARE(t.Box()->currentIndex(), count - 1);				// the wheel only scrolls
		if (APL && window == "small" && cell == "middle")			// it has no scroll bar, but an arrow at each end. They need some seconds.
		{
			const auto hover = [&](bool up)
			{
				for (QWidget * w : t.List()->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
					if (w->isVisible() && w->inherits("QComboBoxPrivateScroller") && (w->y() < view->y()) == up)
					{
						QEnterEvent enter(QPointF(5, 5), w->mapTo(t.List(), QPointF(5, 5)), w->mapToGlobal(QPointF(5, 5)));
						QApplication::sendEvent(w, &enter);
						return true;
					}
				return false;
			};
			QVERIFY(hover(true));
			QTRY_VERIFY_WITH_TIMEOUT(whole(0), 20000);
			QVERIFY(hover(false));
			QTRY_VERIFY_WITH_TIMEOUT(whole(count - 1), 20000);
		}
		QVERIFY(WED_EndCellEdit(t.table, false) && t.IsClosed());
	}

	void RunningWEDTests::shortListsShowAll()										// with no scroll bar, and each name whole, also if the box is narrower
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		ExtraLibrary named({ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT lib/test/named.lin line.lin\n" }, { "line.lin", "A\n850\nLINE_PAINT\n" } }, "Custom Scenery/A library with a name that is a good deal wider than the panel, as many are");
		Doc doc;
		CHOICES(doc);
		const auto shows_all = [](QComboBox * box)
		{
			QAbstractItemView * view = box->view();
			const QModelIndex last = view->model()->index(box->count() - 1, 0);
			return !view->verticalScrollBar()->isVisible() && view->visualRect(view->model()->index(0, 0)).top() >= 0 && view->visualRect(last).bottom() < view->viewport()->height();
		};
		const auto whole_names = [](QComboBox * box) { return box->view()->viewport()->width() >= box->view()->sizeHintForColumn(0); };
		for (auto& [thing, name] : { std::pair<const char *, const char *>("09/27", "Surface"), { "09/27", "Approach Lights 1" }, { "Road", "Type" } })
		{
			SelectThings(doc, { thing });
			PropertyTable t(doc, QSize(300, 300));
			SHOW(t);
			QVERIFY(t.Lists([&] { t.Cell(name); }));
			if (string(name) == "Surface")	QVERIFY(t.Box()->count() > 20);			// has a scroll bar, which hides no part of the names
			else							QVERIFY2(shows_all(t.Box()), name);
			QVERIFY2(whole_names(t.Box()), name);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}
		Library panel(doc);
		QVERIFY(panel.IsThere());
		QVERIFY(panel.packs->findText(named.dir.dirName()) >= 0);
		panel.packs->showPopup();
		const bool all = shows_all(panel.packs), whole = whole_names(panel.packs);
		panel.packs->hidePopup();
		QVERIFY(all);
		QVERIFY(whole);
	}

	void RunningWEDTests::listEdits_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QStringList>("things");					// the edited one first. Both have the property, with other values, and the other one isn't what the edit gives.
		QTest::addColumn<QString>("by");
		QTest::addColumn<QString>("changes");					// "", "one", or "all"
		QTest::addColumn<QString>("how");						// "", "to the window": the keys, as ListKey does it, or "blinks": the list, as on the Mac
		const std::pair<const char *, std::pair<const char *, QStringList>> kinds[] = { { "choice", { "Surface", { "09/27", "Lined" } } }, { "road", { "Type", { "Lane", "Unknown" } } },
			{ "line", { "Line Attributes", { "Lined", "Marked" } } } };
		const std::pair<const char *, const char *> ends[] = {
			{ "Return", "" }, { "Escape", "" }, { "outside", "" }, { "end, save", "" }, { "end, drop", "" }, { "Down, end, save", "" }, { "Down, Escape", "" },
			{ "Down, Return", "one" }, { "Down, Ctrl+Return", "all" }, { "Down, Alt+Return", "all" }, { "Ctrl+Return", "all" },
			{ "mouse", "one" }, { "Ctrl+mouse", "all" }, { "Alt+mouse", "all" }, { "opened with Ctrl, mouse", "one" }, { "mouse, end, drop", "" }, { "mouse, end, save", "one" },
			{ "no list, Return", "" }, { "no list, end, save", "" }, { "no list, Down, end, save", "one" }, { "no list, Down, end, drop", "" }, { "no list, Down, Return", "one" },
			{ "no list, Down, Ctrl+Return", "all" }, { "no list, Down, Ctrl+Tab", "all" }, { "no list, Ctrl+Return", "all" },
			{ "no list, Ctrl+Tab", "" }, { "no list, Down, held Ctrl+Tab", "all" }, { "no list, Down, held Ctrl+Return", "all" }, { "no list, no choice, Ctrl+Return", "" },
			{ "Ctrl+Tab", "" }, { "held Ctrl+Tab", "" }, { "Down, held Ctrl+Return", "all" },
			{ "Alt+Tab", "" }, { "Down, Alt+Tab", "" }, { "Down, Alt+Shift+Tab", "" }, { "Down, held Alt+Tab", "" }, { "no list, Alt+Tab", "" }, { "no list, Down, Alt+Tab", "one" },
			{ "Alt+Down", "" }, { "Down, Alt+Down", "" }, { "F4", "" }, { "Down, F4", "" }, { "Down, Ctrl+F4", "" }, { "Down, Alt+Up, Alt+Down", "" },
			{ "Down, Ctrl+Space, Escape", "" }, { "Down, Alt+Space, Escape", "" }, { "Down, repeated Ctrl+Return, Escape", "" },
			{ "no list, Alt+Up, end, save", "one" }, { "no list, Ctrl+Down, end, save", "" }, { "no list, Ctrl+Space, end, save", "" },
			{ "keyboard goes", "" }, { "Down, keyboard goes", "" } };
		// No code for the end of an edit asks for the kind, only what reads and writes the value does. So for a road and a line one row for each way through that code.
		const QStringList others = { "Down, Return", "Down, Ctrl+Return", "Down, Alt+Return", "Ctrl+Return", "mouse", "Down, Escape", "Down, F4", "Down, Alt+Tab", "Down, repeated Ctrl+Return, Escape",
			"no list, Down, end, save", "no list, Down, end, drop", "no list, Down, Alt+Tab", "no list, Ctrl+Tab", "no list, Ctrl+Return", "no list, no choice, Ctrl+Return" };
		for (auto& [kind, what] : kinds)
			for (auto& [by, changes] : ends)
				if (!strcmp(kind, "choice") || others.contains(by)) QTest::addRow("%s, %s", kind, by) << what.first << what.second << by << changes << "";
		const std::pair<const char *, const char *> keys[] = {
			{ "Return", "" }, { "Escape", "" }, { "Down, Return", "one" }, { "Down, Ctrl+Return", "all" }, { "F4", "" }, { "Down, F4", "" }, { "Alt+Down", "" }, { "Down, Alt+Down", "" },
			{ "Alt+Tab", "" }, { "Down, Alt+Tab", "" }, { "Down, Alt+Shift+Tab", "" }, { "Down, held Alt+Tab", "" }, { "no list, Down, list, Alt+Tab", "one" }, { "no list, Down, list, F4", "one" } };
		for (const char * how : { "to the window", "blinks" })
			for (auto& [by, changes] : keys) QTest::addRow("%s, %s, %s", kinds[0].first, how, by) << kinds[0].second.first << kinds[0].second.second << by << changes << how;
	}
	void RunningWEDTests::listEdits()										// how the edit of a choice ends
	{
		QFETCH(QString, name);
		QFETCH(QStringList, things);
		QFETCH(QString, by);
		QFETCH(QString, changes);
		QFETCH(QString, how);
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, things);
		Blinking blinking;
		const bool to_window = how == "to the window";
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		const string prop = name.toStdString();
		WED_Thing * thing = doc.Find(things[0].toStdString()), * other = doc.Find(things[1].toStdString());
		const auto at = [&] { return t.model->Find(thing->GetID(), prop); };
		const auto value = [&](WED_Thing * of) { return CellOf(of, prop).val; };
		const PropertyVal_t first = value(thing), other_first = value(other);
		QVERIFY(!WED_SameValue(first, other_first));
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const Qt::KeyboardModifiers m = by.contains("Ctrl+") ? Qt::ControlModifier : by.contains("Alt+Shift+") ? Qt::AltModifier | Qt::ShiftModifier : by.contains("Alt+") ? Qt::AltModifier : Qt::NoModifier;
		int row = -1, picked = -1;
		QCOMPARE(NewSteps(doc, [&]
		{
			bool list = !by.startsWith("no list");
			if (list)	QVERIFY(t.Lists([&] { t.Cell(prop, at().column(), by.startsWith("opened with Ctrl") ? Qt::ControlModifier : Qt::NoModifier); }));
			else
			{
				t.table->setFocus();
				t.table->setCurrentIndex(at());
				QVERIFY(t.HasFocus());
				t.table->edit(at());							// as Tab does it
				QVERIFY(t.Box() && t.Box()->hasFocus() && !t.List());
			}
			row = t.Box()->currentIndex();
			QVERIFY(row >= 0);
			const bool down = by.startsWith("Down") || by.startsWith("no list, Down");		// Alt+Down closes the list
			const int to = down || by.contains("mouse") ? (row + 1) % t.Box()->count() : row;
			if (down)
			{
				const int key = to ? Qt::Key_Down : Qt::Key_Home;
				if (list)	t.ListKey(key, Qt::NoModifier, to_window);
				else		t.Key(key);
			}
			if (by.contains(", list,"))							// a key has changed the box, and then its list is opened
			{
				QVERIFY(t.Lists([&] { t.Box()->showPopup(); }));
				list = true;
			}
			if (how == "blinks") t.Box()->setStyle(&blinking);
			picked = t.Box()->itemData(to).toInt();
			if (by.contains("mouse")) t.Pick(to, m);
			// Keys whose Ctrl or Alt means something else. None of them ends the edit.
			if (by.contains("Alt+Up"))
			{
				if (row == 0 && !list) t.Key(Qt::Key_Down);			// it has to go somewhere
				if (list)	t.ListKey(Qt::Key_Up, Qt::AltModifier);
				else		t.Key(Qt::Key_Up, Qt::AltModifier);
				if (row == 0 && !list) t.Key(Qt::Key_Down);
				picked = t.Box()->currentData().toInt();
			}
			if (by.contains("Space"))
			{
				if (list)	t.ListKey(Qt::Key_Space, m);
				else		t.Key(Qt::Key_Space, m);
			}
			if (by.contains("Ctrl+Down")) t.Key(Qt::Key_Down, m);
			if (by.contains("repeated"))
				for (int n = 0; n < 3; ++n)
				{
					qt_handleKeyEvent(t.List()->windowHandle(), QEvent::KeyPress, Qt::Key_Return, m, "\r", true);
					QVERIFY(t.List());
				}
			if (list && !by.contains("mouse")) QVERIFY(t.List());
			if (by.endsWith("keyboard goes"))							// to another program, and comes back
			{
				for (QWindow * to : { static_cast<QWindow *>(nullptr), t.window.windowHandle() })
				{
					KeyboardTo(to);
					QTest::qWait(50);
					QVERIFY(!t.List() && !t.Box());
				}
			}
			else if (by.contains("end,"))
			{
				QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
				QVERIFY(!WED_GetCellEditor(t.table) && !t.List() && t.HasFocus());		// at once
				QCOMPARE(WED_SameValue(value(thing), first), changes.isEmpty());
			}
			else if (by == "outside")		QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			else if (!by.contains("mouse"))
			{
				const int key = by.endsWith("Return") ? Qt::Key_Return : by.endsWith("Shift+Tab") ? Qt::Key_Backtab : by.endsWith("Tab") ? Qt::Key_Tab : by.endsWith("Down") ? Qt::Key_Down : by.endsWith("F4") ? Qt::Key_F4 : Qt::Key_Escape;
				if (by.contains("no choice"))					// it is gone before Qt saves
				{
					qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyPress, Qt::Key(key), m);
					t.Box()->setCurrentIndex(-1);
					qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key(key), m);
				}
				else if (list)	t.ListKey(key, key == Qt::Key_Escape ? Qt::NoModifier : m, to_window);
				else			t.Key(key, key == Qt::Key_Escape ? Qt::NoModifier : m);
				if (list && !by.endsWith("Return") && !by.endsWith("Ctrl+Tab")) QVERIFY(!t.List());		// at once. Only what was picked may blink.
				for (int n = 0; by.contains("held") && n < 5; ++n)
				{
					QWindow * to = t.List() ? t.List()->windowHandle() : t.window.windowHandle();
					qt_handleKeyEvent(to, QEvent::KeyPress, key, m, key == Qt::Key_Tab ? "\t" : "\r", true);
					QTest::qWait(10);
				}
			}
			if (by.endsWith("Tab") && !changes.isEmpty()) QTRY_VERIFY(!WED_SameValue(value(thing), first));
			if (by.endsWith("Tab") && by.contains("Alt+"))			// a key of the system: the edit is over. Its repeats only go on in the table.
			{
				QVERIFY(!t.List());
				QTest::qWait(50);
				QVERIFY(!t.Box() && (by.contains("held") || t.table->currentIndex() == at()));
			}
			else if (by.endsWith("Tab")) WED_EndCellEdit(t.table, false);
			if (by == "no list, Down, list, F4")					// only the list is closed: the box has a new value, which isn't lost
			{
				QTest::qWait(50);
				QVERIFY(!t.List() && t.Box() && t.Box()->currentData().toInt() == picked);
				QVERIFY(WED_SameValue(value(thing), first));
				t.Key(Qt::Key_Return);
			}
			QVERIFY(t.IsClosed());
			QTest::qWait(50);
			QVERIFY(t.IsClosed());								// and stays so, also if the key comes to the table afterwards
		}), changes.isEmpty() ? QStringList() : QStringList("Change " + name));
		if (changes.isEmpty())
		{
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			return;
		}
		PropertyVal_t wanted(first);
		wanted.int_val = picked;
		if (first.prop_kind == prop_EnumSet) wanted.set_val = { picked };
		QVERIFY(WED_SameValue(value(thing), wanted));
		QVERIFY(WED_SameValue(value(other), changes == "all" ? wanted : other_first));
		if (!by.endsWith("Tab")) QVERIFY(t.Current() == prop && t.HasFocus());
	}

	// One of each kind of list: a choice, a road, a line, and several choices
	void	RunningWEDTests::WithLists(Doc& doc)								// needs ROADS_LIBRARY
	{
		WithSets(doc);
		if (!QTest::currentTestFailed()) QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToChoose().c_str()), string());
	}
	#define LISTS(doc)	do { WithLists(doc); if (QTest::currentTestFailed()) return; } while (0)

	void RunningWEDTests::arrowsOfLists()									// each cell that opens a list has one, and its value ends before it
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		LISTS(doc);
		SelectThings(doc, { "09/27", "Road", "Lined", "Zone", "Hangar" });
		ArrowsAndCells style;
		PropertyTable t(doc, QSize(900, 400));
		t.table->setStyle(&style);
		SHOW(t);
		set<int> kinds;
		int cut = 0, pictures = 0;
		for (int width : { 200, 60 })
		{
			for (int column = 0; column < t.model->columnCount(); ++column) t.table->setColumnWidth(column, width);
			QTest::qWait(20);								// for the scroll bar
			for (int column = 0; column < t.model->columnCount(); ++column)
				for (int row = 0; row < t.model->rowCount(); ++row)
				{
					const QModelIndex at = t.model->index(row, column);
					WED_PropertyCell cell;
					if (!t.model->GetCell(at, cell)) continue;
					const auto kind = cell.info.prop_kind;
					const bool list = cell.can_edit && (kind == prop_Enum || kind == prop_EnumSet || kind == prop_RoadType);
					t.table->scrollTo(at);
					style.arrows.clear();
					style.cells.clear();
					t.table->viewport()->grab();
					const QRect all = t.table->visualRect(at);
					vector<QRect> arrows;
					for (const QRect& arrow : style.arrows)
						if (all.intersects(arrow)) arrows.push_back(arrow);
					const string what = t.model->GetName(row) + " of " + std::to_string(column) + ": " + std::to_string(arrows.size()) + (list ? " for a list" : "");
					QVERIFY2(arrows.size() == (list ? 1u : 0u), what.c_str());
					if (!list) continue;
					QVERIFY2(all.contains(arrows[0]) && arrows[0].center().x() > all.right() - 20 && qAbs(arrows[0].center().y() - all.center().y()) <= 1, what.c_str());
					kinds.insert(kind == prop_EnumSet ? 1000 + cell.info.exclusive : int(kind));
					const auto drawn = std::find_if(style.cells.begin(), style.cells.end(), [&](const QStyleOptionViewItem& o) { return o.rect == all; });
					QVERIFY2(drawn != style.cells.end(), what.c_str());
					const QString full = at.data().toString();
					const int right = drawn->features & QStyleOptionViewItem::HasDecoration ? style.subElementRect(QStyle::SE_ItemViewItemDecoration, &*drawn, t.table).left() + drawn->decorationSize.width()
						: style.subElementRect(QStyle::SE_ItemViewItemText, &*drawn, t.table).left() + drawn->fontMetrics.horizontalAdvance(drawn->text);
					QVERIFY2(right <= arrows[0].left(), what.c_str());
					QVERIFY2(drawn->text == full || (drawn->text.endsWith(QChar(0x2026)) && full.startsWith(drawn->text.chopped(1))), what.c_str());
					cut += drawn->text != full;
					pictures += drawn->features.testFlag(QStyleOptionViewItem::HasDecoration);
				}
		}
		QCOMPARE(kinds, set<int>({ prop_Enum, prop_RoadType, 1000, 1001 }));
		QVERIFY(cut > 0 && pictures > 0);

		// A column that is made as wide as its texts has room for the arrow too
		const QModelIndex surface = t.Find("Surface", t.model->Find(doc.Find("09/27")->GetID(), "Surface").column());
		t.table->resizeColumnToContents(surface.column());
		t.table->scrollTo(surface);
		for (int row = 0; row < t.model->rowCount(); ++row)
		{
			const QModelIndex at = t.model->index(row, surface.column());
			t.table->scrollTo(at);
			style.cells.clear();
			t.table->viewport()->grab();
			for (const QStyleOptionViewItem& o : style.cells)
				if (o.rect == t.table->visualRect(at)) QCOMPARE(o.text, at.data().toString());
		}

		// The arrow takes no click away
		t.table->setColumnWidth(surface.column(), 200);
		t.table->scrollTo(surface);
		const QRect cell = t.table->visualRect(surface);
		QVERIFY(t.Lists([&] { QTest::mouseClick(t.window.windowHandle(), Qt::LeftButton, Qt::NoModifier, t.table->viewport()->mapTo(&t.window, QPoint(cell.right() - 8, cell.center().y()))); }));
		QCOMPARE(t.Current(), string("Surface"));
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());
	}

	void RunningWEDTests::keysOpenLists_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("thing");
		QTest::addColumn<int>("key");
		QTest::addColumn<int>("with");
		QTest::addColumn<QString>("typed");
		const std::pair<const char *, std::pair<const char *, const char *>> kinds[] = { { "choice", { "Surface", "09/27" } }, { "road", { "Type", "Road" } }, { "line", { "Line Attributes", "Lined" } },
			{ "several", { "Exclusions", "Zone" } } };
		struct { const char * name; Qt::Key key; int with; const char * typed; } keys[] = { { "Return", Qt::Key_Return, Qt::NoModifier, "\r" }, { "Enter", Qt::Key_Enter, Qt::KeypadModifier, "\r" },
			{ "Space", Qt::Key_Space, Qt::NoModifier, " " }, { "F4", Qt::Key_F4, Qt::NoModifier, "" }, { "Alt+Down", Qt::Key_Down, Qt::AltModifier, "" } };
		// Enter, F4 and Alt+Down go the same way as Return in WED_PropertyView, whatever list it is. Space goes another one in Qt.
		const QStringList others = { "Return", "Space" };
		for (auto& [kind, what] : kinds)
			for (auto& k : keys)
				if ((strcmp(kind, "road") && strcmp(kind, "line")) || others.contains(k.name)) QTest::addRow("%s, %s", kind, k.name) << what.first << what.second << int(k.key) << k.with << k.typed;
	}
	void RunningWEDTests::keysOpenLists()									// on a closed cell, as with a QComboBox
	{
		QFETCH(QString, name);
		QFETCH(QString, thing);
		QFETCH(int, key);
		QFETCH(int, with);
		QFETCH(QString, typed);
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		LISTS(doc);
		SelectThings(doc, { thing });
		PropertyTable t(doc, QSize(500, 600));
		SHOW(t);
		const string prop = name.toStdString();
		const bool several = name == "Exclusions";
		const QByteArray text = typed.toUtf8();
		const Qt::KeyboardModifiers m(with);
		const auto open = [&]
		{
			t.table->setFocus();
			t.table->setCurrentIndex(t.Find(prop));
			const auto press = [&] { qt_handleKeyEvent(t.Window(), QEvent::KeyPress, key, m, text.constData()); };
			const bool opened = t.HasFocus() && (several ? t.Pops(press) : t.Lists(press));
			if (!opened) return false;
			t.HeldKey(key, m, text.constData());			// does nothing more
			const bool stays = several ? t.Pops([] { }) : t.Lists([] { });
			qt_handleKeyEvent(t.Window(), QEvent::KeyRelease, key, m, text.constData());
			return stays;
		};
		const auto stays_closed = [&]
		{
			if (!t.IsClosed()) return false;
			t.HeldKey(Qt::Key_Return, Qt::NoModifier, "\r");		// the one that has picked
			QTest::qWait(50);
			return !t.List() && !WED_GetCellEditor(t.table) && t.HasFocus() && t.Current() == prop;
		};
		const PropertyVal_t first = CellOf(doc.Find(thing.toUtf8().constData()), prop).val;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open());
			t.ListKey(Qt::Key_Down);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(stays_closed());
		}), QStringList());
		QVERIFY(WED_SameValue(CellOf(doc.Find(thing.toUtf8().constData()), prop).val, first));
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(open());
			const bool last = !several && t.Box()->currentIndex() == t.Box()->count() - 1;
			t.ListKey(last ? Qt::Key_Up : Qt::Key_Down);
			if (several) t.ListKey(Qt::Key_Space);
			t.ListKey(Qt::Key_Return);
			QVERIFY(stays_closed());
		}), QStringList(QString("Change " + name)));
		QVERIFY(!WED_SameValue(CellOf(doc.Find(thing.toUtf8().constData()), prop).val, first));
	}

	void RunningWEDTests::keysOpenOnlyLists()								// a text begins with F2 and letters as before, and on the Mac with Return
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(500, 600));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			for (const char * name : { "Width", "Name", "Class" })
				for (int key : { Qt::Key_Return, Qt::Key_F4, Qt::Key_Down })
				{
					if (APL && key == Qt::Key_Return) continue;
					t.table->setCurrentIndex(t.Find(name));
					t.Key(key, key == Qt::Key_Down ? Qt::AltModifier : Qt::NoModifier);
					QVERIFY2(!t.List() && !WED_GetCellEditor(t.table), name);
				}
			t.table->setCurrentIndex(t.Find("Surface"));
			for (Qt::KeyboardModifier m : { Qt::ControlModifier, Qt::AltModifier })			// "for all" ends an edit, it begins none
			{
				if (!APL) t.Key(Qt::Key_Return, m);
				QVERIFY(!t.List() && !WED_GetCellEditor(t.table));
			}
		}), QStringList());
	}

	// Qt's lists don't get lower than about four rows by themselves
	void RunningWEDTests::fewChoicesLeaveNoRoom()
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Route" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		const string name = "ILS Precision Area";
		QVERIFY(t.Pops([&] { t.Cell(name); }));
		QListWidget * ticks = t.Ticks();
		QCOMPARE(ticks->count(), 2);
		QCOMPARE(ticks->viewport()->height(), 2 * ticks->sizeHintForRow(0));
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());
	}

	// It has a frame then, and Qt gives it the width that it had at the side
	void RunningWEDTests::floatingPropertiesShowAllTabs()
	{
		NEED_SCREEN(1400, 650);								// in a narrow window Qt makes the panel narrower than its tabs, and it floats as narrow
		SetDefaultWindow(1400, 800);
		Doc doc = NewDoc();
		FILL(doc);
		Panels p(doc);
		QTRY_VERIFY2(p.TabsInView(), qPrintable(p.Places()));
		p.properties->setFloating(true);
		QVERIFY(QTest::qWaitForWindowExposed(p.properties->windowHandle()));
		QTRY_VERIFY2(p.TabsInView(), qPrintable(p.Places()));
	}

	void RunningWEDTests::severalChoices()
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const string name = "Exclusions";
		const QStringList none, step("Change Exclusions"), first("Objects");
		const auto text = [&] { return t.Find(name).data().toString(); };
		const auto key = [&](QEvent::Type type, int code, const char * typed) { qt_handleKeyEvent(w, type, code, Qt::NoModifier, typed); };

		// Each way in opens it, ticks nothing, and the key that did it does nothing more while it is held. The first row is the current one.
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		for (const char * in : { "click", "F2", "letter", "Space", "Tab", "input method" })
		{
			const QString how = in;
			QCOMPARE(NewSteps(doc, [&]
			{
				t.At(name);
				t.table->setFocus();
				t.table->setCurrentIndex(how == "Tab" ? t.model->index(t.Find(name).row() - 1, 0) : t.Find(name));
				QVERIFY(t.HasFocus());
				const int code = how == "F2" ? (APL ? Qt::Key_Return : Qt::Key_F2) : how == "Space" ? Qt::Key_Space : Qt::Key_D;
				const char * typed = how == "Space" ? " " : how == "letter" ? "d" : APL ? "\r" : "";
				const bool is_key = how == "F2" || how == "Space" || how == "letter";
				QVERIFY2(t.Pops([&]
				{
					if (how == "click")					t.Cell(name);
					else if (how == "Tab")				t.table->setCurrentIndex(t.Find(name)), t.table->edit(t.Find(name));		// as Qt does it for Tab
					else if (how == "input method")		t.Compose("", "d");
					else								key(QEvent::KeyPress, code, typed);
				}), in);
				if (is_key) t.HeldKey(code, Qt::NoModifier, typed);
				if (is_key) t.HeldKey(Qt::Key_Return, Qt::ControlModifier, "\r");		// opens it on the Mac
				QVERIFY2(t.Pops([] { }), in);
				if (is_key) key(QEvent::KeyRelease, code, typed);
				QCOMPARE(t.Ticked(), first);
				if (how != "letter") QCOMPARE(t.Ticks()->currentRow(), 0);
				QCOMPARE(t.Popup()->geometry(), t.table->visualRect(t.Find(name)));
				QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(t.Ticks()));
				t.ListKey(Qt::Key_Escape);
				QVERIFY2(t.IsClosed() && t.HasFocus(), in);
				QCOMPARE(t.Current(), name);
			}), none);
			if (QTest::currentTestFailed()) return;
		}
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// All choices are there. Ticks with the mouse and with keys: one step, when it closes
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			PropertyDict_t all;
			WED_PropertyChoices(doc.Find("Zone"), CellOf(doc.Find("Zone"), name), all);
			QCOMPARE(t.Ticks()->count(), int(all.size()));
			t.Tick("Facades");
			t.Tick("Forests");
			QCOMPARE(t.Ticked(), QStringList({ "Objects", "Facades", "Forests" }));
			t.Ticks()->setCurrentItem(t.TickItem("Objects"));
			t.ListKey(Qt::Key_Space);
			t.HeldKey(Qt::Key_Space, Qt::NoModifier, " ");
			QCOMPARE(t.Ticked(), QStringList({ "Facades", "Forests" }));
			t.ListKey(Qt::Key_Down);
			t.ListKey(Qt::Key_Space);
			QCOMPARE(t.Ticked(), QStringList("Forests"));
			t.Tick("Lines");
			QCOMPARE(text(), QString("Objects"));					// nothing is written yet
			QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(text(), QString("Forests, Lines"));
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);

		// A change from outside, as the document redraws the table: the ticks stay
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			t.Tick("Facades");
			emit t.model->dataChanged(t.Find(name), t.Find(name));
			QCOMPARE(t.Ticked(), QStringList({ "Objects", "Facades" }));
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}), none);

		// None at all. A ramp must have one, and refuses that as it always has.
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(name); }));
			t.Tick("Objects");
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), step);
		QCOMPARE(text(), QString("None"));
		SelectThings(doc, { "Ramp" });
		t.model->Fill();
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Equipment Type"); }));
			t.Tick("Props");
			t.ListKey(Qt::Key_Return);
			QVERIFY(t.IsClosed());
		}), none);
		QCOMPARE(t.Find("Equipment Type").data().toString(), QString("Props"));

		// The table goes while it is open
		QVERIFY(t.Pops([&] { t.Cell("Equipment Type"); }));
	}

	void RunningWEDTests::setEdits_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QStringList>("things");				// the edited one first, with "had". The other one has another value.
		QTest::addColumn<QString>("tick");
		QTest::addColumn<QString>("by");
		QTest::addColumn<QString>("changes");					// "", "one", or "all"
		const std::pair<const char *, const char *> ends[] = {
			{ "Return", "" }, { "Enter", "" }, { "Escape", "" }, { "Tab", "" }, { "Shift+Tab", "" }, { "outside", "" }, { "Ctrl+outside", "" }, { "cell", "" }, { "Ctrl+cell", "" }, { "other cell", "" },
			{ "F4", "" }, { "Alt+Down", "" }, { "keyboard goes", "" }, { "Alt, keyboard goes", "" }, { "end, save", "" }, { "end, drop", "" }, { "filled again", "" },
			{ "Ctrl+Return", "all" }, { "Alt+Return", "all" }, { "Ctrl+Alt+Return", "" }, { "Ctrl+Tab", "" }, { "Ctrl+Shift+Tab", "" }, { "Alt+Tab", "" }, { "held Alt+Tab", "" }, { "held Ctrl+Return", "all" }, { "held Ctrl+Tab", "" },
			{ "tick, Return", "one" }, { "tick, Enter", "one" }, { "tick, Escape", "" }, { "tick, Tab", "one" }, { "tick, Shift+Tab", "one" }, { "tick, outside", "one" }, { "tick, Ctrl+outside", "one" },
			{ "tick, Alt+outside", "one" }, { "tick, cell", "one" }, { "tick, Ctrl+cell", "one" }, { "tick, other cell", "one" },
			{ "tick, F4", "one" }, { "tick, Ctrl+F4", "one" }, { "tick, Alt+Down", "one" }, { "tick, keyboard goes", "one" }, { "tick, Ctrl, keyboard goes", "one" }, { "tick, Alt, keyboard goes", "one" },
			{ "tick, end, save", "one" }, { "tick, end, drop", "" }, { "tick, outside, end, drop", "" }, { "tick, Ctrl+outside, end, save", "one" }, { "tick, filled again", "" },
			{ "tick, Ctrl+Return", "all" }, { "tick, Alt+Return", "all" }, { "tick, Ctrl+Alt+Return", "one" }, { "tick, Ctrl+Tab", "all" }, { "tick, Ctrl+Shift+Tab", "all" }, { "tick, Alt+Tab", "one" }, { "tick, Alt+Shift+Tab", "one" }, { "tick, held Alt+Tab", "one" },
			{ "tick, Ctrl+Alt+Tab", "one" }, { "tick, held Ctrl+Return", "all" }, { "tick, held Return", "one" }, { "tick, held Ctrl+Tab", "all" }, { "tick, Ctrl+Return, then Return", "all" },
			{ "tick, Return, then Ctrl+Return", "one" }, { "tick with Ctrl, Return", "one" }, { "tick twice, Return", "" }, { "tick twice, outside", "" }, { "tick twice, Ctrl+Tab", "" } };
		for (auto& [by, changes] : ends) QTest::addRow("zone, %s", by) << "Exclusions" << QStringList({ "Zone", "Other zone" }) << "Forests" << by << changes;
		for (auto& [by, changes] : ends)						// stored in another way, which the end of an edit doesn't know
			if (QStringList({ "Return", "Ctrl+Return", "tick, Return", "tick, Ctrl+Return" }).contains(by)) QTest::addRow("ramp, %s", by) << "Equipment Type" << QStringList({ "Ramp", "Other ramp" }) << "Jets" << by << changes;
	}
	void RunningWEDTests::setEdits()											// how the edit of several choices ends, and who gets them
	{
		QFETCH(QString, name);
		QFETCH(QStringList, things);
		QFETCH(QString, tick);
		QFETCH(QString, by);
		QFETCH(QString, changes);
		Doc doc;
		SETS(doc);
		SelectThings(doc, things);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const string prop = name.toStdString();
		WED_Thing * thing = doc.Find(things[0].toStdString()), * other = doc.Find(things[1].toStdString());
		const auto at = [&] { return t.model->Find(thing->GetID(), prop); };
		const auto value = [&](WED_Thing * of) { return CellOf(of, prop).val.set_val; };
		const set<int> first = value(thing), other_first = value(other);
		QVERIFY(first != other_first && first.size() == 1);
		const QByteArray before = JsonOf(WED_GetWorld(doc.d));
		const QString last = by.section(", ", by.contains(", then") || by.contains("keyboard goes") || by.contains("end,") ? -2 : -1);
		Qt::KeyboardModifiers m;
		if (last.contains("Ctrl")) m |= Qt::ControlModifier;
		if (last.contains("Alt")) m |= Qt::AltModifier;
		if (last.contains("Shift+")) m |= Qt::ShiftModifier;
		set<int> wanted = first;
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell(prop, at().column()); }));
			if (by.startsWith("tick"))
			{
				t.Tick(tick.toUtf8().constData(), by.startsWith("tick with Ctrl") ? Qt::ControlModifier : Qt::NoModifier);
				if (by.startsWith("tick twice"))	t.Tick(tick.toUtf8().constData());
				else								wanted.insert(t.TickItem(tick.toUtf8().constData())->data(Qt::UserRole).toInt());
			}
			const auto press = [&](QWindow * to, int key, Qt::KeyboardModifiers with) { qt_handleKeyEvent(to, QEvent::KeyPress, key, with, key == Qt::Key_Tab || key == Qt::Key_Backtab ? "\t" : "\r"); };
			if (by.contains("outside"))		PropertyTable::ClickNow(w, QPoint(1, 1), by.contains("Ctrl+") ? Qt::ControlModifier : by.contains("Alt+") ? Qt::AltModifier : Qt::NoModifier);
			if (last.endsWith("other cell"))		t.Cell("Name", at().column());
			else if (last.endsWith("cell"))
			{
				QTest::qWait(QApplication::doubleClickInterval() + 50);
				t.Cell(prop, at().column(), m);
			}
			else if (by.endsWith("keyboard goes"))					// to another program, as with Alt+Tab, and comes back
			{
				if (m) press(t.List()->windowHandle(), m & Qt::AltModifier ? Qt::Key_Alt : Qt::Key_Control, m);
				for (QWindow * to : { static_cast<QWindow *>(nullptr), w })
				{
					KeyboardTo(to);
					QTest::qWait(50);
					QVERIFY(!t.List() && !t.Popup());
				}
				if (m) qt_handleKeyEvent(w, QEvent::KeyRelease, m & Qt::AltModifier ? Qt::Key_Alt : Qt::Key_Control, Qt::NoModifier);
			}
			else if (by.endsWith("filled again"))
			{
				WED_GetSelect(doc.d)->Clear();						// no step for this
				t.model->Fill();
			}
			else if (by.contains("end,"))
			{
				// The popup is closed before the value is saved, as that can show an alert
				QPointer<QWidget> popup(t.Ticks()->window());
				int saves = 0, open = 0;
				connect(t.table->itemDelegate(), &QAbstractItemDelegate::commitData, &t.window, [&] { ++saves; open += popup && popup->isVisible(); });
				QVERIFY(WED_EndCellEdit(t.table, by.endsWith("save")));
				QVERIFY(!WED_GetCellEditor(t.table) && !t.List());		// at once
				QCOMPARE(saves, by.endsWith("save") ? 1 : 0);
				QCOMPARE(open, 0);
				disconnect(t.table->itemDelegate(), &QAbstractItemDelegate::commitData, &t.window, nullptr);
				QCOMPARE(value(thing) == first, changes.isEmpty());
			}
			else if (!by.contains("outside"))
			{
				const int key = last.contains("Return") ? Qt::Key_Return : last.endsWith("Enter") ? Qt::Key_Enter : last.endsWith("Shift+Tab") ? Qt::Key_Backtab : last.endsWith("Tab") ? Qt::Key_Tab
					: last.endsWith("Down") ? Qt::Key_Down : last.endsWith("F4") ? Qt::Key_F4 : Qt::Key_Escape;
				if (by.contains(", then"))							// before Qt saves
				{
					press(t.List()->windowHandle(), key, by.contains("Ctrl+Return, then") ? Qt::ControlModifier : Qt::NoModifier);
					QVERIFY(!t.List() && value(thing) == first);
					press(w, key, by.contains("then Ctrl") ? Qt::ControlModifier : Qt::NoModifier);
				}
				else press(t.List()->windowHandle(), key, m);
				if (last.contains("held")) t.HeldKey(key, m, key == Qt::Key_Return ? "\r" : "\t");
				qt_handleKeyEvent(w, QEvent::KeyRelease, key, Qt::NoModifier);
			}
			QTest::qWait(50);
			const bool goes_on = last.endsWith("Tab") && (m & Qt::ControlModifier || !(m & Qt::AltModifier));		// Alt+Tab is a key of the system, and the edit is over
			if (!last.endsWith("other cell") && last != "held Alt+Tab") QVERIFY((t.table->currentIndex() != at()) == goes_on);
			if (last.contains("held Ctrl+Tab")) QVERIFY(t.Popup() ? t.Popup()->Content()->isVisible() : t.Editor() || t.Box());		// and what is open there takes keys
			if (goes_on || last.endsWith("other cell"))	WED_EndCellEdit(t.table, false);
			QVERIFY(t.IsClosed());
			QTest::qWait(50);
			QVERIFY(t.IsClosed());								// and stays so
		}), changes.isEmpty() ? QStringList() : QStringList("Change " + name));
		if (QTest::currentTestFailed()) return;
		if (changes.isEmpty())
		{
			if (by.endsWith("filled again")) SelectThings(doc, things);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before);
			return;
		}
		QCOMPARE(value(thing), wanted);
		QCOMPARE(value(other), changes == "all" ? wanted : other_first);		// all of it: the other one loses what the first hasn't
		if (!last.endsWith("Tab") && !last.endsWith("other cell") && !by.contains("outside")) QVERIFY(t.Current() == prop && t.HasFocus());
	}

	void RunningWEDTests::setCellsInARow()									// Tab from popup to popup, and from a field into one
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone", "Other zone" });
		PropertyTable t(doc, QSize(600, 500));
		SHOW(t);
		QCOMPARE(NewSteps(doc, [&]
		{
			QVERIFY(t.Pops([&] { t.Cell("Exclusions", 0); }));
			t.Tick("Forests");
			QVERIFY(t.Pops([&] { t.ListKey(Qt::Key_Tab); }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 1));
			t.Tick("Forests");
			QVERIFY(t.Pops([&] { t.ListKey(Qt::Key_Backtab, Qt::ShiftModifier); }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 0));
			// Held Ctrl+Tab goes on by one, and its popup stays
			t.Tick("Beaches");
			QVERIFY(t.Pops([&] { qt_handleKeyEvent(t.List()->windowHandle(), QEvent::KeyPress, Qt::Key_Tab, Qt::ControlModifier); }));
			t.HeldKey(Qt::Key_Tab, Qt::ControlModifier, "\t");
			QVERIFY(t.Pops([] { }));
			QCOMPARE(t.table->currentIndex(), t.Find("Exclusions", 1));
			qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key_Tab, Qt::ControlModifier);
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed() && t.HasFocus());
		}), QStringList({ "Change Exclusions", "Change Exclusions", "Change Exclusions" }));
		for (const char * thing : { "Zone", "Other zone" }) QCOMPARE(CellOf(doc.Find(thing), "Exclusions").val.set_val.size(), size_t(3));
	}

	void RunningWEDTests::endWaitsForOtherWrite_data()
	{
		QTest::addColumn<QString>("by");
		for (const char * by : { "set, F4", "choice, Return", "choice, Ctrl+Return" }) QTest::newRow(by) << by;
	}
	void RunningWEDTests::endWaitsForOtherWrite()							// something else asks when a popup or a list says that the edit is over: it is saved after that, and for the same objects
	{
		QFETCH(QString, by);
		const bool is_set = by.startsWith("set"), all = by.contains("Ctrl");
		Doc doc;
		SETS(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		const string prop = is_set ? "Exclusions" : "Size";
		WED_Thing * thing = doc.Find(is_set ? "Zone" : "Ramp"), * other = doc.Find(is_set ? "Other zone" : "Other ramp"), * runway = doc.Find("09/27");
		SelectThings(doc, { is_set ? "Zone" : "Ramp", is_set ? "Other zone" : "Other ramp" });
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		const PropertyVal_t first = CellOf(thing, prop).val, other_first = CellOf(other, prop).val;
		const auto open = [&] { t.Cell(prop, t.model->Find(thing->GetID(), prop).column()); };
		QPointer<QWidget> editor;
		bool waits = false;
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(100, &loop, &QEventLoop::quit);
			loop.exec();
			waits = editor && !editor->isHidden() && WED_SameValue(CellOf(thing, prop).val, first);
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		QVERIFY(is_set ? t.Pops(open) : t.Lists(open));
		editor = WED_GetCellEditor(t.table);
		if (is_set)	t.Tick("Forests");
		else		t.ListKey(t.Box()->currentIndex() + 1 < t.Box()->count() ? Qt::Key_Down : Qt::Key_Home);
		QCOMPARE(NewSteps(doc, [&]
		{
			qt_handleKeyEvent(t.List()->windowHandle(), QEvent::KeyPress, is_set ? Qt::Key_F4 : Qt::Key_Return, all ? Qt::ControlModifier : Qt::NoModifier, is_set ? "" : "\r");
			PropertyVal_t name = CellOf(runway, "Name").val;
			name.string_val = "Main";
			QVERIFY(WED_WriteProperty({ runway }, "Name", name));
			QTRY_VERIFY(!editor);
		}), QStringList({ "Change Name", QString("Change %1").arg(prop.c_str()) }));
		qt_handleKeyEvent(t.window.windowHandle(), QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
		QVERIFY(waits);
		QVERIFY(!WED_SameValue(CellOf(thing, prop).val, first));
		QVERIFY(WED_SameValue(CellOf(other, prop).val, all ? CellOf(thing, prop).val : other_first));
	}

	void RunningWEDTests::keepsUnknownValues()								// that the list doesn't have. No property of WED has one now.
	{
		struct Fake : public IPropertyObject {
			int		FindProperty(const char *) const override							{ return 0; }
			int		CountProperties(void) const override								{ return 1; }
			void	GetNthPropertyInfo(int, PropertyInfo_t&) const override				{ }
			void	GetNthPropertyDict(int, PropertyDict_t& dict) const override
			{
				dict[1] = { "One", true };
				dict[2] = { "Two", true };
				dict[3] = { "Three", false };
			}
			void	GetNthPropertyDictItem(int, int, string& item) const override		{ item = "?"; }
			void	GetNthProperty(int, PropertyVal_t&) const override					{ }
			void	SetNthProperty(int, const PropertyVal_t&) override					{ }
			void	DeleteNthProperty(int) override										{ }
		} fake;
		WED_PropertyCell cell;
		cell.index = 0;
		cell.info.prop_kind = cell.val.prop_kind = prop_EnumSet;
		cell.val.set_val = { 1, 3, 77 };
		cell.can_edit = true;
		QWidget parent;
		QWidget * editor = WED_PropertyDelegate::MakeEditor(&parent, &fake, cell, nullptr);
		WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(editor);
		QVERIFY(popup);
		WED_PropertyDelegate::SetEditor(editor, &fake, cell);
		QListWidget * list = qobject_cast<QListWidget *>(popup->Content());
		QVERIFY(list && list->count() == 3);
		QVERIFY(!(list->item(2)->flags() & Qt::ItemIsEnabled) && list->item(2)->checkState() == Qt::Checked);
		PropertyVal_t out;
		QVERIFY(!WED_PropertyDelegate::GetEditor(editor, cell, out));
		list->item(1)->setCheckState(Qt::Checked);
		QVERIFY(WED_PropertyDelegate::GetEditor(editor, cell, out));
		QCOMPARE(out.set_val, set<int>({ 1, 2, 3, 77 }));
		list->item(0)->setCheckState(Qt::Unchecked);
		QVERIFY(WED_PropertyDelegate::GetEditor(editor, cell, out));
		QCOMPARE(out.set_val, set<int>({ 2, 3, 77 }));

		// Room for the scroll bar, if there are more than 20
		struct Many : public Fake {
			void	GetNthPropertyDict(int, PropertyDict_t& dict) const override		{ for (int n = 0; n < 30; ++n) dict[n] = { "A rather long name " + std::to_string(n), true }; }
		} many;
		WED_PopupEditor * tall = dynamic_cast<WED_PopupEditor *>(WED_PropertyDelegate::MakeEditor(&parent, &many, cell, nullptr));
		list = qobject_cast<QListWidget *>(tall->Content());
		parent.show();
		tall->Open();
		QVERIFY(list->isVisible() && list->verticalScrollBar()->isVisible());
		QVERIFY2(list->viewport()->width() >= list->sizeHintForColumn(0), qPrintable(QString("%1 < %2").arg(list->viewport()->width()).arg(list->sizeHintForColumn(0))));
		tall->Close();
	}

	void RunningWEDTests::popupStaysOnTheScreen()
	{
		if (QGuiApplication::platformName() == "wayland") QSKIP("nobody knows where a window is, and the compositor places the popup");
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(300, 300));
		SHOW(t);
		const QRect screen = t.window.screen()->availableGeometry();
		struct { QPoint to; bool below; } places[] = { { screen.topLeft(), true }, { screen.bottomRight() - QPoint(250, 260), false }, { QPoint(screen.right() - 60, screen.top() + 20), true } };
		for (auto& [to, below] : places)
		{
			t.window.move(to);
			QRect popup, cell;
			for (int n = 0; ; ++n)								// again if the system has moved the window only after the popup was placed
			{
				QTest::qWait(100);
				const QPoint was = t.window.mapToGlobal(QPoint());
				QVERIFY(t.Pops([&]
				{
					t.table->setFocus();
					t.table->setCurrentIndex(t.Find("Exclusions"));
					t.table->edit(t.Find("Exclusions"));
				}));
				popup = t.List()->frameGeometry();
				cell = QRect(t.Popup()->mapToGlobal(QPoint()), t.Popup()->size());
				if (t.window.mapToGlobal(QPoint()) == was) break;
				QVERIFY2(n < 20, "the window never stays where it is");
				t.ListKey(Qt::Key_Escape);
				QVERIFY(t.IsClosed());
			}
			QVERIFY2(screen.contains(popup), qPrintable(QString("%1,%2 %3 x %4").arg(popup.x()).arg(popup.y()).arg(popup.width()).arg(popup.height())));
			if (below)	QCOMPARE(popup.top(), cell.bottom() + 1);
			else		QCOMPARE(popup.bottom(), cell.top() - 1);
			QVERIFY(!t.Ticks()->verticalScrollBar()->isVisible());
			t.ListKey(Qt::Key_Escape);
			QVERIFY(t.IsClosed());
		}

		// With room for it neither below the cell nor above it
		t.window.move(screen.center() - QPoint(150, 150));
		QWidget * tall = new QWidget;
		tall->setMinimumSize(100, screen.height() * 3 / 4);
		WED_PopupEditor popup(t.table->viewport(), tall);
		QRect all;
		for (int n = 0; ; ++n)
		{
			QTest::qWait(100);
			const QPoint was = t.window.mapToGlobal(QPoint());
			popup.show();
			popup.Open();
			all = tall->window()->geometry();
			popup.Close();
			if (t.window.mapToGlobal(QPoint()) == was) break;
			QVERIFY2(n < 20, "the window never stays where it is");
		}
		QVERIFY2(screen.contains(all), qPrintable(QString("%1,%2 %3 x %4").arg(all.x()).arg(all.y()).arg(all.width()).arg(all.height())));
	}

	void RunningWEDTests::popupTakesEscape()									// before a shortcut of the window
	{
		Doc doc;
		SETS(doc);
		SelectThings(doc, { "Zone" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		int taken = 0;
		QShortcut escape(QKeySequence(Qt::Key_Escape), &t.window, [&] { ++taken; });
		escape.setContext(Qt::ApplicationShortcut);
		QVERIFY(t.Pops([&] { t.Cell("Exclusions"); }));
		for (QWidget * to : { static_cast<QWidget *>(t.Ticks()), t.List() })
		{
			QKeyEvent e(QEvent::ShortcutOverride, Qt::Key_Escape, Qt::NoModifier);
			e.ignore();
			QCoreApplication::sendEvent(to, &e);
			QVERIFY(e.isAccepted());
		}
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());
		QCOMPARE(taken, 0);
	}

	void RunningWEDTests::popupEditorAlone()									// without a table, as in a tool bar
	{
		QWidget window;
		QHBoxLayout * row = new QHBoxLayout(&window);
		QListWidget * content = new QListWidget;
		content->addItems({ "a", "b" });
		WED_PopupEditor * popup = new WED_PopupEditor(nullptr, content);
		popup->setMinimumSize(100, 30);
		row->addWidget(popup);
		QLineEdit * next = new QLineEdit;
		row->addWidget(next);
		QCOMPARE(popup->Content(), static_cast<QWidget *>(content));
		window.show();
		QTRY_VERIFY2((HasFocus(&window) && QApplication::activeWindow() == &window) || AskForFocus(&window), qPrintable(WhoHasFocus()));
		QStringList ends;
		popup->on_end = [&](bool save) { ends << (save ? "save" : "drop"); };
		auto open = [&]
		{
			KeepPopup keep;
			popup->setFocus();
			popup->Open();
			popup->Open();
			return PopupStays([&] { return content->isVisible() && QApplication::activePopupWidget() == content->window(); });
		};
		const std::pair<int, const char *> keys[] = { { Qt::Key_Return, "save" }, { Qt::Key_Enter, "save" }, { Qt::Key_Tab, "save" }, { Qt::Key_Escape, "drop" }, { Qt::Key_F4, "save" } };
		for (auto& [key, end] : keys)
		{
			ends.clear();
			QVERIFY(open());
			qt_handleKeyEvent(content->window()->windowHandle(), QEvent::KeyPress, Qt::Key(key), Qt::NoModifier);
			QVERIFY(ends.isEmpty() && !content->isVisible());		// from the event loop
			QTest::qWait(50);
			QCOMPARE(ends, QStringList(end));
			if (key == Qt::Key_Tab) QCOMPARE(window.focusWidget(), static_cast<QWidget *>(next));
			qt_handleKeyEvent(window.windowHandle(), QEvent::KeyRelease, Qt::Key(key), Qt::NoModifier);
			QTRY_COMPARE(QGuiApplication::focusWindow(), window.windowHandle());
		}
		for (const char * how : { "close", "hide", "click, close", "click" })
		{
			ends.clear();
			QVERIFY(open());
			if (QString(how).startsWith("click")) PropertyTable::ClickNow(window.windowHandle(), QPoint(1, 1));
			if (QString(how).endsWith("close"))	popup->Close();
			if (how == string("hide"))			popup->hide();
			QVERIFY(!content->isVisible());
			QTest::qWait(50);
			QCOMPARE(ends, how == string("click") ? QStringList("save") : QStringList());
			popup->show();
			QTRY_COMPARE(QGuiApplication::focusWindow(), window.windowHandle());
		}
	}

	// Windows rolls lists out in 150 ms, and a key or a click would go elsewhere in that time. In Qt's plain style of Windows, as on Linux only that has it.
	void RunningWEDTests::listIsThereAtOnce()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27" });
		const bool general = QApplication::isEffectEnabled(Qt::UI_General);
		QApplication::setEffectEnabled(Qt::UI_General, true);
		auto back = qScopeGuard([&] { QApplication::setEffectEnabled(Qt::UI_General, general); });
		QVERIFY(!QApplication::isEffectEnabled(Qt::UI_AnimateCombo));		// only the styles of Windows ask for it
		std::unique_ptr<QStyle> windows(QStyleFactory::create("Windows"));
		QVERIFY(windows);
		PropertyTable t(doc, QSize(600, 600));
		SHOW(t);
		t.table->setCurrentIndex(t.Find("Surface"));
		t.table->setFocus();
		t.table->edit(t.Find("Surface"));
		QVERIFY(t.Box());
		t.Box()->setStyle(windows.get());
		t.Box()->showPopup();
		QVERIFY(t.Box()->view()->isVisible());
		QVERIFY(QTest::qWaitFor([&] { return t.List() != nullptr; }));
		t.ListKey(Qt::Key_Escape);
		QVERIFY(t.IsClosed());

		Library panel(doc);
		QVERIFY(panel.IsThere());
		QStyle * style = panel.packs->style();
		panel.packs->setStyle(windows.get());
		panel.packs->showPopup();
		const bool there = panel.packs->view()->isVisible();
		panel.packs->hidePopup();
		panel.packs->setStyle(style);
		QVERIFY(there);
	}

	void RunningWEDTests::fileCells()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		SelectThings(doc, { "Hill" });
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		const auto interval = qScopeGuard([before = QApplication::doubleClickInterval()] { QApplication::setDoubleClickInterval(before); });
		QApplication::setDoubleClickInterval(100);				// each question below waits until it is over
		QStringList asked;
		QWindow * w = t.window.windowHandle();
		const QModelIndex file = t.Find("Resource");
		QCOMPARE(CellOf(doc.Find("Hill"), "Resource").info.prop_kind, int(prop_FilePath));
		t.table->on_file = [&](const QModelIndex& at, bool all)
		{
			if (at == file) asked << (all ? "all" : "one");
			QVERIFY(!WED_GetCellEditor(t.table));
		};
		const QStringList one("one"), all("all"), none;
		auto asks = [&](std::function<void(void)> what)
		{
			asked.clear();
			what();
			QTest::qWait(QApplication::doubleClickInterval() + 50);
			QTest::mouseMove(w, QPoint(1, 1));
			return asked;
		};
		QCOMPARE(NewSteps(doc, [&]
		{
			QCOMPARE(asks([&] { t.Cell("Resource"); }), one);
			QCOMPARE(asks([&] { t.Cell("Resource", 0, Qt::AltModifier); }), all);
			QCOMPARE(asks([&] { QTest::mouseDClick(w, Qt::LeftButton, Qt::NoModifier, t.At("Resource")); }), one);
			QCOMPARE(asks([&] { t.Key(APL ? Qt::Key_Return : Qt::Key_F2); }), one);
			QCOMPARE(asks([&] { t.Key(Qt::Key_O); }), one);
			QVERIFY(t.Current() == "Resource");
			QCOMPARE(asks([&]										// not within the click
			{
				emit t.table->clicked(file);
				QVERIFY(asked.isEmpty());
			}), one);
			QCOMPARE(asks([&]										// a key that is held asks once
			{
				for (bool repeat : { false, true, true }) qt_handleKeyEvent(w, QEvent::KeyPress, Qt::Key_O, Qt::NoModifier, "o", repeat);
				qt_handleKeyEvent(w, QEvent::KeyRelease, Qt::Key_O, Qt::NoModifier, "o");
			}), one);
			QCOMPARE(asks([&] { t.Compose("^", ""); }), none);		// a letter of an input method, once it is one
			QCOMPARE(asks([&] { t.Compose("", "o"); }), one);
			QCOMPARE(asks([&]										// Tab only comes by
			{
				t.table->setCurrentIndex(file);
				t.table->edit(file);								// as Qt does it if Tab comes from an editor
				QVERIFY(t.table->currentIndex() == file && t.HasFocus());
			}), none);
		}), none);
		QCOMPARE(asks([&]											// what it was asked for is gone
		{
			emit t.table->clicked(file);
			SelectAt(doc, {});
			t.model->Fill();
		}), none);
	}

	// On Wayland each list takes the keyboard from the window and gives it back, both some time later. If the list is closed before that, the table still has the
	// focus afterwards, and not the widget that comes next.
	void RunningWEDTests::listClosesWithoutTheKeyboard()
	{
		ExtraLibrary lib(ROADS_LIBRARY);
		Doc doc;
		CHOICES(doc);
		SelectThings(doc, { "09/27" });
		PropertyTable t(doc, QSize(700, 600));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const auto keyboard = [&](QWindow * to)
		{
			QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(to, Qt::ActiveWindowFocusReason);
		};
		t.table->setFocus();
		t.table->setCurrentIndex(t.Find("Surface"));
		QVERIFY(t.HasFocus());
		keyboard(nullptr);
		qt_handleKeyEvent(w, QEvent::KeyPress, APL ? Qt::Key_Return : Qt::Key_F2, Qt::NoModifier);
		QVERIFY(t.List() && t.Box());
		t.ListKey(Qt::Key_Escape);
		QCoreApplication::sendPostedEvents(t.Box());				// it ends the edit
		QCoreApplication::sendPostedEvents(t.table);
		keyboard(w);
		QCOMPARE(t.window.focusWidget(), t.table);
		QVERIFY(t.IsClosed() && t.HasFocus());
	}

	void RunningWEDTests::tableRenameAsks_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<int>("answer");
		QTest::addColumn<bool>("closes");						// the document, for the table: that is all it hears of it
		for (const char * by : { "Return", "Tab", "click elsewhere", "Return, then focus", "check box" })
			for (int answer : { 0, 1 }) QTest::addRow("%s, %s", by, answer ? "Rename" : "Keep old") << by << answer << false;
		for (const char * by : { "Return", "Tab", "click elsewhere" }) QTest::addRow("%s, closes", by) << by << 1 << true;
	}
	void RunningWEDTests::tableRenameAsks()									// What ends an edit does nothing in the loop of its own question, and nobody asks twice
	{
		QFETCH(QString, by);
		QFETCH(int, answer);
		QFETCH(bool, closes);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "09/27" });
		WED_Thing * runway = doc.Find("09/27");
		PropertyTable t(doc, QSize(400, 500));
		SHOW(t);
		QWindow * w = t.window.windowHandle();
		const QPoint box = t.At("Locked");
		QPointer<QLineEdit> editor;
		bool alive = false, ended = true;
		sWhileAsked = [&]
		{
			QDialog question(&t.window);
			QTimer::singleShot(100, &question, [&]
			{
				if (by == "check box") QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, box);
				ended = WED_EndCellEdit(t.table, true) || WED_EndCellEdit(t.table, false);
				if (closes) t.model->Detach();
				QTimer::singleShot(50, &question, &QDialog::accept);		// what was deleted later is gone by then
			});
			question.exec();
			alive = editor && !editor->isHidden();
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { answer };
		t.Cell("Name");
		t.Type("Main");
		editor = t.Editor();
		QVERIFY(editor);
		QStringList steps;
		if (answer) steps << "Change Name";
		if (by == "check box") steps << "Change Locked";
		QCOMPARE(NewSteps(doc, [&]
		{
			if (by == "Return")					t.Key(Qt::Key_Return);
			else if (by == "Tab")				t.Key(Qt::Key_Tab);
			else if (by == "click elsewhere")	t.Leave();
			else if (by == "check box")			QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, box);
			else								// Qt's delegate still has Return in the queue
			{
				qt_handleKeyEvent(w, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
				t.away->setFocus();
				qt_handleKeyEvent(w, QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, "\r");
			}
			QTRY_VERIFY(!editor);
		}), steps);
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(alive && !ended);
		QCOMPARE(CellOf(runway, "Name").val.string_val, string(answer ? "Main" : "09/27"));
		QCOMPARE(IsSet(runway, "Locked"), by == "check box");
		QCOMPARE(t.model->columnCount(), closes ? 0 : 1);
		if (closes) return;
		sWhileAsked = nullptr;
		SHOW(t);
		WED_EndCellEdit(t.table, false);						// Tab has opened the next one
		QCOMPARE(NewSteps(doc, [&] { t.Cell("Locked"); }), QStringList("Change Locked"));		// the view isn't stuck
	}

	void RunningWEDTests::editEndsInOtherWrite_data()
	{
		QTest::addColumn<bool>("in_tree");
		QTest::addColumn<QString>("when");
		for (bool in_tree : { false, true })
			for (const char * when : { "before a message", "after a message", "no message", "deleted" }) QTest::addRow("%s, %s", in_tree ? "tree" : "table", when) << in_tree << when;
	}
	void RunningWEDTests::editEndsInOtherWrite()								// The value can't be written while something else asks. It is afterwards, and before the view is filled again.
	{
		QFETCH(bool, in_tree);
		QFETCH(QString, when);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		SelectThings(doc, { "Hangar" });
		Hierarchy tree(doc);
		PropertyTable t(doc, QSize(400, 500));
		int group_id = 0;
		QPointer<QWidget> editor;
		bool open = false;
		auto message = [&]										// both views have to be filled again
		{
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());
			WED_GetSelect(doc.d)->Insert(group);
			group_id = group->GetID();
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			WED_AfterWriting([&] { t.model->Fill(); });
		};
		sWhileAsked = [&]
		{
			if (when == "after a message") message();
			if (in_tree)	tree.dock->findChild<QLineEdit *>()->setFocus();		// that of the search
			else			t.away->setFocus();
			if (when == "deleted")
			{
				WED_GetSelect(doc.d)->Clear();
				set<WED_Thing *> gone = { doc.Find("Hangar") };
				WED_RecursiveDelete(gone);
			}
			if (when == "before a message" || when == "deleted") message();
			open = editor && !editor->isHidden() && (doc.Find("Hangar") || when == "deleted");
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		const PropertyVal_t name = ValueFor(doc.Find("09/27"), "Name", QString("Main"));
		if (in_tree)
		{
			tree.Edit("Hangar");
			doc.Type("Shed");
			editor = tree.Editor();
		}
		else
		{
			SHOW(t);
			t.Cell("Name");
			t.Type("Shed");
			editor = t.Editor();
		}
		QVERIFY(editor && editor->hasFocus());
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WED_WriteProperty({ doc.Find("09/27") }, "Name", name)); }), when == "deleted" ? QStringList("Change Name") : QStringList({ "Change Name", "Change Name" }));
		QVERIFY(open && doc.Find("Main"));
		QVERIFY(!doc.Find("Shed") == (when == "deleted") && !doc.Find("Hangar"));		// what is gone can't get a name
		QTRY_VERIFY(!editor);
		QCOMPARE(tree.model->HasRow(group_id), when != "no message");
		QCOMPARE(t.model->columnCount(), when == "no message" || when == "deleted" ? 1 : 2);
		QVERIFY(!WED_IsWriting() && !doc.d->GetUndoMgr()->IsCommandOpen());
		if (when == "deleted") return;
		doc.w->HandleCommand(gui_Undo);							// two steps, and that of the question is the first
		QVERIFY(doc.Find("Hangar") && !doc.Find("Shed") && doc.Find("Main"));
	}

	void RunningWEDTests::treeDetachedInQuestion()							// as when its document closes: the editor is still in use
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		tree.Edit("09/27");
		doc.Type("Main");
		QPointer<QLineEdit> editor(tree.Editor());
		bool alive = false;
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, &loop, [&] { tree.model->Detach(); });		// in the loop, so that what it deletes later is gone at its end
			QTimer::singleShot(50, &loop, &QEventLoop::quit);
			loop.exec();
			alive = editor;
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		sAnswers = { 1 };
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(!editor);
		QVERIFY(alive && doc.Find("Main") && !tree.model->rowCount());
	}

	void RunningWEDTests::bigSelection()										// 10000 objects of four classes, all selected
	{
		const int count = 10000;
		double bounds[4] = { -180, -90, 180, 90 };
		gPackageMgr->Rescan();
		const string package = NewPackage();
		gPackageMgr->Rescan();
		WED_Document doc(package, bounds);				// without a window: that has the hierarchy and a table of its own, which are not what is timed here
		WED_Archive * archive = doc.GetArchive();
		WED_Thing * world = WED_GetWorld(&doc);
		world->StartCommand("Make");
		for (int n = 0; n < count; ++n)
		{
			WED_Thing * t;
			if (n % 4 == 0)			t = WED_ObjPlacement::CreateTyped(archive);
			else if (n % 4 == 1)	t = WED_RampPosition::CreateTyped(archive);
			else if (n % 4 == 2)	t = WED_AirportSign::CreateTyped(archive);
			else					t = WED_TowerViewpoint::CreateTyped(archive);
			t->SetName("Object " + to_string(n));
			t->SetParent(world, n);
			WED_GetSelect(&doc)->Insert(t);
		}
		world->CommitCommand();

		QWidget view;
		std::optional<WED_PropertyModel> model;
		// glibc gives the end of the heap back to the system when it is free, and to get it again costs a fifth of the measure. So a block stays above it.
		std::unique_ptr<char[]> above;
		auto measure = [&]
		{
			QElapsedTimer clock;
			clock.start();
			QStandardItemModel plain;
			for (int row = 0; row < 2; ++row)
			{
				QList<QStandardItem *> items;
				for (int n = 0; n < count; ++n) items << new QStandardItem("Object " + QString::number(n));
				plain.appendRow(items);
			}
			const double ms = clock.nsecsElapsed() / 1e6;
			if (!above) above.reset(new char[100000]);
			return ms;
		};
		for (int n = 0; n < 5; ++n) measure();
		Timing timing(measure, "10000 objects");
		double heading = 0;
		for (int round = 0; timing.Again(round); ++round)
		{
			model.emplace(archive, &doc, &view);
			timing.Time("Fill", 1, [&] { model->Fill(); });
			QCOMPARE(model->columnCount(), count);
			bool changed = true;
			timing.Time("WouldChange, without a change", 1, [&] { changed = model->WouldChange(); });
			QVERIFY(!changed);
			const QModelIndex at = model->Find(model->GetID(0), "heading");
			// 1.7 was the ratio to a measure that also had to get its memory from the system. With the block above it's 1.8 to 2.1.
			timing.Time("one heading for all", 2, [&] { changed = model->setData(at, QString::number(++heading), WED_PropertyModel::AllRole); });
			QVERIFY(changed);
			QCOMPARE(CellOf(model->GetThing(model->index(0, count - 2)), "heading").val.double_val, heading);
		}
		QVERIFY2(timing.Slow().isEmpty(), qPrintable(timing.Slow().join(", ")));
	}

	void RunningWEDTests::hiddenPropertyInTheTable()							// "all" leaves out what has the property, but hides it now
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kPhoto), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").replace("\"photo\"", "\"draped\", \"draped_orthophoto.decal\": \"lib/test/old.dcl\"").constData()), string());
		SelectThings(doc, { "photo", "draped" });
		QWidget view;
		WED_PropertyModel model(doc.d->GetArchive(), doc.d, &view);
		model.Fill();
		QVERIFY(model.setData(model.Find(doc.Find("photo")->GetID(), "Decal"), "lib/test/grass.dcl", WED_PropertyModel::AllRole));
		QVERIFY(IsStored(doc.Find("photo"), "draped_orthophoto.decal", "\"lib/test/grass.dcl\""));
		QVERIFY(IsStored(doc.Find("draped"), "draped_orthophoto.decal", "\"lib/test/old.dcl\""));		// it hides its own
	}

	void RunningWEDTests::propertyTexts()
	{
		Doc doc = NewDoc();
		FILL(doc);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
		apt->StartCommand("Keys");
		apt->AddMetaDataKey("city", "Leiden");
		apt->AddMetaDataKey("from_the_future", "1");
		apt->SetAirportType(-1);								// as after reading a kind that a newer WED knows
		apt->CommitCommand();

		WED_PropertyCell cell;
		cell.info.prop_kind = cell.val.prop_kind = prop_Double;
		cell.info.digits = 5;
		cell.info.decimals = 2;
		cell.val.double_val = 5.0;
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00"));
		cell.info.units = "m";
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00 m"));
		QCOMPARE(WED_PropertyText(apt, cell, false), string("5.00"));
		cell.info.units = "(8.3k) and what comes after it";		// 6 characters have no zero end
		QCOMPARE(WED_PropertyText(apt, cell, true), string("5.00 (8.3k)"));
		cell.val.double_val = -1e300;
		QCOMPARE(WED_PropertyText(apt, cell, false).size(), size_t(1 + 301 + 3));

		vector<string> names = WED_PropertyNames({ apt });
		QCOMPARE(names[0], string("Name"));
		QCOMPARE(std::count(names.begin(), names.end(), "City|Locality"), 1);
		QCOMPARE(std::count(names.begin(), names.end(), ""), 0);
		QVERIFY(!WED_ReadProperty(apt, "", cell));
		QVERIFY(!WED_ReadProperty(apt, "from_the_future", cell));
		QCOMPARE(CellOf(apt, "City|Locality").val.prop_kind, int(prop_String));
		QCOMPARE(WED_PropertyText(apt, CellOf(apt, "Type"), true), string());
		QVERIFY(WED_PropertyNames({}).empty());
		names = WED_PropertyNames({ doc.Find("Tower"), doc.Find("09/27"), doc.Find("Tower") });		// first those of the tower
		const vector<string> tower = WED_PropertyNames({ doc.Find("Tower") });
		QVERIFY(names.size() > tower.size() && std::equal(tower.begin(), tower.end(), names.begin()));
		QCOMPARE(set<string>(names.begin(), names.end()).size(), names.size());

		WED_Thing * line = doc.Find("Line");
		QCOMPARE(CellOf(line, "= Airport Line").val.set_val, set<int>({ -1 }));
		QCOMPARE(WED_PropertyText(line, CellOf(line, "= Airport Line"), true), string());
		QCOMPARE(WED_PropertyText(doc.Find("Taxi"), CellOf(doc.Find("Taxi"), "Line Attributes"), true), string("None"));
		QCOMPARE(CellOf(doc.Find("Marked"), "Line Attributes").val.set_val, set<int>({ 0, line_SolidYellow }));		// not all of its sides have one
		QCOMPARE(WED_PropertyText(doc.Find("Marked"), CellOf(doc.Find("Marked"), "Line Attributes"), true), string("Solid Yellow"));

		PropertyDict_t choices;
		WED_PropertyChoices(line, CellOf(line, "= Airport Line"), choices);
		QCOMPARE(choices[0].first, string("None"));
		WED_PropertyChoices(doc.Find("Zone"), CellOf(doc.Find("Zone"), "Exclusions"), choices);
		QVERIFY(!choices.empty() && !choices.count(0));
		WED_PropertyChoices(line, CellOf(line, "Name"), choices);
		QVERIFY(choices.empty());
	}

	void RunningWEDTests::deletesTheRightKey()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([
			{"class": "WED_Airport", "props": {"hierarchy.name": "First"}, "extra": {"meta_data": {"city": "Leiden", "country": "NLD", "state": "ZH"}}},
			{"class": "WED_Airport", "props": {"hierarchy.name": "Second"}, "extra": {"meta_data": {"a_new_key": "1", "country": "BEL", "region_code": "EB"}}}])"), string());
		SelectThings(doc, { "First", "Second" });
		WED_Airport * first = dynamic_cast<WED_Airport *>(doc.Find("First")), * second = dynamic_cast<WED_Airport *>(doc.Find("Second"));
		const QByteArray before = JsonOf(first);
		QCOMPARE(NewSteps(doc, [&] { WED_DeleteProperty(second, "Country"); }), QStringList("Delete Meta Data Key"));
		QCOMPARE(JsonOf(first), before);
		QCOMPARE(second->CountMetaDataKeys(), 2);
		QVERIFY(second->ContainsMetaDataKey("a_new_key") && second->ContainsMetaDataKey("region_code"));
		QCOMPARE(NewSteps(doc, [&]
		{
			WED_DeleteProperty(second, "Country");				// gone already
			WED_DeleteProperty(second, "Name");					// not a key
		}), QStringList());
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(second->GetMetaDataValue("country"), string("BEL"));
	}

	void RunningWEDTests::renameAsks_data()
	{
		QTest::addColumn<QString>("by");
		QTest::addColumn<bool>("real");
		QTest::addColumn<bool>("table");						// in the properties, not in the tree
		// "Return, then": both events wait in the queue, as while WED is busy. Qt's delegate also only queues what Return does.
		for (const char * by : { "Return", "Tab", "tab of the library", "command", "strip", "library strip", "close box", "Return, then Ctrl+S" })
		{
			for (bool table : { false, true })
			{
				QTest::addRow("%s%s", table ? "table, " : "", by) << by << false << table;
				QTest::addRow("%s%s, real box", table ? "table, " : "", by) << by << true << table;
			}
		}
		// What becomes of a press only shows with a real box. On Linux Qt gets the release while that is open and drops it, on other systems it never hears of it.
		for (const char * by : { "map", "row", "map, no release", "row, no release", "lock", "lock, no release", "lock, Ctrl", "lock, then Ctrl", "Return, then map" }) QTest::addRow("%s, real box", by) << by << true << false;
		for (const char * by : { "map", "row", "map, no release", "row, no release", "Return, then map" }) QTest::addRow("table, %s, real box", by) << by << true << true;
	}
	void RunningWEDTests::renameAsks()										// The tree has to be filled again, and something ends the edit, in the event loop of the question
	{
		QFETCH(QString, by);
		QFETCH(bool, real);
		QFETCH(bool, table);
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), RunwayInUse().c_str()), string());
		Hierarchy tree(doc);
		doc.d->Save();
		optional<Properties> p;
		if (table)
		{
			p.emplace(doc);
			if (by.startsWith("tab "))							// that covers it
			{
				CoverWithLibrary(*p);
				ToFront(p->dock);
			}
			EditName(doc, "09/27");
		}
		else
		{
			if (by.contains("library")) tree.CoverLibrary();
			tree.Edit("09/27");
		}
		doc.Type("Main");
		QPointer<QLineEdit> editor(table ? p->Field() : tree.Editor());
		const QPointer<QDockWidget> dock(table ? p->dock.data() : tree.dock);
		QVERIFY(editor);
		if (by.contains("Ctrl") && by.startsWith("lock"))
		{
			WED_GetWorld(doc.d)->StartOperation("Select");
			WED_GetSelect(doc.d)->Clear();
			for (const char * name : { "Taxi", "Hangar" }) WED_GetSelect(doc.d)->Insert(doc.Find(name));
			WED_GetWorld(doc.d)->CommitOperation();
			QVERIFY(tree.Editor() == editor && tree.Marked().size() == 2);
		}
		int asked = 0;
		bool alive = false;
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint at = by.startsWith("row") ? tree.At("Tower") : by.startsWith("lock") ? tree.At("Tower", 1) : doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		bool seen = false;
		auto meanwhile = [&]
		{
			++asked;
			seen = !dock->visibleRegion().isEmpty();
			if (by == "map" || by == "row" || by == "lock" || by == "lock, Ctrl") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (by == "lock, then Ctrl") QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::ControlModifier, at);
			WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());		// a part of the open command
			group->SetName("Meanwhile");
			group->SetParent(WED_GetWorld(doc.d), WED_GetWorld(doc.d)->CountChildren());	// below the others, which stay under the mouse
			if (table) WED_GetSelect(doc.d)->Select(doc.Find("Hangar"));
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);
			ImplOf(doc.w)->owner->PanelButton();
			doc.d->BroadcastMessage(msg_DocWillClose, 0);
		};
		sWhileAsked = [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, &loop, meanwhile);
			QTimer::singleShot(100, &loop, &QEventLoop::quit);
			loop.exec();
			alive = editor;
		};
		sAnswers = { 1 };
		sSaveAnswers = { close_Cancel };
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QMessageBox * box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			// A user answers a box that has the keyboard. If it closes before that, the document keeps the focus for Qt and loses it only afterwards, for a moment:
			// that ends the edit which Tab has just opened.
			if (QGuiApplication::platformName() == "wayland" && !HasFocus(box)) return;
			watch.stop();
			if (box->text().contains("illegal"))
			{
				meanwhile();
				QTest::qWait(50);
				alive = editor;
				box->defaultButton()->click();
				watch.start();
			}
			else box->escapeButton()->click();				// "Save changes ..."
		});
		connect(&watch, &QTimer::timeout, WakeLoops);		// the Mac's own box waits for an event
		auto hooks = qScopeGuard([had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs)]
		{
			gPlatformModalHooks = &kHooks;
			sWhileAsked = nullptr;
			QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had);
		});
		if (real)
		{
			// On the Mac no timer of Qt runs in AppKit's own box if it opens inside of a call of processEvents, and QTest makes such calls.
			// WED's loops are those of QEventLoop::exec, where they do run.
			if (APL) QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
			watch.start(50);
			gPlatformModalHooks = nullptr;
		}
		const QStringList made = NewSteps(doc, [&]
		{
			if (by == "Return")				doc.Key(Qt::Key_Return);
			if (by == "Tab")				doc.Key(Qt::Key_Tab);
			if (by.startsWith("Return, then"))
			{
				using Later = QWindowSystemInterface::AsynchronousDelivery;
				// There Qt asks for shortcuts before it queues a key, so they are none in the queue. So on the Mac this row is about a save right after
				// the question, not about a key that waits during it.
				if (APL && by.endsWith("Ctrl+S"))
					QMetaObject::invokeMethod(qApp, [win = doc.Window()]
					{
						qt_handleKeyEvent(win, QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
						QWindowSystemInterface::handleShortcutEvent(win, 0, Qt::Key_S, Qt::ControlModifier, 0, 0, 0, "\x13");
					}, Qt::QueuedConnection);
				else
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r");
				if (by.endsWith("map"))
					QWindowSystemInterface::handleMouseEvent<Later>(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
				else if (!APL)
				{
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier, "\x13");
					QWindowSystemInterface::handleKeyEvent<Later>(doc.Window(), QEvent::KeyRelease, Qt::Key_S, Qt::ControlModifier);
				}
				QTRY_COMPARE(asked, 1);
				QTRY_VERIFY(!editor);
			}
			else if (by.startsWith("map") || by.startsWith("row") || by.startsWith("lock"))
			{
				QTest::mousePress(doc.Window(), Qt::LeftButton, by == "lock, Ctrl" ? Qt::ControlModifier : Qt::NoModifier, at);
				for (int n = 1; n < 10; ++n)					// not QTest::mouseMove, which may think that the button is down
				{
					const QPoint p = at - QPoint(0, 4 * n);
					QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(doc.Window(), p, doc.Window()->mapToGlobal(p), Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
				}
			}
			if (by == "tab of the library")	ClickTab(ImplOf(doc.w)->findChild<QDockWidget *>("library"));
			if (by == "command")			doc.w->DispatchHandleCommand(wed_RestorePanes);
			if (by == "strip")				{ QToolButton * b = StripButtonOf(dock); Library::Click(b, b->rect().center()); }
			if (by == "library strip")		{ QToolButton * b = StripButtonOf(ImplOf(doc.w)->findChild<QDockWidget *>("library")); Library::Click(b, b->rect().center()); }
			if (by == "close box")			CloseBox(doc.w);
			QTest::qWait(100);
		});
		gPlatformModalHooks = &kHooks;
		QCOMPARE(asked, 1);
		QVERIFY(alive);
		if (by.contains("strip")) QVERIFY(seen);				// not while Qt hides it
		QCOMPARE(made.value(0), QString("Change Name"));
		QCOMPARE(made.count("Change Name"), 1);
		QVERIFY(doc.Find("Main") && !doc.Find("09/27"));
		QTRY_VERIFY(!editor);
		QVERIFY(tree.model->HasRow(doc.Find("Meanwhile")->GetID()));		// filled after it
		if (table)												// it shows what is selected now, and nothing else got the name
		{
			ToFront(dock);
			if (dock->isHidden()) Library::Click(StripButtonOf(dock), StripButtonOf(dock)->rect().center());
			QTRY_VERIFY(p->IsRight());
			QVERIFY(!p->Field() && doc.Find("Hangar"));
			if (!by.startsWith("row") && !by.contains("map")) QCOMPARE(Selected(doc), string("Hangar"));
			if (by == "Return" || by == "Tab") QTRY_COMPARE(QApplication::focusWidget(), p->table);
		}
		else QCOMPARE(tree.Editor() != nullptr, by == "Tab");
		if (by == "Tab" && !table)
		{
			if (APL || QGuiApplication::platformName() == "wayland") QTRY_VERIFY(tree.Editor() && tree.Editor()->hasFocus());	// once the window is active again
			else QVERIFY(tree.Editor() && tree.Editor()->hasFocus());
		}
		QVERIFY(!XWin::IsBusy());
		if (by.startsWith("row")) QCOMPARE(Selected(doc), string("Tower"));		// the document knows it too
		if (by.startsWith("row")) QVERIFY(tree.IsOnly("Tower"));
		if (by.startsWith("lock"))								// With Ctrl all that is selected gets it. That counts as at the release, but this one is lost, so as at the press.
		{
			QCOMPARE(made.count("Change Locked"), 1);
			for (const char * name : { "Tower", "Taxi", "Hangar" }) QCOMPARE(IsSet(doc.Find(name), "Locked"), (by == "lock, Ctrl") == (string(name) != "Tower"));
		}
		if (by.endsWith("Ctrl+S")) QVERIFY(!doc.d->IsDirty());
		if (by.contains("map")) QTRY_VERIFY(ImplOf(doc.w)->content->hasFocus());	// that is where the user is now
		if (by == "strip" && !table) Library::Click(StripButtonOf(tree.dock), StripButtonOf(tree.dock)->rect().center());		// opens it again
		ToFront(tree.dock);
		Front(doc);
		QTRY_VERIFY(tree.list->isVisible());
		if (table)	EditName(doc, "Hangar");					// the view isn't stuck
		else		tree.Edit("Hangar");
		QVERIFY(table ? p->Field() : tree.Editor());
		doc.Type("Shed");
		doc.Key(Qt::Key_Return);
		QVERIFY(doc.Find("Shed"));
	}

	void RunningWEDTests::propertyPanelRefills()
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "Hangar" });
		PropertyPanel p(doc);
		PANEL(p);
		QCOMPARE(p.model->columnCount(), 1);
		QTest::qWait(50);										// it has been shown
		p.resets = 0;
		auto filled = [&](int columns, int resets)
		{
			if (!QTest::qWaitFor([&] { return p.IsRight(); })) return false;
			QTest::qWait(30);
			return p.model->columnCount() == columns && std::exchange(p.resets, 0) == resets;
		};
		QCOMPARE(NewSteps(doc, [&] { SelectThings(doc, { "Hangar", "09/27", "Tower" }); QCOMPARE(p.resets, 0); }), QStringList("Select"));	// not in the message
		QVERIFY(filled(3, 1));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(filled(1, 1));
		doc.w->HandleCommand(gui_Redo);
		QVERIFY(filled(3, 1));
		SelectAt(doc, { });
		QVERIFY(filled(0, 1));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(filled(3, 1));
		doc.w->HandleCommand(gui_Clear);
		QVERIFY(filled(0, 1));
		doc.w->HandleCommand(gui_Undo);
		QVERIFY(filled(3, 1));

		// Values only: no reset. The header has a name too.
		auto header = [&] { return p.table->horizontalHeader()->grab().toImage(); };
		const QImage before = header();
		QCOMPARE(NewSteps(doc, [&] { WED_WriteProperty({ doc.Find("Hangar") }, "Name", ValueFor(doc.Find("Hangar"), "Name", QString("Shed"))); }), QStringList("Change Name"));
		QVERIFY(filled(3, 0));
		Paints paints;
		p.table->horizontalHeader()->viewport()->installEventFilter(&paints);
		QVERIFY(header() != before);
		doc.w->HandleCommand(gui_Undo);
		paints.count = 0;
		QTRY_VERIFY(paints.count);
		QVERIFY(filled(3, 0));

		// Another selection, and at once a gesture. What it selects for a moment isn't shown, and when it is given up the other one is.
		WED_Archive * archive = doc.d->GetArchive();
		for (bool empty : { false, true })						// or it ends without a change: that is no step, but the refill has to come
		{
			SelectThings(doc, { "Hangar", "Tower" });
			archive->StartCommand("Gesture");
			if (!empty) WED_GetSelect(doc.d)->Select(doc.Find("Tower"));
			QTest::qWait(50);
			QCOMPARE(p.resets, 0);
			QVERIFY(IsCommandOpen());
			if (empty)	QCOMPARE(NewSteps(doc, [&] { archive->CommitCommand(); }), QStringList());
			else		archive->AbortCommand();
			QVERIFY(filled(2, 1));
			doc.w->HandleCommand(gui_Undo);
			QVERIFY(filled(3, 1));
		}

		// Closed, it waits
		p.dock->close();
		for (const char * name : { "Tower", "04/22", "09/27" }) { SelectThings(doc, { name }); QTest::qWait(20); }
		QCOMPARE(p.resets, 0);
		QCOMPARE(p.model->columnCount(), 3);
		p.dock->show();
		QVERIFY(filled(1, 1));
		QVERIFY(!IsCommandOpen());
	}

	void RunningWEDTests::propertyPanelKeepsWhatIsTyped_data()
	{
		QTest::addColumn<QStringList>("now");					// what is selected then
		QTest::addColumn<string>("current");
		QTest::newRow("same kind") << QStringList("04/22") << string("04/22: Width");
		QTest::newRow("one more") << QStringList({ "04/22", "09/27" }) << string("09/27: Width");
		QTest::newRow("other kind") << QStringList("Tower") << string();
		QTest::newRow("nothing") << QStringList() << string();
	}
	void RunningWEDTests::propertyPanelKeepsWhatIsTyped()						// for the object that it was typed for, if another one is selected then
	{
		QFETCH(QStringList, now);
		QFETCH(string, current);
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		const double other = StoredIn(doc.Find("04/22"), "line.width").asDouble();
		QVERIFY(!p.panel->HasTypedValue());
		p.Click("09/27", "Width");
		QVERIFY(p.Field() && !p.panel->HasTypedValue());
		QVERIFY(p.Type("09/27", "Width", "45.000") && !p.panel->HasTypedValue());		// the same number
		QVERIFY(p.Type("09/27", "Width", "33"));
		QTRY_VERIFY(p.Field()->hasFocus());
		QVERIFY(p.panel->HasTypedValue());
		QCOMPARE(NewSteps(doc, [&] { SelectThings(doc, now); QVERIFY(p.Field()); QTRY_VERIFY(p.IsRight()); }), QStringList({ "Select", "Change Width" }));
		QCOMPARE(StoredIn(doc.Find("09/27"), "line.width").asDouble(), 33.0);
		QCOMPARE(StoredIn(doc.Find("04/22"), "line.width").asDouble(), other);
		QVERIFY(!p.Field() && !p.panel->HasTypedValue());
		QCOMPARE(p.Current(), current);
		QCOMPARE(QApplication::focusWidget(), p.table);
	}

	void RunningWEDTests::propertyPanelEndEdit()
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		auto width = [&] { return StoredIn(doc.Find("09/27"), "line.width").asDouble(); };
		QVERIFY(p.Type("09/27", "Width", "33"));
		QCOMPARE(NewSteps(doc, [&] { p.panel->EndEdit(true); QCOMPARE(width(), 33.0); }), QStringList("Change Width"));
		QVERIFY(!p.Field());
		QVERIFY(p.Type("09/27", "Width", "20"));
		QCOMPARE(NewSteps(doc, [&] { p.panel->EndEdit(false); }), QStringList());
		QCOMPARE(width(), 33.0);
		QCOMPARE(NewSteps(doc, [&] { p.panel->EndEdit(true); p.panel->EndEdit(false); }), QStringList());

		// As the window does it at Undo: redo is still there
		QVERIFY(p.Type("09/27", "Width", "20"));
		p.panel->EndEdit(false);
		doc.w->HandleCommand(gui_Undo);
		QTest::qWait(50);
		QVERIFY(doc.d->GetUndoMgr()->HasRedo());
		QCOMPARE(width(), 45.0);

		// The object is deleted under the editor
		QVERIFY(p.Type("09/27", "Width", "20"));
		QCOMPARE(NewSteps(doc, [&] { doc.w->HandleCommand(gui_Clear); QTRY_VERIFY(p.IsRight()); }).size(), 1);
		QVERIFY(!p.Field() && !p.model->columnCount() && !p.panel->HasTypedValue());

		// And the panel goes with an open editor
		doc.w->HandleCommand(gui_Undo);
		QTRY_VERIFY(p.IsRight());
		QVERIFY(p.Type("09/27", "Width", "20"));
		QCOMPARE(NewSteps(doc, [&] { delete std::exchange(p.panel, nullptr); QTest::qWait(50); }), QStringList());
		QVERIFY(p.dock && !p.model->columnCount());
		p.Mode(tab_Texture);
		QVERIFY(p.commands.all.empty());
	}

	void RunningWEDTests::propertyPanelStaysInPlace()							// with another object of the same kind: the rows in view, and the current one
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		ImplOf(p.window)->resize(800, 300);
		QScrollBar * bar = p.table->verticalScrollBar();
		QTRY_VERIFY(bar->maximum() > 5);
		p.table->setCurrentIndex(p.Find("09/27", "Width"));
		bar->setValue(5);
		SelectThings(doc, { "04/22" });
		QTRY_VERIFY(p.IsRight());
		QTest::qWait(50);
		QCOMPARE(p.Current(), string("04/22: Width"));
		QCOMPARE(bar->value(), 5);
	}

	void RunningWEDTests::propertyPanelModes()
	{
		const QStringList short_names = { "Selection", "Pavement", "Taxi", "Lights", "3D", "Exclusion", "Texture" },
			full_names = { "Selection", "Pavement", "Taxi Routes", "Lights and Markings", "3D Objects", "Exclusions and Boundaries", "Texture" };
		const vector<int> commands = { wed_MapSelection, wed_MapPavement, wed_MapATC, wed_MapLights, wed_Map3D, wed_MapExclusions, wed_MapTexture };
		TextureWindow t([this] { return NewDoc(); });			// only for its library. It isn't shown
		RUNWAYS(t.doc);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());
		SelectThings(t.doc, { "09/27" });
		PropertyPanel p(t.doc, 640);
		PANEL(p);
		QCOMPARE(p.mode->count(), int(tab_Count));
		auto shows_texture = [&]								// 0, 1, or -1 if it is half and half
		{
			const QPoint middle = p.table->mapTo(p.dock->widget(), p.table->rect().center());
			const bool texture = p.texture->isVisible();
			QWidget * front = p.dock->widget()->childAt(middle);
			if (texture == p.table->isVisible() || (front == p.texture || p.texture->isAncestorOf(front)) != texture) return -1;
			return int(texture);
		};
		QCOMPARE(shows_texture(), 0);
		for (int n = tab_Count - 1; n >= 0; --n)
		{
			QCOMPARE(p.mode->tabText(n), short_names[n]);
			QCOMPARE(p.mode->tabToolTip(n), full_names[n]);
			p.commands.all.clear();
			p.Mode(n);
			QCOMPARE(p.commands.all, vector<int>(1, commands[n]));
			QCOMPARE(p.mode->currentIndex(), n);
			p.dock->setFocus();								// as a click on its title does
			QVERIFY(QApplication::focusWidget() == (n == tab_Texture ? p.texture->focusProxy() : p.table));
			QCOMPARE(shows_texture(), int(n == tab_Texture));
		}

		// The map doesn't take it
		p.Mode(tab_ATC);
		for (int* refuses : { &p.commands.can, &p.commands.takes })
		{
			*refuses = 0;
			p.Mode(tab_Texture);
			QCOMPARE(p.mode->currentIndex(), int(tab_ATC));
			QCOMPARE(shows_texture(), 0);
			*refuses = 1;
		}
		p.commands.on_command = [&](int) { p.panel->ShowMode(tab_Lights); };		// or goes to another one
		p.Mode(tab_Texture);
		QCOMPARE(p.mode->currentIndex(), int(tab_Lights));
		p.commands.on_command = nullptr;

		p.commands.all.clear();
		for (int n : { tab_Texture, tab_Texture, tab_3D, tab_Selection })
		{
			p.panel->ShowMode(n);
			QCOMPARE(p.mode->currentIndex(), n);
			QCOMPARE(shows_texture(), int(n == tab_Texture));
		}
		QVERIFY(p.commands.all.empty());

		// A value that is typed is saved before the command. A click takes the focus, but the wheel over the tabs doesn't
		double width = 30;
		p.commands.on_command = [&](int) { QCOMPARE(StoredIn(t.doc.Find("09/27"), "line.width").asDouble(), width); };
		for (bool click : { true, false })
		{
			width += 3;
			QVERIFY(p.Type("09/27", "Width", QByteArray::number(width).constData()));
			QCOMPARE(NewSteps(t.doc, [&]
			{
				if (click)		p.Mode(tab_Pavement);
				else if (APL)	p.mode->setCurrentIndex(tab_ATC);		// its style has no wheel over tabs
				else
				{
					const QPointingDevice mouse("mouse", 1, QInputDevice::DeviceType::Mouse, QPointingDevice::PointerType::Generic, QInputDevice::Capability::Scroll, 1, 3);		// with a touchpad they scroll instead
					const QPointF at = p.mode->tabRect(tab_Pavement).center();
					QWheelEvent wheel(at, p.mode->mapToGlobal(at), QPoint(), QPoint(0, -QWheelEvent::DefaultDeltasPerStep), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false, Qt::MouseEventNotSynthesized, &mouse);
					QApplication::sendEvent(p.mode, &wheel);
				}
			}), QStringList("Change Width"));
			QCOMPARE(p.mode->currentIndex(), int(click ? tab_Pavement : tab_ATC));
		}
		p.commands.on_command = nullptr;
		QVERIFY(!p.Field());
		QCOMPARE(QApplication::focusWidget(), p.table);

		// The map changes the mode by itself
		QVERIFY(p.Type("09/27", "Width", "50"));
		QCOMPARE(NewSteps(t.doc, [&] { p.panel->ShowMode(tab_Texture); }), QStringList("Change Width"));
		QCOMPARE(StoredIn(t.doc.Find("09/27"), "line.width").asDouble(), 50.0);
		QVERIFY(!p.Field());
		p.panel->ShowMode(tab_Selection);
		p.Mode(tab_Texture);
		QVERIFY(QApplication::focusWidget() == p.texture || p.texture->isAncestorOf(QApplication::focusWidget()));
		p.Mode(tab_Selection);
		QCOMPARE(QApplication::focusWidget(), p.table);

		// Tab goes to the one that shows only
		for (int n : { tab_Selection, tab_Texture })
		{
			p.panel->ShowMode(n);
			const QWidget * shown = p.table, * hidden = p.texture;
			if (n == tab_Texture) std::swap(shown, hidden);
			bool had = false;
			p.mode->setFocus();
			QTest::keyClick(p.mode, Qt::Key_Tab);					// the first one behind the tabs: the table, or a tool
			if (!APL) QVERIFY(QApplication::focusWidget() == shown || shown->isAncestorOf(QApplication::focusWidget()));
			for (int k = 0; k < 16; ++k)
			{
				if (k % 8 == 0) p.mode->setFocus();				// once forwards, once back
				QTest::keyClick(QApplication::focusWidget(), k < 8 ? Qt::Key_Tab : Qt::Key_Backtab);
				const QWidget * now = QApplication::focusWidget();
				QVERIFY(now && now != hidden && !hidden->isAncestorOf(now));
				had |= now == shown || shown->isAncestorOf(now);
			}
			if (!APL) QVERIFY(had);								// on the Mac, Tab goes to texts and lists only, unless its settings say otherwise
		}
	}

	void RunningWEDTests::propertyPanelHidesTexture()							// in the other modes the texture editor draws nothing at a change
	{
		TextureWindow t([this] { return NewDoc(); });			// only for its library
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());
		SelectThings(t.doc, { "photo" });
		PropertyPanel p(t.doc);
		PANEL(p);
		QOpenGLWidget * canvas = p.texture->findChild<QOpenGLWidget *>();
		for (bool was_seen : { false, true })
		{
			if (was_seen) p.Mode(tab_Texture);
			p.Mode(tab_ATC);
			QTest::qWait(100);
			Paints paints, table;
			canvas->installEventFilter(&paints);
			p.table->viewport()->installEventFilter(&table);
			for (int n = 0; n < 10; ++n)
			{
				WED_WriteProperty({ t.doc.Find("photo") }, "Texture Heading", ValueFor(t.doc.Find("photo"), "Texture Heading", 10.0 + n + 20 * was_seen));
				QTest::qWait(20);
			}
			QVERIFY(table.count);
			QCOMPARE(paints.count, 0);
		}
	}

	void RunningWEDTests::propertyPanelStartsInAMode_data()
	{
		QTest::addColumn<int>("mode");
		QTest::newRow("Taxi") << int(tab_ATC);
		QTest::newRow("Texture") << int(tab_Texture);
	}
	void RunningWEDTests::propertyPanelStartsInAMode()							// the map can have another one than the first when the panel is made
	{
		QFETCH(int, mode);
		Doc doc = NewDoc();
		FILL(doc);
		PropertyPanel p(doc, mode);
		PANEL(p);
		QCOMPARE(p.mode->currentIndex(), mode);
		QCOMPARE(p.texture->isVisible(), mode == tab_Texture);
		QCOMPARE(p.table->isVisible(), mode != tab_Texture);
		QVERIFY(p.commands.all.empty());
		p.panel->ShowMode(tab_Lights);
		QVERIFY(p.table->isVisible() && !p.texture->isVisible());
	}

	void RunningWEDTests::propertyPanelTexture_data()
	{
		QTest::addColumn<bool>("floats");
		QTest::newRow("docked") << false;
		QTest::newRow("floating") << true;
	}
	void RunningWEDTests::propertyPanelTexture()
	{
		QFETCH(bool, floats);
		TextureWindow t([this] { return NewDoc(); });			// only for its library, and where a point of the texture is
		RUNWAYS(t.doc);
		QCOMPARE(AddTo(WED_GetWorld(t.doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());
		SelectThings(t.doc, { "photo" });
		PropertyPanel p(t.doc);
		PANEL(p);
		if (floats)
		{
			p.dock->setFloating(true);
			QTRY_VERIFY(p.dock->isFloating() && p.dock->windowHandle() && p.dock->windowHandle()->isExposed());
			p.dock->resize(420, 380);
		}
		QTest::qWait(300);										// a window can still get another size at first
		QOpenGLWidget * canvas = p.texture->findChild<QOpenGLWidget *>();
		QPointer<QWindow> window = p.dock->window()->windowHandle();
		int hidden = 0;
		QObject watch;
		connect(window, &QWindow::visibleChanged, &watch, [&](bool on) { hidden += !on; });
		const QRect before = p.dock->geometry();
		p.Mode(tab_Texture);
		auto at = [&](double s, double t)						// in the window
		{
			const double side = qMin(canvas->width(), canvas->height());
			return canvas->mapTo(canvas->window(), QPointF(canvas->width() / 2.0 + (s - 0.5) * side, canvas->height() / 2.0 - (t - 0.5) * side)).toPoint();
		};
		auto seen = [&](double s, double t)						// as the whole panel looks
		{
			const QImage image = p.dock->grab().toImage();
			return image.pixelColor((QPointF(p.dock->mapFrom(canvas->window(), at(s, t))) * image.devicePixelRatio()).toPoint());
		};
		QTRY_VERIFY(TextureWindow::IsPhoto(seen(0.5, 0.6)));
		QTest::qWait(200);
		QCOMPARE(p.dock->geometry(), before);
		QVERIFY(p.dock->isVisible() && p.dock->isFloating() == floats);
		QVERIFY(window && window == p.dock->window()->windowHandle() && !hidden);

		// Another mode in a drag: the drag is one step, before the command
		for (bool by_map : { false, true })
		{
			p.panel->ShowMode(tab_Texture);
			QTest::qWait(50);
			for (QToolButton * b : p.texture->findChildren<QToolButton *>()) if (b->text() == "Vertex Tool") b->click();
			const QPoint corner = at(StoredS(t.doc), 0.25);
			QCOMPARE(NewSteps(t.doc, [&]
			{
				QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, corner);
				for (int n = 1; n < 5; ++n) QTest::mouseMove(window, corner + QPoint(4 * n, 0));
				QVERIFY(IsCommandOpen());
				p.commands.on_command = [&](int) { QVERIFY(!IsCommandOpen()); };
				if (by_map)	p.panel->ShowMode(tab_Lights);
				else		QTest::keyClick(p.mode, Qt::Key_Left);
				QVERIFY(!IsCommandOpen());
				QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, corner);
			}), QStringList("UVmap Modification"));
			QVERIFY(!p.texture->isVisible());
		}
		p.commands.on_command = nullptr;
		QTRY_VERIFY(!TextureWindow::IsPhoto(seen(0.5, 0.6)));	// the table covers it
	}

	void RunningWEDTests::propertyPanelNarrow_data()
	{
		QTest::addColumn<bool>("larger");
		QTest::newRow("as it is") << false;
		QTest::newRow("larger text") << true;
	}
	void RunningWEDTests::propertyPanelNarrow()									// as narrow as it gets, the option of each texture tool can still be read
	{
		QFETCH(bool, larger);
		Doc doc = NewDoc();
		FILL(doc);
		PropertyPanel p(doc);
		PANEL(p);
		ImplOf(p.window)->resizeDocks({ p.dock }, { 10 }, Qt::Horizontal);
		QTRY_VERIFY(p.dock->width() < 400);
		QTest::qWait(50);
		if (larger)												// text, while it is as narrow as that
		{
			QFont font = p.dock->font();
			font.setPointSizeF(font.pointSizeF() * 1.5);
			p.dock->setFont(font);
			QTest::qWait(50);
		}
		p.panel->ShowMode(tab_Texture);
		int looked = 0;
		for (QToolButton * b : p.texture->findChildren<QToolButton *>())
		{
			b->click();
			QTest::qWait(50);
			QVERIFY2(b->width() >= b->sizeHint().width(), qPrintable(QString("%1 of %2 for %3").arg(b->width()).arg(b->sizeHint().width()).arg(b->text())));
			for (QWidget * w : p.texture->findChildren<QWidget *>())
				if ((qobject_cast<QCheckBox *>(w) || qobject_cast<QComboBox *>(w)) && w->isVisible())
				{
					QVERIFY2(w->width() >= w->sizeHint().width() && w->mapTo(p.texture, w->rect().bottomRight()).x() < p.texture->width(), qPrintable(QString("%1 of %2").arg(w->width()).arg(w->sizeHint().width())));
					++looked;
				}
		}
		QCOMPARE(looked, 2);
	}

	void RunningWEDTests::propertyPanelGoesInItsCommand_data()
	{
		QTest::addColumn<bool>("takes");
		QTest::newRow("taken") << true;
		QTest::newRow("refused") << false;
	}
	void RunningWEDTests::propertyPanelGoesInItsCommand()						// the window too
	{
		QFETCH(bool, takes);
		Doc doc = NewDoc();
		FILL(doc);
		SelectThings(doc, { "Hangar" });
		PropertyPanel p(doc);
		PANEL(p);
		p.commands.on_command = [&](int)
		{
			delete std::exchange(p.panel, nullptr);
			delete std::exchange(p.window, nullptr);
		};
		p.commands.takes = takes;
		p.Mode(tab_Pavement);
		QVERIFY(!p.panel);
		QTRY_VERIFY(!p.dock);
	}

	// The entries of the menu on a cell, those that can't be chosen in brackets. Chooses one of them.
	QStringList	RunningWEDTests::MenuOn(const PropertyPanel& p, const QModelIndex& cell, const QString& choose)
	{
		QStringList all;
		const QPoint at = p.At(cell);
		QWindow * window = p.table->window()->windowHandle();
		WithMenu([&]
		{
			for (int n = 1; n >= 0; --n) QTest::mouseMove(window, at - QPoint(n, 0));
			if (IBM)	QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, at);
			else		QTest::mousePress(window, Qt::RightButton, Qt::NoModifier, at);
		}, [&](QMenu * menu)
		{
			if (!IBM) QTest::mouseRelease(window, Qt::RightButton, Qt::NoModifier, at);
			for (QAction * a : menu->actions()) all << (a->isEnabled() ? a->text() : "(" + a->text() + ")");
			for (QAction * a : menu->actions())
				if (a->text() == choose)
				{
					menu->setActiveAction(a);
					QTest::keyClick(menu, Qt::Key_Return);
					return;
				}
		});
		if (!IBM && all.isEmpty()) QTest::mouseRelease(window, Qt::RightButton, Qt::NoModifier, at);
		return all;
	}
	#define COPY	"Copy to All Selected Objects"

	void RunningWEDTests::copyToAll()
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		QCOMPARE(MenuOn(p, p.Find("09/27", "Width")), QStringList());	// none with one object
		SelectThings(doc, { "09/27", "04/22", "Hangar" });
		QTRY_VERIFY(p.IsRight());
		auto width = [&](const char * name) { return StoredIn(doc.Find(name), "line.width").asDouble(); };
		QCOMPARE(NewSteps(doc, [&] { QCOMPARE(MenuOn(p, p.Find("09/27", "Width")), QStringList(COPY)); }), QStringList());
		QCOMPARE(NewSteps(doc, [&] { MenuOn(p, p.Find("09/27", "Width"), COPY); }), QStringList("Change Width"));
		QCOMPARE(width("04/22"), 45.0);
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(width("04/22"), 30.0);
		QCOMPARE(MenuOn(p, p.Find("Hangar", "Width")), QStringList());	// it has none

		// A value that is still being typed in the cell, and in another one
		QVERIFY(p.Type("09/27", "Width", "33"));
		QCOMPARE(NewSteps(doc, [&] { MenuOn(p, p.Find("04/22", "Width"), COPY); }), QStringList({ "Change Width", "Change Width" }));
		QCOMPARE(width("09/27"), 30.0);

		// Not all that opens the menu takes the focus from a field
		auto menu_event = [&]
		{
			const QPoint at = p.table->viewport()->mapFrom(p.table->window(), p.At(p.Find("09/27", "Width")));
			QContextMenuEvent e(QContextMenuEvent::Mouse, at, p.table->viewport()->mapToGlobal(at));
			QCoreApplication::sendEvent(p.table->viewport(), &e);
		};
		QVERIFY(p.Type("09/27", "Width", "31"));
		QCOMPARE(NewSteps(doc, [&] { QVERIFY(WithMenu(menu_event, [&](QMenu *) { QCOMPARE(width("09/27"), 31.0); QVERIFY(!p.Field()); })); }), QStringList("Change Width"));
		doc.w->HandleCommand(gui_Undo);

		// Another selection while the menu is open: the cell is gone, and nothing happens
		const string before = doc.Content();
		QVERIFY(WithMenu(menu_event, [&](QMenu * menu)
		{
			SelectThings(doc, { "Tower", "Hangar" });
			QTRY_VERIFY(p.IsRight());
			menu->setActiveAction(menu->actions()[0]);
			QTest::keyClick(menu, Qt::Key_Return);
		}));
		QCOMPARE(NewSteps(doc, [] { }), QStringList());
		QCOMPARE(width("04/22"), 30.0);
		SelectThings(doc, { "09/27", "04/22", "Hangar" });
		QVERIFY(doc.Content() == before);
	}

	void RunningWEDTests::menuKeyInTheTable()								// opens the menu of the current cell, wherever the headers move it, and also if it is out of view
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27", "04/22" });
		PropertyPanel p(doc);
		const char * const names[] = { "09/27", "04/22" };
		for (bool scrolled : { false, true })
			for (int n = 0; n < 2; ++n)
			{
				const double wanted = StoredIn(doc.Find(names[n]), "line.width").asDouble();
				p.table->setCurrentIndex(p.Find(names[n], "Width"));
				const auto cell = [&] { return p.table->visualRect(p.table->currentIndex()); };
				if (scrolled)
				{
					const int below = p.table->visualRect(p.model->index(p.model->rowCount() - 1, 0)).bottom() - cell().bottom();
					p.table->setMaximumHeight(p.table->height() - p.table->viewport()->height() + below);		// no more than the rows below it, in any window
					QVERIFY(p.LayOut());
					p.table->scrollToBottom();
				}
				PANEL(p);											// each time, as the start window can become active late
				p.table->setFocus();
				QTRY_VERIFY(p.table->hasFocus());
				if (scrolled) QVERIFY(!p.table->viewport()->rect().intersects(cell()));
				QCOMPARE(NewSteps(doc, [&]
				{
					QVERIFY(WithMenu([&]
					{
						QContextMenuEvent e(QContextMenuEvent::Keyboard, QPoint(), QPoint(), Qt::NoModifier);		// Qt finds the place, as at the real key
						QCoreApplication::sendEvent(p.Window(), &e);
					}, [&](QMenu * menu)
					{
						const QRect cell = p.table->visualRect(p.table->currentIndex());
						if (QGuiApplication::platformName() != "wayland") QVERIFY(QRect(p.table->viewport()->mapToGlobal(cell.topLeft()), cell.size()).contains(menu->pos()));
						menu->setActiveAction(menu->actions()[0]);
						QTest::keyClick(menu, Qt::Key_Return);
					}));
				}), QStringList("Change Width"));
				QCOMPARE(StoredIn(doc.Find(names[!n]), "line.width").asDouble(), wanted);
				doc.w->HandleCommand(gui_Undo);
				QTRY_VERIFY(p.IsRight());
			}
	}

	void RunningWEDTests::copyToAllNotPossible()
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		RouteOnRunway(doc);
		const int route = IdOf(doc, "WED_TaxiRoute");
		SelectAt(doc, { dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(route)), doc.Find("Hangar") });
		PropertyPanel p(doc);
		PANEL(p);
		WED_PropertyCell cell;
		QVERIFY(p.model->GetCell(p.model->Find(route, "Name"), cell) && !cell.can_edit);
		QCOMPARE(MenuOn(p, p.model->Find(route, "Name")), QStringList("(" COPY ")"));
		QCOMPARE(MenuOn(p, p.Find("Hangar", "Name")), QStringList(COPY));

		// Several lines: there is no telling which one is meant
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		SelectThings(doc, { "Mixed", "Marked" });
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(MenuOn(p, p.Find("Mixed", "Line Attributes")), QStringList("(" COPY ")"));
		QCOMPARE(MenuOn(p, p.Find("Marked", "Line Attributes")), QStringList(COPY));

		// Nothing that WED has a name for
		SelectThings(doc, { "Line", "Hangar" });
		QTRY_VERIFY(p.IsRight());
		QVERIFY(p.model->GetCell(p.Find("Line", "= Airport Line"), cell) && cell.can_edit);
		QCOMPARE(cell.val.set_val, set<int>({ -1 }));
		QCOMPARE(MenuOn(p, p.Find("Line", "= Airport Line")), QStringList("(" COPY ")"));
	}

	void RunningWEDTests::removeKey()
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Second", "airport.icao": "XTWO"}}])"), string());
		WED_Thing * apts[] = { WED_GetCurrentAirport(doc.d), doc.Find("Second") };
		for (WED_Thing * apt : apts)
		{
			apt->StartCommand("Metadata");
			static_cast<WED_Airport *>(apt)->AddMetaDataKey("city", "Delft");
			static_cast<WED_Airport *>(apt)->AddMetaDataKey("country", "NLD");
			apt->CommitCommand();
		}
		string first;
		apts[0]->GetName(first);
		SelectAt(doc, { apts[0], apts[1] });
		PropertyPanel p(doc);
		PANEL(p);
		const string city = "City|Locality";
		QCOMPARE(MenuOn(p, p.Find("Second", "Name")), QStringList(COPY));
		QCOMPARE(NewSteps(doc, [&] { QCOMPARE(MenuOn(p, p.Find("Second", city), "Remove City|Locality"), QStringList({ COPY, "Remove City|Locality" })); }), QStringList("Delete Meta Data Key"));
		WED_PropertyCell cell;
		QVERIFY(WED_ReadProperty(doc.Find(first), city, cell));
		QVERIFY(!WED_ReadProperty(doc.Find("Second"), city, cell));
		QTRY_VERIFY(p.IsRight());
		SelectAt(doc, { doc.Find(first) });
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(NewSteps(doc, [&] { QCOMPARE(MenuOn(p, p.Find(first.c_str(), city), "Remove City|Locality"), QStringList("Remove City|Locality")); }), QStringList("Delete Meta Data Key"));
		QTRY_VERIFY(p.IsRight());
		QVERIFY(!p.Find(first.c_str(), city).isValid());
	}

	string	RunningWEDTests::ReferenceImage(const char * name)			// JSON. In a function, as moc stumbles over it outside.
	{
		string all = R"([{"class": "WED_OverlayImage", "props": {"hierarchy.name": "NAME"}, "children": [{"class": "WED_Ring", "children": [
			{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02}},
			{"class": "WED_TextureNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}},
			{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.01}},
			{"class": "WED_TextureNode", "props": {"point.latitude": 42.02, "point.longitude": -71.02}}]}]}])";
		return all.replace(all.find("NAME"), 4, name);
	}
	void RunningWEDTests::clickWithoutChange_data()
	{
		QTest::addColumn<QString>("selected");
		QTest::addColumn<QString>("clicked");					// at the middle of it; "": where nothing is
		QTest::addColumn<int>("drag");
		QTest::addColumn<bool>("changes");
		QTest::newRow("nothing there, nothing selected") << "" << "" << 0 << false;
		QTest::newRow("a box round nothing") << "" << "" << 30 << false;
		QTest::newRow("what is selected already") << "Taxi" << "Taxi" << 0 << false;
		QTest::newRow("nothing there, something selected") << "Tower" << "" << 0 << true;
		QTest::newRow("something else") << "Taxi" << "Tower" << 0 << true;
	}
	void RunningWEDTests::clickWithoutChange()								// on the map: no step, and closing doesn't ask to save
	{
		QFETCH(QString, selected);
		QFETCH(QString, clicked);
		QFETCH(int, drag);
		QFETCH(bool, changes);
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select(clicked.isEmpty() ? "Tower" : clicked.toStdString());
		doc.w->GetMapPane()->ZoomShowSel(2);				// in the middle of the map now
		doc.w->DispatchHandleCommand(gui_SelectNone);
		if (!selected.isEmpty()) doc.Select(selected.toStdString());
		doc.d->Save();
		QVERIFY(!doc.d->IsDirty());
		const string before = doc.Content();
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint at = clicked.isEmpty() ? doc.At(b[0] + (b[2] - b[0]) / 4, b[1] + (b[3] - b[1]) / 4) : doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const QStringList made = NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			if (drag) QTest::mouseMove(doc.Window(), at + QPoint(drag, drag));
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, at + QPoint(drag, drag));
		});
		QCOMPARE(made, changes ? QStringList("Change Selection") : QStringList());
		QVERIFY(doc.Content() == before);
		QCOMPARE(doc.d->IsDirty(), changes);
		QVERIFY(doc.d->TryClose());
		QCOMPARE(sSavePrompts, int(changes));
	}

	void RunningWEDTests::propertiesFollowSelection()						// from wherever it comes, and that makes no step of its own
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		Hierarchy tree(doc);
		Properties p(doc);
		auto things = [&]
		{
			QStringList names;
			for (int n = 0; n < p.model->columnCount(); ++n) names << p.model->headerData(n, Qt::Horizontal, Qt::DisplayRole).toString();
			names.sort();
			return names;
		};
		const QStringList one("Change Selection");
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Taxi"); QTRY_COMPARE(things(), QStringList("Taxi")); }), one);
		QVERIFY(p.IsRight() && p.Find("Taxi", "Surface").isValid());
		QCOMPARE(NewSteps(doc, [&] { tree.Click("Tower", 0, Qt::ControlModifier); QTRY_COMPARE(things(), QStringList({ "Taxi", "Tower" })); }), one);
		QVERIFY(p.IsRight());
		doc.w->GetMapPane()->ZoomShowSel(2);
		QCOMPARE(NewSteps(doc, [&] { doc.w->DispatchHandleCommand(gui_SelectNone); QTRY_VERIFY(things().isEmpty()); }).size(), 1);
		doc.Select("Tower");
		doc.w->GetMapPane()->ZoomShowSel(2);					// in the middle of the map now
		doc.Select("Taxi");
		QTRY_COMPARE(things(), QStringList("Taxi"));
		QCOMPARE(NewSteps(doc, [&] { ClickMap(doc); QTRY_COMPARE(things(), QStringList("Tower")); }).size(), 1);
		QVERIFY(p.IsRight());

		doc.d->Save();
		p.Set("Tower", "Name", "Mast");
		QTRY_COMPARE(things(), QStringList("Mast"));
		sAnswers = { 1 };										// if it asks "Are you sure ..."
		doc.w->HandleCommand(gui_Revert);
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(things(), QStringList("Tower"));
	}
	void RunningWEDTests::panelEditsAreCommands_data()		{ propertyWrites_data(); }
	void RunningWEDTests::panelEditsAreCommands()							// what a user does in the properties, and the same written by a command
	{
		QFETCH(QString, thing);
		QFETCH(QString, name);
		QFETCH(QVariant, value);
		QFETCH(bool, feet);
		QFETCH(QString, key);
		QFETCH(QByteArray, stored);
		NEED_POPUPS();
		ExtraLibrary lib(LINES_LIBRARY);
		auto unit = qScopeGuard([before = gIsFeet] { gIsFeet = before; });
		gIsFeet = feet;
		QByteArray before[2], after[2];
		for (int n = 0; n < 2; ++n)
		{
			Doc doc = NewDoc();
			FILL(doc);
			WED_Airport * apt = WED_GetCurrentAirport(doc.d);
			QCOMPARE(AddTo(apt, ThingsToEdit().c_str()), string());
			QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
			apt->StartCommand("Name");
			apt->SetName("Test");
			apt->AddMetaDataKey("city", "Leiden");
			apt->CommitCommand();
			const string who = thing.toStdString(), prop = name.toStdString();
			SelectThings(doc, { thing });
			before[n] = JsonOf(WED_GetWorld(doc.d));
			if (n == 0)
			{
				const bool file = CellOf(doc.Find(who), prop).info.prop_kind == prop_FilePath;
				if (file) sFolderAnswer = gPackageMgr->ComputePath(doc.name, value.toString().toStdString());
				if (file && APL) sFolderAnswer = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""))).canonicalFilePath().toStdString() + "/" + value.toString().toStdString();
				auto no_answer = qScopeGuard([] { sFolderAnswer.clear(); });
				sFolderAsked = 0;
				Properties p(doc);
				QCOMPARE(NewSteps(doc, [&]
				{
					if (!file) { p.Set(who.c_str(), prop, value); return; }
					QTRY_VERIFY(p.IsRight());
					p.Click(who.c_str(), prop);
					QTRY_COMPARE(sFolderAsked, 1);
				}), QStringList("Change " + name));
				if (QTest::currentTestFailed()) return;
			}
			else if (key.isEmpty())									// a value that is made of others, which that function doesn't know
				QVERIFY(WED_WriteProperty({ doc.Find(who) }, prop, ValueFor(doc.Find(who), prop, value)));
			else
			{
				Json::Value props;
				QVERIFY(Json::Reader().parse(("{\"" + key.toStdString() + "\": " + stored.toStdString() + "}"), props));
				WED_MCPError err;
				WED_Thing * t = doc.Find(who);
				t->StartCommand("Set");
				bool ok = true;
				std::function<void(WED_Thing *)> set = [&](WED_Thing * in)		// the lines of a taxiway are those of its nodes
				{
					if (!in->CountChildren() && (value.toStringList() != QStringList("None") || !StoredIn(in, key.toStdString()).empty())) ok &= WED_MCP_SetProperties(in, props, err);
					for (int n = 0; n < in->CountChildren(); ++n) set(in->GetNthChild(n));
				};
				if (key.startsWith("markings."))	set(t);
				else								ok = WED_MCP_SetProperties(t, props, err);
				t->CommitCommand();
				QVERIFY2(ok, err.message.c_str());
			}
			after[n] = JsonOf(WED_GetWorld(doc.d));
			doc.w->HandleCommand(gui_Undo);
			QCOMPARE(JsonOf(WED_GetWorld(doc.d)), before[n]);
		}
		QCOMPARE(before[1], before[0]);
		QVERIFY(after[0] != before[0]);
		QCOMPARE(after[1], after[0]);
	}
	void RunningWEDTests::treeFollowsTheTable()								// and the other way round
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Hangar");
		Hierarchy tree(doc);
		Properties p(doc);
		p.Set("Hangar", "Name", "Shed");
		QCOMPARE(tree.Row("Shed").data().toString(), QString("Shed"));
		p.Set("Shed", "Locked", true);
		p.Set("Shed", "Hidden", true);
		if (QTest::currentTestFailed()) return;
		for (int column : { 1, 2 })
		{
			const string name = column == 1 ? "Locked" : "Hidden";
			auto ticked = [&] { return p.Find("Shed", name).data(Qt::CheckStateRole).toInt() == Qt::Checked; };
			const qint64 icon = tree.Row("Shed", column).data(Qt::DecorationRole).value<QIcon>().cacheKey();
			QVERIFY(ticked() && icon != tree.Row("Tower", column).data(Qt::DecorationRole).value<QIcon>().cacheKey());
			tree.Click("Shed", column);
			QVERIFY(!ticked());
			QVERIFY(tree.Row("Shed", column).data(Qt::DecorationRole).value<QIcon>().cacheKey() != icon);
			tree.Click("Shed", column);
			QVERIFY(ticked());
			tree.Click("Shed", column);
		}
		tree.Edit("Shed");
		doc.Type("Barn");
		doc.Key(Qt::Key_Return);
		QTRY_VERIFY(doc.Find("Barn"));
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(p.Find("Barn", "Name").data().toString(), QString("Barn"));
	}
	void RunningWEDTests::selectionChangesUnderEditor_data()
	{
		QTest::addColumn<QStringList>("things");				// one with an editor, and another one of the same kind
		QTest::addColumn<QString>("name");
		QTest::addColumn<QString>("how");						// it changes
		for (const char * how : { "select", "delete" })
		{
			QTest::addRow("text, %s", how)		<< QStringList({ "Hangar", "Marked" })			<< "Name"		<< how;
			QTest::addRow("list, %s", how)		<< QStringList({ "Taxi", "Marked" })			<< "Surface"	<< how;
			QTest::addRow("set, %s", how)		<< QStringList({ "Zone", "Other zone" })		<< "Exclusions"	<< how;
			QTest::addRow("sign, %s", how)		<< QStringList({ "{@L}A", "{@Y}C" })			<< "Name"		<< how;
		}
	}
	void RunningWEDTests::selectionChangesUnderEditor()						// The value goes to the object that it was given to, or nowhere
	{
		QFETCH(QStringList, things);
		QFETCH(QString, name);
		QFETCH(QString, how);
		NEED_POPUPS();
		Doc doc;
		SETS(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), SIGNS), string());
		const QByteArray first = things[0].toUtf8(), second = things[1].toUtf8();
		const string prop = name.toStdString();
		const int id = doc.Find(first.constData())->GetID();
		doc.Select(first.constData());
		Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		const QByteArray other = JsonOf(doc.Find(second.constData())), before = JsonOf(doc.Find(first.constData()));
		KeepPopup keep;
		if (name == "Surface")			QVERIFY(p.Lists([&] { p.Click(first.constData(), prop); }));
		else if (first == "Hangar")		QVERIFY(p.Type(first.constData(), prop, "Typed"));
		else							QVERIFY(p.Pops([&] { p.Click(first.constData(), prop); }));
		if (p.Box())	p.Box()->view()->setCurrentIndex(p.Box()->model()->index(3, 0));		// only the mouse is over it
		if (p.Ticks())	p.Tick("Beaches");
		if (p.Sign())	p.TypeSign("5");
		keep.Stop();
		if (how == "select") doc.Select(second.constData());
		else
		{
			set<WED_Thing *> gone = { doc.Find(first.constData()) };
			WED_Thing * apt = WED_GetCurrentAirport(doc.d);
			apt->StartCommand("Delete");
			WED_GetSelect(doc.d)->Select(doc.Find(second.constData()));
			WED_RecursiveDelete(gone);
			apt->CommitCommand();
		}
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(JsonOf(doc.Find(second.constData())), other);
		WED_Thing * t = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(id));
		QCOMPARE(t != nullptr, how == "select");
		if (t) QCOMPARE(JsonOf(t) != before, name != "Surface");
		QVERIFY(p.IsClosed());
		QTRY_COMPARE(QApplication::focusWidget(), p.table);
		QCOMPARE(NewSteps(doc, [&] { p.Set(second.constData(), "Locked", true); }), QStringList("Change Locked"));
		QVERIFY(IsSet(doc.Find(second.constData()), "Locked"));
	}
	void RunningWEDTests::propertiesEndAtCommands()							// what is typed is saved, but not by Undo and Redo: it would be one more step, and Redo gone
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		doc.Select("09/27");
		Properties p(doc);
		auto width = [&] { return StoredIn(doc.Find("09/27"), "line.width").asDouble(); };
		p.Set("09/27", "Width", "50");
		p.Set("09/27", "Width", "60");
		if (QTest::currentTestFailed()) return;
		QCOMPARE(width(), 60.0);
		for (int command : { gui_Undo, gui_Redo, gui_Undo, gui_Undo, gui_Redo })
		{
			const double had = width();
			QVERIFY(p.Type("09/27", "Width", "77"));
			QCOMPARE(doc.w->HandleCommand(command), 1);			// not dispatched: the field takes them as long as it has something of its own to undo
			QVERIFY(!p.Field());
			QTest::qWait(50);
			QVERIFY(width() != had && width() != 77.0);
		}
		QCOMPARE(width(), 50.0);

		doc.d->Save();
		string name;
		int check = 0;
		QVERIFY(!doc.w->DispatchCanHandleCommand(gui_Save, name, check));
		QVERIFY(p.Type("09/27", "Width", "71"));
		QVERIFY(doc.w->DispatchCanHandleCommand(gui_Save, name, check) && !doc.d->IsDirty());
		doc.Key(Qt::Key_S, Qt::ControlModifier);
		QTRY_COMPARE(width(), 71.0);
		QTRY_VERIFY(!doc.d->IsDirty());
		QVERIFY(ReadFile(doc.File()).find("width=\"71.") != string::npos);

		QVERIFY(p.Type("09/27", "Width", "72"));				// commands of the program and of the map
		QCOMPARE(NewSteps(doc, [&] { doc.w->DispatchHandleCommand(gui_SelectNone); }), QStringList({ "Change Width", "Select None" }));
		QCOMPARE(width(), 72.0);
	}
	void RunningWEDTests::modeIsTheMaps()									// the tabs and the map have the same mode, whoever changes it
	{
		KeepSettings keep;
		TextureWindow t([this] { return NewDoc(); });			// only for its library, and where a point of the texture is
		const Doc& doc = t.doc;
		RUNWAYS(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());
		Properties p(doc);
		WED_MapPane * map = doc.w->GetMapPane();
		const int commands[] = { wed_MapSelection, wed_MapPavement, wed_MapATC, wed_MapLights, wed_Map3D, wed_MapExclusions, wed_MapTexture };
		auto is_only = [&](int mode)
		{
			QCOMPARE(map->GetTabFilterMode(), mode);
			QCOMPARE(p.mode->currentIndex(), mode);
			QCOMPARE(p.texture->isVisible(), mode == tab_Texture);
			QCOMPARE(p.table->isVisible(), mode != tab_Texture);
			for (int n = 0; n < tab_Count; ++n)
			{
				string name;
				int check = 0;
				QVERIFY(doc.w->DispatchCanHandleCommand(commands[n], name, check));		// what the View menu shows
				QCOMPARE(check, int(n == mode));
			}
		};
		is_only(map->GetTabFilterMode());						// as it opens
		if (QTest::currentTestFailed()) return;
		doc.Select("Tower");
		map->ZoomShowSel(2);									// in the middle of the map
		QTRY_VERIFY(p.IsRight());
		for (bool by_tab : { true, false })
			for (int n = tab_Count - 1; n >= 0; --n)
			{
				if (by_tab)	p.Mode(n);
				else		QCOMPARE(doc.w->DispatchHandleCommand(commands[n]), 1);
				is_only(n);
				if (QTest::currentTestFailed()) return;
				if (n != tab_Pavement && n != tab_Selection) continue;
				doc.Select("Taxi");								// and the map does what the mode says: it has no tower in the one for pavement
				QTest::qWait(QApplication::doubleClickInterval() + 50);
				ClickMap(doc);
				QCOMPARE(Selected(doc) == "Tower", n == tab_Selection);
			}

		doc.Select("09/27");
		QTRY_VERIFY(p.IsRight());
		QVERIFY(p.Type("09/27", "Width", "51"));
		QCOMPARE(NewSteps(doc, [&] { doc.w->DispatchHandleCommand(wed_MapPavement); }), QStringList("Change Width"));
		is_only(tab_Pavement);
		QVERIFY(p.Type("09/27", "Width", "52"));
		QCOMPARE(NewSteps(doc, [&]								// a mouse with a wheel. On the Mac the style has none over tabs
		{
			if (APL)	p.mode->setCurrentIndex(tab_ATC);
			else
			{
				QTest::wheelEvent(p.Window(), p.mode->mapTo(p.mode->window(), QPoint(20, p.mode->height() / 2)), QPoint(0, -QWheelEvent::DefaultDeltasPerStep));
				QTRY_COMPARE(p.mode->currentIndex(), int(tab_ATC));
			}
		}), QStringList("Change Width"));
		is_only(tab_ATC);
		QCOMPARE(StoredIn(doc.Find("09/27"), "line.width").asDouble(), 52.0);

		// A command in a drag of the texture
		doc.Select("photo");
		doc.w->DispatchHandleCommand(wed_MapTexture);
		is_only(tab_Texture);
		QTest::qWait(100);
		for (QToolButton * b : p.texture->findChildren<QToolButton *>()) if (b->text() == "Vertex Tool") b->click();
		QOpenGLWidget * canvas = p.texture->findChild<QOpenGLWidget *>();
		const double side = qMin(canvas->width(), canvas->height());
		const QPoint corner = canvas->mapTo(canvas->window(), QPointF(canvas->width() / 2.0 - side / 4, canvas->height() / 2.0 + side / 4)).toPoint();
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, corner);
			for (int n = 1; n < 5; ++n) QTest::mouseMove(doc.Window(), corner + QPoint(4 * n, 0));
			QVERIFY(doc.d->GetUndoMgr()->IsCommandOpen());
			QCOMPARE(doc.w->DispatchHandleCommand(wed_MapLights), 1);
			QVERIFY(!doc.d->GetUndoMgr()->IsCommandOpen());
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, corner);
		}), QStringList("UVmap Modification"));
		is_only(tab_Lights);

		// A moderator's click in the tree
		gModeratorMode = 1;
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), R"([{"class": "WED_RampPosition", "props": {"hierarchy.name": "Gate", "point.latitude": 42.0, "point.longitude": -71.0}}])"), string());
		Hierarchy tree(doc);
		tree.Click("Gate");
		is_only(tab_ATC);
		tree.Click("Hangar");
		is_only(tab_Selection);
	}
	void RunningWEDTests::hiddenPropertiesWait()								// nobody sees them, so nothing is filled
	{
		Doc doc = NewDoc();
		FILL(doc);
		Properties p(doc);
		int resets = 0;
		QObject watch;
		connect(p.model, &QAbstractItemModel::modelReset, &watch, [&] { ++resets; });
		QEventLoop until_filled;
		QTimer later;											// as the one that fills the panel, and Qt takes them in the order in which they start. So once this is over, that is too
		later.setSingleShot(true);
		connect(&later, &QTimer::timeout, &until_filled, &QEventLoop::quit);
		for (bool closed : { true, false })
		{
			if (closed) p.dock->close();
			else CoverWithLibrary(p);
			QTRY_VERIFY(!p.table->isVisible());
			QTest::qWait(50);
			resets = 0;
			ImplOf(doc.w)->setUpdatesEnabled(false);			// else each time waits for a frame on the screen
			for (int n = 0; n < 100; ++n)
			{
				doc.Select(n % 2 ? "Hangar" : "Taxi");
				later.start(0);
				until_filled.exec();
			}
			ImplOf(doc.w)->setUpdatesEnabled(true);
			QCOMPARE(resets, 0);
			if (closed) Library::Click(StripButtonOf(p.dock), StripButtonOf(p.dock)->rect().center());
			else		ClickTab(p.dock);
			QTRY_VERIFY(p.table->isVisible() && p.IsRight());
			QCOMPARE(resets, 1);
			QVERIFY(p.Find("Hangar", "Name").isValid());
			doc.Select("Taxi");
			QTRY_VERIFY(p.IsRight());
		}
	}
	void RunningWEDTests::valuesFollowDrag()									// on the map
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		doc.w->GetMapPane()->ZoomShowSel(2);
		doc.Type("v");
		Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		QTest::qWait(100);
		int resets = 0;
		QObject watch;
		connect(p.model, &QAbstractItemModel::modelReset, &watch, [&] { ++resets; });
		Paints paints;
		p.table->viewport()->installEventFilter(&paints);
		auto shown = [&] { return p.Find("Tower", "latitude").data().toString(); };
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint middle = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const QString before = shown();
		QString last = before;
		QCOMPARE(NewSteps(doc, [&]
		{
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, middle);
			for (int n = 1; n <= 4; ++n)
			{
				paints.count = 0;
				QTest::mouseMove(doc.Window(), middle + QPoint(10 * n, 20 * n));
				QTRY_VERIFY(shown() != last && paints.count);
				last = shown();
			}
			QVERIFY(doc.d->GetUndoMgr()->IsCommandOpen());
			QTest::mouseRelease(doc.Window(), Qt::LeftButton, Qt::NoModifier, middle + QPoint(40, 80));
		}).size(), 1);
		QVERIFY(shown() != before);
		QTest::qWait(50);
		paints.count = 0;

		WED_Thing * tower = doc.Find("Tower");
		last = shown();
		tower->StartCommand("Given up");
		dynamic_cast<IGISPoint *>(tower)->SetLocation(gis_Geo, Point2(-71.0, 43.0));
		tower->AbortCommand();
		QTRY_VERIFY(paints.count);
		QCOMPARE(shown(), last);
		QTest::qWait(50);
		QCOMPARE(resets, 0);
	}
	void RunningWEDTests::clickOutsidePopup()								// A press on a node of the map closes the popup of a set, and drags the node. The set's step comes first.
	{
		NEED_POPUPS();
		Doc doc;
		SETS(doc);
		doc.Select("Ramp");										// a node itself
		doc.w->GetMapPane()->ZoomShowSel(2);					// in the middle of the map
		doc.Type("v");
		Properties p(doc);
		QTRY_VERIFY(p.IsRight());
		QVERIFY(p.Pops([&] { p.Click("Ramp", "Equipment Type"); }));
		p.Tick("Helicopters");
		int b[4];
		doc.w->GetMapPane()->GetMap()->GetBounds(b);
		const QPoint middle = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
		const QStringList steps = NewSteps(doc, [&]
		{
			QWindow * popup = CellEditors::List()->windowHandle();		// it has the mouse, and Qt gives the press on
			const QPoint global = doc.Window()->mapToGlobal(middle);
#if IBM
			// Qt asks the system what is at this place. If the window of another program covers the map, the press is gone.
			SetWindowPos((HWND) doc.Window()->winId(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			QVERIFY2(QGuiApplication::topLevelAt(global) == doc.Window(), "another window covers the map");
#endif
			qt_handleMouseEvent(popup, popup->mapFromGlobal(global), global, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress, Qt::NoModifier, int(PropertyTable::NextTime()));
			QTRY_VERIFY(!QApplication::activePopupWidget());
			QTest::qWait(50);
			if (!IBM) QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, middle);		// there Qt keeps the first one: ReplayMousePressOutsidePopup on X11 and the Mac, and without a grab on Wayland
			for (int n = 1; n <= 4; ++n)
			{
				const QPoint at = middle + QPoint(10 * n, 10 * n);
				qt_handleMouseEvent(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::LeftButton, Qt::NoButton, QEvent::MouseMove, Qt::NoModifier, int(PropertyTable::NextTime()) + n);
			}
			const QPoint at = middle + QPoint(40, 40);
			qt_handleMouseEvent(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease, Qt::NoModifier, int(PropertyTable::NextTime()) + 9);
			QTest::lastMouseTimestamp = int(PropertyTable::NextTime());
		});
		QCOMPARE(steps.value(0), QString("Change Equipment Type"));
		QCOMPARE(steps.count("Change Equipment Type"), 1);
		QVERIFY2(steps.size() > 1, qPrintable(steps.join(", ")));
		QCOMPARE(CellOf(doc.Find("Ramp"), "Equipment Type").val.set_val.size(), size_t(2));
		QVERIFY(fabs(StoredIn(doc.Find("Ramp"), "point.latitude").asDouble() - 42.005) > 1e-9);
		QVERIFY(!doc.d->GetUndoMgr()->IsCommandOpen() && !XWin::IsBusy());
		QTRY_VERIFY(p.IsRight());
	}
	void RunningWEDTests::popupsOfAFloatingPanel()							// open beside their cell, and a press in the document's window closes them
	{
		NEED_POPUPS();
		Doc doc;
		SETS(doc);
		Properties p(doc);
		p.dock->setFloating(true);
		QTRY_VERIFY(p.dock->isFloating() && p.dock->windowHandle() && p.dock->windowHandle()->isExposed());
		p.dock->resize(400, 500);
		QTest::qWait(300);
		for (bool set : { false, true })
		{
			const char * thing = set ? "Zone" : "Taxi", * name = set ? "Exclusions" : "Surface";
			doc.Select(thing);
			QTRY_VERIFY(p.IsRight());
			auto open = [&] { p.Click(thing, name); };
			QVERIFY(set ? p.Pops(open) : p.Lists(open));
			QCOMPARE(CellEditors::List()->windowHandle()->transientParent(), p.dock->windowHandle());
			if (!QGuiApplication::platformName().startsWith("wayland"))		// there nobody knows
			{
				const QRect cell(p.table->viewport()->mapToGlobal(p.table->visualRect(p.Find(thing, name)).topLeft()), p.table->visualRect(p.Find(thing, name)).size());
				const QRect popup = CellEditors::List()->frameGeometry();
				QVERIFY2(popup.intersects(cell.adjusted(-4, -4, 4, 4)), qPrintable(QString("%1,%2 for %3,%4").arg(popup.x()).arg(popup.y()).arg(cell.x()).arg(cell.y())));
			}
			if (set) p.Tick("Beaches");
			const QStringList steps = NewSteps(doc, [&]
			{
				ClickMap(doc);
				QTRY_VERIFY(!QApplication::activePopupWidget() && !WED_GetCellEditor(p.table));
			});
			QCOMPARE(steps.count("Change Exclusions"), int(set));
			QVERIFY(!doc.d->GetUndoMgr()->IsCommandOpen());
		}
	}
	void RunningWEDTests::panelGoesInItsQuestion()							// that of a value which is being written, with the field still open
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		doc.Select("09/27");
		PropertyPanel p(doc);
		PANEL(p);
		QVERIFY(p.Type("09/27", "Name", "Main"));
		QPointer<QWidget> dock(p.dock);
		sAnswers = { 1 };
		sQuestions.clear();
		sWhileAsked = [&]
		{
			delete std::exchange(p.panel, nullptr);
			delete std::exchange(p.window, nullptr);
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		QCOMPARE(NewSteps(doc, [&] { QTest::keyClick(p.Window(), Qt::Key_Return); QTRY_VERIFY(!dock); }), QStringList("Change Name"));
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(doc.Find("Main") && !WED_IsWriting());
	}
	void RunningWEDTests::closeWithTheTextureShown_data()
	{
		QTest::addColumn<bool>("drags");
		QTest::newRow("still") << false;
		QTest::newRow("in a drag") << true;
	}
	void RunningWEDTests::closeWithTheTextureShown()							// its picture belongs to a manager of the document
	{
		QFETCH(bool, drags);
		TextureWindow t([this] { return NewDoc(); });			// only for its library
		const Doc doc = t.doc;
		FILL(doc);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), TextureWindow::Photo("photo", "test/t/photo.pol", 0.25, 0.75).c_str()), string());
		t.editor->Detach();
		doc.Select("photo");
		doc.w->DispatchHandleCommand(wed_MapTexture);
		Properties p(doc);
		QOpenGLWidget * canvas = p.texture->findChild<QOpenGLWidget *>();
		auto seen = [&] { const QImage i = canvas->grabFramebuffer(); return i.pixelColor(i.width() / 2, i.height() * 4 / 10); };
		QTRY_VERIFY(TextureWindow::IsPhoto(seen()));
		const string file = doc.File();
		if (drags)
		{
			for (QToolButton * b : p.texture->findChildren<QToolButton *>()) if (b->text() == "Vertex Tool") b->click();
			const double side = qMin(canvas->width(), canvas->height());
			const QPoint corner = canvas->mapTo(canvas->window(), QPointF(canvas->width() / 2.0 - side / 4, canvas->height() / 2.0 + side / 4)).toPoint();
			QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, corner);
			for (int n = 1; n < 5; ++n) QTest::mouseMove(doc.Window(), corner + QPoint(4 * n, 0));
			QVERIFY(doc.d->GetUndoMgr()->IsCommandOpen());
		}
		sSavePrompts = 0;
		sSaveAnswers = { close_Save };
		CloseBox(doc.w);
		if (drags) QTest::mouseRelease(t.window.windowHandle() ? t.window.windowHandle() : QGuiApplication::allWindows().value(0), Qt::LeftButton);
		QTRY_VERIFY(!doc.IsOpen());
		QTRY_VERIFY(!p.dock);
		QCOMPARE(sSavePrompts, 1);
		QVERIFY(ReadFile(file).find("name=\"photo\"") != string::npos);
	}
	void RunningWEDTests::fileProperty()
	{
		Doc doc = NewDoc();
		FILL(doc);
		for (const char * name : { "one", "two" }) QCOMPARE(AddTo(WED_GetWorld(doc.d), ReferenceImage(name).c_str()), string());
		SelectThings(doc, { "one", "two" });
		auto stored = [&](const char * name) { return StoredIn(doc.Find(name), "overlay_image.file_path").asString(); };
		const string old = "img/a.png";							// what the old WED wrote: from the package on

		PropertyPanel p(doc);
		PANEL(p);
		const string file = APL ? QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""))).canonicalFilePath().toStdString() + "/img/a.png" : gPackageMgr->ComputePath(doc.name, "img/a.png");
		sFolderAsked = 0;
		QCOMPARE(NewSteps(doc, [&] { p.Click("one", "File"); QTRY_COMPARE(sFolderAsked, 1); }), QStringList());		// cancelled
		sFolderAnswer = file;
		QCOMPARE(NewSteps(doc, [&] { p.Click("one", "File"); QTRY_COMPARE(sFolderAsked, 2); }), QStringList("Change File"));
		QCOMPARE(stored("one"), old);
		QVERIFY(stored("two").empty());
		doc.w->HandleCommand(gui_Undo);

		sWhilePicking = [&]										// another object is selected meanwhile, and the table filled with it
		{
			SelectThings(doc, { "Hangar" });
			QTRY_VERIFY(p.IsRight());
		};
		auto hook = qScopeGuard([] { sWhilePicking = nullptr; });
		for (bool all : { false, true })
		{
			SelectThings(doc, { "one", "two" });
			QTRY_VERIFY(p.IsRight());
			QCOMPARE(NewSteps(doc, [&] { p.Click("two", "File", all ? Qt::ControlModifier : Qt::NoModifier); QTRY_COMPARE(sFolderAsked, 3 + all); }), QStringList({ "Select", "Change File" }));
			QCOMPARE(stored("two"), old);
			QCOMPARE(stored("one"), all ? old : string());
			doc.w->HandleCommand(gui_Undo);
			QVERIFY(stored("one").empty() && stored("two").empty());
		}
		sWhilePicking = [&] { delete std::exchange(p.panel, nullptr); };
		SelectThings(doc, { "one", "two" });
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(NewSteps(doc, [&] { p.Click("two", "File"); QTRY_COMPARE(sFolderAsked, 5); }), QStringList());
	}

	void RunningWEDTests::refusedWriteOfOthers()									// it sends no message at its end. The selection has changed just before it.
	{
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		QTest::qWait(50);
		p.resets = 0;
		sAnswers = { 0 };
		sWhileAsked = [&] { QTest::qWait(100); QCOMPARE(p.resets, 0); };
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		SelectThings(doc, { "Tower" });
		QVERIFY(!WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("09/27"), "Name", QString("Main"))));
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(p.resets, 1);
	}

	void RunningWEDTests::propertyPanelKeepsTicks()								// of an open popup, as what is typed
	{
		Doc doc = NewDoc();
		FILL(doc);
		QCOMPARE(AddTo(WED_GetCurrentAirport(doc.d), ThingsToEdit().c_str()), string());
		SelectThings(doc, { "Zone" });
		PropertyPanel p(doc);
		PANEL(p);
		KeepPopup keep;
		p.Click("Zone", "Exclusions");
		WED_PopupEditor * popup = dynamic_cast<WED_PopupEditor *>(WED_GetCellEditor(p.table));
		QVERIFY(popup);
		QListWidget * list = qobject_cast<QListWidget *>(popup->Content());
		QVERIFY(list && !p.panel->HasTypedValue());
		list->findItems("Beaches", Qt::MatchExactly).value(0)->setCheckState(Qt::Checked);
		QVERIFY(p.panel->HasTypedValue());
		keep.Stop();
		QCOMPARE(NewSteps(doc, [&] { SelectThings(doc, { "Hangar" }); QTRY_VERIFY(p.IsRight()); }), QStringList({ "Select", "Change Exclusions" }));
		QCOMPARE(CellOf(doc.Find("Zone"), "Exclusions").val.set_val.size(), size_t(2));
		QTRY_VERIFY(!QApplication::activePopupWidget());
		QTRY_COMPARE(QApplication::focusWidget(), p.table);
	}

	void RunningWEDTests::writesOfOthers_data()
	{
		QTest::addColumn<bool>("own");							// the panel's own editor does it
		QTest::newRow("another view") << false;
		QTest::newRow("typed here") << true;
	}
	void RunningWEDTests::writesOfOthers()										// a runway's new name asks, and in the loop of the question another object is selected
	{
		QFETCH(bool, own);
		Doc doc = NewDoc();
		RUNWAYS(doc);
		SelectThings(doc, { "09/27" });
		PropertyPanel p(doc);
		PANEL(p);
		if (own) QVERIFY(p.Type("09/27", "Name", "Main"));
		int asked = 0;
		sAnswers = { 1 };
		sWhileAsked = [&]
		{
			++asked;
			WED_GetSelect(doc.d)->Select(doc.Find("Tower"));	// in the command that is open
			doc.d->GetArchive()->BroadcastMessage(msg_ArchiveChanged, wed_Change_Selection);
			p.resets = 0;
			QTest::qWait(100);
			QVERIFY(WED_IsWriting());
			QCOMPARE(p.resets, 0);
			p.panel->EndEdit(true);								// nothing ends an edit now
			QVERIFY(!own || p.Field());
		};
		auto hook = qScopeGuard([] { sWhileAsked = nullptr; });
		if (own)	QTest::keyClick(p.window ? p.table->window()->windowHandle() : nullptr, Qt::Key_Return);
		else		WED_WriteProperty({ doc.Find("09/27") }, "Name", ValueFor(doc.Find("09/27"), "Name", QString("Main")));
		QTRY_COMPARE(asked, 1);
		QTRY_VERIFY(p.IsRight());
		QCOMPARE(p.resets, 1);
		QVERIFY(doc.Find("Main") && !IsCommandOpen() && !WED_IsWriting());
		QCOMPARE(p.Find("Tower", "Name").data().toString(), QString("Tower"));
		QVERIFY(!p.Field());
	}

// Tests of WED: DSF. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

static int	AddText(void * text, const char * format, ...)		// for print_funcs_s
{
	char line[1000];
	va_list args;
	va_start(args, format);
	const int size = vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	*(string *) text += line;
	return size;
}
static QByteArray	Atom(const char * id, const QByteArray& content, int more = 0)		// more: how much its length is wrong
{
	QByteArray name(id);
	std::reverse(name.begin(), name.end());
	return name + Packed(int(content.size() + 8 + more)) + content;
}
struct RawDSF {
	using u8 = unsigned char; using u16 = unsigned short; using u32 = unsigned int;
	QByteArray	props = QByteArray("sim/west\0-71\0sim/east\0-70\0sim/north\00042\0sim/south\00041\0sim/overlay\0001\0", 66), objects = QByteArray("a.obj", 6), raster, raster_names = QByteArray("elevation", 10), tail;
	QByteArray	pool = Packed(4, u8(4)) + Plane(0) + Plane(100) + Plane(200) + Plane(300), scales = Scales(4);				// 4 points
	QByteArray	nodes = Packed(2, u8(4)) + QByteArray(1, 0) + Packed(0u, ~0u) + QByteArray(1, 0) + Packed(0u, ~0u) + QByteArray(1, 0) + Packed(0u, 0u) + QByteArray(1, 0) + Packed(1u, 2u), node_scales = Scales(3) + Packed(0.0f, 0.0f);
	QByteArray	cmds = Packed(u8(1), u16(0), u8(3), u8(0), u8(7), u16(3), u8(8), u16(0), u16(4));								// 5 objects
	int			cmds_more = 0;
	bool		raster_last = false;

	static QByteArray	Plane(int first)		{ return QByteArray(1, 0) + Packed(u16(first), u16(first + 1), u16(first + 2), u16(first + 3)); }
	static QByteArray	Scales(int planes)		{ QByteArray all; for (int n = 0; n < planes; ++n) all += Packed(1.0f, n == 0 ? -71.0f : n == 1 ? 41.0f : 0.0f); return all; }
	QByteArray	All(void) const
	{
		const QByteArray geo = Atom("POOL", pool) + (scales.isNull() ? QByteArray() : Atom("SCAL", scales)) + Atom("PO32", nodes) + Atom("SC32", node_scales);
		QByteArray all = "XPLNEDSF" + Packed(1) + Atom("HEAD", Atom("PROP", props)) +
			Atom("DEFN", Atom("TERT", "") + Atom("OBJT", objects) + Atom("POLY", QByteArray("a.fac", 6)) + Atom("NETW", QByteArray("a.net", 6)) + Atom("DEMN", raster.isNull() ? QByteArray() : raster_names)) +
			Atom("GEOD", geo) + (raster.isNull() || raster_last ? QByteArray() : Atom("DEMS", raster)) + tail + Atom("CMDS", cmds, cmds_more) + (raster_last ? Atom("DEMS", raster) : QByteArray());
		return all + QCryptographicHash::hash(all, QCryptographicHash::Md5);
	}
};

	void RunningWEDTests::textToDSFThatCannotBeWritten()								// what DSFTool goes by
	{
		QTemporaryDir dir;
		const string text = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("out.dsf").toStdString();
		QFile in(QString::fromStdString(text));
		QVERIFY(in.open(QIODevice::WriteOnly) && in.write("A\n800\nDSF2TEXT\n\nPROPERTY sim/west -72\nPROPERTY sim/east -71\nPROPERTY sim/north 43\nPROPERTY sim/south 42\n") > 0);
		in.close();
		QVERIFY(Text2DSF(text.c_str(), dsf.c_str()) && ReadAll(dsf).startsWith("XPLNEDSF"));
		{
#if IBM
			LockedBytes locked(QString::fromStdString(dsf), 0);
			QVERIFY(locked.locked);
#else
			FailingDisk full("full", { });
#endif
			QVERIFY(!Text2DSF(text.c_str(), dsf.c_str()));
		}
		QFile::remove(QString::fromStdString(dsf));
		QVERIFY(QDir().mkpath(QString::fromStdString(dsf) + "/full"));
		QVERIFY(!Text2DSF(text.c_str(), dsf.c_str()));
	}

	void RunningWEDTests::dsfToTextThatCannotBeWritten_data()
	{
		QTest::addColumn<QString>("fault");
		QTest::newRow("full") << "full";
		QTest::newRow("full in the middle") << "full in the middle";		// after 2000 bytes, so the .raw breaks off
		QTest::newRow("only the text") << "only the text";
		QTest::newRow("a folder") << "a folder";
		QTest::newRow("a folder for the .raw") << "a folder for the .raw";
	}
	void RunningWEDTests::dsfToTextThatCannotBeWritten()								// somebody who edits such a text and writes it back would lose the rest of the DSF
	{
		QFETCH(QString, fault);
		QTemporaryDir dir;
		const QByteArray data(3000, 'x');
		QFile raw(dir.filePath("in.raw")), in(dir.filePath("in.txt"));
		QVERIFY(raw.open(QIODevice::WriteOnly) && raw.write(data) == data.size());
		raw.close();
		QVERIFY(in.open(QIODevice::WriteOnly));
		in.write("PROPERTY sim/west -72\nPROPERTY sim/east -71\nPROPERTY sim/north 43\nPROPERTY sim/south 42\nRASTER_DEF elevation\n"
			"RASTER_DATA version=1 bpp=1 flags=1 width=60 height=50 scale=1.0 offset=0.0 " + raw.fileName().toUtf8() + "\n");
		in.close();
		string dsf = dir.filePath("in.dsf").toStdString();
		QVERIFY(Text2DSF(in.fileName().toUtf8(), dsf.c_str()));
		char * from[] = { dsf.data() };
		const QString text = dir.filePath("out.txt"), out = text + ".elevation.raw";
		QVERIFY(DSF2Text(from, 1, text.toUtf8()));
		QVERIFY(ReadAll(text.toStdString()).contains(out.toUtf8()) && ReadAll(out.toStdString()) == data);
		if (fault.startsWith("a folder"))
		{
			const QString path = fault == "a folder" ? text : out;
			QVERIFY(QFile::remove(path) && QDir().mkpath(path + "/full"));
			QVERIFY(!DSF2Text(from, 1, text.toUtf8()));
			QVERIFY(QFile::exists(path + "/full"));
			if (path == out) QVERIFY(!QFile::exists(text));			// its raster is missing
			return;
		}
		{
#if IBM
			LockedBytes locked(fault == "only the text" ? text : out, fault == "full in the middle" ? 2000 : 0);
			QVERIFY(locked.locked);
			QVERIFY(!DSF2Text(from, 1, text.toUtf8()));
#else
			if (fault == "only the text")
			{
				if (!QFile::exists("/dev/full")) QSKIP("Needs /dev/full");
				QVERIFY(QFile::remove(text) && QFile::link("/dev/full", text));
				QVERIFY(!DSF2Text(from, 1, text.toUtf8()));
				QVERIFY(QFileInfo(text).isSymLink());				// a device isn't deleted, nor a link to one
				QVERIFY(ReadAll(out.toStdString()) == data);
				return;
			}
			FailingDisk full(fault, { });
			QVERIFY(!DSF2Text(from, 1, text.toUtf8()));
#endif
		}
		QVERIFY(!QFile::exists(text));
		if (fault != "only the text") QVERIFY(!QFile::exists(out));
		QVERIFY(DSF2Text(from, 1, text.toUtf8()));					// it works again
	}
	// All things in them, with their places, walls and so on; empty after a failure
	vector<string>	RunningWEDTests::ThingsInLines(const string& lines, bool binary)
	{
		Doc doc = NewDoc();
		vector<string> found;
		if (WED_Thing * group = ImportLines(doc, lines, binary)) AddThings(group, found);
		doc.Content();
		return found;
	}
	// The same for a text that many rows compare with: it is imported once
	const vector<string>&	RunningWEDTests::ThingsInGoodLines(const string& lines)
	{
		static map<string, vector<string> > known;
		vector<string>& found = known[lines];
		if (found.empty()) found = ThingsInLines(lines);
		return found;
	}
	void	RunningWEDTests::AddThings(WED_Thing * t, vector<string>& found)
	{
		{
			string name;
			t->GetName(name);
			QString all = QString("%1 '%2'").arg(t->GetClass()).arg(QString::fromStdString(name));
			auto add = [&](const char * what, const Point2& p) { all += QString::asprintf(" %s %.3f %.3f", what, p.x(), p.y()); };
			Point2 p;
			if (IGISPoint * point = dynamic_cast<IGISPoint *>(t))
			{
				point->GetLocation(gis_Geo, p);
				add("at", p);
				if (t->GetClass() == WED_TextureNode::sClass || t->GetClass() == WED_TextureBezierNode::sClass) point->GetLocation(gis_UV, p), add("uv", p);
			}
			if (IGISPoint_Bezier * bezier = dynamic_cast<IGISPoint_Bezier *>(t))
			{
				if (bezier->GetControlHandleLo(gis_Geo, p)) add("lo", p);
				if (bezier->GetControlHandleHi(gis_Geo, p)) add("hi", p);
			}
			if (WED_FacadeNode * node = dynamic_cast<WED_FacadeNode *>(t)) all += QString(" wall %1").arg(node->GetWallType());
			if (WED_FacadePlacement * facade = dynamic_cast<WED_FacadePlacement *>(t)) all += QString(" height %1%2").arg(facade->GetHeight()).arg(facade->HasCustomWalls() ? " walls" : "");
			if (WED_RoadEdge * road = dynamic_cast<WED_RoadEdge *>(t))
			{
				all += QString(" type %1 levels %2 %3").arg(road->GetSubtype()).arg(road->GetStartLayer()).arg(road->GetEndLayer());
				Bezier2 side;
				for (int n : { 0, road->GetNumSides() - 1 })
					if (road->GetSide(gis_Geo, n, side)) add(n ? "end" : "start", n ? side.c2 : side.c1);
			}
			if (WED_ForestPlacement * forest = dynamic_cast<WED_ForestPlacement *>(t)) all += QString(" fill %1 density %2").arg(forest->GetFillMode()).arg(forest->GetDensity(), 0, 'f', 2);
			found.push_back(all.toStdString());
		}
		Bbox2 box;
		if (IGISEntity * e = dynamic_cast<IGISEntity *>(t)) e->GetBounds(gis_Geo, box);		// it crashes for a polygon without a ring
		for (int n = 0; n < t->CountChildren(); ++n) AddThings(t->GetNthChild(n), found);
	}

	void RunningWEDTests::dsfTextWrongOrder_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("same");								// a text in order that gives the same
		const QString road = "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0\n", points = "POLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\n",
			ring = "BEGIN_WINDING\n" + points + "END_WINDING\n";
		QTest::newRow("end of a road") << "END_SEGMENT 2 -70.98 41.1 0" << "";
		QTest::newRow("shape point, end of a road") << "SHAPE_POINT -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0" << "";
		QTest::newRow("road with two ends") << road + "END_SEGMENT 3 -70.97 41.1 0" << road;
		QTest::newRow("shape point after a road") << road + "SHAPE_POINT -70.97 41.1 0\n" + road << road + road;
		QTest::newRow("road without an end") << "BEGIN_SEGMENT 0 0 5 -70.95 41.1 0\n" + road << road;
		QTest::newRow("ring") << ring << "";
		QTest::newRow("points") << points << "";
		QTest::newRow("end of a ring") << "END_WINDING" << "";
		QTest::newRow("end of a polygon") << "END_POLYGON" << "";
		QTest::newRow("no numbers per point") << "BEGIN_POLYGON 0 0 0\n" + ring + "END_POLYGON" << "";
		QTest::newRow("too few numbers for a texture") << "BEGIN_POLYGON 2 65535 2\n" + ring + "END_POLYGON" << "";
		const char * names[] = { "facade", "forest", "polygon", "autogen", "line", "string", "autogen block" };
		for (int type = 0; type < 7; ++type)
		{
			const QString begin = QString("BEGIN_POLYGON %1 1 2\n").arg(type), curved = QString("BEGIN_POLYGON %1 1 4\n").arg(type), good = begin + ring + "END_POLYGON\n";
			QTest::addRow("%s without a ring", names[type]) << begin + "END_POLYGON" << "";
			QTest::addRow("%s with an empty ring", names[type]) << begin + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s with an empty ring of curves", names[type]) << curved + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s with an empty second ring", names[type]) << begin + ring + "BEGIN_WINDING\nEND_WINDING\nEND_POLYGON" << good;
			const QString one = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\n", at = "POLYGON_POINT -70.99 41.1 -70.99 41.1\n";
			QTest::addRow("%s with one point", names[type]) << begin + one + "END_POLYGON" << "";
			QTest::addRow("%s with a second ring of one point", names[type]) << begin + ring + one + "END_POLYGON" << good;
			QTest::addRow("%s with a first ring of one point", names[type]) << begin + one + ring + "END_POLYGON" << good;
			if (type != 1 && type != 3 && type != 6)					// these have no curves
				QTest::addRow("%s of curves with all points at one place", names[type]) << curved + "BEGIN_WINDING\n" + at + at + at + "END_WINDING\nEND_POLYGON" << "";
			QTest::addRow("%s, then ends", names[type]) << good + "END_WINDING\nEND_POLYGON" << good;
			QTest::addRow("%s, then a ring", names[type]) << good + ring << good;
			QTest::addRow("%s, then points", names[type]) << good + points + "END_WINDING" << good;
			QTest::addRow("%s without its end", names[type]) << begin + ring + good << good + good;
			QTest::addRow("%s without any end", names[type]) << begin + "BEGIN_WINDING\n" + points << good;
		}
	}
	void RunningWEDTests::dsfTextWrongOrder()
	{
		QFETCH(QString, lines);
		QFETCH(QString, same);
		const vector<string> found = ThingsInLines(lines.toStdString()), expect = ThingsInGoodLines(same.toStdString());
		QVERIFY(!expect.empty());
		QCOMPARE(found, expect);
	}
	// Older versions of WED have imported such rings, and saved them. WED_Repair takes them out when the document is opened.
	void RunningWEDTests::ringsWithoutPoints_data()
	{
		QTest::addColumn<QString>("begin");
		QTest::addColumn<int>("points");
		const char * names[] = { "facade", "forest", "polygon", "autogen", "line", "string", "autogen block" };
		for (int points : { 0, 1 })
		{
			for (int type = 0; type < 7; ++type) QTest::addRow("%s, %d", names[type], points) << QString("%1 1 2").arg(type) << points;
			QTest::addRow("facade with walls, %d", points) << "0 1 3" << points;
			QTest::addRow("forest of lines, %d", points) << "1 256 2" << points;
			QTest::addRow("forest of points, %d", points) << "1 512 2" << points;
			QTest::addRow("orthophoto, %d", points) << "2 65535 4" << points;
		}
	}
	void RunningWEDTests::ringsWithoutPoints()											// validated, saved, opened, drawn, validated, saved
	{
		QFETCH(QString, begin);
		QFETCH(int, points);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		const int depth = begin.right(1).toInt();
		const QString more = QString(" 0").repeated(depth - 2) + "\n";
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, ("BEGIN_POLYGON " + begin + "\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1" + more + "POLYGON_POINT -70.98 41.1" + more + "POLYGON_POINT -70.98 41.2" + more + "END_WINDING\nEND_POLYGON").toStdString());
		QVERIFY(in);
		auto ring_in = [](WED_Thing * t) { return dynamic_cast<WED_Thing *>(FindKind<WED_GISChain>(t)); };
		WED_Thing * ring = ring_in(in);
		QVERIFY(ring && ring->CountChildren() == 3);
		ring->StartOperation("Delete points");
		while (ring->CountChildren() > points)
		{
			WED_Thing * node = ring->GetNthChild(ring->CountChildren() - 1);
			node->SetParent(nullptr, 0);
			node->Delete();
		}
		ring->CommitOperation();
		for (int on : { wet_xplane_1200, wet_gateway })
		{
			gExportTarget = WED_Export_Target(on);
			validation_error_vector problems;
			WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems);
			QVERIFY(std::any_of(problems.begin(), problems.end(), [&](const validation_error_t& p) { return p.err_code == err_gis_poly_linear_feature_at_least_two_points && p.bad_objects == vector<WED_Thing *>{ ring }; }));
		}
		QVERIFY(doc.d->Save());
		CloseAll();
		sAlerts.clear();
		Open(doc);
		QVERIFY(doc.d && doc.Find("import"));
		QVERIFY(!FindKind<WED_GISChain>(WED_GetWorld(doc.d)) && !FindKind<WED_GISPolygon>(WED_GetWorld(doc.d)) && FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)));
		QVERIFY(sAlerts.size() == 1 && sAlerts[0].contains("corrupt contents"));
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-71, 41, -70.9, 41.3);
		doc.w->UpdateNow();
		WED_ValidateApt(doc.d, nullptr, nullptr, true);
		QVERIFY(doc.d->Save());
	}

	// Opening a document may delete what is broken, but never something only because a library or a file isn't there: that can come back.
	// Each kind has as few points as it can have. All that WED_NoLongerViable looks at is in here.
	void RunningWEDTests::openedWithoutLibrary_data()
	{
		QTest::addColumn<QString>("lines");							// of a DSF, or JSON
		QTest::addColumn<QByteArray>("fac");
		QTest::addColumn<QString>("lost");							// what is gone: the library, the files in it, or what is in these. Or all from RING on in the .fac, or a closed one is there instead.
		const QByteArray fence = "A\n800\nFACADE\n\nRING 0\n", new_fence = "A\n1000\nFACADE\n\nRING 0\n", closed = "A\n800\nFACADE\n\nRING 1\n";
		const auto ring = [](const QString& begin, int points)
		{
			const char * places[] = { "-70.99 41.1", "-70.98 41.1", "-70.98 41.2" };
			QString all = "BEGIN_POLYGON " + begin + "\nBEGIN_WINDING\n";
			for (int n = 0; n < points; ++n) all += QString("POLYGON_POINT %1%2\n").arg(places[n], QString(" 0").repeated(begin.right(1).toInt() - 2));
			return all + "END_WINDING\nEND_POLYGON";
		};
		for (const char * lost : { "library", "file", "content" })
		{
			QTest::addRow("fence, no %s", lost) << ring("0 10 2", 2) << fence << lost;
			QTest::addRow("fence with walls, no %s", lost) << ring("0 10 3", 2) << fence << lost;
			QTest::addRow("fence of the new kind, no %s", lost) << ring("0 10 2", 2) << new_fence << lost;
		}
		for (const char * other : { "cut off", "closed", "closed, new kind" })
		{
			QTest::addRow("fence, %s", other) << ring("0 10 2", 2) << fence << other;
			QTest::addRow("fence with walls, %s", other) << ring("0 10 3", 2) << fence << other;
			QTest::addRow("fence of the new kind, %s", other) << ring("0 10 2", 2) << new_fence << other;
		}
		QTest::newRow("fence with three points") << ring("0 10 2", 3) << fence << "library";
		QTest::newRow("closed facade") << ring("0 10 2", 3) << closed << "library";
		for (auto& [name, begin] : { pair("forest", "1 10 2"), pair("forest of lines", "1 266 2"), pair("forest of points", "1 522 2"), pair("polygon", "2 0 2"),
				pair("orthophoto", "2 65535 4"), pair("autogen", "3 0 2"), pair("line", "4 0 2"), pair("string", "5 1 2"), pair("autogen block", "6 0 2") })
			QTest::newRow(name) << ring(begin, 2) << fence << "library";
		QTest::newRow("road") << "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0" << fence << "library";
		QTest::newRow("objects") << "OBJECT_DEF test/yard.agp\nOBJECT 1 -70.99 41.1 0" << fence << "library";
		QTest::newRow("terrain") << QString(kTerrain).replace(R"("hill.tif")", R"("hill.tif", "ter_placement.custom_msl": "set_MSL")") << fence << "library";					// its elevations, and the picture below, were never there
		QTest::newRow("new orthophoto") << kPhoto << fence << "library";
		QTest::newRow("reference image") << QString(kPhoto).replace("WED_DrapedOrthophoto", "WED_OverlayImage").replace("draped_orthophoto.resource", "overlay_image.file_path") << fence << "library";
		QTest::newRow("taxi route") << R"([{"class": "WED_TaxiRouteNode", "ref": "a", "props": {"point.latitude": 42.001, "point.longitude": -71.0}},
			{"class": "WED_TaxiRouteNode", "ref": "b", "props": {"point.latitude": 42.002, "point.longitude": -71.0}},
			{"class": "WED_TaxiRoute", "sources": ["a", "b"]}])" << fence << "library";
		QTest::newRow("exclusion polygon") << QString(kTerrain).replace("WED_TerPlacement", "WED_ExclusionPoly").replace(R"(, "ter_placement.Resource": "hill.tif")", "") << fence << "library";
	}
	void RunningWEDTests::openedWithoutLibrary()									// saved, opened without it, saved, and opened with it again: nothing is lost
	{
		QFETCH(QString, lines);
		QFETCH(QByteArray, fac);
		QFETCH(QString, lost);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		std::initializer_list<pair<const char *, QByteArray> > files = { { "library.txt", "A\n800\nLIBRARY\nEXPORT test/a.fac a.fac\nEXPORT test/a.for a.for\nEXPORT test/a.pol a.pol\n"
				"EXPORT test/a.ags a.agp\nEXPORT test/a.agb a.agp\nEXPORT test/yard.agp a.agp\nEXPORT test/a.lin a.lin\nEXPORT test/a.str a.str\nEXPORT test/roads.net a.net\nEXPORT test/a/one.obj a.obj\n" },
			{ "a.fac", fac }, { "a.obj", GOOD_OBJ }, { "a.agp", GOOD_AGP }, { "a.pol", "A\n850\nDRAPED_POLYGON\n\nTEXTURE a.png\nSCALE 10 10\n" }, { "a.net", "A\n800\nROADS\n" },
			{ "a.for", "A\n800\nFOREST\n\nTEXTURE a.png\nSCALE_X 100\nSCALE_Y 100\nSPACING 10 10\nRANDOM 1 1\nTREE 0 0 50 50 25 100 5 10 0\n" },
			{ "a.lin", "A\n850\nLINE_PAINT\n\nTEXTURE a.png\nSCALE 1 1\nTEX_WIDTH 64\nS_OFFSET 0 0 32 64\n" }, { "a.str", "A\n850\nLIGHT_STRING\n\nOBJECT 0 0 0 a.obj\n" } };
		std::unique_ptr<ExtraLibrary> lib(new ExtraLibrary(files));
		Doc doc = NewDoc();
		if (lines.startsWith("[")) QCOMPARE(AddTo(WED_GetWorld(doc.d), qPrintable(lines)), string());
		else QVERIFY(ImportLines(doc, lines.toStdString()));
		const auto is_fence = [&] { const auto f = FindKind<WED_FacadePlacement>(WED_GetWorld(doc.d)); return f && f->GetTopoMode() == WED_FacadePlacement::topo_Chain; };
		QCOMPARE(is_fence(), QString(QTest::currentDataTag()).startsWith("fence"));
		const bool fence_of_two = is_fence() && lines.count("POLYGON_POINT") == 2;
		const auto saved = [&]											// all lines of each object. The prefs behind them can change, and the order of the objects is that of a hash map.
		{
			if (!doc.d->Save()) return QStringList();
			const QString xml = QString::fromUtf8(ReadAll(doc.File()));
			QStringList objects = xml.mid(xml.indexOf("<objects>"), xml.indexOf("</objects>") - xml.indexOf("<objects>")).split("<object ");
			for (QString& o : objects) o = o.trimmed();
			objects.sort();
			return objects;
		};
		const QStringList xml = saved();
		QVERIFY(xml.join('\n').count('\n') > 30 && xml.size() > 5);
		CloseAll();

		const bool readable = lost == "cut off" || lost.startsWith("closed");
		if (lost == "library") lib.reset();
		else if (readable)
		{
			const pair<const char *, QByteArray> walls[] = { FENCES };
			const QByteArray now = lost == "cut off" ? fac.left(fac.indexOf("RING")) : lost == "closed" ? walls[1].second : QByteArray(walls[0].second).replace("RING 0", "RING 1");
			QFile file(lib->dir.filePath("a.fac"));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(now) == now.size());
		}
		else for (auto& f : files)
		{
			if (string(f.first) == "library.txt") continue;
			QFile file(lib->dir.filePath(f.first));
			QVERIFY(lost == "file" ? file.remove() : file.open(QIODevice::WriteOnly) && file.write("nothing") == 7);
		}
		gPackageMgr->Rescan(true);
		Open(doc);
		QVERIFY(doc.d);
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		// It has to stand all that WED does with it
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.w->MenuPicked(wed_ZoomSelection);
		doc.w->UpdateNow();
		if (lost == "closed, new kind")
		{
			const fac_info_t * info = nullptr;
			QVERIFY(WED_GetResourceMgr(doc.d)->GetFac("test/a.fac", info));
			QVERIFY(info->is_ring && info->vert_vbo);				// it was drawn
		}
		doc.w->MenuPicked(gui_Undo);								// the selection is saved too
		if (!lines.startsWith("["))
			for (int on : { wet_xplane_1000, wet_xplane_1200, wet_gateway })
			{
				gExportTarget = WED_Export_Target(on);
				validation_error_vector problems;
				WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems);
				const auto count = [&](validate_error_t code, const char * text) { return std::count_if(problems.begin(), problems.end(), [&](const validation_error_t& p) { return p.err_code == code && p.msg.find(text) != string::npos; }); };
				QCOMPARE(count(err_resource_cannot_be_found, "") > 0, lost != "content" && !readable);
				if (fence_of_two) QCOMPARE(int(count(err_gis_poly_linear_feature_at_least_three_points, "")), 1);
				QCOMPARE(int(count(err_gis_poly_linear_feature_at_least_three_points, ".fac file can't be read")), fence_of_two && !readable ? 1 : 0);
				QCOMPARE(int(count(err_gis_poly_linear_feature_at_least_three_points, "or that file has changed")), fence_of_two && readable ? 1 : 0);
				if (fence_of_two) QCOMPARE(int(count(warn_resource_damaged, "test/a.fac")), lost == "content" ? 1 : 0);
				if (fence_of_two && on != wet_gateway) QVERIFY(!WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));		// the exporter would take it for closed
			}
		QCOMPARE(saved(), xml);
		CloseAll();

		lib.reset();
		lib.reset(new ExtraLibrary(files));
		sAlerts.clear();
		Open(doc);
		QVERIFY(doc.d);
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QCOMPARE(is_fence(), QString(QTest::currentDataTag()).startsWith("fence"));
		QCOMPARE(saved(), xml);
	}

	void RunningWEDTests::dsfTextInOrder_data()
	{
		QTest::addColumn<bool>("binary");
		QTest::newRow("text") << false;
		QTest::newRow("binary") << true;
	}
	void RunningWEDTests::dsfTextInOrder()												// a good file comes in as it did before 2026-12-28
	{
		QFETCH(bool, binary);
		const string lines =
			"BEGIN_POLYGON 0 12 2\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT -70.8 41.1\nPOLYGON_POINT -70.8 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 0 13 3\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1 5\nPOLYGON_POINT -70.8 41.1 0\nPOLYGON_POINT -70.8 41.2 39\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 0 14 5\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 255 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nPOLYGON_POINT -70.6 41.2\nEND_WINDING\n"
				"BEGIN_WINDING\nPOLYGON_POINT -70.63 41.12\nPOLYGON_POINT -70.62 41.13\nPOLYGON_POINT -70.62 41.12\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 256 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 1 639 2\nBEGIN_WINDING\nPOLYGON_POINT -70.7 41.1\nPOLYGON_POINT -70.6 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 90 4\nBEGIN_WINDING\nPOLYGON_POINT -70.5 41.1 -70.5 41.1\nPOLYGON_POINT -70.4 41.1 -70.4 41.15\nPOLYGON_POINT -70.4 41.2 -70.4 41.2\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 65535 4\nBEGIN_WINDING\nPOLYGON_POINT -70.5 41.1 0 0\nPOLYGON_POINT -70.4 41.1 1 0\nPOLYGON_POINT -70.4 41.2 1 1\nPOLYGON_POINT -70.5 41.2 0 1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 3 1025 2\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.1\nPOLYGON_POINT -70.2 41.1\nEND_WINDING\nBEGIN_WINDING\nPOLYGON_POINT -70.2 41.1\nPOLYGON_POINT -70.2 41.2\nPOLYGON_POINT -70.3 41.1\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 4 1 2\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.3\nPOLYGON_POINT -70.2 41.3\nPOLYGON_POINT -70.2 41.4\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 5 7 4\nBEGIN_WINDING\nPOLYGON_POINT -70.3 41.5 -70.3 41.5\nPOLYGON_POINT -70.2 41.5 -70.2 41.55\nPOLYGON_POINT -70.2 41.6 -70.2 41.6\nEND_WINDING\nEND_POLYGON\n"
			"BEGIN_SEGMENT 0 1 1 -70.9 41.5 0\nSHAPE_POINT -70.8 41.5 0\nSHAPE_POINT -70.7 41.55 1\nEND_SEGMENT 2 -70.6 41.5 0\nBEGIN_SEGMENT 0 1 2 -70.6 41.5 0\nEND_SEGMENT 3 -70.5 41.5 1\n";
		const vector<string> expect = {
			"WED_Group 'import'",
			"WED_Group 'Facades'",
			"WED_FacadePlacement 'a.fac' height 12",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 0",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 wall 0",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 0",
			"WED_FacadePlacement 'a.fac' height 13 walls",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 5",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 wall 0",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 39",
			"WED_FacadePlacement 'a.fac' height 14 walls",
			"WED_FacadeRing 'Ring'",
			"WED_FacadeNode 'Point 0/0' at -70.900 41.100 wall 1",
			"WED_FacadeNode 'Point 0/1' at -70.800 41.100 lo -70.800 41.050 hi -70.800 41.150 wall 2",
			"WED_FacadeNode 'Point 0/2' at -70.800 41.200 wall 3",
			"WED_Group 'Forests'",
			"WED_ForestPlacement 'a.for' fill 0 density 1.00",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.600 41.200",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.630 41.120",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.620 41.130",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.620 41.120",
			"WED_ForestPlacement 'a.for' fill 1 density 0.00",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_ForestPlacement 'a.for' fill 2 density 0.50",
			"WED_ForestRing 'Ring'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.700 41.100",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.600 41.100",
			"WED_Group 'Lines'",
			"WED_LinePlacement 'a.lin'",
			"WED_SimpleBoundaryNode 'Point 0/0' at -70.300 41.300",
			"WED_SimpleBoundaryNode 'Point 0/1' at -70.200 41.300",
			"WED_SimpleBoundaryNode 'Point 0/2' at -70.200 41.400",
			"WED_Group 'Strings'",
			"WED_StringPlacement 'a.str'",
			"WED_SimpleBezierBoundaryNode 'Point 0/0' at -70.300 41.500",
			"WED_SimpleBezierBoundaryNode 'Point 0/1' at -70.200 41.500 lo -70.200 41.450 hi -70.200 41.550",
			"WED_SimpleBezierBoundaryNode 'Point 0/2' at -70.200 41.600",
			"WED_Group 'Autogen'",
			"WED_AutogenPlacement 'a.ags'",
			"WED_Ring 'Ring'",
			"WED_AutogenNode 'Point 0/0' at -70.300 41.100",
			"WED_AutogenNode 'Point 0/0' at -70.200 41.100",
			"WED_AutogenNode 'Point 0/1' at -70.200 41.200",
			"WED_Group 'Orthophotos'",
			"WED_DrapedOrthophoto 'a.pol'",
			"WED_Ring 'Ring'",
			"WED_TextureNode 'Point 0/0' at -70.500 41.100 uv 0.000 0.000",
			"WED_TextureNode 'Point 0/1' at -70.400 41.100 uv 1.000 0.000",
			"WED_TextureNode 'Point 0/2' at -70.400 41.200 uv 1.000 1.000",
			"WED_TextureNode 'Point 0/3' at -70.500 41.200 uv 0.000 1.000",
			"WED_Group 'Draped Polygons'",
			"WED_PolygonPlacement 'a.pol'",
			"WED_Ring 'Ring'",
			"WED_SimpleBezierBoundaryNode 'Point 0/0' at -70.500 41.100",
			"WED_SimpleBezierBoundaryNode 'Point 0/1' at -70.400 41.100 lo -70.400 41.050 hi -70.400 41.150",
			"WED_SimpleBezierBoundaryNode 'Point 0/2' at -70.400 41.200",
			"WED_Group 'Roads'",
			"WED_RoadNode '1' at -70.900 41.500",
			"WED_RoadNode '2' at -70.600 41.500",
			"WED_RoadEdge 'unnamed entity' type 1 levels 0 0 end -70.667 41.533",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.800 41.500 hi -70.733 41.533",
			"WED_RoadNode '3' at -70.500 41.500",
			"WED_RoadEdge 'unnamed entity' type 1 levels 0 1",
			"WED_Group 'Objects'",
			"WED_ObjPlacement 'one.obj' at -70.995 41.002",
		};
		vector<string> found = ThingsInLines(lines, binary), sorted = expect;
		if (binary)														// it has another order
		{
			std::sort(found.begin(), found.end());
			std::sort(sorted.begin(), sorted.end());
		}
		if (found != sorted) for (auto& thing : found) printf("\t\t\t\"%s\",\n", thing.c_str());
		QCOMPARE(found, sorted);
	}
	void RunningWEDTests::dsfFusedNumbers()
	{
		QVERIFY(FusedLevel(1) < 1);
		auto text = [](bool fused)
		{
			auto level = [&](int l) { return QString::number(fused ? FusedLevel(l) : l, 'g', 17); };
			const auto below = [&](int n) { return QString::number(fused ? std::nextafter(n, 0) : n, 'g', 17); };
			QString lines;
			int node = 1;
			for (int l : { -32768, -100, -2, -1, 0, 1, 2, 3, 7, 32, 33, 100, 32766, 32767 })
			{
				lines += QString("BEGIN_SEGMENT 0 1 %1 -70.9 41.5 %2\nSHAPE_POINT -70.8 41.5 %3\nSHAPE_POINT -70.7 41.55 %4\n").arg(below(node), level(l), level(0), level(1));
				lines += QString("END_SEGMENT %1 -70.6 41.5 %2\n").arg(below(node + 1), level(l));
				node += 2;
			}
			return lines + "BEGIN_POLYGON 0 13 3\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1 " + below(5) + "\nPOLYGON_POINT -70.8 41.1 " + below(1) + "\nPOLYGON_POINT -70.8 41.2 " + below(39) + "\nEND_WINDING\nEND_POLYGON\n";
		};
		const vector<string> found = ThingsInLines(text(true).toStdString()), expect = ThingsInLines(text(false).toStdString());
		QVERIFY(!expect.empty());
		for (size_t n = 0; n < qMin(found.size(), expect.size()); ++n) QCOMPARE(found[n], expect[n]);
		QCOMPARE(found.size(), expect.size());
	}
	void RunningWEDTests::dsfToolFusedNumbers()											// the numbers of nodes in the text of DSFTool
	{
		string text;
		print_funcs_s to = { AddText, &text };
		DSFCallbacks_t cbs;
		DSF2Text_CreateWriterCallbacks(&cbs);
		double from[] = { -70.9, 41.5, FusedLevel(1), std::nextafter(7.0, 0), -70.8, 41.5, FusedLevel(1) }, end[] = { -70.8, 41.5, FusedLevel(2), 4294967295.0, -70.8, 41.5, FusedLevel(1) };
		for (bool curved : { false, true })
		{
			cbs.BeginSegment_f(0, 1, from, curved, &to);
			cbs.EndSegment_f(end, curved, &to);
		}
		const string plain = "BEGIN_SEGMENT 0 1 7 -70.900000000 41.500000000 1.000000000\nEND_SEGMENT 4294967295 -70.800000000 41.500000000 2.000000000\n",
			curve = "BEGIN_SEGMENT_CURVED 0 1 7 -70.900000000 41.500000000 1.000000000 -70.800000000 41.500000000 1.000000000\n"
				"END_SEGMENT_CURVED 4294967295 -70.800000000 41.500000000 2.000000000 -70.800000000 41.500000000 1.000000000\n";
		QCOMPARE(text, plain + curve);
	}

	void RunningWEDTests::dsfUnknownNumbers_data()										// they had no name in the file, and Save crashed. Known ones stay.
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<int>("number");
		const QString points = "POLYGON_POINT -70.99 41.1%1\nPOLYGON_POINT -70.98 41.1%1\nPOLYGON_POINT -70.98 41.2%1\nEND_WINDING\nEND_POLYGON";
		for (auto& [param, fill] : { pair(255, 0), pair(511, 1), pair(767, 2), pair(768, 0), pair(1000, 0), pair(65535, 0) })
			QTest::addRow("forest %d", param) << QString("BEGIN_POLYGON 1 %1 2\nBEGIN_WINDING\n").arg(param) + points.arg("") << fill;
		for (auto& [text, wall] : { pair("0", 0), pair("39", 39), pair("38.9", 39), pair("39.9", 0), pair("-0.4", 0), pair("40", 0), pair("-1", 0), pair("-5", 0), pair("2000000000", 0), pair("1e300", 0), pair("-1e300", 0), pair("nan", 0) })
		{
			QTest::addRow("wall %s", text) << "BEGIN_POLYGON 0 10 3\nBEGIN_WINDING\n" + points.arg(QString(" ") + text) << wall;
			QTest::addRow("wall %s, curves", text) << "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n" + points.arg(QString(" ") + text + " -70.95 41.15") << wall;
		}
	}
	void RunningWEDTests::dsfUnknownNumbers()
	{
		QFETCH(QString, lines);
		QFETCH(int, number);
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, lines.toStdString());
		QVERIFY(in);
		WED_ForestPlacement * forest = FindKind<WED_ForestPlacement>(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(!forest != !facade);
		if (forest) QCOMPARE(forest->GetFillMode(), number);
		if (facade)
		{
			QVERIFY(facade->HasCustomWalls());
			QCOMPARE(facade->GetNthChild(0)->CountChildren(), 3);
			for (int n = 0; n < 3; ++n) QCOMPARE(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType(), number);
		}
		QVERIFY(doc.d->Save());
		QFile file(QString::fromStdString(doc.File()));
		QVERIFY(file.open(QIODevice::ReadOnly));
		QVERIFY(file.readAll().trimmed().endsWith("</doc>"));
	}

	void RunningWEDTests::dsfBadNumbers_data()											// the item is left out and counted once, the rest comes in
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("same");								// a text that gives the same
		QTest::addColumn<QString>("told");
		const QString ring = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\n";
		struct { const char * name; QString lines; const char * good; const char * told; } kinds[] = {
			{ "object, longitude", "OBJECT 0 %1 41.1 90", "-70.99", "1 object" },
			{ "object, latitude", "OBJECT 0 -70.99 %1 90", "41.1", "1 object" },
			{ "object, heading", "OBJECT 0 -70.99 41.1 %1", "90", "1 object" },
			{ "object, MSL", "OBJECT_MSL 0 -70.99 41.1 %1 90", "5", "1 object" },
			{ "object, AGL", "OBJECT_AGL 0 -70.99 41.1 %1 90", "5", "1 object" },
			{ "forest, longitude", "BEGIN_POLYGON 1 255 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT %1 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON", "-70.99", "1 polygon" },
			{ "facade, latitude", "BEGIN_POLYGON 0 10 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 %1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON", "41.1", "1 polygon" },
			{ "facade, handle", "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 1 -70.99 41.1\nPOLYGON_POINT -70.98 41.1 1 %1 41.12\nPOLYGON_POINT -70.98 41.2 1 -70.98 41.2\nEND_WINDING\nEND_POLYGON", "-70.97", "1 polygon" },
			{ "line, last point", "BEGIN_POLYGON 4 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 %1\nEND_WINDING\nEND_POLYGON", "41.2", "1 polygon" },
			{ "string, handle", "BEGIN_POLYGON 5 5 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 %1\nPOLYGON_POINT -70.98 41.1 -70.98 41.1\nEND_WINDING\nEND_POLYGON", "41.12", "1 polygon" },
			{ "autogen, second piece", "BEGIN_POLYGON 3 768 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.98 41.2\nPOLYGON_POINT %1 41.1\nEND_WINDING\nEND_POLYGON", "-70.99", "1 polygon" },
			{ "polygon, handle", "BEGIN_POLYGON 2 90 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 41.1\nPOLYGON_POINT -70.98 41.1 -70.97 %1\nPOLYGON_POINT -70.98 41.2 -70.98 41.2\nEND_WINDING\nEND_POLYGON", "41.12", "1 polygon" },
			{ "texture", "BEGIN_POLYGON 2 65535 4\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 0 0\nPOLYGON_POINT -70.98 41.1 %1 0\nPOLYGON_POINT -70.98 41.2 1 1\nPOLYGON_POINT -70.99 41.2 0 1\nEND_WINDING\nEND_POLYGON", "1", "1 polygon" },
			{ "texture, handle", "BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 -70.99 41.1 0 0 0 0\nPOLYGON_POINT -70.98 41.1 -70.98 41.1 1 0 1 %1\nPOLYGON_POINT -70.98 41.2 -70.98 41.2 1 1 1 1\nPOLYGON_POINT -70.99 41.2 -70.99 41.2 0 1 0 1\nEND_WINDING\nEND_POLYGON", "0", "1 polygon" },
			{ "road, longitude", "BEGIN_SEGMENT 0 0 1 %1 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0", "-70.99", "1 road" },
			{ "road, shape point", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nSHAPE_POINT -70.985 %1 0\nEND_SEGMENT 2 -70.98 41.1 0", "41.1", "1 road" },
			{ "road, shape point's level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nSHAPE_POINT -70.985 41.11 %1\nEND_SEGMENT 2 -70.98 41.1 0", "0", "1 road" },
			{ "road, end", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 %1 0", "41.1", "1 road" },
			{ "road, first level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 %1\nEND_SEGMENT 2 -70.98 41.1 0", "3", "1 road" },
			{ "road, last level", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 %1", "-2", "1 road" },
			{ "road, first node", "BEGIN_SEGMENT 0 0 %1 -70.99 41.1 0\nEND_SEGMENT 2 -70.98 41.1 0", "4294967295", "1 road" },
			{ "road, last node", "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\nEND_SEGMENT %1 -70.98 41.1 0", "2", "1 road" },
			{ "exclusion zone", "PROPERTY sim/exclude_obj -70.99/%1/-70.98/41.2", "41.1", "1 exclusion zone" },
			{ "exclusion polygon", "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2/-70.99/41.1/%1/41.1/-70.98/41.2", "-70.98", "1 exclusion zone" },
		};
		for (auto& k : kinds)
		{
			QTest::addRow("%s, good", k.name) << k.lines.arg(k.good) << k.lines.arg(k.good) + "\n" << "";
			for (const char * bad : { "nan", "inf", "1e10", "-1e300", "abc" }) QTest::addRow("%s %s", k.name, bad) << k.lines.arg(bad) << "" << k.told;
		}
		const QString begin = "BEGIN_SEGMENT 0 0 1 -70.99 41.1 0\n", end = "END_SEGMENT 2 -70.98 41.1 0\n", type = "BEGIN_SEGMENT 0 %1 1 -70.99 41.1 0\n" + end;
		QTest::newRow("subtype 0") << type.arg(0) << type.arg(0) << "";
		QTest::newRow("subtype 255") << type.arg(255) << type.arg(255) << "";
		QTest::newRow("subtype 256") << type.arg(256) << "" << "1 road";						// the export to a DSF hit an assert
		QTest::newRow("subtype -2^31") << type.arg("-2147483648") << "" << "1 road";			// Save never ended
		QTest::newRow("subtype -1") << type.arg(-1) << "" << "1 road";
		QTest::newRow("height 5000000") << "OBJECT_MSL 0 -70.9 41.1 5000000 0" << "" << "1 object";		// Save wrote 289&.00
		QTest::newRow("on the edge") << "OBJECT 0 180 -90 360\nOBJECT 0 -180 90 -360\nOBJECT_MSL 0 -70.9 41.1 -430.5 0" << "OBJECT 0 180 -90 360\nOBJECT 0 -180 90 -360\nOBJECT_MSL 0 -70.9 41.1 -430.5 0" << "";
		QTest::newRow("over the edge") << "OBJECT 0 180.1 0 0\nOBJECT 0 0 -90.1 0\nOBJECT 0 0 0 1000001" << "" << "3 objects";
		// Lines with too few or too many numbers
		QTest::newRow("no numbers") << "OBJECT\nOBJECT_MSL\nOBJECT_AGL" << "" << "3 objects";
		QTest::newRow("no heading") << "OBJECT 0 -70.99 41.1" << "" << "1 object";
		QTest::newRow("no type") << "OBJECT_MSL x -70.99 41.1 5 90" << "" << "1 object";
		QTest::newRow("begin of a polygon") << "BEGIN_POLYGON 1 x 2\n" + ring + "END_POLYGON" << "" << "1 polygon";
		QTest::newRow("only the begin of a polygon") << "BEGIN_POLYGON" << "" << "1 polygon";
		QTest::newRow("point with one number") << "BEGIN_POLYGON 1 255 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.99\nEND_WINDING\nEND_POLYGON" << "" << "1 polygon";
		QTest::newRow("points with too many numbers") << "BEGIN_POLYGON 0 9 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 3\nPOLYGON_POINT -70.98 41.1 3\nPOLYGON_POINT -70.98 41.2 3\nEND_WINDING\nEND_POLYGON" << "" << "1 polygon";
		QTest::newRow("points outside") << "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON\nPOLYGON_POINT x\nSHAPE_POINT" << "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON" << "2 points";
		QTest::newRow("begin of a road") << "BEGIN_SEGMENT 0 0 1 -70.99 41.1\n" + end << "" << "1 road";
		QTest::newRow("end of a road") << begin + "END_SEGMENT 2" << "" << "1 road";
		QTest::newRow("end of a road, then another") << begin + "END_SEGMENT\n" + begin + end << begin + end << "1 road";
		QTest::newRow("shape point") << begin + "SHAPE_POINT -70.985\n" + end << "" << "1 road";
		QTest::newRow("three faults in a road") << "BEGIN_SEGMENT 0 0 nan nan 41.1 0\nSHAPE_POINT -70.985\nEND_SEGMENT" << "" << "1 road";
		QTest::newRow("end of a curved road") << "BEGIN_SEGMENT_CURVED 0 0 1 -70.99 41.1 0 -70.99 41.1 0\nEND_SEGMENT_CURVED 2 -70.98 41.1 0 -70.98 41.1 0" << "" << "1 road";		// nothing writes them
		QTest::newRow("exclusion zone with three numbers") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98" << "" << "1 exclusion zone";
		QTest::newRow("exclusion polygon with two points") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2/-70.99/41.1/-70.98/41.2" << "" << "1 exclusion zone";
		const QString zone = "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2", area = zone + "/-70.99/41.1/-70.98/41.1/-70.98/41.2";
		for (const char * behind : { " x", " comment", "x", "comment", "/", " 5 6" })
		{
			QTest::addRow("exclusion zone, then '%s'", behind) << zone + behind << zone << "";
			QTest::addRow("exclusion polygon, then '%s'", behind) << area + behind << area << "";
		}
		QTest::newRow("exclusion zone, then blanks") << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2        # here" << "PROPERTY sim/exclude_obj -70.99/41.1/-70.98/41.2" << "";
		// Not our business
		QTest::newRow("other lines") << "# OBJECT\nHELLO 1\nOBJECTS\nFILTER\nPATCH_VERTEX 1\nBEGIN_PATCH\nBEGIN_PRIMITIVE\nRASTER_DATA\nDIVISIONS\n\nPROPERTY" << "" << "";
	}
	void RunningWEDTests::dsfBadNumbers()												// what comes in can be saved and opened again
	{
		QFETCH(QString, lines);
		QFETCH(QString, same);
		QFETCH(QString, told);
		const vector<string> expect = ThingsInGoodLines(same.toStdString());
		QVERIFY(!expect.empty());
		Doc doc = NewDoc();
		DSF_LeftOut left_out;
		WED_Thing * in = ImportLines(doc, lines.toStdString(), false, &left_out);
		QVERIFY(in);
		vector<string> found, again;
		AddThings(in, found);
		QVERIFY(doc.d->Save() && doc.d->Save());						// twice, so the backup has it too
		QVERIFY(sAlerts.isEmpty());
		CloseAll();
		Open(doc);
		QVERIFY(doc.d && sAlerts.isEmpty());
		QVERIFY(in = doc.Find("import"));
		AddThings(in, again);
		QCOMPARE(again, found);
		QCOMPARE(found, expect);
		QCOMPARE(left_out.Text(), told.isEmpty() ? string() : "Some items could not be imported: " + told.toStdString() + ".\nWED_Log.txt has the details.");
	}

	void RunningWEDTests::dsfUnreadPolygonIsLoggedOnce()									// it has no type that could be undefined
	{
		Doc doc = NewDoc();
		FILE * log = tmpfile();
		QVERIFY(log);
		{
			auto back = qScopeGuard([before = std::exchange(gLogFile, log)] { gLogFile = before; });
			QVERIFY(ImportLines(doc, "BEGIN_POLYGON 0 x 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\nEND_POLYGON\nBEGIN_POLYGON 999 0 2\nEND_POLYGON"));
		}
		rewind(log);
		QByteArray text(1 << 16, 0);
		text.truncate(fread(text.data(), 1, text.size(), log));
		fclose(log);
		QVERIFY2(text.contains("This line can't be read: BEGIN_POLYGON 0 x 2"), text);
		QCOMPARE(text.count("Polygon of undefined type"), 1);
		QVERIFY2(text.contains("Polygon of undefined type 999 skipped"), text);
	}

	void RunningWEDTests::dsfHeadings_data()
	{
		QTest::addColumn<QString>("in");
		QTest::addColumn<double>("out");
		for (auto [in, out] : { std::pair("0", 0.0), { "90.5", 90.5 }, { "360", 360.0 }, { "360.5", 0.5 }, { "-90", 270.0 }, { "-360", 0.0 }, { "725", 5.0 }, { "-1000000", 80.0 } }) QTest::newRow(in) << in << out;
	}
	void RunningWEDTests::dsfHeadings()
	{
		QFETCH(QString, in);
		QFETCH(double, out);
		Doc doc = NewDoc();
		DSF_LeftOut left_out;
		WED_Thing * group = ImportLines(doc, "OBJECT 0 -70.99 41.1 " + in.toStdString(), false, &left_out);
		QVERIFY(group);
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(group, back_inserter(objects));
		QCOMPARE(int(objects.size()), 2);
		QCOMPARE(objects[0]->WED_GISPoint_Heading::GetHeading(), out);
		QCOMPARE(left_out.Text(), string());
	}

	void RunningWEDTests::dsfRoadWithCurves()											// before its last side. The end was read before it was there.
	{
		const vector<string> found = ThingsInLines("BEGIN_SEGMENT 0 3 1 -70.9 41.5 1\nSHAPE_POINT -70.85 41.55 1\nSHAPE_POINT -70.8 41.5 0\nSHAPE_POINT -70.77 41.45 1\nSHAPE_POINT -70.73 41.45 1\nSHAPE_POINT -70.7 41.5 0\nEND_SEGMENT 2 -70.6 41.5 2");
		QCOMPARE(found, vector<string>({
			"WED_Group 'import'",
			"WED_Group 'Roads'",
			"WED_RoadNode '1' at -70.900 41.500",
			"WED_RoadNode '2' at -70.600 41.500",
			"WED_RoadEdge 'unnamed entity' type 3 levels 1 2 start -70.867 41.533",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.800 41.500 lo -70.833 41.533 hi -70.770 41.450",
			"WED_SimpleBezierBoundaryNode 'shape point' at -70.700 41.500 lo -70.730 41.450",
			"WED_Group 'Objects'",
			"WED_ObjPlacement 'one.obj' at -70.995 41.002",
		}));
	}

	void RunningWEDTests::dsfShortNames()												// GetObj looks at the third character from the end
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "OBJECT_DEF o\nOBJECT_DEF ob\nOBJECT 1 -70.99 41.1 0\nOBJECT 2 -70.98 41.1 0");
		QVERIFY(in);
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(in, back_inserter(objects));
		QCOMPARE(int(objects.size()), 3);
		const XObj8 * obj = nullptr;
		for (const char * name : { "", "o", "ob", "obj" }) QVERIFY(!WED_GetResourceMgr(doc.d)->GetObj(name, obj));
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-71, 41, -70.9, 41.3);
		doc.w->UpdateNow();
		QVERIFY(doc.d->Save());
	}

	void RunningWEDTests::dsfDoubledPointsTakeTheFirst()									// if points at the same place have different walls or texture coordinates
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.9 41.1 4 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.75 41.1\nPOLYGON_POINT -70.8 41.1 5 -70.8 41.1\nPOLYGON_POINT -70.8 41.1 6 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\n"
			"END_WINDING\nEND_POLYGON\n"
			"BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.7 41.1 -70.7 41.1 0 0 0 0\nPOLYGON_POINT -70.6 41.1 -70.6 41.1 1 0 1 0\nPOLYGON_POINT -70.6 41.1 -70.6 41.1 2 0 1 0\nPOLYGON_POINT -70.6 41.2 -70.6 41.2 1 1 1 1\nPOLYGON_POINT -70.7 41.2 -70.7 41.2 0 1 0 1\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(facade && facade->GetNthChild(0)->CountChildren() == 3);
		vector<int> walls;
		for (int n = 0; n < 3; ++n) walls.push_back(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType());
		QCOMPARE(walls, vector<int>({ 1, 2, 3 }));
		WED_DrapedOrthophoto * ortho = FindKind<WED_DrapedOrthophoto>(in);
		QVERIFY(ortho && ortho->GetNthChild(0)->CountChildren() == 4);
		Bbox2 used;														// of the texture. Its corners get their coordinates from this.
		ortho->GetSubTexture(used);
		QCOMPARE(QString("%1 %2 %3 %4").arg(used.xmin()).arg(used.ymin()).arg(used.xmax()).arg(used.ymax()), QString("0 0 1 1"));
	}

	// Two points of a polygon with curves can be at the same place, and different ones can have the same wall or texture coordinates.
	// Walls and texture coordinates stay with their points. Until 2026-12-28 they went by their own values, see "Before".
	void RunningWEDTests::dsfTextDoubledWalls()
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 0 10 5\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.9 41.1 1 -70.9 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.75 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.1\nPOLYGON_POINT -70.8 41.1 2 -70.8 41.15\nPOLYGON_POINT -70.8 41.2 3 -70.8 41.2\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_FacadePlacement * facade = FindKind<WED_FacadePlacement>(in);
		QVERIFY(facade && facade->GetNthChild(0)->CountChildren() == 3);
		vector<int> walls;
		for (int n = 0; n < 3; ++n) walls.push_back(dynamic_cast<WED_FacadeNode *>(facade->GetNthChild(0)->GetNthChild(n))->GetWallType());
		QCOMPARE(walls, vector<int>({ 1, 2, 3 }));						// Before: 1, 1, 2
		const auto split = dynamic_cast<IGISPoint_Bezier *>(facade->GetNthChild(0)->GetNthChild(1));	// it had three lines
		Point2 lo, hi;
		QVERIFY(split->IsSplit() && split->GetControlHandleLo(gis_Geo, lo) && split->GetControlHandleHi(gis_Geo, hi));
		QVERIFY(fabs(lo.x() + 70.85) < 1e-9 && fabs(lo.y() - 41.1) < 1e-9 && fabs(hi.x() + 70.8) < 1e-9 && fabs(hi.y() - 41.15) < 1e-9);
	}

	void RunningWEDTests::dsfTextDoubledTextures()
	{
		Doc doc = NewDoc();
		WED_Thing * in = ImportLines(doc, "BEGIN_POLYGON 2 65535 8\nBEGIN_WINDING\n"
			"POLYGON_POINT -70.9 41.1 -70.9 41.1 0 0 0 0\nPOLYGON_POINT -70.8 41.1 -70.8 41.1 1 0 1 0\nPOLYGON_POINT -70.8 41.2 -70.8 41.2 1 0 1 0\nPOLYGON_POINT -70.9 41.2 -70.9 41.2 0 1 0 1\n"
			"END_WINDING\nEND_POLYGON");
		QVERIFY(in);
		WED_DrapedOrthophoto * ortho = FindKind<WED_DrapedOrthophoto>(in);
		QVERIFY(ortho && ortho->GetNthChild(0)->CountChildren() == 4);
		QStringList at;
		for (int n = 0; n < 4; ++n)
		{
			Point2 p;
			dynamic_cast<IGISPoint *>(ortho->GetNthChild(0)->GetNthChild(n))->GetLocation(gis_UV, p);
			at << QString("%1 %2").arg(p.x(), 0, 'g', 17).arg(p.y(), 0, 'g', 17);
		}
		Bbox2 used;														// of the texture
		ortho->GetSubTexture(used);
		at << QString("%1 %2 %3 %4").arg(used.xmin(), 0, 'g', 17).arg(used.ymin(), 0, 'g', 17).arg(used.xmax(), 0, 'g', 17).arg(used.ymax(), 0, 'g', 17);
		// WED_DrapedOrthophoto::Redrape spreads what all of them cover over the four corners
		QCOMPARE(at.join(", "), QString("0 0, 1 0, 1 1, 0 1, 0 0 1 1"));
	}

	void RunningWEDTests::dsfRoadFromShapePoint()										// in a binary DSF: its first point has no number of a node
	{
		const QTemporaryDir dir;
		const string txt = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("in.dsf").toStdString();
		QFile file(QString::fromStdString(txt));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nNETWORK_DEF test/roads.net\n"
			"BEGIN_SEGMENT 0 0 0 -70.9 41.1 0\nEND_SEGMENT 2 -70.8 41.1 0\n");
		file.close();
		QVERIFY(Text2DSF(txt.c_str(), dsf.c_str()));
		Doc doc = NewDoc();
		WED_Thing * wrl = WED_GetWorld(doc.d);
		wrl->StartOperation("Import DSF");
		const int result = DSF_Import(dsf.c_str(), wrl);
		wrl->CommitOperation();
		QCOMPARE(result, int(dsf_ErrOK));
		QVERIFY(!FindKind<WED_RoadEdge>(wrl));
	}

	void RunningWEDTests::dsfLeftOutIsTold_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("told");								// empty: nothing
		const QString points = "POLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\n", ring = "BEGIN_WINDING\n" + points + "END_WINDING\n",
			good = "BEGIN_POLYGON 1 255 2\n" + ring + "END_POLYGON\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nSHAPE_POINT -70.985 41 0\nEND_SEGMENT 2 -70.98 41 0\n";
		auto left_out = [](const char * what) { return QString("Some items could not be imported: %1.\n").arg(what); };
		const QString one_forest = "1 forest has an unknown fill. It was imported as an area.\n", one_facade = "1 facade has unknown walls. They were set to Wall 1.\n",
			forest = "BEGIN_POLYGON 1 1000 2\n" + ring + "END_POLYGON\n", one = "BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 40\nEND_WINDING\n",
			facade = "BEGIN_POLYGON 0 9 3\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1 40\nPOLYGON_POINT -70.98 41.1 3\nPOLYGON_POINT -70.98 41.2 -1\nEND_WINDING\nEND_POLYGON\n";
		QTest::newRow("nothing") << good << "";
		QTest::newRow("raster") << good + "RASTER_DEF elevation\nRASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 nowhere.raw" << "";
		QTest::newRow("object") << good + "OBJECT 7 -70.99 41.1 0" << left_out("1 object");
		QTest::newRow("roads") << good + "END_SEGMENT 2 -70.98 41 0\nBEGIN_SEGMENT 5 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nBEGIN_SEGMENT 0 0 1 -70.99 41 0" << left_out("4 roads");
		QTest::newRow("polygons") << "BEGIN_POLYGON 77 0 2\n" + ring + "END_POLYGON\nBEGIN_POLYGON 1 0 2\nEND_POLYGON\nBEGIN_POLYGON 2 65535 2\n" + ring + "END_POLYGON\n" + good << left_out("3 polygons");
		QTest::newRow("points") << good + points + "SHAPE_POINT -70.98 41 0" << left_out("4 points");
		QTest::newRow("points between rings") << "BEGIN_POLYGON 1 255 2\n" + ring + "POLYGON_POINT -70.98 41.2\nEND_POLYGON" << left_out("1 point");
		QTest::newRow("a polygon without its end stays") << "BEGIN_POLYGON 1 255 2\n" + ring + good << "";
		QTest::newRow("one fault: the start of a road") << good + "SHAPE_POINT -70.99 41 0\nSHAPE_POINT -70.985 41 0\nEND_SEGMENT 2 -70.98 41 0" << left_out("1 road");
		QTest::newRow("shape points, then a road") << "SHAPE_POINT -70.98 41 0\n" + good + "END_SEGMENT 2 -70.98 41 0" << left_out("1 road, 1 point");
		QTest::newRow("one fault: the start of a ring") << "BEGIN_POLYGON 1 255 2\n" + points + "END_WINDING\nEND_POLYGON\n" + good << left_out("1 polygon");
		QTest::newRow("rings of one point") << "BEGIN_POLYGON 0 9 3\n" + one + "END_POLYGON\nBEGIN_POLYGON 1 1000 2\n" + QString("BEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\nEND_POLYGON\n") << left_out("2 polygons");
		QTest::newRow("holes of one point") << "BEGIN_POLYGON 2 0 2\n" + ring + QString("BEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\n").repeated(2) + "END_POLYGON" << left_out("2 rings");
		QTest::newRow("autogen in pieces, one of one point") << "BEGIN_POLYGON 3 768 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nEND_WINDING\n" + ring + "END_POLYGON" << "";	// some real files have it
		QTest::newRow("autogen, one point elsewhere") << "BEGIN_POLYGON 3 768 2\n" + ring + "BEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 ring");
		QTest::newRow("autogen of one point") << "BEGIN_POLYGON 3 768 2\nBEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 polygon");
		QTest::newRow("one tree") << "BEGIN_POLYGON 1 767 2\nBEGIN_WINDING\nPOLYGON_POINT -70.985 41.11\nEND_WINDING\nEND_POLYGON" << left_out("1 polygon");		// WED_Repair would take it out later
		QTest::newRow("forest") << forest << one_forest;
		QTest::newRow("forests") << forest + forest << "2 forests have an unknown fill. They were imported as areas.\n";
		QTest::newRow("walls") << facade << one_facade;
		QTest::newRow("facades") << facade + facade + facade << "3 facades have unknown walls. They were set to Wall 1.\n";
		QTest::newRow("walls, a forest and an object") << facade + forest + "OBJECT 7 -70.99 41.1 0" << left_out("1 object") + one_forest + one_facade;
	}
	void RunningWEDTests::dsfLeftOutIsTold()												// once for all files, after the command
	{
		QFETCH(QString, lines);
		QFETCH(QString, told);
		const QTemporaryDir dir;
		auto files = qScopeGuard([] { sFilesAnswer.clear(); });
		for (const char * name : { "a.txt", "b.txt" })
		{
			QFile file(dir.filePath(name));
			QVERIFY(file.open(QIODevice::WriteOnly));
			file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nOBJECT_DEF test/a/one.obj\nNETWORK_DEF test/roads.net\n"
				"POLYGON_DEF test/a.fac\nPOLYGON_DEF test/a.for\nPOLYGON_DEF test/a.pol\nPOLYGON_DEF test/a.agb\n");
			if (*name == 'a') file.write(lines.toUtf8() + "\n");
			sFilesAnswer << file.fileName();
		}
		Doc doc = NewDoc();
		QCOMPARE(NewSteps(doc, [&] { WED_DoImportDSF(doc.d); }), QStringList("Import DSF"));
		QCOMPARE(sAlerts, told.isEmpty() ? QStringList() : QStringList(told + "WED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void RunningWEDTests::sceneryLeftOutIsToldOnce()										// each DSF is read once for each airport and once more
	{
		const QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkpath("Earth nav data/+40-080"));
		QFile apt(dir.filePath("Earth nav data/apt.dat")), txt(dir.filePath("in.txt"));
		QVERIFY(apt.open(QIODevice::WriteOnly) && txt.open(QIODevice::WriteOnly));
		const char * ends[] = { "100 45.00 1 0 0.25 0 2 0 09 41.10000000 -070.90000000 0 0 1 0 0 0 27 41.10000000 -070.88000000 0 0 1 0 0 0\n\n",
			"100 45.00 1 0 0.25 0 2 0 09 41.50000000 -070.50000000 0 0 1 0 0 0 27 41.50000000 -070.48000000 0 0 1 0 0 0\n\n" };
		apt.write(QByteArray("I\n1100 Version\n\n1 100 0 0 XTSA A Field\n") + ends[0] + "1 100 0 0 XTSB B Field\n" + ends[1] + "99\n");
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nPROPERTY sim/filter/aptid XTSA\nPROPERTY sim/filter/aptid XTSB\nPROPERTY sim/exclude_obj -70.99/nan/-70.98/41.2\nPOLYGON_DEF test/a.for\n");
		for (int filter : { 0, 1, -1 })
			txt.write("FILTER " + QByteArray::number(filter) + "\nBEGIN_POLYGON 0 1000 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON\n");
		apt.close();
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), dir.filePath("Earth nav data/+40-080/+41-071.dsf").toUtf8()));
		Doc doc = NewDoc();
		auto folder = qScopeGuard([] { sFolderAnswer.clear(); });
		sFolderAnswer = dir.path().toStdString() + "/";
		WED_DoImportScenery(doc.d);
		QCOMPARE(Airports(doc), QStringList({ "XTSA", "XTSB" }));
		QCOMPARE(sAlerts, QStringList("Some items could not be imported: 1 exclusion zone.\n3 forests have an unknown fill. They were imported as areas.\nWED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void RunningWEDTests::importAtOpeningLeftOut()										// a package that has only exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const QDir folder(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "Earth nav data")));
		QVERIFY(folder.mkpath("+40-080"));
		QFile apt(folder.filePath("apt.dat")), txt(folder.filePath("in.txt"));
		QVERIFY(apt.open(QIODevice::WriteOnly) && txt.open(QIODevice::WriteOnly));
		apt.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n100 30.00 1 0 0.25 0 0 0 09 41.1 -71.0 0 0 1 0 0 0 27 41.1 -70.98 0 0 1 0 0 0\n99\n");
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nPOLYGON_DEF test/a.for\n"
			"BEGIN_POLYGON 0 1000 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON\n");
		apt.close();
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), folder.filePath("+40-080/+41-071.dsf").toUtf8()));
		gPackageMgr->Rescan();
		sAnswers = { 1 };
		Open(doc);
		QVERIFY(doc.d && FindKind<WED_ForestPlacement>(WED_GetWorld(doc.d)));
		QCOMPARE(sAlerts, QStringList("1 forest has an unknown fill. It was imported as an area.\nWED_Log.txt has the details."));
	}

	void RunningWEDTests::sceneryWithDamagedDSF_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "at opening", "from another folder", "from its own folder", "from its own folder, by name", "from Earth nav data itself", "from Earth nav data itself, in capitals", "from another folder, many" })
			QTest::newRow(how) << how;
	}
	void RunningWEDTests::sceneryWithDamagedDSF()										// the good files are imported, and the user is told of the others, as the next export can be the end of them
	{
		QFETCH(QString, how);
		Doc doc;
		const bool at_opening = how == "at opening", own = !how.startsWith("from another folder"), many = how.endsWith("many");
		if (at_opening) doc.name = NewPackage();
		else			doc = NewDoc();
		const string source = own ? doc.name : NewPackage();
		const QDir folder(QString::fromStdString(gPackageMgr->ComputePath(source, "Earth nav data")));
		QVERIFY(folder.mkpath("+40-080"));
		auto write = [&](const char * name, const QByteArray& text)
		{
			QFile f(folder.filePath(name));
			return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
		};
		RawDSF good;
		QVERIFY(write("apt.dat", "I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n100 30.00 1 0 0.25 0 0 0 09 41.1 -71.0 0 0 1 0 0 0 27 41.1 -70.98 0 0 1 0 0 0\n"
			"\n1 10 0 0 XTSU Test 2\n100 30.00 1 0 0.25 0 0 0 09 41.2 -71.0 0 0 1 0 0 0 27 41.2 -70.98 0 0 1 0 0 0\n99\n"));
		const QByteArray damaged = good.All().chopped(17), other = "XPLNEDSF" + Packed(2) + good.All().mid(12);
		QVERIFY(write("+40-080/+41-071.dsf", good.All()) && write("+40-080/+41-072.dsf", damaged) && write("+40-080/+41-073.dsf", other));
		if (many)
		{
			for (int n = 74; n < 84; ++n) QVERIFY(write(qPrintable(QString("+40-080/+41-0%1.dsf").arg(n)), damaged));
			QVERIFY(write("in.txt", "PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nPOLYGON_DEF test/a.for\n"
				"BEGIN_POLYGON 0 1000 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41.1\nPOLYGON_POINT -70.98 41.1\nPOLYGON_POINT -70.98 41.2\nEND_WINDING\nEND_POLYGON\n"));
			QVERIFY(Text2DSF(folder.filePath("in.txt").toUtf8(), folder.filePath("+40-080/+41-070.dsf").toUtf8()));
		}
		gPackageMgr->Rescan();
		auto cancelled = qScopeGuard([] { sFolderAnswer.clear(); gFileStepHook = nullptr; });
		if (at_opening)
		{
			sAnswers = { 1 };
			Open(doc);
		}
		else
		{
			sFolderAnswer = gPackageMgr->ComputePath(source, "");
			while (!sFolderAnswer.empty() && strchr("/\\", sFolderAnswer.back())) sFolderAnswer.pop_back();
			if (how.contains("itself")) sFolderAnswer += DIR_STR "Earth nav data";
			if (how.endsWith("in capitals"))							// Windows and macOS find it like that too
			{
				const QString real = QString::fromStdString(sFolderAnswer), capitals = real.chopped(14) + "EARTH NAV DATA";
				if (!QFileInfo::exists(capitals)) QVERIFY(QFile::link(real, capitals));		// on Linux
				sFolderAnswer = capitals.toStdString();
			}
			if (how.endsWith("by name"))								// a drive without file numbers, and the picker gives the name in capitals
			{
				gFileStepHook = [](const char * step, const char *) { return !strcmp(step, "id"); };
				const QString real = QString::fromStdString(sFolderAnswer), name = QFileInfo(real).fileName();
				const QString capitals = real.chopped(name.size()) + name.toUpper();
				QVERIFY(capitals != real);
				if (!QFileInfo::exists(capitals)) QVERIFY(QFile::link(real, capitals));		// on Linux
				sFolderAnswer = capitals.toStdString();
			}
			gApplication->MenuPicked(doc.w, wed_ImportScenery);
		}
		QVERIFY(doc.d && doc.Find("Test 2"));
		QVERIFY(FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)));
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlertsInCommand.isEmpty(), "The message came while a command was open");
		const QString told = QDir::fromNativeSeparators(sAlerts[0]);
		QVERIFY2(told.startsWith(QString("%1 files could not be imported as a DSF:\n").arg(many ? 12 : 2)), qPrintable(told));
		QCOMPARE(told.contains("\nand 2 more\n\n1 forest has an unknown fill. It was imported as an area.\nWED_Log.txt has the details."), many);
		QVERIFY2(told.count(".dsf (") == (many ? 10 : 2) && told.contains("/+41-072.dsf (dsf_ErrBadAtom)\n") && told.contains("/+41-073.dsf (dsf_ErrBadVersion)\n"), qPrintable(told));
		QCOMPARE(told.contains("Exporting this package can replace them."), own);
		QVERIFY(ReadAll(folder.filePath("+40-080/+41-072.dsf").toStdString()) == damaged);
	}

	void RunningWEDTests::importRoadsLeftOut_data()
	{
		QTest::addColumn<QString>("lines");
		QTest::addColumn<QString>("told");
		const QString good = "BEGIN_SEGMENT 0 0 1 -70.9 41.1 0\nEND_SEGMENT 2 -70.8 41.1 0\n", bad = "BEGIN_SEGMENT 7 0 1 %1 41.1 0\nEND_SEGMENT 2 %2 41.1 0\n", stray = "BEGIN_SEGMENT 0 0 0 %1 41.1 0\nEND_SEGMENT 2 %2 41.1 0\n";
		QTest::newRow("nothing") << good << "";
		QTest::newRow("undefined type") << good + bad.arg("-70.9", "-70.8") << "Some items could not be imported: 1 road.\nWED_Log.txt has the details.";
		QTest::newRow("undefined type, not in the zone") << good + bad.arg("-70.3", "-70.2") << "";
		QTest::newRow("no start") << good + stray.arg("-70.9", "-70.8") << "Some items could not be imported: 1 road.\nWED_Log.txt has the details.";		// see dsfRoadFromShapePoint
		QTest::newRow("no start, not in the zone") << good + stray.arg("-70.3", "-70.2") << "";
		QTest::newRow("polygon of undefined type") << good + "BEGIN_POLYGON 7 1 2\nBEGIN_WINDING\nPOLYGON_POINT -70.9 41.1\nPOLYGON_POINT -70.8 41.1\nEND_WINDING\nEND_POLYGON\n" << "";
	}
	void RunningWEDTests::importRoadsLeftOut()											// from the X-Plane folder, in the selected exclusion zone
	{
		QFETCH(QString, lines);
		QFETCH(QString, told);
		OtherFolder other;
		const QDir folder(other.dir.filePath("Global Scenery/X-Plane 12 Global Scenery/Earth nav data"));
		QVERIFY(folder.mkpath("+40-080"));
		QFile txt(folder.filePath("in.txt"));
		QVERIFY(txt.open(QIODevice::WriteOnly));
		txt.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nNETWORK_DEF test/roads.net\n" + lines.toUtf8());
		txt.close();
		QVERIFY(Text2DSF(txt.fileName().toUtf8(), folder.filePath("+40-080/+41-071.dsf").toUtf8()));
		QVERIFY(gPackageMgr->SetXPlaneFolder(other.dir.path().toStdString()));
		Doc doc = NewDoc();
		QVERIFY(ImportLines(doc, "PROPERTY sim/exclude_net -70.95/41.05/-70.75/41.15"));
		WED_ExclusionZone * zone = FindKind<WED_ExclusionZone>(WED_GetWorld(doc.d));
		QVERIFY(zone);
		string name;
		zone->GetName(name);
		doc.Select(name);
		QVERIFY(WED_CanImportRoads(doc.d));
		QCOMPARE(NewSteps(doc, [&] { WED_DoImportRoads(doc.d); }), QStringList("Import Roads"));
		QVERIFY(FindKind<WED_RoadEdge>(WED_GetWorld(doc.d)));
		QCOMPARE(sAlerts, told.isEmpty() ? QStringList() : QStringList(told));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void RunningWEDTests::gatewayPackLeftOut()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		map<string, string> a = FakeGateway::PackFiles("XGWA", 41), b = FakeGateway::PackFiles("XGWB", 42);
		a["XGWA.txt"] += "OBJECT 9 -70.99 41 0\n";
		b["XGWB.txt"] += "OBJECT 9 -70.99 42 0\nEND_SEGMENT 2 -70.98 42 0\n";
		set<int> groups;
		string error;
		DSF_LeftOut left_out;
		QVERIFY(WED_ImportGatewayPacks(doc.d, { MakePack("XGWA", 95001, FakeGateway::Zip(a)), MakePack("XGWB", 95002, FakeGateway::Zip(b)) }, false, Metadata(), groups, error, nullptr, &left_out));
		QCOMPARE(left_out.Text(), string("Some items could not be imported: 2 objects, 1 road.\nWED_Log.txt has the details."));
		QVERIFY(sAlerts.isEmpty());										// the dialog shows it
#endif
	}

	void RunningWEDTests::dsfTextRasterNotOpened_data()									// WED has no use for the file that the text names
	{
		QTest::addColumn<QString>("line");
		QTest::newRow("no such file") << "RASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("a lot of memory") << "RASTER_DATA version=1 bpp=1 flags=1 width=46340 height=46340 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("more than an int holds") << "RASTER_DATA version=1 bpp=255 flags=1 width=4294967295 height=4294967295 scale=1.0 offset=0.0 nowhere.raw";
		QTest::newRow("a pipe") << "RASTER_DATA version=1 bpp=1 flags=1 width=2 height=2 scale=1.0 offset=0.0 %1";
	}
	void RunningWEDTests::dsfTextRasterNotOpened()
	{
		QFETCH(QString, line);
		const vector<string> expect = ThingsInGoodLines("");
		QVERIFY(!expect.empty());
		// A pipe notices who opens it (Windows) or reads from it
#if IBM
		const QString path = QString("\\\\.\\pipe\\wed_test_%1").arg(QCoreApplication::applicationPid());
		HANDLE pipe = CreateNamedPipeW((const wchar_t *) path.utf16(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 0, 0, 0, nullptr);
		QVERIFY(pipe != INVALID_HANDLE_VALUE);
		std::atomic<bool> opened = false;
		std::thread waits([&] { ConnectNamedPipe(pipe, nullptr); opened = true; DisconnectNamedPipe(pipe); });		// the reader gets an error then
		const vector<string> found = ThingsInLines("RASTER_DEF elevation\n" + (line.contains("%1") ? line.arg(path) : line).toStdString());
		const bool was_opened = opened;
		if (!was_opened) if (FILE * file = fopen(path.toUtf8(), "rb")) fclose(file);		// so that the thread ends
		waits.join();
		CloseHandle(pipe);
		QVERIFY(opened);
#else
		const QTemporaryDir dir;
		const QString path = dir.filePath("pipe");
		QCOMPARE(mkfifo(path.toUtf8(), 0600), 0);
		const int pipe = open(path.toUtf8(), O_RDWR | O_NONBLOCK);
		QVERIFY(pipe >= 0 && write(pipe, "12345678", 8) == 8);
		const vector<string> found = ThingsInLines("RASTER_DEF elevation\n" + (line.contains("%1") ? line.arg(path) : line).toStdString());
		char left[16];
		const bool was_opened = read(pipe, left, sizeof(left)) != 8;
		close(pipe);
#endif
		QVERIFY(!was_opened);
		QCOMPARE(found, expect);
	}

	void RunningWEDTests::gatewayPackWithRaster()										// its file isn't in the pack, and nobody misses it
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		map<string, string> files = FakeGateway::PackFiles("XGWA", 41);
		vector<string> found[2];
		for (auto& things : found)
		{
			Doc doc = NewDoc();
			string error;
			QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
			AddThings(WED_GetWorld(doc.d), things);
			string& txt = files["XGWA.txt"];
			txt.insert(txt.find("OBJECT 0"), "RASTER_DEF elevation\nRASTER_DATA version=1 bpp=2 flags=1 width=10 height=10 scale=1.0 offset=0.0 XGWA.txt.elevation.raw\n");
		}
		QVERIFY(std::any_of(found[0].begin(), found[0].end(), [](const string& thing) { return thing.find("WED_ObjPlacement") == 0; }));
		QCOMPARE(found[1], found[0]);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::dsfToolRaster_data()											// DSFTool does, wherever it is
	{
		QTest::addColumn<QString>("size");
		QTest::addColumn<int>("bytes");									// in the file, -1 without one
		QTest::addColumn<bool>("works");
		const QString normal = "bpp=2 flags=1 width=30 height=20";
		QTest::newRow("fits") << normal << 1200 << true;
		QTest::newRow("longer file") << normal << 1300 << true;
		QTest::newRow("shorter file") << normal << 1199 << false;
		QTest::newRow("no file") << normal << -1 << false;
		QTest::newRow("2^32 bytes") << "bpp=1 flags=1 width=65536 height=65536" << 1200 << false;		// 0 as an int
		QTest::newRow("2^32 + 1200 bytes") << "bpp=4 flags=1 width=4 height=268435531" << 1200 << false;
		QTest::newRow("2^64 bytes") << "bpp=4 flags=1 width=2147483648 height=2147483648" << 1200 << false;
	}
	void RunningWEDTests::dsfToolRaster()
	{
		QFETCH(QString, size);
		QFETCH(int, bytes);
		QFETCH(bool, works);
		const QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkpath("sub/folder"));
		QByteArray data;
		for (int n = 0; n < bytes; ++n) data += char(n * 7 + n / 256);
		QFile raw(dir.filePath("sub/folder/a b.raw")), file(dir.filePath("in.txt"));
		if (bytes >= 0) QVERIFY(raw.open(QIODevice::WriteOnly) && raw.write(data) == bytes);
		raw.close();
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nRASTER_DEF elevation\nRASTER_DATA version=1 " + size.toUtf8() +
			" scale=1.0 offset=0.0 " + raw.fileName().toUtf8() + "\n");
		file.close();
		string dsf = dir.filePath("out.dsf").toStdString();
		QCOMPARE(Text2DSF(file.fileName().toUtf8(), dsf.c_str()), works);
		if (!works) return;
		char * in[] = { dsf.data() };
		const QString back = dir.filePath("sub/back.txt");
		QVERIFY(DSF2Text(in, 1, back.toUtf8()));
		QFile again(back + ".elevation.raw");
		QVERIFY(again.open(QIODevice::ReadOnly));
		QVERIFY(again.readAll() == data.left(1200));
	}

	void RunningWEDTests::damagedDSF_data()
	{
		using u8 = unsigned char; using u16 = unsigned short; using u32 = unsigned int;
		QTest::addColumn<QByteArray>("dsf");
		QTest::addColumn<int>("result");
		RawDSF good;
		auto row = [&](const char * name, int result, std::function<void(RawDSF&)> change)
		{
			RawDSF dsf = good;
			change(dsf);
			QTest::newRow(name) << dsf.All() << result;
		};
		auto commands = [&](const char * name, int result, const QByteArray& more) { row(name, result, [&](RawDSF& d) { d.cmds += more; }); };
		auto raster = [&](const char * name, int result, u8 bpp, u32 width, u32 height, int bytes)
			{ row(name, result, [&](RawDSF& d) { d.raster = Atom("DEMI", Packed(u8(1), bpp, u16(1), width, height, 1.0f, 0.0f)) + Atom("DEMD", QByteArray(bytes, 1)); }); };
		const QByteArray road = Packed(u8(1), u16(0), u8(6), u8(1), u8(2), u32(0));

		row("good", dsf_ErrOK, [](RawDSF&) { });
		row("a file of 27 bytes", dsf_ErrNoAtoms, [](RawDSF&) { });
		QTest::newRow("no bytes") << QByteArray("") << int(dsf_ErrNoAtoms);
		row("last atom too long", dsf_ErrBadCommand, [](RawDSF& d) { d.cmds_more = 1; });			// what is left looks like a cut MD5, and its first byte is no command
		row("last atom of 2 GB", dsf_ErrBadAtom, [](RawDSF& d) { d.cmds_more = 0x7FFF0000; });
		const QByteArray whole = good.All(), no_md5 = whole.chopped(16);
		QTest::newRow("no MD5") << no_md5 << int(dsf_ErrOK);
		QTest::newRow("wrong MD5") << no_md5 + QByteArray(16, 'x') << int(dsf_ErrOK);
		QTest::newRow("newline behind the MD5") << whole + "\n" << int(dsf_ErrOK);
		QTest::newRow("zeros behind the MD5") << whole + QByteArray(16, 0) << int(dsf_ErrOK);
		QTest::newRow("newline behind a wrong MD5") << no_md5 + QByteArray(16, 'x') + "\n" << int(dsf_ErrOK);			// nothing is lost in these
		QTest::newRow("zeros behind a wrong MD5") << no_md5 + QByteArray(16, 'x') + QByteArray(100, 0) << int(dsf_ErrOK);
		QTest::newRow("zeros before the MD5") << no_md5 + QByteArray(8, 0) + whole.right(16) << int(dsf_ErrOK);
		QTest::newRow("cut off in the MD5") << whole.chopped(1) << int(dsf_ErrOK);
		QTest::newRow("cut off after a byte of the MD5") << whole.chopped(15) << int(dsf_ErrOK);
		for (const char * filler : { "\n", "\r\n\r\n" })
			QTest::addRow("%d line ends on both sides of the MD5", int(strlen(filler) + 1) / 2) << no_md5 + filler + whole.right(16) + filler << int(dsf_ErrOK);
		QTest::newRow("zeros on both sides of a wrong MD5") << no_md5 + QByteArray(8, 0) + QByteArray(16, 'x') + QByteArray(100, 0) << int(dsf_ErrOK);
		const QByteArray changed = no_md5 + QByteArray(16, 'x');
		QTest::newRow("right MD5 behind a wrong one") << changed + QCryptographicHash::hash(changed, QCryptographicHash::Md5) << int(dsf_ErrOK);		// changed by a tool, and signed again
		QTest::newRow("other things behind a wrong MD5") << no_md5 + QByteArray(17, 'x') << int(dsf_ErrBadAtom);
		QTest::newRow("cut off in the last atom") << whole.chopped(17) << int(dsf_ErrBadAtom);
		RawDSF rastered = good;											// its rasters are the last atom, as in all real files
		rastered.raster = Atom("DEMI", Packed(u8(1), u8(2), u16(1), 5u, 3u, 1.0f, 0.0f)) + Atom("DEMD", QByteArray(30, 1));
		rastered.raster_last = true;
		const QByteArray with = rastered.All(), dems = "SMED";
		const int rasters = with.indexOf(dems);
		QTest::newRow("rasters at the end") << with << int(dsf_ErrOK);
		QTest::newRow("rasters at the end, no MD5") << with.chopped(16) << int(dsf_ErrOK);
		QTest::newRow("cut off before the rasters") << with.left(rasters) << int(dsf_ErrBadAtom);			// their names are still there
		for (bool all : { false, true })								// the MD5 is right, but it was made after the damage
		{
			QByteArray broken = with.left(rasters) + dems + Packed(0x7FFF0000) + (all ? with.mid(rasters + 8).chopped(16) : QByteArray(8, 0));
			broken += QCryptographicHash::hash(broken, QCryptographicHash::Md5);
			QTest::newRow(all ? "rasters of 2 GB, right MD5" : "start of rasters, right MD5") << broken << int(dsf_ErrBadAtom);
		}
		QTest::newRow("names of rasters without them, right MD5") << with.left(rasters) + QCryptographicHash::hash(with.left(rasters), QCryptographicHash::Md5) << int(dsf_ErrOK);
		for (int bytes : { 1, 4, 7, 8, 16, 17, 40 })
			QTest::addRow("cut off %d bytes into the rasters", bytes) << with.left(rasters + bytes) << int(dsf_ErrBadAtom);		// 16 bytes looked like a wrong MD5
		row("atom of no length", dsf_ErrBadAtom, [](RawDSF& d) { d.tail = Atom("WHAT", "", -8); });
		row("string without an end", dsf_ErrBadAtom, [](RawDSF& d) { d.objects.chop(1); });
		row("odd number of properties", dsf_ErrBadProperties, [](RawDSF& d) { d.props += QByteArray("a", 2); });
		row("pool of 2^31 - 1 points", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.replace(0, 4, Packed(0x7FFFFFFF)); });
		row("pool of -1 points", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.replace(0, 4, Packed(-1)); });
		row("pool with a point too many", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.replace(0, 4, Packed(5)); });
		row("empty pool atom", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.clear(); });
		row("pool with a run of length 0", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.replace(5, 9, QByteArray("\2\0\0\0\0\0\0\0\0", 9)); });
		row("pool with a run past its end", dsf_ErrBadAtom, [](RawDSF& d) { d.pool.replace(5 + 27, 9, QByteArray("\2\4\0\0\0\0\0", 7)); });
		row("pool with unknown encoding", dsf_ErrBadAtom, [](RawDSF& d) { d.pool[5] = 4; });
		row("no scales", dsf_ErrMisformattedScalingAtom, [](RawDSF& d) { d.scales = QByteArray(); });
		row("scales for 3 of 4 planes", dsf_ErrMisformattedScalingAtom, [](RawDSF& d) { d.scales = RawDSF::Scales(3); });
		row("half a scale", dsf_ErrMisformattedScalingAtom, [](RawDSF& d) { d.scales.append(4, 0); });
		row("pool of 5 planes with 4", dsf_ErrBadAtom, [](RawDSF& d) { d.pool[4] = 5; d.scales = RawDSF::Scales(5); });
		row("no pool selected", dsf_ErrPoolOutOfRange, [](RawDSF& d) { d.cmds.remove(0, 3); });
		commands("no such pool", dsf_ErrPoolOutOfRange, Packed(u8(1), u16(1)));
		commands("object behind the pool", dsf_ErrPoolOutOfRange, Packed(u8(7), u16(4)));
		commands("objects behind the pool", dsf_ErrPoolOutOfRange, Packed(u8(8), u16(3), u16(5)));
		commands("no objects from behind the pool", dsf_ErrOK, Packed(u8(8), u16(9), u16(9)));
		row("objects without a heading", dsf_ErrPoolOutOfRange, [](RawDSF& d) { d.pool = Packed(4, u8(2)) + RawDSF::Plane(0) + RawDSF::Plane(9); });
		commands("road", dsf_ErrOK, road + Packed(u8(10), u16(0), u16(2)));
		commands("road behind the pool", dsf_ErrPoolOutOfRange, road + Packed(u8(10), u16(0), u16(3)));
		commands("node behind the pool", dsf_ErrPoolOutOfRange, road + Packed(u8(9), u8(2), u16(0), u16(2)));
		commands("node 2^32 - 1", dsf_ErrPoolOutOfRange, road + Packed(u8(11), u8(1), ~0u));
		row("nodes of 5 planes, no curve", dsf_ErrOK, [&](RawDSF& d) { d.nodes[4] = 5; d.nodes += QByteArray(9, 0); d.node_scales += Packed(1.0f, 0.0f); d.cmds += road + Packed(u8(10), u16(0), u16(2)); });
		commands("polygon", dsf_ErrOK, Packed(u8(12), u16(7), u8(3), u16(1), u16(2), u16(3)));
		commands("polygon behind the pool", dsf_ErrPoolOutOfRange, Packed(u8(12), u16(7), u8(3), u16(1), u16(2), u16(4)));
		commands("polygons behind the pool", dsf_ErrPoolOutOfRange, Packed(u8(15), u16(7), u8(2), u16(0), u16(2), u16(5)));
		commands("triangle", dsf_ErrOK, Packed(u8(16), u8(23), u8(3), u16(1), u16(2), u16(3)));
		commands("triangle without a patch", dsf_ErrBadCommand, Packed(u8(23), u8(3), u16(1), u16(2), u16(3)));
		commands("triangle of another pool", dsf_ErrPoolOutOfRange, Packed(u8(16), u8(24), u8(3), u16(0), u16(1), u16(0), u16(2), u16(1), u16(3)));
		commands("command cut off", dsf_ErrMisformattedCommandAtom, Packed(u8(7), u8(0)));
		commands("comment longer than all", dsf_ErrMisformattedCommandAtom, Packed(u8(34), 0x7FFFFFFF));
		commands("comment back to the start", dsf_ErrMisformattedCommandAtom, Packed(u8(34), -20));			// was read again and again
		commands("unknown command", dsf_ErrBadCommand, Packed(u8(99)));
		// Files of some kB or MB that would take minutes and gigabytes
		auto runs = [](int points, int planes)							// each plane is the same number again and again
		{
			QByteArray one(1, 2);
			for (int left = points; left > 0; left -= 127) one += Packed(u8(0x80 | std::min<int>(left, 127)), u16(1));
			return Packed(points, u8(planes)) + one.repeated(planes);
		};
		auto many = [&](const char * name, int result, int times) { row(name, result, [&](RawDSF& d) { d.pool = runs(65535, 4); d.cmds += Packed(u8(8), u16(0), u16(65535)).repeated(times); }); };
		many("262 thousand objects", dsf_ErrOK, 4);
		many("268 million objects", dsf_ErrTooLarge, 4097);
		row("polygons back and forth", dsf_ErrTooLarge, [&](RawDSF& d)
		{
			d.pool = runs(65535, 4);
			d.cmds += (Packed(u8(15), u16(7), u8(255)) + Packed(u16(0), u16(65535)).repeated(128)).repeated(33);
		});
		row("pool of more than 2^28 numbers", dsf_ErrTooLarge, [&](RawDSF& d) { d.pool = runs((1 << 26) + 1, 4); });
		raster("raster", dsf_ErrOK, 2, 5, 3, 30);
		raster("raster with too few pixels", dsf_ErrBadAtom, 2, 5, 3, 29);
		raster("raster of 2^32 pixels", dsf_ErrBadAtom, 1, 65536, 65536, 30);
		raster("raster with pixels of no size", dsf_ErrBadAtom, 0, 5, 3, 30);
	}
	void RunningWEDTests::damagedDSF()
	{
		QFETCH(QByteArray, dsf);
		QFETCH(int, result);
		if (!strcmp(QTest::currentDataTag(), "a file of 27 bytes")) dsf.truncate(27);
		const QTemporaryDir dir;
		QFile file(dir.filePath("+41-071.dsf"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(dsf) == dsf.size());
		file.close();
		string path = file.fileName().toStdString();
		Doc doc = NewDoc();
		WED_Thing * wrl = WED_GetWorld(doc.d);
		const int before = wrl->CountChildren();
		wrl->StartOperation("Import");
		const int import = DSF_Import(path.c_str(), wrl);
		const int things = wrl->CountChildren() - before;
		wrl->AbortOperation();
		sAlerts.clear();
		QCOMPARE(QString(dsfErrorMessages[import]), QString(dsfErrorMessages[result]));
		QCOMPARE(things > 0, result == dsf_ErrOK);						// nothing of a damaged one, not the good part
		char * in[] = { path.data() };
		QCOMPARE(DSF2Text(in, 1, dir.filePath("out.txt").toUtf8()), result == dsf_ErrOK);
		QFile text(dir.filePath("out.txt"));
		QVERIFY(text.open(QIODevice::ReadOnly) && text.readAll().contains("OBJECT_MSL 0") == (result == dsf_ErrOK));
	}

	void RunningWEDTests::dsfIn7z()														// a damaged one was read as an empty DSF, without a word
	{
		using u8 = unsigned char; using u32 = unsigned int;
		auto crc = [](const QByteArray& all)
		{
			u32 sum = ~0u;
			for (u8 byte : all)
			{
				sum ^= byte;
				for (int bit = 0; bit < 8; ++bit) sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320 : 0);
			}
			return Packed(~sum);
		};
		// An archive with one file, not compressed
		const QByteArray dsf = RawDSF().All(), size = Packed(u8(0xC0), (unsigned short) dsf.size());			// a number of two bytes
		QVERIFY(dsf.size() < 65536);
		auto archive_of = [&](const QByteArray& unpacked)
		{
			const QByteArray header = QByteArray("\x01\x04\x06\x00\x01\x09", 6) + size + QByteArray("\x00\x07\x0B\x01\x00\x01\x01\x00\x0C", 9) + unpacked + QByteArray("\x00\x08\x0A\x01", 4) + crc(dsf) +
				QByteArray("\x00\x00\x05\x01\x11\x05\x00" "a\x00\x00\x00\x00\x00", 13);
			const QByteArray start = Packed((unsigned long long) dsf.size(), (unsigned long long) header.size()) + crc(header);
			return QByteArray("7z\xBC\xAF\x27\x1C\x00\x04", 8) + crc(start) + start + dsf + header;
		};
		const QTemporaryDir dir;
		string path = dir.filePath("+41-071.dsf").toStdString();
		for (int damaged = 0; damaged < 3; ++damaged)
		{
			QByteArray all = archive_of(damaged == 2 ? Packed(u8(0xF0), 0x40000001u) : size);		// says that 1 GB comes out of it
			if (damaged == 1) all[100] = all[100] ^ 1;
			QFile file(QString::fromStdString(path)), text(dir.filePath("out.txt"));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(all) == all.size());
			file.close();
			Doc doc = NewDoc();
			WED_Thing * wrl = WED_GetWorld(doc.d);
			wrl->StartOperation("Import");
			const int result = DSF_Import(path.c_str(), wrl);
			wrl->AbortOperation();
			QCOMPARE(QString(dsfErrorMessages[result]), QString(damaged == 2 ? "dsf_ErrTooLarge" : damaged ? "dsf_ErrCouldNotReadFile" : "dsf_ErrOK"));
			char * in[] = { path.data() };
			QCOMPARE(DSF2Text(in, 1, text.fileName().toUtf8()), !damaged);
			QVERIFY(text.open(QIODevice::ReadOnly) && text.readAll().contains("OBJECT_MSL 0") == !damaged);
		}
		sAlerts.clear();
	}

	void RunningWEDTests::rasterNames_data()
	{
		QTest::addColumn<QByteArray>("first");
		QTest::addColumn<QByteArray>("second");
		QTest::addColumn<QStringList>("files");
		QTest::newRow("usual") << QByteArray("elevation") << QByteArray("sea_level-2 (a).b") << QStringList{ "elevation", "sea_level-2 (a).b" };
		QTest::newRow("a path") << QByteArray("../x/elevation") << QByteArray("C:\\x") << QStringList{ ".._x_elevation", "C__x" };
		QTest::newRow("not for Windows") << QByteArray("elev\x03tion") << QByteArray("a?*\"<>|\xE9") << QStringList{ "elev_tion", "a_______" };
		QTest::newRow("twice") << QByteArray("elevation") << QByteArray("elevation") << QStringList{ "elevation", "elevation.2" };
		QTest::newRow("only other case") << QByteArray("elevation") << QByteArray("Elevation") << QStringList{ "elevation", "Elevation.2" };
		QTest::newRow("the same without what can't be in it") << QByteArray("a/b") << QByteArray("a:b") << QStringList{ "a_b", "a_b.2" };
	}
	void RunningWEDTests::rasterNames()													// a DSF can have any, and DSF2Text makes a file for each
	{
		QFETCH(QByteArray, first);
		QFETCH(QByteArray, second);
		QFETCH(QStringList, files);
		RawDSF dsf;
		auto raster = [](char c) { return Atom("DEMI", Packed((unsigned char) 1, (unsigned char) 2, (unsigned short) 1, 5u, 3u, 1.0f, 0.0f)) + Atom("DEMD", QByteArray(30, c)); };
		dsf.raster = raster(1) + raster(2);
		dsf.raster_names = first + '\0' + second + '\0';
		const QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkpath("text"));
		string path = dir.filePath("in.dsf").toStdString();
		QFile file(QString::fromStdString(path));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(dsf.All()) > 0);
		file.close();
		char * in[] = { path.data() };
		QVERIFY(DSF2Text(in, 1, dir.filePath("text/out").toUtf8()));
		QStringList found = QDir(dir.filePath("text")).entryList(QDir::Files);
		QStringList expected = { "out", "out." + files[0] + ".raw", "out." + files[1] + ".raw" };
		found.sort();
		expected.sort();
		QCOMPARE(found, expected);
		QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList("in.dsf"));
		const QByteArray text = ReadAll(dir.filePath("text/out").toStdString()).replace("\r\n", "\n");		// it is a text file, so Windows writes both
		for (int n = 0; n < 2; ++n)
		{
			QCOMPARE(ReadAll(dir.filePath("text/out." + files[n] + ".raw").toStdString()), QByteArray(30, char(n + 1)));
			QVERIFY2(text.contains("RASTER_DEF " + (n ? second : first) + "\n"), text);			// the name itself stays
			QVERIFY2(text.contains("/out." + files[n].toUtf8() + ".raw\n"), text);
		}

		string back = dir.filePath("back.dsf").toStdString();			// and both come back from the text
		QVERIFY(Text2DSF(dir.filePath("text/out").toUtf8(), back.c_str()));
		QVERIFY(QDir(dir.path()).mkpath("again"));
		in[0] = back.data();
		QVERIFY(DSF2Text(in, 1, dir.filePath("again/out").toUtf8()));
		const QByteArray again = ReadAll(dir.filePath("again/out").toStdString()).replace("\r\n", "\n");
		QVERIFY2(again.contains("RASTER_DEF " + first + "\nRASTER_DEF " + second + "\n"), again);
		for (int n = 0; n < 2; ++n)
			QCOMPARE(ReadAll(dir.filePath("again/out." + files[n] + ".raw").toStdString()), QByteArray(30, char(n + 1)));
	}
	void RunningWEDTests::changedDSF()													// test/dsf/fuzz_reader.py does this with sanitizers
	{
		RawDSF dsf;
		using u8 = unsigned char; using u16 = unsigned short;
		dsf.cmds += Packed(u8(6), u8(1), u8(2), 0u, u8(10), u16(0), u16(2), u8(13), u16(7), u16(0), u16(3));		// a road and a facade
		dsf.raster = Atom("DEMI", Packed((unsigned char) 1, (unsigned char) 2, (unsigned short) 1, 5u, 3u, 1.0f, 0.0f)) + Atom("DEMD", QByteArray(30, 1));
		const QByteArray good = dsf.All();
		const QTemporaryDir dir;
		string path = dir.filePath("+41-071.dsf").toStdString();
		const QByteArray out = dir.filePath("out.txt").toUtf8();
		Doc doc = NewDoc();
		WED_Thing * wrl = WED_GetWorld(doc.d);
		QRandomGenerator random(1);
		int errors = 0;
		for (int n = 0; n < 1000; ++n)
		{
			QByteArray bad = good;
			const int at = random.bounded(int(bad.size())), value = random.bounded(256);
			bad[at] = char(value);
			QFile file(QString::fromStdString(path));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(bad) == bad.size());
			file.close();
			wrl->StartOperation("Import");
			const int result = DSF_Import(path.c_str(), wrl);
			wrl->AbortOperation();
			char * in[] = { path.data() };
			const bool converted = DSF2Text(in, 1, out);
			QVERIFY2(converted == (result == dsf_ErrOK), qPrintable(QString("Change %1, byte %2 of %3 from %4 to %5: DSF2Text gives %6, the import %7. Around it: %8")
				.arg(n).arg(at).arg(bad.size()).arg(int(u8(good[at]))).arg(value).arg(converted).arg(dsfErrorMessages[result]).arg(QString::fromLatin1(bad.mid(qMax(0, at - 12), 24).toPercentEncoding()))));
			errors += result != dsf_ErrOK;
		}
		sAlerts.clear();
		QVERIFY2(errors > 100 && errors < 1000, qPrintable(QString::number(errors)));
	}

	void RunningWEDTests::dsfHeightsOfDrapedObjects()									// DSFTool guesses HEIGHTS from the pools of objects. Draped ones have no height.
	{
		using u8 = unsigned char; using u16 = unsigned short;
		RawDSF dsf;
		dsf.pool = Packed(4, u8(3)) + RawDSF::Plane(0) + RawDSF::Plane(100) + RawDSF::Plane(200);
		dsf.scales = RawDSF::Scales(3);
		const QTemporaryDir dir;
		QStringList heights;
		for (int n = 0; n < 2; ++n)
		{
			QByteArray all = dsf.All();
			if (n)														// and a pool of objects with one, from 100 m to 1123 m
			{
				RawDSF both;
				both.scales.replace(24, 8, Packed(1023.0f, 100.0f));
				const QByteArray more = Atom("POOL", both.pool) + Atom("SCAL", both.scales);
				const int geod = all.indexOf(QByteArray("DOEG"));
				int size;
				memcpy(&size, all.constData() + geod + 4, 4);
				all.insert(geod + size, more);
				all.replace(geod + 4, 4, Packed(int(size + more.size())));
				const int cmds = all.indexOf(QByteArray("SDMC"));
				memcpy(&size, all.constData() + cmds + 4, 4);
				const QByteArray command = Packed(u8(1), u16(1), u8(7), u16(0));
				all.insert(cmds + size, command);
				all.replace(cmds + 4, 4, Packed(int(size + command.size())));
			}
			QFile file(dir.filePath("in.dsf")), text(dir.filePath("out.txt"));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(all) == all.size());
			file.close();
			string path = file.fileName().toStdString();
			char * in[] = { path.data() };
			QVERIFY(DSF2Text(in, 1, text.fileName().toUtf8()));
			QVERIFY(text.open(QIODevice::ReadOnly));
			for (const QByteArray& line : text.readAll().split('\n')) if (line.startsWith("HEIGHTS")) heights += QString(line).section(' ', 0, 2);
		}
		QCOMPARE(heights, QStringList({ "HEIGHTS 0.03125 0.0", "HEIGHTS 0.03125 0.0" }));
	}

	void RunningWEDTests::dsfRoadNodesToText()											// the numbers of nodes come out of the decoding a bit too small or too large
	{
		const QTemporaryDir dir;
		QByteArray text = "PROPERTY sim/west -71\nPROPERTY sim/east -70\nPROPERTY sim/north 42\nPROPERTY sim/south 41\nPROPERTY sim/overlay 1\nNETWORK_DEF a.net\n";
		QStringList nodes, found;
		for (unsigned int n : { 1u, 2u, 3u, 1000u, 65535u, 16777217u, 2147483649u, 4000000001u })
		{
			nodes += { QString::number(n), QString::number(n + 1) };
			text += QString("BEGIN_SEGMENT 0 40 %1 -70.5 41.%2 0\nEND_SEGMENT %3 -70.4 41.%2 0\n").arg(n).arg(nodes.size() + 10).arg(n + 1).toUtf8();
		}
		QFile file(dir.filePath("in.txt")), back(dir.filePath("out.txt"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(text) == text.size());
		file.close();
		string dsf = dir.filePath("a.dsf").toStdString();
		QVERIFY(Text2DSF(file.fileName().toUtf8(), dsf.c_str()));
		char * in[] = { dsf.data() };
		QVERIFY(DSF2Text(in, 1, back.fileName().toUtf8()));
		QVERIFY(back.open(QIODevice::ReadOnly));
		for (const QByteArray& line : back.readAll().split('\n'))
			if (line.startsWith("BEGIN_SEGMENT")) found += QString(line).section(' ', 3, 3);
			else if (line.startsWith("END_SEGMENT")) found += QString(line).section(' ', 1, 1);
		auto by_number = [](const QString& a, const QString& b) { return a.toLongLong() < b.toLongLong(); };
		std::sort(nodes.begin(), nodes.end(), by_number);
		std::sort(found.begin(), found.end(), by_number);
		QCOMPARE(found, nodes);
	}

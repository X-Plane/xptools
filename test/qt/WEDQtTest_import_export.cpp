// Tests of WED: import and export, and the files that both read. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"
#include "XObjReadWrite.h"

	void RunningWEDTests::aptImport()
	{
		QTemporaryDir dir;
		sFilesAnswer << AptFile(dir);
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportApt(doc);
		QVERIFY(dialog && dialog->isModal());
		QTreeView * list = dialog->findChild<QTreeView *>("list");
		QPushButton * import = Button(dialog, "Import");
		QVERIFY(import && !import->isEnabled() && import->isDefault());
		QTRY_COMPARE(QApplication::focusWidget(), dialog->findChild<QLineEdit *>("search"));
		QCOMPARE(list->model()->index(0, 1).data().toString(), QString("Alpha"));		// by name

		list->sortByColumn(0, Qt::DescendingOrder);
		ClickRow(dialog, "XAAA");
		ClickRow(dialog, "XCCC", Qt::ControlModifier);
		QVERIFY(dialog && import->isEnabled());
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC", "XAAA" }));		// as in the file, whatever the order in the list
		QCOMPARE(Airports(doc, true), Airports(doc));
		const Bbox2 seen = doc.w->GetMapPane()->GetMapVisibleBounds();
		doc.w->GetMapPane()->ZoomShowSel();
		QVERIFY(doc.w->GetMapPane()->GetMapVisibleBounds() == seen);
		QCOMPARE(CountUndos(doc), 1);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(Airports(doc).isEmpty());

		const string before = doc.Content();
		dialog = ImportApt(doc);
		QVERIFY(dialog);
		ClickRow(dialog, "XBBB");
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Content() == before && CountUndos(doc) == 0);

		dialog = ImportApt(doc);										// sorted by name, so not as in the file
		QVERIFY(dialog);
		ClickRow(dialog, "XCCC");
		list = dialog->findChild<QTreeView *>("list");
		QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualRect(Row(dialog, "XCCC")).center());
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC" }));
		QCOMPARE(CountUndos(doc), 1);

		dialog = ImportApt(doc);										// these double-clicks mean something else
		QVERIFY(dialog);
		ClickRow(dialog, "XAAA");
		ClickRow(dialog, "XBBB", Qt::ControlModifier);
		DoubleClickRow(dialog, "XBBB", Qt::LeftButton, Qt::ControlModifier);
		DoubleClickRow(dialog, "XBBB", Qt::RightButton);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible() && CountUndos(doc) == 1);
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		dialog = ImportApt(doc);										// Return in the list
		QVERIFY(dialog);
		Search(dialog, "mike");
		list = dialog->findChild<QTreeView *>("list");
		list->setFocus();
		QTest::keyClick(list, Qt::Key_Return);							// nothing is selected
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible() && CountUndos(doc) == 1);
		QTest::keyClick(list, Qt::Key_Space);
		QTest::keyClick(list, Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XCCC", "XAAA" }));
		QCOMPARE(CountUndos(doc), 2);									// not twice, though Qt has two ways for the key
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty());
	}

	void RunningWEDTests::aptProblemsAreToldAfterTheImport_data()
	{
		QTest::addColumn<bool>("readable");
		for (const char * from : { "apt.dat", "scenery", "gateway" }) QTest::newRow(from) << true;
		for (const char * from : { "scenery, no apt.dat", "gateway, no apt.dat" }) QTest::newRow(from) << false;
	}
	void RunningWEDTests::aptProblemsAreToldAfterTheImport()								// an alert runs an event loop, and no command may be open then
	{
		QFETCH(bool, readable);
		const QString from = QTest::currentDataTag();
		if (!HAS_GATEWAY && from.startsWith("gateway")) QSKIP("needs the Gateway");
		const QByteArray text = readable ? "I\n1100 Version\n\n1 100 0 0 XPRB Problem\n100 45.00 99 0 0.25 0 2 0 09 41.00000000 -071.00000000 0 0 1 0 0 0 27 41.00000000 -070.98000000 0 0 1 0 0 0\n\n99\n" :
			"Dear reader,\nthis is no apt.dat.\n";
		QTemporaryDir dir;
		QDir nav(dir.path());
		QVERIFY(nav.mkpath("Earth nav data") && nav.cd("Earth nav data"));
		QFile file(nav.filePath("apt.dat"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(text) == text.size());
		file.close();
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; sFolderAnswer.clear(); });
		Doc doc = NewDoc();
		const QStringList made = NewSteps(doc, [&]
		{
			if (from == "apt.dat")
			{
				sFilesAnswer << file.fileName();
				QPointer<QDialog> dialog = ImportApt(doc);
				QVERIFY(dialog);
				ClickRow(dialog, "XPRB");
				QTest::mouseClick(Button(dialog, "Import"), Qt::LeftButton);
				QTRY_VERIFY(!dialog);
			}
			else if (from.startsWith("scenery"))
			{
				sFolderAnswer = dir.path().toStdString();
				gApplication->MenuPicked(doc.w, wed_ImportScenery);
			}
#if HAS_GATEWAY
			else
			{
				string error;
				QCOMPARE(ImportPacks(doc, { MakePack("XPRB", 95001, FakeGateway::Zip({ { "XPRB.dat", text.toStdString() } })) }, false, error), readable);
			}
#endif
		});
		QCOMPARE(made.size(), readable ? 1 : 0);
		QCOMPARE(Airports(doc), readable ? QStringList("XPRB") : QStringList());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains(readable ? "There were problems during the import" : "Unable to read apt.dat"), qPrintable(sAlerts[0]));
		QCOMPARE(sAlertsInCommand, QStringList());
	}

	void RunningWEDTests::aptImportKeepsTypedText()										// the new selection makes new rows in the table of properties
	{
		QTemporaryDir dir;
		sFilesAnswer << AptFile(dir);
		Doc doc = NewDoc();
		FILL(doc);
		EditName(doc, "Tower");
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QPointer<QDialog> dialog = ImportApt(doc);
		QVERIFY(dialog);
		ClickRow(dialog, "XBBB");
		QTest::mouseClick(Button(dialog, "Import"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
	}
	void RunningWEDTests::hiddenAirport()											// the validation skips it, and the exports leave it out
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartOperation("Hide");
		SetHidden(apt);
		apt->SetName("");											// an error
		apt->CommitOperation();
		validation_error_vector problems;
		for (int on : { wet_xplane_1200, wet_gateway })
		{
			gExportTarget = WED_Export_Target(on);
			QCOMPARE(int(WED_ValidateApt(doc.d, nullptr, apt, true, validate_only, &problems)), int(validation_errors));
			QCOMPARE(problems.size(), size_t(1));
			QVERIFY2(problems[0].msg.find("hidden") != string::npos && problems[0].airport == apt, problems[0].msg.c_str());
		}
		gExportTarget = wet_xplane_1200;
		QCOMPARE(int(WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems)), int(validation_clean));		// of the whole document
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY(sAlerts.isEmpty());
		QVERIFY(!FILE_exists(gPackageMgr->ComputePath(doc.name, "Earth nav data/apt.dat").c_str()));
#endif
	}

	void RunningWEDTests::exportThatGivesUp_data()
	{
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("all_tiles");						// it stops only after the last one
		QTest::newRow("facade out of its tile") << "'Long wall'" << true;
		QTest::newRow("facade out of its tile, Gateway") << "'Long wall'" << true;
		QTest::newRow("orthophoto") << "'photo'" << false;
		QTest::newRow("terrain") << "'Hill'" << false;
#if !IBM
		QTest::newRow("disk full") << "+42-072.dsf" << false;
		QTest::newRow("no apt.dat") << "apt.dat" << true;
#endif
	}
	void RunningWEDTests::exportThatGivesUp()
	{
#if HAS_GATEWAY
		QFETCH(QString, says);
		QFETCH(bool, all_tiles);
		const QString how = QTest::currentDataTag();
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = how.contains("Gateway") ? wet_gateway : wet_xplane_1200;
		WED_Thing * world = WED_GetWorld(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")), nav = package + "Earth nav data/";
		auto write = [](const QString& path, const char * text)
		{
			QFile file(path);
			return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.write(text) > 0;
		};
		string added;
		const char * bad = nullptr;
		if (how.startsWith("facade"))
		{
			added = AddTo(WED_GetCurrentAirport(doc.d), kFacadeOutOfTile);
			bad = "Long wall";
		}
		if (how == "orthophoto")									// a file that is no picture; the validation only looks if it exists
		{
			bad = "photo";
			QVERIFY(write(package + "photo.png", "no picture"));
			added = AddTo(world, kPhoto);
		}
		if (how == "terrain")										// without an orthophoto that it could wear
		{
			bad = "Hill";
			QVERIFY(write(package + "hill.tif", "no elevations"));
			added = AddTo(world, kTerrain);
		}
		QCOMPARE(added, string());
		// Exported before: one with nothing in it now, one that the next export writes again
		const QString stale = "+50+000/+51+000.dsf", next = "+40-080/+42-071.dsf";
		QVERIFY(write(nav + stale, "exported before") && write(nav + next, "exported before") && write(nav + "apt.dat", "exported before"));
		auto last = [&] { return QString::fromStdString(doc.d->ReadStringPref("export/last", "", IDocPrefs::pref_type_doc)).split(' ', Qt::SkipEmptyParts); };
		doc.d->WriteStringPref("export/last", (stale + " " + next).toStdString(), IDocPrefs::pref_type_doc);

		const string content = doc.Content();
		vector<string> undos, undos_after;
		doc.d->GetUndoMgr()->GetUndoNames(undos);
		bool exported;
		{
#if !IBM
			std::optional<FailingDisk> failing;
			if (how == "disk full") failing.emplace("full", QStringList());
			if (how == "no apt.dat")
			{
				QVERIFY(QFile::remove(nav + "apt.dat") && QDir(nav).mkdir("apt.dat"));		// so there can't be a file with this name
				QVERIFY(QDir(nav + "apt.dat").mkdir("full"));
			}
#endif
			if (how == "disk full") QVERIFY(!WED_AptExport(world, (package + "other.dat").toStdString().c_str()));
			exported = WED_DoExportPack(doc.d, doc.w->GetMapPane(), true);
		}
		QVERIFY2(!exported, qPrintable("it says that it worked. Alerts: " + sAlerts.join(" | ")));
		QVERIFY2(sAlerts.size() == 1, qPrintable(sAlerts.join('|')));
		QVERIFY(sAlertsInCommand.isEmpty());
		QVERIFY2(sAlerts[0].contains(says) && !sAlerts[0].contains("X-Plane 9"), qPrintable(sAlerts[0]));
		if (how != "no apt.dat") QCOMPARE(ReadAll((nav + "apt.dat").toStdString()), QByteArray("exported before"));
		if (bad) QCOMPARE(Selected(doc), string(bad));
		doc.d->GetUndoMgr()->GetUndoNames(undos_after);
		QCOMPARE(undos_after.size(), undos.size() + (bad != nullptr));		// the selection
		if (gExportTarget != wet_gateway) QVERIFY(doc.Content() == content);		// there undo doesn't take back the added country (punch list)

		QCOMPARE(QFile::exists(nav + stale), !all_tiles);
		QCOMPARE(last().contains(stale), !all_tiles);
		QVERIFY(QFile::exists(nav + next) && last().contains(next));
		QCOMPARE(ReadAll((nav + next).toStdString()) == "exported before", !all_tiles);

		// The next one that works tidies up
		if (bad)
		{
			doc.w->MenuPicked(gui_Clear);
			sAlerts.clear();
			QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
			QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
			QVERIFY(!QFile::exists(nav + stale));
			QCOMPARE(last(), QStringList({ "+40-080/+42-072.dsf", next }));
			QVERIFY(ReadAll((nav + "apt.dat").toStdString()).contains("XTST"));
		}
#endif
	}

	void RunningWEDTests::exportThatCannotWrite_data()
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<QString>("how");
		for (const char * file : { "photo.dds", "photo.png", "photo_Hill.obj", "doc.kml", "doc.osm" })
		{
			QTest::addRow("%s, a folder", file) << file << "folder";		// can't be opened
			QTest::addRow("%s, breaks off", file) << file << "breaks off";	// can be opened, but not written
		}
		QTest::addRow("photo.dds, large, breaks off") << "photo.dds" << "breaks off, large";
		QTest::addRow("photo.pol, no new files") << "photo.pol" << "no new files";
	}
	void RunningWEDTests::exportThatCannotWrite()									// says so, and the next one doesn't take what is left for a good file
	{
#if HAS_GATEWAY
		namespace fs = std::filesystem;
		QFETCH(QString, file);
		QFETCH(QString, how);
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		gOrthoExport = file != "photo.png";
		WED_Thing * world = WED_GetWorld(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")), path = package + file;
		QFile tif(package + "hill.tif");
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		const int side = how.contains("large") ? 512 : 64;
		QImage picture(side, side, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		const QString source = package + "source.bmp";
		QVERIFY(picture.save(source));
		QCOMPARE(AddTo(world, QByteArray(kPhoto).replace("photo.png", "source.bmp").constData()), string());
		QCOMPARE(AddTo(world, kTerrain), string());
		QCOMPARE(AddTo(world, R"([{"class": "WED_ShapePlacement", "props": {"hierarchy.name": "Shape"}, "children": [
			{"class": "WED_ShapeNode", "props": {"point.latitude": 42.01, "point.longitude": -71.02}},
			{"class": "WED_ShapeNode", "props": {"point.latitude": 42.01, "point.longitude": -71.01}}]}])"), string());
		auto ago = [](const QString& p, int minutes) { fs::last_write_time(fs::u8path(p.toStdString()), fs::file_time_type::clock::now() - std::chrono::minutes(minutes)); };
		ago(source, 60);
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		const QByteArray good = ReadAll(path.toStdString());
		QVERIFY2(!good.isEmpty(), qPrintable(file + " wasn't written"));

		std::optional<NoNewFiles> no_new;
#if IBM
		std::optional<LockedBytes> locked;
#else
		std::optional<FailingDisk> full;
#endif
		if (!how.startsWith("breaks off")) QVERIFY(QFile::remove(path));
		if (how == "folder")
		{
			QVERIFY(QDir().mkpath(path + "/full"));
			ago(path, 120);											// older than the picture
		}
		else if (how == "no new files")
		{
			no_new.emplace(package);
			if (!no_new->Works()) QSKIP("This user can write to protected folders");
		}
		else
		{
			ago(path, 120);
#if IBM
			locked.emplace(path, 0);
			QVERIFY(locked->locked);
#else
			if (file.startsWith("doc"))								// the limit would already stop the DSF
			{
				if (!QFile::exists("/dev/full")) QSKIP("Needs /dev/full");
				QVERIFY(QFile::remove(path) && QFile::link("/dev/full", path));
			}
			else full.emplace("full", QStringList());
#endif
		}
		for (int n = 0; n < (how.startsWith("breaks off") ? 1 : 2); ++n)
		{
			sAlerts.clear();
			const bool exported = WED_DoExportPack(doc.d, doc.w->GetMapPane(), true);
			QVERIFY2(!exported, qPrintable("it says that it worked. Alerts: " + sAlerts.join(" | ")));
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains(file) && sAlerts[0].contains("not complete"), qPrintable(sAlerts[0]));
			QVERIFY(sAlertsInCommand.isEmpty());
		}
		no_new.reset();
#if IBM
		locked.reset();
#else
		full.reset();
		if (QFileInfo(path).isSymLink()) QVERIFY(QFile::remove(path));
#endif
		if (how == "folder") QVERIFY(QDir(path).removeRecursively());
		sAlerts.clear();
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		const QByteArray now = ReadAll(path.toStdString());
		QVERIFY2(now == good, qPrintable(file + ": " + FirstDifference(now, good)));
#endif
	}

	QString RunningWEDTests::FirstDifference(const QByteArray& now, const QByteArray& good)
	{
		const QByteArrayList a = now.split('\n'), b = good.split('\n');
		int n = 0;
		while (n < a.size() && n < b.size() && a[n] == b[n]) ++n;
		auto line = [n](const QByteArrayList& all) { return n < all.size() ? QString::fromLatin1(all[n].left(200).toPercentEncoding(" #./")) : QString("the end"); };
		return QString("%1 bytes in %2 lines, not %3 in %4. Line %5 is '%6', not '%7'").arg(now.size()).arg(a.size()).arg(good.size()).arg(b.size()).arg(n + 1).arg(line(a), line(b));
	}
	void RunningWEDTests::terrainObjectIsTheSame_data()
	{
		QTest::addColumn<int>("before");
		QTest::newRow("zeros") << 0;
		QTest::newRow("numbers") << 0x3F800000;							// 1.0 as a float
		QTest::newRow("large and small") << 0x7F000000;
	}
	void RunningWEDTests::terrainObjectIsTheSame()										// whatever was in the memory before
	{
#if HAS_GATEWAY
		QFETCH(int, before);
		Doc doc = NewDoc();
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		QFile tif(package + "hill.tif");
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		QImage picture(64, 64, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		QVERIFY(picture.save(package + "photo.png"));
		WED_Thing * world = WED_GetWorld(doc.d);
		QCOMPARE(AddTo(world, kPhoto), string());
		QCOMPARE(AddTo(world, kTerrain), string());
		WED_TerPlacement * hill = FindKind<WED_TerPlacement>(world);
		QVERIFY(hill);
		DSF_export_info_t info(doc.d);
		string resource;
		FillStack(before);
		QCOMPARE(WED_ExportTerrObj(hill, doc.d, package.toStdString(), &info, resource), 0);
		const QByteArray obj = ReadAll((package + "photo_Hill.obj").toStdString());
		const QRegularExpression point("^VT( -?\\d+\\.\\d{2}){3}( -?\\d+\\.\\d{4}){5}\r?$");		// 800 m wide, so cm are enough
		int points = 0;
		for (const QByteArray& line : obj.split('\n'))
		{
			if (!line.startsWith("VT")) continue;
			++points;
			QVERIFY2(point.match(QString::fromLatin1(line)).hasMatch(), line);
		}
		QVERIFY2(points > 50, qPrintable(QString::number(points)));
		QVERIFY(!obj.contains("NORMAL_METALNESS") && !obj.contains("BLEND_GLASS"));
#endif
	}

	void RunningWEDTests::polThatBreaksOff()											// would stay for good, as the export only writes one if there is none
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		const QString path = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "photo.pol"));
		pol_info_t info = { "photo.dds", "", tile_info(), 100, 100, false, false, "beaches", 1, 42, -71, 100, 64 };
		QVERIFY(WED_GetResourceMgr(doc.d)->WritePol(path.toStdString(), info));
		QVERIFY(ReadAll(path.toStdString()).contains("photo.dds"));
		{
#if IBM
			LockedBytes locked(path, 0);
#else
			FailingDisk full("full", { });
#endif
			QVERIFY(!WED_GetResourceMgr(doc.d)->WritePol(path.toStdString(), info));
		}
		QVERIFY(!QFile::exists(path));
#endif
	}

	void RunningWEDTests::polOfPng()													// without it X-Plane shows no orthophoto
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		gOrthoExport = 0;
		const string package = gPackageMgr->ComputePath(doc.name, "");
		QImage picture(64, 128, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		for (int x = 0; x < 64; ++x) for (int y = 0; y < 30; ++y) picture.setPixelColor(x, y, Qt::red);
		QVERIFY(picture.save(QString::fromStdString(package) + "source.bmp"));
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "source.bmp").constData()), string());
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		const QImage written(QString::fromStdString(package) + "photo.png");
		QCOMPARE(written.size(), picture.size());
		QVERIFY(written.pixelColor(20, 10) == QColor(Qt::red) && written.pixelColor(20, 100) == QColor(Qt::darkGreen));
		const QByteArray pol = ReadAll(package + "photo.pol");
		QVERIFY2(pol.contains("TEXTURE_NOWRAP photo.png") && QRegularExpression("LOAD_CENTER .* 128\\s").match(pol).hasMatch(), pol.isEmpty() ? "there is no .pol" : pol.constData());

		// One that can't be read. It isn't older than its source, so it isn't written again.
		QVERIFY(QFile::remove(QString::fromStdString(package) + "photo.pol"));
		QFile png(QString::fromStdString(package) + "photo.png");
		QVERIFY(png.open(QIODevice::WriteOnly) && png.write("no picture") > 0);
		png.close();
		std::filesystem::last_write_time(std::filesystem::u8path(package + "photo.png"), std::filesystem::file_time_type::clock::now() + std::chrono::hours(1));
		QVERIFY(!WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("photo.png") && sAlerts[0].contains("not complete"), qPrintable(sAlerts[0]));
#endif
	}

	void RunningWEDTests::cropKeepsThePictures_data()
	{
		QTest::addColumn<QString>("name");							// of the polygon with photo.png
		QTest::addColumn<QString>("file");							// another picture
		QTest::addColumn<QString>("used_as");						// what a second polygon says to use it, or a reference image
		QTest::newRow("differs in case") << "Photo" << "other.png" << "";		// one file with photo.png on Windows and the Mac
		QTest::newRow("same name") << "photo" << "other.png" << "";
		QTest::newRow("picture of another polygon") << "other" << "other.png" << "other.png";
		QTest::newRow("another polygon is called so") << "photo" << "other.png" << "other.png";		// photo_crop
		QTest::newRow("in other case") << "Other" << "other.png" << "other.png";
		QTest::newRow("with a folder and back") << "other" << "other.png" << "sub/../other.png";
		QTest::newRow("through a link") << "other" << "other.png" << "alias.png";
		QTest::newRow("other case of a letter with an accent") << QString::fromUtf8("\xC3\xA9lan") << QString::fromUtf8("\xC3\x89lan.png") << QString::fromUtf8("\xC3\x89lan.png");		// one file on Windows and the Mac
		QTest::newRow("reference image") << "other" << "other.png" << "reference";
	}
	void RunningWEDTests::cropKeepsThePictures()										// the .png of an orthophoto must not replace a picture of the user
	{
#if HAS_GATEWAY
		QFETCH(QString, name);
		QFETCH(QString, file);
		QFETCH(QString, used_as);
		const bool second = !used_as.isEmpty() && used_as != "reference";
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		gOrthoExport = 0;
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		QMap<QString, QByteArray> pictures;
		QVERIFY(QDir(package).mkpath("sub"));
		for (const QString& to : { QString("photo.png"), file })
		{
			const bool photo = to == "photo.png";
			QImage picture(64, 128, QImage::Format_RGB32);
			picture.fill(photo ? Qt::darkGreen : Qt::blue);
			QVERIFY(picture.save(package + to));
			std::filesystem::last_write_time(std::filesystem::u8path((package + to).toStdString()), std::filesystem::file_time_type::clock::now() - std::chrono::hours(photo ? 1 : 2));
			pictures[to] = ReadAll((package + to).toStdString());
		}
		if (used_as == "alias.png")
		{
			std::error_code err;
			std::filesystem::create_symlink(std::filesystem::u8path(file.toStdString()), std::filesystem::u8path((package + used_as).toStdString()), err);
			if (err) QSKIP("This user can't make links");			// Windows wants a right for it
		}
		QFile tif(package + "hill.tif");
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		WED_Thing * world = WED_GetWorld(doc.d);
		const QByteArray half = QByteArray(kPhoto).replace("\"texture_node.t\": 1", "\"texture_node.t\": 0.5");
		QCOMPARE(AddTo(world, QByteArray(half).replace("\"photo\"", '"' + name.toUtf8() + '"').constData()), string());
		if (second)
			QCOMPARE(AddTo(world, QByteArray(half).replace("photo.png", used_as.toUtf8()).replace("\"photo\"", name == "photo" ? "\"photo_crop\"" : "\"second\"").replace("42.0", "42.05").constData()), string());
		if (used_as == "reference")
			QCOMPARE(AddTo(world, QByteArray(kPhoto).replace("WED_DrapedOrthophoto", "WED_OverlayImage").replace("draped_orthophoto.resource", "overlay_image.file_path").replace("photo.png", file.toUtf8()).constData()), string());
		QCOMPARE(AddTo(world, kTerrain), string());
		QStringList before;
		for (int n = 0; n < 2; ++n)
		{
			sAlerts.clear();
			QVERIFY2(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true), qPrintable(sAlerts.join('|')));
			QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
			for (const QString& picture : pictures.keys())
				QVERIFY2(ReadAll((package + picture).toStdString()) == pictures[picture], qPrintable(picture + " was replaced"));
			const QStringList pols = QDir(package).entryList({ "*.pol" });
			QCOMPARE(pols.size(), second ? 2 : 1);
			QStringList textures;
			for (const QString& pol : pols)
			{
				const auto texture = QRegularExpression("TEXTURE_NOWRAP (.*?)\\s*\n").match(ReadAll((package + pol).toStdString())).captured(1);
				textures += texture;
				for (const QString& picture : pictures.keys())
					QVERIFY2(!FILE_is_same((package + texture).toStdString().c_str(), (package + picture).toStdString().c_str()), qPrintable(pol + " shows all of " + picture));
				QCOMPARE(QImage(package + texture).size(), QSize(64, 64));
				QVERIFY2(ReadAll((package + "Earth nav data/+40-080/+42-072.dsf").toStdString()).contains(pol.toUtf8()), qPrintable(pol));
			}
			const QStringList objects = QDir(package).entryList({ "*_Hill.obj" });
			QCOMPARE(objects.size(), 1);
			const auto of_hill = QRegularExpression("TEXTURE\\s+(.*?)\\s*\n").match(ReadAll((package + objects[0]).toStdString())).captured(1);
			QVERIFY2(textures.contains(of_hill), qPrintable("the terrain shows " + of_hill));
			QCOMPARE(QImage(package + of_hill).pixelColor(5, 5), QColor(Qt::darkGreen));
			const QStringList now = QDir(package).entryList(QDir::Files);
			if (n) QCOMPARE(now, before);							// the names don't change from one export to the next
			before = now;
		}
#endif
	}

	// The picture that X-Plane shows for a .pol: it drops the extension. packed: textures are compressed, which only X-Plane 11 can turn off.
	QString	RunningWEDTests::ShownPicture(const QString& package, const QString& pol, bool packed)
	{
		const QString texture = QRegularExpression("TEXTURE(_NOWRAP)? +(.*?)\\.\\w+\\s*\n").match(ReadAll((package + pol).toStdString())).captured(2);
		for (const char * end : { ".ktx2", packed ? ".dds" : ".png", packed ? ".png" : ".dds", ".bmp" })
			for (const QString& file : QDir(package).entryList(QDir::Files))
				if (!file.compare(texture + end, Qt::CaseInsensitive)) return file;
		return "";
	}
	QColor	RunningWEDTests::ColorOf(const QString& picture)					// of its upper part
	{
		ImageInfo image;
		if (LoadBitmapFromAnyFile(picture.toStdString().c_str(), &image)) return QColor();
		const unsigned char * p = image.data + image.height * 3 / 4 * (image.width * image.channels + image.pad) + image.width / 2 * image.channels;
		const QColor color(p[2], p[1], p[0]);
		DestroyBitmap(&image);
		return color;
	}
	bool		RunningWEDTests::IsColor(const QColor& a, const QColor& b)		// a .dds isn't exact
	{
		return a.isValid() && abs(a.red() - b.red()) + abs(a.green() - b.green()) + abs(a.blue() - b.blue()) < 30;
	}

	void RunningWEDTests::newPictureShows_data()
	{
		QTest::addColumn<QString>("source");
		QTest::addColumn<QStringList>("there");							// from before the first export
		QTest::newRow("other name") << "source.bmp" << QStringList();
		QTest::newRow("png") << "photo.png" << QStringList();			// WED's own name for a polygon with it
		QTest::newRow("bmp") << "photo.bmp" << QStringList();
		QTest::newRow("bmp, as .png first") << "photo.bmp" << QStringList({ "photo.pol" });
		QTest::newRow("exported as .dds") << "source.bmp" << QStringList({ "photo.dds", "photo.pol" });
		QTest::newRow("exported as both") << "source.bmp" << QStringList({ "photo.dds", "photo.png", "photo.pol" });
		QTest::newRow("in capitals") << "source.bmp" << QStringList({ "PHOTO.DDS", "photo.pol" });
		QTest::newRow(".ktx2") << "source.bmp" << QStringList({ "photo.ktx2" });
		QTest::newRow("the .dds is gone") << "source.bmp" << QStringList({ "photo.pol" });
		QTest::newRow("name with a space") << "source.bmp" << QStringList({ "my photo.pol" });
	}
	void RunningWEDTests::newPictureShows()												// after each export, in X-Plane, whatever the last one wrote
	{
#if HAS_GATEWAY
		QFETCH(QString, source);
		QFETCH(QStringList, there);
		const QByteArray name_of = there.contains("my photo.pol") ? "my photo" : "photo";
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		auto write = [&](const QString& name, const QByteArray& data)
		{
			QFile file(package + name);
			return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
		};
		QMap<QString, QByteArray> old;
		for (const QString& name : there)
		{
			old[name] = name.endsWith(".pol") ? QByteArray("A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP  " + name_of + ".dds\r\nSCALE 10 10\n# mine\n") : QByteArray("exported before " + name.toUtf8());
			QVERIFY(write(name, old[name]));
			std::filesystem::last_write_time(std::filesystem::u8path((package + name).toStdString()), std::filesystem::file_time_type::clock::now() - std::chrono::hours(2));
		}
		QVERIFY(write("hill.tif", ElevationTiff()));
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", source.toUtf8()).replace("\"photo\"", '"' + name_of + '"').replace("\"texture_node.t\": 1", "\"texture_node.t\": 0.5").constData()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());

		const QColor colors[] = { Qt::red, Qt::blue, Qt::green, Qt::white, Qt::yellow, Qt::black };
		QStringList files;
		int drawn = 0;
		for (int n = 0; n < 6; ++n)
		{
			gOrthoExport = n % 2 == (there.isEmpty() ? 1 : 0) ? 0 : 1;	// a package with an old .dds is exported as .png first
			QImage picture(64, 128, QImage::Format_RGB32);
			picture.fill(colors[n]);
			for (int x = 0; x < 64; ++x) for (int y = 0; y < 64; ++y) picture.setPixelColor(x, y, Qt::gray);		// the upper half, which the polygon doesn't use
			QVERIFY(picture.save(package + source));
			const QByteArray users = ReadAll((package + source).toStdString());
			sAlerts.clear();
			QVERIFY2(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true) && sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
			const QString pol = QRegularExpression("[\\w. ]+\\.pol").match(QString::fromLatin1(ReadAll((package + "Earth nav data/+40-080/+42-072.dsf").toStdString()))).captured();
			QVERIFY(!pol.isEmpty());
			const QByteArray text = ReadAll((package + pol).toStdString());
			if (source.startsWith("photo") && gOrthoExport) QCOMPARE(pol, QString("photo.pol"));		// the image of the polygon itself comes after a .dds
			if (source == "photo.bmp" && !gOrthoExport) QCOMPARE(pol, QString("photo_crop.pol"));		// only then
			if (old.contains(pol)) QCOMPARE(text, old[pol]);		// it can be the user's work, and its extension doesn't matter
			for (bool packed : { true, false })
			{
				if (!packed && source == "photo.png" && gOrthoExport) continue;		// not right in X-Plane 11 without compressed textures, see decision 233
				const QString shown = ShownPicture(package, pol, packed);
				const QColor color = ColorOf(package + shown);
				QVERIFY2(IsColor(color, colors[n]), qPrintable(QString("export %1: %2 shows %3, which is %4").arg(n + 1).arg(pol, shown, color.name())));
			}
			const pol_info_t * info;
			QVERIFY(WED_GetResourceMgr(doc.d)->GetPol(pol.toStdString(), info));		// WED itself
			if (!pol.contains(' ')) QVERIFY2(IsColor(ColorOf(QString::fromStdString(info->base_tex)), colors[n]), info->base_tex.c_str());
			for (QWidget * widget : QApplication::allWidgets())				// and its map, which draws the image as long as the document names it, not the part beside it
				if (auto canvas = qobject_cast<QOpenGLWidget *>(widget); canvas && canvas->isValid())
				{
					canvas->makeCurrent();
					ITexMgr * textures = WED_GetTexMgr(doc.d);
					TexRef image = textures->LookupTexture(source.toStdString().c_str(), false, tex_Compress_Ok | tex_Linear);
					QVERIFY(image);
					int height = 0;
					textures->GetTexInfo(image, nullptr, nullptr, nullptr, nullptr, nullptr, &height);
					QCOMPARE(height, 128);
					canvas->doneCurrent();
					++drawn;
					break;
				}
			const QString of_hill = QRegularExpression("TEXTURE\\s+(.*?)\\s*\n").match(ReadAll((package + name_of + "_Hill.obj").toStdString())).captured(1);
			QVERIFY2(of_hill.endsWith(gOrthoExport ? ".dds" : ".png") && text.contains(' ' + of_hill.chopped(3).toUtf8()), qPrintable("the terrain shows " + of_hill));
			QVERIFY(ReadAll((package + source).toStdString()) == users);
			for (const QString& name : there)							// no picture is deleted or replaced beside another one
				if (!name.endsWith(".pol") && !(gOrthoExport && there.size() == 2)) QVERIFY2(ReadAll((package + name).toStdString()) == old[name], qPrintable(name));
			if (n == 1) files = QDir(package).entryList(QDir::Files);
			if (n > 1) QCOMPARE(QDir(package).entryList(QDir::Files), files);		// not one more name each time
			if (gOrthoExport) for (const QString& name : there) old[name] = ReadAll((package + name).toStdString());
		}
		QCOMPARE(drawn, 6);
#endif
	}

	// Which .pol each polygon of a DSF shows, by its first point
	QMap<QString, QString>	RunningWEDTests::PolsOf(const QString& package)
	{
		string dsf = (package + "Earth nav data/+40-080/+42-072.dsf").toStdString();
		char * in[] = { dsf.data() };
		const QTemporaryDir dir;
		QMap<QString, QString> all;
		if (!DSF2Text(in, 1, dir.filePath("out.txt").toUtf8())) return all;
		QStringList defs;
		QString now;
		for (const QString& line : QString::fromUtf8(ReadAll(dir.filePath("out.txt").toStdString())).split('\n'))
			if (line.startsWith("POLYGON_DEF ")) defs += line.mid(12).trimmed();
			else if (line.startsWith("BEGIN_POLYGON ")) now = defs.value(line.split(' ')[1].toInt());
			else if (line.startsWith("POLYGON_POINT ") && !now.isEmpty()) all[line.split(' ')[2].left(6)] = std::exchange(now, QString());
		return all;
	}

	void RunningWEDTests::namesOfPicturesStay()										// whatever the order of the polygons. The pictures aren't written again, so with other names each would show the wrong one.
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		gOrthoExport = 0;
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		WED_Thing * world = WED_GetWorld(doc.d);
		for (const char * name : { "photo", "photo_crop" })
		{
			QImage picture(64, 64, QImage::Format_RGB32);
			picture.fill(strlen(name) == 5 ? Qt::red : Qt::blue);
			QVERIFY(picture.save(package + name + ".png"));
			QCOMPARE(AddTo(world, QByteArray(kPhoto).replace("photo.png", QByteArray(name) + ".png").replace("\"photo\"", '"' + QByteArray(name) + '"').replace("42.0", strlen(name) == 5 ? "42.0" : "42.05").constData()), string());
		}
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		const auto pols = PolsOf(package);
		QCOMPARE(pols.size(), 2);
		QVERIFY(pols.first() != pols.last());
		world->StartOperation("Order");
		world->GetNthChild(1)->SetParent(world, 0);
		world->CommitOperation();
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QCOMPARE(PolsOf(package), pols);
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
#endif
	}

	void RunningWEDTests::picturesOnADriveWithoutFileNumbers()						// some network drives. Each export took the picture of the last one for the user's, and made one more.
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget, ortho = gOrthoExport] { gExportTarget = before; gOrthoExport = ortho; gFileStepHook = nullptr; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		gOrthoExport = 0;
		gFileStepHook = [](const char * step, const char *) { return !strcmp(step, "id"); };
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		QImage picture(64, 64, QImage::Format_RGB32);
		picture.fill(Qt::red);
		QVERIFY(picture.save(package + "source.bmp") && picture.save(package + "other.png"));
		const QByteArray other = ReadAll((package + "other.png").toStdString());
		std::filesystem::last_write_time(std::filesystem::u8path((package + "other.png").toStdString()), std::filesystem::file_time_type::clock::now() - std::chrono::hours(2));
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "source.bmp").constData()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "source.bmp").replace("\"photo\"", "\"other\"").replace("42.0", "42.05").constData()), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "other.png").replace("\"photo\"", "\"third\"").replace("42.0", "42.1").constData()), string());
		for (int n = 0; n < 3; ++n)
		{
			sAlerts.clear();
			QVERIFY2(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true) && sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
			QCOMPARE(QDir(package).entryList({ "*.png", "*.pol" }), QStringList({ "other.png", "other_crop.png", "other_crop.pol", "photo.png", "photo.pol", "third.png", "third.pol" }));
			QVERIFY(ReadAll((package + "other.png").toStdString()) == other);
		}
#endif
	}

	void RunningWEDTests::uploadTextsThatCannotBeWritten()							// README.txt and COPYING of the pack
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		const string folder = dir.path().toStdString() + DIR_STR;
		GatewayUpload upload = { "tester", "", "Hello" };
		QCOMPARE(WED_WriteUploadTexts(folder, "Test Airport", "XTST", upload), string());
		QVERIFY(ReadAll(folder + "README.txt").contains("Hello") && ReadAll(folder + "COPYING").contains("GNU GENERAL PUBLIC LICENSE"));
		for (const char * name : { "README.txt", "COPYING" })
		{
			const QString path = dir.filePath(name);
			{
#if IBM
				LockedBytes locked(path, 0);
				QVERIFY(locked.locked);
				QCOMPARE(WED_WriteUploadTexts(folder, "Test Airport", "XTST", upload), folder + name);
#elif LIN
				QVERIFY(QFile::remove(path) && QFile::link("/dev/full", path));
				QCOMPARE(WED_WriteUploadTexts(folder, "Test Airport", "XTST", upload), folder + name);
				QVERIFY(QFile::remove(path));
#endif
			}
			QFile::remove(path);
			QVERIFY(QDir().mkpath(path + "/full"));
			QCOMPARE(WED_WriteUploadTexts(folder, "Test Airport", "XTST", upload), folder + name);
			QVERIFY(QDir(path).removeRecursively());
		}
#endif
	}

	void RunningWEDTests::forestOnBrokenElevations_data()
	{
		QTest::addColumn<QString>("to");
		QTest::newRow("package") << "package";
		QTest::newRow("only the airport") << "airport";				// as an upload does it. The terrain isn't part of it, so nobody else misses the elevations.
	}
	void RunningWEDTests::forestOnBrokenElevations()									// the trees would lose their heights
	{
#if HAS_GATEWAY
		QFETCH(QString, to);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		const string package = gPackageMgr->ComputePath(doc.name, "");
		auto elevations = [&](const QByteArray& data)
		{
			QFile tif(QString::fromStdString(package) + "hill.tif");
			return tif.open(QIODevice::WriteOnly) && tif.write(data) == data.size();
		};
		QVERIFY(elevations("no elevations"));
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, kTrees), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		QTemporaryDir dir;
		const string out = to == "package" ? package : dir.path().toStdString() + DIR_STR;
		WED_Thing * root = to == "package" ? WED_GetWorld(doc.d) : apt;
		set<WED_Thing *> problems;
		string error;
		QVERIFY2(!WED_ExportPackToPath(root, doc.d, out, problems, error), "it says that it worked");
		QVERIFY2(error.find("'Trees'") != string::npos && error.find("'Hill'") != string::npos && error.find("hill.tif") != string::npos, error.c_str());
		QCOMPARE(problems.size(), size_t(1));
		string name;
		(*problems.begin())->GetName(name);
		QCOMPARE(name, string("Trees"));
		QVERIFY(sAlerts.isEmpty());
		error.clear();
		if (to == "airport")
		{
			QVERIFY(!DSF_ExportAirportOverlay(doc.d, apt, out, problems, error));		// the other file of an upload
			QVERIFY2(error.find("'Trees'") != string::npos, error.c_str());
		}

		auto hide = [&](bool on)									// what the text says
		{
			for (int n = 0; n < WED_GetWorld(doc.d)->CountChildren(); ++n)
				if (auto ter = dynamic_cast<WED_TerPlacement *>(WED_GetWorld(doc.d)->GetNthChild(n)))
				{
					ter->StartOperation("Hide");
					SetHidden(ter, on);
					ter->CommitOperation();
				}
		};
		hide(true);
		problems.clear();
		error.clear();
		QVERIFY2(WED_ExportPackToPath(root, doc.d, out, problems, error), error.c_str());
		QVERIFY(error.empty() && problems.empty());
#endif
	}

	// 101 x 101 points from 42 N, 71.05 W, 0.001 degrees apart, all 100 m high. The rows come last, so a file that breaks off still opens.
	QByteArray	RunningWEDTests::ElevationTiff(quint32 format)
	{
		const int size = 101, ifd = 8, tags = 14, data = ifd + 2 + tags * 12 + 4, row = size * 2;
		QByteArray all("II*\0\x08\0\0\0", 8), more;
		auto put = [](QByteArray& to, auto value) { to.append((const char *) &value, sizeof(value)); };		// WED only runs on little-endian computers
		auto tag = [&](int id, int type, int count, quint32 value) { put(all, quint16(id)); put(all, quint16(type)); put(all, quint32(count)); put(all, value); };
		const int offsets = data, counts = offsets + size * 4, scale = counts + size * 4, tie = scale + 24, keys = tie + 48, rows = keys + 32;
		put(all, quint16(tags));
		tag(256, 4, 1, size);			// width
		tag(257, 4, 1, size);			// height
		tag(258, 3, 1, 16);				// bits
		tag(259, 3, 1, 1);				// not compressed
		tag(262, 3, 1, 1);				// black is 0
		tag(273, 4, size, offsets);		// one strip for each row
		tag(277, 3, 1, 1);				// samples
		tag(278, 4, 1, 1);				// rows in a strip
		tag(279, 4, size, counts);
		tag(284, 3, 1, 1);
		tag(339, 3, 1, format);			// 1 is unsigned
		tag(33550, 12, 3, scale);
		tag(33922, 12, 6, tie);
		tag(34735, 3, 16, keys);
		put(all, quint32(0));
		for (int n = 0; n < size; ++n) put(all, quint32(rows + n * row));
		for (int n = 0; n < size; ++n) put(all, quint32(row));
		for (double d : { 0.001, 0.001, 0.0 }) put(all, d);
		for (double d : { 0.0, 0.0, 0.0, -71.0505, 42.1005, 0.0 }) put(all, d);
		for (int k : { 1, 1, 0, 3, 1024, 0, 1, 2, 1025, 0, 1, 1, 2048, 0, 1, 4326 }) put(all, quint16(k));		// geographic, area, WGS 84
		for (int n = 0; n < size * size; ++n) put(all, quint16(100));
		return all;
	}

	void RunningWEDTests::treesWithoutElevation_data()
	{
		QTest::addColumn<QString>("why");
		QTest::addColumn<QString>("to");
		for (const char * why : { "outside", "gap", "-9999" })		// -9999 is a usual sign for a gap in such files, and no DSF can hold it
			for (const char * to : { "package", "airport" }) QTest::addRow("%s, %s", why, to) << why << to;
	}
	void RunningWEDTests::treesWithoutElevation()									// the writer of the DSF would throw, and an upload would say -32768 m
	{
#if HAS_GATEWAY
		QFETCH(QString, why);
		QFETCH(QString, to);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		const string package = gPackageMgr->ComputePath(doc.name, "");
		QByteArray elevations = ElevationTiff(2);					// signed
		if (why != "outside")
		{
			const qint16 none = why == "gap" ? -32768 : -9999;
			for (int at = elevations.size() - 101 * 101 * 2; at < elevations.size(); at += 2) memcpy(elevations.data() + at, &none, 2);
		}
		QFile tif(QString::fromStdString(package) + "hill.tif");
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(elevations) == elevations.size());
		tif.close();
		QImage picture(64, 64, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		QVERIFY(picture.save(QString::fromStdString(package) + "source.bmp"));
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "source.bmp").constData()), string());
		QCOMPARE(AddTo(apt, why == "outside" ? QByteArray(kTrees).replace("-71.018", "-71.06").constData() : kTrees), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		QTemporaryDir dir;
		const string out = to == "package" ? package : dir.path().toStdString() + DIR_STR;
		WED_Thing * root = to == "package" ? WED_GetWorld(doc.d) : apt;
		auto says = [&](const set<WED_Thing *>& problems, const string& error)
		{
			string name;
			if (problems.size() == 1) (*problems.begin())->GetName(name);
			return name == "Trees" && error.find("'Trees'") != string::npos && error.find("'Hill'") != string::npos && error.find("hill.tif") != string::npos &&
				error.find(why == "outside" ? "1 of its trees" : "3 of its trees") != string::npos && error.find("split the forest") != string::npos;
		};
		set<WED_Thing *> problems;
		string error;
		QVERIFY2(!WED_ExportPackToPath(root, doc.d, out, problems, error), "it says that it worked");
		QVERIFY2(says(problems, error), error.c_str());
		for (const char * file : { "photo.dds", "photo.pol", "photo_Hill.obj", "Earth nav data/+40-080/+42-072.dsf", "Earth nav data/apt.dat" })
			QVERIFY2(!QFile::exists(QString::fromStdString(out) + file), file);
		if (to == "airport")
		{
			problems.clear();
			error.clear();
			QVERIFY2(!DSF_ExportAirportOverlay(doc.d, apt, out, problems, error), "it says that it worked");		// the other file of an upload
			QVERIFY2(says(problems, error), error.c_str());
			QVERIFY(QDir(dir.path()).entryList({ "*.txt" }).isEmpty());
		}
		QVERIFY(sAlerts.isEmpty());

		for (int n = 0; n < WED_GetWorld(doc.d)->CountChildren(); ++n)		// what the text says
			if (auto ter = dynamic_cast<WED_TerPlacement *>(WED_GetWorld(doc.d)->GetNthChild(n)))
			{
				ter->StartOperation("Hide");
				SetHidden(ter);
				ter->CommitOperation();
			}
		problems.clear();
		error.clear();
		QVERIFY2(WED_ExportPackToPath(root, doc.d, out, problems, error), error.c_str());
		QVERIFY(error.empty() && problems.empty());
#endif
	}

	void RunningWEDTests::uploadTextOfTreesWithHeights()								// has the four numbers of each tree, and WED reads them back
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		QFile tif(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "hill.tif")));
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, kTrees), string());
		QCOMPARE(AddTo(WED_GetWorld(doc.d), kTerrain), string());
		QTemporaryDir dir;
		set<WED_Thing *> problems;
		string error, icao;
		QVERIFY2(DSF_ExportAirportOverlay(doc.d, apt, dir.path().toStdString() + DIR_STR, problems, error), error.c_str());
		apt->GetICAO(icao);
		const QString path = dir.filePath(QString::fromStdString(icao) + ".txt");
		QStringList points;
		int depth = 0;
		for (const QString& line : QString::fromUtf8(ReadAll(path.toStdString())).split('\n', Qt::SkipEmptyParts))
			if (line.startsWith("BEGIN_POLYGON ")) depth = line.trimmed().section(' ', 3).toInt();
			else if (line.startsWith("POLYGON_POINT ")) points += line.trimmed();
		QCOMPARE(points, QStringList({ "POLYGON_POINT -71.018000000 42.012000000 8.000000000 100.000000000", "POLYGON_POINT -71.012000000 42.012000000 8.000000000 100.000000000",
			"POLYGON_POINT -71.012000000 42.018000000 8.000000000 100.000000000" }));
		QCOMPARE(depth, 4);											// the same number as in the text of a binary DSF with such trees

		WED_GetWorld(doc.d)->StartOperation("Import");
		WED_Group * group = WED_Group::CreateTyped(doc.d->GetArchive());
		group->SetParent(WED_GetWorld(doc.d), 0);
		DSF_LeftOut left_out;
		const int result = WED_ImportText(path.toStdString().c_str(), group, &left_out);
		vector<WED_ForestPlacement *> forests;
		CollectRecursive(group, back_inserter(forests), WED_ForestPlacement::sClass);
		const int trees = forests.size() == 1 ? forests[0]->GetOuterRing()->GetNumPoints() : -1;
		WED_GetWorld(doc.d)->AbortOperation();
		QCOMPARE(result, int(dsf_ErrOK));
		QCOMPARE(trees, 3);
#endif
	}

	void RunningWEDTests::textToDSFKeepsTreesInPlace_data()
	{
		QTest::addColumn<QByteArray>("ending");
		for (const char * ending : { ".for", ".FOR", ".For" }) QTest::newRow(ending) << QByteArray(ending);
	}
	void RunningWEDTests::textToDSFKeepsTreesInPlace()								// height and elevation of a tree aren't the handle of a curve
	{
		QFETCH(QByteArray, ending);
		QTemporaryDir dir;
		const string text = dir.filePath("in.txt").toStdString(), dsf = dir.filePath("out.dsf").toStdString(), back = dir.filePath("back.txt").toStdString();
		QFile in(QString::fromStdString(text));
		QVERIFY(in.open(QIODevice::WriteOnly) && in.write("A\n800\nDSF2TEXT\n\nPROPERTY sim/west -72\nPROPERTY sim/east -71\nPROPERTY sim/north 43\nPROPERTY sim/south 42\n"
			"POLYGON_DEF lib/test/road.pol\nPOLYGON_DEF lib/test/trees" + ending + "\n"
			"BEGIN_POLYGON 1 767 4\nBEGIN_WINDING\nPOLYGON_POINT -71.4 42.4 8 100\nPOLYGON_POINT -71.41 42.41 8 101\nEND_WINDING\nEND_POLYGON\n") > 0);
		in.close();
		QVERIFY(Text2DSF(text.c_str(), dsf.c_str()));
		char * file = const_cast<char *>(dsf.c_str());
		QVERIFY(DSF2Text(&file, 1, back.c_str()));
		vector<double> numbers;
		for (const QString& line : QString::fromUtf8(ReadAll(back)).split('\n', Qt::SkipEmptyParts))
			if (line.startsWith("POLYGON_POINT "))
				for (const QString& number : line.trimmed().split(' ').mid(1)) numbers.push_back(number.toDouble());
		QCOMPARE(numbers.size(), size_t(8));
		const double want[8] = { -71.4, 42.4, 8, 100, -71.41, 42.41, 8, 101 };
		for (int n = 0; n < 8; ++n)
			QVERIFY2(fabs(numbers[n] - want[n]) < (n % 4 < 2 ? 1e-5 : 0.13), qPrintable(QString("%1 instead of %2").arg(numbers[n], 0, 'f', 6).arg(want[n])));
	}

	void RunningWEDTests::brokenElevations_data()
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<QString>("before");						// who reads the file before the terrain is exported
		for (const char * file : { "no TIFF", "breaks off" })
			for (const char * who : { "nobody", "map", "forest" }) QTest::addRow("%s, %s", file, who) << file << who;
		QTest::newRow("complex numbers") << "complex" << "nobody";
	}
	void RunningWEDTests::brokenElevations()
	{
#if HAS_GATEWAY
		QFETCH(QString, file);
		QFETCH(QString, before);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		WED_Thing * world = WED_GetWorld(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		const QByteArray good = ElevationTiff();
		auto elevations = [&](const QByteArray& data)
		{
			QFile tif(package + "hill.tif");
			return tif.open(QIODevice::WriteOnly) && tif.write(data) == data.size();
		};
		QVERIFY(elevations(file == "breaks off" ? good.left(good.size() - 5000) :		// the last 25 rows are missing, and the terrain is in them
			file == "complex" ? ElevationTiff(5) : QByteArray("no elevations")));
		QImage picture(64, 64, QImage::Format_RGB32);
		picture.fill(Qt::darkGreen);
		QVERIFY(picture.save(package + "photo.png"));
		QCOMPARE(AddTo(world, kPhoto), string());
		if (before == "forest")
			QCOMPARE(AddTo(world, kTrees), string());
		QCOMPARE(AddTo(world, kTerrain), string());
		if (before == "map")
		{
			doc.Select("Hill");
			doc.w->MenuPicked(wed_ZoomSelection);
			QTest::qWait(300);
		}
		const string obj = (package + "photo_Hill.obj").toStdString();
		const std::filesystem::path tif = std::filesystem::u8path((package + "hill.tif").toStdString());
		const auto time = std::filesystem::last_write_time(tif);
		for (int n = 0; n < 2; ++n)
		{
			sAlerts.clear();
			const bool exported = WED_DoExportPack(doc.d, doc.w->GetMapPane(), true);
			QVERIFY2(!exported, qPrintable(QString("export %1 says that it worked. The object has %2 points. ").arg(n + 1).arg(ReadAll(obj).count("\nVT")) + sAlerts.join('|')));
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains("'Hill'") && sAlerts[0].contains("hill.tif"), qPrintable(sAlerts[0]));
			QVERIFY(!FILE_exists(obj.c_str()));
			QTest::qWait(100);										// it is selected now, so the map draws it
		}
		QVERIFY(elevations(good));									// repaired while WED runs, by a copy that keeps the time
		std::filesystem::last_write_time(tif, time);
		sAlerts.clear();
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QVERIFY(ReadAll(obj).count("\nVT") > 50);
		QVERIFY(sAlertsInCommand.isEmpty());
#endif
	}

	void RunningWEDTests::brokenElevationsAreReadOnce()								// the map asks for them at each redraw
	{
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const std::filesystem::path path = std::filesystem::u8path(gPackageMgr->ComputePath(doc.name, "hill.tif"));
		const QByteArray good = ElevationTiff(), bad = ElevationTiff(5);				// complex numbers
		QCOMPARE(bad.size(), good.size());
		auto write = [&](const QByteArray& data, std::filesystem::file_time_type time)
		{
			QFile tif(path);
			if (!tif.open(QIODevice::WriteOnly) || tif.write(data) != data.size()) return false;
			tif.close();
			std::filesystem::last_write_time(path, time);
			return true;
		};
		const auto now = std::filesystem::file_time_type::clock::now();
		const dem_info_t * dem;
		QVERIFY(!rmgr->GetDem("hill.tif", dem));								// not there yet
		QVERIFY(write(bad, now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));
		QVERIFY2(!rmgr->GetDem("hill.tif", dem), "it was read again");			// looks like the same file
		QVERIFY(write(good, now + std::chrono::milliseconds(10)));
		QVERIFY(rmgr->GetDem("hill.tif", dem));
		QCOMPARE(dem->mWidth, 101);

		rmgr->Purge();
		QVERIFY(write(bad, now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));
		rmgr->Purge();
		QVERIFY(rmgr->GetDem("hill.tif", dem));
		rmgr->Purge();
		QVERIFY(write(bad + "more", now));
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QVERIFY(write(good, now));												// another size at the same time
		QVERIFY(rmgr->GetDem("hill.tif", dem));
	}

	void RunningWEDTests::brokenElevationsAreLoggedOnce()							// not at each redraw
	{
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const QString path = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "hill.tif"));
		auto time = std::filesystem::file_time_type::clock::now();
		auto write = [&](const QByteArray& data)							// each at another time, as two writes can be in the same tick of the system's clock
		{
			QFile tif(path);
			if (!tif.open(QIODevice::WriteOnly) || tif.write(data) != data.size()) return false;
			tif.close();
			std::filesystem::last_write_time(std::filesystem::u8path(path.toStdString()), time += std::chrono::seconds(1));
			return true;
		};
		const dem_info_t * dem;
		auto lines = [&](int calls)
		{
			LogCatcher log;
			for (int n = 0; n < calls; ++n) if (rmgr->GetDem("hill.tif", dem)) return -1;
			return int(log.Text().count("hill.tif"));
		};
		QCOMPARE(lines(3), 1);												// not there
		QVERIFY(write("This is no TIFF"));
		QCOMPARE(lines(3), 1);
		QVERIFY(write(QByteArray("II*\0\x08\0\0\0\0\0\0\0\0\0", 14)));		// one without any tags, so without a place too
		QCOMPARE(lines(3), 1);
		rmgr->ForgetBadFiles();												// as an export does
		QCOMPARE(lines(3), 1);
		QVERIFY(write(ElevationTiff(5)));									// complex numbers
		QCOMPARE(lines(3), 1);
		QVERIFY(write(ElevationTiff()));
		QVERIFY(rmgr->GetDem("hill.tif", dem));
	}

	void RunningWEDTests::brokenObjectsAreReadOnce_data()
	{
		QTest::addColumn<QByteArray>("good");
		QTest::newRow("shed.obj") << QByteArray("A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\n");
		QTest::newRow("shed.agp") << QByteArray("A\n1000\nAG_POINT\n\nTEXTURE x.png\nTILE 0 0 1 1\n");
	}
	void RunningWEDTests::brokenObjectsAreReadOnce()									// or looked for, if they are missing: the map asks at each redraw
	{
		QFETCH(QByteArray, good);
		const QByteArray name = QTest::currentDataTag(), exports = "A\n800\nLIBRARY\nEXPORT lib/test/" + name + " " + name + "\n";
		ExtraLibrary lib({ { "library.txt", exports } });
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const QString path = lib.dir.filePath(name);
		const string vpath = "lib/test/" + name.toStdString();
		QByteArray bad = good;
		bad.replace(name.endsWith("obj") ? "OBJ" : "AG_POINT", name.endsWith("obj") ? "XXX" : "XX_POINT");
		auto write = [&](const QByteArray& data, std::filesystem::file_time_type time)
		{
			QFile f(path);
			if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) return false;
			f.close();
			std::filesystem::last_write_time(std::filesystem::u8path(path.toStdString()), time);
			return true;
		};
		auto reads = [&]										// as the map does it
		{
			const XObj8 * o;
			const agp_t * a;
			return rmgr->GetObj(vpath, o) || rmgr->GetAGP(vpath, a);
		};
		const auto now = std::filesystem::file_time_type::clock::now();
		QVERIFY(!reads());
		QVERIFY(write(good, now));
		QVERIFY(reads());										// it was only missing
		rmgr->Purge();
		QVERIFY(write(bad, now));
		{
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QVERIFY(!reads());
			QCOMPARE(log.Text().count(name), name.endsWith("obj") ? 2 : 1);		// an .obj is also tried as an .agp
		}
		QVERIFY(write(good, now));
		QVERIFY2(!reads(), "it was read again");				// looks like the same file
		QVERIFY(write(good, now + std::chrono::milliseconds(10)));
		QVERIFY(reads());

		rmgr->Purge();
		QVERIFY(write(bad, now));
		QVERIFY(!reads());
		QVERIFY(write(good, now));
		rmgr->ForgetBadFiles();									// as an export does
		QVERIFY(reads());
	}

	// Asks for it as the map does: each .obj as an .agp too
	bool	RunningWEDTests::Reads(const Doc& doc, const string& path)
	{
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const XObj8 * o;
		const agp_t * a;
		const dem_info_t * d;
		return path.ends_with(".tif") ? rmgr->GetDem(path, d) : rmgr->GetObj(path, o) || rmgr->GetAGP(path, a);
	}
// 8 and 800 m wide
#define SMALL_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT -4 0 0 0 1 0 0 0\nVT 4 0 0 0 1 0 0 0\nVT 0 0 3 0 1 0 0 0\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n"
#define LARGE_OBJ	"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT -400 0 0 0 1 0 0 0\nVT 400 0 0 0 1 0 0 0\nVT 0 0 300 0 1 0 0 0\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n"

	void RunningWEDTests::missingFileIsAdded_data()
	{
		QTest::addColumn<QString>("name");
		QTest::addColumn<QByteArray>("good");
		QTest::addColumn<QString>("added");
		for (const char * added : { "same", "upper case", "after a broken one", "broken and repaired" })
		{
			QTest::addRow("obj, %s", added) << "shed.obj" << QByteArray(GOOD_OBJ) << added;
			QTest::addRow("agp, %s", added) << "shed.agp" << QByteArray(GOOD_AGP) << added;
			QTest::addRow("tif, %s", added) << "hill.tif" << ElevationTiff() << added;
		}
	}
	void RunningWEDTests::missingFileIsAdded()								// while the document is open. WED also finds it if it is written in other upper and lower case.
	{
		QFETCH(QString, name);
		QFETCH(QByteArray, good);
		QFETCH(QString, added);
		const bool tif = name.endsWith("tif");
		ExtraLibrary lib({ { "library.txt", ("A\n800\nLIBRARY\nEXPORT lib/test/" + name + " " + name + "\n").toUtf8() } });
		Doc doc = NewDoc();
		const QDir dir(tif ? QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")) : lib.dir.path());
		const string path = (tif ? name : "lib/test/" + name).toStdString();
		auto time = std::filesystem::file_time_type::clock::now();
		auto write = [&](const QString& as, const QByteArray& data)
		{
			QFile f(dir.filePath(as));
			if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) return false;
			f.close();
			std::filesystem::last_write_time(std::filesystem::u8path(f.fileName().toStdString()), time += std::chrono::seconds(1));
			return true;
		};
		QVERIFY(!Reads(doc, path) && !Reads(doc, path));
		const QByteArray broken = tif ? ElevationTiff(5) : QByteArray("A\n800\nNONE\n");
		if (added.contains("broken"))
		{
			QVERIFY(write(name.toUpper(), broken));
			QTest::qWait(1500);
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QVERIFY(!Reads(doc, path));
			const int lines = QString::fromUtf8(log.Text()).count(QRegularExpression(name, QRegularExpression::CaseInsensitiveOption));
			QCOMPARE(lines, name.endsWith("obj") ? 2 : 1);								// read once
		}
		QVERIFY(write(added == "same" || added == "after a broken one" ? name : name.toUpper(), good));
		QTRY_VERIFY(Reads(doc, path));
	}

	void RunningWEDTests::fileIsFinishedWhileItIsRead()						// the map asks at any moment of it
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/shed.obj shed.obj\n" } });
		Doc doc = NewDoc();
		const QString path = lib.dir.filePath("shed.obj");
		QElapsedTimer clock;
		clock.start();
		int n = 0;
		for (; n < 3000 && clock.elapsed() < 20000; ++n)
		{
			WED_GetResourceMgr(doc.d)->Purge();
			while (QFile::exists(path) && !QFile::remove(path)) { }
			std::atomic<bool> done { false };
			std::thread writer([&]
			{
				const auto begin = std::chrono::steady_clock::now();	// no sleep: on Windows that takes one or more ms
				while (std::chrono::steady_clock::now() - begin < std::chrono::microseconds(200 + n % 97)) { }
				QFile f(path);
				while (!f.open(QIODevice::WriteOnly)) { }		// Windows: it is being read
				f.write(GOOD_OBJ);
				f.close();
				done = true;
			});
			while (!done && !Reads(doc, "lib/test/shed.obj")) { }
			writer.join();
			QVERIFY2(Reads(doc, "lib/test/shed.obj"), qPrintable(QString("lost in round %1").arg(n)));
		}
		QVERIFY2(n >= 500, qPrintable(QString("only %1 rounds, that says nothing").arg(n)));
	}

	void RunningWEDTests::fileOpensOnlyWhileItIsRead()						// a virus scanner or a copy program has held it until then, and it keeps its size and time
	{
#if IBM
		QSKIP("Needs the permissions of Unix");
#else
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/shed.obj shed.obj\n" }, { "shed.obj", GOOD_OBJ } });
		Doc doc = NewDoc();
		const string path = lib.dir.filePath("shed.obj").toStdString();
		QCOMPARE(chmod(path.c_str(), 0), 0);
		if (access(path.c_str(), R_OK) == 0) QSKIP("This user can read everything");
		QElapsedTimer clock;
		clock.start();
		for (int n = 0; n < 5000 && clock.elapsed() < 10000; ++n)
		{
			WED_GetResourceMgr(doc.d)->Purge();
			chmod(path.c_str(), 0);
			std::atomic<bool> done { false };
			std::thread other([&]
			{
				std::this_thread::sleep_for(std::chrono::microseconds(n % 97));
				chmod(path.c_str(), 0600);
				done = true;
			});
			while (!done && !Reads(doc, "lib/test/shed.obj")) { }
			other.join();
			QVERIFY2(Reads(doc, "lib/test/shed.obj"), qPrintable(QString("lost in round %1").arg(n)));
		}
#endif
	}

	void RunningWEDTests::agpWithMissingObject_data()
	{
		QTest::addColumn<QByteArray>("lines");
		QTest::addColumn<int>("found");
		QTest::newRow("first") << QByteArray("OBJECT gone.obj\nOBJECT here.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n") << 1;
		QTest::newRow("last") << QByteArray("OBJECT here.obj\nOBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n") << 1;
		QTest::newRow("only one") << QByteArray("OBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n") << 0;
		QTest::newRow("two are missing") << QByteArray("OBJECT gone.obj\nOBJECT here.obj\nOBJECT never.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\nOBJ_DRAPED 1 1 0 2 0 0\n") << 1;
		QTest::newRow("from the library") << QByteArray("OBJECT lib/test/gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n") << 0;
	}
	void RunningWEDTests::agpWithMissingObject()								// it is named in the log, and appears when its file is added
	{
		QFETCH(QByteArray, lines);
		QFETCH(int, found);
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/gone.obj gone.obj\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\n" + lines }, { "here.obj", GOOD_OBJ } });
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		auto count = [&]
		{
			const agp_t * agp;
			return rmgr->GetAGP("lib/test/yard.agp", agp) && agp->tiles.size() == 1 ? int(agp->tiles[0].objs.size()) : -1;
		};
		{
			LogCatcher log;
			for (int n = 0; n < 3; ++n) QCOMPARE(count(), found);
			const QByteArray text = log.Text();
			QCOMPARE(text.count("can not load object"), lines.count("never.obj") + 1);		// so the .agp is read only once
			QVERIFY2(text.contains("gone.obj in lib/test/yard.agp"), text.constData());
		}
		QFile gone(lib.dir.filePath("gone.obj"));
		QVERIFY(gone.open(QIODevice::WriteOnly) && gone.write(GOOD_OBJ) > 0);
		gone.close();
		QTRY_COMPARE(count(), found + 1);
	}

	void RunningWEDTests::objectWithoutTriangles()							// as X-Plane's light3_upwash.obj. Its box used to be what was in the memory
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/light.obj light.obj\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nOBJECT light.obj\nTILE 0 0 8 6\nOBJ_DRAPED 4 3 0 0 0 0\n" },
			{ "light.obj", "A\n800\nOBJ\n\nPOINT_COUNTS 0 0 0 0\nLIGHT_NAMED airplane_landing 0 5 0\n" } });
		XObj8 read;
		for (float * side : { read.xyz_min, read.xyz_max }) std::fill(side, side + 3, 1e28f);
		QVERIFY(XObj8Read(lib.dir.filePath("light.obj").toStdString().c_str(), read));
		for (const float * side : { read.xyz_min, read.xyz_max })
			for (int n = 0; n < 3; ++n) QCOMPARE(side[n], 0.0f);

		Doc doc = NewDoc();
		const agp_t * agp;
		QVERIFY(WED_GetResourceMgr(doc.d)->GetAGP("lib/test/yard.agp", agp));
		const agp_t::tile_t& tile = agp->tiles.at(0);
		QCOMPARE(tile.objs.size(), size_t(1));
		QVERIFY(tile.xyz_max[0] - tile.xyz_min[0] == 8 && tile.xyz_max[1] == 0 && tile.xyz_min[1] == 0 && tile.xyz_max[2] - tile.xyz_min[2] == 6);
		const WED_ObjPlacement * light = AddObject(doc, "lib/test/light.obj");
		QVERIFY(light->GetVisibleMeters() == 0 && light->GetVisibleDeg() == 0);
		QVERIFY(light->Cull(Bbox2(-1, -1, 1, 1)));			// so it can be seen and selected
		Library library(doc);
		library.packs->setCurrentText("All Libraries");
		library.list->expandAll();
		Preview preview(doc);
		for (const char * name : { "light.obj", "yard.agp" })
		{
			library.Pick(name);
			QVERIFY2(preview.info->text().contains("max h=0.0"), qPrintable(preview.info->text()));
		}
	}

	void RunningWEDTests::sizeOfObjectThatComesLater_data()
	{
		QTest::addColumn<string>("name");
		QTest::newRow("object") << string("lib/test/gone.obj");
		QTest::newRow("part of an .agp") << string("lib/test/yard.agp");
	}
	void RunningWEDTests::sizeOfObjectThatComesLater()						// the map leaves out what is too small or beside the picture
	{
		QFETCH(string, name);
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/gone.obj gone.obj\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nOBJECT gone.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n" } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, name.c_str());
		auto degrees = [&] { o->GetVisibleMeters(); return o->GetVisibleDeg(); };	// as when it is drawn
		QVERIFY(degrees() < 0.001 || degrees() >= 0.1);
		QFile gone(lib.dir.filePath("gone.obj"));
		QVERIFY(gone.open(QIODevice::WriteOnly) && gone.write(LARGE_OBJ) > 0);
		gone.close();
		QTRY_VERIFY(degrees() > 0.004 && degrees() < 0.1);
		QVERIFY(o->GetVisibleMeters() > 390 && o->GetVisibleMeters() < 2000);
	}

	WED_ObjPlacement *	RunningWEDTests::AddObject(const Doc& doc, const char * resource)		// the last one in the world
	{
		WED_Thing * world = WED_GetWorld(doc.d);
		world->StartCommand("Test");
		WED_ObjPlacement * o = WED_ObjPlacement::CreateTyped(world->GetArchive());
		o->SetResource(resource);
		o->SetParent(world, world->CountChildren());
		world->CommitCommand();
		return o;
	}
	WED_ObjPlacement *	RunningWEDTests::LastObject(const Doc& doc)
	{
		WED_Thing * world = WED_GetWorld(doc.d);
		return static_cast<WED_ObjPlacement *>(world->GetNthChild(world->CountChildren() - 1));
	}

	void RunningWEDTests::sizeFollowsResource()								// also if that is changed in the Selection tab, and by undo
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/small.obj small.obj\nEXPORT lib/test/large.obj large.obj\n" },
			{ "small.obj", SMALL_OBJ }, { "large.obj", LARGE_OBJ } });
		Doc doc = NewDoc();
		WED_ObjPlacement * o = AddObject(doc, "lib/test/small.obj");
		auto is_large = [&] { const double deg = LastObject(doc)->GetVisibleDeg(), m = LastObject(doc)->GetVisibleMeters(); return deg > 0.004 && m > 390 ? 1 : deg < 0.001 && m < 6 ? 0 : -1; };
		QCOMPARE(is_large(), 0);
		PropertyVal_t val;
		val.prop_kind = prop_String;
		val.string_val = "lib/test/large.obj";
		o->StartCommand("Change Resource");
		o->SetNthProperty(o->FindProperty("Resource"), val);
		o->CommitCommand();
		QCOMPARE(is_large(), 1);
		doc.w->HandleCommand(gui_Undo);
		QCOMPARE(is_large(), 0);
		doc.w->HandleCommand(gui_Redo);
		QCOMPARE(is_large(), 1);
	}

	void RunningWEDTests::missingObjectsCostNothingToMeasure()				// the map asks at each redraw how large they are, also for those that are too small to be drawn
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/gone.obj gone.obj\n" } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, "lib/test/gone.obj");
		const std::filesystem::path file(lib.dir.filePath("gone.obj").toStdU16String());
		o->GetVisibleMeters();
		double asks = 1e9, looks = 1e9;
		for (int round = 0; round < 5; ++round)				// the best of them, as the machine can be busy
		{
			QElapsedTimer clock;
			clock.start();
			for (int n = 0; n < 2000; ++n) o->GetVisibleMeters();
			asks = min(asks, clock.nsecsElapsed() / 1e6);
			clock.start();
			std::error_code error;
			for (int n = 0; n < 2000; ++n) (void) std::filesystem::exists(file, error);
			looks = min(looks, clock.nsecsElapsed() / 1e6);
		}
		QVERIFY2(asks < looks, qPrintable(QString("%1 ms, and as many looks at the disk take %2 ms").arg(asks).arg(looks)));
	}

	void RunningWEDTests::sizeOfObjectThatALibraryGets()						// while the document is open
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\n" }, { "large.obj", LARGE_OBJ } });
		Doc doc = NewDoc();
		const WED_ObjPlacement * o = AddObject(doc, "lib/test/large.obj");
		QVERIFY(o->GetVisibleMeters() < 390);
		QFile list(lib.dir.filePath("library.txt"));
		QVERIFY(list.open(QIODevice::WriteOnly) && list.write("A\n800\nLIBRARY\nEXPORT lib/test/large.obj large.obj\n") > 0);
		list.close();
		gPackageMgr->Rescan(true);
		QVERIFY(o->GetVisibleMeters() > 390);
	}

	void RunningWEDTests::agpWithMissingFacades()								// the log says which
	{
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nFACADE lib/one.fac\nFACADE lib/two.fac\nTILE 0 0 1 1\nFAC 0 3 0 0 1 0 1 1\nFAC 1 3 0 0 1 0 1 1\n" } });
		Doc doc = NewDoc();
		const agp_t * agp;
		LogCatcher log;
		QVERIFY(WED_GetResourceMgr(doc.d)->GetAGP("lib/test/yard.agp", agp));
		QCOMPARE(int(agp->tiles[0].facs.size()), 0);
		const QByteArray text = log.Text();
		QVERIFY2(text.count("facade lib/one.fac") == 1 && text.count("facade lib/two.fac") == 1, text.constData());
	}
	void RunningWEDTests::damagedAgp_data()
	{
		QTest::addColumn<QByteArray>("lines");
		QTest::addColumn<int>("objects");							// and facades in the first tile, or -1 if it can't be used
		const QByteArray tile = "TILE 0 0 1 1\n", files = "OBJECT one.obj\nFACADE lib/test/new.fac\nFACADE lib/test/old.fac\n";
		QTest::newRow("nothing") << QByteArray() << -1;
		QTest::newRow("only its number") << QByteArray("TILE_ID 3\n") << -1;
		QTest::newRow("only a rotation") << QByteArray("ROTATION 1\n") << -1;
		QTest::newRow("only files") << files << -1;
		QTest::newRow("no CUT_H") << QByteArray("SUB_GRID 0 0 1 1\nCUT_V 0\nCUT_V 1\nEND_CUTS\n") << -1;
		QTest::newRow("no CUT_V") << QByteArray("SUB_GRID 0 0 1 1\nCUT_H 0\nCUT_H 1\nEND_CUTS\n") << -1;
		for (const char * early : { "ANCHOR_PT 0.5 0.5", "CROP_POLY 0 0 1 0 1 1", "OBJ_DRAPED 0 0 0 0 0 0", "OBJ_GRADED 0 0 0 0 0 0", "OBJ_SCRAPER 0 0 0 0 0 10 1", "OBJ_DELTA 0 0 0 0 0 0 0",
				"FAC 0 3 0 0 1 0 1 1", "FAC_WALLS 0 3 0 0 0 1 0 0 1 1 0" })
			QTest::addRow("%s before the tile", early) << files + early + "\n" + tile << -1;
		QTest::newRow("tile") << tile << 0;
		QTest::newRow("breaks off after TILE") << QByteArray("TILE") << -1;
		QTest::newRow("breaks off after TILE, at the end of a page") << QByteArray("PAGE TILE") << -1;
		QTest::newRow("breaks off in the tile") << QByteArray("TILE 0 0") << 0;
		QTest::newRow("cuts without an end") << QByteArray("SUB_GRID 0 0 1 1\nCUT_H 0\nCUT_H 1\n") << 0;
		QTest::newRow("cuts") << QByteArray("SUB_GRID 0 0 1 1\nCUT_H 0\nCUT_H 1\nCUT_V 0\nCUT_V 1\nEND_CUTS\n") << 0;
		QTest::newRow("objects that aren't there") << files + tile + "OBJ_DRAPED 0 0 0 1 0 0\nOBJ_DRAPED 0 0 0 -1 0 0\nOBJ_SCRAPER 0 0 0 9 0 10 1\nOBJ_DELTA 0 0 0 0 9 0 0\nFAC 2 3 0 0 1 0 1 1\nFAC_WALLS -1 3 0 0 0 1 0 0\nOBJ_DRAPED 0 0 0 0 0 0\n" << 1;
		QTest::newRow("object for WED before the others") << "#object_wed one.obj\n" + files + tile + "OBJ_DRAPED 0 0 0 0 0 0\n" << 1;
		QTest::newRow("object for WED") << QByteArray("OBJECT gone.obj\n#object_wed one.obj\n") + tile + "OBJ_DRAPED 0 0 0 0 0 0\n" << 1;
		QTest::newRow("facades") << files + tile + "FAC 0 3 0 0 1 0 1 1\nFAC 1 3 0 0 1 0 1 1\nFAC_WALLS 0 3 0 0 0 1 0 0 1 1 7\nFAC_WALLS 1 3 0 0 0 1 0 0 1 1 7\n" << 4;
		QTest::newRow("facades with a wall below 0") << files + tile + "FAC_WALLS 0 3 0 0 -999999 1 0 -999999 1 1 -999999\nFAC_WALLS 1 3 0 0 -999999 1 0 -999999 1 1 -999999\n" << 2;
		QTest::newRow("facades with too few points") << files + tile + "FAC 0 3\nFAC 1 3\nFAC 0 3 0 0\nFAC 1 3 0 0\nFAC_WALLS 0 3\nFAC_WALLS 1 3 0 0 0\n" << 0;
		QTest::newRow("facades without an end") << "TEXTURE_SCALE 0 0\n" + files + tile + "FAC 0 3 0 0 1 0 1 1\nFAC 1 3 0 0 1 0 1 1\n" << 0;
		QTest::newRow("facades as large as can be") << files + tile + "FAC 0 999 0 0 9999 0 9999 9999\nFAC 1 999 0 0 9999 0 9999 9999\n" << 2;
		QTest::newRow("facades that are too high") << files + tile + "FAC 0 1000003 0 0 1 0 1 1\nFAC 1 1000003 0 0 1 0 1 1\nFAC_WALLS 0 1000 0 0 0 1 0 0\nFAC_WALLS 1 -1000 0 0 0 1 0 0\n" << 0;
		QTest::newRow("facades that are too long") << files + tile + "FAC 0 3 0 0 10000 0 1 1\nFAC_WALLS 1 3 0 0 0 0 -10000 0\n" << 0;
		QTest::newRow("folders of the library") << "OBJECT lib/test\nFACADE lib\n" + tile + "OBJ_DRAPED 0 0 0 0 0 0\nFAC 0 3 0 0 1 0 1 1\n" << 0;
		QTest::newRow("two points") << files + tile + "ANCHOR_PT 0.5 0.5\nFAC 0 3 0 0 1 0\nFAC_WALLS 1 3 0 0 0 1 0 0\n" << 2;
		QTest::newRow("rotation without an end") << "ROTATION 2000000001\n" + files + tile + "OBJ_DRAPED 0 0 0 0 0 0\n" << 1;
		QTest::newRow("texture outside of the disk") << "TEXTURE " + QByteArray(1000, '.') + "/x.png\n" + tile << 0;
		for (const char * words : { "CROP_POLY 0 0 1 0 1 word", "CROP_POLY word", "FAC 0 3 0 0 1 0 1e5 1", "FAC_WALLS 0 3 0 0 0 1 0 0 word", "OBJ_DRAPED one two" })
			QTest::addRow("%s", words) << files + tile + words + "\n" << -2;
	}
	void RunningWEDTests::damagedAgp()										// is missing, or shown without what is damaged, but nothing crashes or hangs
	{
		QFETCH(QByteArray, lines);
		QFETCH(int, objects);
		if (lines.startsWith("PAGE ")) lines = QByteArray(4096 - QByteArray("A\n1000\nAG_POINT\n\nTEXTURE x.png\nTILE").size(), '\n') + "TILE";	// nothing can be read behind such a file
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		gExportTarget = wet_gateway;
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\nEXPORT lib/test/one.obj one.obj\nEXPORT lib/test/new.fac new.fac\nEXPORT lib/test/old.fac old.fac\n" },
			{ "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\n" + lines }, { "one.obj", LARGE_OBJ }, FENCES });
		Doc doc = NewDoc();
		LogCatcher log;
		for (int n = 0; n < 3; ++n)
		{
			const agp_t * agp = nullptr;
			const bool loads = WED_GetResourceMgr(doc.d)->GetAGP("lib/test/yard.agp", agp);
			if (objects == -2) QVERIFY(loads && !agp->tiles.empty());
			else
			{
				QCOMPARE(loads, objects >= 0);
				if (loads) QCOMPARE(int(agp->tiles.front().objs.size() + agp->tiles.front().facs.size()), objects);
			}
			if (loads && string(QTest::currentDataTag()) == "facades")
			{
				QCOMPARE(int(agp->tiles.front().facs[2].locs.size()), 3);
				QVERIFY((agp->tiles.front().facs[2].walls == vector<int>{ 0, 0, 7 }));
			}
		}
		const int count = log.Text().count("yard.agp");
		if (objects == -1) QCOMPARE(count, 1);						// once, not at each redraw

		WED_ObjPlacement * o = AddObject(doc, "lib/test/yard.agp");
		o->StartCommand("Lift");
		o->SetCustomMSL(5, true);
		o->CommitCommand();
		(void) o->GetTowerViewHgt();
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.w->MenuPicked(wed_ZoomSelection);
		doc.w->GetMapPane()->GetMap()->ZoomShowArea(-0.0001, -0.0001, 0.0001, 0.0001);
		doc.w->UpdateNow();
		QTest::qWait(50);
		validation_error_vector problems;
		WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems);
		QCOMPARE(log.Text().count("yard.agp"), 0);					// since the last look
		const agp_t * agp = nullptr;
		const bool whole = WED_GetResourceMgr(doc.d)->GetAGP("lib/test/yard.agp", agp) && agp->missing.empty();
		QCOMPARE(int(std::count_if(problems.begin(), problems.end(), [](const validation_error_t& p) { return p.err_code == warn_resource_damaged; })), whole ? 0 : 1);
		doc.w->MenuPicked(wed_BreakApartAgps);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sAlertsInCommand.isEmpty());
		Library library(doc);
		QVERIFY(library.IsThere());
		library.packs->setCurrentText("All Libraries");
		library.list->expandAll();
		library.Pick("yard.agp");
		QCOMPARE(Preview(doc).Shows(), string("lib/test/yard.agp"));
		doc.w->UpdateNow();
		QTest::qWait(100);											// drawn, and described
	}

	void RunningWEDTests::breakApartWithMissingObjects_data()
	{
		QTest::addColumn<QStringList>("agps");
		QTest::addColumn<QStringList>("left");						// the .agp files that are still there
		QTest::addColumn<QStringList>("said");
		QTest::addColumn<QStringList>("notSaid");
		const QString nothing = "Nothing replaced", many = "and 3 more";
		QTest::newRow("all there") << QStringList{ "good.agp" } << QStringList{} << QStringList{ "Replaced 1 agp's by 2" } << QStringList{ "missing", "can't be read", "non-public" };
		QTest::newRow("one missing") << QStringList{ "part.agp" } << QStringList{ "part.agp" } << QStringList{ nothing, "missing", "lib/test/part.agp: lib/test/gone.obj" } << QStringList{ "can't be read", "public" };
		QTest::newRow("one of two .agp files") << QStringList{ "good.agp", "part.agp", "part.agp" } << QStringList{ "part.agp", "part.agp" }
			<< QStringList{ "Replaced 1 agp's by 2", "lib/test/part.agp: lib/test/gone.obj" } << QStringList{ "can't be read", "public" };
		QTest::newRow("damaged") << QStringList{ "good.agp", "bad.agp" } << QStringList{ "bad.agp" } << QStringList{ "Replaced 1 agp's by 2", "can't be read", "lib/test/bad.agp" } << QStringList{ "objects are missing", "public" };
		QTest::newRow("not in the library") << QStringList{ "none.agp" } << QStringList{ "none.agp" } << QStringList{ nothing, "can't be read", "lib/test/none.agp" } << QStringList{ "public" };
		QTest::newRow("not public") << QStringList{ "private.agp" } << QStringList{ "private.agp" } << QStringList{ "No agp's with all public objects found. Nothing replaced." } << QStringList{ "missing", "can't be read" };
		QTest::newRow("many missing") << QStringList{ "empty.agp" } << QStringList{ "empty.agp" } << QStringList{ nothing, "gone10.obj", many } << QStringList{ "gone9.obj" };
	}
	void RunningWEDTests::breakApartWithMissingObjects()						// an .agp that would lose objects stays, and the user hears which ones
	{
		QFETCH(QStringList, agps);
		QFETCH(QStringList, left);
		QFETCH(QStringList, said);
		QFETCH(QStringList, notSaid);
		const QByteArray head = "A\n1000\nAG_POINT\n\nTEXTURE x.png\n", tile = "TILE 0 0 1 1\n";
		QByteArray names, places;
		for (int n = 0; n < 13; ++n) { names += "OBJECT lib/test/gone" + QByteArray::number(n) + ".obj\n"; places += "OBJ_DRAPED 0 0 0 " + QByteArray::number(n) + " 0 0\n"; }
		ExtraLibrary lib({ { "library.txt", "A\n800\nLIBRARY\nEXPORT lib/test/good.agp good.agp\nEXPORT lib/test/part.agp part.agp\nEXPORT lib/test/bad.agp bad.agp\nEXPORT lib/test/private.agp private.agp\n"
				"EXPORT lib/test/empty.agp empty.agp\nEXPORT lib/test/one.obj one.obj\nEXPORT lib/test/gone.obj gone.obj\nPRIVATE\nEXPORT lib/test/secret.obj one.obj\n" },
			{ "good.agp", head + "OBJECT lib/test/one.obj\n" + tile + "OBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 0 0 0\n" },
			{ "part.agp", head + "OBJECT lib/test/one.obj\nOBJECT lib/test/gone.obj\n" + tile + "OBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n" },
			{ "bad.agp", head }, { "private.agp", head + "OBJECT lib/test/secret.obj\n" + tile + "OBJ_DRAPED 0 0 0 0 0 0\n" }, { "empty.agp", head + names + tile + places }, { "one.obj", SMALL_OBJ } });
		Doc doc = NewDoc();
		for (const QString& a : agps) AddObject(doc, ("lib/test/" + a).toUtf8().constData());
		doc.Key(Qt::Key_A, Qt::ControlModifier);
		doc.w->MenuPicked(wed_BreakApartAgps);

		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sAlertsInCommand.isEmpty());
		for (const QString& s : said)		QVERIFY2(sAlerts[0].contains(s), qPrintable(sAlerts[0]));
		for (const QString& s : notSaid)	QVERIFY2(!sAlerts[0].contains(s), qPrintable(sAlerts[0]));
		vector<WED_ObjPlacement *> all;
		CollectRecursive(WED_GetWorld(doc.d), back_inserter(all), WED_ObjPlacement::sClass);
		QStringList still;
		int objects = 0;
		for (WED_ObjPlacement * o : all)
		{
			string res;
			o->GetResource(res);
			if (QString::fromStdString(res).endsWith(".agp"))	still << QString::fromStdString(res).section('/', -1);
			else												++objects;
		}
		still.sort();
		QCOMPARE(still, left);
		QCOMPARE(objects, 2 * int(agps.size() - left.size()));
	}

	void RunningWEDTests::upgradeJetwaysOfAgp_data()
	{
		QTest::addColumn<bool>("gateway");
		QTest::addColumn<QString>("agp");
		for (const char * agp : { "complete", "missing object", "damaged" })
		{
			QTest::addRow("menu, %s", agp) << false << agp;
			QTest::addRow("Gateway, %s", agp) << true << agp;
		}
	}
	void RunningWEDTests::upgradeJetwaysOfAgp()								// becomes a facade and the other objects in it, but only if none of these would be lost
	{
#if HAS_GATEWAY
		QFETCH(bool, gateway);
		QFETCH(QString, agp);
		#define EQUIPMENT "lib/airport/Ramp_Equipment/"
		QByteArray text = "A\n1000\nAG_POINT\n\nTEXTURE x.png\nOBJECT " EQUIPMENT "Jetway_400cm.obj\nOBJECT lib/test/cart.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\nOBJ_DRAPED 1 1 0 1 0 0\n";
		if (agp == "damaged") text.truncate(text.indexOf("TILE"));
		ExtraLibrary lib(X_PLANES_LIBRARY);
		ExtraLibrary jetways({ { "library.txt", "A\n800\nLIBRARY\n\nEXPORT " EQUIPMENT "400cm_Jetway_2.agp two.agp\nEXPORT " EQUIPMENT "Jetway_400cm.obj one.obj\nEXPORT lib/test/cart.obj cart.obj\n"
				"EXPORT " EQUIPMENT "Jetways/Jetway_1_solid.fac jetway.fac\n" },
			{ "two.agp", text }, { "one.obj", SMALL_OBJ }, { agp == "missing object" ? "other.obj" : "cart.obj", SMALL_OBJ }, { "jetway.fac", "A\n800\nFACADE\n\nRING 0\n" } }, "Resources/default scenery/TestJetways");
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		gExportTarget = gateway ? wet_gateway : wet_xplane_1200;
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		// Each with a ramp start where its aircraft would be. The jetway that isn't in an .agp always changes, as without a change the command is given up.
		QCOMPARE(AddTo(apt, R"([
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Group", "obj_placement.resource": ")" EQUIPMENT R"(400cm_Jetway_2.agp", "point.latitude": 42.001, "point.longitude": -71.001}},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp 1", "ramp_start.traffic": ["Props"], "point.latitude": 42.001157, "point.longitude": -71.001103}},
			{"class": "WED_ObjPlacement", "props": {"hierarchy.name": "Single", "obj_placement.resource": ")" EQUIPMENT R"(Jetway_400cm.obj", "point.latitude": 42.001, "point.longitude": -71.003}},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp 2", "ramp_start.traffic": ["Props"], "point.latitude": 42.001157, "point.longitude": -71.003103}}])"), string());
		const auto count = [&]								// .agp files, jetways and carts
		{
			vector<WED_ObjPlacement *> all;
			CollectRecursive(apt, back_inserter(all), WED_ObjPlacement::sClass);
			vector<int> n(3);
			for (WED_ObjPlacement * o : all)
			{
				string res;
				o->GetResource(res);
				n[0] += res.ends_with(".agp");
				n[1] += res == EQUIPMENT "Jetway_400cm.obj";
				n[2] += res == "lib/test/cart.obj";
			}
			return n;
		};
		const vector<int> before = { 1, 1, 0 };
		QVERIFY(count() == before);
		const bool upgraded = agp == "complete";
		sAlerts.clear();
		if (!gateway)
		{
			doc.w->MenuPicked(wed_UpgradeJetways);
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains(upgraded ? "Created 2 JW" : "Created 1 JW"), qPrintable(sAlerts[0]));
			QVERIFY(count() == (upgraded ? vector<int>{ 0, 0, 1 } : vector<int>{ 1, 0, 0 }));
			doc.w->MenuPicked(gui_Undo);
			QVERIFY(count() == before);
			return;
		}
		// Validate warns, but doesn't stop the export.
		validation_error_vector problems;
		WED_ValidateApt(doc.d, nullptr, nullptr, true, validate_only, &problems);
		QStringList damaged;
		for (auto& p : problems)
		{
			QVERIFY2(p.err_code > warnings_start_here, p.msg.c_str());
			if (p.err_code == warn_resource_damaged) damaged << QString::fromStdString(p.msg);
		}
		QCOMPARE(int(damaged.size()), upgraded ? 0 : 1);
		if (!upgraded) QVERIFY2(damaged[0].contains("400cm_Jetway_2.agp") && damaged[0].contains("lib/test/cart.obj") == (agp == "missing object"), qPrintable(damaged[0]));
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QVERIFY(count() == before);							// it changes the document only for the export
		string dsf = gPackageMgr->ComputePath(doc.name, "") + "Earth nav data" DIR_STR "+40-080" DIR_STR "+42-072.dsf";
		QTemporaryDir dir;
		const QString back = dir.filePath("back.txt");
		char * in[] = { dsf.data() };
		QVERIFY(DSF2Text(in, 1, back.toUtf8()));
		const QByteArray exported = ReadAll(back.toStdString());
		QCOMPARE(exported.contains("OBJECT_DEF " EQUIPMENT "400cm_Jetway_2.agp"), !upgraded);
		QCOMPARE(exported.contains("OBJECT_DEF lib/test/cart.obj"), upgraded);
		QVERIFY(!exported.contains("OBJECT_DEF " EQUIPMENT "Jetway_400cm.obj"));
		QCOMPARE(int(exported.count("BEGIN_POLYGON")), upgraded ? 2 : 1);
		#undef EQUIPMENT
#endif
	}

	void RunningWEDTests::rewrittenObject_data()
	{
		QTest::addColumn<QString>("user");
		QTest::addColumn<QByteArray>("text");
		QTest::newRow("agp") << "yard.agp" << QByteArray("A\n1000\nAG_POINT\n\nTEXTURE x.png\nOBJECT lib/test/ter.obj\nTILE 0 0 1 1\nOBJ_DRAPED 0 0 0 0 0 0\n");
		QTest::newRow("facade") << "house.fac" << QByteArray("A\n1000\nFACADE\n\nTEXTURE x.png\nRING 0\nOBJ lib/test/ter.obj\nFLOOR one\nSEGMENT 0\nMESH 0 0 0 3 3\nVERTEX 0 0 0 1 0 0 0 0\nVERTEX 0 3 0 1 0 0 0 1\n"
			"VERTEX 0 0 -2 1 0 0 1 0\nIDX 0 1 2\nATTACH_DRAPED 0 0 0 -1 0\nWALL 0 1000 0 360 one\nSPELLING 0\n");
		QTest::newRow("jetway") << "jetway.fac" << QByteArray("A\n1000\nFACADE\n\nTEXTURE x.png\nRING 0\nFLOOR one\nSEGMENT 0\nMESH 0 0 0 3 3\nVERTEX 0 0 0 1 0 0 0 0\nVERTEX 0 3 0 1 0 0 0 1\n"
			"VERTEX 0 0 -2 1 0 0 1 0\nIDX 0 1 2\nWALL 0 1000 0 360 one\n#cabin 0 0\n#tunnel lib/test/ter.obj 0\nSPELLING 0\n");
	}
	void RunningWEDTests::rewrittenObject()									// the export of a terrain does this; what uses the object shows the new one
	{
		QFETCH(QString, user);
		QFETCH(QByteArray, text);
		const string file = "lib/test/" + user.toStdString(), object = "lib/test/ter.obj";
		ExtraLibrary lib({ { "library.txt", ("A\n800\nLIBRARY\nEXPORT " + file + " " + user.toStdString() + "\nEXPORT lib/test/ter.obj ter.obj\n").c_str() }, { user.toUtf8().constData(), text }, { "ter.obj", SMALL_OBJ } });
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		auto used = [&]() -> const XObj8 *
		{
			const agp_t * agp;
			const fac_info_t * fac;
			if (user.endsWith(".agp")) return rmgr->GetAGP(file, agp) && agp->tiles[0].objs.size() ? agp->tiles[0].objs[0].obj : nullptr;
			if (!rmgr->GetFac(file, fac)) return nullptr;
			return fac->xobjs.size() ? fac->xobjs[0] : fac->tunnels.size() ? fac->tunnels[0].o : nullptr;
		};
		const fac_info_t * before = nullptr;
		rmgr->GetFac(file, before);
		const XObj8 * o = used();
		QVERIFY(o);
		QCOMPARE(o->xyz_max[0], 4.0f);
		AddObject(doc, file.c_str());

		for (const char * now : { LARGE_OBJ, "", SMALL_OBJ })			// "" is a file that can't be read
		{
			QFile f(QString::fromStdString(gPackageMgr->ComputePath("ExtraLib", "ter.obj")));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(now) >= 0);
			f.close();
			rmgr->Purge(object);
			const XObj8 * fresh = nullptr;
			const bool loads = rmgr->GetObj(object, fresh);
			QCOMPARE(loads, *now != 0);
			QCOMPARE(used(), fresh);
			if (fresh) QCOMPARE(fresh->xyz_max[0], now == string(LARGE_OBJ) ? 400.0f : 4.0f);
			const agp_t * agp;
			if (fresh && rmgr->GetAGP(file, agp)) QVERIFY(fabs(agp->tiles[0].xyz_max[0] - fresh->xyz_max[0]) < 1);	// it stands half a meter to the side
			const fac_info_t * after = nullptr;
			rmgr->GetFac(file, after);
			QCOMPARE(after, before);								// callers may keep it
			doc.w->UpdateNow();
			QTest::qWait(20);
		}
	}

	void RunningWEDTests::facadesKeepTheirPlace()								// callers keep them, while the library preview loads other variants
	{
		const pair<const char *, QByteArray> walls[] = { FENCES };
		QByteArray exports = "A\n800\nLIBRARY\nEXPORT lib/test/yard.agp yard.agp\n";
		for (int n = 0; n < 9; ++n) exports += "EXPORT lib/test/wall.fac wall" + QByteArray::number(n) + ".fac\n";
		ExtraLibrary lib({ { "library.txt", exports }, { "yard.agp", "A\n1000\nAG_POINT\n\nTEXTURE x.png\nFACADE lib/test/wall.fac\nTILE 0 0 1 1\nFAC 0 3 0 0 1 0 1 1\n" } });
		for (int n = 0; n < 9; ++n)
		{
			QFile file(lib.dir.filePath("wall" + QString::number(n) + ".fac"));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(walls[1].second) > 0);
		}
		gPackageMgr->Rescan(true);
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const agp_t * agp;
		QVERIFY(rmgr->GetAGP("lib/test/yard.agp", agp) && agp->tiles[0].facs.size() == 1);
		const fac_info_t * first = agp->tiles[0].facs[0].fac, * other = nullptr;
		for (int n = 0; n < 9; ++n) QVERIFY(rmgr->GetFac("lib/test/wall.fac", other, n));
		QVERIFY(rmgr->GetFac("lib/test/wall.fac", other));
		QCOMPARE(first, other);
	}

	void RunningWEDTests::facadeStartsWithoutGarbage()						// a wall that says nothing about a slope got one, or not, at random
	{
		alignas(fac_info_t) unsigned char memory[sizeof(fac_info_t)];
		for (volatile unsigned char& c : memory) c = 0xFF;
		fac_info_t * fac = new (memory) fac_info_t;
		unsigned char slope;
		memcpy(&slope, &fac->tex_correct_slope, 1);
		fac->~fac_info_t();
		QCOMPARE(int(slope), 0);
	}

	void RunningWEDTests::undoBuffersAreAligned()							// they are in the same memory as what is written to them, of any length
	{
		WED_FastBufferGroup group;
		vector<pair<WED_FastBuffer *, QByteArray> > written;
		for (int n = 0; n < 500; ++n)
		{
			written.push_back({ group.MakeNewBuffer(), QByteArray(1 + n * 7 % 1500, char(n)) });
			QCOMPARE(reinterpret_cast<uintptr_t>(written.back().first) % alignof(WED_FastBuffer), uintptr_t(0));
			written.back().first->WriteBulk(written.back().second.constData(), written.back().second.size(), false);
		}
		for (auto& [buffer, bytes] : written)
		{
			QByteArray read(bytes.size(), 0);
			buffer->ResetRead();
			buffer->ReadBulk(read.data(), read.size(), false);
			QVERIFY(read == bytes);
		}
	}

	void RunningWEDTests::manyMissingFilesAreAdded()							// WED spreads the looks for them, but leaves none out
	{
		const int count = 1000;
		QByteArray exports = "A\n800\nLIBRARY\n";
		for (int n = 0; n < count; ++n) exports += QString("EXPORT lib/test/o%1.obj o%1.obj\n").arg(n).toUtf8();
		ExtraLibrary lib({ { "library.txt", exports } });
		Doc doc = NewDoc();
		auto found = [&]
		{
			int all = 0;
			for (int n = 0; n < count; ++n) all += Reads(doc, "lib/test/o" + to_string(n) + ".obj");
			return all;
		};
		QCOMPARE(found(), 0);
#if LIN
		QTest::qWait(1500);
		FolderReads reads(lib.dir.path());
		QVERIFY2(reads.error.isEmpty(), reads.error);
		QCOMPARE(found(), 0);
		const int looks = reads.Count();
		QVERIFY2(looks > 0 && looks < count, qPrintable(QString::number(looks)));
#endif
		for (int n = 0; n < count; ++n)
		{
			QFile f(lib.dir.filePath(QString("O%1.obj").arg(n)));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(GOOD_OBJ) > 0);
		}
		QTRY_COMPARE_WITH_TIMEOUT(found(), count, 60000);
	}

	void RunningWEDTests::elevationsWithoutPermission()								// that goes away without a new time
	{
#if IBM
		QSKIP("Needs the permissions of Unix");
#else
		Doc doc = NewDoc();
		WED_ResourceMgr * rmgr = WED_GetResourceMgr(doc.d);
		const string path = gPackageMgr->ComputePath(doc.name, "hill.tif");
		QFile tif(QString::fromStdString(path));
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(ElevationTiff()) > 0);
		tif.close();
		QCOMPARE(chmod(path.c_str(), 0), 0);
		if (access(path.c_str(), R_OK) == 0) QSKIP("This user can read everything");
		const dem_info_t * dem;
		QVERIFY(!rmgr->GetDem("hill.tif", dem));
		QCOMPARE(chmod(path.c_str(), 0600), 0);
		QVERIFY(rmgr->GetDem("hill.tif", dem));
#endif
	}

	void RunningWEDTests::elevationsWithoutMemory()									// were an empty grid, and counted as read
	{
#if !LIN
		QSKIP("Needs a limit for the memory");
#elif WITH_ASAN
		QSKIP("AddressSanitizer ends the program when there is no memory");
#else
		QTemporaryDir dir;
		const string path = dir.filePath("large.tif").toStdString();
		const quint32 size = 20000;												// 1.6 GB as numbers. All rows are the same 40 KB
		QByteArray all = ElevationTiff();
		auto patch = [&](int tag, int field, quint32 value) { memcpy(all.data() + 10 + tag * 12 + field, &value, 4); };
		QByteArray offsets, counts;
		const quint32 row = all.size(), row_size = size * 2;
		all += QByteArray(row_size, '\1');
		for (quint32 n = 0; n < size; ++n) { offsets.append((const char *) &row, 4); counts.append((const char *) &row_size, 4); }
		patch(0, 8, size); patch(1, 8, size);
		patch(5, 4, size); patch(5, 8, all.size());
		patch(8, 4, size); patch(8, 8, all.size() + offsets.size());
		all += offsets + counts;
		QFile tif(QString::fromStdString(path));
		QVERIFY(tif.open(QIODevice::WriteOnly) && tif.write(all) == all.size());
		tif.close();

		QFile pages("/proc/self/statm");
		QVERIFY(pages.open(QIODevice::ReadOnly));
		rlimit before, less;
		getrlimit(RLIMIT_AS, &before);
		less = before;
		less.rlim_cur = pages.readAll().split(' ')[0].toULongLong() * sysconf(_SC_PAGESIZE) + 500000000;
		dem_info_t dem;
		setrlimit(RLIMIT_AS, &less);
		const bool read = WED_ExtractGeoTiff(dem, path.c_str(), 0);
		setrlimit(RLIMIT_AS, &before);
		QVERIFY(!read);
#endif
	}

	void RunningWEDTests::terrainWithPictureFromElsewhere_data()
	{
		QTest::addColumn<int>("terrains");
		QTest::newRow("one") << 1;
		QTest::newRow("two") << 2;
		QTest::newRow("many") << 12;
	}
	void RunningWEDTests::terrainWithPictureFromElsewhere()							// a warning: the pack is complete, but the object has no picture
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1200;
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		auto write = [&](const char * name, const QByteArray& data)
		{
			QFile file(package + name);
			return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
		};
		QVERIFY(write("hill.tif", ElevationTiff()) && write("photo.pol", "A\n850\nDRAPED_POLYGON\n\nTEXTURE_NOWRAP ../elsewhere.png\nSCALE 800 800\n"));
		gPackageMgr->Rescan(true);
		QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kPhoto).replace("photo.png", "photo.pol").constData()), string());
		QFETCH(int, terrains);
		for (int n = 0; n < terrains; ++n)
			QCOMPARE(AddTo(WED_GetWorld(doc.d), QByteArray(kTerrain).replace("Hill", n ? "Hill " + QByteArray::number(n) : QByteArray("Hill")).constData()), string());
		set<WED_Thing *> problems;
		string error;
		const bool exported = WED_ExportPackToPath(WED_GetWorld(doc.d), doc.d, package.toStdString(), problems, error);
		QVERIFY2(sAlerts.isEmpty(), qPrintable("the export itself shows: " + sAlerts.join('|')));
		QVERIFY2(exported && error.find("'Hill") != string::npos && error.find("elsewhere") != string::npos, error.c_str());
		QVERIFY2(QString::fromStdString(error).count("Hill") == 1 && (terrains == 1 ? error.find("more terrain") == string::npos :
			error.ends_with(terrains == 2 ? " 1 more terrain." : " 11 more terrains.")), error.c_str());
		QVERIFY(WED_DoExportPack(doc.d, doc.w->GetMapPane(), true));
		QCOMPARE(sAlerts, QStringList(QString::fromStdString(error)));
		QVERIFY(sAlertsInCommand.isEmpty());
#endif
	}

	void RunningWEDTests::overlayThatFails()											// it says why. The validation for the Gateway stops this one, so the upload doesn't get here.
	{
#if HAS_GATEWAY
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const string package = gPackageMgr->ComputePath(doc.name, "");
		QFile picture(QString::fromStdString(package) + "photo.png");
		QVERIFY(picture.open(QIODevice::WriteOnly) && picture.write("no picture") > 0);
		picture.close();
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QCOMPARE(AddTo(apt, kPhoto), string());
		set<WED_Thing *> problems;
		string error;
		QCOMPARE(DSF_ExportAirportOverlay(doc.d, apt, package, problems, error), 0);
		QVERIFY2(error.find("'photo'") != string::npos, error.c_str());
		error.clear();
		QCOMPARE(DSF_ExportAirportOverlay(doc.d, apt, package + "nowhere" DIR_STR, problems, error), 0);
		QVERIFY2(error.find("XTST.txt") != string::npos, error.c_str());
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::zipOnFullDisk()											// the file still fits, but not the list at the end, which is written when the zip is closed
	{
#if IBM
		QSKIP("Needs a limit for the size of files");
#else
		QTemporaryDir dir;
		QVERIFY(QDir(dir.path()).mkdir("in"));
		QFile file(dir.filePath("in/noise"));
		QByteArray noise;											// can't be compressed
		for (int n = 0; n < 60; ++n) noise += QCryptographicHash::hash(QByteArray::number(n), QCryptographicHash::Sha256);
		noise.truncate(1900);
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(noise) == noise.size());
		file.close();
		int result;
		{
			FailingDisk failing("full in the middle", { });			// after 2000 bytes
			result = FILE_compress_dir(dir.filePath("in/").toStdString(), dir.filePath("bad.zip").toStdString(), "");
		}
		QVERIFY(result != 0);
		QCOMPARE(QFileInfo(dir.filePath("bad.zip")).size(), 2000);
		QCOMPARE(FILE_compress_dir(dir.filePath("in/").toStdString(), dir.filePath("good.zip").toStdString(), ""), 0);
#endif
	}

	QByteArray	RunningWEDTests::DDSHeader(const char * kind, quint32 width, quint32 height, quint32 mips, quint32 pitch)		// kind: "RGB", or four letters
	{
		const bool rgb = !strcmp(kind, "RGB");
		QByteArray all = "DDS " + Packed(124u, 0x21007u, height, width, pitch, 0u, mips) + QByteArray(44, 0);
		return all + Packed(32u, rgb ? 0x40u : 4u) + QByteArray(rgb ? "\0\0\0\0" : kind, 4) + Packed(24u, 0xFF0000u, 0xFF00u, 0xFFu, 0u) + QByteArray(20, 0);
	}
	QByteArray	RunningWEDTests::Jpeg(int parts, int width)						// 8 pixels high, all of one color
	{
		using u8 = unsigned char;
		auto part = [](u8 marker, const QByteArray& content) { return Packed(u8(0xFF), marker, u8(0), u8(content.size() + 2)) + content; };
		const QByteArray one_code = Packed(u8(1)) + QByteArray(16, 0);		// a table with a single value, 0, whose code is a bit
		QByteArray frame = Packed(u8(8), u8(0), u8(8), u8(width >> 8), u8(width), u8(parts)), scan = Packed(u8(parts));
		for (int n = 1; n <= parts; ++n)
		{
			frame += Packed(u8(n), u8(0x11), u8(0));
			scan += Packed(u8(n), u8(0));
		}
		return QByteArray("\xFF\xD8") + part(0xDB, QByteArray(1, 0) + QByteArray(64, 1)) + part(0xC0, frame) + part(0xC4, QByteArray(1, 0) + one_code) +
			part(0xC4, QByteArray(1, 0x10) + one_code) + part(0xDA, scan + Packed(u8(0), u8(63), u8(0))) + QByteArray((width / 8 * parts * 2 + 7) / 8, 0) + "\xFF\xD9";
	}
	void RunningWEDTests::unusableOrthophoto()										// the others are added, and the user hears about this one
	{
		Doc doc = NewDoc();
		string package;
		doc.d->LookupPath(package);
		const QString folder = APL ? QFileInfo(QString::fromStdString(package)).canonicalFilePath() + "/" : QString::fromStdString(package);		// as the Mac's picker returns it
		auto files = qScopeGuard([] { sFilesAnswer.clear(); });
		for (auto [name, parts] : { std::pair("cmyk.jpg", 4), { "good.jpg", 3 } })
		{
			QFile file(folder + name);
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(Jpeg(parts, 64)) > 0);
			sFilesAnswer << folder + name;							// not fileName(), which has other separators on Windows than the picker's
		}
		doc.w->GetMapPane()->Map_HandleCommand(wed_ImportOrtho);
		QVERIFY2(sAlerts.size() == 1 && sAlerts[0].contains("can't use the image 'cmyk.jpg'"), qPrintable(sAlerts.join('|')));
		sAlerts.clear();
		QVERIFY(doc.Find("good.jpg") && !doc.Find("cmyk.jpg"));
	}

	void RunningWEDTests::damagedPictures_data()
	{
		QTest::addColumn<QByteArray>("content");
		QTest::addColumn<int>("size");									// width * height, 0 if it can't be read
		auto bmp = [](int width, int height, int bytes) { return "BM" + Packed(54 + bytes, 0, 54, 40, width, height, short(1), short(24)) + QByteArray(24 + bytes, 0); };
		QTest::newRow("bmp") << bmp(3, 2, 24) << 6;
		QTest::newRow("bmp, cut") << bmp(3, 2, 23) << 0;
		QTest::newRow("bmp, too large") << bmp(65537, 65536, 262144) << 0;	// so many bytes in 32 bits
		QTest::newRow("dds") << DDSHeader("DXT1", 8, 8) + QByteArray(32, 0) << 64;
		QTest::newRow("dds, cut") << DDSHeader("DXT1", 8, 8) + QByteArray(31, 0) << 0;
		QTest::newRow("dds, no pixels") << DDSHeader("DXT5", 0, 8) + QByteArray(32, 0) << 0;
		QTest::newRow("dds, too large") << DDSHeader("DXT1", 131072, 65536) + QByteArray(16, 0) << 0;		// 0 bytes in 32 bits
		QTest::newRow("dds, larger") << DDSHeader("DXT5", 0xFFFFFFFF, 0xFFFFFFFF) + QByteArray(16, 0) << 0;
		QTest::newRow("dds, rgb") << DDSHeader("RGB", 4, 2, 1, 12) + QByteArray(24, 0) << 8;
		QTest::newRow("dds, rgb, cut") << DDSHeader("RGB", 4, 2, 1, 12) + QByteArray(23, 0) << 0;
		QTest::newRow("dds, rgb, short rows") << DDSHeader("RGB", 4, 2, 1, 4) + QByteArray(24, 0) << 0;
		QTest::newRow("dds, rgb, too large") << DDSHeader("RGB", 65536, 65536, 1, 65536 * 3) + QByteArray(24, 0) << 0;
		QTest::newRow("jpeg") << Jpeg(3, 64) << 512;
		QTest::newRow("jpeg, gray") << Jpeg(1, 64) << 512;
		QTest::newRow("jpeg, cmyk") << Jpeg(4, 64) << 0;				// 4 bytes for a pixel, in rows for 3
	}
	void RunningWEDTests::damagedPictures()												// what the file says of its size has to fit to its length
	{
		QFETCH(QByteArray, content);
		QFETCH(int, size);
		const QTemporaryDir dir;
		QVERIFY(Write(dir.filePath("picture"), content));
		ImageInfo info = { };
		const int error = LoadBitmapFromAnyFile(dir.filePath("picture").toUtf8(), &info);
		const long pixels = error ? 0 : info.width * info.height;
		if (!error) DestroyBitmap(&info);
		QCOMPARE(error == 0, size > 0);
		if (size) QCOMPARE(int(pixels), size);
	}

	void RunningWEDTests::damagedTextures_data()
	{
		using u64 = unsigned long long;
		QTest::addColumn<QByteArray>("content");
		QTest::addColumn<bool>("loads");
		const QByteArray mips(2744, 7);									// 64 x 64 pixels in blocks of 8 bytes, and all that is smaller: 2744 bytes
		QTest::newRow("dds") << DDSHeader("DXT1", 64, 64, 7) + mips << true;
		QTest::newRow("dds, last mipmap cut") << DDSHeader("DXT1", 64, 64, 7) + mips.chopped(1) << true;
		QTest::newRow("dds, one mipmap") << DDSHeader("DXT1", 64, 64, 7) + mips.left(2048) << true;
		QTest::newRow("dds, cut") << DDSHeader("DXT1", 64, 64, 7) + mips.left(2047) << false;
		QTest::newRow("dds, no pixels") << DDSHeader("DXT1", 64, 64, 7) << false;
		QTest::newRow("dds, any number of mipmaps") << DDSHeader("DXT1", 64, 64, 0xFFFFFFFF) + mips << true;
		QTest::newRow("dds, narrow") << DDSHeader("DXT1", 1, 1024, 1) + QByteArray(2048, 7) << true;		// one row of blocks for 4 pixels, not for 16
		QTest::newRow("dds, narrow, cut") << DDSHeader("DXT1", 1, 1024, 1) + QByteArray(2047, 7) << false;
		QTest::newRow("dds, too large") << DDSHeader("DXT5", 0x80000000, 1024, 1) + mips << false;
		QTest::newRow("dds, half a header") << DDSHeader("DX10", 64, 64, 1) << false;
		// vkFormat, size of a type, width, height, depth, layers, faces, levels, compression, two sections, and the one level
		auto ktx = [&](const QByteArray& notes, quint64 at, quint32 length)
		{
			return QByteArray("\xABKTX 20\xBB\r\n\x1A\n") + Packed(131u, 1u, 64u, 64u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 104u, length, 0ull, 0ull, u64(at), 2048ull, 2048ull) + notes + mips.left(2048);
		};
		const QByteArray up = Packed(18u) + QByteArray("KTXorientation\0ru", 18) + QByteArray(2, 0);
		QTest::newRow("ktx2") << ktx(up, 104 + 24, 24) << true;
		QTest::newRow("ktx2, cut") << ktx(up, 104 + 24, 24).chopped(1) << false;
		QTest::newRow("ktx2, pixels elsewhere") << ktx(up, ~0ull - 100, 24) << false;
		QTest::newRow("ktx2, notes elsewhere") << ktx(up, 104 + 24, 0x7FFFFFFF) << false;
		QTest::newRow("ktx2, empty note") << ktx(QByteArray(24, 0), 104 + 24, 24) << true;			// WED looked at it for ever
	}
	void RunningWEDTests::damagedTextures()												// nothing is read or changed outside of the file
	{
#if LOAD_DDS_DIRECT && LOAD_KTX2_DIRECT
		QFETCH(QByteArray, content);
		QFETCH(bool, loads);
		TestWindow w;
		w.SetGLContext();
		while (glGetError() != GL_NO_ERROR) { }
		QByteArray around(8192, 0);
		for (qsizetype n = 0; n < around.size(); ++n) around[n] = char(n * 7 + n / 256);
		QByteArray all = around + content + around;
		char * start = all.data() + around.size();
		GLuint tex;
		glGenTextures(1, &tex);
		int width, height;
		const bool loaded = (content.startsWith("DDS") ? LoadTextureFromDDS : LoadTextureFromKTX2)(start, start + content.size(), tex, tex_Mipmap | tex_Linear, &width, &height);
		const GLenum error = glGetError();
		glDeleteTextures(1, &tex);
		QVERIFY(all.startsWith(around) && all.endsWith(around));
		if (loads && !loaded && !strstr((const char *) glGetString(GL_EXTENSIONS), "GL_EXT_texture_compression_s3tc")) QSKIP("no such textures here");
		QCOMPARE(loaded, loads);
		QCOMPARE(error, GLenum(GL_NO_ERROR));
#endif
	}

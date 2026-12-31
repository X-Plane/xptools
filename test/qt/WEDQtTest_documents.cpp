// Tests of WED: documents and saving. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void WEDTests::deletesFolderButNotWhatIsLinked()
	{
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath(name)); return file.open(QIODevice::WriteOnly) && file.write("x") == 1; };
		auto native = [&](const QString& name) { return QDir::toNativeSeparators(dir.filePath(name)).toStdString(); };
		QVERIFY(dir.mkpath("folder/sub/\u00e4\u6f22") && dir.mkpath("folder/empty") && dir.mkpath("mine/sub"));
		for (const char * name : { "folder/a", "folder/.hidden", "folder/sub/b", "folder/sub/\u00e4\u6f22/c", "mine/d", "mine/sub/e" }) QVERIFY(write(QString::fromUtf8(name)));
		QStringList mine { "d", "sub", "e" };
		auto still = [&]
		{
			QStringList found = QDir(dir.filePath("mine")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
			return found + QDir(dir.filePath("mine/sub")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
		};
#if !IBM		// making links needs a permission there
		QVERIFY(QFile::link(dir.filePath("mine"), dir.filePath("folder/link")) && QFile::link(dir.filePath("mine/d"), dir.filePath("folder/sub/file link")));
		QVERIFY(QFile::link(dir.filePath("nowhere"), dir.filePath("folder/broken link")) && QFile::link(dir.filePath("mine"), dir.filePath("link")));
#endif
		QCOMPARE(FILE_delete_dir_recursive(native("folder") + DIR_STR), 0);
		QVERIFY(!dir.exists("folder"));
		QCOMPARE(still(), mine);
		QVERIFY(FILE_delete_dir_recursive(native("folder") + DIR_STR) != 0);		// it is gone
		QVERIFY(FILE_delete_dir_recursive(native("mine/d")) != 0);					// no folder
		QCOMPARE(still(), mine);
		QVERIFY(dir.mkpath("cache/a/b") && dir.mkpath("cache/ab") && write("cache/ab/f"));
		QCOMPARE(FILE_delete_dir_recursive(native("cache/a/b")), 0);				// no slash at the end
		QVERIFY(dir.exists("cache/a") && !dir.exists("cache/a/b") && dir.exists("cache/ab/f"));
		QVERIFY(QDir(dir.filePath("cache")).removeRecursively());
#if !IBM
		QCOMPARE(FILE_delete_dir_recursive(native("link") + DIR_STR), 0);			// itself a link
		QCOMPARE(still(), mine);
		QCOMPARE(dir.entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot), QStringList("mine"));
#endif
	}

// earth.wed.xml can't be replaced, moved or deleted while this exists, but it can be written to. New files can be made.
struct NoReplacing {
	QString		folder, main;

	NoReplacing(const QString& f, bool new_ones) : folder(QDir::toNativeSeparators(f)), main(QDir::toNativeSeparators(f + "/earth.wed.xml"))
	{
#if IBM
		RunIcacls({ folder, "/deny", "*S-1-1-0:(DC)" });
		if (new_ones)	RunIcacls({ folder, "/deny", "*S-1-1-0:(OI)(IO)(DE)" });		// the same for each new file
		else			RunIcacls({ main, "/deny", "*S-1-1-0:(DE)" });
#else
		gFileStepHook = [](const char * what, const char * path)
			{ return (!strcmp(what, "replace") || !strcmp(what, "rename")) && QString(path).endsWith("earth.wed.xml") ? EPERM : 0; };
#endif
	}
	~NoReplacing()
	{
#if IBM
		RunIcacls({ folder, "/remove:d", "*S-1-1-0" });
		RunIcacls({ main, "/remove:d", "*S-1-1-0" });
#else
		gFileStepHook = nullptr;
#endif
	}
	bool	Works(void) const
	{
#if IBM
		if (MoveFileW((const wchar_t *) main.utf16(), (const wchar_t *) (main + "x").utf16()))
		{
			MoveFileW((const wchar_t *) (main + "x").utf16(), (const wchar_t *) main.utf16());
			return false;
		}
#endif
		return true;
	}
};
	void	RunningWEDTests::CutFile(const string& path)		// in the middle, as after a full disk
	{
		QFile f(QString::fromStdString(path));
		QVERIFY(f.size() > 100 && f.resize(f.size() / 2));
	}

	// After "Open backup" the file is still damaged, so the document isn't saved yet
	void	RunningWEDTests::SavedAsBackupOnly(const Doc& doc)
	{
		string label;
		int check = 0;
		QVERIFY(doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
		QVERIFY(doc.w->MenuQuery(gui_Save, label, check));
		const string content = doc.Content();
		const int asked = sQuestions.size();
		sSavePrompts = 0;
		sSaveAnswers = { close_Save };
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
		QTRY_VERIFY(!doc.IsOpen());
		Doc again;
		again.name = doc.name;
		Open(again);											// asks nothing now
		QCOMPARE(sQuestions.size(), asked);
		QVERIFY(again.d && again.Content() == content && !again.d->IsDirty());
	}

	void RunningWEDTests::failedOpening_data()
	{
		QTest::addColumn<bool>("backup");
		QTest::addColumn<int>("answer");						// to "Open backup"
		QTest::newRow("no backup") << false << 0;
		QTest::newRow("backup, Cancel") << true << 0;
		QTest::newRow("backup, Open") << true << 1;
	}
	void RunningWEDTests::failedOpening()										// the package can be renamed and opened again after it
	{
		QFETCH(bool, backup);
		QFETCH(int, answer);
		Start s(mStart);
		Doc bad = NewDoc();
		FILL(bad);
		bad.d->Save();
		bad.d->Revert();										// the file has fewer decimals
		const string content = bad.Content(), file = bad.File(), a = bad.name;
		CloseAll();
		if (backup) QVERIFY(QFile::copy(QString::fromStdString(file), Backup(file)));
		CutFile(file);
		const QByteArray cut = ReadAll(file);

		Doc other = NewDoc();									// with unsaved work
		FILL(other);
		const string work = other.Content();
		s.Front();
		sAnswers = { answer };
		QCOMPARE(mStart->OpenPackage(a), answer == 1);
		QCOMPARE(sQuestions.size(), backup ? 1 : 0);
		QCOMPARE(sAlerts.size(), backup ? 0 : 1);				// none after Cancel: the user knows
		QVERIFY(other.IsOpen() && other.d->IsDirty() && other.Content() == work);
		QVERIFY(ReadAll(file) == cut);
		if (answer)
		{
			Open(bad);
			QVERIFY(bad.d && bad.Content() == content);
			SavedAsBackupOnly(bad);
			return;
		}
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		QCOMPARE(s.State(a), QString());
		QVERIFY(gApplication->CanQuit());
		QVERIFY(QFile::remove(QString::fromStdString(file)));
		s.Front();
		const string to = string("Repaired ") + QTest::currentDataTag();
		s.Rename(a, to);
		QTRY_VERIFY(s.IsFolder(to));
		sAnswers = { 1 };										// if there is a backup it's offered again
		QVERIFY(mStart->OpenPackage(to));
		QCOMPARE(sQuestions.size(), backup ? 2 : 0);
	}

	void RunningWEDTests::fileWithoutWorld_data()
	{
		QTest::addColumn<QByteArray>("name");
		QTest::newRow("world") << QByteArray("world");
		QTest::newRow("selection") << QByteArray("selection");
		QTest::newRow("choices") << QByteArray("choices");
	}
	void RunningWEDTests::fileWithoutWorld()									// or whose world has another name: it's damaged, as nothing works without them
	{
		QFETCH(QByteArray, name);
		Doc bad = NewDoc();
		FILL(bad);
		bad.d->Save();
		bad.d->Revert();									// the file has fewer decimals
		const string content = bad.Content(), file = bad.File(), a = bad.name;
		CloseAll();
		const QByteArray good = ReadAll(file), renamed = QByteArray(good).replace("name=\"" + name + "\"", "name=\"Earth\"");
		QVERIFY(renamed != good);
		{
			QFile f(QString::fromStdString(file));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(renamed) == renamed.size());
		}
		QVERIFY(!mStart->OpenPackage(a));
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("'" + name + "'"), qPrintable(sAlerts[0]));
		QVERIFY(ReadAll(file) == renamed);

		{
			QFile f(Backup(file));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(good) == good.size());
		}
		sAnswers = { 1 };									// "Open backup"
		QVERIFY(mStart->OpenPackage(a));
		QCOMPARE(sQuestions.size(), 1);
		Open(bad);
		QVERIFY(bad.d && bad.Content() == content);
	}

	void RunningWEDTests::revertDamagedFile_data()
	{
		QTest::addColumn<QString>("backup");
		QTest::addColumn<int>("answer");						// to "Open backup"
		QTest::addColumn<bool>("changed");						// there is unsaved work
		QTest::newRow("Cancel") << "own" << 0 << true;
		QTest::newRow("Cancel, nothing changed") << "own" << 0 << false;
		QTest::newRow("Open backup") << "own" << 1 << true;
		QTest::newRow("backup of another package, Cancel") << "other" << 0 << true;		// other objects with the same numbers
		QTest::newRow("backup of another package, Open") << "other" << 1 << true;
		QTest::newRow("no backup") << "" << 0 << true;
		QTest::newRow("no file") << "gone" << 0 << true;
	}
	void RunningWEDTests::revertDamagedFile()									// the document stays as it was, unless the user takes the backup
	{
		QFETCH(QString, backup);
		QFETCH(int, answer);
		QFETCH(bool, changed);
		Doc other = NewDoc();
		other.Key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);		// one airport more, so all after it have other numbers
		FILL(other);
		other.Select("Hangar");
		other.w->MenuPicked(gui_Clear);
		other.d->Save();
		other.d->Revert();										// the file has fewer decimals
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();
		const string saved = doc.Content(), file = doc.File();
		const bool gone = backup == "gone", has_backup = !gone && !backup.isEmpty();
		if (has_backup) QVERIFY(QFile::copy(QString::fromStdString(backup == "own" ? file : other.File()), Backup(file)));
		if (gone)	QVERIFY(QFile::remove(QString::fromStdString(file)));
		else		CutFile(file);
		const QByteArray cut = ReadAll(file);
		if (changed)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			doc.d->WriteStringPref("test/key", "unsaved", IDocPrefs::pref_type_doc);
			doc.d->WriteIntSetPref("test/set", { 3, 5 });
		}
		else QVERIFY(!doc.d->IsDirty());
		const string before = doc.Content();
		const int undos = CountUndos(doc);
		Hierarchy tree(doc);
		auto in_hierarchy = [&](const char * what) { return tree.Rows().contains(what); };
		QVERIFY(in_hierarchy("Tower"));

		bool intact = true;										// while a question is shown
		sWhileAsked = [&]
		{
			doc.w->UpdateNow();									// the event loop of a real one draws the window
			intact = intact && in_hierarchy("Tower") && doc.Content() == before;
		};
		if (changed) sAnswers = { 1 };							// "Are you sure ..."
		sAnswers.push_back(answer);
		doc.w->MenuPicked(gui_Revert);
		sWhileAsked = nullptr;
		QCOMPARE(sQuestions.size(), int(changed) + has_backup);
		QCOMPARE(sAlerts.size(), has_backup ? 0 : 1);
		QVERIFY(intact);
		QVERIFY(ReadAll(file) == cut);
		doc.w->UpdateNow();
		if (answer)
		{
			QVERIFY(doc.Content() == (backup == "own" ? saved : other.Content()));
			QVERIFY(in_hierarchy("Hangar") == (backup == "own"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier);
			QVERIFY(doc.Content() == before);
			doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
			SavedAsBackupOnly(doc);
			return;
		}
		QVERIFY(doc.Content() == before);
		QVERIFY(in_hierarchy("Tower") && in_hierarchy("Hangar") == !changed);
		QCOMPARE(CountUndos(doc), undos);
		QVERIFY(doc.d->IsDirty());								// what is on the disk is damaged, so closing has to ask in any case
		if (changed)
		{
			set<int> numbers;
			doc.d->ReadIntSetPref("test/set", numbers);
			QVERIFY(numbers == set<int>({ 3, 5 }));
			QCOMPARE(doc.d->ReadStringPref("test/key", "", IDocPrefs::pref_type_doc), string("unsaved"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier);			// its undo steps still work
			QVERIFY(in_hierarchy("Hangar"));
			doc.Key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
			QVERIFY(doc.Content() == before);
		}

		sSaveAnswers = { close_Save };
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
		QTRY_VERIFY(!doc.IsOpen());
		Doc again;
		again.name = doc.name;
		Open(again);
		QVERIFY(again.d && again.Content() == before);
	}

	void RunningWEDTests::repeatedNumber_data()
	{
		QTest::addColumn<bool>("revert");						// or open the package
		QTest::addColumn<bool>("backup");
		QTest::addColumn<QByteArray>("other_class");			// of the second object with the number
		QTest::newRow("Open") << false << false << QByteArray();
		QTest::newRow("Open, backup") << false << true << QByteArray();
		QTest::newRow("Open, other class") << false << false << QByteArray("WED_Group");
		QTest::newRow("Revert") << true << false << QByteArray();
		QTest::newRow("Revert, backup") << true << true << QByteArray();
		QTest::newRow("Revert, other class") << true << true << QByteArray("WED_Group");
	}
	void RunningWEDTests::repeatedNumber()										// a file with two objects of the same number is damaged
	{
		QFETCH(bool, revert);
		QFETCH(bool, backup);
		QFETCH(QByteArray, other_class);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string saved = doc.Content(), file = doc.File();
		if (backup) QVERIFY(QFile::copy(QString::fromStdString(file), Backup(file)));
		QByteArray xml = ReadAll(file);
		const int from = xml.indexOf("<object class=\"WED_TowerViewpoint\""), to = xml.indexOf("</object>", from) + 9;
		QVERIFY(from > 0 && to > from);
		QByteArray twice = xml.mid(from, to - from);
		if (!other_class.isEmpty()) twice.replace("WED_TowerViewpoint", other_class);
		xml.insert(xml.indexOf("</objects>"), twice);
		QFile f(QString::fromStdString(file));
		QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size());
		f.close();

		if (revert)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			const string before = doc.Content();
			sWhileAsked = [&] { doc.w->UpdateNow(); };
			sAnswers = { 1, 0 };								// Revert, and no backup
			doc.w->MenuPicked(gui_Revert);
			sWhileAsked = nullptr;
			QCOMPARE(sQuestions.size(), 1 + backup);
			QVERIFY(doc.Content() == before && doc.d->IsDirty());
			if (backup)
			{
				sAnswers = { 1, 1 };
				doc.w->MenuPicked(gui_Revert);
				QVERIFY(doc.Content() == saved);
			}
		}
		else
		{
			CloseAll();
			sAnswers = { 1 };
			Doc again;
			again.name = doc.name;
			Open(again);
			QCOMPARE(sQuestions.size(), int(backup));
			QCOMPARE(again.d != nullptr, backup);
			if (backup) QVERIFY(again.Content() == saved);
		}
		QCOMPARE(sAlerts.size(), int(!backup));
		if (!backup) QVERIFY2(sAlerts[0].contains("same ID"), qPrintable(sAlerts[0]));
		QVERIFY(ReadAll(file) == xml);
	}

	void RunningWEDTests::failedSave_data()
	{
		QTest::addColumn<QString>("fault");
		QTest::addColumn<QString>("way");						// to save
		QTest::addColumn<QString>("disk");						// what is on it before
		auto row = [](const char * fault, const char * way, const char * disk)
		{
			QTest::addRow("%s, %s, %s", fault, way, disk) << fault << way << disk;
		};
		for (const char * fault : { "full", "full in the middle", "full for a moment", "can't open", "read-only" })
		{
			for (const char * way : { "Save", "Close", "Quit" }) row(fault, way, "file and backup");
			for (const char * disk : { "file", "nothing", "damaged file and backup" }) row(fault, "Save", disk);
		}
	}
	void RunningWEDTests::failedSave()											// the files are those of before, and the document stays open and changed
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(QString, fault);
		QFETCH(QString, way);
		QFETCH(QString, disk);
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& doc : docs)
		{
			Front(doc);
			FILL(doc);
			if (disk == "nothing") continue;
			doc.d->Save();
			doc.d->Revert();									// the file has fewer decimals
			if (disk == "file") continue;
			doc.Select("Tower");
			doc.d->Save();
			if (disk == "file and backup") continue;
			doc.Select("Hangar");
			CutFile(doc.File());
			sAnswers = { 1, 1 };
			doc.w->MenuPicked(gui_Revert);						// "Open backup"
			QCOMPARE(sQuestions.size(), 2);
			sQuestions.clear();
		}
		vector<string> content;
		vector<map<QString, QByteArray> > files;
		QStringList folders;
		for (Doc& doc : docs)
		{
			if (disk != "nothing") doc.Select("Taxi");
			QVERIFY(doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
			content.push_back(doc.Content());
			folders << QFileInfo(QString::fromStdString(doc.File())).path();
			files.push_back(Files(folders.back()));
			QCOMPARE(int(files.back().size()), disk == "nothing" ? 0 : disk == "file" ? 1 : 2);
		}
		QVERIFY(sAlerts.isEmpty());

		bool closed = false;
		{
			FailingDisk failing(fault, folders);
			if (failing.root) QSKIP("This user can write to read-only folders");
			sSaveAnswers = { close_Save, close_Save };
			if (way == "Save")			docs[0].w->MenuPicked(gui_Save);
			else if (way == "Close")	closed = docs[0].d->TryClose();
			else						closed = gApplication->CanQuit();
		}
		QTest::qWait(50);
		QVERIFY(!closed && docs[0].IsOpen() && docs[1].IsOpen());
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(sSavePrompts, int(way != "Save"));
		if (fault == "full for a moment") QCOMPARE(sDiskFull, 1);
		for (int n = 0; n < 2; ++n)
		{
			QCOMPARE(Files(folders[n]).size(), files[n].size());
			QVERIFY(Files(folders[n]) == files[n]);
			QVERIFY(docs[n].Content() == content[n]);
			QVERIFY(docs[n].d->IsDirty());
			QVERIFY(ImplOf(docs[n].w)->isWindowModified());
		}

		docs[0].w->MenuPicked(gui_Save);						// there is room again
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(!docs[0].d->IsDirty() && !ImplOf(docs[0].w)->isWindowModified());
		const auto now = Files(folders[0]);
		QCOMPARE(int(now.size()), disk == "nothing" ? 1 : disk == "damaged file and backup" ? 3 : 2);
		if (disk == "damaged file and backup") QVERIFY(now.at("earth.wed.damaged.xml") == files[0].at("earth.wed.xml"));
		if (disk == "damaged file and backup")	QVERIFY(now.at("earth.wed.bak.xml") == files[0].at("earth.wed.bak.xml"));
		else if (disk != "nothing")				QVERIFY(now.at("earth.wed.bak.xml") == files[0].at("earth.wed.xml"));
		sSavePrompts = 0;
		QVERIFY(docs[0].d->TryClose());
		QTRY_VERIFY(!docs[0].IsOpen());
		QCOMPARE(sSavePrompts, 0);
		Doc again;
		again.name = docs[0].name;
		Open(again);
		QVERIFY(again.d && again.Find("Tower"));
		if (disk != "nothing") QVERIFY(again.Content() == content[0]);
#endif
	}

	void RunningWEDTests::backupStaysGood_data()
	{
		QTest::addColumn<QString>("disk");
		for (const char * disk : { "good file", "opened the backup", "reverted to the backup", "reverted, but not to the backup", "file missing", "repaired by hand" })
			QTest::newRow(disk) << disk;
	}
	void RunningWEDTests::backupStaysGood()										// at any moment of a save, whatever has failed before, the backup is the last good file
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(QString, disk);
		const bool repaired = disk == "repaired by hand", good_file = disk == "good file" || repaired, missing = disk == "file missing";
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string first = doc.Content();
		doc.Select("Tower");
		doc.d->Save();
		string second = doc.Content();
		const string file = doc.File();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(file)).path();
		if (missing)						QVERIFY(QFile::remove(QString::fromStdString(file)));
		else if (disk != "good file")		CutFile(file);
		if (disk == "opened the backup" || missing || repaired)
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
			sAnswers = { 1 };
			Open(doc);
			QCOMPARE(sQuestions.size(), 1);
			QCOMPARE(sQuestions[0].contains("earth.wed.damaged.xml"), !missing);
			if (repaired)										// as in the manual, but with WED still open
			{
				QVERIFY(QFile::remove(QString::fromStdString(file)) && QFile::rename(Backup(file), QString::fromStdString(file)));
				second = first;
			}
		}
		else if (!good_file)
		{
			doc.w->MenuPicked(gui_Clear);						// Revert needs a change
			sAnswers = { 1, disk == "reverted to the backup" };
			doc.w->MenuPicked(gui_Revert);
			QCOMPARE(sQuestions.size(), 2);
		}
		QVERIFY(doc.d);
		sQuestions.clear();
		doc.Select("Taxi");
		const string content = doc.Content();
		const auto before = Files(folder);
		const QByteArray last_good = before.at(good_file ? main : bak), bad = good_file || missing ? QByteArray() : before.at(main);
		auto bad_is_kept = [&](const map<QString, QByteArray>& files)
		{
			return bad.isEmpty() ? !files.count("earth.wed.damaged.xml") : files.count("earth.wed.damaged.xml") && files.at("earth.wed.damaged.xml") == bad;
		};

		map<QString, QByteArray> during;
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { during = Files(folder); };
			QVERIFY(!doc.d->Save());
		}
		const QString saving = kNewFile;
		QVERIFY(during.count(saving));
		during.erase(saving);
		QVERIFY(during == before);								// nothing else has been touched yet
		QVERIFY(Files(folder) == before);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(!sAlerts[0].contains(bak));

		// WED dies there: what is on the disk goes into another package, and that is opened
		{
			Doc dead;
			dead.name = NewPackage();
			const string path = gPackageMgr->ComputePath(dead.name, "earth.wed.xml");
			for (auto& f : during)
			{
				QFile out(QFileInfo(QString::fromStdString(path)).path() + "/" + f.first);
				QVERIFY(out.open(QIODevice::WriteOnly) && out.write(f.second) == f.second.size());
			}
			sAnswers = { 1 };
			Open(dead);
			QCOMPARE(sQuestions.size(), int(!good_file));
			sAnswers.clear();
			QVERIFY(dead.d && dead.Content() == (good_file ? second : first));
			QVERIFY(dead.d->Save());
			const auto now = Files(QFileInfo(QString::fromStdString(path)).path());
			QVERIFY(now.at(bak) == last_good && bad_is_kept(now));
		}

		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { failing.Protect(folder, QFile::ReadOwner | QFile::ExeOwner); };		// so the new file can't be deleted
			QVERIFY(!doc.d->Save());
			if (QFileInfo(folder).isWritable()) QSKIP("This user can write to read-only folders");
		}
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(sAlerts[1].contains("still open"));
		QVERIFY(QFile::remove(folder + "/" + saving));
		QVERIFY(Files(folder) == before);
		QVERIFY(doc.d->IsDirty() && doc.Content() == content);

		during.clear();
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { during = Files(folder); };
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(during.count(saving));
		during.erase(saving);
		QVERIFY(during == before && Files(folder) == before);

		QVERIFY(doc.d->Save());
		const auto now = Files(folder);
		QCOMPARE(int(now.size()), bad.isEmpty() ? 2 : 3);
		QVERIFY(now.at(bak) == last_good && bad_is_kept(now) && !doc.d->IsDirty());
		const QByteArray saved = now.at(main);
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());									// from here on it goes as usual
		QVERIFY(Files(folder).size() == now.size() && Files(folder).at(bak) == saved && bad_is_kept(Files(folder)));
#endif
	}

	void RunningWEDTests::diskGoesAwayWhileSaving()								// so WED can't even delete the new file
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		doc.d->Save();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(doc.File())).path();
		const QByteArray last_good = Files(folder).at(main), older = Files(folder).at(bak);
		doc.Select("Taxi");
		for (int n = 0; n < 3; ++n)
		{
			{
				FailingDisk failing("full in the middle", { folder });
				sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
				QVERIFY(!doc.d->Save());
				if (QFileInfo(QString::fromStdString(doc.File())).exists()) QSKIP("This user can look into every folder");
			}
			QVERIFY(Files(folder).at(main) == last_good && Files(folder).at(bak) == older);
		}
		QVERIFY(doc.d->Save());
		QVERIFY(Files(folder).at(bak) == last_good);

		// The same once more, and then the user puts the backup in its place, with WED still open
		doc.Select("Hangar");
		const QByteArray saved = Files(folder).at(main);
		{
			FailingDisk failing("full in the middle", { folder });
			sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(Files(folder).at(main) == saved && Files(folder).at(bak) == last_good);
		QVERIFY(QFile::remove(folder + "/" + main) && QFile::rename(folder + "/" + bak, folder + "/" + main));
		{
			FailingDisk failing("full in the middle", { folder });
			QVERIFY(!doc.d->Save());
		}
		QVERIFY(Files(folder).at(main) == last_good && !Files(folder).count(bak));
		QVERIFY(doc.d->Save() && Files(folder).at(bak) == last_good);
#endif
	}

	void RunningWEDTests::failuresInARow_data()
	{
		QTest::addColumn<bool>("unread");						// the document is from the backup, WED couldn't read earth.wed.xml
		QTest::addColumn<QString>("steps");
		// away: the disk goes away while saving, so the new file stays there. full: write error. locked: the folder is read-only, and the user cancels.
		// other: another program changes the file that WED can't read, and it's still bad. revert: Revert while the disk is away. save: works
		auto row = [](bool unread, const char * steps) { QTest::addRow("%s%s", unread ? "opened the backup, " : "", steps) << unread << steps; };
		row(false, "away full save");
		row(false, "away full away away save");
		row(false, "away locked save");
		row(false, "away locked full locked away save");
		row(false, "away revert save");
		row(false, "away revert full save");
		row(true, "full away full save");
		row(true, "other full save");
		row(true, "revert save");
	}
	void RunningWEDTests::failuresInARow()										// and the last good file is still there. The rows are what a search over the real Save and Revert found
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		QFETCH(bool, unread);
		QFETCH(QString, steps);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		doc.d->Save();
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml", folder = QFileInfo(QString::fromStdString(doc.File())).path();
		QByteArray bad;
		if (unread)
		{
			CutFile(doc.File());
			doc.w->MenuPicked(gui_Clear);						// Revert needs a change
			sAnswers = { 1, 1 };
			doc.w->MenuPicked(gui_Revert);
			bad = Files(folder).at(main);
		}
		const QByteArray last_good = Files(folder).at(unread ? bak : main);
		doc.Select("Taxi");
		const string content = doc.Content();
		for (const QString& step : steps.split(' '))
		{
			const bool save = step == "save";
			if (step == "other")
			{
				QFile f(folder + "/" + main);
				QVERIFY(f.open(QIODevice::Append) && f.write("<other/>") == 8);
				f.close();
				bad = Files(folder).at(main);
			}
			else if (save)
				QVERIFY(doc.d->Save());
			else
			{
				FailingDisk failing(step == "locked" ? "read-only folder" : step == "revert" ? "" : "full in the middle", { folder });
				if (failing.root) QSKIP("This user can write to read-only folders");
				if (step == "away") sWhileSaving = [&] { failing.Protect(folder, QFile::Permissions()); };
				if (step == "revert")
				{
					failing.Protect(folder, QFile::Permissions());
					sAnswers = { 1 };
					doc.w->MenuPicked(gui_Revert);
				}
				else
					QVERIFY(!doc.d->Save());
				if ((step == "away" || step == "revert") && QFileInfo(folder + "/" + main).exists()) QSKIP("This user can look into every folder");
			}
			const auto now = Files(folder);
			const QByteArray where = "after " + step.toLatin1();
			QVERIFY2((now.count(bak) && now.at(bak) == last_good) || (!save && now.count(main) && now.at(main) == last_good), where);
			bool kept = bad.isEmpty();
			for (auto& f : now) kept = kept || f.second == bad;
			QVERIFY2(kept, where);
			QVERIFY2(doc.Content() == content && doc.d->IsDirty() == !save, where);
		}
#endif
	}

	void RunningWEDTests::readErrorWhileOpening_data()
	{
		QTest::addColumn<int>("first");							// byte that can't be read
		QTest::addColumn<bool>("revert");						// or open the package
		for (bool revert : { true, false })
		{
			QTest::addRow("%s, at once", revert ? "Revert" : "Open") << 0 << revert;
			if (IBM) QTest::addRow("%s, in the middle", revert ? "Revert" : "Open") << 6000 << revert;
		}
	}
	void RunningWEDTests::readErrorWhileOpening()								// the file opens, but reading fails: "can't be read", and never half of a document
	{
		QFETCH(int, first);
		QFETCH(bool, revert);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		const QString name = QString::fromStdString(doc.File());
		const QByteArray saved = ReadAll(doc.File());
		QVERIFY(saved.size() > first + 100);
		if (revert) doc.Select("Tower");						// Revert needs a change
		else
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
		}
		const string before = revert ? doc.Content() : "";
		sAnswers = { 1 };
		{
#if IBM
			LockedBytes lock(name, first);
			QVERIFY(lock.locked);
#else
			QVERIFY(QFile::remove(name) && QDir().mkdir(name));	// a folder can be opened there, and not read
#endif
			if (revert)	doc.w->MenuPicked(gui_Revert);
			else		Open(doc);
			QCOMPARE(sAlerts.size(), 1);
			QVERIFY2(sAlerts[0].contains("read"), qPrintable(sAlerts[0]));
			QCOMPARE(doc.d != nullptr, revert);
			if (revert) QVERIFY(doc.Content() == before && doc.d->IsDirty());
		}
		if (IBM) QVERIFY(ReadAll(name.toStdString()) == saved);
		if (!revert) return;
		QVERIFY(doc.d->Save());
		QVERIFY(QFileInfo(name).isFile());
		const QString kept = QFileInfo(name).path() + "/earth.wed.damaged.xml";
		QVERIFY(IBM ? ReadAll(kept.toStdString()) == saved : QFileInfo(kept).isDir());
	}
	void	RunningWEDTests::SetReadOnly(const QString& path, bool on)
	{
		QFile::setPermissions(path, on ? QFile::Permissions(QFile::ReadOwner) : QFile::ReadOwner | QFile::WriteOwner);
	}

	void RunningWEDTests::SaveTwice(Doc& doc)						// so there is a backup
	{
		doc = NewDoc();
		FILL(doc);
		QVERIFY(doc.d->Save());
		Change(doc);
		QVERIFY(doc.d->Save());
	}
#define SAVE_TWICE(doc)	do { SaveTwice(doc); if (QTest::currentTestFailed()) return; } while (0)

	void RunningWEDTests::savingLeavesCompleteFiles_data()
	{
		QTest::addColumn<QString>("fault");
		for (const char * f : { "none", "exception", "write error" }) QTest::newRow(f) << f;
	}
	void RunningWEDTests::savingLeavesCompleteFiles()						// in the middle of it, where WED or the computer can die
	{
		QFETCH(QString, fault);
#if !IBM
		if (fault == "write error") QSKIP("only Windows can lock a file so");
#endif
		Doc doc;
		SAVE_TWICE(doc);
		SaveHook::AddTo(doc.d);
		const QString folder = Folder(doc);
		const auto before = Files(folder);
		const string content = doc.Content();
		map<QString, QByteArray> during;
		bool saved = false, threw = false;
		{
#if IBM
			std::optional<LockedBytes> lock;
#endif
			sWhileWriting = [&]
			{
				during = Files(folder);
#if IBM
				if (fault == "write error")
				{
					const QStringList saving = NewFiles(folder);
					lock.emplace(folder + "/" + (saving.isEmpty() ? QString("earth.wed.xml") : saving[0]), 0);
				}
#endif
				if (fault == "exception") throw std::runtime_error("from a test");
			};
			try { saved = doc.d->Save(); } catch (...) { threw = true; }
			sWhileWriting = nullptr;
		}
		QVERIFY2(!during.empty() && during["earth.wed.xml"] == before.at("earth.wed.xml"), "earth.wed.xml isn't complete while WED saves");
		QVERIFY2(during["earth.wed.bak.xml"] == before.at("earth.wed.bak.xml"), "the backup isn't there while WED saves");
		QVERIFY(!threw);
		QCOMPARE(saved, fault == "none");
		QCOMPARE(sAlerts.size(), int(!saved));
		if (!saved)
		{
			QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
			QVERIFY(Files(folder) == before && doc.d->IsDirty() && doc.Content() == content);
			QVERIFY(doc.d->Save());
		}
		const auto now = Files(folder);
		QCOMPARE(int(now.size()), 2);
		QVERIFY(IsComplete(now.at("earth.wed.xml")) && now.at("earth.wed.bak.xml") == before.at("earth.wed.xml") && !doc.d->IsDirty());
	}

	void RunningWEDTests::everyStepOfSaving_data()
	{
		QTest::addColumn<QString>("state");						// of the files before
		QTest::addColumn<bool>("links");						// what the disk can do
		QTest::addColumn<bool>("replace");
		for (const char * state : { "good", "read-only", "damaged", "missing", "no backup" })
			for (int can = 0; can < 4; ++can)
				QTest::addRow("%s%s%s", state, can & 1 ? "" : ", no links", can & 2 ? "" : ", no replacing") << state << bool(can & 1) << bool(can & 2);
	}
	void RunningWEDTests::everyStepOfSaving()									// WED can die before each one, and each one can fail
	{
		QFETCH(QString, state);
		QFETCH(bool, links);
		QFETCH(bool, replace);
		const QString main = "earth.wed.xml", bak = "earth.wed.bak.xml";
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		vector<map<QString, QByteArray> > seen;					// at the steps, if none fails
		map<QString, QByteArray> seen_first;
		QByteArray seen_bad;
		string seen_old, seen_new;
		auto at = [](const map<QString, QByteArray>& files, const QString& name) { return files.count(name) ? files.at(name) : QByteArray(); };
		int steps = 0;
		bool failed = true;
		for (int fail = -1; failed; ++fail)						// -1: none
		{
			// The files as they shall be
			const QByteArray when = "step " + QByteArray::number(fail);
			SetReadOnly(folder + "/" + main, false);
			for (const QString& f : QDir(folder).entryList({ "*.damaged*" }, QDir::Files)) QVERIFY(QFile::remove(folder + "/" + f));
			QVERIFY2(doc.d->Save(), when);
			doc.d->Revert();									// the file has fewer decimals
			const string older = doc.Content();
			Change(doc);
			QVERIFY2(doc.d->Save(), when);
			string old = doc.Content();
			QByteArray bad;
			if (state == "damaged")
			{
				CutFile(doc.File());
				bad = ReadAll(doc.File());
				doc.d->SetDirty();
				sAnswers = { 1, 1 };
				doc.d->Revert();								// "Open backup"
				old = older;
			}
			if (state == "missing")
			{
				QVERIFY(QFile::remove(folder + "/" + main));
				old = older;
			}
			if (state == "no backup") QVERIFY(QFile::remove(folder + "/" + bak));
			if (state == "read-only") SetReadOnly(folder + "/" + main, true);
			Change(doc);
			const string content = doc.Content();
			const auto before = Files(folder);
			const QByteArray last_good = before.at(state == "damaged" || state == "missing" ? bak : main);
			sAlerts.clear();

			int step = 0;
			failed = false;
			vector<map<QString, QByteArray> > during;
			QByteArrayList what_next;
			gFileStepHook = [&](const char * what, const char *) -> int
			{
				if (!strcmp(what, "look") || !strcmp(what, "read")) return 0;		// read: see fileThatCantBeReadIsKept
				during.push_back(Files(folder));
				what_next << what;
				if (step++ == fail)
				{
					failed = true;
					return EIO;
				}
				if (!links && !strcmp(what, "link")) return 1;
				if (!replace && !strcmp(what, "replace")) return IBM ? 50 : EEXIST;		// 50: ERROR_NOT_SUPPORTED
				return 0;
			};
			const bool saved = doc.d->Save();
			gFileStepHook = nullptr;
			const auto now = Files(folder);
			during.push_back(now);
			what_next << "";
			if (fail < 0)
			{
				steps = step;
				QVERIFY(steps >= (state == "missing" ? 2 : 3) && saved && sAlerts.isEmpty());
				seen = during;
				seen_first = before;
				seen_bad = bad;
				seen_old = old;
				seen_new = content;
				failed = true;
			}
			for (size_t n = 0; n < during.size(); ++n)
			{
				const auto& f = during[n];
				// "unlink" is the second half of a rename on Mac and Linux: the new file is in its place then, but goes away again if that fails
				const bool is_new = what_next[int(n)] == "unlink" && f.count(kNewFile) && at(f, main) == f.at(kNewFile);
				if (f.count(main) && f.at(main) != bad)
					QVERIFY2(IsComplete(f.at(main)) && (f.at(main) == last_good || !before.count(main) || f.at(main) == at(now, main) || is_new), when);
				else
					QVERIFY2(f.count(bak) && f.at(bak) == last_good, when);
				if (f.count(bak)) QVERIFY2(IsComplete(f.at(bak)), when);
				if (before.count(bak) && replace) QVERIFY2(f.count(bak), when);
				bool kept = bad.isEmpty();
				for (auto& one : f) kept = kept || one.second == bad;
				QVERIFY2(kept, when);
			}
			QVERIFY2(NewFiles(folder).isEmpty(), when);
			QVERIFY2(!QFile::exists(folder + "/earth.wed.bak.bak.xml"), when);
			QVERIFY2(doc.Content() == content && doc.d->IsDirty() == !saved, when);
#if IBM
			if (state == "read-only") QVERIFY2(!QFileInfo(folder + "/" + main).isWritable(), when);
#endif
			if (saved)
			{
				QVERIFY2(now.at(main) != last_good, when);
				const bool renewed = at(now, bak) == last_good;
				QVERIFY2(renewed || !sAlerts.isEmpty(), when);
				QVERIFY2(sAlerts.isEmpty() || sAlerts[0].startsWith("Saved."), qPrintable(sAlerts.join('|')));
			}
			else
			{
				QCOMPARE(sAlerts.size(), 1);
				QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
				if (replace || bad.size()) QVERIFY2(now == before, when);
				else QVERIFY2(now.count(main) == before.count(main) && (!before.count(main) || now.at(main) == last_good), when);
			}
		}

		// WED dies at each of the steps: the files go into other packages, and those are opened
		if (links != replace) return;							// nothing new there
		set<std::tuple<QByteArray, QByteArray, bool> > opened;
		for (size_t n = 0; n < seen.size(); ++n)
		{
			if (!opened.insert({ at(seen[n], main), at(seen[n], bak), seen[n].count(kNewFile) }).second) continue;
			const QByteArray when = "dead at step " + QByteArray::number(int(n));
			const bool by_itself = seen[n].count(main) && at(seen[n], main) != seen_bad;
			Doc dead;
			dead.name = NewPackage();
			const QString place = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(dead.name, "earth.wed.xml"))).path();
			for (auto& f : seen[n]) QVERIFY(Write(place + "/" + f.first, f.second));
			sQuestions.clear();
			sAnswers = { 1 };
			Open(dead);
			QVERIFY2(dead.d && sQuestions.size() == int(!by_itself), when);
			QVERIFY2(dead.Content() == (by_itself && (!seen_first.count(main) || at(seen[n], main) != at(seen_first, main)) ? seen_new : seen_old), when);
			for (int again = 0; again < 2; ++again)
			{
				Change(dead);
				QVERIFY2(dead.d->Save(), when);
				const auto now = Files(place);
				for (auto& f : seen[n])
					if (f.first == kNewFile || f.first.startsWith(kOldFile) || (f.first == main && !by_itself))
					{
						bool kept = false;
						for (auto& one : now) kept = kept || one.second == f.second;
						QVERIFY2(kept, when);
					}
			}
			CloseAll();
		}
	}

	void RunningWEDTests::backupIsRenewed_data()
	{
		QTest::addColumn<QString>("state");
		for (const char * state : { "read-only file", "read-only backup", "read-only .bak.bak", ".bak.bak is a folder", "one file with two names" }) QTest::newRow(state) << state;
		if (IBM) QTest::newRow(".bak.bak held") << ".bak.bak held";
	}
	void RunningWEDTests::backupIsRenewed()										// by each save, whatever is in the way
	{
		QFETCH(QString, state);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml", bakbak = folder + "/earth.wed.bak.bak.xml";
		if (state == "read-only file")		SetReadOnly(main, true);
		if (state == "read-only backup")	SetReadOnly(bak, true);
		if (state.contains(".bak.bak"))		QVERIFY(state.endsWith("folder") ? QDir().mkdir(bakbak) : Write(bakbak, "<doc"));
		if (state == "read-only .bak.bak")	SetReadOnly(bakbak, true);
		if (state.startsWith("one file"))
		{
			std::error_code err;
			QVERIFY(QFile::remove(bak));
			std::filesystem::create_hard_link(main.toStdU16String(), bak.toStdU16String(), err);
			if (err) QSKIP("no hard links on this disk");
		}
#if IBM
		std::optional<HeldFile> held;
		if (state == ".bak.bak held") QVERIFY(held.emplace(bakbak, 0).Works());
#endif
		for (int n = 0; n < 4; ++n)
		{
			const QByteArray before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save());
			const QByteArray now = ReadAll(main.toStdString());
			QVERIFY2(IsComplete(now) && now != before, QByteArray::number(n));
			QVERIFY2(ReadAll(bak.toStdString()) == before, "the backup isn't the version before, save " + QByteArray::number(n + 1));
			QVERIFY(sAlerts.isEmpty() && NewFiles(folder).isEmpty());
			if (state == "read-only file") QVERIFY(QFileInfo(main).permission(QFile::ReadUser) && !(QFile::permissions(main) & QFile::WriteOwner));
			QVERIFY(QFile::permissions(bak) & QFile::WriteOwner || !IBM);		// or an older WED can't replace it
		}
		if (state.contains(".bak.bak")) SetReadOnly(bakbak, false);
	}

	void RunningWEDTests::backupIsHeld_data()
	{
		QTest::addColumn<bool>("read_only");					// earth.wed.xml
		QTest::addColumn<bool>("folder");						// in the place of the backup
		if (IBM) QTest::newRow("held") << false << false;
		if (IBM) QTest::newRow("held, read-only file") << true << false;
		QTest::newRow("a folder") << false << true;
	}
	void RunningWEDTests::backupIsHeld()											// so it can't be renewed. The user hears that once, until one works again.
	{
		QFETCH(bool, read_only);
		QFETCH(bool, folder);
		Doc doc;
		SAVE_TWICE(doc);
		const QString main = Folder(doc) + "/earth.wed.xml", bak = Folder(doc) + "/earth.wed.bak.xml";
		SetReadOnly(main, read_only);
		for (int round = 0; round < 2; ++round)
		{
			const QByteArray older = ReadAll(bak.toStdString());
			QByteArray before;
			{
#if IBM
				HeldFile held(folder ? main + "x" : bak, 0);
				QVERIFY(held.Works() == !folder);
#endif
				if (folder) QVERIFY(QFile::remove(bak) && QDir().mkpath(bak + "/inside"));
				for (int n = 0; n < 3; ++n)
				{
					before = ReadAll(main.toStdString());
					Change(doc);
					QVERIFY(doc.d->Save() && !doc.d->IsDirty());
					QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != before);
					QCOMPARE(sAlerts.size(), round + 1);
					QVERIFY2(sAlerts.back().startsWith("Saved.") && sAlerts.back().contains("earth.wed.bak.xml"), qPrintable(sAlerts.back()));
					QVERIFY(NewFiles(Folder(doc)).isEmpty());
				}
			}
			if (folder)	QVERIFY(QDir(bak).removeRecursively());
			else		QVERIFY(ReadAll(bak.toStdString()) == older);
			before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save());
			QVERIFY(ReadAll(bak.toStdString()) == before);
			QCOMPARE(sAlerts.size(), round + 1);
		}
	}

	void RunningWEDTests::fileIsHeld_data()
	{
		QTest::addColumn<int>("share");							// what the other program lets WED do
		QTest::addColumn<bool>("read_only");
		QTest::newRow("nothing") << 0 << false;
		QTest::newRow("read") << 1 << false;
		QTest::newRow("read and write") << 3 << false;
		QTest::newRow("delete") << 7 << false;
		QTest::newRow("read, read-only file") << 1 << true;
	}
	void RunningWEDTests::fileIsHeld()											// earth.wed.xml: nothing is saved, and nothing is lost however often that fails
	{
#if !IBM
		QSKIP("only on Windows can a program do that");
#else
		QFETCH(int, share);
		QFETCH(bool, read_only);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		SetReadOnly(main, read_only);
		const auto before = Files(folder);
		Change(doc);
		const string content = doc.Content();
		for (int n = 1; n <= 3; ++n)
		{
			{
				HeldFile held(main, share);
				QVERIFY(held.Works() && !doc.d->Save());
			}
			QCOMPARE(sAlerts.size(), n);
			QVERIFY2(sAlerts.back().contains("still open") && sAlerts.back().contains("earth.wed.xml") && sAlerts.back().contains("other programs"), qPrintable(sAlerts.back()));
			QVERIFY(Files(folder) == before && doc.d->IsDirty() && doc.Content() == content);
			QVERIFY(QFileInfo(main).isWritable() == !read_only);
		}
		std::unique_ptr<HeldFile> held(new HeldFile(main, share));		// only for a moment, as a virus scanner does
		QVERIFY(held->Works());
		std::thread other([&] { Sleep(300); held->Release(); });
		const bool saved = doc.d->Save();
		other.join();
		QVERIFY(saved && !doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), 3);
		QVERIFY(Files(folder).size() == 2 && Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.xml"));
#endif
	}

	void RunningWEDTests::newFilesOfDeadSave()									// they aren't in the way, are never opened, and go when they are old and incomplete
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		const QByteArray other = ReadAll(doc.File()).replace("\"Tower\"", "\"Other\"");
		auto put = [&](const char * name, int days, bool cut = false)
		{
			QFile f(folder + "/" + name);
			return Write(f.fileName(), cut ? other.left(other.size() / 2) : other) && f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime);
		};
		QVERIFY(put("earth.wed.~wn", 0) && put("earth.wed.~wn2", 2, true) && put("earth.wed.~wn3", 0, true) && put("earth.wed.~wn40", 3, true));
		QVERIFY(put("earth.wed.~wn6", 3));
		QVERIFY(put("earth.wed.~wns", 3) && put("earth.wed.~wn2.txt", 3) && put("earth.wed.damaged.xml", 3) && QDir().mkdir(folder + "/earth.wed.~wn5"));
		SetReadOnly(folder + "/earth.wed.~wn3", true);
		// An old earth.wed.xml on its way to the backup has the time when it was saved. Another WED can need it now.
		std::error_code err;
		QVERIFY(put("earth.wed.damaged7.xml", 3));
		std::filesystem::create_hard_link((folder + "/earth.wed.damaged7.xml").toStdU16String(), (folder + "/" + kOldFile).toStdU16String(), err);
		if (err) QVERIFY(put(kOldFile, 3));
		const QStringList stay { "earth.wed.~wn", "earth.wed.~wn6", "earth.wed.~wn3", "earth.wed.~wn5" , "earth.wed.~wns", "earth.wed.~wn2.txt", kOldFile };
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(doc.File());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before && IsComplete(ReadAll(doc.File())) && ReadAll(doc.File()) != other);
			const QStringList left = NewFiles(folder);
			QVERIFY2(QSet<QString>(left.begin(), left.end()) == QSet<QString>(stay.begin(), stay.end()), qPrintable(left.join(' ')));
			QVERIFY(ReadAll((folder + "/earth.wed.~wn").toStdString()) == other && QFile::exists(folder + "/earth.wed.damaged.xml"));
			QVERIFY(ReadAll((folder + "/" + kOldFile).toStdString()) == other);
		}
		SetReadOnly(folder + "/earth.wed.~wn3", false);

		const QString main = QString::fromStdString(doc.File()), bak = Backup(doc.File());
		CloseAll();
		QVERIFY(QFile::remove(main) && QFile::remove(bak));
		doc.d = nullptr;
		doc.w = nullptr;
		sAnswers = { 1 };
		Open(doc);												// "Start empty"
		QCOMPARE(sQuestions.size(), 1);							// see leftFileIsNamed
		QVERIFY(doc.d && !doc.Find("Other") && !doc.Find("Taxi"));
	}

	void RunningWEDTests::twoDocumentsSave()										// two WEDs with one package. One saves all of it while the other is in the middle.
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		{
			QFile f(main);
			QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-3), QFileDevice::FileModificationTime));
		}
		doc.d->Revert();
		double bounds[4] = { -180, -90, 180, 90 };
		WED_Document other(doc.name, bounds);
		const QByteArray before = ReadAll(main.toStdString());
		Change(doc);
		bool other_saves = false, other_saved = false;
		gFileStepHook = [&](const char * what, const char *) -> int
		{
			if (strcmp(what, "replace") || other_saves) return 0;
			other_saves = true;
			other_saved = other.Save();
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(saved && other_saved);
		QVERIFY2(sAlerts.isEmpty(), qPrintable(sAlerts.join('|')));
		QVERIFY(ReadAll(bak.toStdString()) == before && IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != before);
		QVERIFY(NewFiles(folder).isEmpty());
	}

	void RunningWEDTests::stepIsDoneButFails_data()
	{
		QTest::addColumn<QString>("step");
		QTest::addColumn<QString>("onto");
		QTest::addColumn<bool>("damaged");
		QTest::addColumn<bool>("known");						// whether the file is known to be the same one afterwards. Not so on FAT.
		QTest::newRow("replace") << "replace" << "earth.wed.xml" << false << true;
		QTest::newRow("replace, damaged") << "replace" << "earth.wed.xml" << true << true;
		QTest::newRow("replace, other number") << "replace" << "earth.wed.xml" << false << false;
		QTest::newRow("replace, damaged, other number") << "replace" << "earth.wed.xml" << true << false;
		QTest::newRow("backup") << "replace" << "earth.wed.bak.xml" << false << true;
		QTest::newRow("missing") << "rename" << "earth.wed.xml" << false << true;
		QTest::newRow("link") << "link" << kOldFile << false << true;
		QTest::newRow("link, damaged") << "link" << "earth.wed.damaged.xml" << true << true;
		if (!IBM) QTest::newRow("unlink") << "unlink" << kNewFile << false << true;		// second half of a rename
	}
	void RunningWEDTests::stepIsDoneButFails()									// the answer of a network folder got lost. The file that a step protects must stay.
	{
		QFETCH(QString, step);
		QFETCH(QString, onto);
		QFETCH(bool, damaged);
		QFETCH(bool, known);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		if (damaged)
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
		}
		const QByteArray before = ReadAll(main.toStdString()), older = ReadAll(bak.toStdString());
		const bool missing = step == "rename" || step == "unlink";
		if (missing) QVERIFY(QFile::remove(main));
		Change(doc);
		int count = 0;
		std::error_code err;
		gFileStepHook = [&](const char * what, const char * path) -> int
		{
			if (step != what || QFileInfo(QString::fromUtf8(path)).fileName() != onto || count) return 0;
			++count;
			const QString to = QString::fromUtf8(path), from = folder + "/" + (step == "link" ? "earth.wed.xml" : onto == "earth.wed.xml" ? kNewFile : kOldFile);
			if (step == "link")			std::filesystem::create_hard_link(from.toStdU16String(), to.toStdU16String(), err);
			else if (step == "unlink")	QFile::remove(to);
			else if (known)				std::filesystem::rename(from.toStdU16String(), to.toStdU16String(), err);
			else
			{
				const QByteArray all = ReadAll(from.toStdString());
				if (!QFile::remove(to) || !Write(to, all) || !QFile::remove(from)) count = 100;
			}
			return step == "unlink" ? ENOENT : EIO;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		if (err) QSKIP("no hard links on this disk");
		QCOMPARE(count, 1);
		QCOMPARE(saved, known);
		QCOMPARE(doc.d->IsDirty(), !known);
		QCOMPARE(sAlerts.size(), int(!known));
		const QByteArray now = ReadAll(main.toStdString());
		QVERIFY(IsComplete(now) && now != before && now != older);
		const auto files = Files(folder);
		QVERIFY(ReadAll(bak.toStdString()) == (damaged || missing || !known ? older : before));
		if (known) QVERIFY2(NewFiles(folder).isEmpty(), qPrintable(NewFiles(folder).join(' ')));
		bool kept = missing;
		for (auto& f : files) kept = kept || f.second == before;
		QVERIFY2(kept, "the file of before is gone");
		if (damaged) QVERIFY(files.count("earth.wed.damaged.xml") && files.at("earth.wed.damaged.xml") == before);
		Change(doc);
		QVERIFY(doc.d->Save() && !doc.d->IsDirty());
	}

	void RunningWEDTests::fileCantBePutBack_data()
	{
		QTest::addColumn<bool>("damaged");
		QTest::addColumn<bool>("moved");						// it was moved away, but that reported an error
		QTest::newRow("good file") << false << false;
		QTest::newRow("damaged file") << true << false;
		QTest::newRow("good file, lost answer") << false << true;
	}
	void RunningWEDTests::fileCantBePutBack()									// on a disk that can't replace, so earth.wed.xml is missing after the save has failed
	{
		QFETCH(bool, damaged);
		QFETCH(bool, moved);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		if (damaged)
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();
			QVERIFY(doc.d->Save());								// so there is a saved state to go back to
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();
			QVERIFY(QFile::remove(folder + "/earth.wed.damaged.xml"));
		}
		const QByteArray before = ReadAll(main.toStdString()), last_good = damaged ? ReadAll(bak.toStdString()) : before;
		Change(doc);
		gFileStepHook = [&](const char * what, const char * path) -> int
		{
			if (!strcmp(what, "replace"))	return IBM ? 50 : EEXIST;
			if (moved && !strcmp(what, "rename") && QString::fromUtf8(path).endsWith(kOldFile))
			{
				Write(QString::fromUtf8(path), before);			// another number, as on FAT
				QFile::remove(main);
				return EIO;
			}
			if (!strcmp(what, "rename"))	return QString::fromUtf8(path).endsWith("/earth.wed.xml") || QString::fromUtf8(path).endsWith("\\earth.wed.xml") ? EIO : 0;
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(!saved && !QFile::exists(main) && ReadAll(bak.toStdString()) == last_good);
		QCOMPARE(sAlerts.size(), 1);
		if (!moved) QVERIFY2(sAlerts[0].contains(damaged ? "earth.wed.damaged.xml" : "earth.wed.bak.xml"), qPrintable(sAlerts[0]));
		if (damaged) QVERIFY(ReadAll((folder + "/earth.wed.damaged.xml").toStdString()) == before);
		const QRegularExpressionMatch kept = QRegularExpression("wanted to save is in '([^']*)'").match(sAlerts[0]);
		const QByteArray unsaved = ReadAll(kept.captured(1).toStdString());
		QVERIFY2(IsComplete(unsaved) && unsaved != before, qPrintable(sAlerts[0]));
		doc.w->MenuPicked(gui_Undo);							// to what was in the file. It's missing now.
		QVERIFY(doc.d->IsDirty());
		doc.w->MenuPicked(gui_Redo);
		QVERIFY(doc.d->Save() && !doc.d->IsDirty() && ReadAll(main.toStdString()) == unsaved && ReadAll(bak.toStdString()) == last_good);
	}

	void RunningWEDTests::cantLookAtFiles()										// WED can't tell whether a file is there: it takes it for there, and doesn't look for a free name for ever
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		int count = 0;
		gFileStepHook = [&](const char * what, const char *) { return strcmp(what, "look") ? 0 : (++count, EIO); };
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(main.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QVERIFY(ReadAll(bak.toStdString()) == before && ReadAll(main.toStdString()) != before && NewFiles(folder).isEmpty());
		}
		QVERIFY(count > 0 && count < 50);
		const QByteArray older = ReadAll(bak.toStdString());
		QVERIFY(Write(folder + "/" + kOldFile, "mine") && Write(folder + "/" + kNewFile, "mine"));		// names that are taken
		Change(doc);
		QVERIFY(doc.d->Save());
		QVERIFY(ReadAll((folder + "/" + kOldFile).toStdString()) == "mine" && ReadAll((folder + "/" + kNewFile).toStdString()) == "mine");
		QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(bak.toStdString()) == older);
		QCOMPARE(sAlerts.size(), 1);							// no new backup
	}

	void RunningWEDTests::diskCantSync_data()
	{
		QTest::addColumn<int>("error");
		QTest::addColumn<bool>("saves");
#if IBM
		for (int e : { 1, 50, 120 })	QTest::addRow("can't: %d", e) << e << true;
		for (int e : { 112, 1117 })		QTest::addRow("lost: %d", e) << e << false;
#else
		for (int e : { EINVAL, ENOSYS, ENOTSUP })	QTest::addRow("can't: %d", e) << e << true;
		for (int e : { EIO, ENOSPC })				QTest::addRow("lost: %d", e) << e << false;
#endif
	}
	void RunningWEDTests::diskCantSync()											// that is no reason not to save, but a real error is
	{
		QFETCH(int, error);
		QFETCH(bool, saves);
		Doc doc;
		SAVE_TWICE(doc);
		const auto before = Files(Folder(doc));
		Change(doc);
		gFileStepHook = [&](const char * what, const char *) { return strcmp(what, "sync") ? 0 : error; };
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QCOMPARE(saved, saves);
		QCOMPARE(sAlerts.size(), int(!saves));
		if (!saves) QVERIFY2(Files(Folder(doc)) == before && sAlerts[0].contains(QString::number(error)), qPrintable(sAlerts[0]));
	}

	void RunningWEDTests::longPath_data()
	{
		QTest::addColumn<int>("length");
		for (int n : { 239, 241, 242, 245 }) QTest::addRow("%d", n) << n;		// earth.wed.bak.xml fits up to 241, earth.wed.xml up to 245
	}
	void RunningWEDTests::longPath()												// of the package. WED can save wherever earth.wed.xml itself fits.
	{
#if !IBM
		QSKIP("only Windows has such a short limit");
#else
		QFETCH(int, length);
		Doc doc;
		doc.name = NewPackage();
		const int rest = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "earth.wed.xml"))).path().size() - int(doc.name.size());
		if (length - rest < 1 || length - rest > 200) QSKIP("the folder of the tests is too long or too short");
		const string name(length - rest, 'x');
		int package = -1;
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string one;
			gPackageMgr->GetNthPackageName(n, one);
			if (one == doc.name) package = n;
		}
		QVERIFY(package >= 0 && gPackageMgr->RenameCustomPackage(package, name));
		doc.name = name;
		Open(doc);
		QVERIFY(doc.d);
		FILL(doc);
		QVERIFY(doc.d->Save());
		QByteArray before;
		for (int n = 0; n < 3; ++n)
		{
			before = ReadAll(doc.File());
			Change(doc);
			QVERIFY2(doc.d->Save(), qPrintable(sAlerts.join('|')));
			QVERIFY(ReadAll(doc.File()) != before && IsComplete(ReadAll(doc.File())) && NewFiles(Folder(doc)).isEmpty());
			if (length <= 241) QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before);
		}
		QCOMPARE(sAlerts.size(), int(length > 241));				// no backup is possible there, and never was
		QVERIFY(sQuestions.isEmpty());
		{														// the first name for the new file is taken
			QVERIFY(Write(Folder(doc) + "/" + kNewFile, "mine"));
			sAnswers = { 1 };
			Change(doc);
			QVERIFY2(doc.d->Save(), qPrintable(sAlerts.join('|')));
			QCOMPARE(sQuestions.size(), int(length == 245));
			QVERIFY(ReadAll((Folder(doc) + "/" + kNewFile).toStdString()) == "mine");
		}
#endif
	}

	void RunningWEDTests::noRightToReplace_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "Cancel", "write over", "damaged file", "missing file" }) QTest::newRow(how) << how;
	}
	void RunningWEDTests::noRightToReplace()									// WED may make files and write over earth.wed.xml, but not delete, move or replace it
	{
		QFETCH(QString, how);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		if (how == "damaged file")
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
			sQuestions.clear();
		}
		if (how == "missing file") QVERIFY(QFile::remove(main));
		const auto before = Files(folder);
		{
			NoReplacing protect(folder, how == "missing file");
			if (how != "missing file" && !protect.Works()) QSKIP("This user can replace protected files");
			sConfirmAnswer = how != "Cancel";
			for (int n = 1; n <= 3; ++n)
			{
				if (n == 2 && !protect.Works()) QSKIP("This user can replace protected files");		// a missing file is there now
				Change(doc);
				const QByteArray old = QFile::exists(main) ? ReadAll(main.toStdString()) : QByteArray();
				const bool saved = doc.d->Save();
				QCOMPARE(saved, how == "write over" || how == "missing file");
				QCOMPARE(doc.d->IsDirty(), !saved);
				QCOMPARE(sQuestions.size(), how == "damaged file" ? 0 : how == "missing file" ? n - 1 : n);
				if (!sQuestions.isEmpty()) QVERIFY2(sQuestions.back().contains("earth.wed.xml") && sQuestions.back().contains("without a backup") && !sQuestions.back().contains("other programs"), qPrintable(sQuestions.back()));
				QCOMPARE(sAlerts.size(), how == "damaged file" ? n : 0);
				if (saved)	QVERIFY(IsComplete(ReadAll(main.toStdString())) && ReadAll(main.toStdString()) != old);
				else		QVERIFY(Files(folder) == before);
				QVERIFY(Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
				if (how != "missing file") QVERIFY2(NewFiles(folder).isEmpty(), qPrintable(NewFiles(folder).join(' ')));
				else QVERIFY(NewFiles(folder).size() <= 1);		// WED may not delete what it has made
			}
		}
		const QByteArray last = ReadAll(main.toStdString());
		sConfirmAnswer = 0;
		sQuestions.clear();
		Change(doc);
		QVERIFY(doc.d->Save() && sQuestions.isEmpty());				// with all rights again
		QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == (how == "damaged file" ? before.at("earth.wed.bak.xml") : last));
	}

	void RunningWEDTests::fileIsLink_data()
	{
		QTest::addColumn<bool>("to_nothing");
		QTest::newRow("to a file") << false;
		QTest::newRow("to nothing") << true;
	}
	void RunningWEDTests::fileIsLink()											// what it points to stays as it is, and the backup is a real file
	{
		QFETCH(bool, to_nothing);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", target = folder + "/mine.xml";
		QVERIFY(QFile::rename(main, target));
		std::error_code err;
		std::filesystem::create_symlink(target.toStdU16String(), main.toStdU16String(), err);
		if (err) QSKIP("This user can't make links");			// on Windows most can't
		const QByteArray before = ReadAll(target.toStdString()), older = ReadAll(Backup(doc.File()).toStdString());
		if (to_nothing) QVERIFY(QFile::remove(target));
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QVERIFY(!QFileInfo(main).isSymLink() && IsComplete(ReadAll(doc.File())) && NewFiles(folder).isEmpty());
		const QFileInfo bak(Backup(doc.File()));
		QVERIFY(!bak.isSymLink() && ReadAll(bak.filePath().toStdString()) == (to_nothing ? older : before));
		QCOMPARE(QFileInfo(folder + "/earth.wed.damaged.xml").isSymLink(), to_nothing);
		if (!to_nothing) QVERIFY(ReadAll(target.toStdString()) == before);
	}

	void RunningWEDTests::otherUpperAndLowerCase()								// a file Earth.wed.xml, which WED also finds on Linux
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), other = folder + "/Earth.wed.xml";
		if (QFile::exists(other)) QSKIP("the same name on this disk");
		QVERIFY(QFile::rename(folder + "/earth.wed.xml", other));
		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray before = ReadAll(other.toStdString());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			const auto now = Files(folder);
			QCOMPARE(int(now.size()), 2);
			QVERIFY(now.count("Earth.wed.xml") && now.at("Earth.wed.xml") != before && now.at("earth.wed.bak.xml") == before);
		}
		CutFile(other.toStdString());							// a damaged one must not become the backup, even if the backup has gone
		const QByteArray bad = ReadAll(other.toStdString());
		doc.d->SetDirty();
		sAnswers = { 1, 1 };
		doc.d->Revert();
		QVERIFY(QFile::remove(folder + "/earth.wed.bak.xml"));
		Change(doc);
		QVERIFY(doc.d->Save());
		const auto now = Files(folder);
		QVERIFY(now.count("earth.wed.damaged.xml") && now.at("earth.wed.damaged.xml") == bad && !now.count("earth.wed.bak.xml"));
	}

	void RunningWEDTests::newFileIsReplaced()									// by another program, while WED writes it: that one must not become earth.wed.xml
	{
#if IBM
		QSKIP("an open file can't be replaced on Windows");
#else
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		const auto before = Files(folder);
		Change(doc);
		gFileStepHook = [&](const char * what, const char *) -> int
		{
			const QString name = folder + "/" + kNewFile;
			if (!strcmp(what, "sync") && QFile::remove(name)) Write(name, "<doc");
			return 0;
		};
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(!saved && doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(Files(folder).at("earth.wed.xml") == before.at("earth.wed.xml") && Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
		QVERIFY(doc.d->Save());
#endif
	}

	void RunningWEDTests::permissionsAreKept_data()
	{
		QTest::addColumn<int>("mode");
		if (IBM) QTest::newRow("access list") << 0;
		else for (int mode : { 0600, 0640, 0444, 0666 }) QTest::addRow("%o", mode) << mode;
	}
	void RunningWEDTests::permissionsAreKept()									// of earth.wed.xml, over several saves
	{
		QFETCH(int, mode);
		Doc doc;
		SAVE_TWICE(doc);
		const QString main = QString::fromStdString(doc.File());
#if IBM
		const QString path = QDir::toNativeSeparators(main);
		QString said, plain;
		QVERIFY(RunIcacls({ path }, &plain));
		QVERIFY(RunIcacls({ path, "/grant", "*S-1-1-0:(RX)" }) && RunIcacls({ path }, &said) && said != plain);
#else
		QCOMPARE(chmod(doc.File().c_str(), mode), 0);
#endif
		for (int n = 0; n < 3; ++n)
		{
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
#if IBM
			QString now;
			QVERIFY(RunIcacls({ path }, &now));
			QCOMPARE(now, said);
#else
			struct stat s;
			QCOMPARE(stat(doc.File().c_str(), &s), 0);
			QCOMPARE(int(s.st_mode & 0777), mode);
#endif
		}
	}

	void RunningWEDTests::accessListIsKept()									// of earth.wed.xml, over several saves, with a note of another program. On Linux it isn't, but nobody may get more rights.
	{
#if IBM
		QSKIP("see permissionsAreKept");
#else
		Doc doc;
		SAVE_TWICE(doc);
	#if LIN
		// The folder gives new files a list: this user, rwx. The file has none, and gets none.
		const uint32_t nobody = 0xFFFFFFFF, folder_list[] = { 2, 1 | 7 << 16, nobody, 2 | 7 << 16, getuid(), 4 | 5 << 16, nobody, 0x10 | 7 << 16, nobody, 0x20, nobody };
		const string folder = QFileInfo(QString::fromStdString(doc.File())).path().toStdString();
		if (setxattr(folder.c_str(), "system.posix_acl_default", folder_list, sizeof(folder_list), 0) != 0) QSKIP("no access lists on this disk");
		QCOMPARE(chmod(doc.File().c_str(), 0640), 0);
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QVERIFY(getxattr(doc.File().c_str(), "system.posix_acl_access", nullptr, 0) <= 0);
		struct stat s;
		QCOMPARE(stat(doc.File().c_str(), &s), 0);
		QCOMPARE(int(s.st_mode & 0777), 0640);
		QCOMPARE(removexattr(folder.c_str(), "system.posix_acl_default"), 0);

		// Version 2, then kind, rights and number of each: owner rw, this user once more rw, group r, at most rw, all others none.
		// Another user's number isn't known inside bwrap (SOFTWARE of headless.sh), and is refused there.
		const uint32_t none = 0xFFFFFFFF, list[] = { 2, 1 | 6 << 16, none, 2 | 6 << 16, getuid(), 4 | 4 << 16, none, 0x10 | 6 << 16, none, 0x20, none };
		if (setxattr(doc.File().c_str(), "system.posix_acl_access", list, sizeof(list), 0) != 0) QSKIP("no access lists on this disk");
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QCOMPARE(stat(doc.File().c_str(), &s), 0);
		QCOMPARE(int(s.st_mode & 0777), 0600);					// the list is gone. In the mode it had, the group could write.
	#else
		auto run = [&](const char * program, QStringList args)
		{
			QProcess p;
			p.start(program, args << QString::fromStdString(doc.File()));
			return p.waitForFinished(10000) && p.exitCode() == 0 ? p.readAllStandardOutput() : QByteArray();
		};
		run("/bin/chmod", { "+a", "everyone allow execute" });
		run("/usr/bin/xattr", { "-w", "org.example.note", "hello" });
		auto look = [&]
		{
			const QByteArray acl = run("/bin/ls", { "-le" });
			return acl.contains("everyone allow execute") ? "everyone allow execute " + run("/usr/bin/xattr", { "-p", "org.example.note" }) : QByteArray();
		};
		const QByteArray before = look();
		QVERIFY(!before.isEmpty());
		for (int n = 0; n < 3; ++n)
		{
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QCOMPARE(look(), before);
		}
	#endif
#endif
	}

	void RunningWEDTests::noNewFilesInFolder_data()
	{
		QTest::addColumn<QString>("how");
		for (const char * how : { "Cancel", "write over", "error before", "error at once", "error while writing", "read-only file", "damaged file" }) QTest::newRow(how) << how;
	}
	void RunningWEDTests::noNewFilesInFolder()									// then WED can only write over the file, and only if the user says so
	{
		QFETCH(QString, how);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml";
		if (how == "damaged file")
		{
			CutFile(doc.File());
			doc.d->SetDirty();
			sAnswers = { 1, 1 };
			doc.d->Revert();									// "Open backup"
			sQuestions.clear();
		}
		SaveHook::AddTo(doc.d);
		const auto before = Files(folder);
		Change(doc);
		const string content = doc.Content();
		const bool asks = !how.endsWith(" file"), fails = how.startsWith("error");
		if (how == "read-only file") SetReadOnly(main, true);
		bool saved, dirty = true;
		QByteArray over;
		{
			NoNewFiles protect(folder);
			if (!protect.Works()) QSKIP("This user can write to protected folders");
			sConfirmAnswer = how != "Cancel";
			if (how == "error before")			sWhileWriting = [] { throw std::runtime_error("from a test"); };
			int count = 0;
			if (how == "error at once" || how == "error while writing")
				gFileStepHook = [&](const char * what, const char *) { return !strcmp(what, "write over") && ++count >= (how == "error at once" ? 1 : 3) ? EIO : 0; };
			saved = doc.d->Save();
			sWhileWriting = nullptr;
			gFileStepHook = nullptr;
			dirty = doc.d->IsDirty();
			over = Files(folder).at("earth.wed.xml");
			if (how == "error while writing")
			{
				doc.w->MenuPicked(gui_Undo);					// to what was in the file. That is damaged now.
				QVERIFY(doc.d->IsDirty());
				doc.w->MenuPicked(gui_Redo);
			}
		}
		if (how == "read-only file") SetReadOnly(main, false);
		QCOMPARE(saved, how == "write over");
		QCOMPARE(dirty, !saved);
		QVERIFY(doc.Content() == content);
		QCOMPARE(sQuestions.size(), int(asks));
		if (asks) QVERIFY2(sQuestions[0].contains("earth.wed.xml") && sQuestions[0].contains("without a backup") && sQuestions[0].contains("crash"), qPrintable(sQuestions[0]));
		QCOMPARE(sAlerts.size(), int(fails || !asks));				// Cancel needs none
		if (fails || !asks) QVERIFY2(sAlerts[0].contains("still open"), qPrintable(sAlerts[0]));
		QVERIFY(Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
		if (how == "error while writing")	QVERIFY(over != before.at("earth.wed.xml") && sAlerts[0].contains("damaged"));
		else if (!saved)					QVERIFY(Files(folder) == before);

		doc.d->SetDirty();
		QVERIFY(doc.d->Save());									// the folder can be written to again
		if (saved) QVERIFY(ReadAll(doc.File()) == over);			// byte for byte the same
		const QByteArray backup = Files(folder).at("earth.wed.bak.xml");
		if (how == "error while writing" || how == "damaged file")	QVERIFY(backup == before.at("earth.wed.bak.xml"));
		else if (saved)		QVERIFY(backup == over);
		else				QVERIFY(backup == before.at("earth.wed.xml"));
		QVERIFY(NewFiles(folder).isEmpty());
	}

	// WED dies there: what is in the folder goes into another package, and that is opened, with the backup if WED offers it
	Doc RunningWEDTests::OpenCopy(const map<QString, QByteArray>& files)
	{
		Doc copy;
		copy.name = NewPackage();
		const QString place = QFileInfo(QString::fromStdString(gPackageMgr->ComputePath(copy.name, "earth.wed.xml"))).path();
		for (auto& f : files) if (!Write(place + "/" + f.first, f.second)) return copy;
		sQuestions.clear();
		sAnswers = { 1 };
		Open(copy);
		return copy;
	}

	void RunningWEDTests::deadWhileWritingOver()								// what is left is never taken for a good file, also if both versions have the same length
	{
		Doc doc = NewDoc();
		WED_Thing * world = WED_GetWorld(doc.d);
		vector<int> ids;
		auto name_all = [&](const char * begin)				// more than WED writes in one go
		{
			world->StartCommand("Names");
			for (int n = 0; n < 1500; ++n)
			{
				if (int(ids.size()) == n)
				{
					WED_Group * g = WED_Group::CreateTyped(doc.d->GetArchive());
					g->SetParent(world, n);
					ids.push_back(g->GetID());
				}
				static_cast<WED_Group *>(doc.d->GetArchive()->Fetch(ids[n]))->SetName(begin + to_string(10000 + n));
			}
			world->CommitCommand();
		};
		name_all("First");
		QVERIFY(doc.d->Save());
		const string first = doc.Content();
		name_all("Other");
		QVERIFY(doc.d->Save());
		const string second = doc.Content();
		name_all("Third");
		const string third = doc.Content();
		const QString folder = Folder(doc), main = "earth.wed.xml";
		const auto before = Files(folder);
		vector<map<QString, QByteArray> > seen;
		{
			NoNewFiles protect(folder);
			if (!protect.Works()) QSKIP("This user can write to protected folders");
			sConfirmAnswer = 1;
			gFileStepHook = [&](const char * what, const char *)
			{
				if (!strcmp(what, "write over") || !strcmp(what, "sync")) seen.push_back(Files(folder));
				return 0;
			};
			const bool saved = doc.d->Save();
			gFileStepHook = nullptr;
			sConfirmAnswer = 0;
			QVERIFY(saved);
		}
		const QByteArray now = ReadAll(doc.File());
		QVERIFY(IsComplete(now) && now.size() == before.at(main).size() && now != before.at(main));
		seen.push_back(Files(folder));
		int cut = 0;
		set<QByteArray> opened;
		for (size_t n = 0; n < seen.size(); ++n)
		{
			if (!opened.insert(seen[n].at(main)).second) continue;
			const QByteArray when = "dead at step " + QByteArray::number(int(n));
			const Doc dead = OpenCopy(seen[n]);
			const bool is_old = seen[n].at(main) == before.at(main), is_new = seen[n].at(main) == now;
			QVERIFY2(dead.d && sQuestions.size() == int(!is_old && !is_new), when);
			QVERIFY2(dead.Content() == (is_old ? second : is_new ? third : first), when);
			cut += !is_old && !is_new;
			CloseAll();
		}
		QVERIFY(cut >= 3);
	}

	void RunningWEDTests::copyIsKeptIfWritingOverFails_data()
	{
		QTest::addColumn<bool>("new_files");					// WED can make some in the folder of the scenery
		QTest::newRow("beside the file") << true;
		QTest::newRow("in another folder") << false;
	}
	void RunningWEDTests::copyIsKeptIfWritingOverFails()						// earth.wed.xml is damaged then, and all of the new version is in a file that the alert names
	{
		QFETCH(bool, new_files);
		Doc doc;
		SAVE_TWICE(doc);
		doc.d->Revert();										// the file has fewer decimals
		const QString folder = Folder(doc);
		std::optional<NoNewFiles> no_files;
		std::optional<NoReplacing> no_replacing;
		if (new_files)	no_replacing.emplace(folder, false);
		else			no_files.emplace(folder);
		if (new_files ? !no_replacing->Works() : !no_files->Works()) QSKIP("This user can write to protected folders");
		Change(doc);
		const string content = doc.Content();
		sConfirmAnswer = 1;
		QStringList names;
		for (int n = 0; n < 2; ++n)
		{
			int count = 0;
			const auto others = gFileStepHook;					// of NoReplacing
			gFileStepHook = [&](const char * what, const char * path)
			{
				if (!strcmp(what, "write over") && ++count == 3) return EIO;
				return others ? others(what, path) : 0;
			};
			const bool saved = doc.d->Save();
			gFileStepHook = others;
			QVERIFY(!saved && doc.d->IsDirty());
			QCOMPARE(sAlerts.size(), n + 1);
			const QRegularExpressionMatch name = QRegularExpression("copy is in '([^']*\\.unsaved[^']*)'").match(sAlerts.back());
			QVERIFY2(sAlerts.back().contains("damaged") && name.hasMatch(), qPrintable(sAlerts.back()));
			names << name.captured(1);
			QCOMPARE(QFileInfo(names.back()).absolutePath() == QFileInfo(folder).absoluteFilePath(), new_files);
		}
		QVERIFY(names[0] != names[1]);							// none is replaced
		sConfirmAnswer = 0;
		for (const QString& name : names)
		{
			const QByteArray copy = ReadAll(name.toStdString());
			if (!new_files) QVERIFY(QFile::remove(name));
			QVERIFY(IsComplete(copy));
			const Doc opened = OpenCopy({ { "earth.wed.xml", copy } });
			QVERIFY(opened.d && sQuestions.isEmpty() && opened.Content() == content);
			opened.d->TryClose();
		}
		no_files.reset();
		no_replacing.reset();
		QVERIFY(doc.d->Save() && IsComplete(ReadAll(doc.File())));
		if (new_files) QVERIFY(QFile::exists(names[0]) && QFile::exists(names[1]));
	}

	void RunningWEDTests::backupIsTheSameFile()									// as earth.wed.xml: then writing over it would cost both
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		std::error_code err;
		QVERIFY(QFile::remove(Backup(doc.File())));
		std::filesystem::create_hard_link(QString::fromStdString(doc.File()).toStdU16String(), Backup(doc.File()).toStdU16String(), err);
		if (err) QSKIP("no hard links on this disk");
		const auto before = Files(folder);
		Change(doc);
		{
			NoNewFiles protect(folder);
			if (!protect.Works()) QSKIP("This user can write to protected folders");
			sConfirmAnswer = 1;
			QVERIFY(!doc.d->Save());
			sConfirmAnswer = 0;
		}
		QVERIFY(Files(folder) == before && sQuestions.isEmpty() && doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(doc.d->Save() && ReadAll(Backup(doc.File()).toStdString()) == before.at("earth.wed.xml"));
	}

	void RunningWEDTests::errorIsTold()											// and other programs aren't blamed for all
	{
		Doc doc;
		SAVE_TWICE(doc);
		const auto before = Files(Folder(doc));
		const int error = IBM ? 1117 : EIO;
		Change(doc);
		gFileStepHook = [&](const char * what, const char * path) { return strcmp(what, "replace") || !QString(path).endsWith("earth.wed.xml") ? 0 : error; };
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(!saved && Files(Folder(doc)) == before);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("still open") && sAlerts[0].contains("(" + QString::number(error) + ")"), qPrintable(sAlerts[0]));
	}

	void RunningWEDTests::folderCantSync()										// the files are good, so that is only logged
	{
		Doc doc;
		SAVE_TWICE(doc);
		Change(doc);
		LogCatcher log;
		gFileStepHook = [](const char * what, const char *) { return strcmp(what, "sync folder") ? 0 : 1117; };
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(saved && sAlerts.isEmpty());
		QVERIFY2(log.Text().contains("error 1117"), "not in the log");
	}

	void RunningWEDTests::filesOfTheUserStay()									// also if the names look like those of a program
	{
		Doc doc;
		SAVE_TWICE(doc);
		const QStringList names { "earth.wed.new", "earth.wed.new2", "earth.wed.old", "earth.wed.old3", "earth.wed.copy", "earth.wed.1", "earth.wed.unsaved.xml", "earth.wed.other.xml" };
		for (const QString& name : names)
		{
			QFile f(Folder(doc) + "/" + name);
			QVERIFY(Write(f.fileName(), "mine") && f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-3), QFileDevice::FileModificationTime));
		}
		for (int n = 0; n < 2; ++n)
		{
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			for (const QString& name : names) QVERIFY2(ReadAll((Folder(doc) + "/" + name).toStdString()) == "mine", qPrintable(name));
		}
	}

	void RunningWEDTests::fileChangedByOthers_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<int>("disk");							// 0: normal, 1: no links, 2: no links and no copies, 3: also no replacing
		for (const char * how : { "another WED", "damaged", "no backup", "read-only" })
			for (int disk = 0; disk < 4; ++disk)
				QTest::addRow("%s, %d", how, disk) << how << disk;
	}
	void RunningWEDTests::fileChangedByOthers()									// since WED opened or saved it: that version stays, whatever it is, and the user hears of it once
	{
		QFETCH(QString, how);
		QFETCH(int, disk);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc), main = folder + "/earth.wed.xml", bak = folder + "/earth.wed.bak.xml";
		double bounds[4] = { -180, -90, 180, 90 };
		WED_Document other(doc.name, bounds);
		auto add_group = [&]
		{
			WED_Thing * world = WED_GetWorld(&other);
			world->StartCommand("Add");
			WED_Group * g = WED_Group::CreateTyped(other.GetArchive());
			g->SetParent(world, 0);
			g->SetName("by the other WED");
			world->CommitCommand();
		};
		add_group();
		if (how == "damaged")	CutFile(doc.File());
		else					QVERIFY(other.Save() && sAlerts.isEmpty());
		if (how == "no backup")	QVERIFY(QFile::remove(bak));
		if (how == "read-only")	SetReadOnly(main, true);
		const auto before = Files(folder);
		const QByteArray theirs = before.at("earth.wed.xml");
		gFileStepHook = [&](const char * what, const char *) -> int
		{
			if (disk && !strcmp(what, "link"))			return 1;
			if (disk > 1 && !strcmp(what, "copy"))		return EIO;
			if (disk > 2 && !strcmp(what, "replace"))	return IBM ? 50 : EEXIST;
			return 0;
		};
		Change(doc);
		const bool saved = doc.d->Save();
		QVERIFY(saved && !doc.d->IsDirty());
		QCOMPARE(sAlerts.size(), disk > 1 && how == "no backup" ? 2 : 1);		// then also: no backup
		QVERIFY2(sAlerts[0].startsWith("Saved.") && sAlerts[0].contains("earth.wed.other.xml"), qPrintable(sAlerts[0]));
		auto now = Files(folder);
		QVERIFY(now.at("earth.wed.other.xml") == theirs && IsComplete(now.at("earth.wed.xml")) && now.at("earth.wed.xml") != theirs);
		if (how != "no backup")	QVERIFY2(now.at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"), "the backup isn't the last version of this WED");
		else if (disk < 2)		QVERIFY(now.at("earth.wed.bak.xml") == theirs);
		QVERIFY(NewFiles(folder).isEmpty());
		gFileStepHook = nullptr;
		sAlerts.clear();
		for (int n = 0; n < 2; ++n)
		{
			const QByteArray last = ReadAll(doc.File());
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			now = Files(folder);
			QCOMPARE(int(now.size()), 3);
			QVERIFY(now.at("earth.wed.other.xml") == theirs && now.at("earth.wed.bak.xml") == last);
		}
		if (how == "read-only") SetReadOnly(main, false);

		Change(doc);											// after the fourth change the content is none of before
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		const QByteArray ours = ReadAll(doc.File());			// and now it's the same for the other WED
		add_group();
		QVERIFY(other.Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(Files(folder).at("earth.wed.other2.xml") == ours && Files(folder).at("earth.wed.other.xml") == theirs);
		sAlerts.clear();
		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();										// so it's known here
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty() && !QFile::exists(folder + "/earth.wed.other3.xml"));
	}

	void RunningWEDTests::onlyContentTellsOfOthers_data()
	{
		QTest::addColumn<bool>("content");
		QTest::addColumn<bool>("opened");						// the last thing WED did with the file was to open it, not to save it
		for (bool opened : { false, true })
		{
			QTest::addRow("another time, %s", opened ? "opened" : "saved") << false << opened;		// a sync program, a network folder with a clock of its own
			QTest::addRow("same size and time, %s", opened ? "opened" : "saved") << true << opened;
		}
	}
	void RunningWEDTests::onlyContentTellsOfOthers()
	{
		QFETCH(bool, content);
		QFETCH(bool, opened);
		Doc doc;
		SAVE_TWICE(doc);
		if (opened)
		{
			CloseAll();
			Open(doc);
			QVERIFY(doc.d);
		}
		const QString main = QString::fromStdString(doc.File()), folder = Folder(doc);
		for (int seconds : { 3600, -7200, 0 })
		{
			const QByteArray was = ReadAll(doc.File()), bak = Files(folder).at("earth.wed.bak.xml");
			QByteArray theirs = was;
			{
				QFile f(main);
				QVERIFY(f.open(QIODevice::ReadWrite));
				const QDateTime time = f.fileTime(QFileDevice::FileModificationTime);
				if (content)
				{
					theirs.replace("name=\"world\"", "name=\"wOrld\"");
					QVERIFY(theirs != was && theirs.size() == was.size() && f.write(theirs) == theirs.size() && f.flush());
				}
				QVERIFY(f.setFileTime(content ? time : time.addSecs(seconds), QFileDevice::FileModificationTime));
			}
			Change(doc);
			QVERIFY(doc.d->Save());
			const auto now = Files(folder);
			QCOMPARE(sAlerts.size(), int(content));
			QCOMPARE(int(now.size()), content ? 3 : 2);
			QVERIFY(now.at("earth.wed.bak.xml") == (content ? bak : was));
			if (!content) continue;
			QVERIFY2(sAlerts[0].startsWith("Saved.") && sAlerts[0].contains("earth.wed.other.xml"), qPrintable(sAlerts[0]));
			QVERIFY(now.at("earth.wed.other.xml") == theirs);
			break;
		}
	}

	void RunningWEDTests::fileThatCantBeReadIsKept_data()
	{
		QTest::addColumn<bool>("links");
		QTest::addColumn<bool>("replace");
		for (int can = 0; can < 4; ++can)
			QTest::addRow("%slinks, %sreplacing", can & 1 ? "" : "no ", can & 2 ? "" : "no ") << bool(can & 1) << bool(can & 2);
	}
	void RunningWEDTests::fileThatCantBeReadIsKept()								// so nobody knows whether it's still ours
	{
		QFETCH(bool, links);
		QFETCH(bool, replace);
		Doc doc;
		SAVE_TWICE(doc);
		const QString folder = Folder(doc);
		const auto before = Files(folder);
		gFileStepHook = [&](const char * what, const char * path) -> int
		{
			if (!strcmp(what, "read") && QByteArray(path).endsWith("earth.wed.xml"))	return EIO;
			if (!links && !strcmp(what, "link"))										return 1;
			if (!replace && !strcmp(what, "replace"))									return IBM ? 50 : EEXIST;
			return 0;
		};
		Change(doc);
		const bool saved = doc.d->Save();
		gFileStepHook = nullptr;
		QVERIFY(saved);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].startsWith("Saved.") && sAlerts[0].contains("earth.wed.other.xml"), qPrintable(sAlerts[0]));
		sAlerts.clear();
		QVERIFY(Files(folder).at("earth.wed.other.xml") == before.at("earth.wed.xml") && Files(folder).at("earth.wed.bak.xml") == before.at("earth.wed.bak.xml"));
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());			// what WED wrote itself is known all the same
		QCOMPARE(int(Files(folder).size()), 3);
	}

	void RunningWEDTests::fileChangedByOthersInFolder_data()
	{
		QTest::addColumn<bool>("over");
		QTest::newRow("Cancel") << false;
		QTest::newRow("write over") << true;
	}
	void RunningWEDTests::fileChangedByOthersInFolder()							// where WED can't keep it: the question says so
	{
		QFETCH(bool, over);
		Doc doc;
		SAVE_TWICE(doc);
		CutFile(doc.File());
		const auto before = Files(Folder(doc));
		Change(doc);
		{
			NoNewFiles protect(Folder(doc));
			if (!protect.Works()) QSKIP("This user can write to protected folders");
			sConfirmAnswer = over;
			QCOMPARE(doc.d->Save(), over);
			sConfirmAnswer = 0;
		}
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY2(sQuestions[0].contains("isn't the one that WED"), qPrintable(sQuestions[0]));
		QVERIFY(over ? IsComplete(ReadAll(doc.File())) : Files(Folder(doc)) == before);
		QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before.at("earth.wed.bak.xml"));
	}

	void RunningWEDTests::leftFileIsNamed_data()
	{
		QTest::addColumn<QString>("left");						// what is there of a save that was stopped
		QTest::addColumn<bool>("main");							// earth.wed.xml is damaged, not missing
		QTest::addColumn<QString>("backup");
		QTest::addColumn<bool>("named");
		QTest::newRow("new") << kNewFile << false << "good" << true;
		QTest::newRow("new, damaged file") << kNewFile << true << "good" << true;
		QTest::newRow("new, no backup") << kNewFile << false << "" << true;
		QTest::newRow("new, damaged backup") << kNewFile << false << "cut" << true;
		QTest::newRow("cut") << "cut" << false << "good" << false;
		QTest::newRow("cut, no backup") << "cut" << false << "" << false;
		QTest::newRow("the same as the backup") << kOldFile << false << "good" << false;
		QTest::newRow("older than the backup") << "older" << false << "good" << false;
		QTest::newRow("copy") << "earth.wed.unsaved.xml" << false << "good" << true;
	}
	void RunningWEDTests::leftFileIsNamed()										// if it's complete and can be newer than the backup, but it's never opened or deleted
	{
		QFETCH(QString, left);
		QFETCH(bool, main);
		QFETCH(QString, backup);
		QFETCH(bool, named);
		Doc doc;
		SAVE_TWICE(doc);
		const string file = doc.File();
		const QString folder = Folder(doc), name = left.startsWith("earth") ? left : QString(kNewFile), path = folder + "/" + name;
		const QByteArray backup_was = ReadAll(Backup(file).toStdString());
		CloseAll();
		doc.d = nullptr;
		doc.w = nullptr;
		if (left == kOldFile)	QVERIFY(Write(path, backup_was));
		else					QVERIFY(QFile::copy(QString::fromStdString(file), path));
		if (left == "cut")		CutFile(path.toStdString());
		if (left == "older")
		{
			QFile f(path);
			QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-3), QFileDevice::FileModificationTime));
		}
		if (main)				CutFile(file);
		else					QVERIFY(QFile::remove(QString::fromStdString(file)));
		if (backup == "")		QVERIFY(QFile::remove(Backup(file)));
		if (backup == "cut")	CutFile(Backup(file).toStdString());
		const auto before = Files(folder);
		sConfirmAnswer = 0;
		Open(doc);												// "Cancel"
		QCOMPARE(sQuestions.size(), int(named || backup != ""));
		QCOMPARE(doc.d == nullptr, named || backup != "");
		if (!sQuestions.isEmpty()) QVERIFY2(sQuestions[0].contains("'" + name + "'") == named, qPrintable(sQuestions[0]));
		QVERIFY(Files(folder) == before && sAlerts.isEmpty());
		if (!named) return;
		if (main) QVERIFY(QFile::remove(QString::fromStdString(file)));		// as the question says
		QVERIFY(QFile::rename(path, QString::fromStdString(file)));
		sQuestions.clear();
		Open(doc);
		QVERIFY(doc.d && sQuestions.isEmpty());
	}

	void RunningWEDTests::leftFileIsNamedWithoutQuestion()						// a damaged file without a backup: there is nothing to choose, so no "Cancel"
	{
		Doc doc;
		SAVE_TWICE(doc);
		const string file = doc.File();
		const QString folder = Folder(doc);
		CloseAll();
		doc.d = nullptr;
		doc.w = nullptr;
		QVERIFY(QFile::copy(QString::fromStdString(file), folder + "/" + kNewFile) && QFile::remove(Backup(file)));
		CutFile(file);
		const auto before = Files(folder);
		Open(doc);
		QVERIFY(!doc.d && sQuestions.isEmpty() && Files(folder) == before);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains(QString("'") + kNewFile + "'") && sAlerts[0].contains("To use it, put it in the place of earth.wed.xml yourself.") &&
			!sAlerts[0].contains("Cancel"), qPrintable(sAlerts[0]));
		sAlerts.clear();
	}

	void RunningWEDTests::namedFileStays_data()
	{
		QTest::addColumn<bool>("main");							// earth.wed.xml is damaged, not missing
		QTest::addColumn<bool>("backup");
		QTest::newRow("missing file") << false << true;
		QTest::newRow("damaged file") << true << true;
		QTest::newRow("no backup") << false << false;
	}
	void RunningWEDTests::namedFileStays()										// if the user goes on without it, however old it is, and also when the package is opened later
	{
		QFETCH(bool, main);
		QFETCH(bool, backup);
		Doc doc;
		SAVE_TWICE(doc);
		const string file = doc.File();
		const QString folder = Folder(doc), left = folder + "/" + kNewFile, cut = left + "2";
		CloseAll();
		doc.d = nullptr;
		doc.w = nullptr;
		QVERIFY(QFile::copy(QString::fromStdString(file), left) && QFile::copy(QString::fromStdString(file), cut));
		const QByteArray content = ReadAll(file);
		CutFile(cut.toStdString());
		if (main)		CutFile(file);
		else			QVERIFY(QFile::remove(QString::fromStdString(file)));
		if (!backup)	QVERIFY(QFile::remove(Backup(file)));
		auto set_age = [](const QString& path, int days)
		{
			QFile f(path);
			return f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime);
		};
		QVERIFY(set_age(left, 3) && set_age(cut, 3) && (!backup || set_age(Backup(file), 4)));
		sAnswers = { 1 };
		Open(doc);												// "Open backup" or "Start empty"
		QVERIFY(doc.d);
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY2(sQuestions[0].contains(QString("'") + kNewFile + "'") && sQuestions[0].contains("it stays there"), qPrintable(sQuestions[0]));
		for (int n = 0; n < 3; ++n)
		{
			if (n == 2)
			{
				CloseAll();
				Open(doc);
				QVERIFY(doc.d);
			}
			doc.d->SetDirty();
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
			QVERIFY2(QFile::exists(left) && ReadAll(left.toStdString()) == content, qPrintable(QString("gone after save %1").arg(n + 1)));
			QVERIFY(!QFile::exists(cut));						// so there was a cleaning
		}
		QCOMPARE(sQuestions.size(), 1);
	}

	void RunningWEDTests::fileAppearsInNewPackage_data()
	{
		QTest::addColumn<bool>("damaged");
		QTest::newRow("another WED") << false;
		QTest::newRow("damaged") << true;
	}
	void RunningWEDTests::fileAppearsInNewPackage()								// two WEDs begin the same package: the one that saves last keeps the work of the other
	{
		QFETCH(bool, damaged);
		Doc doc = NewDoc();
		double bounds[4] = { -180, -90, 180, 90 };
		WED_Document other(doc.name, bounds);
		QVERIFY(other.Save() && sAlerts.isEmpty());
		if (damaged) CutFile(doc.File());
		const QString folder = Folder(doc);
		const QByteArray theirs = ReadAll(doc.File());
		FILL(doc);
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].startsWith("Saved.") && sAlerts[0].contains("earth.wed.other.xml"), qPrintable(sAlerts[0]));
		sAlerts.clear();
		for (int n = 0; n < 2; ++n)
		{
			QVERIFY(IsComplete(ReadAll(doc.File())) && ReadAll(doc.File()) != theirs);
			QVERIFY(Files(folder).at("earth.wed.other.xml") == theirs);
			Change(doc);
			QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		}
		QCOMPARE(int(Files(folder).size()), 3);
	}

	void RunningWEDTests::crashFileIsComplete()									// it replaces an older one only if it's complete, and shows nothing: a command is open then
	{
		Doc doc;
		SAVE_TWICE(doc);
		SaveHook::AddTo(doc.d);
		const QString folder = Folder(doc), name = folder + "/earth.wed.crash.xml";
		const auto before = Files(folder);
		WED_GetWorld(doc.d)->StartCommand("Open");
		doc.d->Panic();
		const QByteArray first = ReadAll(name.toStdString());
		QVERIFY(IsComplete(first));
		bool threw = false;
		sWhileWriting = [] { throw std::runtime_error("from a test"); };
		try { doc.d->Panic(); } catch (...) { threw = true; }
		sWhileWriting = nullptr;
		WED_GetWorld(doc.d)->AbortCommand();
		QVERIFY(!threw && ReadAll(name.toStdString()) == first);
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty() && NewFiles(folder).isEmpty());
		doc.d->Panic();
		QVERIFY(IsComplete(ReadAll(name.toStdString())));
		QVERIFY(Files(folder).at("earth.wed.xml") == before.at("earth.wed.xml"));

		// If it can't be replaced, the new one gets a name that no later save deletes
		const QByteArray old = ReadAll(name.toStdString());
		Change(doc);
		gFileStepHook = [](const char * what, const char *) { return strcmp(what, "replace") ? 0 : IBM ? 5 : EACCES; };
		doc.d->Panic();
		gFileStepHook = nullptr;
		const QByteArray second = ReadAll((folder + "/earth.wed.crash2.xml").toStdString());
		QVERIFY(IsComplete(second) && second != old && ReadAll(name.toStdString()) == old && NewFiles(folder).isEmpty());
	}

	void RunningWEDTests::savingWithForeignName()								// of the package
	{
		Doc doc;
		doc.name = NewPackage();
		const string name = "Fl\xC3\xBCgplatz \xE6\x9D\xB1\xE4\xBA\xAC";
		int package = -1;
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string one;
			gPackageMgr->GetNthPackageName(n, one);
			if (one == doc.name) package = n;
		}
		QVERIFY(package >= 0 && gPackageMgr->RenameCustomPackage(package, name));
		doc.name = name;
		Open(doc);
		QVERIFY(doc.d);
		FILL(doc);
		QVERIFY(doc.d->Save());
		SetReadOnly(QString::fromStdString(doc.File()), true);
		const QByteArray before = ReadAll(doc.File());
		Change(doc);
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		QVERIFY(ReadAll(Backup(doc.File()).toStdString()) == before && Files(Folder(doc)).size() == 2);
		SetReadOnly(QString::fromStdString(doc.File()), false);
	}

	void RunningWEDTests::unknownChoiceIsLeftOut()								// a value of a newer WED. No name of ours can be written for it, and -1 made Save crash.
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		const QByteArray good = ReadAll(doc.File());
		const string name = doc.File();
		auto put = [&](const QByteArray& xml)
		{
			QFile f(QString::fromStdString(name));
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size());
		};
		auto surface_of = [](const WED_Taxiway * t)
		{
			PropertyVal_t val;
			t->GetNthProperty(t->FindProperty("Surface"), val);
			return val.int_val;
		};
		const QRegularExpression surface(" surface=\"[^\"]*\"");
		QString newer = QString::fromUtf8(good);
		QCOMPARE(newer.count(surface), 1);
		const QString without = QString(newer).remove(surface);
		put(newer.replace(surface, " surface=\"Moon dust\"").toUtf8());
		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		WED_Taxiway * taxi = dynamic_cast<WED_Taxiway *>(doc.Find("Taxi"));
		QVERIFY(taxi && sAlerts.isEmpty());
		QCOMPARE(surface_of(taxi), -1);
		QVERIFY(QByteArray::fromStdString(doc.Content()).contains("\"taxiway.surface\" : null"));		// for an agent. That ended WED.
		doc.Select("Taxi");										// so its properties are shown
		WaitForFrame(doc);

		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("'Taxi': Surface"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		auto lines = [](const QString& xml)						// of the objects without what changes with the selection. Their order isn't fixed.
		{
			QStringList all = xml.split('\n').filter(QRegularExpression("taxiway|runway|facade|point|hierarchy|marking"));
			all.sort();
			return all;
		};
		QCOMPARE(lines(QString::fromUtf8(ReadAll(name))), lines(without));
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);							// the user knows

		// A member of a set, which only an import could bring in
		WED_AirportNode * node = dynamic_cast<WED_AirportNode *>(doc.Find("Taxi")->GetNthChild(0)->GetNthChild(0));
		QVERIFY(node);
		node->StartCommand("Lines");
		node->SetAttributes({ -1, line_SolidYellow });
		node->CommitCommand();
		QVERIFY(QRegularExpression("null,\\s*\"Solid Yellow\"").match(QString::fromStdString(doc.Content())).hasMatch());
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("Attributes") && sAlerts[1].contains("'Taxi': Surface"), qPrintable(sAlerts[1]));
		QVERIFY(!ReadAll(name).contains("<marking/>"));

		doc.d->SetDirty();
		sAnswers = { 1 };
		doc.d->Revert();
		taxi = dynamic_cast<WED_Taxiway *>(doc.Find("Taxi"));
		QVERIFY(taxi && ENUM_Domain(surface_of(taxi)) == Surface_Type);
		node = dynamic_cast<WED_AirportNode *>(taxi->GetNthChild(0)->GetNthChild(0));
		set<int> lines_now;
		node->GetAttributes(lines_now);
		QVERIFY(lines_now == set<int>{ line_SolidYellow });
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 2);
	}

	void RunningWEDTests::unknownMembersAreTold()								// of a set in a file of a newer WED. They went without a word.
	{
		Doc doc = NewDoc();
		const string error = AddTo(WED_GetWorld(doc.d), R"([
			{"class": "WED_ExclusionZone", "props": {"hierarchy.name": "Zone", "excluzions.exclusion": ["Objects", "Facades"]}, "children": [
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.0, "point.longitude": -71.0}},
				{"class": "WED_SimpleBoundaryNode", "props": {"point.latitude": 42.01, "point.longitude": -70.99}}]},
			{"class": "WED_RampPosition", "props": {"hierarchy.name": "Ramp", "ramp_start.traffic": ["Props"], "point.latitude": 42.005, "point.longitude": -71.0}}])");
		QVERIFY2(error.empty(), error.c_str());
		QVERIFY(doc.d->Save() && sAlerts.isEmpty());
		const QByteArray good = ReadAll(doc.File());
		QByteArray newer = good;
		QVERIFY(newer.count("value=\"Facades\"") == 1 && newer.count(" traffic=\"8\"") == 1);
		newer.replace("value=\"Facades\"", "value=\"Newer kind\"").replace(" traffic=\"8\"", " traffic=\"72\"");
		auto put = [&](const QByteArray& xml)
		{
			QFile f(QString::fromStdString(doc.File()));
			return f.open(QIODevice::WriteOnly) && f.write(xml) == xml.size();
		};
		auto reopen = [&] { CloseAll(); Open(doc); };
		QVERIFY(put(newer));
		reopen();
		QVERIFY(doc.d && !doc.d->IsDirty() && sAlerts.isEmpty());
		QCOMPARE(ReadAll(doc.File()), newer);							// opening alone loses nothing
		QVERIFY(doc.d->Save() && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);									// once
		QVERIFY2(sAlerts[0].contains("'Zone': Exclusions\n") && sAlerts[0].contains("'Ramp': Equipment Type\n"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		const QByteArray saved = ReadAll(doc.File());
		QVERIFY(saved.contains("value=\"Objects\"") && !saved.contains("Newer kind") && saved.contains(" traffic=\"8\""));
		reopen();
		QVERIFY(doc.d && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);

		// Not told: what is gone with its object, and what a file had that wasn't taken
		QVERIFY(put(newer));
		reopen();
		QVERIFY(doc.d);
		for (const char * name : { "Zone", "Ramp" })
		{
			WED_Thing * t = doc.Find(name);
			QVERIFY(t);
			t->StartCommand("Delete");
			while (t->CountChildren()) { WED_Thing * c = t->GetNthChild(0); c->SetParent(NULL, 0); c->Delete(); }
			t->SetParent(NULL, 0);
			t->Delete();										// it is gone with that
			WED_GetWorld(doc.d)->CommitCommand();
		}
		QVERIFY(doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(put(good));
		reopen();
		QVERIFY(put(newer.left(newer.size() - 10)));					// a member is read before the error comes
		doc.d->SetDirty();
		sAnswers = { 1, 0 };											// "Revert", and not the backup
		try { doc.d->Revert(); } catch (...) { }
		const int alerts = sAlerts.size();
		QVERIFY(doc.d->Save());
		QVERIFY2(sAlerts.mid(alerts).filter("Zone").isEmpty(), qPrintable(sAlerts.join("\n")));
	}
	void RunningWEDTests::wholeNumbersInTheFile_data()
	{
		QTest::addColumn<int>("number");
		for (int n : { 0, 1, -1, 9, 10, 99, -100, 81920, 1073741819, 1073741829, 1999999999, 2147483639, INT_MAX, -INT_MAX, INT_MIN }) QTest::addRow("%d", n) << n;		// INT_MIN never ended
	}
	void RunningWEDTests::wholeNumbersInTheFile()
	{
		QFETCH(int, number);
		QCOMPARE(Attributes([&](WED_XMLElement& e) { e.add_attr_int("n", number); }), QString("<x n=\"%1\"/>").arg(number));
	}

	// What WED wrote before 2026-12-28, for less than 81920
	string	RunningWEDTests::OldDecimals(double value, int dec)
	{
		if (value == 0.0) return "0.0";
		string whole, part;
		const bool negative = value < 0;
		if (negative) value = -value;
		double add(0.5);
		for (int i = 0; i < dec; ++i) add *= 0.1;
		value += dec == 9 ? 0.0000000005 : add;
		int ivalue = value;
		value -= ivalue;
		whole = std::to_string(ivalue);
		while (dec--)
		{
			value *= 10.0;
			const int digit = value;
			value -= digit;
			part += '0' + digit;
		}
		return (negative ? "-" : "") + whole + (part.empty() ? "" : "." + part);
	}
	void RunningWEDTests::decimalsAreAsBefore()									// byte for byte
	{
		vector<double> values = { 0.0, 1e-12, -1e-12, 0.05, 0.5, 0.999999, 9.9999999999, 81919.0, 81919.4, 81919.499999, -81919.4 };
		for (int n = 0; n < 82000; ++n) values.push_back(n * 0.99899 * (n & 1 ? 1 : -1));
		for (int n = 0; n < 40000; ++n) values.push_back((n - 20000) * 0.0090000123);		// degrees
		QStringList wrong;
		QString expect = "<x";
		const QString found = Attributes([&](WED_XMLElement& e)
		{
			for (int dec = 0; dec < 10; ++dec)
				for (double v : values)
				{
					e.add_attr_double("n", v, dec);
					expect += " n=\"" + QString::fromStdString(OldDecimals(v, dec)) + "\"";
				}
		});
		const QStringList a = found.split(' '), b = (expect + "/>").split(' ');
		QCOMPARE(a.size(), b.size());
		for (int n = 0; n < a.size(); ++n) if (a[n] != b[n]) wrong << a[n] + " " + b[n];
		QVERIFY2(wrong.isEmpty(), qPrintable(wrong.mid(0, 5).join(", ")));
	}
	void RunningWEDTests::largeDecimals_data()
	{
		QTest::addColumn<double>("number");
		QTest::addColumn<int>("decimals");
		QTest::addColumn<QString>("text");						// empty: any that reads back as the same
		QTest::newRow("last of the old way") << 81919.75 << 2 << "81919.75";
		QTest::newRow("rounded up") << 81919.9999 << 2 << "81920.00";
		QTest::newRow("first of the new way") << 81920.0 << 9 << "81920.000000000";
		QTest::newRow("no decimals") << -100000.4 << 0 << "-100000";
		QTest::newRow("100000") << 100000.0 << 3 << "100000.000";
		QTest::newRow("5000000") << 5000000.0 << 2 << "5000000.00";
		QTest::newRow("more than an int holds") << -4294967297.25 << 2 << "-4294967297.25";
		QTest::newRow("1e300") << 1e300 << 9 << "";
		QTest::newRow("-1e300") << -1e300 << 2 << "";
	}
	void RunningWEDTests::largeDecimals()
	{
		QFETCH(double, number);
		QFETCH(int, decimals);
		QFETCH(QString, text);
		const QString found = Attributes([&](WED_XMLElement& e) { e.add_attr_double("n", number, decimals); }).section('"', 1, 1);
		if (!text.isEmpty()) QCOMPARE(found, text);
		QVERIFY(QRegularExpression("^-?[0-9]+(\\.[0-9]+)?$").match(found).hasMatch());
		QVERIFY2(fabs(found.toDouble() / number - 1) < 1e-4, qPrintable(found));
	}

	void RunningWEDTests::oddNumbersAreSaved()									// 100000 became 18080, 5000000 something that no XML reader takes
	{
		Doc doc = NewDoc();
		QVERIFY(ImportLines(doc, "OBJECT_MSL 0 -70.9 41.1 5 90"));
		vector<WED_ObjPlacement *> objects;
		CollectRecursive(WED_GetWorld(doc.d), back_inserter(objects));
		QCOMPARE(int(objects.size()), 2);
		auto set = [&](double msl, double heading)
		{
			objects[0]->StartOperation("Numbers");
			objects[0]->SetName("Odd");
			objects[0]->SetCustomMSL(msl, false);
			objects[0]->SetHeading(heading);
			objects[0]->CommitOperation();
		};
		for (double msl : { 100000.0, -5000000.0, 1e300 })
		{
			set(msl, 90);
			QVERIFY(doc.d->Save() && doc.d->Save());
			QVERIFY(sAlerts.isEmpty());
			CloseAll();
			Open(doc);
			QVERIFY(doc.d && sAlerts.isEmpty());
			objects = { dynamic_cast<WED_ObjPlacement *>(doc.Find("Odd")) };
			QVERIFY(objects[0]);
			QVERIFY2(fabs(objects[0]->GetCustomMSL() / msl - 1) < 1e-9, qPrintable(QString::number(objects[0]->GetCustomMSL())));
		}
		// No text can stand for these. They are left out, and the user hears of it once.
		set(std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity());
		QVERIFY(doc.d->Save() && doc.d->Save());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("'Odd': Elevation") && sAlerts[0].contains("'Odd': heading"), qPrintable(sAlerts[0]));
		QVERIFY(sAlertsInCommand.isEmpty());
		CloseAll();
		Open(doc);
		QVERIFY(doc.d);
		QCOMPARE(sAlerts.size(), 1);
		objects = { dynamic_cast<WED_ObjPlacement *>(doc.Find("Odd")) };
		QVERIFY(objects[0]);
		QCOMPARE(objects[0]->WED_GISPoint_Heading::GetHeading(), 0.0);
		QCOMPARE(objects[0]->GetCustomMSL(), 0.0);
	}

	void RunningWEDTests::openingWhileTheDiskIsAway()							// that isn't a new package: WED would write an empty one over it
	{
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string content = doc.Content();
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		CloseAll();
		Doc again;
		again.name = doc.name;
		QVERIFY(QDir().rename(folder, folder + " away"));
		Open(again);
		QVERIFY(QDir().rename(folder + " away", folder));
		QVERIFY(!again.d);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sQuestions.isEmpty());
		Open(again);
		QVERIFY(again.d && again.Content() == content);
	}

	void RunningWEDTests::missingFile_data()
	{
		QTest::addColumn<QString>("backup");
		QTest::addColumn<bool>("revert");						// or open the package
		QTest::addColumn<int>("answer");						// 1: "Open backup", 2: "Start empty"
		QTest::newRow("Open, Cancel") << "good" << false << 0;
		QTest::newRow("Open, Open backup") << "good" << false << 1;
		QTest::newRow("Open, Start empty") << "good" << false << 2;
		QTest::newRow("Open, damaged backup, Cancel") << "cut" << false << 0;
		QTest::newRow("Open, damaged backup, Start empty") << "cut" << false << 2;
		QTest::newRow("Open, no backup") << "" << false << 0;
		QTest::newRow("Open, file can't be read") << "unreadable" << false << 0;
		QTest::newRow("Revert, Cancel") << "good" << true << 0;
		QTest::newRow("Revert, Open backup") << "good" << true << 1;
		QTest::newRow("Revert, damaged backup") << "cut" << true << 0;
	}
	void RunningWEDTests::missingFile()											// only without a backup it's a new package
	{
		QFETCH(QString, backup);
		QFETCH(bool, revert);
		QFETCH(int, answer);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();										// the file has fewer decimals
		const string content = doc.Content(), file = doc.File();
		const QString name = QString::fromStdString(file);
		const bool good = backup == "good", cut = backup == "cut", unreadable = backup == "unreadable";
		if (unreadable)
		{
			QVERIFY(QFile::setPermissions(name, QFile::WriteOwner));
			if (QFile(name).open(QIODevice::ReadOnly)) QSKIP("This user can read every file");
		}
		else if (backup.isEmpty())	QVERIFY(QFile::remove(name));
		else						QVERIFY(QFile::rename(name, Backup(file)));
		if (cut) CutFile(Backup(file).toStdString());
		gPackageMgr->Rescan();
		for (int n = gPackageMgr->CountCustomPackages() - 1; n >= 0; --n)
		{
			string package;
			gPackageMgr->GetNthPackageName(n, package);
			if (package == doc.name) QCOMPARE(gPackageMgr->HasXML(n), !backup.isEmpty());
		}
		const QByteArray kept = good || cut ? ReadAll(Backup(file).toStdString()) : QByteArray();
		if (revert)
		{
			doc.Select("Hangar");
			doc.w->MenuPicked(gui_Clear);
			const string before = doc.Content();
			sAnswers = { 1, answer };
			doc.w->MenuPicked(gui_Revert);
			QCOMPARE(sQuestions.size(), 1 + good);
			QCOMPARE(sOption, QString());						// it's no way out of a document with content
			QVERIFY(doc.Content() == (answer ? content : before) && doc.d->IsDirty());
		}
		else
		{
			CloseAll();
			doc.d = nullptr;
			doc.w = nullptr;
			sAnswers = { cut && answer ? 1 : answer };			// there it's the first button
			Open(doc);
			QCOMPARE(sQuestions.size(), int(good || cut));
			if (good || cut) QVERIFY(sQuestions[0].contains("earth.wed.xml is missing"));
			QCOMPARE(sOption, QString(good ? "Start empty" : ""));
			const bool empty = answer == 2 || backup.isEmpty();
			QCOMPARE(doc.d != nullptr, answer || empty);
			if (answer == 1) QVERIFY(doc.Content() == content && doc.d->IsDirty() && doc.d->IsOnDisk());
			if (empty) QVERIFY(!doc.Find("Tower") && !doc.d->IsDirty() && !doc.d->IsOnDisk());
		}
		QCOMPARE(sAlerts.size(), int((cut && revert) || unreadable));
		if (unreadable) QVERIFY(QFile::setPermissions(name, QFile::ReadOwner | QFile::WriteOwner));
		if (kept.isEmpty()) return;
		QCOMPARE(QFile::exists(name), false);
		QVERIFY(ReadAll(Backup(file).toStdString()) == kept);
		if (!doc.d) return;
		QVERIFY(doc.d->Save());
		QVERIFY(ReadAll(Backup(file).toStdString()) == kept);
		if (answer != 2) return;
		FILL(doc);
		QVERIFY(doc.d->Save());									// the backup is replaced now
		QVERIFY(ReadAll(Backup(file).toStdString()) != kept);
		doc.d->Revert();
		QVERIFY(doc.Find("Tower") && doc.Find("Hangar") && !doc.d->IsDirty());
	}

	void RunningWEDTests::startEmptyAndImport()									// the backup doesn't get in the way of exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const QString folder = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		QVERIFY(QDir().mkpath(folder + "/Earth nav data"));
		QFile f(folder + "/Earth nav data/apt.dat"), b(folder + "/earth.wed.bak.xml");
		QVERIFY(f.open(QIODevice::WriteOnly) && b.open(QIODevice::WriteOnly));
		f.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n"
				"100 30.00 1 0 0.25 0 0 0 09 42.0 -71.0 0 0 1 0 0 0 27 42.0 -70.98 0 0 1 0 0 0\n99\n");
		b.write("<doc");
		f.close();
		b.close();
		gPackageMgr->Rescan();
		sAnswers = { 1, 1 };									// "Start empty", "Yes"
		Open(doc);
		QCOMPARE(sQuestions.size(), 2);
		QVERIFY(!sQuestions[1].contains("does not include the WED design files"));
		QVERIFY(doc.d && doc.Find("Test") && doc.d->IsDirty());
	}

	void RunningWEDTests::unreadFileIsKept_data()
	{
		QTest::addColumn<QString>("file");
		QTest::addColumn<bool>("backup");
		for (const char * file : { "newer WED", "no permission", "cut" })
			for (bool backup : { true, false })
				QTest::addRow("%s%s", file, backup ? "" : ", no backup") << file << backup;
	}
	void RunningWEDTests::unreadFileIsKept()										// it can be the newest work. Whatever is saved after it, it stays on the disk.
	{
		QFETCH(QString, file);
		QFETCH(bool, backup);
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.d->Revert();
		const QString name = QString::fromStdString(doc.File()), folder = QFileInfo(name).path();
		if (backup) QVERIFY(QFile::copy(name, Backup(doc.File())));
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		for (int round = 0; round < 2; ++round)					// the second time there is an older one already
		{
			QByteArray newest = ReadAll(doc.File());
			if (file == "newer WED")	newest.replace("class=\"WED_TowerViewpoint\"", "class=\"WED_FromTheFuture\"").append(QByteArray(round, '\n'));
			if (file == "cut")			newest.truncate(newest.size() / 2 + round);
			QFile f(name);
			QVERIFY(f.open(QIODevice::WriteOnly) && f.write(newest) == newest.size());
			f.close();
			if (file == "no permission")
			{
				QVERIFY(f.setPermissions(QFile::WriteOwner));
				if (f.open(QIODevice::ReadOnly)) QSKIP("This user can read every file");
			}
			sAnswers = { 1, 0 };								// Revert, and no backup: the document stays as it is
			doc.w->MenuPicked(gui_Revert);
			QVERIFY(doc.d->IsDirty());
			for (int n = 0; n < 3; ++n)
			{
				doc.Select(n % 2 ? "Tower" : "Taxi");
				QVERIFY(doc.d->Save());
				const QString kept = folder + (round ? "/earth.wed.damaged2.xml" : "/earth.wed.damaged.xml");
				QVERIFY(QFile::exists(kept));
				if (file == "no permission") QVERIFY(QFile::setPermissions(kept, QFile::ReadOwner | QFile::WriteOwner));
				QVERIFY(ReadAll(kept.toStdString()) == newest);
			}
			doc.d->SetDirty();
		}
		QVERIFY(QFile::exists(folder + "/earth.wed.damaged.xml"));
	}

	void RunningWEDTests::unreadFileInReadOnlyFolder()							// it can't be moved, and must not be written over
	{
#if !IBM
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Hangar");
		doc.w->MenuPicked(gui_Clear);
		CutFile(doc.File());
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		const auto before = Files(folder);
		sAnswers = { 1 };
		doc.w->MenuPicked(gui_Revert);
		sAlerts.clear();
		{
			FailingDisk failing("read-only folder", { folder });
			if (failing.root) QSKIP("This user can write to read-only folders");
			QVERIFY(!doc.d->Save());
		}
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(sAlerts[0].contains("your work is still open"));
		QVERIFY(Files(folder) == before && doc.d->IsDirty());
		QVERIFY(doc.d->Save());
#endif
	}

	void RunningWEDTests::failedSaveWithoutBackup()								// the folder is read-only, so WED writes over the file if the user wants that
	{
#if IBM
		QSKIP("needs limits of a process");
#else
		Doc doc = NewDoc();
		FILL(doc);
		doc.d->Save();
		doc.Select("Tower");
		const QString folder = QFileInfo(QString::fromStdString(doc.File())).path();
		{
			FailingDisk failing("read-only folder", { folder });
			if (failing.root) QSKIP("This user can write to read-only folders");
			sAnswers = { 1 };
			QVERIFY(doc.d->Save());								// has always worked
		}
		QCOMPARE(sQuestions.size(), 1);
		const auto files = Files(folder);
		doc.Select("Taxi");
		const string content = doc.Content();
		{
			FailingDisk failing("full, read-only folder", { folder });
			sSaveAnswers = { close_Save };
			sAnswers = { 1 };
			QVERIFY(!doc.d->TryClose());
		}
		QCOMPARE(sQuestions.size(), 2);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(Files(folder) == files);						// the disk was full before WED came to the file
		QVERIFY(doc.Content() == content && doc.d->IsDirty() && ImplOf(doc.w)->isWindowModified());
		doc.w->MenuPicked(gui_Undo);							// to what is in the file
		QVERIFY(!doc.d->IsDirty() && !ImplOf(doc.w)->isWindowModified());
		doc.Select("Hangar");
		QVERIFY(doc.d->Save());
		QVERIFY(!doc.d->IsDirty() && !ImplOf(doc.w)->isWindowModified());
#endif
	}
	void RunningWEDTests::importAtOpeningIsChanged()								// from a package that has only exported files
	{
		Doc doc;
		doc.name = NewPackage();
		const string folder = gPackageMgr->ComputePath(doc.name, "Earth nav data");
		QVERIFY(QDir().mkpath(QString::fromStdString(folder)));
		QFile f(QString::fromStdString(folder + "/apt.dat"));
		QVERIFY(f.open(QIODevice::WriteOnly));
		f.write("I\n1200 Generated by a test\n\n1 10 0 0 XTST Test\n"
				"100 30.00 1 0 0.25 0 0 0 09 42.0 -71.0 0 0 1 0 0 0 27 42.0 -70.98 0 0 1 0 0 0\n99\n");
		f.close();
		gPackageMgr->Rescan();
		sAnswers = { 1 };
		Open(doc);
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(doc.d && doc.Find("Test"));
		QVERIFY(!doc.d->IsOnDisk() && doc.d->IsDirty());
		QVERIFY(ImplOf(doc.w)->isWindowModified());
		doc.d->TryClose();
		QCOMPARE(sSavePrompts, 1);
	}

	void RunningWEDTests::renameToTakenFolder()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		QVERIFY(mStart->OpenPackage(a));
		QVERIFY(QDir().rename(s.Path(a), s.Path("Moved away")));
		gPackageMgr->Rescan();
		QCOMPARE(s.Row(a), -1);
		s.Front();
		s.Rename(b, a);											// the open document would save into it
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(b) && !s.IsFolder(a));
		QVERIFY(QDir().rename(s.Path("Moved away"), s.Path(a)));
		CloseAll();
		s.Front();

		QVERIFY(QDir().mkdir(s.Path("Not in the list yet")));
		s.Rename(b, "Not in the list yet");
		QTRY_COMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(b) && s.IsFolder("Not in the list yet"));

		s.Rename(b, "\xC3\x89t\xC3\xA9");						// the case of the own name, not only ASCII
		QTRY_VERIFY(s.IsFolder("\xC3\x89t\xC3\xA9"));
		s.Rename("\xC3\x89t\xC3\xA9", "\xC3\xA9t\xC3\xA9");
		QTRY_VERIFY(s.Names().contains(QString::fromUtf8("\xC3\xA9t\xC3\xA9")));
		QCOMPARE(sAlerts.size(), 2);
	}

	void RunningWEDTests::renameRefused()
	{
		Start s(mStart);
		const string a = NewPackage(), b = NewPackage();
		s.Rename(a, b);											// empty: Linux and the Mac would replace it
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(a) && s.IsFolder(b));
		QCOMPARE(s.Selected(), a);
		s.Rename(a, b + "/x");									// would move it into the other one
		QTRY_COMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(b + "/x"));
		s.Rename(a, ".hidden");									// would be gone from the list
		QTRY_COMPARE(sAlerts.size(), 3);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(".hidden"));
		s.Rename(a, a + " ");									// Windows drops both from the name of the folder
		QTRY_COMPARE(sAlerts.size(), 4);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(a + " "));
		s.Rename(a, "Dot at the end.");
		QTRY_COMPARE(sAlerts.size(), 5);
		QVERIFY(s.IsFolder(a) && !s.IsFolder("Dot at the end."));
		s.Rename(a, "");
		QTest::qWait(50);
		QCOMPARE(sAlerts.size(), 5);
		QVERIFY(s.IsFolder(a));
		QVERIFY(mStart->OpenPackage(a));
		s.Front();
		s.StartEdit(a);
		QVERIFY(!s.Editor());
	}

	void RunningWEDTests::readOnlySceneryFolder()
	{
#if !IBM														// a folder isn't read-only there
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		QFile folder(s.Path(""));
		const QFile::Permissions before = folder.permissions();
		QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
		if (QFileInfo(folder).isWritable())
		{
			folder.setPermissions(before);
			QSKIP("This user can write to read-only folders");		// root, for example in a container
		}
		QTest::mouseClick(s.new_package, Qt::LeftButton);
		const int after_new = sAlerts.size();
		s.Rename(a, "Not possible");
		QTest::qWait(200);
		QVERIFY(folder.setPermissions(before));					// before any check can end the test
		QCOMPARE(after_new, 1);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY(s.IsFolder(a) && s.Names().contains(QString::fromStdString(a)) && !s.Names().contains("Not possible"));
		QCOMPARE(s.Selected(), a);
#endif
	}

	void RunningWEDTests::changeFolder()
	{
		OtherFolder other;
		Start s(mStart);
		sFolderAnswer = other.dir.path().toStdString();
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains(other.dir.path()) && s.folder->toolTip().contains(other.dir.path()));
		QVERIFY(s.folder->text().contains("12.3.4"));			// at once: the package manager reads it after its message
		sFolderAnswer += "/Resources";							// not an X-Plane folder
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
		QVERIFY(s.folder->text().contains("12.3.4"));
	}

	void RunningWEDTests::folderBlockedByDocuments()
	{
		OtherFolder other;
		Start s(mStart);
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());
		Doc docs[2] = { NewDoc(), NewDoc() };
		const QStringList names = s.Names();
		sFolderAnswer = other.dir.path().toStdString();
		auto blocked = [&]
		{
			string name, root;
			int check = 0;
			const bool off = !mStart->CanHandleCommand(wed_ChangeSystem, name, check) && !s.choose_folder->isEnabled() && !s.choose_folder->toolTip().isEmpty();
			mStart->HandleCommand(wed_ChangeSystem);			// what a button sends
			gPackageMgr->GetXPlaneFolder(root);
			return off && sFolderAsked == 0 && root == other.home && s.Names() == names;
		};
		QVERIFY(blocked());
		docs[0].d->TryClose();
		QTRY_VERIFY(!docs[0].IsOpen());
		QVERIFY(blocked());
		docs[1].d->TryClose();
		QTRY_VERIFY(!docs[1].IsOpen());
		QVERIFY(s.choose_folder->isEnabled() && s.choose_folder->toolTip().isEmpty());		// at once
		s.Front();												// buttons send their command to the active window
		QTest::mouseClick(s.choose_folder, Qt::LeftButton);
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(s.Names(), QStringList{ "Other one" });
	}

	void RunningWEDTests::startWithoutFolder()									// the folder goes away while WED runs, for example with its disk
	{
		struct Away {											// moves it, and back at the end of each part
			string	home, away;
			bool	gone;
			Away()	{ gPackageMgr->GetXPlaneFolder(home); away = home + " away"; gone = QDir().rename(QString::fromStdString(home), QString::fromStdString(away)); }
			~Away()	{ if (gone) QDir().rename(QString::fromStdString(away), QString::fromStdString(home)); }
		};
		Start s(mStart);
		const string a = NewPackage();
		s.Pick(a);
		gPackageMgr->Rescan();
		const QStringList names = s.Names();
		auto can = [&](int cmd) { string name; int check = 0; return mStart->CanHandleCommand(cmd, name, check) != 0; };
		{
			Away away;
			if (!away.gone) QSKIP("The system doesn't let the folder be moved");		// Windows
			mStart->Activate();
			QVERIFY(s.choose_first->isVisible() && s.choose_first->isEnabled() && !s.list->isVisible());
			QVERIFY(s.text->text().startsWith("To begin"));
			QVERIFY(!can(wed_NewPackage) && !can(wed_OpenPackage) && can(wed_ChangeSystem));
		}
		mStart->Activate();
		QVERIFY(s.list->isVisible() && !s.choose_first->isVisible());
		QCOMPARE(s.Names(), names);
		QCOMPARE(s.Selected(), a);

		Doc doc = NewDoc();
		{
			Away away;
			mStart->Activate();
			QVERIFY(s.choose_first->isVisible() && !s.choose_first->isEnabled() && !can(wed_ChangeSystem));
			QVERIFY(s.text->text().contains("Close all scenery packages"));
		}
		mStart->Activate();
		QVERIFY(s.list->isVisible());
	}

	void RunningWEDTests::oddNames()
	{
		Start s(mStart);
		const string a = NewPackage();
		s.Rename(a, ".hidden");									// it would be gone from the list
		QTRY_COMPARE(sAlerts.size(), 1);
		QVERIFY(s.IsFolder(a) && !s.IsFolder(".hidden"));
		const string umlaut = "K\xC3\xB6ln \xE6\x9D\xB1\xE4\xBA\xAC";
		s.Rename(a, umlaut);
		QTRY_VERIFY(s.IsFolder(umlaut));
		QCOMPARE(s.Selected(), umlaut);
#if LIN															// from a zip of an old Windows, say: not UTF-8
		const string old = "K\xF6ln";
		string path = gPackageMgr->ComputePath(old, "");
		QCOMPARE(mkdir(path.c_str(), 0755), 0);
		gPackageMgr->Rescan();
		QVERIFY(mStart->OpenPackage(old));
		s.Front();
		QTest::mouseClick(s.open_package, Qt::LeftButton);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);		// still the same one
		CloseAll();
		s.Front();
		QTest::keyClick(s.list, Qt::Key_F2);
		QVERIFY(s.Editor());
		s.Editor()->setText("Bonn");
		QTest::keyClick(s.Editor(), Qt::Key_Return);
		QTRY_VERIFY(s.IsFolder("Bonn"));
		QVERIFY(access(path.c_str(), F_OK) != 0);
#endif
	}

	void RunningWEDTests::commaDecimalLocale()
	{
		if (QLocale::system().decimalPoint() != ",") QSKIP("de_DE.UTF-8 isn't installed");
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Tower");
		Properties(doc).Edit("Tower", "latitude");
		if (QTest::currentTestFailed()) return;
		doc.Type("42.5");
		doc.Key(Qt::Key_Return);
		doc.Key(Qt::Key_S, Qt::ControlModifier);
		QVERIFY(!doc.d->IsDirty());
		string xml = ReadFile(doc.File());
		QVERIFY(xml.find("<point latitude=\"42.500000000\" longitude=\"-71.000000000\"") != string::npos);
		string file = doc.File();
		CloseAll();
		Open(doc);
		double lat = 0;
		Point2 p;
		dynamic_cast<IGISPoint *>(doc.Find("Tower"))->GetLocation(gis_Geo, p);
		lat = p.y();
		QCOMPARE(lat, 42.5);
	}

	void RunningWEDTests::quitCancelled()
	{
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		sSaveAnswers = { close_Discard, close_Cancel };
		Quit();
		QTest::qWait(200);
		QCOMPARE(sSavePrompts, 2);
		QCOMPARE(WED_StartWindow::CountOpenDocuments(), 1);
		const Doc& left = docs[0].IsOpen() ? docs[0] : docs[1];
		QVERIFY(left.d->IsDirty());
		Start start(mStart);								// a real question would have been in front too. The document that closed has taken WED's focus from this one.
		Front(left);
		left.Select("Taxi");
		left.Key(Qt::Key_D, Qt::ControlModifier);
		QCOMPARE(WED_GetSelect(left.d)->GetSelectionCount(), 0);
	}

	void RunningWEDTests::closeByBoxShortcutAndQuit()			// the last one, as WED quits
	{
		for (int way = 0; way < 3; ++way)
		{
			sSavePrompts = 0;
			Doc docs[2] = { NewDoc(), NewDoc() };
			for (Doc& d : docs) { Front(d); FILL(d); QVERIFY(d.d->IsDirty()); }
			if (way < 2)
				for (Doc& d : docs)
				{
					Front(d);
					if (way == 0)	CloseBox(d.w);
					else			d.Key(Qt::Key_W, Qt::ControlModifier);
					QTRY_VERIFY(!d.IsOpen());
				}
			else
			{
				ImplOf(mStart)->activateWindow();				// its dialogs live until XQt_Shutdown, those of the documents don't
				QTRY_COMPARE(QApplication::activeWindow(), ImplOf(mStart));
				for (int cmd : { gui_About, gui_Prefs }) gApplication->HandleCommand(cmd);
				const QList<QDialog *> dialogs = ImplOf(mStart)->findChildren<QDialog *>(Qt::FindDirectChildrenOnly);
				QVERIFY(dialogs.size() == 2 && dialogs[0]->isVisible() && dialogs[1]->isVisible());
				sQuitTested = true;
				Quit();
			}
			QTRY_COMPARE(WED_StartWindow::CountOpenDocuments(), 0);
			QCOMPARE(sSavePrompts, 2);
		}
	}

// Tests on Qt that need all of WED, as src/GUI can't be built without it. WEDTests has windows of its own; RunningWEDTests
// runs inside WED itself, started by its own main. The program does the first, then starts itself with --wed for the second.
// With WEDQTTEST_TIMES=1 bigHierarchy also prints how long the whole window takes for 50000 objects.
// With --list it prints the names of all tests, or of the part's, for run_wed_tests_here.py, which goes on after one that hangs or crashes.
// With WEDQTTEST_PART=2/3 it runs the second of three parts, see TakePart. run_wed_tests.py and, on Windows, run_wed_tests_here.py run all parts, side by side.
// On the Mac WEDQTTEST_BARS=over gives RunningWEDTests the scroll bars of a trackpad, and =beside those of a mouse, whatever is connected.
// A test that measures how long something takes can't run beside others: name it in TakePart. One that uses the clipboard: in kUseClipboard.

// The tests are in WEDQtTest_*.cpp, by area. Here is what starts them, and the tests of that. What they share is in WEDQtTest.h.

#include "WEDQtTest.h"

#define main WED_Main
#include "../../src/WEDCore/WED_AppMain.cpp"
#undef main

// All that change or read the clipboard. On Windows the parts have desktops of their own, but one clipboard, so TakePart gives all of these to the first part.
static const QStringList kUseClipboard = { "editMenuInRename", "everyShortcutWithEmptySelection", "everyShortcutWithWrongSelection", "numbersAsTyped", "textFieldGetsEditCommands", "treeDeletes" };

// Fails a test that has changed it and isn't named there. Paste alone isn't seen.
static void		CheckClipboard(bool begins)
{
#if IBM
	static DWORD before;
	if (begins) before = GetClipboardSequenceNumber();
	DWORD owner = 0;
	GetWindowThreadProcessId(GetClipboardOwner(), &owner);
	const bool may = kUseClipboard.contains(QTest::currentTestFunction());
	if (!begins && owner == GetCurrentProcessId() && GetClipboardSequenceNumber() != before && !may)
		QFAIL("uses the clipboard, so name it in kUseClipboard");
	if (!begins && may) QGuiApplication::clipboard()->clear();		// Qt hands out the data only when another program asks, perhaps in a later test
#endif
}

// QTest says which test begins, but not which row. For run_wed_tests_here.py.
static void		SayRow(void)
{
	static const bool say = qEnvironmentVariableIsSet("WEDQTTEST_SAY_ROWS");
	const char * row = QTest::currentDataTag();
	if (say) fprintf(stderr, "ROW    : %s\n", row ? row : "");
}

	void WEDTests::init()
	{
		SayRow();
		CheckClipboard(true);
		static_cast<TestApp *>(gApplication)->log.clear();
	}
	void WEDTests::cleanup()
	{
		GUI_SetPixelScale(1);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		CheckClipboard(false);
	}

	void WEDTests::crashIsReported_data()
	{
		QTest::addColumn<QString>("how");
		QTest::addColumn<int>("signal");
		QTest::newRow("segfault") << "segfault" << SIGSEGV;
		QTest::newRow("abort") << "abort" << SIGABRT;
		QTest::newRow("terminated") << "terminate" << SIGTERM;
		QTest::newRow("no display") << "no display" << SIGABRT;
	}
	void WEDTests::crashIsReported()						// WED's own signal handler used to end it with exit code 0
	{
		if (!LIN) QSKIP("only Linux has the signal handler");
#if WITH_ASAN
		QSKIP("AddressSanitizer has its own signal handler");
#endif
		QFETCH(QString, how);
		QFETCH(int, signal);
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("XDG_CACHE_HOME", dir.filePath("cache"));
		if (how == "no display")				// not just unset: Wayland then tries wayland-0
		{
			env.insert("DISPLAY", ":no-such-display");
			env.insert("WAYLAND_DISPLAY", "no-such-display");
			env.insert("QT_QPA_PLATFORM", QGuiApplication::platformName());
		}
		QProcess wed;
		wed.setProcessEnvironment(env);
		wed.start(ThisProgram(), { "--crash", how, "--prefs=" + dir.filePath("wed.prefs"), "--xsystem=" + dir.filePath("xp"),
			"--cache=" + dir.filePath("cache"), "--gateway_api_url=http://127.0.0.1:1/" });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QByteArray said = wed.readAllStandardError();
		QVERIFY2(wed.exitStatus() == QProcess::CrashExit, qPrintable(QString("exit code %1, %2").arg(wed.exitCode()).arg(QString::fromLocal8Bit(said.right(200)))));
		QCOMPARE(wed.exitCode(), signal);			// how Qt reports it
		QVERIFY2(said.contains(QByteArray("WED ends with SIG") + (signal == SIGSEGV ? "SEGV" : signal == SIGABRT ? "ABRT" : "TERM")), said);
		QVERIFY(!dir.exists("wed.prefs"));
	}

	void WEDTests::lostDisplayIsAnError()					// on X11, where Qt then ends the event loop with 1
	{
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", "exit", "--prefs=" + dir.filePath("wed.prefs"), "--xsystem=" + dir.filePath("xp"),
			"--cache=" + dir.filePath("cache"), "--gateway_api_url=http://127.0.0.1:1/" });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 1);
		QVERIFY(dir.exists("wed.prefs"));		// all else is as after Quit
	}

	void WEDTests::emptyCacheOptionIsRefused_data()
	{
		QTest::addColumn<QStringList>("options");
		QTest::addColumn<int>("exit_code");
		QTest::newRow("no value") << QStringList { "--cache" } << 1;
		QTest::newRow("empty") << QStringList { "--cache=" } << 1;
		QTest::newRow("empty, mcp") << QStringList { "--cache=", "--mcp", "--mcp_port=18087" } << 2;		// no alert: nobody would answer it
	}
	void WEDTests::emptyCacheOptionIsRefused()			// it would be the user's own cache
	{
		QFETCH(QStringList, options);
		QFETCH(int, exit_code);
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("XDG_CACHE_HOME", dir.filePath("cache"));
		QProcess wed;
		wed.setProcessEnvironment(env);
		wed.start(ThisProgram(), QStringList { "--crash", "not", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--gateway_api_url=http://127.0.0.1:1/" } + options);
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		const QByteArray said = wed.readAllStandardError();
		QCOMPARE(wed.exitCode(), exit_code);
		QVERIFY2(said.contains("--cache=<folder>"), said);
		QVERIFY(!dir.exists("wed.prefs") && !dir.exists("cache/wed_file_cache"));
	}
static std::chrono::steady_clock::time_point&	DrawnAtOf(GUI_Window& window);
template<std::chrono::steady_clock::time_point GUI_Window::* M> struct ExposeDrawnAt {
	friend std::chrono::steady_clock::time_point&	DrawnAtOf(GUI_Window& window)	{ return window.*M; }
};
template struct ExposeDrawnAt<&GUI_Window::mDrawnAt>;
std::chrono::steady_clock::time_point	DrawnAt(GUI_Window& window)					{ return DrawnAtOf(window); }
void	DrawnEarlier(GUI_Window& window, std::chrono::steady_clock::duration by)	{ DrawnAtOf(window) -= by; }
static const bool	sKeep = !QStringList({ "", "0" }).contains(qEnvironmentVariable("KEEP"));	// the scratch folder stays, with the packages of failed tests in "failed"
static bool			sFinished = false;		// not so if something calls exit()
static int			sFailed = 1;			// also if WED ends before the tests have run
	// Each scan reads the whole folder for every file that a package doesn't have. With hundreds of packages that more than doubled the time of a run.
	void	RunningWEDTests::DeleteNewScenery(void)
	{
		const Path folder = CustomScenery();
		QVERIFY(!folder.empty());
		const Path failed = folder.parent_path().parent_path() / "failed" / (to_string(mFailed) + " " + QTest::currentTestFunction());
		const bool keep = sKeep && QTest::currentTestFailed();
		mFailed += keep;
		std::error_code err;
		if (keep) std::filesystem::create_directories(failed, err);
		bool changed = false;
		for (const Path& name : InCustomScenery())
		{
			if (mScenery.count(name)) continue;
			if (keep)	std::filesystem::rename(folder / name, failed / name, err);
			else		std::filesystem::remove_all(folder / name, err);		// of a link only the link
			if (err) qWarning("can't remove a package: %s", err.message().c_str());	// Windows, if something still reads it. The next cleanup tries again.
			changed = true;
		}
		if (changed) gPackageMgr->Rescan();
	}

	void RunningWEDTests::initTestCase()
	{
		connect(&mWatchdog, &QTimer::timeout, [this]				// it runs in a loop, maybe one that never ends, or the test is only slow
		{
			fprintf(stderr, "FAIL!  : RunningWEDTests::%s(%s) takes longer than %d s\n", QTest::currentTestFunction(), QTest::currentDataTag() ? QTest::currentDataTag() : "", mWatchdog.interval() / 1000);
			fprintf(stderr, "STATE  : %s\n", qPrintable(WhatIsOpen()));
			fflush(nullptr);
			_Exit(1);
		});
		mStart = FindWindow_<WED_StartWindow>();
		QVERIFY(mStart);
		mScenery = InCustomScenery();
		QCOMPARE(mScenery, set<Path>{ "TestLib" });
		const QSize screen = QGuiApplication::primaryScreen()->availableGeometry().size();
		fprintf(stderr, "SCREEN : room for %d x %d, scale %g\n", screen.width(), screen.height(), QGuiApplication::primaryScreen()->devicePixelRatio());
		XQt_MakeSharedCurrent();
		fprintf(stderr, "OPENGL : %s\n", (const char *) glGetString(GL_RENDERER));		// WED's own log has it too, but that isn't shown
	}
	void RunningWEDTests::init()
	{
#if APL
		mPool.emplace();
#endif
		SayRow();
		QVERIFY2(!sQuitTested, "WED has quit in an earlier test, so this one can't run: closeByBoxShortcutAndQuit has to be the last one");
		CheckClipboard(true);
		mWatchdog.start(120000);
		SetDefaultWindow(800, 500);
		sSavePrompts = 0;
		sSaveAnswers.clear();
		sAlerts.clear();
		sQuestions.clear();
		sAnswers.clear();
		sConfirmAnswer = 0;
		sConfirmInCommand.clear();
		sAlertsInCommand.clear();
		sOption.clear();
		sWhileAsked = nullptr;
		sWhilePicking = nullptr;
		sWhileTold = nullptr;
		sFolderAsked = 0;
		sFolderAnswer.clear();
		sFilesAnswer.clear();
#if HAS_GATEWAY
		sGateway->hold = false;					// a test that failed may have left them
		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
#endif
		WED_Download::sAsk = nullptr;
	}
	void RunningWEDTests::cleanup()
	{
#if APL
		const auto drain = qScopeGuard([this] { mPool.reset(); });
#endif
		const auto say = qScopeGuard(&Spent::Say);
		gFileStepHook = nullptr;
		sWhileWriting = nullptr;
		// CI shows the longest ones
		if (const int ms = mWatchdog.interval() - mWatchdog.remainingTime(); ms > 3000)
			fprintf(stderr, "TIME   : %6d ms %s(%s)\n", ms, QTest::currentTestFunction(), QTest::currentDataTag() ? QTest::currentDataTag() : "");
		static QByteArray shown;		// once for each function, or a test with many rows would leave no room in CI's list of failures
		if (QTest::currentTestFailed() && shown != QTest::currentTestFunction())
		{
			shown = QTest::currentTestFunction();
			fprintf(stderr, "STATE  : %s\n", qPrintable(WhatIsOpen()));
		}
		if (sQuitTested) return;
		// A popup or a button that a failed test has left would take the clicks and hold back the commands of all that follow
		for (int n = 0; n < 10 && QApplication::activePopupWidget(); ++n) QApplication::activePopupWidget()->close();
		for (Qt::MouseButton b : { Qt::LeftButton, Qt::RightButton, Qt::MiddleButton })
			if ((QTestPrivate::qtestMouseButtons | QGuiApplication::mouseButtons()) & b) QTest::mouseRelease(ImplOf(mStart)->windowHandle(), b);
		XWinQtImpl::LoseAnyGrab();
		vector<XWinQtImpl *> keep;
		for (XWinQtImpl * im : Windows())
			if (im->owner == mStart || dynamic_cast<WED_DocumentWindow *>(im->owner)) keep.push_back(im);
		CloseExtraWindows(keep);
		CloseAll();
#if HAS_GATEWAY
		gPlatformModalHooks = &kHooks;
		const int told = sAlerts.size();
		WED_TellCutUploads();							// of a document that closed during one. Else CanQuit tells it, in some later test
		for (int n = told; n < sAlerts.size(); ++n) qInfo("after the test: %s", qPrintable(sAlerts[n]));
#endif
		DeleteNewScenery();
		GUI_SetPrefString("qt", "document_panels", "");
		QTRY_COMPARE(Windows(), vector<XWinQtImpl *>{ ImplOf(mStart) });
		CheckClipboard(false);
	}

	void RunningWEDTests::nothingIsOpenAfterTheTest_data()						// each one looks at what cleanup has left of the one before
	{
		QTest::addColumn<QString>("leave");
		for (const char * l : { "popups", "button", "button past QTest", "nothing" }) QTest::newRow(l) << l;
	}
	void RunningWEDTests::nothingIsOpenAfterTheTest()
	{
		QFETCH(QString, leave);
		if (leave == "popups") NEED_POPUPS();
		QVERIFY(!QApplication::activePopupWidget());
		QVERIFY(!XWin::IsBusy() && !gApplication->IsDeferring());
		QCOMPARE(QGuiApplication::mouseButtons(), Qt::MouseButtons(Qt::NoButton));
		Doc doc = NewDoc();
		FILL(doc);													// with a command that would wait for the button
		if (leave.startsWith("button"))
		{
			int b[4];
			doc.w->GetMapPane()->GetMap()->GetBounds(b);
			const QPoint at = doc.At((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
			if (leave == "button")	QTest::mousePress(doc.Window(), Qt::LeftButton, Qt::NoModifier, at);
			else					qt_handleMouseEvent(doc.Window(), at, doc.Window()->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress, Qt::NoModifier, ++QTest::lastMouseTimestamp);
			QVERIFY(XWin::IsBusy());
		}
		if (leave != "popups") return;
		for (int n = 0; n < 2; ++n)
		{
			QWidget * popup = new QWidget(ImplOf(mStart), Qt::Popup);			// not of the document, or it would go with that
			popup->setAttribute(Qt::WA_DeleteOnClose);
			popup->show();
		}
	}

	void RunningWEDTests::packagesAreGoneAfterTheTest_data()						// the second one looks at what cleanup has left of the first
	{
		QTest::addColumn<bool>("after");
		QTest::newRow("test") << false;
		QTest::newRow("after it") << true;
	}
	void RunningWEDTests::packagesAreGoneAfterTheTest()
	{
		QFETCH(bool, after);
		const Path other = CustomScenery().parent_path().parent_path() / "other";	// only linked to, so it stays
		const QString file = QString::fromStdU16String((other / "mine.txt").u16string());
		if (after)
		{
			QCOMPARE(InCustomScenery(), mScenery);
			QCOMPARE(gPackageMgr->CountCustomPackages(), 1);
			QVERIFY(QFile::exists(file));
			return;
		}
		std::filesystem::create_directories(other);					// it is there already if this test runs twice
		QFile mine(file);
		QVERIFY(mine.open(QIODevice::WriteOnly));
		mine.close();
		SetDefaultWindow(0, 0);
		NewDoc().d->Save();
		const string folder = gPackageMgr->ComputePath(NewPackage(), "");
#if !IBM
		std::filesystem::create_directory_symlink(other, folder + "inside");
		std::filesystem::create_directory_symlink(other, CustomScenery() / "link");
		QCOMPARE(mkdir((CustomScenery() / (LIN ? "K\xF6ln" : "Koeln")).c_str(), 0755), 0);		// not UTF-8
#endif
		QVERIFY(InCustomScenery().size() > mScenery.size());
	}

static QStringList	sTestArgs;

static void	RunInWED(void)
{
	QTimer * t = new QTimer(qApp);
	QObject::connect(t, &QTimer::timeout, t, [t]
	{
		if (QThread::currentThread()->loopLevel() < 1 || XWin::IsBusy()) return;
		t->stop();
		RunningWEDTests tests;
		sFailed = QTest::qExec(&tests, sTestArgs);
		if (!sQuitTested) gApplication->HandleCommand(gui_Quit);		// only some of the tests
		QTimer::singleShot(20000, qApp, []
		{
			fprintf(stderr, "FAIL!  : WED doesn't quit\n");
			fflush(nullptr);
			_Exit(1);
		});
	});
	t->start(20);
}

static void	WriteTestLibrary(const QDir& dir)
{
	const pair<const char *, const char *> files[] = {
		{ "library.txt",	"A\n800\nLIBRARY\n\nEXPORT test/a/one.obj one.obj\nEXPORT test/a/two.obj two.obj\nEXPORT test/b/three.fac three.fac\nEXPORT test/b/three.fac four.fac\n" },		// so with the icon for variants
		{ "one.obj",		"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT 0 0 0 0 0 1 0 0\nVT 9 0 0 0 0 1 1 0\nVT 0 9 0 0 0 1 0 1\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n" },
		{ "two.obj",		"A\n800\nOBJ\n\nPOINT_COUNTS 3 0 0 3\nVT 0 0 0 0 0 1 0 0\nVT 5 0 0 0 0 1 1 0\nVT 0 9 0 0 0 1 0 1\nIDX 0\nIDX 1\nIDX 2\nTRIS 0 3\n" },
		{ "four.fac",		"A\n800\nFACADE\n\nWALL 0 10000\nSCALE 20 10\nBOTTOM 0 0.5\nTOP 0.5 1\nLEFT 0 0.5\nRIGHT 0.5 1\n" },
		{ "three.fac",		"A\n800\nFACADE\n\nWALL 0 10000\nSCALE 10 10\nBOTTOM 0 0.5\nTOP 0.5 1\nLEFT 0 0.5\nRIGHT 0.5 1\n" } };
	dir.mkpath("xp/Custom Scenery/TestLib");
	for (auto& f : files)
	{
		QFile file(dir.filePath(QString("xp/Custom Scenery/TestLib/") + f.first));
		if (file.open(QIODevice::WriteOnly)) file.write(f.second);
	}
}

static int	RunWED(int argc, char ** argv)
{
	for (int n = 0; n < argc; ++n)
		if (!strcmp(argv[n], "-AppleLocale") || !strcmp(argv[n], "-AppleShowScrollBars")) ++n;
		else if (strcmp(argv[n], "--wed")) sTestArgs << QString::fromLocal8Bit(argv[n]);
	QTemporaryDir scratch;
	scratch.setAutoRemove(!sKeep);
	if (sKeep) printf("kept: %s\n", qPrintable(scratch.path()));
	QDir dir(scratch.path());
	dir.mkpath("xp/Custom Scenery");
	dir.mkpath("xp/Resources/default scenery");
	WriteTestLibrary(dir);
	sScratch = dir.path();
	dir.mkpath("cache");
	qputenv("XDG_CACHE_HOME", dir.filePath("cache").toUtf8());
	dir.mkpath("downloads");
	QFile mine(dir.filePath("downloads/mine.txt"));
	if (mine.open(QIODevice::WriteOnly)) mine.write("mine");
	mine.close();
	qputenv("LC_ALL", "de_DE.UTF-8");
	gPlatformModalHooks = &kHooks;
	atexit([]
	{
		if (sFinished) return;
		const bool only_asked = sTestArgs.contains("-datatags");		// QTest prints them and calls exit() itself
		if (!only_asked) fprintf(stderr, "FAIL!  : WED called exit()\n");
		fflush(nullptr);
		_Exit(only_asked ? 0 : 1);
	});
	qAddPreRoutine(RunInWED);

	vector<QByteArray> options { argv[0], "--prefs=" + dir.filePath("wed.prefs").toLocal8Bit(), "--xsystem=" + dir.filePath("xp").toLocal8Bit(),
		"--cache=" + dir.filePath("downloads").toLocal8Bit() };
#if HAS_GATEWAY
	std::unique_ptr<FakeGateway> gateway(sGateway = new FakeGateway);
	gateway->SeedCache(dir.filePath("downloads"));
	options.push_back("--gateway_api_url=" + QByteArray::fromStdString(gateway->Url()));
#endif
	vector<char *> args;
	for (QByteArray& o : options) args.push_back(o.data());
	args.push_back(nullptr);
	sPrefsFile = dir.filePath("wed.prefs").toStdString();
	int result = WED_Main(options.size(), args.data());
#if HAS_GATEWAY
	sGateway = nullptr;
	gateway.reset();
#endif
	bool ok = result == 0 && QFile::exists(dir.filePath("wed.prefs"));
	if (!ok) fprintf(stderr, "FAIL!  : WED returned %d, prefs file %s\n", result, QFile::exists(dir.filePath("wed.prefs")) ? "written" : "missing");
	QFile file(dir.filePath("wed.prefs"));
	const QByteArray written = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	for (const char * key : { "use_feet=", "InfoDMS=", "FontSize=", "OrthoExport=", "CustomSlippyMap=" })
		if (!written.contains(key))
		{
			fprintf(stderr, "FAIL!  : no %s in the prefs file\n", key);
			ok = false;
		}
	sFinished = true;
	return ok && !sFailed ? 0 : 1;
}

// For crashIsReported, lostDisplayIsAnError, quitDuringDownload, lostDisplayDuringUpload and emptyCacheOptionIsRefused: WED --crash <how> ..., which
// crashes or ends while it runs, or ends with 3. If <how> is a URL, it begins to download that and quits a moment later. With "upload " before it,
// it begins to send something there, which a widget owns that is gone only with Qt, and its event loop ends a moment later as if the display was lost.
static int	CrashWED(int argc, char ** argv)
{
	static string how;
	how = argv[2];
#if LIN
	if (how == "segfault" || how == "abort" || how == "no display")
		prctl(PR_SET_DUMPABLE, 0);	// no core dump of what crashes on purpose. KDE starts a program for each, and that stays
#endif
	qAddPreRoutine([]
	{
		QTimer * t = new QTimer(qApp);
		QObject::connect(t, &QTimer::timeout, t, []
		{
			if (QThread::currentThread()->loopLevel() < 1) return;
			if (how == "segfault")	*(volatile int *) nullptr = 0;
			if (how == "abort")		abort();
			if (how == "terminate")	raise(SIGTERM);
			if (how == "exit")		{ QCoreApplication::exit(1); return; }
			if (how == "quit")		{ gApplication->HandleCommand(gui_Quit); return; }
			if (how.find("http") == 0)
			{
				gFileCache.request_file(WED_file_cache_request(cache_domain_scenery_pack, "test", how));
				how = "quit";
				return;
			}
			if (how.find("upload ") == 0)
			{
				struct Sends : public QObject {
					const string		data = "{}";
					vector<char>		answer;
					curl_http_get_file	curl;
					Sends(const string& url) : QObject(qApp), curl(url, nullptr, &data, &answer, true) { }
				};
				new Sends(how.substr(7));
				how = "exit";
				return;
			}
			fprintf(stderr, "WED found a display\n");
			_Exit(3);
		});
		t->start(300);
	});
	argv[2] = argv[0];
	gPlatformModalHooks = &kHooks;
	const int result = WED_Main(argc - 2, argv + 2);
	for (const QString& alert : sAlerts) fprintf(stderr, "alert: %s\n", qPrintable(alert));
	return result;
}

static bool	IsName(const QStringList& args, int n)		// of a test, not an option or its value
{
	return args[n][0] != '-' && (n == 1 || args[n - 1][0] != '-');
}

// The command line for one of the classes: without the functions of the other. False if only the other was asked for.
static bool	ArgsFor(const QMetaObject& tests, QStringList& args)
{
	bool named = false, wanted = false;
	QStringList kept(args.mid(0, 1));
	for (int n = 1; n < args.size(); ++n)
	{
		bool is_name = IsName(args, n);
		bool here = is_name && tests.indexOfSlot((args[n].section(':', 0, 0) + "()").toLatin1()) >= 0;
		named |= is_name;
		wanted |= here;
		if (!is_name || here) kept << args[n];
	}
	args = kept;
	return wanted || !named;
}

// What Qt takes for tests, with the names that it leaves out
static QStringList	TestsOf(const QMetaObject& tests)
{
	QStringList names;
	for (int n = tests.methodOffset(); n < tests.methodCount(); ++n)
	{
		const QMetaMethod m = tests.method(n);
		const QString name = QString::fromLatin1(m.name());
		if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private || m.parameterCount() || m.returnMetaType().id() != QMetaType::Void) continue;
		if (name.endsWith("_data") || QStringList({ "initTestCase", "init", "cleanup", "cleanupTestCase" }).contains(name)) continue;
		names << name;
	}
	return names;
}

// Leaves of what would run only every n-th test function, in the same order, always with all of its rows. The longest are dealt out first, so that no part
// gets several. Those that measure how long something takes, or need inotify, are in none of these parts, but in one of their own, "alone". False if WEDQTTEST_PART makes no sense.
static bool	TakePart(bool run[2], QStringList args[2])
{
	static const QStringList run_alone = { "bigHierarchy", "bigSelection", "bigTreeDrag", "missingObjectsCostNothingToMeasure",
		"manyMissingFilesAreAdded", "missingObjectIsLookedForOnce" };		// these two need inotify (FolderReads), and many displays at once can use up what the user may have
	// Longest first, 111 to 18 seconds, as measured in 12 parts at once on Wayland, before some of them were made faster. For new times: "-o times.xml,junitxml -o -,txt" as arguments of each part
	static const QStringList longest = { "listEdits", "oldWindowPrefsStay", "dsfBadNumbers", "failedSave", "dsfTextWrongOrder", "setEdits", "renameAsks",
		"openedWithoutLibrary", "damagedAgp", "everyStepOfSaving", "storedPlaceStays", "everyShortcutWithWrongSelection", "dragFromTheProperties", "backupStaysGood",
		"numbersAsTyped", "panelsStayInTheSession", "damagedDSF", "revertDamagedFile", "propertyWrites", "everyShortcutWithEmptySelection",
		"uploadTimeouts", "missingFileIsAdded", "unitChangeEndsOpenEdits" };
	const QString part = qEnvironmentVariable("WEDQTTEST_PART");
	if (part.isNull()) return true;
	const QRegularExpressionMatch numbers = QRegularExpression("^([0-9]{1,3})/([0-9]{1,3})$").match(part);
	const int which = numbers.captured(1).toInt(), of = numbers.captured(2).toInt();
	if (part != "alone" && (which < 1 || which > of)) return false;
	QStringList functions, mine;				// a function can be named more than once, with single rows
	int shared = 0;
	for (int c = 0; c < 2; ++c)
	{
		if (!run[c]) continue;
		QStringList options, names;
		for (int n = 0; n < args[c].size(); ++n) (n && IsName(args[c], n) ? names : options) << args[c][n];
		if (names.isEmpty()) names = TestsOf(c ? RunningWEDTests::staticMetaObject : WEDTests::staticMetaObject);
		run[c] = false;							// without a name all would run
		for (const QString& name : names)
		{
			const QString function = name.section(':', 0, 0), key = QString::number(c) + function;
			if (!functions.contains(key))
			{
				functions << key;
				const bool alone = run_alone.contains(function);
				const int place = longest.indexOf(function);
				if (alone)												{ if (part == "alone") mine << key; }
				else if (IBM && kUseClipboard.contains(function))		{ if (which == 1) mine << key; }
				else if (!which)										{ }
				else if (place >= 0)									// there and back again, so that the first part doesn't get the longest of each round
				{
					const int at = place % of;
					if ((place / of % 2 ? of - 1 - at : at) == which - 1) mine << key;
				}
				else if (shared++ % of == which - 1)					mine << key;
			}
			if (!mine.contains(key)) continue;
			options << name;
			run[c] = true;
		}
		args[c] = options;
	}
	printf("PART   : %s runs %d of %d tests\n", qPrintable(part), int(mine.size()), int(functions.size()));
	return true;
}

// Nothing can run after the test in which WED quits, so it comes last, wherever it is named
static void	QuitLast(QStringList& args)
{
	QStringList quits;
	for (int n = args.size() - 1; n > 0; --n)
		if (IsName(args, n) && args[n].section(':', 0, 0) == "closeByBoxShortcutAndQuit") quits.prepend(args.takeAt(n));
	args << quits;
}

#if APL && !WITH_ASAN
// In place of QTest's own, see run_wed_tests_here.py, which reads this. macOS writes a report for some crashes only.
static void	SayWhereItCrashed(int signal)
{
	::signal(signal, SIG_DFL);			// it crashes again when we return
	alarm(10);							// if this hangs
	static const char head[] = "CRASHED: here\n";
	write(STDERR_FILENO, head, sizeof(head) - 1);
	void * frames[70] = { };
	backtrace_symbols_fd(frames, backtrace(frames, 70), STDERR_FILENO);
}
#endif

int main(int argc, char ** argv)
{
#if APL && !WITH_ASAN
	for (int n = 1; n < argc; ++n)
		if (!strcmp(argv[n], "-nocrashhandler"))
			for (int s : { SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGFPE, SIGABRT }) signal(s, SayWhereItCrashed);
#endif
	if (const QTemporaryDir dir; !dir.isValid())	// else the tests, and WED in them, would write into the current folder
	{
		fprintf(stderr, "FAIL!  : no temporary folder: %s\n", qPrintable(dir.errorString()));
		return 1;
	}
	qputenv("QT_FORCE_STDERR_LOGGING", "1");
	for (const char * proxy : { "http_proxy", "https_proxy", "all_proxy" }) qputenv(proxy, "http://127.0.0.1:1");	// so what wants to leave this computer fails
	qputenv("no_proxy", "127.0.0.1");
	for (int n = 1; n < argc; ++n)
		if (!strcmp(argv[n], "--wed"))
			return RunWED(argc, argv);
	if (argc > 2 && !strcmp(argv[1], "--crash"))
		return CrashWED(argc, argv);
	if (argc == 2 && !strcmp(argv[1], "--list"))
	{
		bool run[2] = { true, true };
		QStringList args[2] = { { argv[0] }, { argv[0] } };
		if (!TakePart(run, args)) return 1;
		for (int c = 0; c < 2; ++c)
		{
			const QMetaObject& tests = c ? RunningWEDTests::staticMetaObject : WEDTests::staticMetaObject;
			if (run[c]) for (const QString& name : args[c].size() > 1 ? args[c].mid(1) : TestsOf(tests)) printf("%s::%s\n", tests.className(), qPrintable(name));
		}
		return 0;
	}

	gLogFile = stdout;
	QStringList args[2];
	for (int n = 0; n < argc; ++n) args[0] << QString::fromLocal8Bit(argv[n]);
	args[1] = args[0];
	bool run[2] = { ArgsFor(WEDTests::staticMetaObject, args[0]), ArgsFor(RunningWEDTests::staticMetaObject, args[1]) };
	if (!run[0] && !run[1])
	{
		fprintf(stderr, "FAIL!  : no test has that name\n");
		return 1;
	}
	if (!TakePart(run, args))
	{
		fprintf(stderr, "FAIL!  : WEDQTTEST_PART is neither like 1/3 nor \"alone\"\n");
		return 1;
	}
	QuitLast(args[1]);
	const QByteArray bars = qgetenv("WEDQTTEST_BARS");
	if (!bars.isEmpty() && bars != "over" && bars != "beside")
	{
		fprintf(stderr, "FAIL!  : WEDQTTEST_BARS is neither \"over\" nor \"beside\"\n");
		return 1;
	}
	if (!bars.isEmpty() && !APL) fprintf(stderr, "INFO   : WEDQTTEST_BARS does nothing here, only on the Mac\n");
	int failed = 0;
	if (run[0])
	{
		XQt_Init(argc, argv);
		{
			new TestApp(argc, argv);
			WEDTests tests;
			failed = QTest::qExec(&tests, args[0]);
		}
		XQt_Shutdown();
	}
	fflush(nullptr);
	if (run[1])
	{
		args[1][0] = "--wed";
#if APL
		args[1] = QStringList { "-AppleLocale", "de_DE" } + args[1];		// AppKit reads this, and Qt asks it. LC_ALL counts only for C.
		if (!bars.isEmpty()) args[1] = QStringList { "-AppleShowScrollBars", bars == "over" ? "WhenScrolling" : "Always" } + args[1];
#endif
		const int result = QProcess::execute(ThisProgram(), args[1]);
		if (result < 0) fprintf(stderr, "CRASHED: the process with WED\n");		// run_wed_tests_here.py reads this
		failed += result != 0;
	}
	return failed ? 1 : 0;
}

#include "moc_WEDQtTest.cpp"

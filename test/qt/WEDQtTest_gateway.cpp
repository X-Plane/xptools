// Tests of WED: the Gateway and downloads. How they are started: WEDQtTest.cpp

#include "WEDQtTest.h"

	void WEDTests::uploadOnlyToThisComputerInTests()
	{
#if HAS_GATEWAY
		auto args = [](std::vector<const char *> a) { a.insert(a.begin(), "WED"); return CmdLine(int(a.size()), a.data()); };
		const string real = WED_URL_GATEWAY "apiv1/";
		QCOMPARE(WED_GatewayUrlFor(args({})), real);
		for (const char * empty : { "--gateway_api_url", "--gateway_api_url=" })
			QCOMPARE(WED_GatewayUrlFor(args({ empty })), string("http://127.0.0.1:1/"));
		QCOMPARE(WED_GatewayUrlFor(args({ "--gateway_api_url=http://localhost" })), string("http://localhost/"));	// not http://localhostscenery
		QVERIFY(WED_UploadRefusal(args({})).empty());					// a user's WED
		QVERIFY(WED_UploadRefusal(args({ "--package=x" })).empty());
		for (const char * test : { "--mcp", "--mcp_port=8088", "--prefs=p", "--xsystem=x" })
		{
			QVERIFY(WED_UploadRefusal(args({ test })).find(real) != string::npos);
			for (const char * here : { "http://127.0.0.1:8000/", "http://localhost/", "https://127.0.0.1/apiv1/", "http://127.0.0.1:80", "" })
				QVERIFY2(WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + here).c_str() })).empty(), here);
			for (const char * away : { "http://127.0.0.1.example.com/", "http://127.0.0.1@example.com/", "http://127.0.0.1:80@example.com/",
					"http://localhost.example.com/", "http://example.com/127.0.0.1/", "ftp://127.0.0.1/", "http://127.0.0.1?@example.com/" })
				QVERIFY2(!WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + away).c_str() })).empty(), away);
		}
#endif
	}

	// The address is refused, and is still this computer, in case the guard is broken
	void WEDTests::sendingAsksTheGuard()
	{
#if HAS_GATEWAY
		const char * refused[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.2:1/" };
		const char * allowed[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.1:1/" };
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(CmdLine(3, refused), "x", &answer, error));
		QVERIFY(!put);
		QVERIFY2(error.find("http://127.0.0.2:1/") != string::npos, error.c_str());
		put.reset(WED_SendToGateway(CmdLine(3, allowed), "x", &answer, error));
		QVERIFY(put && error.empty());
#endif
	}

	void WEDTests::cacheCleanUpStaysInItsFolder()			// it deletes what it doesn't know, but not behind a link
	{
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath(name)); return file.open(QIODevice::WriteOnly) && file.write("x") == 1; };
		QVERIFY(dir.mkpath("mine/empty") && dir.mkpath("cache/wed_file_cache/old/empty") && dir.mkpath("cache/wed_file_cache/\u00e4\u6f22"));
		QVERIFY(write("mine/a") && write("cache/wed_file_cache/unknown") && write("cache/wed_file_cache/\u00e4\u6f22/unknown"));
#if !IBM		// making links needs a permission there
		QVERIFY(dir.mkpath("cache/wed_file_cache/links"));
		QVERIFY(QFile::link(dir.filePath("mine"), dir.filePath("cache/wed_file_cache/links/folder")));
		QVERIFY(QFile::link(dir.filePath("mine/a"), dir.filePath("cache/wed_file_cache/file")));
#endif
		WED_FileCache cache;
		cache.init(QDir::toNativeSeparators(dir.filePath("cache")).toStdString());
		QCOMPARE(QDir(dir.filePath("mine")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList({ "a", "empty" }));
		QStringList left = QDir(dir.filePath("cache/wed_file_cache")).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
#if !IBM
		QCOMPARE(left.takeLast(), QString("links"));
#endif
		QVERIFY2(left.isEmpty(), qPrintable(left.join('|')));
	}

	void WEDTests::cacheKeepsFilesIfItCantListThem()		// all of them: one without its partner in half a list isn't alone
	{
#if IBM
		QSKIP("Needs a limit for the open files");
#else
		QTemporaryDir scratch;
		const QDir dir(scratch.path());
		auto write = [&](const QString& name) { QFile file(dir.filePath("cache/wed_file_cache/" + name)); return file.open(QIODevice::WriteOnly) && file.write("{}") == 2; };
		auto files = [&] { return QDir(dir.filePath("cache/wed_file_cache")).entryList(QDir::Files); };
		QVERIFY(dir.mkpath("cache/wed_file_cache"));
		for (int n = 0; n < 20; ++n) QVERIFY(write(QString("good%1").arg(n)));		// a folder is listed in the order of making, or the other way round, or by chance
		QVERIFY(dir.mkpath("cache/wed_file_cache/folder"));
		for (int n = 0; n < 20; ++n) QVERIFY(write(QString("good%1.cache_object_info").arg(n)));
		const QStringList before = files();
		WED_FileCache cache;
		rlimit limit, less;
		getrlimit(RLIMIT_NOFILE, &limit);
		less = limit;
		LogCatcher log;											// has files too, so before the next free number is known
		const int next = dup(0);
		::close(next);
		less.rlim_cur = next + 1;								// enough for the first folder, but not for the one in it
		setrlimit(RLIMIT_NOFILE, &less);
		cache.init(dir.filePath("cache").toStdString());
		setrlimit(RLIMIT_NOFILE, &limit);
		QCOMPARE(files(), before);
		QVERIFY(log.Text().contains("wed_file_cache"));
#endif
	}

	void WEDTests::quitDuringDownload()					// it writes to WED's log until it has ended
	{
#if HAS_GATEWAY
		FakeGateway gateway;
		gateway.hold = true;
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", QString::fromStdString(gateway.Url()) + "file", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--cache=" + dir.filePath("cache"), "--gateway_api_url=" + QString::fromStdString(gateway.Url()) });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 0);
		QFile file(QFileInfo(QString::fromStdString(GetApplicationPath())).dir().filePath("WED_Log.txt"));
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QByteArray log = file.readAll();
		const qsizetype begun = log.indexOf("I/CURL setting up"), ended = log.indexOf("I/CURL perform() done"), closed = log.indexOf("WED has shut down");
		QVERIFY2(begun >= 0 && begun < ended && ended < closed, log.right(1000));
#endif
	}

	void WEDTests::lostDisplayDuringUpload()				// what the document's dialog sends ends only with the document, so after the event loop
	{
#if HAS_GATEWAY
		FakeGateway gateway;
		gateway.hold = true;
		QTemporaryDir scratch;
		QDir dir(scratch.path());
		QVERIFY(dir.mkpath("xp/Custom Scenery") && dir.mkpath("xp/Resources/default scenery") && dir.mkpath("cache"));
		QProcess wed;
		wed.start(ThisProgram(), { "--crash", "upload " + QString::fromStdString(gateway.Url()) + "scenery", "--prefs=" + dir.filePath("wed.prefs"),
			"--xsystem=" + dir.filePath("xp"), "--cache=" + dir.filePath("cache"), "--gateway_api_url=" + QString::fromStdString(gateway.Url()) });
		QVERIFY2(wed.waitForFinished(30000), "WED hangs");
		QCOMPARE(wed.exitStatus(), QProcess::NormalExit);
		QCOMPARE(wed.exitCode(), 1);
		QFile file(QFileInfo(QString::fromStdString(GetApplicationPath())).dir().filePath("WED_Log.txt"));
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QByteArray log = file.readAll();
		const qsizetype begun = log.indexOf("I/CURL setting up"), ended = log.indexOf("I/CURL perform() done"), closed = log.indexOf("WED has shut down");
		QVERIFY2(begun >= 0 && begun < ended && ended < closed, log.right(1000));
#endif
	}
static QStringList&	sConfirms = sQuestions;

#if HAS_GATEWAY
static WED_file_cache_request	TestRequest(const string& path)
{
	return WED_file_cache_request(cache_domain_airports_json, "test", sGateway->Url() + path);
}
#endif

	void RunningWEDTests::nothingLeavesThisComputer()
	{
#if HAS_GATEWAY
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		vector<char> answer;
		for (const char * url : { "https://gateway.invalid/none", "http://gateway.invalid/" })		// never a real name: the guard may be broken
		{
			curl_http_get_file get(url, &answer);
			QTRY_VERIFY(get.is_done());
			QVERIFY(!get.is_ok());
			QCOMPARE(get.get_error(), int(CURLE_COULDNT_CONNECT));			// to the proxy. Without it: COULDNT_RESOLVE_HOST
		}
#endif
	}

	// These two have fixed addresses, so WED must find them in the cache
	void RunningWEDTests::metadataComesFromTheCache()
	{
#if HAS_GATEWAY
		for (const char * url : { WED_URL_AIRPORT_METADATA_CSV, WED_URL_CIFP_RUNWAYS })
		{
			WED_file_cache_response res = gFileCache.request_file(WED_file_cache_request(cache_domain_metadata_csv, "scenery_packs", url));
			QCOMPARE(int(res.out_status), int(cache_status_available));
			QVERIFY(QString::fromStdString(res.out_path).startsWith(sScratch));
		}
		QVERIFY(QFile::exists(sScratch + "/downloads/mine.txt"));		// the cache deletes what it doesn't know, but not there
#endif
	}

	// Such as http_proxy, which curl uses for this computer too: the password would go there
	void RunningWEDTests::uploadToThisComputerTakesNoProxy()
	{
#if HAS_GATEWAY
		const string url = "--gateway_api_url=" + QString::fromStdString(sGateway->Url()).replace("127.0.0.1", "localhost").toStdString();	// not in no_proxy
		const char * args[] = { "WED", "--prefs=p", url.c_str() };
		const size_t before = sGateway->Uploads().size();
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(CmdLine(3, args), "through no proxy", &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QVERIFY2(put->is_ok(), QTest::toString(put->get_error()));
		QCOMPARE(sGateway->Uploads().size(), before + 1);
		QCOMPARE(sGateway->Uploads().back(), string("through no proxy"));
#endif
	}

	void RunningWEDTests::uploadIsNotRedirected_data()
	{
		QTest::addColumn<int>("status");
		QTest::addColumn<int>("size");
		for (int status : { 301, 302, 303, 307, 308 })
			for (int size : { 1000, 2000000 }) QTest::addRow("%d, %d bytes", status, size) << status << size;
	}
	void RunningWEDTests::uploadIsNotRedirected()
	{
#if HAS_GATEWAY
		QFETCH(int, status);
		QFETCH(int, size);
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		FakeGateway other;
		sGateway->upload_status = status;
		sGateway->SetUploadAnswer("moved", other.Url() + "scenery");
		vector<char> answer;
		string error;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(string(size, 'x'), &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QCOMPARE(other.Uploads().size(), size_t(0));
		QCOMPARE(other.Requests().size(), size_t(0));
		QVERIFY(!put->is_ok());
		QCOMPARE(put->get_error(), status);
#endif
	}

	void RunningWEDTests::uploadTimeouts()						// four at the same time, as each only waits
	{
#if HAS_GATEWAY
		struct Case {
			const char *	name;
			const char *	path;
			int				size;
			int				answer_after;						// seconds; -1: never
			string			body;
			vector<char>	answer;
			std::unique_ptr<curl_http_get_file>	put;
			FakeGateway		gateway;							// ends first, as put waits for its thread
			QElapsedTimer	clock;
			qint64			took = -1;
		} cases[] = {
			{ "late answer", "scenery", 1000, 4 },
			{ "no answer", "scenery", 1000, -1 },
			{ "slow connection", "slow", 8000000, 0 },
			{ "download", "file", 0, -1 } };					// has only the shorter time
		auto timeouts = qScopeGuard([] { curl_http_get_file::set_timeouts(30, 180); });
		curl_http_get_file::set_timeouts(2, 6);					// its clock has whole seconds
		for (Case& c : cases)
		{
			QVERIFY(c.gateway.Url().find("http://127.0.0.1:") == 0);
			c.gateway.hold = c.answer_after != 0;
			c.body.assign(c.size, 'x');
			c.clock.start();
			c.put.reset(new curl_http_get_file(c.gateway.Url() + c.path, nullptr, c.size ? &c.body : nullptr, &c.answer, true));
		}
		(void) QTest::qWaitFor([&]
		{
			bool all = true;
			for (Case& c : cases)
			{
				if (c.answer_after > 0 && c.clock.elapsed() >= c.answer_after * 1000) c.gateway.hold = false;
				if (c.took < 0 && c.put->is_done()) c.took = c.clock.elapsed();
				all &= c.took >= 0;
			}
			return all;
		}, 24000);
		const auto check = [](Case& c)
		{
			const auto said = [&](const QString& what) { return (QString(c.name) + ": " + what).toUtf8(); };
			QVERIFY2(c.took >= 0, said("never ends"));
			const int error = c.put->is_ok() ? CURLE_OK : c.put->get_error();
			if (c.answer_after < 0)
			{
				QVERIFY2(!c.put->is_ok(), said("is taken for sent"));
				QVERIFY2(error == CURLE_OPERATION_TIMEDOUT, said(QString("error %1").arg(error)));
				bool uncertain = false;
				if (c.size) QVERIFY2(WED_UploadErrorText(*c.put, uncertain).find("may have arrived") != string::npos && uncertain, said("the text doesn't say that it may have arrived"));
				const int limit = c.size ? 6000 : 2000;
				QVERIFY2(c.took > limit - 1000 && c.took < limit + 3000, said(QString("%1 ms").arg(c.took)));
			}
			else
			{
				QVERIFY2(c.put->is_ok(), said(QString("error %1").arg(error)));
				const string answer(c.answer.begin(), c.answer.end());
				QVERIFY2(answer == (c.size > 1000 ? to_string(c.size) : string("{\"sceneryId\": 4711}")), said(QString::fromStdString(answer)));
			}
		};
		for (Case& c : cases) check(c);
#endif
	}

	void RunningWEDTests::uploadThatCannotConnect_data()
	{
		QTest::addColumn<bool>("upload");
		QTest::newRow("upload") << true;
		QTest::newRow("download") << false;
	}
	void RunningWEDTests::uploadThatCannotConnect()
	{
#if HAS_GATEWAY && LIN		// how many connections wait in the queue differs between systems
		QFETCH(bool, upload);
		const int server = socket(AF_INET, SOCK_STREAM, 0);
		vector<int> waiting;
		sockaddr_in at = {};
		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		socklen_t size = sizeof(at);
		QVERIFY(bind(server, (sockaddr *) &at, size) == 0 && listen(server, 0) == 0 && getsockname(server, (sockaddr *) &at, &size) == 0);
		for (int n = 0; n < 4; ++n)								// nobody accepts them, so the next one gets no answer
		{
			waiting.push_back(socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0));
			::connect(waiting.back(), (sockaddr *) &at, size);
		}
		auto timeouts = qScopeGuard([] { curl_http_get_file::set_timeouts(30, 180); });
		if (upload)	curl_http_get_file::set_timeouts(2, 60);
		else		curl_http_get_file::set_timeouts(60, 60, 2);
		const string body(1000, 'x');
		vector<char> answer;
		std::unique_ptr<curl_http_get_file> put(new curl_http_get_file("http://127.0.0.1:" + to_string(ntohs(at.sin_port)) + "/", nullptr, upload ? &body : nullptr, &answer, true));
		const bool done = QTest::qWaitFor([&] { return put->is_done(); }, 10000);
		close(server);											// before put goes, as that waits for its thread
		for (int s : waiting) close(s);
		QVERIFY(done);
		QCOMPARE(put->get_error(), int(CURLE_OPERATION_TIMEDOUT));
		bool uncertain = true;
		if (upload) QCOMPARE(WED_UploadErrorText(*put, uncertain), string("Upload failed: the Gateway could not be reached. (28)\n(Please check your internet connectivity.)"));
		QCOMPARE(uncertain, !upload);
#endif
	}

	void RunningWEDTests::downloadWithWrongSize()								// the server announces more than there is memory. That ended WED.
	{
#if HAS_GATEWAY
		vector<char> data;
		curl_http_get_file get(sGateway->Url() + "huge", &data);
		QVERIFY(QTest::qWaitFor([&] { return get.is_done(); }, 20000));
		QVERIFY(!get.is_ok());
		QCOMPARE(get.get_error(), int(CURLE_PARTIAL_FILE));
		get.get_error_data(data);
		QCOMPARE(string(data.begin(), data.end()), string("not much"));
#endif
	}

	void RunningWEDTests::fakeGateway()
	{
#if HAS_GATEWAY
		auto get = [](const char * path, string& answer) -> int			// 0 or an error
		{
			vector<char> data;
			curl_http_get_file get(sGateway->Url() + path, &data);
			if (!QTest::qWaitFor([&] { return get.is_done(); }, 20000)) return -1;
			const int error = get.is_ok() ? 0 : get.get_error();
			if (error) get.get_error_data(data);
			answer.assign(data.begin(), data.end());
			return error;
		};
		string answer;
		QCOMPARE(get("file", answer), 0);
		QCOMPARE(answer.size(), size_t(1000));
		QCOMPARE(get("status/503", answer), 503);
		QCOMPARE(answer, string("test"));
		QCOMPARE(get("airport/NONE", answer), 404);
		QCOMPARE(answer, string("No scenery found"));
		QCOMPARE(get("airports", answer), 0);
		Json::Value root;
		QVERIFY(Json::Reader().parse(answer, root));
		QCOMPARE(root["airports"].size(), Json::ArrayIndex(41016));
		QCOMPARE(root["airports"][7]["AirportCode"].asString(), string("X00007"));
		QCOMPARE(sGateway->Requests().back(), string("GET /airports"));

		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		const string request(300000, 'u');								// large enough for more than one piece
		vector<char> data;
		string error;
		const size_t before = sGateway->Uploads().size();
		sGateway->hold = true;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(request, &data, error));
		QVERIFY(put && error.empty());
		QTRY_COMPARE(sGateway->Uploads().size(), before + 1);
		QTest::qWait(100);
		QVERIFY(!put->is_done());
		sGateway->hold = false;
		QTRY_VERIFY(put->is_done());
		QVERIFY(put->is_ok());
		QCOMPARE(string(data.begin(), data.end()), string("{\"sceneryId\": 4711}"));
		QVERIFY(sGateway->Uploads().back() == request);
		QCOMPARE(sGateway->Requests().back(), string("PUT /scenery"));
		sGateway->upload_status = 500;
		put.reset(WED_SendToGateway(request, &data, error));
		QTRY_VERIFY(put->is_done());
		QVERIFY(!put->is_ok());
		QCOMPARE(put->get_error(), 500);
#endif
	}

	void RunningWEDTests::downloadStates()
	{
#if HAS_GATEWAY
		WED_Download box;
		box.show();
		QLabel * text = box.findChild<QLabel *>("text");
		QProgressBar * bar = box.findChild<QProgressBar *>("bar");
		QVERIFY(text && bar);
		int done = 0, failed = 0;
		box.failed = [&] { ++failed; };
		auto start = [&](const string& path) { box.Start(TestRequest(path), "test", [&](const string&) { ++done; }); };
		start("file");										// through the real cache and server
		QCOMPARE(done, 0);									// not from inside Start
		QTRY_COMPARE(done, 1);
		start("status/500");
		QTRY_COMPARE(failed, 1);
		QTRY_VERIFY(text->text().contains("500") && text->text().contains("wait"));		// the reason stays, with the countdown

		vector<WED_file_cache_response> script;				// the cache's answers, the last one again and again
		size_t asked = 0;
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return script[std::min(asked++, script.size() - 1)]; };
		auto play = [&](vector<WED_file_cache_response> s) { script = s; asked = 0; done = failed = 0; start("x"); };
		const WED_file_cache_response loading = Loading(40), ok(-1, "", cache_error_type_none, "/x", cache_status_available),
			error(0, "broken", cache_error_type_server_side, "", cache_status_error), cooling(-1, "please wait: 5", cache_error_type_none, "", cache_status_cooling),
			unsaved(100, "could not be saved", cache_error_type_disk_write, "/x", cache_status_available);
		play({ loading, error, cooling, cooling, loading, ok });			// the next try by itself
		QTRY_COMPARE(done, 1);
		QCOMPARE(failed, 1);
		play({ unsaved });									// "available", but there is no whole file
		QTRY_COMPARE(failed, 1);
		QTest::qWait(300);
		QVERIFY(done == 0 && asked == 1);					// this one doesn't try again
		QVERIFY(text->text().contains("could not be saved"));
		play({ WED_file_cache_response(100, string(300, 'x') + " could not be saved, check it", cache_error_type_disk_write, "/x", cache_status_available) });
		QTRY_COMPARE(failed, 1);
		QVERIFY(text->text().endsWith("check it"));			// only a server's text is cut
		play({ WED_file_cache_response(0, string(300, 'x') + " end", cache_error_type_server_side, "", cache_status_error) });
		QTRY_COMPARE(failed, 1);
		QVERIFY(!text->text().contains("end"));

		QTemporaryFile log;									// what is wrong is in the log, without a password that is in the address
		QVERIFY(log.open());
		FILE * wed_log = std::exchange(gLogFile, fopen(log.fileName().toUtf8().constData(), "w"));
		script = { error, cooling };
		asked = done = failed = 0;
		box.Start(WED_file_cache_request(cache_domain_airports_json, "test", "http://tester:not-a-password@127.0.0.1/list?key=1"), "test", [](const string&) { });
		const bool twice = QTest::qWaitFor([&] { return asked > 2; });
		fclose(std::exchange(gLogFile, wed_log));
		QVERIFY(twice);
		QCOMPARE(log.readAll().replace("\r\n", "\n"), QByteArray("E/DL http://127.0.0.1/list: broken\n"));

		play({ loading });
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 100 && bar->value() == 40);
		play({ Loading(-1234) });							// the size isn't known
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 0 && text->text().contains("1234 kB"));
		play({ Loading(-1) });								// nothing has arrived yet
		QTRY_VERIFY(asked);
		QVERIFY(bar->isVisible() && bar->maximum() == 0);
		QCOMPARE(text->text(), QString("Downloading test..."));
		box.ShowText("<b>that's all</b>");
		const size_t before = asked;
		QTest::qWait(300);
		QCOMPARE(asked, before);
		QVERIFY(!bar->isVisible() && text->text() == "<b>that's all</b>" && text->textFormat() == Qt::PlainText);

		play({ loading });
		QTest::qWait(150);
		box.hide();
		script = { ok };
		QTest::qWait(300);
		QCOMPARE(done, 0);
#endif
	}

	// They may do what they like with the widget, and what was started before must be forgotten then
	void RunningWEDTests::downloadCallbacks()
	{
#if HAS_GATEWAY
		const WED_file_cache_response ok(-1, "", cache_error_type_none, "/x", cache_status_available),
			error(0, "broken", cache_error_type_server_side, "", cache_status_error);
		QStringList log;
		string asked;
		bool fails = false;
		WED_Download::sAsk = [&](const WED_file_cache_request& r) { asked = r.in_url; return fails ? error : ok; };
		auto note = [&](const char * what) { return [&log, what](const string&) { log << what; }; };
		QPointer<WED_Download> box = new WED_Download;
		box->show();

		box->Start(TestRequest("one"), "one", [&](const string&) { log << "one"; box->Start(TestRequest("two"), "two", note("two")); });
		QTRY_COMPARE(log, (QStringList { "one", "two" }));
		QCOMPARE(asked, sGateway->Url() + "two");

		log.clear();
		box->Start(TestRequest("old"), "old", note("old"));		// a second one before the first question
		box->Start(TestRequest("new"), "new", note("new"));
		QTest::qWait(300);
		QCOMPARE(log, QStringList("new"));

		log.clear();
		asked.clear();
		box->Start(TestRequest("one"), "one", note("one"));
		box->Stop();
		QTest::qWait(300);
		QVERIFY(log.isEmpty() && asked.empty());

		fails = true;
		box->failed = [&] { log << "failed"; fails = false; box->Start(TestRequest("next"), "next", note("next")); };
		box->Start(TestRequest("one"), "one", note("one"));
		QTRY_COMPARE(log, (QStringList { "failed", "next" }));

		log.clear();
		fails = true;
		box->failed = [&, why = QString("deleted")] { delete box; log << why; };		// why is gone if the function went with the widget
		box->Start(TestRequest("one"), "one", note("one"));
		QTRY_COMPARE(log, QStringList("deleted"));
		QVERIFY(!box);

		log.clear();
		fails = false;
		box = new WED_Download;
		box->show();
		box->Start(TestRequest("one"), "one", [&, why = QString("deleted")](const string&) { delete box; log << why; });
		QTRY_COMPARE(log, QStringList("deleted"));
		QTest::qWait(300);
		QVERIFY(!box && log.size() == 1);
#endif
	}

	void RunningWEDTests::updateMetadata()
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		auto apt = [&] { return WED_GetCurrentAirport(doc.d); };	// not kept across the undo
		const int undos = CountUndos(doc);
		WED_DoUpdateMetadata(doc.d);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && dialog->isModal());
		QTRY_VERIFY(dialog->findChild<QLabel *>("text")->text().contains("updated"));
		QCOMPARE(apt()->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
		QCOMPARE(CountUndos(doc), undos + 1);
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataCity));
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));

		SELECT_AIRPORT(doc, "XNONE");						// not in the CSV
		const int before = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		WED_DoUpdateMetadata(doc.d);
		dialog = ShownDialog();
		QVERIFY(dialog);
		QTRY_COMPARE(dialog->findChild<QLabel *>("text")->text(), QString("There is no metadata for XNONE. Check the Airport ID and the ICAO and FAA codes."));
		QCOMPARE(CountUndos(doc), before);
		QCOMPARE(doc.d->GetArchive()->IsDirty(), dirty);
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));
		QTest::keyClick(dialog, Qt::Key_Return);			// the one button
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::updateMetadataTwice()										// the second time nothing is missing, so nothing changes and Redo stays
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		auto update = [&](const QString& says)
		{
			WED_DoUpdateMetadata(doc.d);
			QPointer<QDialog> dialog = ShownDialog();
			QVERIFY(dialog);
			QLabel * text = dialog->findChild<QLabel *>("text");
			QTRY_VERIFY2(text->text().contains(says), qPrintable(text->text()));
			delete dialog;
		};
		update("was updated");
		if (QTest::currentTestFailed()) return;
		doc.Select("Tower");
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.d->GetUndoMgr()->HasRedo());
		const string before = doc.Content();
		const int undos = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		update("Nothing was missing");
		QVERIFY(doc.Content() == before && CountUndos(doc) == undos && doc.d->GetArchive()->IsDirty() == dirty);
		QVERIFY(doc.d->GetUndoMgr()->HasRedo());
#endif
	}

	void RunningWEDTests::updateMetadataFails_data()
	{
		QTest::addColumn<QString>("what");
		QTest::addColumn<QString>("says");
		QTest::newRow("no network") << "network" << "broken";
		QTest::newRow("long answer") << "long" << "Error Code 500: xxx";
		QTest::newRow("not a CSV") << "html" << "can't be read";
		QTest::newRow("not a CSV, one line each") << "html lines" << "can't be read";
		QTest::newRow("no Airport ID") << "no ID" << "no metadata for this airport.";
		QTest::newRow("empty") << "empty" << "can't be read";
		QTest::newRow("no file") << "none" << "can't be read";
		QTest::newRow("airport deleted") << "deleted" << "The airport is gone.";
	}
	void RunningWEDTests::updateMetadataFails()										// the document stays as it is
	{
#if HAS_GATEWAY
		QFETCH(QString, what);
		QFETCH(QString, says);
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, what == "no ID" ? "" : "XTST");
		QTemporaryDir dir;
		const string path = dir.filePath("answer.csv").toStdString();
		QFile file(QString::fromStdString(path));
		if (what != "none")
		{
			QVERIFY(file.open(QIODevice::WriteOnly));
			if (what == "html") file.write("<html>\r\n<body>Log in to this network</body>\r\n</html>\r\n");
			if (what == "html lines") file.write("<html>\n<body>XTST</body>\n</html>\n");
			if (what == "deleted" || what == "no ID") file.write("airport_id,city\nXTST,Testville\n");
			file.close();
		}
		bool wait = true;
		WED_Download::sAsk = [&](const WED_file_cache_request&)
		{
			if (wait) return Loading(10);
			if (what == "long") return WED_file_cache_response(0, "Error Code 500: " + string(5000, 'x'), cache_error_type_server_side, "", cache_status_error);
			if (what == "network") return WED_file_cache_response(0, "broken", cache_error_type_client_side, "", cache_status_error);
			return WED_file_cache_response(-1, "", cache_error_type_none, path, cache_status_available);
		};
		WED_DoUpdateMetadata(doc.d);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		if (what == "deleted")
		{
			WED_DoClear(doc.d);
			QVERIFY(!doc.Find("Tower"));
		}
		const string before = doc.Content();
		const int undos = CountUndos(doc), dirty = doc.d->GetArchive()->IsDirty();
		wait = false;
		QTRY_VERIFY2(dialog->findChild<QLabel *>("text")->text().contains(says), qPrintable(dialog->findChild<QLabel *>("text")->text()));
		QVERIFY(doc.Content() == before && CountUndos(doc) == undos && doc.d->GetArchive()->IsDirty() == dirty);
		QTest::qWait(300);											// on Wayland the system can still take a new size back
		QLabel * text = dialog->findChild<QLabel *>("text");
		QCOMPARE(dialog->findChild<QPushButton *>()->text(), QString("Close"));
		QVERIFY(text->height() >= text->heightForWidth(text->width()));		// nothing is cut
		QVERIFY(text->width() >= text->minimumSizeHint().width());			// not the longest word either
		if (says == "can't be read") QVERIFY(!file.exists());				// so the next try gets a new one
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::updateMetadataKeepsTypedText()								// the new rows of the table would throw it away
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		string name;
		WED_GetCurrentAirport(doc.d)->GetName(name);
		EditName(doc, name.c_str());
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		gApplication->MenuPicked(doc.w, wed_UpdateMetadata);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		QTRY_VERIFY(dialog->findChild<QLabel *>("text")->text().contains("updated"));
		WED_GetCurrentAirport(doc.d)->GetName(name);
		QCOMPARE(name, string("Typed"));
#endif
	}

	void RunningWEDTests::updateMetadataOfAnotherAirport()							// only MCP can do this while the dialog is open
	{
#if HAS_GATEWAY
		Doc docs[2] = { NewDoc(), NewDoc() };
		for (Doc& d : docs) { Front(d); FILL(d); }
		SELECT_AIRPORT(docs[0], "XTST");
		SELECT_AIRPORT(docs[1], "XGWA");
		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		WED_DoUpdateMetadata(docs[0].d);
		QPointer<QDialog> first = ShownDialog();
		QVERIFY(first);
		WED_Download::sAsk = nullptr;
		WED_DoUpdateMetadata(docs[1].d);
		QVERIFY(!first && ShownDialog());
		QTRY_VERIFY(ShownDialog()->findChild<QLabel *>("text")->text().contains("XGWA was updated"));
		QCOMPARE(WED_GetCurrentAirport(docs[1].d)->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(!WED_GetCurrentAirport(docs[0].d)->ContainsMetaDataKey(wed_AddMetaDataCity));
#endif
	}

	void RunningWEDTests::gatewayAnswers()
	{
#if HAS_GATEWAY
		auto get = [](const string& path, string& answer)
		{
			vector<char> data;
			curl_http_get_file get(sGateway->Url() + path, &data);
			QTRY_VERIFY_WITH_TIMEOUT(get.is_done(), 20000);
			answer.assign(data.begin(), data.end());
		};
		string answer, error;
		vector<GatewayAirport> airports;
		get("airports", answer);
		QVERIFY2(WED_ReadGatewayAirports(answer, airports, error), error.c_str());
		QCOMPARE(airports.size(), size_t(41016));
		auto airport = [&](const char * id)
		{
			for (const GatewayAirport& a : airports) if (a.icao == id) return a;
			return GatewayAirport();
		};
		QCOMPARE(airports[7].icao, string("X00007"));
		QCOMPARE(airports[7].name, string("Test Field 7"));
		QCOMPARE(airports[7].scenery_id, 100007);
		QVERIFY(airports[7].codes.empty() && airports[7].date.empty() && airports[7].artist.empty() && !airports[7].has_accepted);
		QCOMPARE(airport("XGWA").codes, string("XGWA,GWA"));
		QCOMPARE(airport("XGWA").date, string("2030-01-01"));
		QCOMPARE(airport("XGWA").artist, string("Tester 7"));
		QCOMPARE(airport("XGWN").icao, string("XGWN"));
		QCOMPARE(airport("XGWN").scenery_id, 0);				// null
		QCOMPARE(airport("XGWD").icao, string("XGWD"));
		QCOMPARE(airport("XGWD").scenery_id, 0);				// deprecated
		QCOMPARE(airport("XGWD").date, string("Indefinitely"));
		QCOMPARE(airport("XGWC").scenery_id, 95100);
		QVERIFY(airport("XGWC").has_accepted && !airport("XGWB").has_accepted);
		{
			gModeratorMode = 1;
			auto back = qScopeGuard([] { gModeratorMode = 0; });
			QVERIFY(WED_ReadGatewayAirports(answer, airports, error));
		}
		QVERIFY(airport("XGWA").date.empty() && airport("XGWA").artist.empty());
		QCOMPARE(airport("XGWD").scenery_id, 95200);
		QCOMPARE(airport("XGWC").scenery_id, 0);				// the dialog looks for the accepted one

		vector<GatewayVersion> versions;
		get("airport/XGWA", answer);
		QVERIFY2(WED_ReadGatewayVersions(answer, versions, error), error.c_str());
		QCOMPARE(versions.size(), size_t(2));					// 94999 was only uploaded
		QCOMPARE(versions[0].scenery_id, 95000);
		QCOMPARE(versions[0].parent_id, 0);
		QCOMPARE(versions[0].status, string("Declined"));
		QCOMPARE(versions[0].accepted, string("2019-05-07"));
		QVERIFY(versions[0].artist_comments.empty() && versions[0].moderator_comments == "Runway is missing");
		QCOMPARE(versions[1].scenery_id, 95001);
		QCOMPARE(versions[1].parent_id, 95000);
		QCOMPARE(versions[1].user, string("Tester 1"));
		QCOMPARE(versions[1].status, string("Recommended"));
		QCOMPARE(versions[1].uploaded, string("2021-11-25 05:19"));
		QCOMPARE(versions[1].artist_comments, string("First line\nsecond <b>line</b>"));

		get("airport/XGWF", answer);
		QVERIFY2(WED_ReadGatewayVersions(answer, versions, error), error.c_str());
		QCOMPARE(versions.size(), size_t(2));
		QCOMPARE(versions[0].scenery_id, 95301);				// accepted, but without a date
		QCOMPARE(versions[0].status, string("Accepted"));
		QVERIFY(versions[0].accepted.empty());

		GatewayPack pack;
		get("scenery/95001", answer);
		QVERIFY2(WED_ReadGatewayPack(answer, pack, error), error.c_str());
		QCOMPARE(pack.icao, string("XGWA"));
		QCOMPARE(pack.scenery_id, 95001);
		QCOMPARE(string(pack.zip.data(), 2), string("PK"));
		QVERIFY(QByteArray(pack.zip.data(), pack.zip.size()).toBase64().toStdString() == answer.substr(answer.find("UEsD"), answer.rfind("\"}}") - answer.find("UEsD")));

		QVERIFY(WED_ReadGatewayVersions("{\"airport\": {\"scenery\": [{\"sceneryId\": 5, \"dateAccepted\": \"soon\", \"dateUploaded\": \"2021\"}]}}", versions, error));	// short dates
		QCOMPARE(versions[0].uploaded, string("2021"));
		QVERIFY(WED_ReadGatewayAirports("{\"airports\": []}", airports, error) && airports.empty());
		QVERIFY(WED_ReadGatewayVersions("{\"airport\": {\"scenery\": []}}", versions, error) && versions.empty());

		QVERIFY(WED_ReadGatewayAirports("{\"airports\": [{\"AirportCode\": \"A-1\"}, {\"AirportCode\": \"../../X\"}, {\"AirportCode\": \"..\"}, {\"AirportCode\": \".\"}, {\"AirportCode\": \"a\\\\b\"}, "
			"{\"AirportCode\": \"C:\"}, {\"AirportCode\": \"\"}, {\"AirportCode\": null}, {\"AirportCode\": \"X\\nY\"}, {\"AirportCode\": \"B2\"}]}", airports, error));
		QCOMPARE(airports.size(), size_t(2));					// the others would become a bad name of a folder or a file
		QVERIFY(airports[0].icao == "A-1" && airports[1].icao == "B2");

		const string deep(100000, '[');
		QStringList bad { "", " ", "[]", "{}", "null", "5", "\"text\"", "No scenery found", "<html>", QString::fromStdString(deep), QString::fromStdString(answer.substr(0, 200)) };
		const QStringList airports_bad { "{\"airports\": null}", "{\"airports\": {}}", "{\"airports\": [5]}", "{\"airports\": [null]}", "{\"airports\": [[]]}",
			"{\"airports\": [{\"AcceptedSceneryCount\": \"many\"}]}", "{\"airports\": [{\"AirportCode\": {}}]}", "{\"airports\": [{\"RecommendedSceneryId\": []}]}",
			"{\"airports\": [{\"RecommendedSceneryId\": 1e30}]}", "{\"airports\": [{\"metadata\": 5}]}", "{\"airports\": [{\"metadata\": {\"icao_code\": []}}]}" };
		const QStringList versions_bad { "{\"airport\": null}", "{\"airport\": []}", "{\"airport\": {}}", "{\"airport\": {\"scenery\": null}}", "{\"airport\": {\"scenery\": 5}}",
			"{\"airport\": {\"scenery\": [5]}}", "{\"airport\": {\"scenery\": [{\"sceneryId\": \"x\", \"dateAccepted\": \"2020\"}]}}",
			"{\"airport\": {\"scenery\": [{\"dateAccepted\": {}}]}}" };
		const QStringList pack_bad { "{\"scenery\": null}", "{\"scenery\": []}", "{\"scenery\": {}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": null}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": \"\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": \"...\"}}", "{\"scenery\": {\"sceneryId\": 5, \"icao\": \"X\", \"masterZipBlob\": []}}",
			"{\"scenery\": {\"sceneryId\": {}, \"icao\": \"X\", \"masterZipBlob\": \"UEsD\"}}", "{\"scenery\": {\"sceneryId\": null, \"icao\": \"X\", \"masterZipBlob\": \"UEsD\"}}",
			"{\"scenery\": {\"sceneryId\": 5, \"icao\": [], \"masterZipBlob\": \"UEsD\"}}" };
		auto refused = [&](const QStringList& texts, std::function<bool(const string&)> read)
		{
			for (const QString& text : texts)
			{
				error.clear();
				QVERIFY2(!read(text.toStdString()) && !error.empty(), qPrintable(text.left(100)));
			}
		};
		refused(bad + airports_bad, [&](const string& text) { return WED_ReadGatewayAirports(text, airports, error); });
		refused(bad + versions_bad, [&](const string& text) { return WED_ReadGatewayVersions(text, versions, error); });
		refused(bad + pack_bad,		[&](const string& text) { return WED_ReadGatewayPack(text, pack, error); });
#endif
	}

	void RunningWEDTests::gatewayUploadRequest()
	{
#if HAS_GATEWAY
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1100;							// after it, as opening a document sets it from the prefs
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		const QString other = QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")) + "Earth nav data/+50+000/";
		QVERIFY(QDir().mkpath(other));
		QFile dsf(other + "+51+000.dsf");							// from an export of the whole package
		QVERIFY(dsf.open(QIODevice::WriteOnly) && dsf.write("exported before") > 0);
		dsf.close();
		doc.d->WriteStringPref("export/last", "+50+000/+51+000.dsf", IDocPrefs::pref_type_doc);
		doc.d->Save();
		const State before(doc);
		QVERIFY(!before.changed);

		FILE * log = std::exchange(gLogFile, tmpfile());			// WED's log from here on
		auto log_back = qScopeGuard([&] { fclose(gLogFile); gLogFile = log; });
		GatewayUpload upload = { "tester", "not-a-password", "First line\nZ\303\274rich, caf\303\251" };
		string error;
		sConfirmAnswer = 1;
		QVERIFY2(WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error) == upload_ready, error.c_str());
		QVERIFY(error.empty() && sAlerts.isEmpty() && upload.problem_ids.empty());
		QCOMPARE(sConfirms.size(), 1);
		QVERIFY(!sConfirmInCommand[0]);

		const State after(doc);
		QCOMPARE(after.target, before.target);
		QVERIFY(after.selection == before.selection);
		QVERIFY(after.files == before.files);						// so no temporary folder, no zip, and the DSF is still there
		QCOMPARE(after.undos.size(), before.undos.size() + 1);
		QVERIFY(after.changed);
		QCOMPARE(apt->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));

		Json::Value root;
		QVERIFY(Json::Reader().parse(upload.request, root));
		const Json::Value& scenery = root["scenery"];
		QCOMPARE(scenery["icao"].asString(), string("XTST"));
		QCOMPARE(scenery["aptName"].asString(), string("Test Airport"));
		QCOMPARE(scenery["parentId"].asString(), string("7"));
		QCOMPARE(scenery["userId"].asString(), string("tester"));
		QCOMPARE(scenery["password"].asString(), string("not-a-password"));
		QCOMPARE(scenery["artistComments"].asString(), upload.comment);
		QCOMPARE(scenery["type"].asString(), string("3D"));
		QCOMPARE(scenery["features"].asString(), string());
		QCOMPARE(scenery["clientVersion"].asInt(), WED_VERSION_NUMERIC);
		QCOMPARE(scenery["additionalMetadata"]["city"].asString(), string("Testville"));
		QVERIFY(fabs(scenery["latitude"].asDouble() - 42.0) < 0.001 && fabs(scenery["longitude"].asDouble() + 71.0) < 0.001);

		const map<string, QByteArray> files = Unzip(QByteArray::fromBase64(QByteArray::fromStdString(scenery["masterZipBlob"].asString())));
		QCOMPARE(Names(files), QStringList({ "XTST.dat", "XTST.txt", "XTST_Scenery_Pack.zip" }));
		QVERIFY(files.at("XTST.dat").contains("1302 city Testville"));
		QVERIFY(files.at("XTST.txt").contains("OBJECT_DEF lib/test/shed.obj"));
		const map<string, QByteArray> pack = Unzip(files.at("XTST_Scenery_Pack.zip"));
		QCOMPARE(Names(pack), QStringList({ "XTST_Scenery_Pack/COPYING", "XTST_Scenery_Pack/Earth nav data/+40-080/+42-071.dsf",
			"XTST_Scenery_Pack/Earth nav data/+40-080/+42-072.dsf", "XTST_Scenery_Pack/Earth nav data/apt.dat", "XTST_Scenery_Pack/README.txt" }));
		QVERIFY(pack.at("XTST_Scenery_Pack/COPYING").contains("GNU GENERAL PUBLIC LICENSE"));
		QVERIFY(QByteArray(pack.at("XTST_Scenery_Pack/README.txt")).replace("\r\n", "\n").contains(QByteArray::fromStdString("Authors Comments:\n\n" + upload.comment + "\n")));
		QVERIFY(pack.at("XTST_Scenery_Pack/Earth nav data/apt.dat").contains("1302 city Testville"));

		const size_t uploads = sGateway->Uploads().size();
		vector<char> answer;
		std::unique_ptr<curl_http_get_file> put(WED_SendToGateway(upload.request, &answer, error));
		QVERIFY(put);
		QTRY_VERIFY(put->is_done());
		QVERIFY(put->is_ok());
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QVERIFY(sGateway->Uploads().back() == upload.request);
		QCOMPARE(WED_ReadUploadAnswer(answer, error), 4711);
		put.reset();												// its thread writes to the log
		string logged(ftell(gLogFile), 0);
		rewind(gLogFile);
		QCOMPARE(fread(&logged[0], 1, logged.size(), gLogFile), logged.size());
		QVERIFY(logged.find("Testville") != string::npos && logged.find("PUT /scenery") != string::npos);
		QVERIFY(logged.find("not-a-password") == string::npos);

		QVERIFY(WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error) == upload_ready);		// now no metadata is missing
		QVERIFY(State(doc).undos == after.undos);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!apt->ContainsMetaDataKey(wed_AddMetaDataCity));
		QVERIFY(doc.Content() == before.content && !doc.d->IsDirty());
#endif
	}

	void RunningWEDTests::metadataRowLongerThanTheHeader()						// a comma too many in the list
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		apt->StartOperation("Metadata");
		const bool found = fill_in_airport_metadata_defaults(*apt, CSVParser::CSVTable({ "airport_id", "city" }, { { "XTST", "Testville", "more", string(100, 'x'), "and more" } }));
		apt->CommitOperation();
		QVERIFY(found);
		QCOMPARE(apt->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
#endif
	}

	void RunningWEDTests::gatewayUploadStops_data()
	{
		QTest::addColumn<int>("result");
		QTest::addColumn<QString>("says");							// the alert after a cancelled one, else the error
#if HAS_GATEWAY
		QTest::newRow("warning") << int(upload_cancelled) << "";
		QTest::newRow("error") << int(upload_cancelled) << "due to validation errors";
		QTest::newRow("hidden") << int(upload_failed) << "Unhide it";
		QTest::newRow("not allowed") << int(upload_failed) << "http://127.0.0.2:1/";
#if !IBM
		QTest::newRow("no folder") << int(upload_failed) << "Could not create a folder";
		QTest::newRow("disk full") << int(upload_failed) << "XTST.txt";
#endif
		QTest::newRow("no zip") << int(upload_failed) << "XTST_gateway_upload.zip";
		QTest::newRow("facade out of its tile") << int(upload_failed) << "Long wall";
#endif
	}
	void RunningWEDTests::gatewayUploadStops()
	{
#if HAS_GATEWAY
		QFETCH(int, result);
		QFETCH(QString, says);
		const string how = QTest::currentDataTag();
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		gExportTarget = wet_xplane_1100;
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		const QString package = QString::fromStdString(gPackageMgr->ComputePath(doc.name, ""));
		if (how == "error")
		{
			apt->StartOperation("Name");
			apt->SetName("");
			apt->CommitOperation();
		}
		if (how == "facade out of its tile") QCOMPARE(AddTo(apt, kFacadeOutOfTile), string());
		if (how == "hidden")
		{
			apt->StartOperation("Hide");
			SetHidden(apt);
			apt->CommitOperation();
		}
		if (how == "no zip") QVERIFY(QDir(package).mkdir("XTST_gateway_upload.zip"));		// so there can't be a file with this name
		const bool refused = how == "not allowed" || how == "hidden";		// before anything else
		sConfirmAnswer = how != "warning";
		doc.d->Save();
		const State before(doc);
		QVERIFY(!before.changed);
		const size_t uploads = sGateway->Uploads().size();

		GatewayUpload upload = { "tester", "not-a-password", "" };
		upload.request = "old";
		string error;
		int got = -1;
		auto make = [&] { got = WED_MakeGatewayUpload(doc.d, apt, Metadata(), upload, error); };
		if (how == "not allowed")
		{
			CmdLine * args = const_cast<CmdLine *>(&gApplication->args);
			const CmdLine own(*args);
			const char * others[] = { "WED", "--prefs=p", "--gateway_api_url=http://127.0.0.2:1/" };		// closed, and still this computer
			std::destroy_at(args);
			std::construct_at(args, 3, others);
			make();
			std::destroy_at(args);
			std::construct_at(args, own);
		}
#if !IBM
		else if (how == "no folder" || how == "disk full")
		{
			FailingDisk failing(how == "disk full" ? "full" : "read-only folder", { package });
			if (failing.root) QSKIP("This user can write to read-only folders");
			make();
		}
#endif
		else make();

		QCOMPARE(got, result);
		const QString said = got == upload_cancelled ? sAlerts.join('|') : QString::fromStdString(error);
		QVERIFY2(says.isEmpty() ? said.isEmpty() : said.contains(says), qPrintable(said));
		QVERIFY(upload.request.empty() && upload.problem_ids.empty());
		QCOMPARE(sAlerts.size(), int(how == "error"));
		QCOMPARE(sConfirms.size(), int(how != "error" && !refused));
		for (bool in_command : sConfirmInCommand) QVERIFY(!in_command);
		QCOMPARE(sGateway->Uploads().size(), uploads);

		const State after(doc);
		QCOMPARE(after.target, result == upload_cancelled ? int(wet_gateway) : before.target);
		QVERIFY(after.selection == before.selection);
		QVERIFY(after.files == before.files);
		const bool filled = !refused;								// the metadata is a step of its own, and stays
		QCOMPARE(after.undos.size(), before.undos.size() + filled);
		QCOMPARE(apt->ContainsMetaDataKey(wed_AddMetaDataCity), filled);
		QCOMPARE(after.changed, filled);
		if (filled) doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before.content && !doc.d->IsDirty());
#endif
	}

	void RunningWEDTests::gatewayUploadAnswers()
	{
#if HAS_GATEWAY
		auto read = [](const string& text, string& error) { return WED_ReadUploadAnswer(vector<char>(text.begin(), text.end()), error); };
		string error;
		QCOMPARE(read("{\"sceneryId\": 9}", error), 9);
		QVERIFY(error.empty());
		const string deep(100000, '[');
		for (const string& bad : { string(), string("<html>Sorry</html>"), string("[]"), string("5"), string("null"), string("{}"), string("{\"scenery\": 9}"), string("{\"sceneryId\": null}"),
			string("{\"sceneryId\": \"many\"}"), string("{\"sceneryId\": []}"), string("{\"sceneryId\": 0}"), string("{\"sceneryId\": 1e30}"), deep })
		{
			error.clear();
			QVERIFY2(read(bad, error) == -1, bad.substr(0, 100).c_str());
			QVERIFY2(error.find("may have arrived") != string::npos, bad.substr(0, 100).c_str());
		}
#endif
	}

	void RunningWEDTests::gatewayUploadErrors_data()									// uploadTimeouts and uploadThatCannotConnect have the other ones
	{
		QTest::addColumn<QString>("url");							// if it isn't the fake one
		QTest::addColumn<int>("status");
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("uncertain");
		QTest::newRow("400") << "" << 400 << "error 400.\nThe password is wrong" << false;
		QTest::newRow("499") << "" << 499 << "error 499." << false;
		QTest::newRow("500") << "" << 500 << "error 500.\nThe password is wrong" << true;
		QTest::newRow("503") << "" << 503 << "error 503." << true;
		QTest::newRow("301") << "" << 301 << "error 301." << true;
		QTest::newRow("303, then 404") << "" << 303 << "error 404." << true;		// follows it; the body has arrived by then
		QTest::newRow("nobody there") << "http://127.0.0.1:1/" << 0 << "(7)\n(Please check your internet connectivity.)" << false;
		QTest::newRow("no certificate") << "https" << 0 << "(35)" << false;
	}
	void RunningWEDTests::gatewayUploadErrors()
	{
#if HAS_GATEWAY
		QFETCH(QString, url);
		QFETCH(int, status);
		QFETCH(QString, says);
		QFETCH(bool, uncertain);
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		if (status) sGateway->upload_status = status;
		const bool follows = QString(QTest::currentDataTag()).contains("then");		// as with the real Gateway; WED doesn't for this computer
		std::optional<FakeGateway> other;
		if (follows) other.emplace();
		sGateway->SetUploadAnswer("The password is wrong", follows ? other->Url() + "nothing" : string());
		const size_t uploads = sGateway->Uploads().size();
		const string to = url.isEmpty() ? sGateway->Url() : url == "https" ? "https" + sGateway->Url().substr(4) : url.toStdString();
		QVERIFY(to.find("://127.0.0.1:") != string::npos);
		const string body(1000, 'x');
		vector<char> answer;
		curl_http_get_file put(to + "scenery", nullptr, &body, &answer, !follows);
		QTRY_VERIFY(put.is_done());
		QVERIFY(!put.is_ok());
		if (follows)
		{
			QCOMPARE(sGateway->Uploads().size(), uploads + 1);
			QCOMPARE(other->Requests(), vector<string>({ "GET /nothing" }));
		}
		bool may_have_arrived = !uncertain;
		const QString text = QString::fromStdString(WED_UploadErrorText(put, may_have_arrived));
		QVERIFY2(text.contains(says), qPrintable(text));
		QCOMPARE(may_have_arrived, uncertain);
		QCOMPARE(text.contains("may have arrived"), uncertain);
#endif
	}

	void RunningWEDTests::gatewayExportKeepsOtherDSFs_data()
	{
		QTest::addColumn<QString>("to");						// after the package's folder; "link" is a link to it
		QTest::addColumn<bool>("own");
		QTest::newRow("temporary folder") << "tempAbCdEf/XTST_Scenery_Pack/" << false;		// as the upload does it
		QTest::newRow("the package") << "" << true;
		// These lead to the package too, but nobody exports it by such a path. In doubt the files stay.
		QTest::newRow("another spelling") << "./" << false;
#if !IBM
		QTest::newRow("a link") << "link" << false;
#endif
	}
	void RunningWEDTests::gatewayExportKeepsOtherDSFs()
	{
		QFETCH(QString, to);
		QFETCH(bool, own);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		gExportTarget = wet_latest_xplane;						// as the upload sets it
		string package;
		doc.d->LookupPath(package);
		const QString nav = QString::fromStdString(package) + "Earth nav data/";
		const QStringList others { "+40+000/+41+002.dsf", "+50+000/+51+000.dsf" };
		for (const QString& f : others)
		{
			QVERIFY(QDir().mkpath(QFileInfo(nav + f).path()));
			QFile file(nav + f);
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write("exported before") > 0);
		}
		doc.d->WriteStringPref("export/last", others.join(' ').toStdString(), IDocPrefs::pref_type_doc);

		QTemporaryDir dir;
		string path = package + QDir::toNativeSeparators(to).toStdString();
		if (to == "link")
		{
			QVERIFY(QFile::link(QString::fromStdString(package), dir.filePath("link")));
			path = dir.filePath("link").toStdString() + DIR_STR;
		}
		set<WED_Thing *> problems;
		string error;
		QVERIFY(WED_ExportPackToPath(WED_GetCurrentAirport(doc.d), doc.d, path, problems, error));
		QVERIFY(sAlerts.isEmpty() && problems.empty());
		const QString tile = "+40-080/+42-071.dsf";
		QVERIFY(QFile::exists(QString::fromStdString(path) + "Earth nav data/" + tile));
		for (const QString& f : others) QCOMPARE(QFile::exists(nav + f), !own);			// the package's own export removes what is out of date
		QCOMPARE(QString::fromStdString(doc.d->ReadStringPref("export/last", "", IDocPrefs::pref_type_doc)), own ? tile : others.join(' '));
	}

	void RunningWEDTests::exportDeletesOnlyItsOwnDSFs()							// the names come from earth.wed.xml, which can be from anybody
	{
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		gExportTarget = wet_latest_xplane;
		string package;
		doc.d->LookupPath(package);
		const QString nav = QString::fromStdString(package) + "Earth nav data/", tile = "+40-080/+42-071.dsf";
		const QTemporaryDir other;
		auto write = [](const QString& path)
		{
			QFile file(path);
			return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.write("exported before") > 0;
		};
		const QStringList old { "+50+000/+51+000.dsf", "-60-180/-51-171.dsf", "+60+000\\+61+000.dsf" };		// WED 2.5.2 on Windows wrote backslashes
		QStringList stays { "../../" + QFileInfo(other.path()).fileName() + "/earth.wed.xml", "../notes.txt", "../+50+000/+51+000.dsf", "+50+000/../../b.dsf", "+50+000/readme.txt",
			"+50+000/+51+000.dsf.txt", "apt.txt", other.filePath("absolute.dsf") };
#if !IBM
		QVERIFY(QDir().mkpath(nav) && QFile::link(other.path(), nav + "+70+000"));
		stays << "+70+000/+71+000.dsf";
#endif
		QStringList files;
		for (QString f : old) files << nav + f.replace('\\', '/');
		for (const QString& f : stays) files << (QDir::isAbsolutePath(f) ? f : nav + f);
		for (const QString& f : files) QVERIFY2(write(f), qPrintable(f));
		doc.d->WriteStringPref("export/last", (stays + old + QStringList(QString(tile).replace('/', '\\'))).join(' ').toStdString(), IDocPrefs::pref_type_doc);

		set<WED_Thing *> problems;
		string error;
		QVERIFY2(WED_ExportPackToPath(WED_GetCurrentAirport(doc.d), doc.d, package, problems, error), error.c_str());
		QVERIFY(sAlerts.isEmpty() && problems.empty());
		QVERIFY(QFile::exists(nav + tile));
		for (qsizetype n = 0; n < files.size(); ++n) QVERIFY2(QFile::exists(files[n]) == (n >= old.size()), qPrintable(files[n]));
		QCOMPARE(QString::fromStdString(doc.d->ReadStringPref("export/last", "", IDocPrefs::pref_type_doc)), tile);
		QFile::remove(QDir::cleanPath(nav + stays[0]));
		QDir().rmdir(QFileInfo(QDir::cleanPath(nav + stays[0])).path());
	}

	void RunningWEDTests::gatewayPackImport_data()
	{
		QTest::addColumn<bool>("drop");
		QTest::newRow("without the zones of X-Plane 11") << true;
		QTest::newRow("with them") << false;
	}
	void RunningWEDTests::gatewayPackImport()
	{
#if HAS_GATEWAY
		QFETCH(bool, drop);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;							// after it, as opening a document sets it from the prefs
		const string before = doc.Content();
		const vector<GatewayPack> packs { MakePack("XGWA", 95001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41))), MakePack("XGWB", 88001, FakeGateway::Zip(FakeGateway::PackFiles("XGWB", 42, true))) };
		string error;
		QVERIFY2(ImportPacks(doc, packs, drop, error), error.c_str());
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));
		QCOMPARE(Airports(doc, true), QStringList("XGWB"));
		vector<WED_Airport *> apts;
		for (int n = 0; n < 2; ++n) apts.push_back(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(n)));
		QCOMPARE(WED_GetCurrentAirport(doc.d), apts[1]);
		QCOMPARE(apts[0]->GetSceneryID(), 95001);
		QCOMPARE(apts[1]->GetSceneryID(), 88001);
		QVERIFY(FindKind<WED_ObjPlacement>(apts[0]) && FindKind<WED_ObjPlacement>(apts[1]));
		QCOMPARE(apts[0]->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(FindKind<WED_ExclusionZone>(apts[0]));
		QCOMPARE(FindKind<WED_ExclusionZone>(apts[1]) == nullptr, drop);
		AptInfo_t info;
		apts[1]->Export(info);
		QCOMPARE(std::count(info.meta_data.begin(), info.meta_data.end(), make_pair(string("flatten"), string("1"))), drop ? 0 : 1);
		QCOMPARE(int(gExportTarget), int(wet_gateway));
		QVERIFY(sAlerts.isEmpty() && sQuestions.isEmpty());
		QCOMPARE(CountUndos(doc), 1);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);

		// Two versions of one airport
		set<int> groups, wanted;
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWA", 95000, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 43))) }, drop, Metadata(), groups, error));
		for (int n = 0; n < 2; ++n)
			for (int m = 0; m < WED_GetWorld(doc.d)->GetNthChild(n)->CountChildren(); ++m) wanted.insert(WED_GetWorld(doc.d)->GetNthChild(n)->GetNthChild(m)->GetID());
		QVERIFY(!groups.empty() && groups == wanted);
		doc.d->GetUndoMgr()->Undo();

		// Only what is there afterwards: the zones of the old pack can be gone
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[1] }, drop, Metadata(), groups, error));
		wanted.clear();
		for (int m = 0; m < WED_GetWorld(doc.d)->GetNthChild(0)->CountChildren(); ++m) wanted.insert(WED_GetWorld(doc.d)->GetNthChild(0)->GetNthChild(m)->GetID());
		QCOMPARE(groups, wanted);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWB", 95600, "no zip") }, drop, Metadata(), groups, error));
		QVERIFY(groups.empty());
		QVERIFY(WED_ImportGatewayPacks(doc.d, { packs[0], MakePack("XGWA", 95000, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 43))) }, drop, Metadata(), groups, error));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWA" }));
		for (int n = 0; n < 2; ++n)									// each has what is in its own pack
		{
			WED_Airport * apt = dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(n));
			QCOMPARE(apt->GetSceneryID(), n ? 95000 : 95001);
			Bbox2 bounds;
			FindKind<WED_ObjPlacement>(apt)->GetBounds(gis_Geo, bounds);
			QCOMPARE(int(bounds.ymin()), n ? 43 : 41);
			QVERIFY(FindKind<WED_Runway>(apt) && FindKind<WED_ExclusionZone>(apt));
		}
#endif
	}

	void RunningWEDTests::gatewayPackImportFails_data()
	{
		QTest::addColumn<int>("none");
		for (const char * how : { "no airport", "no apt.dat", "no zip", "gzip", "empty zip", "../evil.txt", "a/b.txt", "a\\b.txt", "C:evil.txt", "../X", "no ID", "line break in the ID", "NUL in a name", "long name", "no .dat",
				"damaged", "cut off", "too large", "bad DSF", "no temporary folder", "full disk" }) QTest::newRow(how);
	}
	void RunningWEDTests::gatewayPackImportFails()
	{
#if HAS_GATEWAY
		const string how = QTest::currentDataTag();
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;							// after it, as opening a document sets it from the prefs
		const GatewayPack good = MakePack("XGWA", 95001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41)));
		string error, icao = "XGWA", expect = "damaged";
		map<string, string> files = FakeGateway::PackFiles(icao, 42);
		QFile old(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "XGWA.dat")));		// from an import of before
		QVERIFY(old.open(QIODevice::WriteOnly) && old.write(files["XGWA.dat"].c_str()) > 0);
		old.close();
		QByteArray zip = FakeGateway::Zip(files);
		const qsizetype listed = zip.indexOf("PK\x01\x02");			// of the first file, in the list at the end
		QVERIFY(listed > 0);
		if (how == "no airport" || how == "no apt.dat")
		{
			icao = how == "no airport" ? "XGWZ" : "XGWK";
			zip = FakeGateway::Zip({ { icao + ".dat", how == "no airport" ? "I\n1100 Version\n\n99\n" : "Dear reader,\nthis is no apt.dat.\n" } });
			expect = "no airport";
		}
		if (how == "no zip")		zip = "This is no zip.";
		if (how == "gzip")			zip = QByteArray::fromHex("1f8b0800000000000003");
		if (how == "empty zip")		zip = QByteArray("PK\x05\x06") + QByteArray(18, 0);
		if (how == "../evil.txt" || how == "a/b.txt" || how == "a\\b.txt" || how == "C:evil.txt")		// with a good file before and after it
		{
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { "XGWA.txt", files["XGWA.txt"] }, { string(how.size(), 'z'), "evil" } });
			zip.replace(QByteArray(how.size(), 'z'), QByteArray::fromStdString(how));
			expect = "bad name";
			QVERIFY(zip.contains(QByteArray::fromStdString(how)));
		}
		if (how == "NUL in a name")			// XGWA.txt with something behind it
		{
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { string(13, 'z'), files["XGWA.txt"] } });
			zip.replace(QByteArray(13, 'z'), QByteArray("XGWA.txt\0../z", 13));
			expect = "bad name";
			QVERIFY(zip.contains(QByteArray("XGWA.txt\0../z", 13)));
		}
		if (how == "no temporary folder")	expect = "Could not create a temporary folder";
		if (how == "full disk")				// see below
		{
			if (IBM) QSKIP("there is no limit for the size of files");
			zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] + string(3000000, '\n') } });
			QVERIFY(zip.size() < 1000000);
			expect = "Could not create file";
		}
		if (how == "long name")				zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] } }, string(300, 'x')), expect = "bad name";
		if (how == "../X")					icao = "../X", expect = "bad name";
		if (how == "no ID")					icao = "", expect = "bad name";
		if (how == "line break in the ID")	icao = "XG\nWA", expect = "bad name";
		if (how == "no .dat")				zip = FakeGateway::Zip({ { "XGWA.txt", files["XGWA.txt"] } }), expect = "no airport";		// not the one that is there from before
		if (how == "damaged")				zip[zip.indexOf("XGWA.dat") + 40] = ~zip[zip.indexOf("XGWA.dat") + 40];
		if (how == "cut off")				zip.truncate(listed);
		if (how == "too large")				for (qsizetype at = listed; at > 0; at = zip.indexOf("PK\x01\x02", at + 1)) zip.replace(at + 24, 4, QByteArray::fromHex("ffffff7f")), expect = "too large";
		if (how == "bad DSF")				zip = FakeGateway::Zip({ { "XGWA.dat", files["XGWA.dat"] }, { "XGWA.txt", "PROPERTY sim/west 500\nPROPERTY sim/overlay 1\n" } });

		const string before = doc.Content();
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		auto outside = [&] { return QDir(package.filePath("..")).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot); };
		const QStringList there = outside();
		const auto own = Contents(doc);
		const TempFolder temp(how == "no temporary folder" ? "missing" : ".");
		error.clear();
		int bad = -1;
		bool imported = true;
		{
#if !IBM
			rlimit limit;
			getrlimit(RLIMIT_FSIZE, &limit);
			auto back = qScopeGuard([limit, handler = signal(SIGXFSZ, SIG_IGN)] { setrlimit(RLIMIT_FSIZE, &limit); signal(SIGXFSZ, handler); });
			const rlimit low { 2000000, limit.rlim_max };
			if (how == "full disk") setrlimit(RLIMIT_FSIZE, &low);
#endif
			imported = ImportPacks(doc, { good, MakePack(icao, 95600, zip) }, true, error, &bad);
		}
		QVERIFY(!imported);
		QCOMPARE(bad, how == "no temporary folder" || how == "full disk" ? -1 : 1);		// that isn't the pack's fault
		QVERIFY2(error.find(expect) != string::npos, error.c_str());
		QVERIFY(doc.Content() == before && !doc.d->IsDirty());
		QCOMPARE(CountUndos(doc), 0);
		QVERIFY(!IsCommandOpen());
		QCOMPARE(int(gExportTarget), int(wet_xplane_1200));
		QCOMPARE(outside(), there);
		QVERIFY(Contents(doc) == own);
		QCOMPARE(temp.Left(), QStringList());
		QCOMPARE(sAlerts.size(), how == "no apt.dat" ? 1 : 0);			// from WED_ImportGatewayPacks
		if (how != "no temporary folder") QVERIFY(ImportPacks(doc, { good }, false, error));
#endif
	}

	void RunningWEDTests::gatewayPackFailureKeepsUndo()									// and the selection
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		doc.Select("Hangar");
		doc.Select("Tower");
		const vector<ISelectable *> selected = [&] { vector<ISelectable *> s; WED_GetSelect(doc.d)->GetSelectionVector(s); return s; }();
		QVERIFY(selected.size() == 1 && selected[0] == doc.Find("Tower"));
		const string before = doc.Content();
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		vector<string> undos, now;
		doc.d->GetUndoMgr()->GetUndoNames(undos);
		QVERIFY(undos.size() > 2);
		map<string, string> bad = FakeGateway::PackFiles("XGWB", 42);
		bad["XGWB.txt"] = "PROPERTY sim/west 500\nPROPERTY sim/overlay 1\n";
		string error;
		QVERIFY(!ImportPacks(doc, { MakePack("XGWA", 88001, FakeGateway::Zip(FakeGateway::PackFiles("XGWA", 41, true))), MakePack("XGWB", 95600, FakeGateway::Zip(bad)) }, true, error));
		QVERIFY(doc.Content() == before);
		vector<ISelectable *> still;
		WED_GetSelect(doc.d)->GetSelectionVector(still);
		QVERIFY(still == selected);
		QCOMPARE(WED_GetCurrentAirport(doc.d), apt);
		doc.d->GetUndoMgr()->GetUndoNames(now);
		QVERIFY(now == undos);
		doc.d->GetUndoMgr()->Undo();								// and it works
		still.clear();
		WED_GetSelect(doc.d)->GetSelectionVector(still);
		QVERIFY(still.size() == 1 && still[0] == doc.Find("Hangar"));
		while (doc.d->GetUndoMgr()->HasUndo()) doc.d->GetUndoMgr()->Undo();
		while (doc.d->GetUndoMgr()->HasRedo()) doc.d->GetUndoMgr()->Redo();
		QVERIFY(doc.Content() == before);
#endif
	}

	void RunningWEDTests::gatewayPackOddNumbers_data()									// that no definition in its .txt has
	{
		QTest::addColumn<QString>("line");
		QTest::newRow("object") << "OBJECT 999999 -70.99 41.002 90";
		QTest::newRow("one more than there are objects") << "OBJECT 1 -70.99 41.002 90";
		QTest::newRow("object MSL") << "OBJECT_MSL -9999999 -70.99 41.002 5 90";
		QTest::newRow("polygon") << "BEGIN_POLYGON 999999 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON";
		QTest::newRow("one more than there are polygons") << "BEGIN_POLYGON 1 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON";
		QTest::newRow("one more than there are roads") << "BEGIN_SEGMENT 1 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0";
		QTest::newRow("road") << "BEGIN_SEGMENT 999999 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0";
		QTest::newRow("level of objects") << "PROPERTY sim/require_object -99999999/0";
		QTest::newRow("level of facades") << "PROPERTY sim/require_facade -99999999/0";
		QTest::newRow("level of agps") << "PROPERTY sim/require_agpoint -99999999/0";
	}
	void RunningWEDTests::gatewayPackOddNumbers()
	{
#if HAS_GATEWAY
		QFETCH(QString, line);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		map<string, string> files = FakeGateway::PackFiles("XGWA", 41);
		string& txt = files["XGWA.txt"];
		const string good = "OBJECT 0";
		QVERIFY(txt.find(good) != string::npos);
		txt.insert(txt.find(good), "POLYGON_DEF test/b/three.fac\nNETWORK_DEF test/roads.net\n");
		txt += "BEGIN_POLYGON 0 0 2\nBEGIN_WINDING\nPOLYGON_POINT -70.99 41\nPOLYGON_POINT -70.98 41\nPOLYGON_POINT -70.98 41.01\nEND_WINDING\nEND_POLYGON\nBEGIN_SEGMENT 0 0 1 -70.99 41 0\nEND_SEGMENT 2 -70.98 41 0\n";
		string error;
		QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
		auto kinds = [&]												// of all things, without the IDs
		{
			vector<string> found;
			std::function<void(WED_Thing *)> add = [&](WED_Thing * t) { found.push_back(t->GetClass()); for (int n = 0; n < t->CountChildren(); ++n) add(t->GetNthChild(n)); };
			add(WED_GetWorld(doc.d));
			return found;
		};
		const vector<string> plain = kinds();
		for (const char * kind : { "WED_ObjPlacement", "WED_FacadePlacement", "WED_RoadEdge" }) QCOMPARE(std::count(plain.begin(), plain.end(), kind), 1);
		doc.d->GetUndoMgr()->Undo();
		txt.insert(txt.find(good), line.toStdString() + "\n");			// the good ones come after it
		QVERIFY2(ImportPacks(doc, { MakePack("XGWA", 95001, FakeGateway::Zip(files)) }, false, error), error.c_str());
		QVERIFY(kinds() == plain);										// it is left out, the rest is there
#endif
	}

	void RunningWEDTests::gatewayPackLeavesPackageAlone_data()							// whatever the names in the pack and those of the user's files are
	{
		QTest::addColumn<string>("own");
		QTest::addColumn<string>("icao");
		QTest::addColumn<bool>("fails");
		for (bool fails : { false, true })
			for (auto& [own, icao] : { pair("XGWA", "XGWA"), pair("xgwa", "XGWA"), pair("library", "library"), pair("library", "Library") })
				QTest::addRow("%s, %s, %s", own, icao, fails ? "fails" : "works") << string(own) << string(icao) << fails;
	}
	void RunningWEDTests::gatewayPackLeavesPackageAlone()
	{
#if HAS_GATEWAY
		QFETCH(string, own);
		QFETCH(string, icao);
		QFETCH(bool, fails);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		const QDir package(QString::fromStdString(gPackageMgr->ComputePath(doc.name, "")));
		for (const char * end : { ".zip", ".dat", ".txt", ".dat.old" })
		{
			QFile file(package.filePath(QString::fromStdString(own + end)));
			QVERIFY(file.open(QIODevice::WriteOnly) && file.write(QByteArray("mine") + end) > 0);
		}
		map<string, string> files = FakeGateway::PackFiles(icao, 41);
		files.emplace("library.txt", "theirs");							// a pack can have files with other names of the user's too
		files["earth.wed.xml"] = "theirs";
		const GatewayPack with_txt = MakePack(icao, 95001, FakeGateway::Zip(files)), without = MakePack(icao, 95002, FakeGateway::Zip({ { icao + ".dat", files[icao + ".dat"] } }));
		vector<GatewayPack> packs { without, with_txt };
		if (fails) packs.push_back(MakePack(icao, 95003, "This is no zip."));
		const TempFolder temp;
		const auto before = Contents(doc);
		QVERIFY(before.size() >= 4);
		string error;
		for (int n = 0; n < 2; ++n)										// also over an import of before
		{
			QVERIFY2(ImportPacks(doc, packs, false, error) == !fails, error.c_str());
			QCOMPARE(Contents(doc), before);
			QCOMPARE(temp.Left(), QStringList());
		}
		QCOMPARE(Airports(doc).size(), fails ? 0 : 4);
		if (!fails) QVERIFY(!FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)->GetNthChild(0)) && FindKind<WED_ObjPlacement>(WED_GetWorld(doc.d)->GetNthChild(1)));
#endif
	}

	void RunningWEDTests::gatewayImportOne()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		const string before = doc.Content();
		const Bbox2 seen = doc.w->GetMapPane()->GetMapVisibleBounds();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back"), * with_file = Button(dialog, "Select with File...");
		QVERIFY(next && back && with_file);
		QVERIFY(!next->isEnabled() && next->isDefault() && !back->isEnabled() && with_file->isEnabled());
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));
		QTreeView * list = Page(dialog)->findChild<QTreeView *>("list");
		QVERIFY(list->model()->rowCount() > 41000);
		QCOMPARE(list->model()->index(0, 1).data().toString(), QString("Field of XGWA"));		// by name
		Search(Page(dialog), "gwa");										// in the ID and in the codes
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(2).data().toString(), QString("XGWA,GWA"));
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(3).data().toString(), QString("2030-01-01"));
		QCOMPARE(Row(Page(dialog), "XGWA").siblingAtColumn(4).data().toString(), QString("Tester 7"));
		ClickRow(Page(dialog), "XGWA");
		QVERIFY(next->isEnabled());
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		list = Page(dialog)->findChild<QTreeView *>("list");
		auto cell = [&](int row, int column) { return list->model()->index(row, column); };
		QCOMPARE(list->model()->rowCount(), 2);
		QCOMPARE(cell(0, 0).data().toString(), QString("95001"));
		QCOMPARE(cell(0, 1).data().toString(), QString("95000"));
		QCOMPARE(cell(0, 2).data().toString(), QString("Tester 1"));
		QCOMPARE(cell(0, 3).data().toString(), QString("Recommended"));
		QCOMPARE(cell(0, 4).data().toString(), QString("2021-11-25 05:19"));
		QCOMPARE(cell(0, 5).data().toString(), QString("First line second <b>line</b>"));
		QVERIFY(cell(0, 5).data(Qt::ToolTipRole).toString().contains("&lt;b&gt;"));
		QCOMPARE(cell(1, 0).data().toString(), QString("95000"));
		QCOMPARE(cell(1, 1).data().toString(), QString());					// no parent
		QCOMPARE(cell(1, 6).data().toString(), QString("Runway is missing"));
		QVERIFY(dialog->windowTitle().contains("XGWA"));
		QCOMPARE(next->text(), QString("Import"));
		QVERIFY(!next->isEnabled() && next->isVisible() && next->isDefault() && back->isEnabled() && !with_file->isEnabled());
		QCOMPARE(QApplication::focusWidget(), list);						// not Cancel, though "Next" was disabled while it had the focus

		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(Page(dialog)->findChild<QLineEdit *>("search")->text(), QString("gwa"));
		QVERIFY(!dialog->windowTitle().contains("XGWA"));
		QVERIFY(next->isEnabled() && next->text() == "Next" && !back->isEnabled() && with_file->isEnabled());		// the airport is still selected
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95001");
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList("XGWA"));
		QCOMPARE(Airports(doc, true), QStringList("XGWA"));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 95001);
		QVERIFY(WED_GetCurrentAirport(doc.d)->ContainsMetaDataKey(wed_AddMetaDataCity));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue(wed_AddMetaDataCity), string("Alphaville"));
		QVERIFY(sQuestions.isEmpty() && sAlerts.isEmpty());
		QCOMPARE(CountUndos(doc), 1);
		QVERIFY(!(doc.w->GetMapPane()->GetMapVisibleBounds() == seen));		// the map shows the airport

		// The tree shows the airport with its groups closed, and that is stored
		Hierarchy tree(doc);
		const QModelIndex apt = tree.model->Find(WED_GetCurrentAirport(doc.d)->GetID());
		QVERIFY(tree.list->isExpanded(apt) && tree.model->rowCount(apt) > 0);
		QCOMPARE(tree.Rows().size(), 1 + tree.model->rowCount(apt));
		QCOMPARE(tree.Marked(), tree.Selected());
		QVERIFY(tree.list->viewport()->rect().intersects(tree.list->visualRect(apt)));
		set<int> folders;
		for (int n = 0; n < tree.model->rowCount(apt); ++n)
			if (const QModelIndex at = tree.model->index(n, 0, apt); tree.model->rowCount(at)) folders.insert(tree.model->GetID(at));
		QVERIFY(!folders.empty());
		doc.d->Save();
		const set<int> closed = ClosedIn(doc.File());
		QVERIFY(std::includes(closed.begin(), closed.end(), folders.begin(), folders.end()));
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(doc.Content() == before);
#endif
	}
	void	RunningWEDTests::SetButtonLayout(QDialog * dialog, int layout)
	{
		ButtonLayout * style = new ButtonLayout(layout);
		style->setParent(qApp);												// longer than the dialog, however this ends
		dialog->findChild<QDialogButtonBox *>()->setStyle(style);
	}
	void	RunningWEDTests::ClickTwice(const QPointer<QDialog>& dialog, QPushButton * b)	// at the same place, whatever is there then
	{
		const QPoint at = b->mapTo(dialog, b->rect().center());
		for (int n = 0; n < 2; ++n)
		{
			if (dialog) QTest::mouseClick(dialog->windowHandle(), Qt::LeftButton, { }, at);
			QTest::qWait(100);
		}
	}

	void RunningWEDTests::gatewayImportClickTwice_data()		{ EachButtonLayout("layout"); }			// when the page has changed after the first click
	void RunningWEDTests::gatewayImportClickTwice()
	{
#if HAS_GATEWAY
		QFETCH(int, layout);
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		SetButtonLayout(dialog, layout);
		WED_Download::sAsk = [](const WED_file_cache_request& r) { return r.in_url.find("/scenery/") != string::npos ? Loading(10) : gFileCache.request_file(r); };
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel");
		QTest::qWait(50);
		const QList<QRect> first = Places(dialog);
		QCOMPARE(next->x() > cancel->x(), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);		// so it is this layout
		Choose(dialog, { "XGWA", "XGWB" });
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("download"));
		QCOMPARE(Places(dialog), first);
		QCOMPARE(next->text(), QString("Import Recommended"));
		ClickTwice(dialog, back);
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(sFolderAsked, 0);
		QCOMPARE(Places(dialog), first);
		Choose(dialog, { "XGWA" });
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		QCOMPARE(Places(dialog), first);
		ClickRow(Page(dialog), "95001");
		ClickTwice(dialog, next);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("download"));
		QCOMPARE(Places(dialog), first);
		QCOMPARE(next->text(), QString("Import"));
		ClickTwice(dialog, back);											// two pages back
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(sFolderAsked, 0);
#endif
	}

	void RunningWEDTests::gatewayImportSeveral_data()
	{
		QTest::addColumn<int>("answer");
		QTest::newRow("without the zones of X-Plane 11") << 1;
		QTest::newRow("with them") << 0;
	}
	void RunningWEDTests::gatewayImportSeveral()
	{
#if HAS_GATEWAY
		QFETCH(int, answer);
		sConfirmAnswer = answer;
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Page(dialog)->findChild<QTreeView *>("list")->sortByColumn(1, Qt::DescendingOrder);
		ClickRow(Page(dialog), "XGWB");
		QVERIFY(Button(dialog, "Next"));
		ClickRow(Page(dialog), "XGWA", Qt::ControlModifier);
		ClickRow(Page(dialog), "XGWN", Qt::ControlModifier);				// has nothing to import
		QPushButton * import = Button(dialog, "Import Recommended");
		QVERIFY(import && import->isEnabled());
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));			// as in the Gateway's list
		QCOMPARE(sQuestions.size(), 1);
		QVERIFY(!sConfirmInCommand[0]);
		QVERIFY(sAlerts.isEmpty());
		vector<WED_Thing *> apts { WED_GetWorld(doc.d)->GetNthChild(0), WED_GetWorld(doc.d)->GetNthChild(1) };
		QVERIFY(FindKind<WED_ExclusionZone>(apts[0]));
		QCOMPARE(FindKind<WED_ExclusionZone>(apts[1]) == nullptr, answer == 1);
		QCOMPARE(CountUndos(doc), 1);
#endif
	}

	void RunningWEDTests::gatewayImportFails_data()
	{
		QTest::addColumn<QString>("says");
		QTest::addColumn<int>("loads");										// of its pack, for two tries
		QTest::newRow("XGWE") << "500" << 1;								// the cache waits before it asks for that again
		QTest::newRow("XGWZ") << "The pack of XGWZ has no airport." << 2;							// else each try would meet the same file
		QTest::newRow("XGWK") << "The pack of XGWK has no airport." << 2;
		QTest::newRow("XGWJ") << "The pack can't be read, the download is damaged." << 2;
		QTest::newRow("XGWL") << "The Gateway sent another pack than that of XGWL." << 2;
	}
	void RunningWEDTests::gatewayImportFails()
	{
#if HAS_GATEWAY
		QFETCH(QString, says);
		QFETCH(int, loads);
		const QString id = QTest::currentDataTag();
		const map<QString, string> packs { { "XGWE", "95500" }, { "XGWZ", "95600" }, { "XGWK", "95650" }, { "XGWJ", "95700" }, { "XGWL", "95770" } };
		const string pack = "GET /scenery/" + packs.at(id);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		gExportTarget = wet_xplane_1200;
		const string before = doc.Content();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", id });
		QPushButton * next = Button(dialog, "Import Recommended"), * back = Button(dialog, "Back");
		QVERIFY(next);
		const int loaded = CountRequests(pack);
		for (int n = 0; n < 2; ++n)
		{
			QTest::mouseClick(next, Qt::LeftButton);
			QCOMPARE(Shown(dialog), QString("download"));
			QVERIFY(back->isEnabled() && !next->isEnabled());
			if (id == "XGWE" && n) says = "wait";
			QTRY_VERIFY2(dialog && Text(dialog).contains(says), qPrintable(Text(dialog)));
			QVERIFY(dialog && dialog->isVisible() && Shown(dialog) == "download");
			QVERIFY(back->isEnabled() && !next->isEnabled());
			QVERIFY(doc.Content() == before && CountUndos(doc) == 0 && !doc.d->IsDirty() && !IsCommandOpen());
			QCOMPARE(int(gExportTarget), int(wet_xplane_1200));
			if (id == "XGWE")												// it goes on by itself
			{
				QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
				QCOMPARE(Shown(dialog), QString("download"));
				QTest::mouseClick(back, Qt::LeftButton);
			}
			else
			{
				QCOMPARE(QApplication::focusWidget(), back);
				QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
			}
			QCOMPARE(Shown(dialog), QString("airports"));
			QCOMPARE(next->text(), QString("Import Recommended"));			// both are still selected
		}
		QCOMPARE(CountRequests(pack), loaded + loads);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QCOMPARE(sAlerts.size(), id == "XGWK" ? 2 : 0);						// from WED_ImportGatewayPacks
#endif
	}

	void RunningWEDTests::gatewayImportCantWrite()											// not the pack's fault, so it isn't loaded again
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		const TempFolder temp("missing");
		const auto files = Contents(doc);
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWB" });
		int loaded = 0;
		for (int n = 0; n < 2; ++n)
		{
			QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
			QTRY_VERIFY2(Text(dialog).contains("Could not create a temporary folder"), qPrintable(Text(dialog)));
			QCOMPARE(Contents(doc), files);
			if (n)	QCOMPARE(CountRequests("GET /scenery/88001"), loaded);
			else	loaded = CountRequests("GET /scenery/88001");
			QTest::mouseClick(Button(dialog, "Back"), Qt::LeftButton);
		}
#endif
	}

	void RunningWEDTests::gatewayImportOtherID()												// the pack of XGWM still has the ID XGWA, and is imported together with that of XGWA
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWM" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY2(!dialog, qPrintable(Text(dialog)));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWA" }));
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(0))->GetSceneryID(), 95001);
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(1))->GetSceneryID(), 95750);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::gatewayImportLeftOut()												// the user hears of it when the dialog has gone
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA", "XGWP" });
		bool gone = false;
		auto hook = qScopeGuard([] { sWhileTold = nullptr; });
		sWhileTold = [&] { QTest::qWait(100); gone = !dialog || !dialog->isVisible(); };		// as a real alert runs an event loop
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY2(!dialog, qPrintable(Text(dialog)));
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWP" }));
		QCOMPARE(sAlerts, QStringList("Some items could not be imported: 1 object.\nWED_Log.txt has the details."));
		QCOMPARE(sAlertsInCommand, QStringList());
		QVERIFY(gone);
#endif
	}

	void RunningWEDTests::badMetadataIsEmpty()
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("icao,city\nXGWA,Betaville\n") > 0);
		file.close();
		CSVParser::CSVTable table = Metadata();
		QVERIFY(!table.GetRows().empty());
		QVERIFY(!WED_ReadMetadataCSV(file.fileName().toStdString(), table));
		QVERIFY(table.GetHeader().empty() && table.GetRows().empty());
#endif
	}

	void RunningWEDTests::gatewayImportBadMetadata()											// for example the login page of a network
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("<html>\n<body>Log in to this network</body>\n</html>\n") > 0);
		file.close();
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_domain != cache_domain_metadata_csv) return gFileCache.request_file(r);
			return WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		};
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QLabel * note = dialog->findChild<QLabel *>("note");
		QVERIFY(note && note->isVisible() && note->text().contains("without it"));
		QVERIFY(note->height() >= note->heightForWidth(note->width()));
		QVERIFY(!file.exists());											// so the next try gets a new one
		Choose(dialog, { "XGWA", "XGWM" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		WED_Airport * apt = WED_GetCurrentAirport(doc.d);
		QVERIFY(apt);
		QVERIFY(!apt->ContainsMetaDataKey(wed_AddMetaDataCity) && apt->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel));		// nor from anywhere else, which could wait for the network
		QVERIFY(sAlerts.isEmpty());

		WED_Download::sAsk = nullptr;
		dialog = ImportFromGateway(doc);
		QVERIFY(dialog && dialog->findChild<QLabel *>("note")->isHidden());
#endif
	}

	void RunningWEDTests::gatewayImportFailsWithOneVersion()									// "Back" leads to where the user chose it
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next"), * back = Button(dialog, "Back");
		Choose(dialog, { "XGWJ" });
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95700");
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY(Text(dialog).contains("damaged"));
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("versions"));
		QVERIFY(next->isEnabled() && next->text() == "Import");
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));

		Choose(dialog, { "XGWN" });											// there is no list of versions for this one
		QTest::mouseClick(next, Qt::LeftButton);
		QTRY_VERIFY2(Text(dialog).contains("No scenery found"), qPrintable(Text(dialog)));
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty() && CountUndos(doc) == 0);
#endif
	}

	void RunningWEDTests::gatewayImportCancel()
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		const string before = doc.Content();
		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTRY_VERIFY(Text(dialog).contains("airport metadata"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);			// Cancel doesn't have the focus, though there is nothing else
		QTest::qWait(100);
		QVERIFY(dialog && dialog->isVisible());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		WED_Download::sAsk = nullptr;
		dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		QPushButton * next = Button(dialog, "Next");
		Choose(dialog, { "XGWH" });
		sGateway->hold = true;
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QCOMPARE(Shown(dialog), QString("download"));
		QTRY_COMPARE(CountRequests("GET /airport/XGWH"), 1);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);			// one too many
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Space);
		QTest::qWait(200);
		QVERIFY(dialog && dialog->isVisible() && Shown(dialog) == "download");
		QTest::mouseClick(Button(dialog, "Back"), Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("airports"));
		QVERIFY(next->isEnabled());
		QTest::mouseClick(next, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("download"));
		QTest::qWait(200);
		QCOMPARE(CountRequests("GET /airport/XGWH"), 1);					// the first one goes on
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		sGateway->hold = false;
		QTest::qWait(500);
		QVERIFY(!AnyDialog() && sAlerts.isEmpty() && doc.Content() == before && CountUndos(doc) == 0);
#endif
	}

	void RunningWEDTests::gatewayImportKeys()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(dialog->windowHandle(), k, m); };
		for (Qt::Key k : { Qt::Key_X, Qt::Key_G, Qt::Key_W, Qt::Key_A, Qt::Key_Return }) key(k);
		QCOMPARE(Shown(dialog), QString("airports"));						// nothing is selected
		QCOMPARE(Page(dialog)->findChild<QTreeView *>("list")->model()->rowCount(), 1);
		key(Qt::Key_Tab);
		key(Qt::Key_Space);
		key(Qt::Key_Return);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		key(Qt::Key_Return);
		QCOMPARE(Shown(dialog), QString("versions"));
		key(Qt::Key_F, Qt::ControlModifier);
		QCOMPARE(QApplication::focusWidget(), Page(dialog)->findChild<QLineEdit *>("search"));		// of this page
		for (Qt::Key k : { Qt::Key_9, Qt::Key_5, Qt::Key_0 }) key(k);
		key(Qt::Key_Tab);
		key(Qt::Key_Down);
		QCOMPARE(Row(Page(dialog), "95001").row(), 0);
		QVERIFY(Page(dialog)->findChild<QTreeView *>("list")->selectionModel()->isSelected(Row(Page(dialog), "95001")));
		key(Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList("XGWA"));
		QCOMPARE(CountUndos(doc), 1);										// not twice

		dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Search(Page(dialog), "xgwb");
		DoubleClickRow(Page(dialog), "XGWB");								// goes on too
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		DoubleClickRow(Page(dialog), "88001");
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWA", "XGWB" }));
		QCOMPARE(CountUndos(doc), 2);
#endif
	}

	void RunningWEDTests::gatewayImportWithFile()
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("ids.txt"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(" xgwh\r\n  XGWB and more\r\nNOPE\r\n\r\n") > 0);
		file.close();
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA" });
		QTreeView * list = Page(dialog)->findChild<QTreeView *>("list");
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);		// cancelled
		QCOMPARE(sFolderAsked, 1);
		QCOMPARE(Page(dialog)->findChild<QLineEdit *>("search")->text(), QString("XGWA"));
		QVERIFY(list->selectionModel()->isSelected(Row(Page(dialog), "XGWA")));
		sFolderAnswer = file.fileName().toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(list->selectionModel()->selectedRows().size(), 2);
		QVERIFY(list->selectionModel()->isSelected(Row(Page(dialog), "XGWB")) && list->selectionModel()->isSelected(Row(Page(dialog), "XGWH")));
		QCOMPARE(QApplication::focusWidget(), list);						// so Return goes on, and doesn't ask for a file again
		QVERIFY(sAlerts.isEmpty());
		sFolderAnswer = dir.filePath("none.txt").toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("NOPE\nneither\n") > 0);
		file.close();
		sFolderAnswer = file.fileName().toStdString();
		QTest::mouseClick(Button(dialog, "Select with File..."), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("ids.txt"), qPrintable(sAlerts[1]));
		QCOMPARE(list->selectionModel()->selectedRows().size(), 2);			// as before
#endif
	}

	void RunningWEDTests::gatewayImportModerator()
	{
#if HAS_GATEWAY
		gModeratorMode = 1;
		auto back = qScopeGuard([before = gExportTarget] { gModeratorMode = 0; gExportTarget = before; });
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		const QAbstractItemModel * rows = Page(dialog)->findChild<QTreeView *>("list")->model();
		auto cell = [&](int row, int column) { return rows->index(row, column).data().toString(); };
		QCOMPARE(cell(0, 0), QString("XGWC"));								// by date
		QCOMPARE(cell(0, 3), QString("2022-02-03"));
		QCOMPARE(cell(0, 4), QString("Tester 1"));
		QCOMPARE(cell(1, 3) + cell(2, 3) + cell(3, 3), QString("UnknownUnknown"));
		QCOMPARE(Row(Page(dialog), "XGWF").siblingAtColumn(4).data().toString(), QString("Tester 1"));
		QCOMPARE(Row(Page(dialog), "XGWG").siblingAtColumn(4).data().toString(), QString());		// WED couldn't ask
		QVERIFY(dialog->findChild<QLabel *>("note")->isVisible() && dialog->findChild<QLabel *>("note")->text().contains(" 1 airport "));
		Choose(dialog, { "XGWB", "XGWC", "XGWG" });
		QPushButton * import = Button(dialog, "Import Accepted");
		QVERIFY(import);
		QTest::mouseClick(import, Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QCOMPARE(Airports(doc), QStringList({ "XGWB", "XGWC" }));
		QCOMPARE(dynamic_cast<WED_Airport *>(WED_GetWorld(doc.d)->GetNthChild(1))->GetSceneryID(), 95101);
#endif
	}

	void RunningWEDTests::gatewayImportModeratorSkips()										// the accepted versions, if the Gateway is slow
	{
#if HAS_GATEWAY
		gModeratorMode = 1;
		auto back = qScopeGuard([] { gModeratorMode = 0; });
		Doc doc = NewDoc();
		QString asked;
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_url.find("/airport/") == string::npos || r.in_url.find("XGWC") != string::npos) return gFileCache.request_file(r);
			asked = QString::fromStdString(r.in_url);
			return Loading(10);
		};
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		QTRY_VERIFY_WITH_TIMEOUT(asked.contains("XGWF"), 30000);				// the list is read before, see ImportFromGateway
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QPushButton * skip = Button(dialog, "Skip");
		QVERIFY(skip && skip->isEnabled() && !Button(dialog, "Back")->isEnabled());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);				// may have been meant for the page before
		QCOMPARE(Shown(dialog), QString("download"));
		skip->setFocus();
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);				// now it is meant
		QCOMPARE(Shown(dialog), QString("airports"));
		QCOMPARE(Row(Page(dialog), "XGWC").siblingAtColumn(3).data().toString(), QString("2022-02-03"));
		for (const char * id : { "XGWF", "XGWG" }) QCOMPARE(Row(Page(dialog), id).siblingAtColumn(3).data().toString(), QString("Unknown"));
		const QString note = dialog->findChild<QLabel *>("note")->text();
		QVERIFY2(note.contains(" 2 airports "), qPrintable(note));
		QVERIFY(Button(dialog, "Next") == skip && !skip->isEnabled() && skip->isDefault());
		asked.clear();
		QTest::qWait(300);
		QVERIFY(asked.isEmpty());											// nothing goes on behind it
#endif
	}

	void RunningWEDTests::gatewayImportMany()												// or none at all
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWN", "XGWD" });
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QCOMPARE(sAlerts, QStringList("None of these airports has scenery to import."));
		QCOMPARE(Shown(dialog), QString("airports"));
		vector<string> asked;
		WED_Download::sAsk = [&](const WED_file_cache_request& r) { asked.push_back(r.in_url); return Loading(10); };
		Search(Page(dialog), "x00");
		Page(dialog)->findChild<QTreeView *>("list")->selectAll();
		QTest::mouseClick(Button(dialog, "Import Recommended"), Qt::LeftButton);
		QCOMPARE(sAlerts.size(), 2);
		QVERIFY2(sAlerts[1].contains("300") && sAlerts[1].contains("1000"), qPrintable(sAlerts[1]));
		QTRY_VERIFY(!asked.empty());
		QCOMPARE(asked[0], sGateway->Url() + "scenery/100000");
		QVERIFY2(Text(dialog).contains("1 of 300: X00000"), qPrintable(Text(dialog)));
#endif
	}

	void RunningWEDTests::gatewayImportBadList_data()
	{
		QTest::addColumn<QByteArray>("answer");
		QTest::newRow("damaged") << QByteArray("<html>Log in to this network</html>");
		QTest::newRow("nothing") << QByteArray();
		QTest::newRow("no airports") << QByteArray("{\"airports\": []}");
	}
	void RunningWEDTests::gatewayImportBadList()
	{
#if HAS_GATEWAY
		QFETCH(QByteArray, answer);
		QTemporaryDir dir;
		QFile file(dir.filePath("airports"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(answer) == answer.size());
		file.close();
		WED_Download::sAsk = [&](const WED_file_cache_request& r)
		{
			if (r.in_url != sGateway->Url() + "airports") return gFileCache.request_file(r);
			return WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		};
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = answer.contains("[]") ? ImportFromGateway(doc) : nullptr;
		if (answer.contains("[]"))
		{
			QVERIFY(dialog);
			QCOMPARE(Page(dialog)->findChild<QTreeView *>("list")->model()->rowCount(), 0);
			QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
			QVERIFY(dialog->isVisible() && Shown(dialog) == "airports");
			return;
		}
		gApplication->MenuPicked(doc.w, wed_ImportGateway);
		dialog = ShownDialog();
		QVERIFY(dialog && QTest::qWaitForWindowFocused(dialog));
		QTRY_VERIFY(Text(dialog).contains("can't be read"));
		QVERIFY(!file.exists());											// so the next try gets a new one
		QPushButton * again = Button(dialog, "Try Again");
		QVERIFY(again && again->isEnabled() && !Button(dialog, "Back")->isEnabled());
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write(answer) == answer.size());		// still damaged
		file.close();
		QTest::mouseClick(again, Qt::LeftButton);
		QTRY_VERIFY(!file.exists() && again->isEnabled());
		QCOMPARE(again->text(), QString("Try Again"));
		QCOMPARE(QApplication::focusWidget(), again);
		WED_Download::sAsk = nullptr;
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_COMPARE_WITH_TIMEOUT(Shown(dialog), QString("airports"), 30000);
		QCOMPARE(again->text(), QString("Next"));
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::gatewayImportKeepsTypedText()										// see aptImportKeepsTypedText
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		Doc doc = NewDoc();
		FILL(doc);
		EditName(doc, "Tower");
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		Choose(dialog, { "XGWA" });
		QTest::mouseClick(Button(dialog, "Next"), Qt::LeftButton);
		QTRY_COMPARE(Shown(dialog), QString("versions"));
		ClickRow(Page(dialog), "95001");
		QTest::mouseClick(Button(dialog, "Import"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);
		QVERIFY(doc.Find("Typed") && !doc.Find("Tower"));
#endif
	}

	void RunningWEDTests::gatewayImportEndsWithItsDocument_data()							// on each page
	{
		QTest::addColumn<int>("none");
		for (const char * at : { "airports", "versions", "versions on their way", "packs on their way", "failure" }) QTest::newRow(at);
	}
	void RunningWEDTests::gatewayImportEndsWithItsDocument()
	{
#if HAS_GATEWAY
		const string at = QTest::currentDataTag();
		Doc doc = NewDoc();
		QPointer<QDialog> dialog = ImportFromGateway(doc);
		QVERIFY(dialog);
		string held;
		if (at == "versions")				Choose(dialog, { "XGWA" });
		if (at == "versions on their way")	Choose(dialog, { "XGWI" }), held = "GET /airport/XGWI";
		if (at == "packs on their way")		Choose(dialog, { "X00012", "X00013" }), held = "GET /scenery/100012";
		if (at == "failure")				Choose(dialog, { "XGWA", "XGWZ" });
		sGateway->hold = !held.empty();
		if (at != "airports") QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		if (at == "versions") QTRY_COMPARE(Shown(dialog), QString("versions"));
		if (at == "failure") QTRY_VERIFY(Text(dialog).contains("no airport"));
		if (!held.empty()) QTRY_COMPARE(CountRequests(held), 1);
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!dialog && !doc.IsOpen());
		sGateway->hold = false;
		QTest::qWait(300);
		QVERIFY(!AnyDialog() && !QApplication::activeModalWidget() && sAlerts.isEmpty());
		Start start(mStart);
#endif
	}

	void RunningWEDTests::gatewayExport()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const int airport = WED_GetCurrentAirport(doc.d)->GetID();
		auto scenery_id = [&] { return dynamic_cast<WED_Airport *>(doc.d->GetArchive()->Fetch(airport))->GetSceneryID(); };
		sConfirmAnswer = 1;
		FILE * log = std::exchange(gLogFile, tmpfile());
		auto log_back = qScopeGuard([&] { delete ShownDialog(); fclose(gLogFile); gLogFile = log; });		// an upload that still runs writes to it
		const size_t uploads = sGateway->Uploads().size();

		WED_Download::sAsk = [](const WED_file_cache_request&) { return Loading(10); };
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && dialog->isModal() && QTest::qWaitForWindowFocused(dialog));
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel"), * more = Button(dialog, "Learn More");
		QLineEdit * user = dialog->findChild<QLineEdit *>("user"), * password = dialog->findChild<QLineEdit *>("password");
		QVERIFY(upload && back && cancel && more && user && password);
		QCOMPARE(password->echoMode(), QLineEdit::Password);
		QVERIFY(dialog->findChild<QLabel *>("airport")->text().contains("XTST") && dialog->findChild<QLabel *>("airport")->text().contains("Test Airport"));
		FillIn(dialog);
		QTRY_VERIFY(Text(dialog).contains("Downloading"));
		QVERIFY(!upload->isEnabled() && !back->isEnabled() && cancel->isEnabled() && more->isEnabled());		// the CSV isn't there yet
		QTest::keyClick(user, Qt::Key_Return);
		WED_Download::sAsk = nullptr;
		QTRY_COMPARE(Text(dialog), QString("Airport metadata is ready."));
		QVERIFY(upload->isEnabled() && upload->isDefault());
		password->clear();
		QVERIFY(!upload->isEnabled());
		QTest::keyClicks(password, "x");
		user->clear();
		QVERIFY(!upload->isEnabled());
		QTest::keyClick(user, Qt::Key_Return);
		QTest::qWait(200);
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(sQuestions.isEmpty() && sGateway->Uploads().size() == uploads);

		FillIn(dialog);
		sGateway->hold = true;
		ClickTwice(dialog, upload);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		QCOMPARE(sQuestions.size(), 1);
		QCOMPARE(Shown(dialog), QString("result"));
		QCOMPARE(Result(dialog), QString("Uploading the airport. This can take a few minutes."));
		QVERIFY(dialog->findChild<QProgressBar *>("busy")->isVisible());
		for (QPushButton * b : { upload, back, cancel, more }) QVERIFY(!b->isEnabled());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible());
		CloseBox(dialog);
		QTest::qWait(50);
		QVERIFY(dialog && dialog->isVisible());
		ClickTwice(dialog, upload);
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTest::qWait(300);
		QVERIFY(dialog && dialog->isVisible());
		QCOMPARE(Shown(dialog), QString("result"));
		sGateway->hold = false;
		QTRY_VERIFY2(Result(dialog).contains("has been uploaded") && Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QVERIFY(sGateway->Uploads().back().find("First line\\nsecond") != string::npos);
		QCOMPARE(scenery_id(), 4711);
		QVERIFY(!dialog->findChild<QProgressBar *>("busy")->isVisible());
		QVERIFY(!upload->isEnabled() && !back->isEnabled() && cancel->isEnabled() && cancel->text() == "Close" && more->isEnabled());
		QCOMPARE(QApplication::focusWidget(), cancel);
		HeldReturn(dialog->windowHandle());									// it may have been held since the form
		QVERIFY(dialog && dialog->isVisible());
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_VERIFY(!dialog);
		QVERIFY(sAlerts.isEmpty());

		dialog = ExportToGateway(doc);
		QVERIFY(dialog && IsFilledIn(dialog));								// WED knows them until it ends
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		QCOMPARE(scenery_id(), 4711);
		doc.d->Save();
		WED_Document::WriteGlobalPrefs();
		GUI_Prefs_Write("WED");
		string logged(ftell(gLogFile), 0);
		rewind(gLogFile);
		QCOMPARE(fread(&logged[0], 1, logged.size(), gLogFile), logged.size());
		QVERIFY(logged.find("PUT /scenery") != string::npos);
		for (const string& text : { logged, ReadFile(sPrefsFile), ReadFile(doc.File()) }) QVERIFY(!text.empty() && text.find("not-a-password") == string::npos);
		doc.d->GetUndoMgr()->Undo();
		QCOMPARE(scenery_id(), 7);
#endif
	}

	void RunningWEDTests::gatewayExportClickTwice_data()		{ EachButtonLayout("layout"); }
	void RunningWEDTests::gatewayExportClickTwice()											// never a second upload, and nothing else that the user didn't mean
	{
#if HAS_GATEWAY
		QFETCH(int, layout);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		SetButtonLayout(dialog, layout);
		FillIn(dialog);
		QTest::qWait(50);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * cancel = Button(dialog, "Cancel");
		QCOMPARE(upload->x() > cancel->x(), layout == QDialogButtonBox::MacLayout || layout == QDialogButtonBox::GnomeLayout);
		const QList<QRect> first = Places(dialog);
		size_t uploads = sGateway->Uploads().size();
		for (int status : { 500, 401, 200 })
		{
			sGateway->upload_status = status;
			sGateway->SetUploadAnswer(status == 200 ? "{\"sceneryId\": 4711}" : string(3000, 'x'));		// far more than there is room for
			ClickTwice(dialog, upload);
			QTRY_VERIFY2(Result(dialog).contains(status == 200 ? "4711" : "xxx"), qPrintable(Result(dialog)));
			QTest::qWait(200);
			QCOMPARE(sGateway->Uploads().size(), ++uploads);
			QCOMPARE(Places(dialog), first);
			if (status == 200) break;
			QPlainTextEdit * text = dialog->findChild<QPlainTextEdit *>("answer");
			QVERIFY(text->verticalScrollBar()->maximum() > 0 && text->horizontalScrollBar()->maximum() == 0);
			ClickTwice(dialog, back);
			QVERIFY(dialog && dialog->isVisible());
			QCOMPARE(Shown(dialog), QString("form"));
			QCOMPARE(Places(dialog), first);
		}
#endif
	}

	void RunningWEDTests::gatewayExportReturn()												// starts an upload only after the user has typed something in the form
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QLineEdit * password = dialog->findChild<QLineEdit *>("password");
		auto key = [&](Qt::Key k) { QTest::keyClick(dialog->windowHandle(), k); };
		auto nothing_happens = [&](int questions)
		{
			key(Qt::Key_Return);
			key(Qt::Key_Enter);
			HeldReturn(dialog->windowHandle());
			QTest::qWait(150);
			return dialog && Shown(dialog) == "form" && IsFilledIn(dialog) && sQuestions.size() == questions;
		};
		FillIn(dialog);
		password->setFocus();
		HeldReturn(dialog->windowHandle());
		QTest::qWait(150);
		QVERIFY(Shown(dialog) == "form" && sQuestions.isEmpty());
		key(Qt::Key_Return);												// the answer to the question is "Cancel"
		QTRY_COMPARE(sQuestions.size(), 1);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QVERIFY(nothing_happens(1));

		sConfirmAnswer = 1;
		sGateway->upload_status = 500;
		sGateway->SetUploadAnswer("broken");
		password->setFocus();
		key(Qt::Key_End);
		key(Qt::Key_X);
		key(Qt::Key_Backspace);
		key(Qt::Key_Return);
		QTRY_VERIFY(Result(dialog).contains("broken"));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		HeldReturn(dialog->windowHandle());
		QCOMPARE(Shown(dialog), QString("result"));
		key(Qt::Key_Return);												// "Back" has the focus
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(nothing_happens(2));
		QVERIFY2(Text(dialog).contains("may have arrived"), qPrintable(Text(dialog)));
		key(Qt::Key_Escape);
		QTRY_VERIFY(!dialog);

		dialog = ExportToGateway(doc);										// everything is filled in
		QVERIFY(dialog);
		QVERIFY2(Text(dialog).contains("Return"), qPrintable(Text(dialog)));	// why it does nothing, although "Upload" looks as if it did
		QVERIFY(nothing_happens(2));
		dialog->findChild<QLineEdit *>("password")->setFocus();
		key(Qt::Key_End);
		key(Qt::Key_X);
		QVERIFY2(!Text(dialog).contains("Return"), qPrintable(Text(dialog)));
		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
		key(Qt::Key_Return);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));		// WED also forgets then that the first one may have arrived
		QCOMPARE(sGateway->Uploads().size(), uploads + 2);
#endif
	}

	void RunningWEDTests::gatewayExportRemembersUncertainUploads()							// until one succeeds. A new package can have the name of one from the test before: so each test must end without one
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QPointer<QDialog> dialog;
		auto open = [&] { delete dialog; dialog = ExportToGateway(doc); return dialog && Text(dialog).contains("may have arrived"); };
		auto upload = [&](int status, const QString& says)
		{
			sGateway->upload_status = status;
			FillIn(dialog);
			QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
			return QTest::qWaitFor([&] { return Result(dialog).contains(says); });
		};
		QVERIFY(!open() && dialog);
		QVERIFY(upload(500, "500"));
		QVERIFY(open());
		QVERIFY(upload(401, "401"));
		QVERIFY(open());													// that says nothing about the one before
		QVERIFY(!Text(dialog).contains("last upload"));
		QVERIFY2(Text(dialog).contains("Return") && !Text(dialog).contains("Click"), qPrintable(Text(dialog)));
		QTest::mouseClick(Button(dialog, "Cancel"), Qt::LeftButton);
		QTRY_VERIFY(!dialog);

		const int first = WED_GetCurrentAirport(doc.d)->GetID();
		QCOMPARE(AddTo(WED_GetWorld(doc.d), R"([{"class": "WED_Airport", "props": {"hierarchy.name": "Other"}}])"), string());
		auto select = [&](WED_Thing * t) { t->StartOperation("Select"); WED_GetSelect(doc.d)->Select(t); t->CommitOperation(); };
		select(doc.Find("Other"));
		QVERIFY(!open() && dialog);
		delete dialog;
		select(dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(first)));
		QVERIFY(open());
		QVERIFY(upload(200, "4711"));
		QVERIFY(!open() && dialog);

		FillIn(dialog);														// the document closes before the answer comes
		const size_t uploads = sGateway->Uploads().size();
		sGateway->hold = true;
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		doc.d->Save();
		QVERIFY(doc.d->TryClose());
		QTRY_VERIFY(!dialog && !doc.IsOpen());
		sGateway->hold = false;
		Open(doc);
		select(dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(first)));
		QVERIFY(open());
		QVERIFY(upload(200, "4711"));
		delete dialog;
#endif
	}

	void RunningWEDTests::quitDuringUpload()
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		const int airport = WED_GetCurrentAirport(doc.d)->GetID();
		auto upload = [&](QDialog * dialog)
		{
			FillIn(dialog);
			QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		};
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		const size_t uploads = sGateway->Uploads().size();
		sGateway->hold = true;
		auto go_on = qScopeGuard([] { sGateway->hold = false; sWhileTold = nullptr; });
		upload(dialog);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		doc.d->Save();
		int open = -1;
		sWhileTold = [&] { open = WED_StartWindow::CountOpenDocuments(); };
		QVERIFY(gApplication->CanQuit());									// all of a quit but its end
		QVERIFY(!dialog && !doc.IsOpen());
		QCOMPARE(sAlerts.size(), 1);
		QVERIFY2(sAlerts[0].contains("XTST") && sAlerts[0].contains("may have arrived"), qPrintable(sAlerts[0]));
		QCOMPARE(open, 0);
		QVERIFY(gApplication->CanQuit());
		QCOMPARE(sAlerts.size(), 1);										// only once

		sGateway->hold = false;												// see gatewayExportRemembersUncertainUploads
		Open(doc);
		WED_Thing * apt = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(airport));
		apt->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
		dialog = ExportToGateway(doc);
		QVERIFY(dialog && Text(dialog).contains("may have arrived"));
		upload(dialog);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		delete dialog;
		QVERIFY(doc.d->TryClose() && gApplication->CanQuit());
		QCOMPARE(sAlerts.size(), 1);
#endif
	}

	void RunningWEDTests::answerDuringTheQuit_data()
	{
		QTest::addColumn<bool>("saving");									// it comes when the document has begun to save, else just before the quit
		QTest::addColumn<int>("status");
		QTest::addColumn<QString>("says");									// the alert, or nothing
		QTest::newRow("before, uploaded") << false << 200 << "";
		QTest::newRow("before, refused") << false << 401 << "401";
		QTest::newRow("saving, uploaded") << true << 200 << "4711";
		QTest::newRow("saving, refused") << true << 401 << "401";
		QTest::newRow("saving, failed") << true << 500 << "500";
	}
	void RunningWEDTests::answerDuringTheQuit()												// and the timer that looks for it hasn't seen it
	{
#if HAS_GATEWAY
		QFETCH(bool, saving);
		QFETCH(int, status);
		QFETCH(QString, says);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		const int airport = WED_GetCurrentAirport(doc.d)->GetID();
		auto apt = [&] { return dynamic_cast<WED_Airport *>(doc.d->GetArchive()->Fetch(airport)); };
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		const size_t uploads = sGateway->Uploads().size();
		sGateway->hold = true;
		sGateway->upload_status = status;
		auto go_on = qScopeGuard([] { sGateway->hold = false; sGateway->upload_status = 200; gFileStepHook = nullptr; });
		FillIn(dialog);
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		if (!saving) doc.d->Save();
		QCOMPARE(doc.d->IsDirty(), saving);
		auto answer = [] { if (sGateway->hold.exchange(false)) QThread::sleep(1); };		// no event loop, so no timer
		if (saving) gFileStepHook = [&](const char *, const char *) { answer(); return 0; };
		else answer();
		sSavePrompts = 0;
		sSaveAnswers = { close_Save };
		QVERIFY(gApplication->CanQuit());
		gFileStepHook = nullptr;
		QVERIFY(!sGateway->hold && !dialog && !doc.IsOpen());
		QCOMPARE(sSavePrompts, int(saving || status == 200));
		QCOMPARE(sAlerts.size(), says.isEmpty() ? 0 : 1);
		if (!says.isEmpty())
		{
			QVERIFY2(sAlerts[0].contains("XTST") && sAlerts[0].contains(says) && !sAlerts[0].contains("before the Gateway"), qPrintable(sAlerts[0]));
			QCOMPARE(sAlerts[0].contains("may have arrived"), status == 500);
		}

		sGateway->upload_status = 200;
		Open(doc);
		QCOMPARE(apt()->GetSceneryID() == 4711, !saving && status == 200);
		apt()->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(apt());
		apt()->CommitOperation();
		dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QCOMPARE(Text(dialog).contains("may have arrived"), status == 500);
		if (status == 500)													// see gatewayExportRemembersUncertainUploads
		{
			FillIn(dialog);
			QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
			QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		}
		delete dialog;
#endif
	}

	void RunningWEDTests::uncertainUploadIsToldOnce()										// by the form of the next upload, so the next quit says nothing
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		const int airport = WED_GetCurrentAirport(doc.d)->GetID();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		const size_t uploads = sGateway->Uploads().size();
		sGateway->hold = true;
		auto go_on = qScopeGuard([] { sGateway->hold = false; });
		FillIn(dialog);
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		doc.d->Save();
		QVERIFY(doc.d->TryClose() && !dialog);								// no quit, as an agent does it
		sGateway->hold = false;
		Open(doc);
		WED_Thing * apt = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(airport));
		apt->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
		dialog = ExportToGateway(doc);
		QVERIFY(dialog && Text(dialog).contains("may have arrived"));
		FillIn(dialog);
		sGateway->upload_status = 401;										// leaves it uncertain
		auto status = qScopeGuard([] { sGateway->upload_status = 200; });
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("401"), qPrintable(Result(dialog)));
		delete dialog;
		doc.d->Save();
		QVERIFY(gApplication->CanQuit());
		QCOMPARE(sAlerts, QStringList());

		sGateway->upload_status = 200;										// see gatewayExportRemembersUncertainUploads
		Open(doc);
		apt = dynamic_cast<WED_Thing *>(doc.d->GetArchive()->Fetch(airport));
		apt->StartOperation("Select");
		WED_GetSelect(doc.d)->Select(apt);
		apt->CommitOperation();
		dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		delete dialog;
#endif
	}

	void RunningWEDTests::gatewayExportKeepsMetadata()										// the list that was there when WED said so
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		QTemporaryDir dir;
		const QString csv = dir.filePath("metadata.csv");
		QVERIFY(QFile::copy(QString::fromStdString(gFileCache.url_to_cache_path(WED_MetadataCSVRequest())), csv));
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return WED_file_cache_response(-1, "", cache_error_type_none, csv.toStdString(), cache_status_available); };
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		QVERIFY(QFile::remove(csv));
		FillIn(dialog);
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
#endif
	}

	void RunningWEDTests::gatewayExportHeldReturn()											// it doesn't answer the real question either
	{
#if HAS_GATEWAY
		if (APL) QSKIP("needs real keys: the question is a box of AppKit's own");
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		dialog->findChild<QLineEdit *>("password")->setFocus();
		bool asked = false, still_there = false;
		QTimer watch;
		connect(&watch, &QTimer::timeout, [&]
		{
			QPointer<QMessageBox> box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!box || !box->isVisible()) return;
			watch.stop();
			asked = QTest::qWaitForWindowFocused(box) && box->text().contains("warnings");
			HeldReturn(box->windowHandle());
			still_there = box && box->isVisible();
			if (box) box->escapeButton()->click();
		});
		watch.start(20);
		gPlatformModalHooks = nullptr;
		auto hooks = qScopeGuard([] { gPlatformModalHooks = &kHooks; });
		QTest::keyClick(dialog->windowHandle(), Qt::Key_Return);
		QTRY_VERIFY(asked);
		QVERIFY(still_there);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QCOMPARE(sGateway->Uploads().size(), uploads);
#endif
	}

	void RunningWEDTests::gatewayExportFails_data()
	{
		QTest::addColumn<int>("status");
		QTest::addColumn<QString>("answer");
		QTest::addColumn<QString>("says");
		QTest::addColumn<bool>("may_have_arrived");
		QTest::newRow("refused")		<< 401 << "bad password" << "bad password" << false;
		QTest::newRow("server error")	<< 500 << "" << "500" << true;
		QTest::newRow("no answer")		<< 200 << "" << "not able to confirm" << true;
	}
	void RunningWEDTests::gatewayExportFails()
	{
#if HAS_GATEWAY
		QFETCH(int, status);
		QFETCH(QString, answer);
		QFETCH(QString, says);
		QFETCH(bool, may_have_arrived);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		sGateway->upload_status = status;
		sGateway->SetUploadAnswer(answer.toStdString());
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload"), * back = Button(dialog, "Back"), * close = Button(dialog, "Cancel");
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains(says), qPrintable(Result(dialog)));
		QCOMPARE(Result(dialog).contains("may have arrived"), may_have_arrived);
		QVERIFY(back->isEnabled() && !upload->isEnabled() && close->isEnabled() && close->text() == "Close");
		QVERIFY(!dialog->findChild<QProgressBar *>("busy")->isVisible());
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 7);
		QTest::mouseClick(back, Qt::LeftButton);
		QCOMPARE(Shown(dialog), QString("form"));
		QVERIFY(IsFilledIn(dialog) && upload->isEnabled() && !back->isEnabled() && close->text() == "Cancel");
		QCOMPARE(Text(dialog).contains("may have arrived"), may_have_arrived);		// also where the user can start the next one
		QCOMPARE(QApplication::focusWidget(), dialog->findChild<QLineEdit *>("password"));

		sGateway->upload_status = 200;
		sGateway->SetUploadAnswer();
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 2);
		QCOMPARE(WED_GetCurrentAirport(doc.d)->GetSceneryID(), 4711);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::gatewayExportStops()												// before anything is sent
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload");
		QTest::mouseClick(upload, Qt::LeftButton);							// "Cancel" to the question about warnings
		QTRY_COMPARE(sQuestions.size(), 1);
		QTRY_COMPARE(Shown(dialog), QString("form"));
		QVERIFY(IsFilledIn(dialog) && upload->isEnabled() && sAlerts.isEmpty());

		WED_Airport * apt = WED_GetCurrentAirport(doc.d);					// only MCP can do this now
		apt->StartOperation("Hide");
		SetHidden(apt);
		apt->CommitOperation();
		QTest::mouseClick(upload, Qt::LeftButton);
		QTRY_VERIFY2(Result(dialog).contains("Unhide it"), qPrintable(Result(dialog)));
		QVERIFY(Button(dialog, "Back")->isEnabled() && !upload->isEnabled());
		QTest::qWait(200);
		QCOMPARE(sGateway->Uploads().size(), uploads);
#endif
	}

	void RunningWEDTests::gatewayExportBadMetadata()											// for example the login page of a network
	{
#if HAS_GATEWAY
		QTemporaryDir dir;
		QFile file(dir.filePath("metadata.csv"));
		QVERIFY(file.open(QIODevice::WriteOnly) && file.write("<html>\n<body>Log in to this network</body>\n</html>\n") > 0);
		file.close();
		WED_file_cache_response answer(0, "broken", cache_error_type_client_side, "", cache_status_error);
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return answer; };
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");
		gApplication->MenuPicked(doc.w, wed_ExportToGateway);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog);
		FillIn(dialog);
		QPushButton * upload = dialog->findChild<QPushButton *>("upload");
		QTRY_VERIFY(Text(dialog).contains("broken"));						// and WED goes on asking
		QVERIFY(!upload->isEnabled());
		answer = WED_file_cache_response(-1, "", cache_error_type_none, file.fileName().toStdString(), cache_status_available);
		QTRY_VERIFY2(Text(dialog).contains("can't be read"), qPrintable(Text(dialog)));
		QVERIFY(!upload->isEnabled() && !file.exists());
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
#endif
	}

	void RunningWEDTests::gatewayExportAirportGone_data()
	{
		QTest::addColumn<bool>("sent");
		QTest::newRow("before") << false;
		QTest::newRow("during the upload") << true;
	}
	void RunningWEDTests::gatewayExportAirportGone()											// only MCP can do this while the dialog is open
	{
#if HAS_GATEWAY
		QFETCH(bool, sent);
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc doc = NewDoc();
		GATEWAY_READY(doc);
		sConfirmAnswer = 1;
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog);
		FillIn(dialog);
		auto undo_all = [&] { while (doc.d->GetUndoMgr()->HasUndo()) doc.d->GetUndoMgr()->Undo(); };
		sGateway->hold = sent;
		if (!sent) undo_all();
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		if (sent)
		{
			QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
			undo_all();
			sGateway->hold = false;
		}
		QVERIFY(!doc.Find("Test Airport"));
		QTRY_VERIFY2(Result(dialog).contains("gone") && Result(dialog).contains("4711") == sent, qPrintable(Result(dialog)));
		QTest::qWait(100);
		QCOMPARE(sGateway->Uploads().size(), uploads + sent);
		QCOMPARE(CountUndos(doc), 0);
		QVERIFY(sAlerts.isEmpty());
#endif
	}

	void RunningWEDTests::gatewayExportOtherDocument()										// asks for the same while the first upload runs
	{
#if HAS_GATEWAY
		auto target = qScopeGuard([before = gExportTarget] { gExportTarget = before; });
		ExtraLibrary lib(X_PLANES_LIBRARY);
		Doc docs[2] = { NewDoc(), NewDoc() };
		Front(docs[1]);
		FILL(docs[1]);
		SELECT_AIRPORT(docs[1], "XGWA");
		Front(docs[0]);
		GATEWAY_READY(docs[0]);
		sConfirmAnswer = 1;
		const size_t uploads = sGateway->Uploads().size();
		QPointer<QDialog> dialog = ExportToGateway(docs[0]);
		QVERIFY(dialog);
		FillIn(dialog);
		sGateway->hold = true;
		QTest::mouseClick(dialog->findChild<QPushButton *>("upload"), Qt::LeftButton);
		QTRY_COMPARE(sGateway->Uploads().size(), uploads + 1);
		ImplOf(docs[1].w)->raise();
		ImplOf(docs[1].w)->activateWindow();
		QTest::qWait(300);
		WED_DoExportToGateway(docs[1].d);
		QVERIFY(dialog && ShownDialog() == dialog && Shown(dialog) == "result" && Result(dialog).contains("Uploading"));
		QTest::qWait(100);
		sGateway->hold = false;
		QTRY_VERIFY2(Result(dialog).contains("4711"), qPrintable(Result(dialog)));
		QCOMPARE(sGateway->Uploads().size(), uploads + 1);
		QCOMPARE(WED_GetCurrentAirport(docs[0].d)->GetSceneryID(), 4711);
		QVERIFY(WED_GetCurrentAirport(docs[1].d)->GetSceneryID() != 4711);
#endif
	}

	void RunningWEDTests::gatewayExportKeepsTypedText()										// see aptImportKeepsTypedText
	{
#if HAS_GATEWAY
		Doc doc = NewDoc();
		FILL(doc);
		SELECT_AIRPORT(doc, "XTST");
		string name;
		WED_GetCurrentAirport(doc.d)->GetName(name);
		EditName(doc, name.c_str());
		if (QTest::currentTestFailed()) return;
		doc.Type("Typed");
		QPointer<QDialog> dialog = ExportToGateway(doc);
		QVERIFY(dialog && dialog->findChild<QLabel *>("airport")->text().contains("Typed"));
		WED_GetCurrentAirport(doc.d)->GetName(name);
		QCOMPARE(name, string("Typed"));
#endif
	}

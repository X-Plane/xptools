#ifndef FakeGateway_H
#define FakeGateway_H

// A Gateway for the tests, on a free port of 127.0.0.1. It makes up its answers and knows only the addresses in Answer() and MakeSpecials().
// Include it before Qt and OpenGL, as httplib.h wants to come before windows.h.

#include <httplib.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "FileUtils.h"
#include "zip.h"
#include <atomic>
#include <mutex>
#include <thread>

struct FakeGateway {
	std::atomic<bool>	hold = false;					// answers wait while this is true; they stop waiting when the server ends
	std::atomic<int>	upload_status = 200;			// of the next uploads

	FakeGateway(void)
	{
		MakeSpecials();
		SetUploadAnswer();
		mServer.set_pre_routing_handler([this](const httplib::Request& req, httplib::Response&)
		{
			std::lock_guard<std::mutex> lock(mMutex);
			mRequests.push_back(req.method + " " + req.path);
			return httplib::Server::HandlerResponse::Unhandled;
		});
		// curl asks before it sends more than 1 MB. A redirect that comes then is the only one after which it can send the body elsewhere.
		mServer.set_expect_100_continue_handler([this](const httplib::Request&, httplib::Response& res) -> int
		{
			std::lock_guard<std::mutex> lock(mMutex);
			if (mUploadLocation.empty()) return httplib::StatusCode::Continue_100;
			res.set_header("Location", mUploadLocation);
			return res.status = upload_status;
		});
		auto handler = [this](const httplib::Request& req, httplib::Response& res) { Answer(req, res); };
		// Reads the body evenly in about 5 seconds, as over a slow connection. These don't count as uploads.
		mServer.Put("/slow", [this](const httplib::Request& req, httplib::Response& res, const httplib::ContentReader& read)
		{
			const double total = double(req.get_header_value_u64("Content-Length"));
			const auto start = std::chrono::steady_clock::now();
			size_t got = 0;
			read([&](const char *, size_t n)
			{
				got += n;
				std::this_thread::sleep_until(start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(5 * got / total)));
				return !mEnding;
			});
			res.set_content(to_string(got), "text/plain");
		});
		mServer.Get(".*", handler);
		mServer.Put(".*", handler);
		mServer.Post(".*", handler);
		mServer.set_read_timeout(1);				// so long it waits for a request, and what isn't HTTP never becomes one
		mPort = mServer.bind_to_any_port("127.0.0.1");
		if (mPort <= 0) qFatal("no port for the fake Gateway");
		mThread = std::thread([this] { mServer.listen_after_bind(); });
		mServer.wait_until_ready();
	}
	~FakeGateway()
	{
		mEnding = true;
		mServer.stop();
		mThread.join();
	}

	// To the next uploads. The location is for a status that redirects.
	void			SetUploadAnswer(const string& answer = "{\"sceneryId\": 4711}", const string& location = string())
	{
		std::lock_guard<std::mutex> lock(mMutex);
		mUploadAnswer = answer;
		mUploadLocation = location;
	}

	string			Url(void) const			{ return "http://127.0.0.1:" + to_string(mPort) + "/"; }
	vector<string>	Requests(void)			{ std::lock_guard<std::mutex> lock(mMutex); return mRequests; }		// "GET /airports" and so on
	vector<string>	Uploads(void)			{ std::lock_guard<std::mutex> lock(mMutex); return mUploads; }		// their bodies

	// What the real one answers for a scenery ID
	static string	Pack(int id, const string& icao, const QByteArray& zip)
	{
		return "{\"scenery\": {\"sceneryId\": " + to_string(id) + ", \"parentId\": null, \"icao\": \"" + icao + "\", \"masterZipBlob\": \"" + zip.toBase64().toStdString() + "\"}}";
	}
	static QByteArray	Zip(const map<string, string>& files, const string& prefix = string())		// the prefix goes before each name in the zip
	{
		// Not from files in a folder: on Windows and the Mac, two names that differ only in case would be the same file there
		QTemporaryDir dir;
		const QString path = dir.filePath("pack.zip");
		zipFile zip = zipOpen(QDir::toNativeSeparators(path).toUtf8().constData(), 0);
		if (!zip) qFatal("can't make a zip");
		const zip_fileinfo info = { };
		for (auto& f : files)
			if (zipOpenNewFileInZip(zip, (prefix + f.first).c_str(), &info, nullptr, 0, nullptr, 0, nullptr, Z_DEFLATED, Z_DEFAULT_COMPRESSION) != 0 ||
				zipWriteInFileInZip(zip, const_cast<char *>(f.second.data()), unsigned(f.second.size())) != 0 || zipCloseFileInZip(zip) != 0) qFatal("can't write a zip");
		if (zipClose(zip, nullptr) != 0) qFatal("can't end a zip");
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly)) qFatal("no zip");
		return file.readAll();
	}
	static map<string, string>	PackFiles(const string& icao, int lat, bool flatten = false)		// a runway, an object and an exclusion zone round it
	{
		const string at = to_string(lat);
		return {
			{ icao + ".dat", "I\n1100 Version\n\n1 100 0 0 " + icao + " Field of " + icao + "\n" + (flatten ? "1302 flatten 1\n" : "") +
				"100 45.00 1 0 0.25 0 2 0 09 " + at + ".00000000 -071.00000000 0 0 1 0 0 0 27 " + at + ".00000000 -070.98000000 0 0 1 0 0 0\n\n99\n" },
			{ icao + ".txt", "PROPERTY sim/west -180\nPROPERTY sim/east 180\nPROPERTY sim/north 90\nPROPERTY sim/south -90\nPROPERTY sim/planet earth\nPROPERTY sim/overlay 1\n"
				"PROPERTY sim/exclude_obj -71.000000/" + at + ".001000/-70.990000/" + at + ".003000\n"
				"OBJECT_DEF test/a/one.obj\nOBJECT 0 -70.995000000 " + at + ".002000000 90.000000\n" },
			{ icao + "_Scenery_Pack.zip", "not looked at" } };
	}

	// The two files whose addresses don't follow --gateway_api_url. For the folder that --cache names, before WED starts.
	void	SeedCache(const QDir& folder)
	{
		const QDir cache(folder.filePath("wed_file_cache"));
		cache.mkpath("scenery_packs");
		const std::pair<const char *, const char *> files[] = {
			{ "airport_metadata.csv",	"airport_id,city,country,faa_code,iata_code,icao_code,state,region_code,datum_lat,datum_lon,transition_alt,transition_level\n"
										"XTST,Testville,USA United States,,,,,,,,,\n"		// the Gateway wants the code of the country
										"XGWA,Alphaville,Testland,,,,,,,,,\n" },
			{ "runway_coordinates.txt",	"2610 - effective 2026 October 01 - Runway Pavement End Coordinates\n" } };
		for (auto& f : files)
		{
			const QString path = cache.filePath(QString("scenery_packs/") + f.first);
			Write(path, f.second);
			// WED deletes a file without this one. 1 is cache_domain_metadata_csv.
			Write(path + ".cache_object_info", "{\"domain\": 1, \"last_time_modified\": " + QByteArray::number(qint64(time(nullptr))) + "}");
		}
	}

private:

	static void	Write(const QString& path, const QByteArray& text)
	{
		QFile file(path);
		if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size()) qFatal("can't write %s", qPrintable(path));
	}

	static string	Quoted(const char * text)		{ return text ? "\"" + string(text) + "\"" : "null"; }

	static string	Version(int id, int parent, const char * uploaded, const char * accepted, const char * approved, const char * status, const char * artist = nullptr, const char * moderator = nullptr)
	{
		return "{\"sceneryId\": " + to_string(id) + ", \"parentId\": " + (parent ? to_string(parent) : "null") + ", \"userId\": 1, \"userName\": \"Tester " + to_string(id % 10) +
			"\", \"dateUploaded\": " + Quoted(uploaded) + ", \"dateAccepted\": " + Quoted(accepted) + ", \"dateApproved\": " + Quoted(approved) + ", \"dateDeclined\": null, \"type\": \"3\", "
			"\"features\": null, \"artistComments\": " + Quoted(artist) + ", \"moderatorComments\": " + Quoted(moderator) + ", \"Status\": " + Quoted(status) + "}";
	}

	// Airports that differ from all the others. Those with "hold" in the tests need one of their own for each test, as WED's cache has them afterwards.
	void	MakeSpecials(void)
	{
		auto airport = [this](const string& id, int recommended, const string& versions, const string& pack, const string& more = string())
		{
			// JsonCpp takes the last one if a member comes twice, so "more" can replace those before it
			mSpecialAirports += ", {\"AirportCode\": \"" + id + "\", \"AirportName\": \"Field of " + id + "\", \"Deprecated\": null, \"AcceptedSceneryCount\": 1, \"ApprovedSceneryCount\": 1, "
				"\"ExcludeSubmissions\": 0, \"RecommendedSceneryId\": " + (recommended ? to_string(recommended) : "null") + ", \"checkedOutBy\": null, \"checkOutEndDate\": null, "
				"\"metadata\": null" + (more.empty() ? "" : ", " + more) + "}";
			++mSpecialCount;
			if (!versions.empty())
				mAnswers["/airport/" + id] = "{\"airport\": {\"icao\": \"" + id + "\", \"recommendedSceneryId\": " + to_string(recommended) + ", \"scenery\": [" + versions + "]}}";
			if (!pack.empty()) mAnswers["/scenery/" + to_string(recommended)] = pack;
		};
		auto approved = [](int id) { return Version(id, 0, "2020-01-02T03:04:05.000Z", "2020-01-03T03:04:05.000Z", "2020-01-04T03:04:05.000Z", "Approved"); };
		auto like_a = [&](int id)			// declined after it was accepted, never accepted, recommended
		{
			return Version(id - 1, 0, "2019-05-06T07:08:09.000Z", "2019-05-07T07:08:09.000Z", nullptr, "Declined", nullptr, "Runway is missing") + ", " +
				Version(id - 2, 0, "2019-04-06T07:08:09.000Z", nullptr, nullptr, "Uploaded") + ", " +
				Version(id, id - 1, "2021-11-25T05:19:49.000Z", "2021-11-26T00:37:47.000Z", "2021-11-27T00:00:00.000Z", "Approved", "First line\\nsecond <b>line</b>");
		};
		auto pack = [](int id, const string& icao, int lat, bool flatten = false) { return Pack(id, icao, Zip(PackFiles(icao, lat, flatten))); };

		airport("XGWA", 95001, like_a(95001), pack(95001, "XGWA", 41), "\"checkedOutBy\": \"Tester 7\", \"checkOutEndDate\": \"2030-01-01T00:00:00.000Z\", "
			"\"metadata\": {\"city\": \"Alphaville\", \"icao_code\": \"XGWA\", \"faa_code\": \"GWA\", \"local_code\": \"XGWA\"}");
		airport("XGWB", 88001, approved(88001), pack(88001, "XGWB", 42, true));
		airport("XGWC", 95100, Version(95101, 95100, "2022-02-02T02:02:02.000Z", "2022-02-03T02:02:02.000Z", nullptr, "Accepted") + ", " + approved(95100), pack(95100, "XGWC", 43),
			"\"AcceptedSceneryCount\": 2");
		mAnswers["/scenery/95101"] = pack(95101, "XGWC", 43);
		airport("XGWF", 95300, Version(95301, 95300, "2022-03-03T03:03:03.000Z", nullptr, nullptr, "Accepted") + ", " + approved(95300), "", "\"AcceptedSceneryCount\": 2");		// accepted, nobody knows when
		airport("XGWG", 95350, "", "", "\"AcceptedSceneryCount\": 2");			// a version waits, but there is no list of them
		airport("XGWM", 95750, approved(95750), pack(95750, "XGWA", 46));	// a pack from when it had another ID
		airport("XGWL", 95770, approved(95770), pack(95771, "XGWL", 47));	// another pack than the one asked for
		airport("XGWN", 0, "", "");
		airport("XGWD", 95200, approved(95200), "", "\"Deprecated\": 1, \"ExcludeSubmissions\": 1");
		airport("XGWE", 95500, approved(95500), "");
		mBroken = "/scenery/95500";
		airport("XGWZ", 95600, approved(95600), Pack(95600, "XGWZ", Zip({ { "XGWZ.dat", "I\n1100 Version\n\n99\n" } })));
		airport("XGWK", 95650, approved(95650), Pack(95650, "XGWK", Zip({ { "XGWK.dat", "Dear reader,\nthis is no apt.dat.\n" } })));
		airport("XGWJ", 95700, approved(95700), "<html>Sorry</html>");
		auto damaged = PackFiles("XGWP", 48);
		damaged["XGWP.txt"] += "OBJECT 9 -70.99 48 0\n";						// there is only number 0
		airport("XGWP", 95960, approved(95960), Pack(95960, "XGWP", Zip(damaged)));
		airport("XGWH", 95800, like_a(95800), pack(95800, "XGWH", 44));
		airport("XGWI", 95900, like_a(95900), pack(95900, "XGWI", 45));
	}

	string	Airports(void) const
	{
		const int count = 41000;			// about as many as the real one has
		string all = "{\"total\": " + to_string(count + mSpecialCount) + ", \"airports\": [";
		for (int n = 0; n < count; ++n)
		{
			char one[600];
			snprintf(one, sizeof(one), "%s{\"AirportCode\": \"X%05d\", \"AirportName\": \"Test Field %d\", \"AirportClass\": null, \"Latitude\": %d, \"Longitude\": %d, "
				"\"Elevation\": 0, \"Deprecated\": null, \"DeprecatedInFavorOf\": null, \"AcceptedSceneryCount\": 1, \"ApprovedSceneryCount\": 1, "
				"\"ExcludeSubmissions\": 0, \"RecommendedSceneryId\": %d, \"Status\": \"Scenery Submitted\", \"SceneryType\": 0, \"SubmissionCount\": 1, "
				"\"checkedOutBy\": null, \"checkOutEndDate\": null, \"attributes\": null, \"metadata\": null}",
				n ? ", " : "", n, n, n % 120 - 60, n % 360 - 180, 100000 + n);
			all += one;
		}
		return all + mSpecialAirports + "]}";
	}

	void	Answer(const httplib::Request& req, httplib::Response& res)
	{
		const bool get = req.method == "GET", upload = !get && req.path == "/scenery";
		if (upload)
		{
			std::lock_guard<std::mutex> lock(mMutex);
			mUploads.push_back(req.body);
		}
		while (hold && !mEnding) std::this_thread::sleep_for(std::chrono::milliseconds(10));

		if (upload)
		{
			res.status = upload_status;
			std::lock_guard<std::mutex> lock(mMutex);
			res.set_content(mUploadAnswer, "application/json");
			if (!mUploadLocation.empty()) res.set_header("Location", mUploadLocation);
		}
		else if (get && req.path == "/airports")
			res.set_content(Airports(), "application/json");
		else if (get && req.path == "/file")
			res.set_content(string(1000, 'x'), "application/octet-stream");
		else if (get && req.path == "/huge")		// says so, but ends after a few bytes
			res.set_content_provider(20000000000000, "application/octet-stream", [](size_t at, size_t, httplib::DataSink& sink) { return at == 0 && sink.write("not much", 8); });
		else if (get && req.path.compare(0, 8, "/status/") == 0)
		{
			res.status = atoi(req.path.c_str() + 8);
			res.set_content("test", "text/plain");
		}
		else if (get && req.path == mBroken)
		{
			res.status = 500;
			res.set_content("Internal error", "text/plain");
		}
		else if (auto found = mAnswers.find(req.path); get && found != mAnswers.end())
			res.set_content(found->second, "application/json");
		else								// as the real one
		{
			res.status = 404;
			res.set_content("No scenery found", "text/plain");
		}
	}

	map<string, string>	mAnswers;			// these four don't change once the server runs
	string				mSpecialAirports, mBroken;
	int					mSpecialCount = 0;
	httplib::Server		mServer;
	int					mPort = 0;
	std::thread			mThread;
	std::atomic<bool>	mEnding = false;
	std::mutex			mMutex;				// for the next ones
	vector<string>		mRequests, mUploads;
	string				mUploadAnswer, mUploadLocation;
};

#endif

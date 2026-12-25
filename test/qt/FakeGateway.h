#ifndef FakeGateway_H
#define FakeGateway_H

// A Gateway for the tests, on a free port of 127.0.0.1. It makes up its answers and knows only the addresses in Answer().
// Include it before Qt and OpenGL, as httplib.h wants to come before windows.h.

#include <httplib.h>

#include <QDir>
#include <QFile>
#include <atomic>
#include <mutex>
#include <thread>

struct FakeGateway {
	std::atomic<bool>	hold = false;					// answers wait while this is true; they stop waiting when the server ends
	std::atomic<int>	upload_status = 200;			// of the next uploads

	FakeGateway(void)
	{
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
		mServer.Get(".*", handler);
		mServer.Put(".*", handler);
		mServer.Post(".*", handler);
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

	// The two files whose addresses don't follow --gateway_api_url. For the folder that --cache names, before WED starts.
	void	SeedCache(const QDir& folder)
	{
		const QDir cache(folder.filePath("wed_file_cache"));
		cache.mkpath("scenery_packs");
		const std::pair<const char *, const char *> files[] = {
			{ "airport_metadata.csv",	"airport_id,city,country,faa_code,iata_code,icao_code,state,region_code,datum_lat,datum_lon,transition_alt,transition_level\n"
										"XTST,Testville,Testland,,,,,,,,,\n"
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

	static string	Airports(void)
	{
		const int count = 41000;			// about as many as the real one has
		string all = "{\"total\": " + to_string(count) + ", \"airports\": [";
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
		return all + "]}";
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
		else if (get && req.path.compare(0, 8, "/status/") == 0)
		{
			res.status = atoi(req.path.c_str() + 8);
			res.set_content("test", "text/plain");
		}
		else								// as the real one
		{
			res.status = 404;
			res.set_content("No scenery found", "text/plain");
		}
	}

	httplib::Server		mServer;
	int					mPort = 0;
	std::thread			mThread;
	std::atomic<bool>	mEnding = false;
	std::mutex			mMutex;				// for the next ones
	vector<string>		mRequests, mUploads;
	string				mUploadAnswer, mUploadLocation;
};

#endif

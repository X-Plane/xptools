/*
 * Copyright (c) 2014, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */


#include "WED_GatewayImport.h"
#include "WED_DSFImport.h"

#if HAS_GATEWAY
#include "FileUtils.h"
#include "PlatformUtils.h"
#include <json/json.h>
#include "RAII_Classes.h"
#include "unzip.h"
#include "DSFLib.h"

#include "WED_Document.h"
#include "WED_Globals.h"
#include "WED_GroupCommands.h"
#include "WED_MapPane.h"
#include "WED_PropertyPane.h"

#include "WED_AptIE.h"
#include "WED_ToolUtils.h"
#include "WED_HierarchyUtils.h"
#include "WED_Airport.h"
#include "WED_ExclusionZone.h"
#include "WED_MetaDataDefaults.h"

#if DEV
//If you want to have the zip,dsf.txt, and apt.dat stay on the HDD instead of being deleted instantly
#define SAVE_ON_HDD 0
#endif

//--Reading what the Gateway sends, and importing it. The window is in WED_GatewayImportDialog.qt.cpp--

#define MAX_UNPACKED	(200 * 1024 * 1024)		// bytes of one file in a pack. Large airports have a few MB; a small zip can also hold gigabytes of zeros.

extern "C" void decode( const char * startP, const char * endP, char * destP, char ** out);

// These throw, as JsonCpp does by itself: a member that isn't of the type we expect ends the reading
static const Json::Value&	Expect(const Json::Value& v, Json::ValueType type)
{
	if (v.type() != type) throw std::runtime_error("wrong type");
	return v;
}

static Json::Value	ParseAnswer(const string& json)
{
	Json::Value root;
	if (!Json::Reader().parse(json, root)) throw std::runtime_error("no JSON");
	Expect(root, Json::objectValue);
	return root;
}

static void	AddCode(string& codes, const string& code)
{
	if (code.empty() || ("," + codes + ",").find("," + code + ",") != string::npos) return;
	codes += (codes.empty() ? "" : ",") + code;
}

// Names from the server become names of files in the package: they must not lead out of it
static bool	IsBadName(const string& name)
{
	for (unsigned char c : name) if (c < ' ' || c == '/' || c == '\\' || c == ':') return true;
	return name.empty() || name == "." || name == "..";
}

static bool	IsLibrary(const string& icao)			// its .txt would be the user's library.txt
{
	return strcasecmp(icao.c_str(), "library") == 0;
}

bool	WED_ReadGatewayAirports(const string& json, vector<GatewayAirport>& out, string& error)
{
	out.clear();
	try
	{
		const Json::Value root = ParseAnswer(json);
		for (const Json::Value& one : Expect(root["airports"], Json::arrayValue))
		{
			const int accepted = Expect(one, Json::objectValue)["AcceptedSceneryCount"].asInt();
			if (accepted < 0) continue;

			GatewayAirport apt = { };
			apt.icao = one["AirportCode"].asString();
			apt.name = one["AirportName"].asString();
			const Json::Value& meta = one["metadata"];
			if (!meta.empty())
				for (const char * key : { "icao_code", "faa_code", "local_code" }) AddCode(apt.codes, meta[key].asString());

			apt.has_accepted = accepted > one["ApprovedSceneryCount"].asInt();
			const int recommended = one["RecommendedSceneryId"].asInt();
			if (gModeratorMode)
			{
				if (!apt.has_accepted) apt.scenery_id = recommended;
			}
			else
			{
				if (one["ExcludeSubmissions"].asInt())
				{
					apt.date = "Indefinitely";
					apt.artist = "Gateway Moderator";
				}
				else if (const string artist = one["checkedOutBy"].asString(); !artist.empty())
				{
					apt.date = one["checkOutEndDate"].asString().substr(0, 10);
					apt.artist = artist;
				}
				if (one["Deprecated"].asInt() == 0) apt.scenery_id = recommended;
			}
			if (!IsBadName(apt.icao) && !IsLibrary(apt.icao)) out.push_back(apt);		// also the name of a folder in the cache
		}
		return true;
	}
	catch (const std::exception&) { }
	out.clear();
	error = "The list of airports can't be read, the download is damaged.";
	return false;
}

bool	WED_ReadGatewayVersions(const string& json, vector<GatewayVersion>& out, string& error)
{
	out.clear();
	try
	{
		const Json::Value root = ParseAnswer(json);
		const Json::Value& airport = Expect(root["airport"], Json::objectValue);
		const int recommended = airport["recommendedSceneryId"].asInt();
		for (const Json::Value& one : Expect(airport["scenery"], Json::arrayValue))
		{
			GatewayVersion v = { };
			v.accepted = Expect(one, Json::objectValue)["dateAccepted"].asString().substr(0, 10);		// 2014-07-31T14:34:47.000Z
			v.scenery_id = one["sceneryId"].asInt();
			v.parent_id = one["parentId"].asInt();
			v.user = one["userName"].asString();
			v.status = v.scenery_id == recommended ? "Recommended" : one["Status"].asString();
			v.uploaded = one["dateUploaded"].asString().substr(0, 16);
			if (v.uploaded.size() > 10) v.uploaded[10] = ' ';
			v.artist_comments = one["artistComments"].asString();
			v.moderator_comments = one["moderatorComments"].asString();
			if (!v.accepted.empty() || !one["dateApproved"].asString().empty() || one["Status"].asString() == "Accepted") out.push_back(v);
		}
		return true;
	}
	catch (const std::exception&) { }
	out.clear();
	error = "The list of versions can't be read, the download is damaged.";
	return false;
}

bool	WED_ReadGatewayPack(const string& json, GatewayPack& out, string& error)
{
	out = { };
	try
	{
		const Json::Value root = ParseAnswer(json);
		const Json::Value& scenery = Expect(root["scenery"], Json::objectValue);
		out.icao = scenery["icao"].asString();
		out.scenery_id = scenery["sceneryId"].asInt();
		const string blob = Expect(scenery["masterZipBlob"], Json::stringValue).asString();
		out.zip.resize(blob.size());
		char * end = out.zip.data();
		decode(blob.data(), blob.data() + blob.size(), out.zip.data(), &end);
		out.zip.resize(end - out.zip.data());
		if (out.scenery_id > 0 && !out.zip.empty()) return true;
	}
	catch (const std::exception&) { }
	error = "The pack" + (out.icao.empty() ? "" : " of " + out.icao) + " can't be read, the download is damaged.";
	out = { };
	return false;
}

// The files that an import writes into the package. If it fails they go again, and what was there before comes back.
class PackFiles {
public:
	~PackFiles()
	{
		for (auto f = mFiles.rbegin(); f != mFiles.rend(); ++f)		// backwards, as two packs can have the same ID
		{
			FILE_delete_file(f->path.c_str(), false);
			if (!f->old.empty()) FILE_rename_file(f->old.c_str(), f->path.c_str());
		}
	}
	bool	MakeRoom(const string& path, bool is_users)				// before this file is written. False if it can't be.
	{
		File f = { path, "", is_users };
		struct stat there;
		if (FILE_get_file_meta_data(path, there) == 0)
		{
			if ((there.st_mode & S_IFMT) != S_IFREG) return false;
			f.old = path + ".old";
			for (int n = 2; FILE_exists(f.old.c_str()); ++n) f.old = path + ".old" + to_string(n);
			if (FILE_rename_file(path.c_str(), f.old.c_str()) != 0) return false;
		}
		mFiles.push_back(f);
		return true;
	}
	void	Keep(void)
	{
		for (const File& f : mFiles) if (!f.old.empty() && !f.is_users) FILE_delete_file(f.old.c_str(), false);
		mFiles.clear();
	}
private:
	struct File { string path, old; bool is_users; };
	vector<File>	mFiles;
};

static string	CantWrite(const string& path)
{
	return "Could not create file at " + path + ", please ensure you have enough space and sufficient permissions";
}

// The current file of the zip. Returns an error, or "".
static string	UnpackFile(unzFile zip, uLong size, const string& path, const char * mode, const string& damaged, bool& is_packs_fault)
{
	if (unzOpenCurrentFile(zip) != UNZ_OK) return damaged;
	RAII_FileHandle file(path, mode);
	bool written = file;
	vector<char> buf(0x10000);
	int got = 0;
	uLong all = 0;
	while (written && (got = unzReadCurrentFile(zip, buf.data(), buf.size())) > 0)
	{
		written = fwrite(buf.data(), 1, got, file()) == got;
		all += got;
	}
	if (file.close() != 0) written = false;
	const bool good = unzCloseCurrentFile(zip) == UNZ_OK && got == 0 && all == size;		// the first one compares the checksum
	if (!written)
	{
		is_packs_fault = false;
		return CantWrite(path);
	}
	return good ? "" : damaged;
}

// Writes <ID>.zip, <ID>.dat and, if there is one, <ID>.txt into the package. What else is in the zip isn't needed, and could replace files of the user.
static bool	UnpackPack(const GatewayPack& pack, const string& path, PackFiles& files, bool& has_dsf, string& error, bool& is_packs_fault)
{
	const string of = pack.icao.empty() ? "The pack without an ID" : "The pack of " + pack.icao, damaged = of + " is damaged.", bad_name = of + " has a file with a bad name.";
	if (IsBadName(pack.icao)) { error = bad_name; return false; }
	if (IsLibrary(pack.icao))
	{
		error = "The airport ID \"" + pack.icao + "\" isn't allowed.";
		return false;
	}

	const string zip_path = path + pack.icao + ".zip";
	const bool is_users = !FILE_exists(zip_path.c_str());		// an import always leaves a .zip too, so without it the other two aren't of one
	if (!files.MakeRoom(zip_path, false))
	{
		error = CantWrite(zip_path);
		is_packs_fault = false;
		return false;
	}
	{
		RAII_FileHandle file(zip_path, "wb");
		bool written = file && fwrite(pack.zip.data(), 1, pack.zip.size(), file()) == pack.zip.size();
		if (file.close() != 0) written = false;
		if (!written)
		{
			error = CantWrite(zip_path);
			is_packs_fault = false;
			return false;
		}
	}

	std::unique_ptr<void, int (*)(unzFile)> zip(unzOpen(zip_path.c_str()), unzClose);
	const string dat = pack.icao + ".dat", dsf = pack.icao + ".txt";
	map<string, uLong> sizes;
	if (zip == nullptr) { error = damaged; return false; }
	int err = unzGoToFirstFile(zip.get());				// all names first, so nothing is written from a zip that has a bad one
	for (; err == UNZ_OK; err = unzGoToNextFile(zip.get()))
	{
		char name[256];
		unz_file_info info;
		if (unzGetCurrentFileInfo(zip.get(), &info, name, sizeof(name), nullptr, 0, nullptr, 0) != UNZ_OK) break;
		if (info.size_filename >= sizeof(name) || strlen(name) != info.size_filename || IsBadName(name))		// a longer one has no 0 at the end
		{
			error = bad_name;
			return false;
		}
		sizes.emplace(name, info.uncompressed_size);	// the first one, as unzLocateFile finds it
	}
	if (err != UNZ_END_OF_LIST_OF_FILE) { error = damaged; return false; }
	if (!sizes.count(dat)) { error = of + " has no airport."; return false; }		// there may be one of an earlier import in the package

	for (const string& name : { dat, dsf })
	{
		auto found = sizes.find(name);
		if (found == sizes.end()) continue;
		if (found->second > MAX_UNPACKED) { error = of + " is too large."; return false; }
		if (unzLocateFile(zip.get(), name.c_str(), 1) != UNZ_OK) { error = damaged; return false; }
		if (!files.MakeRoom(path + name, is_users))
		{
			error = CantWrite(path + name);
			is_packs_fault = false;
			return false;
		}
		error = UnpackFile(zip.get(), found->second, path + name, name == dsf ? "w" : "wb", damaged, is_packs_fault);
		if (!error.empty()) return false;
	}
	has_dsf = sizes.count(dsf);
	return true;
}

static void dummyPrintf(void* ref, const char* fmt, ...) { return; }

static void	DropXP11Zones(WED_Airport * apt)
{
	set<WED_Thing *> zones;
	CollectRecursive(apt, inserter(zones, zones.begin()), IgnoreVisiblity, TakeAlways, WED_ExclusionZone::sClass, 2);
	WED_RecursiveDelete(zones);

	AptInfo_t info;
	apt->Export(info);
	auto it = std::find(info.meta_data.begin(), info.meta_data.end(), make_pair(string("flatten"), string("1")));
	if (it != info.meta_data.end())
	{
		info.meta_data.erase(it);
		apt->Import(info, dummyPrintf, nullptr);
	}
}

// Null with an error. A command must be open.
static WED_Airport *	ImportPack(WED_Document * doc, const GatewayPack& pack, const CSVParser::CSVTable& metadata, PackFiles& files, set<int>& groups, string& error, bool& is_packs_fault)
{
	string path;
	doc->LookupPath(path);
	bool has_dsf = false;
	if (!UnpackPack(pack, path, files, has_dsf, error, is_packs_fault)) return nullptr;

	const string dat = path + pack.icao + ".dat", dsf = path + pack.icao + ".txt";
	vector<WED_Airport *> apts;
	WED_ImportOneAptFile(dat, WED_GetWorld(doc), &apts);		// shows an alert itself if it isn't an apt.dat
	if (apts.empty())
	{
		error = "The pack of " + pack.icao + " has no airport.";
		return nullptr;
	}
	WED_Airport * apt = apts[0];
	apt->StateChanged();
	apt->SetSceneryID(pack.scenery_id);
	if (has_dsf && WED_ImportText(dsf.c_str(), apt) != dsf_ErrOK)
	{
		error = "The pack of " + pack.icao + " is damaged.";
		return nullptr;
	}
	for (int n = 0; n < apt->CountChildren(); ++n) groups.insert(apt->GetNthChild(n)->GetID());		// the ones that the import has made
	fill_in_airport_metadata_defaults(*apt, metadata);		// also sets the 2D/3D label, so it needs what is in the DSF
	add_iso3166_country_metadata(*apt);

#if !SAVE_ON_HDD && !GATEWAY_IMPORT_FEATURES
	for (const string& file : { dsf, dat, path + pack.icao + ".zip" })
		if (file != dsf || has_dsf) FILE_delete_file(file.c_str(), false);
#endif
	return apt;
}

bool	WED_ImportGatewayPacks(WED_Document * doc, WED_MapPane * map, WED_PropertyPane * props, const vector<GatewayPack>& packs, bool drop_xp11_zones, const CSVParser::CSVTable& metadata, string& error, int * bad_pack)
{
	if (packs.empty()) return true;

	WED_Thing * wrl = WED_GetWorld(doc);
	wrl->StartOperation("Import Scenery Pack");
	WED_Airport * last = nullptr;
	set<int> groups;
	PackFiles files;
	for (const GatewayPack& pack : packs)
	{
		bool is_packs_fault = true;
		last = ImportPack(doc, pack, metadata, files, groups, error, is_packs_fault);
		if (!last)
		{
			if (bad_pack && is_packs_fault) *bad_pack = &pack - packs.data();
			wrl->AbortOperation();
			return false;
		}
		if (drop_xp11_zones && pack.scenery_id < 94010) DropXP11Zones(last);
	}
	if (props) props->SetClosed(groups);

	WED_SetCurrentAirport(doc, last);
	gExportTarget = wet_gateway;
	ISelection * sel = WED_GetSelect(doc);
	sel->Clear();
	sel->Insert(last);
	map->ZoomShowSel();
	wrl->CommitOperation();
	files.Keep();
	return true;
}

int	WED_CanImportFromGateway(IResolver * resolver)
{
	return 1;
}

#endif /* HAS_GATEWAY */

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

#include "XDefs.h"
#include "WED_GatewayExport.h"
#include "WED_MetaDataKeys.h"

#if HAS_GATEWAY

#include "WED_MetaDataDefaults.h"
#include "WED_Menus.h"

#include "WED_Document.h"

#include "PlatformUtils.h"
#include "FileUtils.h"
#include "curl_http.h"

#include "WED_DSFExport.h"
#include "WED_Globals.h"

#include "WED_HierarchyUtils.h"
#include "WED_ToolUtils.h"

#include "WED_Validate.h"
#include "WED_ToolUtils.h"
#include "WED_Airport.h"
#include "WED_Group.h"
#include "ILibrarian.h"
#include "WED_PackageMgr.h"
#include "WED_SceneryPackExport.h"
#include "WED_AptIE.h"
#include "GUI_Application.h"
#include "WED_ATCFlow.h"

#include "WED_TaxiRoute.h"
#include "WED_TruckDestination.h"
#include "WED_TruckParkingLocation.h"

#include "WED_ObjPlacement.h"
#include "WED_FacadePlacement.h"
#include "WED_ForestPlacement.h"
#include "WED_LinePlacement.h"
#include "WED_PolygonPlacement.h"
#include "WED_DrapedOrthophoto.h"
#include "WED_ExclusionZone.h"
#include "WED_RoadEdge.h"
#include "WED_StringPlacement.h"
#include "GUI_Resources.h"
#include "WED_Version.h"
#include "WED_Url.h"
#include <errno.h>
#include <sstream>

#include <curl/curl.h>
#include <json/json.h>
#if IBM
#include <io.h>
#endif

// set this to one to leave the master zip blobs on disk for later examination
#define KEEP_UPLOAD_MASTER_ZIP (GATEWAY_IMPORT_MODE)

// set this to 1 to write JSONs for multiple exports - for later examination
#define SPLAT_CURL_IO 0

#define ATC_FLOW_TAG       1
#define ATC_TAXI_ROUTE_TAG 2
#define ATC_GROUND_ROUTES_TAG 8
#define ROADS_TAG 86

static bool is_of_class(WED_Thing * who, const char ** classes)
{
	while (*classes)
	{
		if (who->GetClass() == *classes)
			return true;
		++classes;
	}
	return false;
}

static bool has_any_of_class(WED_Thing * who, const char ** classes)
{
	if (is_of_class(who, classes))
		return true;
	int n, nn = who->CountChildren();
	for (n = 0; n < nn; ++n)
		if (has_any_of_class(who->GetNthChild(n), classes))
			return true;
	return false;
}


// ATC classes - the entire flow hierarchy sits below WED_ATCFlow, so we only need that.
// Nodes are auxilary to WED_TaxiRoute, so the taxi route covers all edges.
const char * k_atc_flow_class[] = { WED_ATCFlow::sClass, 0 };

// In apt.dat, flow lines are 1100 and 1101
static bool has_atc_flow(WED_Airport * who) { return has_any_of_class(who, k_atc_flow_class); }

enum route_types {
	aircraft_route,
	truck_route,
	};

static bool has_routes(WED_Airport* who, route_types type)
{
	vector<WED_TaxiRoute*> routes;

	if(type == truck_route)
		CollectRecursive(who, back_inserter(routes), ThingNotHidden, [](WED_Thing* route)->bool { return static_cast<WED_TaxiRoute*>(route)->AllowTrucks(); }, WED_TaxiRoute::sClass);
	else
		CollectRecursive(who, back_inserter(routes), ThingNotHidden, [](WED_Thing* route)->bool { return static_cast<WED_TaxiRoute*>(route)->AllowAircraft(); }, WED_TaxiRoute::sClass);

	return routes.size() > 0;
}

static bool has_roads(WED_Airport* who)
{
	vector<WED_RoadEdge*> roads;

	CollectRecursive(who, back_inserter(roads), ThingNotHidden, TakeAlways);

	return roads.size() > 0;
}

// We are intentionally IGNORING lin/pol/str and exclusion zones...this is 3-d in the 'user' sense
// of the term, like, do things stick up.
const char * k_3d_classes[] = {
	WED_ObjPlacement::sClass,
	WED_FacadePlacement::sClass,
	WED_ForestPlacement::sClass,
	WED_StringPlacement::sClass,
	0
};

const char * k_dsf_classes[] = {
	WED_ObjPlacement::sClass,
	WED_FacadePlacement::sClass,
	WED_ForestPlacement::sClass,
	WED_ExclusionZone::sClass,
	WED_DrapedOrthophoto::sClass,
	WED_LinePlacement::sClass,
	WED_StringPlacement::sClass,
	WED_PolygonPlacement::sClass,
	0
};

bool GatewayExport_has_3d(WED_Airport * who) { return has_any_of_class(who, k_3d_classes); }

static bool has_dsf(WED_Airport * who) { return has_any_of_class(who, k_dsf_classes); }

//------------------------------------------------------------------------------------------------------------
#pragma mark -
//------------------------------------------------------------------------------------------------------------


static const char cb64[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char cd64[]="|$$$}rstuvwxyz{$$$$$$$>?@ABCDEFGHIJKLMNOPQRSTUVW$$$$$$XYZ[\\]^_`abcdefghijklmnopq";

static void encodeblock( unsigned char in[3], unsigned char out[4], int len )
{
    out[0] = cb64[ in[0] >> 2 ];
    out[1] = cb64[ ((in[0] & 0x03) << 4) | ((in[1] & 0xf0) >> 4) ];
    out[2] = (unsigned char) (len > 1 ? cb64[ ((in[1] & 0x0f) << 2) | ((in[2] & 0xc0) >> 6) ] : '=');
    out[3] = (unsigned char) (len > 2 ? cb64[ in[2] & 0x3f ] : '=');
}

static int file_to_uu64(const string& path, string& enc)
{
	enc.clear();
	FILE * fi = fopen(path.c_str(),"rb");
	if(fi == NULL)
		return errno;

	while(!feof(fi))
	{
		unsigned char buf[3];
		int rd = fread(buf,1,3,fi);
		if(rd <= 0)
			break;

		char out[5];

		encodeblock(buf, (unsigned char *) out, rd);
		out[4] = 0;
		enc += out;
	}

	int err = ferror(fi) ? EIO : 0;
	fclose(fi);
	return err;
}

//------------------------------------------------------------------------------------------------------------
#pragma mark -
//------------------------------------------------------------------------------------------------------------

//--The upload without a window-----------------------------------------------

const char * const kMayHaveArrived = "The airport may have arrived all the same. Look at the Gateway before you upload it again, or it is there twice.";

string WED_WriteUploadTexts(const string& folder, const string& apt_name, const string& icao, const GatewayUpload& io)
{
	const string readme_path = folder + "README.txt", gpl_path = folder + "COPYING";
	FILE * readme = fopen(readme_path.c_str(),"w");
	if(!readme) return readme_path;
	else
	{
		fprintf(readme,"-------------------------------------------------------------------------------\n");
		fprintf(readme, "%s (%s)\n", apt_name.c_str(), icao.c_str());
		fprintf(readme,"-------------------------------------------------------------------------------\n\n");
		fprintf(readme,"This scenery pack was downloaded from the X-Plane Scenery Gateway: \n");
		fprintf(readme,"\n");
		fprintf(readme,"    http://gateway.x-plane.com/\n");
		fprintf(readme,"\n");
		fprintf(readme,"Airport: %s (%s)\n\nUploaded by: %s.\n", apt_name.c_str(), icao.c_str(), io.user.c_str());
		fprintf(readme,"\n");
		fprintf(readme,"Authors Comments:\n\n%s\n\n", io.comment.c_str());
		fprintf(readme,"Installation Instructions:\n");
		fprintf(readme,"\n");
		fprintf(readme,"To install this scenery, drag this entire folder into X-Plane's Custom Scenery\n");
		fprintf(readme,"folder and re-start X-Plane.\n");
		fprintf(readme,"\n");
		fprintf(readme,"The scenery packs shared via the X-Plane Scenery Gateway are free software; you\n");
		fprintf(readme,"can redistribute it and/or modify it under the terms of the GNU General Public\n");
		fprintf(readme,"License as published by the Free Software Foundation; either version 2 of the\n");
		fprintf(readme,"License, or (at your option) any later version.  See the included COPYING file\n");
		fprintf(readme,"for complete terms.\n");
		const bool ok = !ferror(readme);
		if(fclose(readme) != 0 || !ok) return readme_path;
	}

	FILE * gpl = fopen(gpl_path.c_str(),"w");
	if(!gpl) return gpl_path;
	else
	{
		GUI_Resource gpl_res = GUI_LoadResource("COPYING");
		if(gpl_res)
		{
			const char * b = GUI_GetResourceBegin(gpl_res);
			const char * e = GUI_GetResourceEnd(gpl_res);

			fwrite(b,1,e-b,gpl);

			GUI_UnloadResource(gpl_res);
		}
		const bool ok = !ferror(gpl);
		if(fclose(gpl) != 0 || !ok) return gpl_path;
	}
	return string();
}

GatewayUploadResult WED_MakeGatewayUpload(WED_Document * doc, WED_Airport * apt, const CSVParser::CSVTable& metadata, GatewayUpload& io, string& error)
{
	io.request.clear();
	io.problem_ids.clear();
	error = WED_UploadRefusal(gApplication->args);
	if(error.empty() && apt->GetHidden())		// the validation and all exports would leave it out
		error = "This airport is hidden, so nothing of it would be uploaded. Unhide it and try again.";
	if(!error.empty())
		return upload_failed;

	const auto old_metadata = apt->GetMetaData();
	apt->StartOperation("Update metadata");
	apt->StateChanged();									// else undo doesn't get the old metadata
	fill_in_airport_metadata_defaults(*apt, metadata);
	if(apt->GetMetaData() != old_metadata)
		apt->CommitOperation();
	else
		apt->AbortOperation();

	string apt_name, icao;
	apt->GetName(apt_name);
	apt->GetICAO(icao);

	WED_Export_Target old_target = gExportTarget;
	gExportTarget = wet_gateway;

	validation_result_t val_res = WED_ValidateApt(doc, NULL, apt, true);		// without the list of problems: a dialog may be open
	if(val_res == validation_warnings_only)
	{
		if(ConfirmMessage("Validation warnings exist. Continue to export to gateway ?", "Export", "Cancel"))
			val_res = validation_clean;
	}
	else if(val_res == validation_errors)
	{
		DoUserAlert("Can not export to gateway due to validation errors.");
	}

	if(val_res != validation_clean)
		return upload_cancelled;		// help users oblivious about their export target - leave it at gateway

	string targ_folder("tempXXXXXX");
	doc->LookupPath(targ_folder);
	string targ_folder_zip = icao + "_gateway_upload.zip";
	doc->LookupPath(targ_folder_zip);

	if(!mkdtemp(&targ_folder[0]))		// its safe, as length will never change
	{
		gExportTarget = old_target;
		error = "Could not create a folder at " + targ_folder + ", please ensure you have enough space and sufficient permissions";
		return upload_failed;
	}
	targ_folder += DIR_STR;

	auto give_up = [&](const string& text)
	{
		FILE_delete_dir_recursive(targ_folder);
		FILE_delete_file(targ_folder_zip.c_str(), false);
		gExportTarget = old_target;
		error = text;
		return upload_failed;
	};
	auto fail = [&](const string& path)
	{
		return give_up("Could not create file at " + path + ", please ensure you have enough space and sufficient permissions");
	};

	if(FILE_exists(targ_folder_zip.c_str()))
		FILE_delete_file(targ_folder_zip.c_str(), false);

	set<WED_Thing *> problem_children;
	if(has_dsf(apt))
		if(!DSF_ExportAirportOverlay(doc, apt, targ_folder, problem_children, error))
			return give_up(error);

	string apt_path = targ_folder + icao + ".dat";
	if(!WED_AptExport(apt, apt_path.c_str(), false) || !FILE_exists(apt_path.c_str()))		// without an airport it returns true and writes no file
		return fail(apt_path);

	string preview_folder = targ_folder + icao + "_Scenery_Pack" + DIR_STR;
	string preview_zip = targ_folder + icao + "_Scenery_Pack.zip";

	gExportTarget = wet_latest_xplane;

	if(!WED_ExportPackToPath(apt, doc, preview_folder, problem_children, error))
		return give_up(error);
	string pack_apt_path = preview_folder + "Earth nav data" DIR_STR "apt.dat";
	if(!FILE_exists(pack_apt_path.c_str()))
		return fail(pack_apt_path);

	const string unwritten = WED_WriteUploadTexts(preview_folder, apt_name, icao, io);
	if(!unwritten.empty())
		return fail(unwritten);

	if(FILE_compress_dir(preview_folder, preview_zip, icao + "_Scenery_Pack/") != 0)
		return fail(preview_zip);
	FILE_delete_dir_recursive(preview_folder);

	if(FILE_compress_dir(targ_folder, targ_folder_zip, string()) != 0)
		return fail(targ_folder_zip);

	string uu64;
	if(file_to_uu64(targ_folder_zip, uu64) != 0)
		return fail(targ_folder_zip);

	FILE_delete_dir_recursive(targ_folder);
	#if !KEEP_UPLOAD_MASTER_ZIP
	FILE_delete_file(targ_folder_zip.c_str(), false);
	#endif

	Json::Value		scenery;

	for(int key_enum = wed_AddMetaDataBegin + 1; key_enum < wed_AddMetaDataEnd; ++key_enum)
	{
		string key = META_KeyName(key_enum);
		if(apt->ContainsMetaDataKey(key))
		{
			scenery["additionalMetadata"][key] = apt->GetMetaDataValue(key);
		}
	}

	scenery["aptName"] = apt_name;
	scenery["artistComments"] = io.comment;
	scenery["clientVersion"] = WED_VERSION_NUMERIC;

	Bbox2 apt_bounds;
	apt->GetBounds(gis_Geo, apt_bounds);
	const Point2 apt_centroid = apt_bounds.centroid();
	// See XSG-8722 for one Gateway feature that needs this on a per-scenery pack basis
	scenery["latitude"] = apt_centroid.y();
	scenery["longitude"] = apt_centroid.x();

	string features;
	if(has_atc_flow(apt))
		features += "," + to_string(ATC_FLOW_TAG);
	if(has_routes(apt, aircraft_route))
		features += "," + to_string(ATC_TAXI_ROUTE_TAG);
	if (has_routes(apt, truck_route))
		features += "," + to_string(ATC_GROUND_ROUTES_TAG);
	if (has_roads(apt))
		features += "," + to_string(ROADS_TAG);

	if(!features.empty())                        // remove leading ","
		features.erase(features.begin());

	scenery["features"] = features;
	scenery["validatedAgainst"] = gPackageMgr->GetXPversion();
	scenery["icao"] = icao;

	if(apt->GetSceneryID() >= 0)
		scenery["parentId"] = to_string(apt->GetSceneryID());
	else
		scenery["parentId"] = Json::Value();
	scenery["type"] = GatewayExport_has_3d(apt) ? "3D" : "2D";

	LOG_MSG("I/GWExp\n %s", scenery.toStyledString().c_str());

	scenery["masterZipBlob"] = uu64;
	scenery["password"] = io.password;
	scenery["userId"] = io.user;

	Json::Value req;
	req["scenery"] = scenery;
	io.request = req.toStyledString();

	#if SPLAT_CURL_IO
		// it dumps out a JSON upload object for each airport.
		string p = icao + ".json";
		doc->LookupPath(p);
		FILE * fi = fopen(p.c_str(),"wb");
		fprintf(fi,"%s", io.request.c_str());
		fclose(fi);
	#endif

	for(WED_Thing * t : problem_children)
		io.problem_ids.insert(t->GetID());
	gExportTarget = old_target;
	return upload_ready;
}

int WED_ReadUploadAnswer(const vector<char>& answer, string& error)
{
	const char * why = "(JSON was malformed.)";
	try
	{
		Json::Value response;
		if(Json::Reader().parse(string(answer.begin(), answer.end()), response))
		{
			why = "(No scenery ID was returned.)";
			const Json::Value& id = response["sceneryId"];
			if(id.isInt() && id.asInt() > 0)
				return id.asInt();
		}
	}
	catch(const std::exception&) { }		// JsonCpp throws if the answer is no object, or nested too deeply
	error = string("I was not able to confirm that your scenery was uploaded.\n") + why + "\n" + kMayHaveArrived;
	return -1;
}

string WED_UploadErrorText(curl_http_get_file& curl, bool& may_have_arrived)
{
	const int err = curl.get_error();
	const bool nothing_sent = curl.is_nothing_sent();
	stringstream ss;

	if(err <= CURL_LAST)
	{
		if(err == CURLE_OPERATION_TIMEDOUT && nothing_sent)
			ss << "Upload failed: the Gateway could not be reached. (" << err << ")";
		else
			ss << "Upload failed: " << curl_easy_strerror((CURLcode) err) << ". (" << err << ")";

		if(curl.is_net_fail()) ss << "\n(Please check your internet connectivity.)";
	}
	else
	{
		ss << "Upload failed.  The server returned error " << err << ".";

		vector<char>	errdat;
		curl.get_error_data(errdat);
		if(!errdat.empty() && all_of(errdat.begin(), errdat.end(), [](unsigned char c) { return isprint(c); }))
			ss << "\n" << string(errdat.begin(), errdat.end());
	}

	// Without its body the server can't have the airport, and with 400 to 499 it says that it didn't take it.
	// After a redirect another server or address says that; the first one may have got the whole body.
	const bool refused = err >= 400 && err <= 499 && !curl.is_redirected();
	may_have_arrived = !nothing_sent && !refused;
	if(may_have_arrived)
		ss << "\n" << kMayHaveArrived;

	return ss.str();
}

//------------------------------------------------------------------------------------------------------------
#pragma mark -
//------------------------------------------------------------------------------------------------------------

int WED_CanExportToGateway(IResolver * resolver)
{
	return 1;
}

bool Enforce_MetaDataGuiLabel(WED_Airport * apt)
{
	string has3D(GatewayExport_has_3d(apt) ? "3D" : "2D");
	string name;
	apt->GetName(name);
	bool changed_meta = false;
	string old_meta;

	if (!apt->ContainsMetaDataKey(wed_AddMetaDataLGuiLabel))
		changed_meta = true;
	else
		old_meta = apt->GetMetaDataValue(wed_AddMetaDataLGuiLabel);

	apt->AddMetaDataKey(META_KeyName(wed_AddMetaDataLGuiLabel), has3D);

	if(old_meta != apt->GetMetaDataValue(wed_AddMetaDataLGuiLabel))
		changed_meta = true;

	return changed_meta;
}

bool EnforceRecursive_MetaDataGuiLabel(WED_Thing * thing)
{
	WED_Entity * ent = dynamic_cast<WED_Entity *>(thing);
	if (!ent || ent->GetHidden())
		return false;

	WED_Airport * apt = dynamic_cast<WED_Airport *>(thing);
	if (apt)
	{
		return Enforce_MetaDataGuiLabel(apt);
	}

	bool changedMeta = false;
	if (thing->GetClass() == WED_Group::sClass)
	{
		int cc = thing->CountChildren();
		for (int c = 0; c < cc; ++c)
		{
			WED_Thing * child = thing->GetNthChild(c);
			changedMeta |= EnforceRecursive_MetaDataGuiLabel(child);
		}
	}
	return changedMeta;
}

const string WED_get_GW_api_url()
{
	return WED_GatewayUrlFor(gApplication->args);
}

string WED_GatewayUrlFor(const CmdLine& args)
{
	if(!args.has_option("--gateway_api_url"))
		return WED_URL_GATEWAY "apiv1/";
	string url = args.get_value("--gateway_api_url");
	if(url.empty())
		return "http://127.0.0.1:1/";		// such as from an unset variable: nobody listens there
	if(url.back() != '/')
		url += '/';							// else "scenery" would become a part of the host's name
	return url;
}

static bool is_this_computer(const string& url)
{
	for(const char * start : { "http://127.0.0.1", "https://127.0.0.1", "http://localhost", "https://localhost" })
		if(url.compare(0, strlen(start), start) == 0)
		{
			size_t p = strlen(start);
			if(p < url.size() && url[p] == ':')
				p = url.find_first_not_of("0123456789", p + 1);
			return p >= url.size() || url[p] == '/';
		}
	return false;
}

string WED_UploadRefusal(const CmdLine& args)
{
	const string url = WED_GatewayUrlFor(args);
	for(const char * option : { "--mcp", "--mcp_port", "--prefs", "--xsystem" })
		if(args.has_option(option) && !is_this_computer(url))
			return "This WED was started for a test (--mcp, --prefs or --xsystem). It uploads only to this computer, not to " + url + ".";
	return string();
}

curl_http_get_file * WED_SendToGateway(const string& request, vector<char> * answer, string& error)
{
	return WED_SendToGateway(gApplication->args, request, answer, error);
}

curl_http_get_file * WED_SendToGateway(const CmdLine& args, const string& request, vector<char> * answer, string& error)
{
	error = WED_UploadRefusal(args);
	if(!error.empty())
		return nullptr;
	const string url = WED_GatewayUrlFor(args);
	return new curl_http_get_file(url + "scenery", nullptr, &request, answer, is_this_computer(url));		// then it stays here
}
#endif /* HAS_GATEWAY */

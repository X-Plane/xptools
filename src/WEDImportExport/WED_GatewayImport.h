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

#ifndef WED_GatewayImport_H
#define WED_GatewayImport_H

#if HAS_GATEWAY

#include "CSVParser.h"
#include <functional>
#include <set>

class	IResolver;
class   WED_Document;
struct	DSF_LeftOut;

struct GatewayAirport {
	string	icao, name, codes;			// codes: ICAO, FAA and local, without repeats
	string	date, artist;				// locked until and by whom; for moderators: accepted when and from whom, filled in by the dialog
	int		scenery_id;					// what to import if several airports are chosen, 0 = none. For moderators that is the accepted one, filled in by the dialog.
	bool	has_accepted;				// a version waits for approval
};
struct GatewayVersion {
	int		scenery_id, parent_id;		// 0 = no parent
	string	user, status, uploaded, artist_comments, moderator_comments;		// uploaded: "2021-11-25 05:19"
	string	accepted;					// the date, empty if it never was, or if nobody knows
};
struct GatewayPack { string icao; int scenery_id; vector<char> zip; };

// These read what the Gateway sends, and import it, without a window. They return false with a text for the user, also if an answer isn't what it should be.
bool	WED_ReadGatewayAirports(const string& json, vector<GatewayAirport>& out, string& error);
bool	WED_ReadGatewayVersions(const string& json, vector<GatewayVersion>& out, string& error);		// without those that were never accepted
bool	WED_ReadGatewayPack(const string& json, GatewayPack& out, string& error);
// One command, or nothing changed. Writes nothing into the package. The metadata is that of WED_ReadMetadataCSV; without rows the airports come in
// without it. The last airport is selected. groups: the IDs of those that the import has made. bad_pack: which one is to blame for the failure, unchanged if none is.
// left_out: gets what was damaged in the packs, for WED_TellLeftOut.
bool	WED_ImportGatewayPacks(WED_Document * doc, const vector<GatewayPack>& packs, bool drop_xp11_zones, const CSVParser::CSVTable& metadata,
				std::set<int>& groups, string& error, int * bad_pack = nullptr, DSF_LeftOut * left_out = nullptr);

int		WED_CanImportFromGateway(IResolver * resolver);
void	WED_DoImportFromGateway(WED_Document * resolver, std::function<void(const std::set<int>& groups)> done);		// shows the dialog. done: something was imported.
#endif /* HAS_GATEWAY */

#endif

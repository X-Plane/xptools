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

#ifndef WED_GatewayExport_H
#define WED_GatewayExport_H

#if HAS_GATEWAY
#include "CSVParser.h"
class	IResolver;
class	WED_Document;
class WED_Thing;
class WED_Airport;
class CmdLine;
class curl_http_get_file;

int		WED_CanExportToGateway(IResolver * resolver);
void	WED_DoExportToGateway(WED_Document * resolver);		// in WED_GatewayExportDialog.qt.cpp
void	WED_TellCutUploads(void);							// the same. Tells the user, once, about those that ended with their document. No document may be closing.

bool GatewayExport_has_3d(WED_Airport * who);
bool Enforce_MetaDataGuiLabel(WED_Airport * apt);
bool EnforceRecursive_MetaDataGuiLabel(WED_Thing * thing);

const string WED_get_GW_api_url();
string	WED_GatewayUrlFor(const CmdLine& args);		// without --gateway_api_url the real one; with an empty one "http://127.0.0.1:1/", never the real one

// Upload of one airport, without a window
struct GatewayUpload {
	string		user, password, comment;		// in
	string		request;						// out: the JSON, with the password in it
	set<int>	problem_ids;					// out: objects that could not be exported
};
enum GatewayUploadResult { upload_ready, upload_cancelled, upload_failed };		// cancelled: the user has seen why
// Fills in missing metadata from the table of WED_ReadMetadataCSV as an undo step of its own, asks the user about warnings, and packs the airport. No command may be open.
// The export target is as before afterwards, except when cancelled: then it stays on the Gateway, so that Validate shows the same problems.
GatewayUploadResult	WED_MakeGatewayUpload(WED_Document * doc, WED_Airport * apt, const CSVParser::CSVTable& metadata, GatewayUpload& io, string& error);
string	WED_WriteUploadTexts(const string& folder, const string& apt_name, const string& icao, const GatewayUpload& io);		// README.txt and COPYING. Returns the path of the one that can't be written, else nothing.
int		WED_ReadUploadAnswer(const vector<char>& answer, string& error);		// the new scenery ID, or -1: then it may have arrived all the same
extern const char * const kMayHaveArrived;
// Both texts contain it if the airport may have arrived all the same. This one takes the server's text out of curl, so call it once.
string	WED_UploadErrorText(curl_http_get_file& curl, bool& may_have_arrived);

// A WED that was started for a test (--mcp, --mcp_port, --prefs or --xsystem) may upload only to this computer.
string	WED_UploadRefusal(const CmdLine& args);		// why this WED may not upload; empty if it may
// The only place that sends. Null and a text if WED_UploadRefusal says no.
curl_http_get_file *	WED_SendToGateway(const string& request, vector<char> * answer, string& error);
curl_http_get_file *	WED_SendToGateway(const CmdLine& args, const string& request, vector<char> * answer, string& error);

#endif

#endif

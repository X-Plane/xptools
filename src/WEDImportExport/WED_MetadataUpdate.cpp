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
#include "WED_MetadataUpdate.h"

#include <fstream>

#include "FileUtils.h"
#include "GUI_TextTable.h"
#include "WED_FileCache.h"
#include "WED_Document.h"
#include "WED_MetaDataDefaults.h"
#include "WED_MetadataDialog.h"
#include "WED_Url.h"
#include "WED_Airport.h"
#include "WED_ToolUtils.h"

WED_file_cache_request WED_MetadataCSVRequest(void)
{
	return WED_file_cache_request(cache_domain_metadata_csv, "scenery_packs", WED_URL_AIRPORT_METADATA_CSV);
}

bool WED_ReadMetadataCSV(const string& path, CSVParser::CSVTable& out)
{
	string text;
	FILE_read_file_to_string(path, text);
	out = CSVParser(',', text).ParseCSV();
	if (!out.GetHeader().empty() && out.GetHeader()[0] == "airport_id") return true;
	LOG_MSG("E/MDU %s isn't a list of metadata\n", path.c_str());			// for example the login page of a network
	out = CSVParser::CSVTable({ }, { });
	FILE_delete_file(path.c_str(), false);
	return false;
}

int WED_CanUpdateMetadata(IResolver * resolver)
{
	if(WED_HasSingleSelectionOfType(resolver, WED_Airport::sClass) == NULL)
	{
		return 0;
	}

	return 1;
}

void WED_DoUpdateMetadata(WED_Document * resolver)
{
	GUI_TextTable::EndOpenEdits();			// the new metadata makes new rows in the table, which would throw away the text that is typed there

	WED_Airport * apt = SAFE_CAST(WED_Airport,WED_HasSingleSelectionOfType(resolver, WED_Airport::sClass));

	if(!apt)
		return;

	WED_ShowMetadataDialog(resolver, apt->GetID());
}
//---------------------------------------------------------------------------//
static CSVParser::CSVTable s_csv = CSVParser::CSVTable(CSVParser::CSVTable::CSVHeader(), vector<CSVParser::CSVTable::CSVRow>());
void	WED_DoInvisibleUpdateMetadata(WED_Airport * apt)
{
	if(s_csv.GetRows().empty())
	{
		const WED_file_cache_request cache_request = WED_MetadataCSVRequest();
		WED_file_cache_response res = gFileCache.request_file(cache_request);
		while(res.out_status == cache_status_downloading)
		{
			// Synchronously download the file (or grab it from disk)
			res = gFileCache.request_file(cache_request);
		}

		if(res.out_status == cache_status_available)
		{
			std::ifstream t(res.out_path.c_str());
			if(!t.bad())
			{
				s_csv = CSVParser(',', string((istreambuf_iterator<char>(t)), istreambuf_iterator<char>())).ParseCSV();
				bool success = fill_in_airport_metadata_defaults(*apt, s_csv);
			}
			t.close();
		}
		else if(res.out_status == cache_status_error)
		{
			LOG_MSG("E/MDUi auto-update airport metadata failed due to cache error '%s'\n", res.out_error_human.c_str());
		}
	}
	else
	{
		bool success = fill_in_airport_metadata_defaults(*apt, s_csv);
	}
}

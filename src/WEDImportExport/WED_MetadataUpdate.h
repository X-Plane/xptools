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

#ifndef WED_METADATAUPDATE_H
#define WED_METADATAUPDATE_H

#if HAS_GATEWAY
#include "CSVParser.h"
class	IResolver;
class	WED_Airport;
class	WED_Document;
struct	WED_file_cache_request;

WED_file_cache_request	WED_MetadataCSVRequest(void);	// for the list of all airports' metadata
bool	WED_ReadMetadataCSV(const string& path, CSVParser::CSVTable& out);		// false if that file isn't the list. Then out is empty and the file is deleted, so that the cache gets a new one.
int		WED_CanUpdateMetadata(IResolver * resolver);
void	WED_DoUpdateMetadata(WED_Document * resolver);  // performs a metadata update on the single selected airport (if applicable)
void	WED_DoInvisibleUpdateMetadata(WED_Airport * airport); // performs a metadata update on the airport, with no input from the user, and no option to undo

#endif

#endif

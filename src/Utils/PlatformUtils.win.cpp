/*
 * Copyright (c) 2004, Laminar Research.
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
#include <Windows.h>
#include <Commdlg.h>
#include "GUI_Unicode.h"
#include "PlatformUtils.h"
#include <shlobj.h>
#include <stdio.h>

string GetApplicationPath()
{
	WCHAR utf16_path_buf[MAX_PATH];
	if (GetModuleFileNameW(NULL, utf16_path_buf, MAX_PATH))
	{
		return convert_utf16_to_str(utf16_path_buf);
	}
	else
	{
		return "";
	}
}

string GetCacheFolder()
{
	WCHAR wc_cache_path[MAX_PATH];
	HRESULT res = SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, wc_cache_path);
	if (SUCCEEDED(res))
	{
		return convert_utf16_to_str(wc_cache_path);
	}
	else
	{
		return "";
	}
}

string GetTempFilesFolder()
{
	WCHAR wc_temp_path[MAX_PATH] = { 0 };
	int result = GetTempPathW(MAX_PATH, wc_temp_path);
	if (result > wcslen(wc_temp_path) || result == 0)
	{
		return "";
	}

	return convert_utf16_to_str(wc_temp_path);
}

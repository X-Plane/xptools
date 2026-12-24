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

#include "PlatformUtils.h"
#include <stdio.h>
#include <sys/stat.h>
#include <pwd.h>
#include <cstring>
#include <string>
#include <linux/limits.h>
#include <unistd.h>

string GetApplicationPath()
{
	char pathBuf[PATH_MAX] = { 0 };
	memset(pathBuf, 0, PATH_MAX);
	if (readlink("/proc/self/exe", pathBuf, PATH_MAX) == -1)
		return 0;
	return string(pathBuf);
}

//common practice to get the cache folder:
//1. read env var 'XDG_CACHE_HOME'
//2. ~/.cache if exists
//3. fallback to default temp folder.
string GetCacheFolder()
{
	string path;
	const char * cpath  = getenv("XDG_CACHE_HOME");
	if(!cpath)
	{
		const char * hdir = getenv("HOME");
		passwd *pw = getpwuid(getuid());
		if (pw)
		{
			const char * pdir = pw->pw_dir;
			if( strcmp(pdir,hdir) != 0)
				return "";
		}
		path = hdir;
		path += "/.cache";
	}
	else
	{
		path = cpath;
	}

	struct stat ss;
	if (stat(path.c_str(), &ss) == 0)
	{
		return path;
	}

	return "";
}

string GetTempFilesFolder()
{
	const char * tpath  = getenv("TMPDIR");
	if(!tpath)
		tpath = "/tmp";
	char temp_path[PATH_MAX] = { 0 };
	int n = snprintf(temp_path,PATH_MAX,"%s/xptools-%d",tpath,getuid());
	if( n < 0 || n >= PATH_MAX)
		return "";

	struct stat ss;
	if (stat(temp_path,&ss) < 0)
		if(mkdir(temp_path,0700) !=0)
			return "";

	return string(temp_path);
}

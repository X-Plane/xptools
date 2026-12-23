/*
 * Copyright (c) 2007, Laminar Research.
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

#include "GUI_Help.h"
#if TOOLKIT_QT
#include <QDesktopServices>
#include <QUrl>
#endif
#if IBM && !TOOLKIT_QT
#include "GUI_Unicode.h"
#endif
#if LIN && !TOOLKIT_QT
#include <FL/filename.H>
#endif

void	GUI_LaunchURL(const char * url)
{
	#if TOOLKIT_QT
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(url)));
	#endif
	#if APL && !TOOLKIT_QT
		string cmd = "open \"";
		cmd += url;
		cmd += "\"";
		system(cmd.c_str());
	#endif
	#if IBM && !TOOLKIT_QT
		ShellExecuteW(NULL,L"open",convert_str_to_utf16(url).c_str(),NULL,NULL,SW_SHOWNORMAL);
	#endif
	#if LIN && !TOOLKIT_QT
		 fl_open_uri(url);
    #endif
}

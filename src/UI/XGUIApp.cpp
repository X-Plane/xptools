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
#include "XGUIApp.h"
#include "XWin.h"
#include "XUtils.h"
#include "PlatformUtils.h"
#include "ObjCUtils.h"
#include "XQtApp.qt.h"

class	XGrinderWin;

void	XGrinder_Quit(void)
{
	XQt_Quit();
}

int main(int argc, char ** argv)
{
	XQt_Init(argc, argv);
	string err;
	if (!XQt_CheckGL(err))
	{
		DoUserAlert(err.c_str());
		XQt_Shutdown();
		return 1;
	}
	XQtCallbacks callbacks;
	callbacks.open_files = XGrindFiles;
	XQt_SetCallbacks(callbacks);
	XQt_QuitAfterLastWindow();

	XGrindInit(XQt_Arguments());

	int res = XQt_Run();
	XQt_Shutdown();
	return res;
}


#pragma mark -



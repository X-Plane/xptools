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

#include "WED_Application.h"
#include "WED_Document.h"
#include "WED_GatewayExport.h"
#include "WED_Menus.h"
#include "WED_StartWindow.h"
#include "WED_Url.h"

#include "WED_AboutDialog.h"
#include "WED_SettingsDialog.h"

#include "GUI_Help.h"

WED_Application::WED_Application(int& argc, char* argv[]) : GUI_Application(argc, argv)
{
}

void	WED_Application::OpenFiles(const vector<string>& inFiles)
{
}

int		WED_Application::HandleCommand(int command)
{
	switch(command) {
	case wed_ESRIUses:
		// as per https://operations.osmfoundation.org/policies/tiles/
		GUI_LaunchURL(WED_URL_ESRI_USES);
		return 1;
	case wed_OSMFixTheMap:
		// as per https://operations.osmfoundation.org/policies/tiles/
		GUI_LaunchURL(WED_URL_OSM_FIXTHEMAP);
		return 1;
	case wed_HelpScenery:
		// LR maintains a forwarding directory for all v10-class products
		// so that we can restructure our content management without breaking binary
		// apps in-field.  So...this is the perma-marker for WED 1.1 scenery help.
		GUI_LaunchURL(WED_URL_HELP_SCENERY);
		return 1;
	case wed_HelpManual:
		{
			// We used to have a nice PDF published with WED, but...WED is changing fast
			// and it stops going final to have to wait for doc complete.  So let's put
			// the manual online and off we go.
//			string path;
//			if (GUI_GetTempResourcePath("WEDManual.pdf",path))
//			{
//				GUI_LaunchURL(path.c_str());
//			}
			GUI_LaunchURL(WED_URL_MANUAL);
		}
		return 1;
	default:
		return GUI_Application::HandleCommand(command);
	}
}

int		WED_Application::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	switch(command) {
	case gui_Undo:		ioName = "&Undo"; return 0;
	case gui_Redo:		ioName = "&Redo"; return 0;
	case wed_HelpScenery:
	case wed_HelpManual:
	case wed_OSMFixTheMap:
	case wed_ESRIUses:
							return 1;
	default:				return GUI_Application::CanHandleCommand(command, ioName, ioCheck);
	}
}

void	WED_Application::AboutBox(void)
{
	WED_ShowAbout();
}

void	WED_Application::Preferences(void)
{
	WED_ShowSettings();
}

bool	WED_Application::CanQuit(void)
{
//	if (ConfirmMessage("Are you sure you want to quit WED", "Quit", "Cancel"))	return true;	return false;
	const bool can_quit = WED_StartWindow::CanQuit() && WED_Document::TryCloseAll();
#if HAS_GATEWAY
	WED_TellCutUploads();			// not later: once WED quits it can't show anything
#endif
	return can_quit;
}


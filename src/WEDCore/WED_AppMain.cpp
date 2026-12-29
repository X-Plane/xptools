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

#define __DEBUGGING__
#if DEV
//Adds the abilty to bring up a console for debuging
#include <stdio.h>
#endif

#include "WED_Assert.h"
#include "WED_Application.h"
#include "WED_Document.h"
#include "FileUtils.h"
#include "WED_FileCache.h"
#include "WED_MCPServer.h"
#include "WED_Menus.h"
#include "WED_PackageMgr.h"
#include "WED_StartWindow.h"
#include "WED_Version.h"

#include "GUI_Clipboard.h"
#include "GUI_Fonts.h"
#include "GUI_Window.h"
#include "GUI_Prefs.h"
#include "GUI_Resources.h"

#include <ctime>

#define	REGISTER_LIST	\
	_R(WED_Airport) \
	_R(WED_AirportBeacon) \
	_R(WED_AirportBoundary) \
	_R(WED_AirportChain) \
	_R(WED_Ring) \
	_R(WED_AirportNode) \
	_R(WED_AirportSign) \
	_R(WED_Group) \
	_R(WED_Helipad) \
	_R(WED_KeyObjects) \
	_R(WED_LightFixture) \
	_R(WED_ObjPlacement) \
	_R(WED_RampPosition) \
	_R(WED_Root) \
	_R(WED_Runway) \
	_R(WED_RunwayNode) \
	_R(WED_Sealane) \
	_R(WED_Select) \
	_R(WED_Taxiway) \
	_R(WED_TowerViewpoint) \
	_R(WED_Windsock) \
	_R(WED_ATCFrequency) \
	_R(WED_TextureNode) \
	_R(WED_TextureBezierNode) \
	_R(WED_OverlayImage) \
	_R(WED_SimpleBoundaryNode) \
	_R(WED_SimpleBezierBoundaryNode) \
	_R(WED_LinePlacement) \
	_R(WED_StringPlacement) \
	_R(WED_AutogenPlacement) \
	_R(WED_AutogenNode) \
	_R(WED_ForestPlacement) \
	_R(WED_ShapePlacement) \
	_R(WED_ShapeNode) \
	_R(WED_FacadePlacement) \
	_R(WED_PolygonPlacement) \
	_R(WED_TerPlacement) \
	_R(WED_DrapedOrthophoto) \
	_R(WED_ExclusionZone) \
	_R(WED_ExclusionPoly) \
	_R(WED_ForestRing) \
	_R(WED_FacadeRing) \
	_R(WED_FacadeNode)

#if ROAD_EDITING

#define REGISTER_LIST_ATC \
	_R(WED_TaxiRoute) \
	_R(WED_TaxiRouteNode) \
	_R(WED_ATCFlow) \
	_R(WED_ATCTimeRule) \
	_R(WED_ATCWindRule) \
	_R(WED_ATCRunwayUse) \
	_R(WED_TruckParkingLocation) \
	_R(WED_TruckDestination) \
	_R(WED_RoadNode) \
	_R(WED_RoadEdge)

#else

#define REGISTER_LIST_ATC \
	_R(WED_TaxiRoute) \
	_R(WED_TaxiRouteNode) \
	_R(WED_ATCFlow) \
	_R(WED_ATCTimeRule) \
	_R(WED_ATCWindRule) \
	_R(WED_ATCRunwayUse) \
	_R(WED_TruckParkingLocation) \
	_R(WED_TruckDestination)

#endif

#define _R(x)	extern void x##_Register();
REGISTER_LIST
REGISTER_LIST_ATC
#undef _R

#include "WED_EnumSystem.h"

#if !IBM
#include <sys/utsname.h>
#endif

#include "XQtApp.qt.h"
#include "PlatformUtils.h"
#if LIN
#include "initializer.h"
#endif

FILE * gLogFile;

int main(int argc, char * argv[])
{
#if IBM
	SetErrorMode(SEM_NOOPENFILEERRORBOX|SEM_FAILCRITICALERRORS);
#endif
	GUI_MemoryHog::InstallNewHandler();
	GUI_InitClipboard();
#if LIN
	Initializer linit(&argc, &argv, false);
#endif // LIN
	gLogFile = fopen((FILE_get_dir_name(GetApplicationPath()) + "WED_Log.txt").c_str(), "w");
#if !IBM		// so that a crash doesn't lose the end. Windows has no line buffering.
	if (gLogFile) setvbuf(gLogFile, NULL, _IOLBF, BUFSIZ);
#endif
	if (gLogFile)
	{
#if IBM
		LOG_MSG("log.txt for WordEditor " WED_VERSION_STRING " ( Windows )\n");
		LOG_MSG(" compiled on " __DATE__ " " __TIME__ " with MSC %d\n", _MSC_VER);
#else
		struct utsname uts;
		uname(&uts);
		LOG_MSG("log.txt for WordEditor " WED_VERSION_STRING " ( %s %s %s )\n", uts.sysname, uts.release, uts.machine);
		LOG_MSG(" compiled on " __DATE__ " " __TIME__ " with "
#if defined(__GNUC__) && !defined(__clang__)
			"gcc "
#endif
			__VERSION__
#if __x86_64__
			" for x86_64\n");
#elif __aarch64__
			" for arm64\n");
#else
			"\n");
#endif
#endif
		time_t now = time(0);
		char * now_s = ctime(&now);
		LOG_MSG("WED started on %s\n", now_s);

//		LOG_MSG("I/MAIN locale %s\n", loc_str);                          // datalog the locale trials atthe very beginning
		LOG_MSG("I/MAIN locale now %s %.2lf LC_CTYPE = '%s' LC_ALL='%s'\n", "Čü", 10003.14, setlocale(LC_CTYPE,NULL), setlocale(LC_ALL,NULL));
		LOG_FLUSH();
	}

	XQt_Init(argc, argv);			// logs the versions of Qt and OpenGL
	string gl_error;
	if (!XQt_CheckGL(gl_error))
	{
		DoUserAlert(gl_error.c_str());
		XQt_Shutdown();
		return 1;
	}

	vector<string> args = XQt_Arguments();		// argv isn't UTF-8 on Windows
	args.insert(args.begin(), argv[0]);
	vector<char *> arg_ptrs;
	for (string& a : args)
		arg_ptrs.push_back(a.data());
	int arg_count = arg_ptrs.size();
	// After app is gone: if the display is lost, Run returns with the documents open. They go with Qt, and an upload writes to the log until its document is gone.
	struct CloseLog {
		~CloseLog()
		{
			LOG_MSG("----- WED has shut down -----\n");
			if (gLogFile) fclose(gLogFile);
			gLogFile = NULL;
		}
	} close_log;
	WED_Application	app(arg_count, arg_ptrs.data());		// its destructor ends Qt
	WED_PackageMgr	pMgr(NULL);

	#if IBM && DEV
		//Creates a console window to use as a debuging place and starts it minimized
		if(AllocConsole())
		{
				freopen("CONOUT$", "w",stdout);
				SetConsoleTitleA("Debug Window");
				ShowWindowAsync(GetConsoleWindow(),SW_SHOWNORMAL);
				ShowWindowAsync(GetConsoleWindow(),SW_SHOWMINNOACTIVE);
		}
	#endif

	// No window is needed to keep the textures: XQt_Init makes a shared OpenGL context that stays.

	// For automated runs: keep the user's prefs and X-Plane folder out of it.
	//   --prefs=<file>    read and write this prefs file instead of the user's
	//   --xsystem=<path>  use this X-Plane folder for this run only - it's never saved
	//   --cache=<folder>  keep downloads in here (in wed_file_cache) instead of in the user's cache
	//   --mcp, --mcp_port=<n>   start the MCP server (see WED_MCPServer.h)
	// With any of them but --cache WED uploads only to this computer (WED_UploadRefusal).
	string prefs_override = app.args.get_value("--prefs");
	string xsys_override = app.args.get_value("--xsystem");
	const bool mcp = app.args.has_option("--mcp") || app.args.has_option("--mcp_port");
	if (app.args.has_option("--cache") && app.args.get_value("--cache").empty())		// it would be the user's
	{
		const char * msg = "The option --cache needs a folder: --cache=<folder>";
		if (!mcp)
		{
			DoUserAlert(msg);
			return 1;
		}
		fprintf(stderr, "%s\n", msg);		// nobody would answer an alert
		return 2;
	}
	if (!prefs_override.empty())
		GUI_Prefs_SetFileOverride(prefs_override.c_str());

	GUI_Prefs_Read("WED");
	WED_Document::ReadGlobalPrefs();

	WED_MakeMenus(&app);
	WED_StartWindow * start = new WED_StartWindow(&app);
#if LIN
	GUI_Resource icon = GUI_LoadResource("WED_icon.png");
	if (icon)
	{
		XQt_SetIcon(GUI_GetResourceBegin(icon), GUI_GetResourceEnd(icon));
		GUI_UnloadResource(icon);
	}
#endif
	start->SetVisible(true);

	start->ShowMessage("Scanning X-System Folder...");
	string xsys_pref = GUI_GetPrefString("packages","xsystem","");
	pMgr.SetXPlaneFolder(xsys_override.empty() ? xsys_pref : xsys_override);
	pMgr.SetRecentName(GUI_GetPrefString("packages","Recent",""));

	start->ShowMessage("Initializing WED File Cache");
	gFileCache.init(app.args.get_value("--cache"));

	start->ShowMessage("Loading ENUM system...");
	WED_AssertInit();
	ENUM_Init();

	start->ShowMessage("Registering classes...");
	#define _R(x)	x##_Register();
	REGISTER_LIST
	REGISTER_LIST_ATC
	#undef _R

	// Before ShowMessage(""), which may auto-open --package: that can ask something, and the server can say "busy" then.
	if (mcp)
	{
		int port = WED_MCP_DEFAULT_PORT;
		if (app.args.has_option("--mcp_port"))
			port = atoi(app.args.get_value("--mcp_port").c_str());
		if (!WED_MCP_Start(port, start))
			return 2;		// without touching prefs; the caller asked for MCP and can't have it
	}

	start->ShowMessage(string());

	LOG_MSG("I/MAIN initializations done, run app now ...\n"); LOG_FLUSH();
	const int result = app.Run();

	WED_MCP_Stop();

	delete start;

	GUI_MemoryHog::RemoveNewHandler();

	string xsys,name;
	pMgr.GetXPlaneFolder(xsys);
	pMgr.GetRecentName(name);
	GUI_SetPrefString("packages","xsystem",xsys_override.empty() ? xsys.c_str() : xsys_pref.c_str());
	GUI_SetPrefString("packages","Recent",name.c_str());

	WED_Document::WriteGlobalPrefs();
	GUI_Prefs_Write("WED");

	gFileCache.shutdown();	// can take a while, so after the prefs
	return result;
}

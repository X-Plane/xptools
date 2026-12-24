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

#include "WED_AboutBox.h"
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

#if IBM && !TOOLKIT_QT
HINSTANCE gInstance = NULL;
#endif
#if !IBM
#include <sys/utsname.h>
#endif

#if TOOLKIT_QT
  #include "XQtApp.qt.h"
  #include "PlatformUtils.h"
#endif
#if LIN
  #include "initializer.h"
#endif
#if LIN && !TOOLKIT_QT
  #include <FL/Fl.H>
  #include <FL/x.H>
#endif

FILE * gLogFile;

#if IBM && !TOOLKIT_QT
int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
#else
int main(int argc, char * argv[])
#endif
{
#if IBM && !TOOLKIT_QT
	gInstance = hInstance;
#endif
#if IBM
	SetErrorMode(SEM_NOOPENFILEERRORBOX|SEM_FAILCRITICALERRORS);
#endif
#if APL && !TOOLKIT_QT
    InitMacAppKit();
#endif
	GUI_MemoryHog::InstallNewHandler();
	GUI_InitClipboard();
#if LIN
	Initializer linit(&argc, &argv, false);
#endif // LIN
	gLogFile = fopen((FILE_get_dir_name(GetApplicationPath()) + "WED_Log.txt").c_str(), "w");
#if TOOLKIT_QT && !IBM		// so that a crash doesn't lose the end. Windows has no line buffering.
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

#if LIN && !TOOLKIT_QT
#if FL_PATCH_VERSION < 4
		LOG_MSG("FLTK compiletime API %d\n", FL_MAJOR_VERSION*10000 + FL_MINOR_VERSION*100 + FL_PATCH_VERSION);
#else
		LOG_MSG("FLTK runtime API %d compiletime API %d\n", Fl::api_version(), FL_API_VERSION);
#endif
#endif
//		LOG_MSG("I/MAIN locale %s\n", loc_str);                          // datalog the locale trials atthe very beginning
		LOG_MSG("I/MAIN locale now %s %.2lf LC_CTYPE = '%s' LC_ALL='%s'\n", "Čü", 10003.14, setlocale(LC_CTYPE,NULL), setlocale(LC_ALL,NULL));
		LOG_FLUSH();
	}

#if TOOLKIT_QT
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
	WED_Application	app(arg_count, arg_ptrs.data());		// its destructor ends Qt
#elif LIN || APL
	WED_Application	app(argc, argv);
#else // Windows
	WED_Application	app(lpCmdLine);
#endif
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

	// Ben says: the about box is actually integral to WED's operation.  WED uses a series of shared OGL contexts to hold
	// our textures, and WED cannot handle the textures being thrown away and needing a reload.  So logically we must have
	// at least one shared context so that the textures are not purged.
	// This means one window must always be in existence.  That window is the about box...which stays hidden but allocated to
	// sustain OpenGL.
	// mroe: this first window is the StartWindow now

	// For automated runs: keep the user's prefs and X-Plane folder out of it.
	//   --prefs=<file>    read and write this prefs file instead of the user's
	//   --xsystem=<path>  use this X-Plane folder for this run only - it's never saved
	//   --mcp, --mcp_port=<n>   start the MCP server (see WED_MCPServer.h)
	string prefs_override = app.args.get_value("--prefs");
	string xsys_override = app.args.get_value("--xsystem");
	if (!prefs_override.empty())
		GUI_Prefs_SetFileOverride(prefs_override.c_str());

	GUI_Prefs_Read("WED");
	WED_Document::ReadGlobalPrefs();

	WED_StartWindow * start = new WED_StartWindow(&app);
	WED_MakeMenus(&app);
#if LIN && TOOLKIT_QT
	GUI_Resource icon = GUI_LoadResource("WED_icon.png");
	if (icon)
	{
		XQt_SetIcon(GUI_GetResourceBegin(icon), GUI_GetResourceEnd(icon));
		GUI_UnloadResource(icon);
	}
#elif LIN
	setlocale(LC_ALL, "C");   //mroe: FLTK sets user locale upon first window creation only, does not set it not back to "C"
	start->default_xclass("WED");
	start->SetIcon("WED_icon.png",true);
	start->show(1, argv);     //mroe: WED has own cmd line arguments, this prevents FLTK from parsing them
#endif
	start->Show();

	start->ShowMessage("Scanning X-System Folder...");
	string xsys_pref = GUI_GetPrefString("packages","xsystem","");
	pMgr.SetXPlaneFolder(xsys_override.empty() ? xsys_pref : xsys_override);
	pMgr.SetRecentName(GUI_GetPrefString("packages","Recent",""));

	start->ShowMessage("Initializing WED File Cache");
	gFileCache.init();

	start->ShowMessage("Loading ENUM system...");
	WED_AssertInit();
	ENUM_Init();

	start->ShowMessage("Registering classes...");
	#define _R(x)	x##_Register();
	REGISTER_LIST
	REGISTER_LIST_ATC
	#undef _R

	// Before ShowMessage(""), which may auto-open --package: under MCP that must already be headless.
	if (app.args.has_option("--mcp") || app.args.has_option("--mcp_port"))
	{
		int port = WED_MCP_DEFAULT_PORT;
		if (app.args.has_option("--mcp_port"))
			port = atoi(app.args.get_value("--mcp_port").c_str());
		if (!WED_MCP_Start(port, start))
			return 2;		// without touching prefs; the caller asked for MCP and can't have it
	}

	start->ShowMessage(string());

	LOG_MSG("I/MAIN initializations done, run app now ...\n"); LOG_FLUSH();
	app.Run();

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

	LOG_MSG("----- WED has shut down -----\n");
	if(gLogFile) fclose(gLogFile);
	gLogFile = NULL;		// the destructors below may still log something
	
	return 0;
}

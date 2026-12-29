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

#include "WED_DocumentWindow.h"
#include "WED_Document.h"
#include "WED_Errors.h"

#include "AptIO.h"
#include "WED_Messages.h"
#include "WED_UndoMgr.h"
#include "WED_AptIE.h"
#include "WED_MapPane.h"
#include "WED_LibraryPanel.h"
#include "WED_HierarchyPanel.h"
#include "WED_MapPreviewPane.h"
#include "WED_MapPreviewWindow.h"
#include "WED_PropertyHelper.h"
#include "WED_PropertyPanel.h"
#include "WED_Menus.h"
#include "WED_Version.h"
#include "WED_ToolUtils.h"
#include "GUI_Menus.h"
#include "GUI_Prefs.h"
#include "GUI_TextTable.h"

#include "WED_ConvertCommands.h"
#include "WED_DSFImport.h"
#include "WED_GroupCommands.h"
#include "WED_GatewayExport.h"
#include "WED_GatewayImport.h"
#include "WED_SceneryImport.h"
#include "WED_MetadataUpdate.h"
#include "WED_SceneryPackExport.h"
#include "WED_Validate.h"

#include <limits.h>
#include <math.h>

#include "WED_AirportChain.h"
#include "WED_ForestPlacement.h"
#include "WED_LinePlacement.h"
#include "WED_PolygonPlacement.h"
#include "WED_ShapePlacement.h"
#include "WED_StringPlacement.h"
#include "WED_Taxiway.h"
#include "WED_Thing.h"

#if WITHNWLINK
#include "WED_Server.h"
#endif

namespace
{
	template<class T>
	WED_Thing * CreateThing(WED_Archive * parent)
	{
		return T::CreateTyped(parent);
	}
}

static set<WED_DocumentWindow *>	sWindows;		// that have all their panels

int kDefaultDocSize[4] = { 0, 0, 1024, 768 };

static bool	HasStoredSize(WED_Document * doc)
{
	return doc->ReadIntPref("window/width",0) > 0;
}

WED_DocumentWindow::WED_DocumentWindow(
	 		const char * 	inTitle,
	 		GUI_Commander * inCommander,
	 		WED_Document *	inDocument) :
	// Shown only once it has its place and size: a slow window manager would still send others, and they squeeze the panels
	GUI_Window(inTitle, xwin_style_resizable | (HasStoredSize(inDocument) ? 0 : xwin_style_fullscreen), kDefaultDocSize, inCommander),
	mDocument(inDocument),
	mFirstSize { 0, 0 }
{
	#if LIN
	//XWin::mMenuOffset = 20;
	#endif

	GUI_Window::SetDescriptor(mDocument->GetFilePath());
	XWin::SetFilePath(mDocument->GetFilePath().c_str(),mDocument->IsDirty());
	mDocument->AddListener(this);
	mDocument->GetArchive()->AddListener(this);

//	WED_Thing * root = SAFE_CAST(WED_Thing,mDocument->GetArchive()->Fetch(1));
//	WED_Select * s = SAFE_CAST(WED_Select,root->GetNamedChild("selection"));
//	DebugAssert(root);
//	DebugAssert(s);

	GUI_Packer * packer = new GUI_Packer;
	packer->SetParent(this);
	packer->SetSticky(1,1,1,1);
	packer->Show();
	int		splitter_b[4];
	GUI_Pane::GetBounds(splitter_b);
	packer->SetBounds(splitter_b);

	/****************************************************************************************************************************************************************
	 * MAP VIEW
	****************************************************************************************************************************************************************/

	packer->SetBkgkndImage("gradient.png");

	/****************************************************************************************************************************************************************
	 * LIBRARY-SIDE
	****************************************************************************************************************************************************************/

	double	lb[4];
	mDocument->GetBounds(lb);
	mMapPane = new WED_MapPane(this, lb, inDocument,inDocument->GetArchive());

	// All this before the first panel: Qt makes them wider and narrower with the window
	int xy[2];
	int zw[2];
	XWin::GetClientSize(zw,zw+1);
	XWin::GetWindowLoc(xy,xy+1);

	LOG_MSG("I/Doc opening new scenery window, initial win xy %d %d wh %d %d\n", xy[0], xy[1], zw[0], zw[1]);
#if APL
	int ret[4];
	float scal = XWin::GetRetinaBounds(ret);
	LOG_MSG("I/Doc OSX backingScaleFactor %6.3f      fbuf xy %d %d wh %d %d\n", scal, ret[0], ret[1], ret[2]-ret[0], ret[3]-ret[1]);
#endif
	xy[0] = inDocument->ReadIntPref("window/x_loc",xy[0]);
	xy[1] = inDocument->ReadIntPref("window/y_loc",xy[1]);
	zw[0] = inDocument->ReadIntPref("window/width",zw[0]);
	zw[1] = inDocument->ReadIntPref("window/height",zw[1]);

	LOG_MSG("I/Doc size from prefs xy %d %d wh %d %d\n", xy[0], xy[1], zw[0], zw[1]);

	// The window is only maximized once the event loop runs, so zw isn't its size yet. Without a saved size, leave it that way.
	if (HasStoredSize(inDocument))
		SetBoundsSafe(xy[0], xy[1], xy[0] + zw[0], xy[1] + zw[1]);
	if (zw[0] <= 0 || zw[1] <= 0) XWin::GetClientSize(zw,zw+1);		// a broken file

	int * split = mStoredSplit;
	const char * splits[4] = { "window/main_split", "window/main_split2", "window/prop_split", "window/prev_split" };
	for (int n = 0; n < 4; ++n)
	{
		split[n] = inDocument->ReadIntPref(splits[n], -1);
		// Those outside the window, for example inherited from a document with a larger one, say nothing. No matter if the first is beyond the second, see OldSplit.
		if (split[n] < 0 || split[n] > zw[n / 2]) split[n] = -1;
	}
	if (split[1] < 0) split[0] = -1;
	mOldSplitRoom[0] = split[1] - split[0];
	mOldSplitRoom[1] = zw[0] - split[1];
	mOldSplitRoom[2] = zw[1] - split[2];
	mOldSplitRoom[3] = zw[1] - split[3];

	XWin::SetMinContentSize(200, 200);
	mLibraryPanel = new WED_LibraryPanel(this, this, inDocument->GetLibrary(), mDocument->GetResourceMgr(), WED_GetTexMgr(mDocument), mMapPane);
	mHierarchy = new WED_HierarchyPanel(this, this, inDocument->GetArchive(), inDocument);

	/****************************************************************************************************************************************************************
	 * DA MAP
	****************************************************************************************************************************************************************/

	mMapPane->SetParent(packer);
	mMapPane->Show();
	mMapPane->SetSticky(1,1,1,1);

	GUI_Pane * top_bar = mMapPane->GetTopBar();
	top_bar->SetParent(packer);
	top_bar->Show();
	packer->PackPane(top_bar, gui_Pack_Top);
	top_bar->SetSticky(1,0,1,1);
	packer->PackPane(mMapPane, gui_Pack_Center);

	/****************************************************************************************************************************************************************
	 * MAP PREVIEW WINDOW
	****************************************************************************************************************************************************************/

	mMapPreviewWindow = new WED_MapPreviewWindow(this, mDocument);
	mMapPreviewPane = mMapPreviewWindow->MapPreviewPane();

	mProperties = new WED_PropertyPanel(this, this, inDocument->GetArchive(), inDocument, mMapPane->GetTabFilterMode(), split[2] < 0 ? 0.5 : double(split[2]) / zw[1]);
	sWindows.insert(this);

	/****************************************************************************************************************************************************************
	 * FINAL CLEANUP
	****************************************************************************************************************************************************************/

	if (inDocument->ReadIntPref("window/x_loc", INT_MIN, IDocPrefs::pref_type_doc) == INT_MIN)
		PositionWasNotStored();
	// Files of older versions have a size without this. Theirs mustn't get it from the document that was saved last.
	const bool own_size = inDocument->ReadIntPref("window/width", 0, IDocPrefs::pref_type_doc) > 0;
	if (HasStoredSize(inDocument) &&
		inDocument->ReadIntPref("window/maximized", 0, own_size ? IDocPrefs::pref_type_doc : IDocPrefs::pref_type_doc | IDocPrefs::pref_type_global))
		Maximize();

	mMapPane->ZoomShowAll();
	int hidden[2], shown[2];
	XWin::GetClientSize(hidden, hidden + 1);
	Show();
	XWin::GetClientSize(shown, shown + 1);
	PlacePanels();									// not earlier, see XWin::SetPanelLayout. Some systems have maximized it by now, the others do that later, see GLReshaped
	// If Show() has changed it, that was it: a maximized window can be narrower than the screen, beside a dock
	if (shown[0] == hidden[0] && shown[1] == hidden[1] && XWin::WaitsForMaximize())
		XWin::GetClientSize(mFirstSize, mFirstSize + 1);		// not `shown`: panels that need more width than there is make the window wider

	mMapPane->FromPrefs(inDocument);
	mMapPreviewWindow->FromPrefs(inDocument);
	mMapPreviewPane->FromPrefs(inDocument);
	mHierarchy->FromPrefs(inDocument);
	// doc/use_feet and doc/InfoDMS are global only preferences now, not read from each document any more
#if GATEWAY_IMPORT_MODE
	gExportTarget = wet_latest_xplane;
#else
	gExportTarget = (WED_Export_Target) inDocument->ReadIntPref("doc/export_target",gExportTarget);
#endif

	int wedXMLversion = inDocument->ReadIntPref("doc/xml_compatibility",0);
	int wedTHISversion[4] = { WED_VERSION_BIN };
	if(wedTHISversion[0] * 100 + wedTHISversion[1] < wedXMLversion)
	{
		string msg("Warning: This earth.wed.xml was written by a WED version newer than this, some content may get corrupted or may make this version crash.\nUse WED ");
		msg += to_string(wedXMLversion / 100) + "." + to_string(wedXMLversion % 100) + " or newer to read or edit this file.";
		DoUserAlert(msg.c_str());
	}

	//#if DEV
	//	PrintDebugInfo(0);
	//#endif
}

WED_DocumentWindow::~WED_DocumentWindow()
{
	sWindows.erase(this);
	// Only what the user has changed: what a small window makes of the panels is nothing for the next one. mImpl is null after XQt_Shutdown.
	if (mImpl && GetPanelLayout() != mPlacedPanels) GUI_SetPrefString("qt","document_panels",GetPanelLayout().c_str());
	delete mLibraryPanel;
	delete mHierarchy;
	delete mProperties;
	delete mMapPreviewWindow;
}

void	WED_DocumentWindow::PlacePanels(void)
{
	const string layout = GUI_GetPrefString("qt","document_panels","");
	if (!XWin::SetPanelLayout(layout)) XWin::ShowAllPanels();
	if (GetPanelLayout() != layout)					// else it fits as the user has made it
		XWin::LeaveRoomForContent(xwin_panel_right, mProperties->WantedWidth());
	mPlacedPanels = GetPanelLayout();
}

void	WED_DocumentWindow::GLReshaped(int inWidth, int inHeight)
{
	GUI_Window::GLReshaped(inWidth, inHeight);
	if (XWin::HadInput()) mFirstSize[0] = 0;		// the user can have arranged the panels
	int now[2];
	XWin::GetClientSize(now, now + 1);
	if (!mFirstSize[0] || (now[0] == mFirstSize[0] && now[1] == mFirstSize[1])) return;
	mFirstSize[0] = 0;
	if (XWin::IsMaximized() && !XWin::IsFullScreen()) PlacePanels();		// else the user was faster, and the panels are as he wants them
}

// What to store for a splitter that only older versions have. They would show a pane of no size if it were beyond `end`: the next
// splitter, or the height of the window. So it leaves 100 pixels, or what was there when the document was opened, if that was less.
static int	OldSplit(int stored, int room, int end)
{
	return max(0, min(stored, end - (room > 0 ? min(room, 100) : 100)));
}

void	WED_DocumentWindow::EndEdits(bool save)
{
	mHierarchy->EndEdit(save);
	mProperties->EndEdit(save);
}

bool	WED_DocumentWindow::HasTyped(void) const
{
	return mHierarchy->HasTypedName() || mProperties->HasTypedValue();
}

void	WED_DocumentWindow::EndAllEdits(void)
{
	const set<WED_DocumentWindow *> windows(sWindows);
	for (WED_DocumentWindow * w : windows)
		if (sWindows.count(w)) w->EndEdits(true);			// can ask something, and a window can be gone after that
	GUI_TextTable::EndAllEdits();
}

int	WED_DocumentWindow::HandleKeyPress(uint32_t inKey, int inVK, GUI_KeyFlags inFlags)
{
	if ( mMapPane->Map_KeyPress(inKey, inVK, inFlags)) return 1;
	if ((inKey == GUI_KEY_BACK || inKey == GUI_KEY_DELETE ) && (inFlags & gui_DownFlag))
	if (WED_CanClear(mDocument)) { DispatchHandleCommand(gui_Clear); return 1; }	// run through dispatcher to make sure we call the appropriate hooks!
	return 0;
}

int	WED_DocumentWindow::HandleCommand(int command)
{
	mFirstSize[0] = 0;							// see GLReshaped. Not every command comes from a key or the mouse.
	EndEdits(command != gui_Undo && command != gui_Redo);	// the field has nothing of its own to undo or redo, else these don't come here. Saving would empty the redo list.

	WED_UndoMgr * um = mDocument->GetUndoMgr();

	//--Add Meta Data Sub Menu-----------------
	if(command > wed_AddMetaDataBegin && command < wed_AddMetaDataEnd)
	{
		WED_DoAddMetaData(mDocument, command);
		return 1;
	}
	//------------------------------------------//

	switch(command) {
	case wed_RestorePanes:
		XWin::ShowAllPanels();
		XWin::LeaveRoomForContent(xwin_panel_right, mProperties->WantedWidth());
		return 1;
	case wed_TogglePreviewWindow:
		if (mMapPreviewWindow->IsVisible())
			mMapPreviewWindow->Hide();
		else
			mMapPreviewWindow->Show();
		return 1;
	case wed_ShowMapAreaInPreviewWindow:
		mMapPreviewPane->DisplayExtent(mMapPane->GetMapVisibleBounds(), 1.0);
		return 1;
	case wed_CenterMapOnPreviewCamera:
		mMapPane->CenterOnPoint(mMapPreviewPane->CameraPositionLL());
		return 1;
	case gui_Undo:	if (um->HasUndo()) { um->Undo(); return 1; }	break;
	case gui_Redo:	if (um->HasRedo()) { um->Redo(); return 1; }	break;
	case gui_Clear:		WED_DoClear(mDocument); return 1;
	case wed_Crop:		WED_DoCrop(mDocument); return 1;
	case wed_Merge:		WED_DoMerge(mDocument); return 1;
	case wed_Split:		WED_DoSplit(mDocument); return 1;
	case wed_Align:		WED_DoAlign(mDocument); return 1;
	case wed_MatchBezierHandles:	WED_DoMatchBezierHandles(mDocument); return 1;
	case wed_Orthogonalize:	WED_DoOrthogonalize(mDocument); return 1;
	case wed_RegularPoly:	WED_DoMakeRegularPoly(mDocument); return 1;
	case wed_Reverse:	WED_DoReverse(mDocument); return 1;
	case wed_Rotate:	WED_DoRotate(mDocument); return 1;
	case gui_Duplicate:	WED_DoDuplicate(mDocument, true); return 1;
	case wed_CopyToAirport:	WED_DoCopyToAirport(mDocument);  mMapPane->ZoomShowSel(2.0); return 1;
	case wed_Group:		WED_DoGroup(mDocument); return 1;
	case wed_Ungroup:	WED_DoUngroup(mDocument); return 1;
	case wed_ConvertToPolygon:	WED_DoConvertTo(mDocument, &CreateThing<WED_PolygonPlacement>);	return 1;
	case wed_ConvertToTaxiway:	WED_DoConvertTo(mDocument, &CreateThing<WED_Taxiway>);	return 1;
	case wed_ConvertToTaxiline:	WED_DoConvertTo(mDocument, &CreateThing<WED_AirportChain>);	return 1;
	case wed_ConvertToLine:		WED_DoConvertTo(mDocument, &CreateThing<WED_LinePlacement>);	return 1;
	case wed_ConvertToString:	WED_DoConvertTo(mDocument, &CreateThing<WED_StringPlacement>);	return 1;
	case wed_ConvertToForest:	WED_DoConvertToForest(mDocument); return 1;
	case wed_ConvertToShape:	WED_DoConvertTo(mDocument, &CreateThing<WED_ShapePlacement>); return 1;

	case wed_MoveFirst:	WED_DoReorder(mDocument,-1,1);	return 1;
	case wed_MovePrev:	WED_DoReorder(mDocument,-1,0);	return 1;
	case wed_MoveNext:	WED_DoReorder(mDocument, 1,0);	return 1;
	case wed_MoveLast:	WED_DoReorder(mDocument, 1,1);	return 1;
	case wed_BreakApartAgps: WED_DoBreakApartAgps(mDocument); return 1;
	case wed_ReplaceVehicleObj:  WED_DoReplaceVehicleObj(mDocument); return 1;
	case wed_AddATCFreq:WED_DoMakeNewATCFreq(mDocument); return 1;
	case wed_AddATCFlow: WED_DoMakeNewATCFlow(mDocument); return 1;
	case wed_AddATCRunwayUse:WED_DoMakeNewATCRunwayUse(mDocument); return 1;
	case wed_AddATCTimeRule: WED_DoMakeNewATCTimeRule(mDocument); return 1;
	case wed_AddATCWindRule: WED_DoMakeNewATCWindRule(mDocument); return 1;
	case wed_UpgradeRamps:	WED_UpgradeRampStarts(mDocument);	return 1;
	case wed_UpgradeJetways: WED_UpgradeJetways(mDocument);	return 1;
	case wed_AgePavement: WED_AgePavement(mDocument);	return 1;
	case wed_MowGrass:	WED_MowGrass(mDocument);	return 1;
	// wed_EdgePavement,
	// wed_MowGrass,
	case wed_AlignApt:	WED_AlignAirports(mDocument);	return 1;
	case wed_CreateApt:	WED_DoMakeNewAirport(mDocument); return 1;
	case wed_EditApt:	WED_DoSetCurrentAirport(mDocument); return 1;
	case gui_Close:		mDocument->TryClose();	return 1;
	case gui_Save:		mDocument->Save(); return 1;

	case gui_Revert:
		try {
			mDocument->Revert();
		} catch(wed_cancelled_exception&) {
		} catch(exception& e) {
			DoUserAlert((string(e.what()) + "\n\nThe document stays as it was.").c_str());
		}
		return 1;

	case gui_SelectAll:		WED_DoSelectAll(mDocument);		return 1;
	case gui_SelectNone:	WED_DoSelectNone(mDocument);		return 1;
	case wed_SelectParent:	WED_DoSelectParent(mDocument);		return 1;
	case wed_SelectChild:	WED_DoSelectChildren(mDocument);	return 1;
	case wed_SelectVertex:	WED_DoSelectVertices(mDocument);	return 1;
	case wed_SelectPoly:	WED_DoSelectPolygon(mDocument);	return 1;
	case wed_SelectConnected:WED_DoSelectConnected(mDocument);	return 1;

	case wed_SelectZeroLength:	if(!WED_DoSelectZeroLength(mDocument))		DoUserAlert("Your project has no zero-length ATC routing lines.");	return 1;
	case wed_SelectDoubles:		if(!WED_DoSelectDoubles(mDocument))			DoUserAlert("Your project has no doubled ATC routing nodes.");	return 1;
	case wed_SelectCrossing:	if(!WED_DoSelectCrossing(mDocument))		DoUserAlert("Your project has no crossed ATC routing lines.");	return 1;

	case wed_SelectLocalObjects:		WED_DoSelectLocalObjects(mDocument); return 1;
	case wed_SelectLibraryObjects:		WED_DoSelectLibraryObjects(mDocument); return 1;
	case wed_SelectDefaultObjects:		WED_DoSelectDefaultObjects(mDocument); return 1;
	case wed_SelectThirdPartyObjects:	WED_DoSelectThirdPartyObjects(mDocument); return 1;
	case wed_SelectMissingObjects:		WED_DoSelectMissingObjects(mDocument); return 1;

	case wed_UpdateMetadata:     WED_DoUpdateMetadata(mDocument); return 1;
	case wed_ExportApt:		WED_DoExportApt(mDocument, mMapPane); return 1;
	case wed_ExportPack:	WED_DoExportPack(mDocument, mMapPane); return 1;
#if HAS_GATEWAY
	case wed_ExportToGateway:		WED_DoExportToGateway(mDocument); return 1;
#endif
	case wed_ImportApt:		WED_DoImportApt(mDocument,mDocument->GetArchive(), mMapPane); return 1;
	case wed_ImportDSF:		WED_DoImportDSF(mDocument); return 1;
	case wed_ImportScenery:	WED_DoImportScenery(mDocument); return 1;
#if ROAD_EDITING
	case wed_ImportRoads:	WED_DoImportRoads(mDocument); return 1;
#endif
	case wed_ImportOrtho:
	case wed_ImportDem:
		mMapPane->Map_HandleCommand(command);
		return 1;
#if HAS_GATEWAY
	case wed_ImportGateway:
		WED_DoImportFromGateway(mDocument, [this](const set<int>& groups)
		{
			mHierarchy->Close(groups);
			mMapPane->ZoomShowSel();
		});
		return 1;
#endif
#if GATEWAY_IMPORT_FEATURES
	case wed_ImportGatewayExtract:	WED_DoImportExtracts(mDocument); return 1;
#endif
	case wed_Validate:	if (WED_ValidateApt(mDocument, mMapPane) == validation_clean)
							DoUserAlert("Your layout is valid - no problems were found.");
						return 1;
	case wed_Export900:
	case wed_Export1000: case wed_Export1021: case wed_Export1050:
	case wed_Export1100: case wed_Export1130:
	case wed_Export1200: case wed_Export1212:
		if (gExportTarget != wet_xplane_900 + command - wed_Export900)
		{
			gExportTarget = (WED_Export_Target) (wet_xplane_900 + command - wed_Export900);
			mDocument->SetDirty();
			Refresh();
		}
		return 1;
	case wed_ExportGateway:if (gExportTarget != wet_gateway) { gExportTarget = wet_gateway; mDocument->SetDirty(); Refresh(); } return 1;

#if WITHNWLINK
	case wed_ToggleLiveView :
		{
			WED_Server * Serv = mDocument->GetServer();
			if(Serv)
			{
				if	(Serv->IsStarted()) Serv->DoStop();
				else					Serv->DoStart();
			}
		}
		return 1;
#endif
	default:
		if (!mMapPane->Map_HandleCommand(command)) return 0;
		mProperties->ShowMode(mMapPane->GetTabFilterMode());
		return 1;
	}
	return 0;
}

int	WED_DocumentWindow::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	WED_UndoMgr * um = mDocument->GetUndoMgr();

	//--Add Meta Data Sub Menu-----------------
	if(command > wed_AddMetaDataBegin && command < wed_AddMetaDataEnd)
	{
		return WED_CanAddMetaData(mDocument, command);
	}
	//------------------------------------------//

	switch(command) {
	case wed_RestorePanes:	return 1;
	case gui_Undo:		if (um->HasUndo())	{ ioName = um->GetUndoName();	return 1; }
						else				{								return 0; }
	case gui_Redo:		if (um->HasRedo())	{ ioName = um->GetRedoName();	return 1; }
						else				{								return 0; }
	case gui_Clear:		return	WED_CanClear(mDocument);
	case wed_Crop:		return	WED_CanCrop(mDocument);
	case wed_Merge:		return WED_CanMerge(mDocument);
	case gui_Close:															return 1;
	case wed_Split:		return WED_CanSplit(mDocument);
	case wed_Align:		return WED_CanAlign(mDocument);
	case wed_MatchBezierHandles:	return WED_CanMatchBezierHandles(mDocument);
	case wed_Orthogonalize:	return WED_CanOrthogonalize(mDocument);
	case wed_RegularPoly:	return WED_CanMakeRegularPoly(mDocument);
	case wed_Reverse:	return WED_CanReverse(mDocument);
	case wed_Rotate:	return WED_CanRotate(mDocument);
    case wed_CopyToAirport: return WED_CanCopyToAirport(mDocument, ioName);
	case gui_Duplicate:	return WED_CanDuplicate(mDocument);
	case wed_Group:		return WED_CanGroup(mDocument);
	case wed_Ungroup:	return WED_CanUngroup(mDocument);
	case wed_ConvertToPolygon:	return WED_CanConvertTo(mDocument, WED_PolygonPlacement::sClass);
	case wed_ConvertToTaxiway:	return WED_CanConvertTo(mDocument, WED_Taxiway::sClass);
	case wed_ConvertToTaxiline:	return WED_CanConvertTo(mDocument, WED_AirportChain::sClass);
	case wed_ConvertToLine:		return WED_CanConvertTo(mDocument, WED_LinePlacement::sClass);
	case wed_ConvertToString:	return WED_CanConvertTo(mDocument, WED_StringPlacement::sClass);
	case wed_ConvertToForest:	return WED_CanConvertTo(mDocument, WED_ForestPlacement::sClass);
	case wed_ConvertToShape:	return WED_CanConvertTo(mDocument, WED_ShapePlacement::sClass);

	case wed_TogglePreviewWindow:	ioCheck = mMapPreviewWindow->IsVisible(); return 1;
	case wed_ShowMapAreaInPreviewWindow:	return 1;
	case wed_CenterMapOnPreviewCamera:	return 1;

	case wed_AddATCFreq:return WED_CanMakeNewATCFreq(mDocument);
	case wed_AddATCFlow:return WED_CanMakeNewATCFlow(mDocument);
	case wed_AddATCRunwayUse:return WED_CanMakeNewATCRunwayUse(mDocument);
	case wed_AddATCTimeRule: return WED_CanMakeNewATCTimeRule(mDocument);
	case wed_AddATCWindRule: return WED_CanMakeNewATCWindRule(mDocument);
	case wed_UpgradeRamps:	 return 1;
	case wed_UpgradeJetways: return 1;
	case wed_AgePavement:	 return 1;
	case wed_EdgePavement:   return 0;    //  still Todo !!!!
	case wed_MowGrass:       return 1;


	case wed_CreateApt:	return WED_CanMakeNewAirport(mDocument);
	case wed_EditApt:	return WED_CanSetCurrentAirport(mDocument, ioName);
	case wed_UpdateMetadata:     return WED_CanUpdateMetadata(mDocument);
	case wed_MoveFirst:	return WED_CanReorder(mDocument,-1,1);
	case wed_MovePrev:	return WED_CanReorder(mDocument,-1,0);
	case wed_MoveNext:	return WED_CanReorder(mDocument, 1,0);
	case wed_MoveLast:	return WED_CanReorder(mDocument, 1,1);
	case wed_BreakApartAgps: return WED_CanBreakApartAgps(mDocument);
	case wed_ReplaceVehicleObj:  return WED_CanReplaceVehicleObj(WED_GetCurrentAirport(mDocument));
	case gui_Save:		return mDocument->IsDirty() || HasTyped();
	case gui_Revert:	return mDocument->IsDirty() && mDocument->IsOnDisk();

	case gui_SelectAll:		return WED_CanSelectAll(mDocument);
	case gui_SelectNone:	return WED_CanSelectNone(mDocument);
	case wed_SelectParent:	return WED_CanSelectParent(mDocument);
	case wed_SelectChild:	return WED_CanSelectChildren(mDocument);
	case wed_SelectVertex:	return WED_CanSelectVertices(mDocument);
	case wed_SelectPoly:	return WED_CanSelectPolygon(mDocument);
	case wed_SelectConnected:	return WED_CanSelectConnected(mDocument);

	case wed_SelectZeroLength:
	case wed_SelectDoubles:
	case wed_SelectCrossing:
	case wed_SelectLocalObjects:
	case wed_SelectLibraryObjects:
	case wed_SelectDefaultObjects:
	case wed_SelectThirdPartyObjects:
	case wed_SelectMissingObjects:	return 1;

	case wed_ExportApt:		return WED_CanExportApt(mDocument);
	case wed_ExportPack:	return WED_CanExportPack(mDocument, ioName);
#if HAS_GATEWAY
	case wed_ExportToGateway:	return WED_CanExportToGateway(mDocument);
#endif
	case wed_ImportApt:		return WED_CanImportApt(mDocument);
	case wed_ImportDSF:		return WED_CanImportDSF(mDocument);
	case wed_ImportScenery:	return 1;
#if ROAD_EDITING
	case wed_ImportRoads:	return WED_CanImportRoads(mDocument);
#endif
	case wed_ImportDem:
	case wed_ImportOrtho:	return 1;
#if HAS_GATEWAY
	case wed_ImportGateway:	return WED_CanImportFromGateway(mDocument);
#if GATEWAY_IMPORT_FEATURES
	case wed_ImportGatewayExtract: return gModeratorMode || GATEWAY_IMPORT_MODE;
#endif
#endif
	case wed_Validate:		return 1;

	case wed_Export900:
	case wed_Export1000: case wed_Export1021: case wed_Export1050:
	case wed_Export1100: case wed_Export1130:
	case wed_Export1200: case wed_Export1212:
		ioCheck = (command - wed_Export900) == (gExportTarget - wet_xplane_900); return 1;
	case wed_ExportGateway:ioCheck = gExportTarget == wet_gateway;	return 1;

#if WITHNWLINK
	case wed_ToggleLiveView :
		{
			WED_Server * Serv = mDocument->GetServer();
			if (Serv) {ioCheck = Serv->IsStarted(); return 1;}
			ioCheck = false;
		}
		return 0;
#endif
	default: return mMapPane->Map_CanHandleCommand(command, ioName, ioCheck);
	}
}

void	WED_DocumentWindow::ReceiveMessage(
				GUI_Broadcaster *		inSrc,
				intptr_t				inMsg,
				intptr_t				inParam)
{
	if(inMsg == msg_DocumentDestroyed)
		delete this;
	else if(inMsg == msg_DocWillClose)
		EndEdits(true);
	else if(inMsg == msg_DocWillSave)
	{
		IDocPrefs * prefs = reinterpret_cast<IDocPrefs *>(inParam);
		mMapPane->ToPrefs(prefs);
		mMapPreviewPane->ToPrefs(prefs);
		mMapPreviewWindow->ToPrefs(prefs);
		mHierarchy->ToPrefs(prefs);

		// not writing doc/use_feet any more. Its a global preference now.
		prefs->WriteIntPref("doc/export_target",gExportTarget);
		// minimum WED version expected to read this .xml correctly
		// endcding: 100x WED major version + 1 x middle version number
		//  8.33k freqs added in 2.0 are fine back to at least 1.5, saved with 3 decimal places ever since
		//  WED 1.7 added new airport line marking styles
		//  WED 2.3 added set_AGL commands
		//  WED 2.5 added new export version, new runway/taxiway properties and enums
//		if(docHas_SetAGL())
			prefs->WriteIntPref("doc/xml_compatibility",205);
//		else
//			prefs->WriteIntPref("doc/xml_compatibility",107);
		int xy[2];
		int zw[2];

		GetBoundsToStore(xy,zw);
		if (XWin::HasKnownPosition())		// else keep what is stored, for users on other systems
		{
			prefs->WriteIntPref("window/x_loc",xy[0]);
			prefs->WriteIntPref("window/y_loc",xy[1]);
		}
		// The only one that isn't the size of a pane, as the others count from the left and the bottom. What counts is the width at the right.
		const int split = mStoredSplit[1] < 0 ? max(200, zw[0] - mProperties->WantedWidth()) : max(min(mStoredSplit[1], 100), zw[0] - mOldSplitRoom[1]);
		const int usual[4] = { zw[0] / 5, 0, zw[1] / 2, zw[1] / 3 };
		auto old = [&](int n, int end) { return mStoredSplit[n] < 0 ? OldSplit(usual[n], 0, end) : OldSplit(mStoredSplit[n], mOldSplitRoom[n], end); };
		prefs->WriteIntPref("window/main_split",old(0, split));
		prefs->WriteIntPref("window/main_split2",split);
		prefs->WriteIntPref("window/prop_split",old(2, zw[1]));
		prefs->WriteIntPref("window/prev_split",old(3, zw[1]));
		prefs->WriteIntPref("window/width",zw[0]);
		prefs->WriteIntPref("window/height",zw[1]);
		prefs->WriteIntPref("window/maximized",XWin::IsMaximized());		// always: a 0 must replace an earlier 1
	}
	else if(inMsg == msg_DocLoaded)
	{
		IDocPrefs * prefs = reinterpret_cast<IDocPrefs *>(inParam);
		mMapPane->FromPrefs(prefs);
		mMapPreviewWindow->FromPrefs(prefs);
		mMapPreviewPane->FromPrefs(prefs);
		mHierarchy->FromPrefs(prefs);

		// doc/use_feet and doc/InfoDMS are global only preferences now, not read from each document any more
	#if GATEWAY_IMPORT_MODE
		gExportTarget = wet_latest_xplane;
	#else
		gExportTarget = (WED_Export_Target) mDocument->ReadIntPref("doc/export_target",gExportTarget);
		if (gExportTarget > wet_latest_xplane && gExportTarget != wet_gateway)
			gExportTarget = wet_latest_xplane;
	#endif
		XWin::SetFilePath(NULL,mDocument->IsDirty());
	}
	else if(inMsg == msg_ArchiveChanged || inMsg == msg_DocSaveDone)
		XWin::SetFilePath(NULL,mDocument->IsDirty());
}

void	WED_DocumentWindow::PanelButton(void)
{
	GUI_Window::PanelButton();
	EndEdits(true);
}

bool	WED_DocumentWindow::Closed(void)
{
	mDocument->TryClose();
	return false;
}


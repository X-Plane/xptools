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
#include "WED_TCEPane.h"
#include "WED_LibraryPanel.h"
#include "WED_HierarchyPanel.h"
#include "WED_MapPreviewPane.h"
#include "WED_MapPreviewWindow.h"
#include "WED_PropertyHelper.h"
#include "WED_PropertyPane.h"
#include "WED_Menus.h"
#include "WED_Colors.h"
#include "WED_Version.h"
#include "WED_ToolUtils.h"
#include "GUI_Splitter.h"
#include "GUI_Menus.h"
#include "GUI_Prefs.h"
#include "GUI_TabPane.h"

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

#define MIN_RIGHT_WIDTH 200		// for the property panes: with less, the hierarchy shows no names
#define MIN_MAP_WIDTH 100		// with the tool buttons
#define MIN_CONTENT 300, 200		// both of these, beside the panels

#define ONE_BIG_GRADIENT 0   // define his if wanting a single gradient for map + both sidepanes

namespace
{
	template<class T>
	WED_Thing * CreateThing(WED_Archive * parent)
	{
		return T::CreateTyped(parent);
	}
}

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
	mAutoOpen(0),
	mDocument(inDocument)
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

//	int		splitter_b[4];
	//BEWARE! HORIZONTAL IS VERTICAL AND VERTICAL IS HORIZONTAL!
	mMainSplitter2 = new GUI_Splitter(gui_Split_Horizontal);
	packer->SetBkgkndImage("gradient.png");

	/****************************************************************************************************************************************************************
	 * LIBRARY-SIDE
	****************************************************************************************************************************************************************/

	double	lb[4];
	mDocument->GetBounds(lb);
	mMapPane = new WED_MapPane(this, lb, inDocument,inDocument->GetArchive());

	XWin::SetMinContentSize(MIN_CONTENT);
	mLibraryPanel = new WED_LibraryPanel(this, this, inDocument->GetLibrary(), mDocument->GetResourceMgr(), WED_GetTexMgr(mDocument), mMapPane);
	mHierarchy = new WED_HierarchyPanel(this, this, inDocument->GetArchive(), inDocument);

	/****************************************************************************************************************************************************************
	 * DA MAP
	****************************************************************************************************************************************************************/

	mMainSplitter2->SetParent(packer);
	mMainSplitter2->Show();
	mMainSplitter2->SetSticky(1,1,1,1);

	mMapPane->SetParent(mMainSplitter2);
	mMapPane->Show();
	mMapPane->SetSticky(1,1,1,1);

	GUI_Pane * top_bar = mMapPane->GetTopBar();
	top_bar->SetParent(packer);
	top_bar->Show();
	packer->PackPane(top_bar, gui_Pack_Top);
	top_bar->SetSticky(1,0,1,1);
	packer->PackPane(mMainSplitter2, gui_Pack_Center);


	/****************************************************************************************************************************************************************
	 * PROPERTY-SIDE
	****************************************************************************************************************************************************************/

	// --------------- Splitter and tabs ---------------

	mPropSplitter = new GUI_Splitter(gui_Split_Vertical);
	#if ONE_BIG_GRADIENT == 0
		mPropSplitter->SetImage1("gradient.png");
		mPropSplitter->SetImage2("gradient.png");
	#endif
	mPropSplitter->SetParent(mMainSplitter2);
	mPropSplitter->Show();
	GUI_Pane::GetBounds(splitter_b);
	mPropSplitter->SetBounds(splitter_b);
	mPropSplitter->SetSticky(0,1,1,1);

	GUI_TabPane * prop_tabs = new GUI_TabPane(this);
	prop_tabs->SetParent(mPropSplitter);
	prop_tabs->Show();
	prop_tabs->SetSticky(1,1,1,0.5);
	prop_tabs->SetTextColor(WED_Color_RGBA(wed_Tabs_Text));
	prop_tabs->AddListener(mMapPane);

	// --------------- Selection ---------------

	static const char * sel_t[] = { "Name", "Type", NULL };
	static		 int	sel_w[] = { 120, 120 };

	WED_PropertyPane * prop_pane1 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane1, "Selection");

	// --------------- Pavement Tab Mode ---------------

	WED_PropertyPane * prop_pane2 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane2, "Pavement");

	// --------------- ATC Taxi + Flow ---------------

	WED_PropertyPane * prop_pane3 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane3, "Taxi+Routes");

	// --------------- Lights and Markings ---------------

	WED_PropertyPane * prop_pane4 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane4, "Lights+Marking");

	// ---------------- 3D Mode ---------------------

	WED_PropertyPane * prop_pane5 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane5, "3D+Objects");

	// ---------------- Exclusions ------------------

	WED_PropertyPane * prop_pane6 = new WED_PropertyPane(prop_tabs->GetPaneOwner(), inDocument, sel_t, sel_w,inDocument->GetArchive(), propPane_Selection, 0);
	prop_tabs->AddPane(prop_pane6, "Exclusion+Boundary");

	// ---------------- TCE -------------
	mTCEPane = new WED_TCEPane(this, inDocument,inDocument->GetArchive());
	prop_tabs->AddPane(mTCEPane, "Texture");

	// --------------- Hierarchy  View ---------------

	static const char * titles[] =  { "Locked", "Hidden", "Name", 0 };
	static int widths[] =			{ 30,		30,		200		};

	mPropPane = new WED_PropertyPane(this, inDocument, titles, widths,inDocument->GetArchive(), propPane_Hierarchy, 0);
	mPropPane->SetParent(mPropSplitter);
	mPropPane->Show();
	mPropPane->SetSticky(1,0.5,1,1);

	/****************************************************************************************************************************************************************
	 * MAP PREVIEW WINDOW
	****************************************************************************************************************************************************************/

	mMapPreviewWindow = new WED_MapPreviewWindow(this, mDocument);
	mMapPreviewPane = mMapPreviewWindow->MapPreviewPane();

	/****************************************************************************************************************************************************************
	 * FINAL CLEANUP
	****************************************************************************************************************************************************************/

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
	// Not earlier: Qt makes a panel narrower with the window, and it would be stored so. If the layout can't be read, the panel stays as it is.
	XWin::SetPanelLayout(GUI_GetPrefString("qt","document_panels",""));
	if (inDocument->ReadIntPref("window/x_loc", INT_MIN, IDocPrefs::pref_type_doc) == INT_MIN)
		PositionWasNotStored();

	if (zw[0] <= 0 || zw[1] <= 0) XWin::GetClientSize(zw,zw+1);		// a broken file

	int main_split = inDocument->ReadIntPref("window/main_split",zw[0] / 5);
	int main_split2 = inDocument->ReadIntPref("window/main_split2",zw[0] * 2 / 3);
	int prop_split = inDocument->ReadIntPref("window/prop_split",zw[1] / 2);
	int prev_split = inDocument->ReadIntPref("window/prev_split",zw[1] / 3);


	int split[4] = { main_split, main_split2, prop_split, prev_split };
	// Splitters outside the window, for example inherited from a document with a larger one, would hide panes.
	if (split[1] < 0 || split[1] > zw[0])
	{
		split[0] = zw[0] / 5;
		split[1] = zw[0] * 2 / 3;
	}
	if (split[0] < 0 || split[0] > zw[0]) split[0] = zw[0] / 5;		// no matter if it is beyond split[1], see OldSplit
	if (split[2] < 0 || split[2] > zw[1]) split[2] = zw[1] / 2;
	if (split[3] < 0 || split[3] > zw[1]) split[3] = zw[1] / 3;
	std::copy(split, split + 4, mStoredSplit);
	std::copy(zw, zw + 2, mStoredSize);
	mOldSplitRoom[0] = split[1] - split[0];
	mOldSplitRoom[1] = zw[1] - split[3];
	PlaceSplitters();
	mMapPane->ZoomShowAll();
	Show();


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
	if (mImpl) GUI_SetPrefString("qt","document_panels",GetPanelLayout().c_str());		// null after XQt_Shutdown
	delete mLibraryPanel;
	delete mHierarchy;
	delete mMapPreviewWindow;
}

// What to store for a splitter that only older versions have. They would show a pane of no size if it were beyond `end`: the next
// splitter, or the height of the window. So it leaves 100 pixels, or what was there when the document was opened, if that was less.
static int	OldSplit(int stored, int room, int end)
{
	return max(0, min(stored, end - (room > 0 ? min(room, 100) : 100)));
}

int		WED_DocumentWindow::RightWidth(void)
{
	int b[4];
	GUI_Pane::GetBounds(b);
	return b[2] - mMainSplitter2->GetSplitPoint();
}

// If the screen is much too small for the stored window, panes that would take much of it get the same part of the room as they had of
// the stored window. The user can still resize the small one, so this doesn't depend on its size now, only on the panels.
int		WED_DocumentWindow::WidthOnScreen(int wanted)
{
	if (mOpenedWidth >= mStoredSize[0] * 3 / 4) return wanted;
	return max(min(wanted, mRoom * 2 / 5), (int) lround((double) wanted * mRoom / mStoredSize[0]));
}

// The width to store so that WidthOnScreen gives this one
int		WED_DocumentWindow::WantedWidth(int on_screen)
{
	if (mOpenedWidth >= mStoredSize[0] * 3 / 4 || on_screen <= mRoom * 2 / 5) return on_screen;
	return (int) lround((double) on_screen * mStoredSize[0] / mRoom);
}

// Shows the splitters where the user wants them, or as near as the window and its panels leave room for. The map goes first, down to its minimum.
void	WED_DocumentWindow::PlaceSplitters(void)
{
	int b[4], xy[2], zw[2], stored[2];
	XWin::GetClientSize(zw,zw+1);
	if (GetBoundsToStore(xy,stored) || mOpenedWidth == 0) mOpenedWidth = zw[0];
	GUI_Pane::GetBounds(b);
	mRoom = max(MIN_RIGHT_WIDTH, b[2] + mOpenedWidth - zw[0]);
	const int most = max(MIN_RIGHT_WIDTH, b[2] - MIN_MAP_WIDTH);
	mMainSplitter2->AlignContentsAt(b[2] - min(WidthOnScreen(mStoredSize[0] - mStoredSplit[1]), most));
	mPropSplitter->AlignContentsAt((int) lround((double) mStoredSplit[2] * b[3] / mStoredSize[1]));
	mPlacedRight = RightWidth();
	mPlacedProp = mPropSplitter->GetSplitPoint();
	mAutoOpen = 0;
}

// The user wants a splitter where he has moved it to. But if there was no room for the width he wanted and he makes the panes still
// wider, he wants more than before: so much more in proportion.
void	WED_DocumentWindow::KeepMovedSplitters(void)
{
	int b[4];
	GUI_Pane::GetBounds(b);
	const int right = RightWidth(), prop = mPropSplitter->GetSplitPoint();
	if (right != mPlacedRight)
	{
		const int before = WidthOnScreen(mStoredSize[0] - mStoredSplit[1]);
		const bool more = !mAutoOpen && right > mPlacedRight && before > mPlacedRight && mPlacedRight > 0;
		mStoredSplit[1] = mStoredSize[0] - WantedWidth(more ? (int) lround((double) right * before / mPlacedRight) : right);
		mAutoOpen = 0;
	}
	if (prop != mPlacedProp && b[3] > 0) mStoredSplit[2] = (int) lround((double) prop * mStoredSize[1] / b[3]);
	mPlacedRight = right;
	mPlacedProp = prop;
}

void	WED_DocumentWindow::GLReshaped(int inWidth, int inHeight)
{
	const bool opened = mOpenedWidth > 0;		// else there are no splitters yet, or the constructor will place them
	if (opened) KeepMovedSplitters();
	GUI_Window::GLReshaped(inWidth, inHeight);
	if (opened) PlaceSplitters();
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
	switch(command) {
	case wed_autoClosePane:								// come with each move of the mouse
	case wed_autoOpenPropPane:	break;
	case gui_Undo:										// the field has nothing of its own to undo or redo, else these don't come here
	case gui_Redo:				mHierarchy->EndEdit(false);	break;		// saving would empty the redo list
	default:					mHierarchy->EndEdit(true);
	}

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
		{
			XWin::ShowAllPanels();
			int zw[2];
			XWin::GetClientSize(zw,zw+1);
			mStoredSplit[1] = mStoredSize[0] - WantedWidth(zw[0] - zw[0] * 2 / 3);
			mStoredSplit[2] = mStoredSize[1] / 2;
			PlaceSplitters();
		}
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
	case wed_autoOpenPropPane:
		if (mAutoOpen == 0)
		{
			int w,h;
			XWin::GetBounds(&w, &h);
			KeepMovedSplitters();
			mAutoOpen = 1;
			int aproxTabsWidth = 100 + gFontSize * 28;
			mMainSplitter2->AlignContentsAt(w - aproxTabsWidth);
			mPlacedRight = RightWidth();
		}
		return 1;
	case wed_autoClosePane:
		if (mAutoOpen)
		{
			KeepMovedSplitters();
			PlaceSplitters();
		}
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
	case wed_ImportGateway: WED_DoImportFromGateway(mDocument, mMapPane, mPropPane); return 1;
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
	default: return mMapPane->Map_HandleCommand(command);	break;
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
	case wed_autoOpenPropPane:
	case wed_autoClosePane:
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
	case gui_Save:		return mDocument->IsDirty() || mHierarchy->HasTypedName();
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
		mHierarchy->EndEdit(true);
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

		const bool stored_size = GetBoundsToStore(xy,zw);
		if (XWin::HasKnownPosition())		// else keep what is stored, for users on other systems
		{
			prefs->WriteIntPref("window/x_loc",xy[0]);
			prefs->WriteIntPref("window/y_loc",xy[1]);
		}
		// Where the user wants them, not where there was room for them. In a window of another size they can be further from the
		// edge than it is wide; opening it again limits them.
		KeepMovedSplitters();
		int split[2] = { max(0, mStoredSplit[1]), mStoredSplit[2] };
		if (!stored_size)
		{
			split[0] = max(MIN_MAP_WIDTH, zw[0] - WidthOnScreen(mStoredSize[0] - mStoredSplit[1]));
			split[1] = (int) lround((double) mStoredSplit[2] * zw[1] / mStoredSize[1]);
		}
		prefs->WriteIntPref("window/main_split",OldSplit(mStoredSplit[0], mOldSplitRoom[0], split[0]));
		prefs->WriteIntPref("window/main_split2",split[0]);
		prefs->WriteIntPref("window/prop_split",split[1]);
		prefs->WriteIntPref("window/prev_split",OldSplit(mStoredSplit[3], mOldSplitRoom[1], zw[1]));
		prefs->WriteIntPref("window/width",zw[0]);
		prefs->WriteIntPref("window/height",zw[1]);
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
	mHierarchy->EndEdit(true);
}

bool	WED_DocumentWindow::Closed(void)
{
	mDocument->TryClose();
	return false;
}


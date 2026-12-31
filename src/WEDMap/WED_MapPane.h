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

#ifndef WED_MAPPANE_H
#define WED_MAPPANE_H


#include "CompGeomDefs2.h"
#include "GUI_Commander.h"
#include "GUI_Listener.h"

#include <stdint.h>

class GUI_Pane;
class WED_Map;
class WED_MapFrame;
class WED_MapToolNew;
class WED_MapLayer;

class	WED_StructureLayer;
class	WED_ATCLayer;
class	WED_BoundaryLayer;
class	WED_PreviewLayer;
class	WED_WorldMapLayer;
class	WED_NavaidLayer;
class	WED_TerrainLayer;

class	WED_CreatePointTool;
class	WED_CreatePolygonTool;
class	WED_CreateEdgeTool;
class	IResolver;
class	IDocPrefs;
class	WED_Archive;
class	WED_SlippyMap;
class	XWin;
#if WITHNWLINK
class	WED_NWInfoLayer;
#endif

// The modes of the map: what it shows and locks. In the order of kModes in WED_PropertyPanel.qt.cpp.
enum {
	tab_Selection,
	tab_Pavement,
	tab_ATC,
	tab_Lights,
	tab_3D,
	tab_Exclusions,
	tab_Texture,
	tab_Count
};

/*

	The map with its layers and tools, and the widgets round it. It is no pane itself: WED_Map is one, and belongs to the pane that it is put in.
	Delete this before that pane. The widgets go into the window, so make it before the window's first panel.

	Note: the map pane is _not_ a commander.  Commanders participate in focus in a direct chain -- that is, two commanders can't "share" focus.  But
	the map pane has to share focus with the property panes...that is, while keyboard focus is in the property pane, the map pane still has to be
	in the chain so that some of the menu items, like "show terrasever" work.  So...we develop a separate set of APIs and let the document window
	"shop around" keyboard and menu choices to everyone.

*/

class	WED_MapPane : public GUI_Listener {
public:

						 WED_MapPane(GUI_Commander * cmdr, XWin * window, GUI_Pane * root, double log_bounds[4], IResolver * resolver, WED_Archive * archive);
	virtual				~WED_MapPane();

			void		ZoomShowAll(void);
			Bbox2		GetMapVisibleBounds(void);

			void		ZoomShowSel(double scale = 1.05);   // scale is area shown vs size of object, i.e. by default 5% margin all around
			void		CenterOnPoint(const Point2& centerLL);

			void		SetResource(const string& r, int res_type);

			WED_MapFrame *		GetFrame(void) { return mFrame; }
			void				SyncOptions(void);								// after code has set a property of a tool. Before that, call EndEdit(true) of the frame

			// The map itself (its pixel space is window GL coordinates) and its tools, for automation.
			WED_Map *			GetMap(void) { return mMap; }
			int					CountTools(void) const { return mTools.size(); }
			WED_MapToolNew *	GetNthTool(int n) const { return mTools[n]; }	// NULL for a place without a button
			int					GetCurrentTool(void) const { return mCurrentTool; }
			void				SetCurrentTool(int n);							// as if its button was clicked: also ends what the tool was doing if it is the current one

			int				Map_KeyPress(uint32_t inKey, int inVK, GUI_KeyFlags inFlags)	 	;
			int				Map_HandleCommand(int command) 									;
			int				Map_CanHandleCommand(int command, string& ioName, int& ioCheck) ;
			int				GetTabFilterMode(void) const { return mTabFilterMode; }		// tab_*

			void			FromPrefs(IDocPrefs * prefs);
			void			ToPrefs(IDocPrefs * prefs);

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t				inMsg,
							intptr_t				inParam);

private:

			void		SetTabFilterMode(int mode);


	WED_Map *				mMap;

	vector<WED_MapLayer *>	mLayers;
	vector<WED_MapToolNew *>mTools;

	WED_SlippyMap *			mSlippyMap;
	WED_StructureLayer *	mStructureLayer;
	WED_ATCLayer *			mATCLayer;
	WED_BoundaryLayer *		mBdyLayer;
	WED_PreviewLayer *		mPreview;
	WED_WorldMapLayer *		mWorldMap;
	WED_NavaidLayer *		mNavaidMap;
	WED_TerrainLayer*		mTerrainMap;
#if WITHNWLINK
	WED_NWInfoLayer *		mNWInfoLayer;
#endif
	WED_MapFrame *			mFrame;
	int						mCurrentTool;

	IResolver *				mResolver;
	int						mTabFilterMode;

	WED_CreatePointTool *	mObjTool;
	WED_CreatePolygonTool *	mFacTool;
	WED_CreatePolygonTool * mFstTool;
	WED_CreatePolygonTool * mStrTool;
	WED_CreatePolygonTool * mLinTool;
	WED_CreatePolygonTool * mAgsTool;
	WED_CreatePolygonTool * mPolTool;
#if ROAD_EDITING
	WED_CreateEdgeTool    * mNetTool;
#endif
};


#endif

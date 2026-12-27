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

#ifndef WED_DOCUMENTWINDOW_H
#define WED_DOCUMENTWINDOW_H

#include "GUI_Window.h"
#include "GUI_Listener.h"

class	WED_MapPane;
class	WED_MapPreviewPane;
class	WED_MapPreviewWindow;
class	WED_TCEPane;
class	WED_Document;
class	WED_PropertyPane;
class	WED_PropertyTable;
class	WED_LibraryPanel;
class	WED_HierarchyPanel;
class	GUI_Splitter;

class	WED_DocumentWindow : public GUI_Window, public GUI_Listener {
public:
				 WED_DocumentWindow(
				 		const char * 	inTitle,
				 		GUI_Commander * inCommander,
				 		WED_Document *	inDocument);
	virtual		~WED_DocumentWindow();

	void		SetFilter(string& filter);
	virtual	int	HandleKeyPress(uint32_t inKey, int inVK, GUI_KeyFlags inFlags);
	virtual	int	HandleCommand(int command);
	virtual	int	CanHandleCommand(int command, string& ioName, int& ioCheck);

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t				inMsg,
							intptr_t				inParam);

	virtual	bool	Closed(void);
	virtual	void	PanelButton(void);
	virtual	void	GLReshaped(int inWidth, int inHeight);

	WED_MapPane *	GetMapPane(void) { return mMapPane; }

private:

	void			PlaceSplitters(void);
	void			KeepMovedSplitters(void);
	int				RightWidth(void);
	int				WidthOnScreen(int wanted);
	int				WantedWidth(int on_screen);

	int							mStoredSize[2] = { 0 };	// for which the splitters were stored
	int							mStoredSplit[4];		// library, map, properties, library preview: positions in the window with its panels.
														// The user wants the middle two. Only loading, moving them and Restore Panes change those.
	int							mOldSplitRoom[2];		// between the first and the second, and above the last, when the document was opened
	int							mOpenedWidth = 0;		// what the system made of the stored one
	int							mRoom;					// for map and properties in a window of that width with the panels of now
	int							mPlacedRight;			// width of the properties and position of the one between them, as shown,
	int							mPlacedProp;			// until the user moves them
	WED_Document *				mDocument;
	WED_MapPane *				mMapPane;
	WED_MapPreviewPane *		mMapPreviewPane;
	WED_MapPreviewWindow *		mMapPreviewWindow;
	WED_PropertyPane *			mPropPane;
	WED_TCEPane *				mTCEPane;

	GUI_Splitter *				mMainSplitter2;
	GUI_Splitter *				mPropSplitter;
	WED_LibraryPanel *			mLibraryPanel;
	WED_HierarchyPanel *		mHierarchy;
	int							mAutoOpen;				// if the mouse has made the property panes wider, for now
};

#endif


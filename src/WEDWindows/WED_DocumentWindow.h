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
class	WED_Document;
class	WED_LibraryPanel;
class	WED_HierarchyPanel;
class	WED_PropertyPanel;

class	WED_DocumentWindow : public GUI_Window, public GUI_Listener {
public:
				 WED_DocumentWindow(
				 		const char * 	inTitle,
				 		GUI_Commander * inCommander,
				 		WED_Document *	inDocument);
	virtual		~WED_DocumentWindow();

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

	void			EndEdits(bool save);			// in all its panels, before anything else is done with the document: what is typed becomes a command, or is dropped. HandleCommand does it itself.
	bool			HasTyped(void) const;			// something that EndEdits(true) would save
	static void		EndAllEdits(void);				// saves in all documents, also in the options of the map's tools

	WED_MapPane *	GetMapPane(void) { return mMapPane; }
	WED_HierarchyPanel *	GetHierarchy(void) { return mHierarchy; }		// these two for tests
	WED_PropertyPanel *		GetProperties(void) { return mProperties; }

private:

	void			PlacePanels(void);				// as the user left them, else as they are at first. In both cases with room for the map

	int							mStoredSplit[4];		// library, map, properties, library preview: positions in the window with its panels, or -1 if none is stored.
														// Older versions have splitters there. The third also says how high the properties are at first.
	int							mOldSplitRoom[4];		// what each of these left up to the next one or the edge, when the document was opened
	WED_Document *				mDocument;
	string						mPlacedPanels;			// their layout before the user changed anything
	int							mFirstSize[2];			// while the window waits for the system to maximize it, at most until the user does something; else 0
	WED_MapPane *				mMapPane;
	WED_MapPreviewPane *		mMapPreviewPane;
	WED_MapPreviewWindow *		mMapPreviewWindow;

	WED_LibraryPanel *			mLibraryPanel;
	WED_HierarchyPanel *		mHierarchy;
	WED_PropertyPanel *			mProperties;
};

#endif


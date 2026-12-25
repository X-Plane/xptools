#ifndef WED_LibraryPanel_H
#define WED_LibraryPanel_H

#include "GUI_Listener.h"

class	GUI_Commander;
class	ITexMgr;
class	WED_LibraryMgr;
class	WED_MapPane;
class	WED_ResourceMgr;
class	XWin;

// The library as a tree with its filter, in a panel "library" of a document's window, and under it the panel "library_preview" with a picture of
// what is selected. Qt widgets, but no Qt in this header.
// - Delete it before `window` and `parent`.
// - ~WED_Document deletes the managers first. Then its msg_DocumentDestroyed deletes the window, and that deletes us. In between
//   mLibrary is a dangling pointer. That is safe only because no event loop runs there, and because our destructor doesn't use it.
// - The widgets belong to the window and can stay longer.
class WED_LibraryPanel : public GUI_Listener {
public:
								 WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr, WED_ResourceMgr * res_mgr, ITexMgr * tex_mgr, WED_MapPane * map);
	virtual						~WED_LibraryPanel();

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam);

private:

	struct Widgets;

	void			ListPacks(void);
	void			Rebuild(bool new_search);		// tells neither the map nor the preview
	string			ShowSelected(void);				// in the preview. Returns its virtual path. The window can be gone after it, and we too.
	void			Select(const string& path);		// tells them, but leaves the tree alone. The window can be gone after it, and we too.
	void			Picked(const string& vpath);	// in the preview of a folder
	void			MarkSelected(void);				// the other way round

	WED_LibraryMgr *			mLibrary;
	WED_MapPane *				mMap;				// it gets what the user selects
	Widgets *					mWidgets;
	string						mSelected;			// "Library/" or "Local/", and the virtual path. Stays if the tree doesn't have it for a while.
	bool						mMarking;
};

#endif /* WED_LibraryPanel_H */

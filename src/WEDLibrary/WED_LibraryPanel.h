#ifndef WED_LibraryPanel_H
#define WED_LibraryPanel_H

#include "GUI_Listener.h"

class	GUI_Commander;
class	WED_LibraryMgr;
class	WED_LibraryPreviewPane;
class	WED_MapPane;
class	XWin;

// The library as a tree with its filter, in a panel "library" of a document's window. A Qt widget, but no Qt in this header.
// - Delete it before `window` and `parent`.
// - ~WED_Document deletes the library manager first. Then its msg_DocumentDestroyed deletes the window, and that deletes us. In between
//   mLibrary is a dangling pointer. That is safe only because no event loop runs there, and because our destructor doesn't use it.
// - The widget belongs to the window and can stay longer.
class WED_LibraryPanel : public GUI_Listener {
public:
								 WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr);
	virtual						~WED_LibraryPanel();

			void	SetMap(WED_MapPane * map, WED_LibraryPreviewPane * preview);		// they get what the user selects

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam);

private:

	struct Widgets;

	void			ListPacks(void);
	void			Rebuild(bool new_search);		// tells neither the map nor the preview
	void			Select(const string& path);		// tells them, but leaves the tree alone
	void			MarkSelected(void);				// the other way round

	WED_LibraryMgr *			mLibrary;
	WED_MapPane *				mMap;
	WED_LibraryPreviewPane *	mPreview;
	Widgets *					mWidgets;
	string						mSelected;			// "Library/" or "Local/", and the virtual path. Stays if the tree doesn't have it for a while.
	bool						mMarking;
};

#endif /* WED_LibraryPanel_H */

#ifndef WED_LibraryPanel_H
#define WED_LibraryPanel_H

#include "GUI_Listener.h"
#include "WED_LibraryListAdapter.h"

class	GUI_Commander;
class	WED_LibraryMgr;
class	XWin;

// The list of the library with its filter, in a panel "library" of a document's window. A Qt widget, but no Qt in this header.
// - Delete it before `window` and `parent`.
// - ~WED_Document deletes the library manager first. Then its msg_DocumentDestroyed deletes the window, and that deletes us. In between,
//   the adapter has a dangling pointer to the manager. That is safe only because no event loop runs there, so nobody asks the adapter,
//   and because our destructor doesn't either.
// - The widget belongs to the window and can stay longer.
class WED_LibraryPanel : public GUI_Listener {
public:
								 WED_LibraryPanel(XWin * window, GUI_Commander * parent, WED_LibraryMgr * mgr);
	virtual						~WED_LibraryPanel();

	WED_LibraryListAdapter *	GetAdapter(void) { return &mAdapter; }

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam);

private:

	struct Widgets;

	void			ListPacks(void);
	void			Filter(void);

	WED_LibraryListAdapter	mAdapter;
	Widgets *				mWidgets;
	int						mPack;			// the one that the list shows
};

#endif /* WED_LibraryPanel_H */

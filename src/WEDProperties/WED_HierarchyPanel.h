#ifndef WED_HierarchyPanel_H
#define WED_HierarchyPanel_H

#include "GUI_Listener.h"
#include <set>

using std::set;

class	GUI_Commander;
class	IDocPrefs;
class	IResolver;
class	WED_Archive;
class	XWin;

// The tree of all things of a document, in a panel "hierarchy" of its window, as a tab behind "library". Qt widgets, but no Qt in this header.
// - The document is the truth for everything here except which folders are open.
// - A selection made with the mouse reaches the document only when the button goes up, or if that doesn't come, before the next command.
// - The constructor fills the tree once. After that only messages of the archive do.
// - Delete it before `window` and `parent`. The archive must still be there. The widgets can stay longer.
class WED_HierarchyPanel : public GUI_Listener {
public:
								 WED_HierarchyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver);
	virtual						~WED_HierarchyPanel();

	void			FromPrefs(IDocPrefs * prefs);			// opens all folders that aren't in there
	void			ToPrefs(IDocPrefs * prefs);

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam);

private:

	struct Widgets;

	void			Update(bool new_search);		// fills the model with what the search finds, and keeps open folders, current row and place. See mBefore.
	void			OpenFolders(void);				// the view from mClosed; all while searching
	void			MarkSelected(void);				// mSelected in the tree
	void			Reveal(void);					// scrolls to a selected row if none can be seen
	void			Select(void);					// the document gets the selection of the tree. The window can be gone after it, and we too.

	GUI_Commander *				mParent;
	WED_Archive *				mArchive;
	IResolver *					mResolver;
	Widgets *					mWidgets;
	set<int>					mClosed;			// IDs of folders, also of some that are gone: undo can bring them back. All others are open.
	set<int>					mSelected;			// what the document had selected at its last message, also what has no row
	int							mBefore[2];			// the first row in view and the current one from before the search, to go back to if nothing is selected at its end
	bool						mMarking;			// the tree's selection changes, but not by the user
};

#endif /* WED_HierarchyPanel_H */

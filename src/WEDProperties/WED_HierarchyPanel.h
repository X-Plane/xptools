#ifndef WED_HierarchyPanel_H
#define WED_HierarchyPanel_H

#include "GUI_Listener.h"
#include <map>
#include <set>
#include <string>
#include <utility>

using std::pair;
using std::set;
using std::string;

class	GUI_Commander;
class	IDocPrefs;
class	IResolver;
class	WED_Archive;
class	WED_Thing;
class	XWin;

// The tree of all things of a document, in a panel "hierarchy" of its window, as a tab behind "library". Qt widgets, but no Qt in this header.
// - The document is the truth for everything here except which folders are open.
// - The search field fills the tree too, and then what is found counts: a folder that is listed only for what is in it can't be selected.
// - A selection reaches the document only when the mouse button or the key goes up, or if that doesn't come, before the next command.
// - The constructor fills the tree once. After that only messages of the archive and the search field do.
// - A name that is being typed becomes a command when the focus goes elsewhere, which is Qt's doing. Whoever does something else calls EndEdit first.
// - Delete it before `window` and `parent`. The archive must still be there. The widgets can stay longer.
class WED_HierarchyPanel : public GUI_Listener {
public:
								 WED_HierarchyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver);		// the properties make it wider
	virtual						~WED_HierarchyPanel();

	void			FromPrefs(IDocPrefs * prefs);			// opens all folders that aren't in there
	void			ToPrefs(IDocPrefs * prefs);
	void			Close(const set<int>& folders);			// besides those that are closed. They may be so new that no message told of them yet.

	void			EndEdit(bool save);						// save: a name that is being typed becomes a command of its own. Else it is dropped.
	bool			HasTypedName(void) const;				// a name is being edited, and its text isn't the thing's name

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
	void			Select(bool by_key);			// the document gets the selection of the tree. The window can be gone after it, and we too. What keys select one after the other is one undo step.

	void			Rename(int id, const string& name);		// can show an alert
	void			SaveAndCatchUp(void);			// from the event loop: the name that is being typed, and then the tree gets what is in mMissed
	void			Toggle(int id, int column, bool all);	// the lock or the eye. all: whatever is selected gets what this one gets.
	pair<WED_Thing *, int>	DropTarget(int row, int parent) const;		// the new parent and the position in it, for a row of the tree as in QAbstractItemModel::dropMimeData. Null if it is gone, or if nothing may be dropped there.
	bool			CanDrop(int row, int parent);
	bool			Drop(int row, int parent);		// moves what the document has selected. False if that can't be.

	GUI_Commander *				mParent;
	WED_Archive *				mArchive;
	IResolver *					mResolver;
	Widgets *					mWidgets;
	set<int>					mClosed;			// IDs of folders, also of some that are gone: undo can bring them back. All others are open.
	set<int>					mSelected;			// what the document had selected at its last message, also what isn't marked in the tree
	int							mBefore[2];			// the first row in view and the current one from before the search, to go back to if nothing is selected at its end
	bool						mMarking;			// the tree's selection changes, but not by the user
	std::map<int, bool>			mCanDrop;			// whether the selection can go into this folder, as Qt asks at each move of the mouse and it takes 100 ms with 10000 taxiways
	long long					mCanDropKey;		// the archive's CacheKey that those answers are for
	intptr_t					mMissed;			// what has changed while something was being written (WED_IsWriting). The tree can't be filled then: that deletes the editor, which Qt still uses.
													// Or before a typed name is saved, see SaveAndCatchUp.
};

#endif /* WED_HierarchyPanel_H */

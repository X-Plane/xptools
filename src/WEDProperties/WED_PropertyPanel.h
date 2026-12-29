#ifndef WED_PropertyPanel_H
#define WED_PropertyPanel_H

#include "GUI_Listener.h"

class	GUI_Commander;
class	IResolver;
class	QModelIndex;
class	QPoint;
class	WED_Archive;
class	XWin;

// The properties of the selected objects in a panel "properties" at the right of a window, with the choice of the map mode above them. In the mode
// "Texture" it shows the texture editor instead. Qt widgets, but no Qt in this header.
// - The document is the truth for the values, and the map for the mode.
// - It makes no undo step by itself: only what the user types, picks or drags is one.
// - Another selection fills the table from the event loop, never in the message of it. A value that is being typed then goes to the object that it was typed for.
// - Whoever does something else calls EndEdit first. That is also for Undo and Redo, with false: else the value would be saved after them, and Redo be gone.
// - Delete it before `window` and `parent`. The archive must still be there, the other managers of the document can be gone if EndEdit was called before that. The widgets can stay longer.
// - `width` and `share`: see XWin::AddPanel. It gets at least WantedWidth, where the window has the room.
class WED_PropertyPanel : public GUI_Listener {
public:
								 WED_PropertyPanel(XWin * window, GUI_Commander * parent, WED_Archive * archive, IResolver * resolver, int mode, int width, double share);
	virtual						~WED_PropertyPanel();

	int				WantedWidth(void) const;				// all modes can be read, and the table has room for the names and two objects
	void			EndEdit(bool save);						// save: a value that is being typed becomes a command of its own. Else it is dropped. A drag in the texture editor ends in both cases, as one step
	bool			HasTypedValue(void) const;				// an editor is open, and has another value than the object
	void			ShowMode(int mode);						// tab_* of WED_MapPane.h. Only shows it: the map has it already

	virtual	void	ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t    			inMsg,
							intptr_t				inParam);

private:

	struct Widgets;

	void			ChooseMode(int mode);					// the user did. The window can be gone after it, and we too
	void			Refill(void);							// from mWidgets->refill
	void			PickFile(const QModelIndex& at, bool all);
	void			ShowMenu(const QPoint& where);			// in the table's viewport

	GUI_Commander *				mParent;
	WED_Archive *				mArchive;
	IResolver *					mResolver;
	Widgets *					mWidgets;
	int							mMode;
};

#endif /* WED_PropertyPanel_H */

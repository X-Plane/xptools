#ifndef XQTMENUS_QT_H
#define XQTMENUS_QT_H

// Menu bars and shortcuts on Qt, built from XMenuModel. Has Qt headers, so include it only in *.qt.* files. Main thread
// only.

#include "XMenuModel.h"
#include "XQtKeys.qt.h"

#include <QKeySequence>
class QMainWindow;

// The owner of the menus. Each of these may close the window: hide it and call deleteLater, never delete it. The Qt window
// then lives a little longer, and so do the calls: query and the others must check themselves that their XWin still exists.
struct XQtMenuHandler {
	// Is this command allowed now? The label stays as it is if ioName comes back empty, but a new one counts even if
	// the answer is no.
	std::function<bool(int cmd, string& ioName, int& ioCheck)>	query;
	// Only ever called right after query allowed it
	std::function<void(int cmd)>								picked;
	// The shortcut of a command that is not allowed does nothing, but arrow keys come here, as for KeyPressed, and the owner
	// decides: the 3D preview moves slowly with Control and an arrow. Never for a pick with the mouse.
	std::function<void(const XKey& key)>						refused_arrow;
};

// Gives the window these menus instead of the ones it had from here. With visible = false it gets only their shortcuts.
// The models are copied: call this again after changing them.
void			XQt_SetMenus(QMainWindow * window, const vector<XMenuModel *>& menus, bool visible, const XQtMenuHandler& handler);

// Empty if the entry has no key
QKeySequence	XQt_Shortcut(const XMenuEntry& entry);

#endif

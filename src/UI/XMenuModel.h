#ifndef XMENUMODEL_H
#define XMENUMODEL_H

// A menu as plain data, without a toolkit. The Qt backend builds its menus from this (XQtMenus.qt.h); GUI_Menu points to
// one when TOOLKIT_QT.

#include "GUI_Defs.h"

struct XMenuModel;

struct XMenuEntry {
	string			label;					// UTF-8. & marks the letter to press, && is a real &
	int				cmd = 0;				// 0 = none: separators, items with a submenu, and items of popup menus
	int				key = 0;				// GUI_KEY_* or a character, 0 = no shortcut
	int				flags = 0;				// gui_*Flag for the key
	bool			checked = false;
	bool			disabled = false;
	bool			separator = false;
	XMenuModel *	submenu = nullptr;		// not owned
};

struct XMenuModel {
	string				title;
	vector<XMenuEntry>	items;				// index = position in the GUI_MenuItem_t table, so separators count
};

// Replaces all items, also the submenus attached to them. The table ends with a NULL name; "-" is a separator and a
// ; in front means disabled.
inline void	XMenu_SetItems(XMenuModel& menu, const GUI_MenuItem_t items[])
{
	menu.items.clear();
	for (int n = 0; items[n].name; ++n)
	{
		XMenuEntry e;
		e.label = items[n].name;
		if (!e.label.empty() && e.label[0] == ';')
		{
			e.disabled = true;
			e.label.erase(0, 1);
		}
		e.separator = e.label == "-";
		e.cmd = items[n].cmd;
		e.key = items[n].key;
		e.flags = items[n].flags;
		e.checked = items[n].checked != 0;
		menu.items.push_back(e);
	}
}

#endif

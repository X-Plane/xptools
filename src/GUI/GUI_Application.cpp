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

#include "GUI_Application.h"
#include "AssertUtils.h"
#include "GUI_Menus.h"
#include "XWin.h"
#include "GUI_Window.h"
#include "XQtApp.qt.h"

GUI_Application *	gApplication = NULL;

// main has called XQt_Init before.
GUI_Application::GUI_Application(int& argc, char* argv[]) : args(argc, argv),
		GUI_Commander(NULL)
{
	DebugAssert(gApplication == NULL);
	gApplication = this;

	XQtCallbacks cb;
	cb.try_quit = [this] { if (CanQuit()) Quit(); };		// never while XWin::IsBusy(), XQtApp sees to that
	cb.open_files = [this](const vector<string>& files) { OpenFiles(files); };
	XQt_SetCallbacks(cb);
}

GUI_Application::~GUI_Application()
{
	XQt_Shutdown();
	for (GUI_Menu m : mMenus)
		delete m;
	DebugAssert(gApplication == this);
	gApplication = NULL;
}

int				GUI_Application::Run(void)
{
	return XQt_Run();
}

void			GUI_Application::Quit(void)
{
	XQt_Quit();
}

GUI_Menu		GUI_Application::GetMenuBar(void)
{
	return &mMenuBar;
}

GUI_Menu		GUI_Application::GetPopupContainer(void)
{
	return NULL;
}

GUI_Menu	GUI_Application::CreateMenu(const char * inTitle, const GUI_MenuItem_t items[], GUI_Menu parent, int parentItem)
{
	GUI_Menu new_menu = new XMenuModel;
	new_menu->title = inTitle;
	mMenus.insert(new_menu);
	XMenu_SetItems(*new_menu, items);

	if (parent == GetPopupContainer())
	{
		mPopups.insert(new_menu);
		return new_menu;
	}
	if (parent == GetMenuBar())
		mBarMenus.push_back(new_menu);
	else
	{
		DebugAssert(parentItem >= 0 && parentItem < parent->items.size());
		parent->items[parentItem].submenu = new_menu;
	}
	GUI_Window::UpdateMenuBars();
	return new_menu;
}

void	GUI_Application::RebuildMenu(GUI_Menu menu, const GUI_MenuItem_t items[])
{
	XMenu_SetItems(*menu, items);
	if (!mPopups.count(menu))
		GUI_Window::UpdateMenuBars();
}

// On the Mac all windows share the items for these, so they can come from a window that is hidden or that isn't active.
static bool	IsAppCommand(int cmd)
{
	return cmd == gui_About || cmd == gui_Prefs || cmd == gui_Quit;
}

bool	GUI_Application::MenuQuery(GUI_Commander * window, int cmd, string& ioName, int& ioCheck)
{
	if (cmd == gui_Quit && XWin::IsBusy()) return false;		// what is on the stack may need the documents
	if (IsAppCommand(cmd)) return DispatchCanHandleCommand(cmd, ioName, ioCheck);
#if APL
	if (XWin::IsDialogActive()) return false;				// the menu bar still works then. Cut would hit the document, not the text.
#endif
	return window->DispatchCanHandleCommand(cmd, ioName, ioCheck);
}

void	GUI_Application::MenuPicked(GUI_Commander * window, int cmd)
{
	if (IsAppCommand(cmd))	DispatchHandleCommand(cmd);
	else					window->DispatchHandleCommand(cmd);
}

int			GUI_Application::HandleCommand(int command)
{
	switch(command) {
	case gui_About: this->AboutBox(); return 1;
	case gui_Prefs: this->Preferences(); return 1;
	case gui_Quit: if (this->CanQuit()) this->Quit(); return 1;
	default: return 0;
	}
}

int			GUI_Application::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	switch(command) {
	case gui_About: return 1;
	case gui_Prefs: return 1;
	case gui_Quit: return 1;
	default: return 0;
	}
}


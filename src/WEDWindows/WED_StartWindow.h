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

#ifndef WED_StartWindow_H
#define WED_StartWindow_H

#include "XWin.h"
#include "GUI_Commander.h"
#include "GUI_Listener.h"

class	GUI_QtFocus;
class	QLabel;
class	QPushButton;
class	QStackedWidget;
class	QStandardItemModel;
class	QTreeView;
class	WED_Document;
class	WED_DocumentWindow;

// A window of Qt widgets with three pages: the messages while WED starts, "choose your X-Plane folder", and the scenery packages.
class WED_StartWindow : public XWin, public GUI_Commander, public GUI_Listener  {
public:

					 WED_StartWindow(GUI_Commander * cmder);
	virtual			~WED_StartWindow();

			void	ShowMessage(const string& msg);			// "" when WED has started

			// Programmatic equivalent of picking a package in the list and clicking Open.
			// Returns false if there is no such package or it failed to open (the error was already shown to the user).
			bool	OpenPackage(const string& name);

	// The currently open documents, in the order they were opened.
	static	int		CountOpenDocuments(void);
	static	void	GetNthOpenDocument(int n, WED_Document *& out_doc, WED_DocumentWindow *& out_window, string& out_package);

	// Before WED quits: ends an open edit of a name. False if WED can't quit now, as the name is refused or a package is just being opened.
	static	bool	CanQuit(void);

	bool			Closed(void) override;
	void			Activate(int inActive) override;
	bool			MenuQuery(int cmd, string& ioName, int& ioCheck) override;
	void			MenuPicked(int cmd) override;

	void			ReceiveMessage(
							GUI_Broadcaster *		inSrc,
							intptr_t				inMsg,
							intptr_t				inParam) override;

	int				HandleCommand(int command) override;
	int				CanHandleCommand(int command, string& ioName, int& ioCheck) override;
	int				AcceptTakeFocus(void) override { return 1; }		// as GUI_Window: the active window never refuses

private:

			string	Selected(void) const;						// name of the package, "" if there is none
			bool	Select(const string& name);					// and scrolls to it. False if there is no such package.
			void	Fill(void);									// the list, from the package manager and sDocs. Keeps the selection.
			void	ShowPage(void);								// packages, or choose a folder; with folder, version and buttons. Not while a message is shown.
			bool	RenamePackage(const string& from, const string& to);		// false after an alert that tells why not
			bool	ApplyRename(void);							// what was typed last, if it isn't done yet
			bool	EndEdit(void);								// first in each command. False: don't do it.
			void	Do(int command);							// from a signal of a widget

	bool					mStarting;							// a message is shown
	string					mRenameFrom, mRenameTo;				// typed, but not done yet. Both "" if there is none.

	// Qt's window owns the widgets
	QStackedWidget *		mPages;
	QLabel *				mStatus;
	QWidget *				mNoFolderPage;
	QLabel *				mWhy;
	QPushButton *			mChooseFirst;
	QWidget *				mPackagePage;
	QLabel *				mFolder;
	QPushButton *			mChoose;
	QTreeView *				mList;
	QStandardItemModel *	mModel;
	QPushButton *			mNew;
	QPushButton *			mOpen;

	GUI_QtFocus *			mFocus;								// also the context of all connections, so they end with us. The widgets live a little longer.
};

#endif /* WED_StartWindow_H */

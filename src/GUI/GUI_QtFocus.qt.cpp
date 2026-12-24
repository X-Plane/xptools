#include "GUI_QtFocus.qt.h"
#include "GUI_Menus.h"
#include "GUI_TextTable.h"
#include "XQtPanelKeys.qt.h"
#include "XWin.qt.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>

GUI_QtFocus::GUI_QtFocus(GUI_Commander * parent, QWidget * panel) : GUI_Commander(parent), mPanel(panel)
{
	panel->installEventFilter(this);
	connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget * now) { FocusMoved(now); });
}

// This comes for all windows of the program. Anything but the panel and the OpenGL area of its window changes nothing: null when the
// program loses the focus, the menu bar, dialogs, and panels that have a GUI_QtFocus of their own.
void	GUI_QtFocus::FocusMoved(QWidget * now)
{
	XWinQtImpl * im = now ? XQt_WindowAround(mPanel) : nullptr;
	if (!im) return;
	XWinQtKeep keep(im);
	if (now == im->content)
	{
		// Only our own focus: the click that brought Qt's focus there may already have opened a text field
		if (IsFocused()) LoseFocus(1);
		return;
	}
	if (now != mPanel && !mPanel->isAncestorOf(now)) return;

	mFocus = now;
	QPointer<QObject> alive(this);
	// A floating panel becomes active itself, not our window, so the application's focus can still be in another window.
	// That one keeps its own focus for when it is active again.
	if (GetCmdParent()) GetCmdParent()->FocusChain(1);
	GUI_TextTable::EndOpenEdits();			// first, as it does nothing once the editor has lost the focus. It can show an alert.
	if (alive) TakeFocus();
}

bool	GUI_QtFocus::eventFilter(QObject * object, QEvent * e)
{
	if (e->type() == QEvent::KeyPress && object == mPanel && !mPanel->hasFocus())
	{
		XQt_PassKeyToWindow(mPanel, static_cast<QKeyEvent *>(e));			// Qt offers a key to the parents of a widget that ignores it
		return true;														// we may be gone
	}
	return false;
}

int		GUI_QtFocus::CanHandleCommand(int command, string& ioName, int& ioCheck)
{
	QLineEdit * field = qobject_cast<QLineEdit *>(mFocus);
	if (!field) return 0;
	switch(command) {
	case gui_Cut:
	case gui_Copy:
	case gui_Paste:
	case gui_Clear:
	case gui_SelectAll:
		return 1;							// always, else it would be done to the document
	case gui_Undo:
		if (!field->isUndoAvailable()) return 0;
		ioName = "&Undo";					// else the menu keeps the name of the document's last one
		return 1;
	case gui_Redo:
		if (!field->isRedoAvailable()) return 0;
		ioName = "&Redo";
		return 1;
	}
	return 0;
}

int		GUI_QtFocus::HandleCommand(int command)
{
	string name;
	int check = 0;
	if (!CanHandleCommand(command, name, check)) return 0;
	QLineEdit * field = qobject_cast<QLineEdit *>(mFocus);
	switch(command) {
	case gui_Cut:		field->cut();		break;
	case gui_Copy:		field->copy();		break;
	case gui_Paste:		field->paste();		break;
	case gui_Clear:		if (field->hasSelectedText()) field->del();	break;		// without a selection it takes the next character
	case gui_SelectAll:	field->selectAll();	break;
	case gui_Undo:		field->undo();		break;
	case gui_Redo:		field->redo();		break;
	}
	return 1;
}

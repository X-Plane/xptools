#ifndef GUI_QTFOCUS_QT_H
#define GUI_QTFOCUS_QT_H

// Keeps Qt's keyboard focus and the chain of GUI_Commanders together. Has Qt headers, so include it only in *.qt.* files.

#include "GUI_Commander.h"

#include <QObject>
#include <QPointer>
#include <QWidget>

// One per panel. The focused commander while Qt's focus is on `panel` or a child of it.
// - `parent` is the window that the panel belongs to.
// - Delete it before `parent`. The panel may go earlier or later.
// - Keys that a child doesn't use go to the window. If the panel itself takes the focus, it must pass them with XQt_PassKeyToWindow.
class GUI_QtFocus : public QObject, public GUI_Commander {
public:
			GUI_QtFocus(GUI_Commander * parent, QWidget * panel);

	int		HandleCommand(int command) override;
	int		CanHandleCommand(int command, string& ioName, int& ioCheck) override;
	int		AcceptTakeFocus(void) override { return 1; }		// the default refuses

protected:

	bool	eventFilter(QObject * object, QEvent * e) override;

private:

	void	FocusMoved(QWidget * now);

	QPointer<QWidget>	mPanel;
	QPointer<QWidget>	mFocus;			// in the panel. Qt's own focus can be on the menu bar meanwhile.
};

#endif

#ifndef XQTPANELKEYS_QT_H
#define XQTPANELKEYS_QT_H

// Keys that a Qt panel doesn't use. Has Qt headers, so include it only in *.qt.* files. Main thread only.

class QKeyEvent;
class QWidget;
struct XWinQtImpl;

// The window of an XWin that a widget is in, also if the widget's panel floats. Null if there is none.
XWinQtImpl *	XQt_WindowAround(QWidget * widget);

// For a key press that a widget in a panel has no use for: gives it to KeyPressed of the XWin around `from`, as if it came from the
// content. That can close the window. Qt's event is then accepted, or the widgets around it would pass the key on again. The keys of
// a focused text field are never passed.
void			XQt_PassKeyToWindow(QWidget * from, QKeyEvent * e);

#endif

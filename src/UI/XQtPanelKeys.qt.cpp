#include "XQtPanelKeys.qt.h"
#include "XQtKeys.qt.h"
#include "XWin.qt.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>

XWinQtImpl *	XQt_WindowAround(QWidget * widget)
{
	for (; widget; widget = widget->parentWidget())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(widget)) return im;
	return nullptr;
}

void	XQt_PassKeyToWindow(QWidget * from, QKeyEvent * e)
{
	e->ignore();
	XWinQtImpl * im = XQt_WindowAround(from);
	if (!im || qobject_cast<QLineEdit *>(QApplication::focusWidget())) return;
	XWinQtKeep keep(im);
	e->accept();
	for (const XKey& k : XQt_MapKey(*e))
		if (im->owner && im->ready && !XWinQtLoop::IsRunning())		// a key can run a command
			im->SendKey(k.ch, k.vk, k.flags);
}

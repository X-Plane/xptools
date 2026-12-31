#ifndef NESTEDLOOP_H
#define NESTEDLOOP_H

#include <QMenu>
#include "XWin.qt.h"

// A menu that its caller waits for, also from inside ClickDown. The index of what was picked, or -1. The XWin may be deleted meanwhile.
inline int	RunMenu(XWinQtImpl * im, const QStringList& items, QPoint where = QPoint(100, 100))
{
	XWinQtKeep keep(im);
	int picked;
	{
		XWinQtLoop running;
		QMenu menu(im);
		for (const QString& s : items) menu.addAction(s);
#if APL
		menu.setAttribute(Qt::WA_NoMouseReplay);		// as natively: a click outside does nothing else
#endif
		im->popup = &menu;
		picked = menu.actions().indexOf(menu.exec(im->content->mapToGlobal(where)));
	}
	im->LoseGrab();										// the menu got the release
	return picked;
}

#endif

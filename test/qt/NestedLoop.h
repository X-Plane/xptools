#ifndef NESTEDLOOP_H
#define NESTEDLOOP_H

#include <QEventLoop>
#include <QMenu>
#include <QTimer>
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

// A loop inside ClickDown or ClickDrag, as that of an alert, that ends with the gesture: with the release, or when that won't come any more.
// Returns at once if that is so already, or if there was no real press.
inline void	RunUntilReleased(XWinQtImpl * im)
{
	XWinQtKeep keep(im);
	auto over = [im] { return !im->InCallback() || im->release_seen || im->fake_up; };
	if (over()) return;
	XWinQtLoop running;
	QEventLoop loop;
	QTimer look;
	QObject::connect(&look, &QTimer::timeout, &loop, [&] { if (over()) loop.exit(); });
	look.start(5);
	loop.exec();
}

#endif

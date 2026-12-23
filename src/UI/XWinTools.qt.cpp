// The parts of XWin that only XGrinder and ObjView use: menus by index, and text without OpenGL. WED's menus are in XQtMenus.qt.h.

#include "XWin.qt.h"

#include <QApplication>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QTextOption>

// An xmenu is a QMenuBar or a QMenu here
static QWidget *	Widget(xmenu menu)				{ return static_cast<QWidget *>(menu); }
static QAction *	Item(xmenu menu, int item)		{ return Widget(menu)->actions().at(item); }

static XWinQtImpl *	WindowOf(QWidget * menu)
{
	while (menu && !dynamic_cast<XWinQtImpl *>(menu))
		menu = menu->parentWidget();
	return static_cast<XWinQtImpl *>(menu);
}

xmenu	XWin::GetMenuBar(void)
{
	return static_cast<QWidget *>(mImpl->menuBar());		// makes one if there is none
}

void	XWin::DrawMenuBar(void)
{
}

xmenu	XWin::CreateMenu(xmenu parent, int item, const char * inTitle)
{
	QMenu * menu = new QMenu(QString::fromUtf8(inTitle), Widget(parent));
	menu->menuAction()->setMenuRole(QAction::NoRole);
	if (item >= 0)	Item(parent, item)->setMenu(menu);
	else			Widget(parent)->addAction(menu->menuAction());
	return static_cast<QWidget *>(menu);
}

int		XWin::AppendMenuItem(xmenu menu, const char * inTitle)
{
	const int index = Widget(menu)->actions().size();
	QAction * a = new QAction(QString::fromUtf8(inTitle), Widget(menu));
	a->setMenuRole(QAction::NoRole);		// or the Mac moves items such as "Options..." to the app menu
	Widget(menu)->addAction(a);
	QObject::connect(a, &QAction::triggered, a, [a, menu, index]
	{
		a->setChecked(a->isCheckable());	// Qt has just changed it, but check marks are up to the XWin
		XWinQtImpl * im = WindowOf(Widget(menu));
		if (!im) return;
		XWinQtKeep keep(im);
		if (im->owner) im->owner->HandleMenuCmd(menu, index);
	});
	return index;
}

int		XWin::AppendSeparator(xmenu menu)
{
	QAction * a = new QAction(Widget(menu));
	a->setSeparator(true);
	Widget(menu)->addAction(a);
	return Widget(menu)->actions().size() - 1;
}

void	XWin::CheckMenuItem(xmenu menu, int item, bool inCheck)
{
	Item(menu, item)->setCheckable(inCheck);
	Item(menu, item)->setChecked(inCheck);
}

void	XWin::EnableMenuItem(xmenu menu, int item, bool inEnable)
{
	Item(menu, item)->setEnabled(inEnable);
}

void	XWin::PaintText(XContext ctx, int w, int h, const char * utf8)
{
	QPainter * painter = static_cast<QPainter *>(ctx);
	const QRect area(0, 0, w, h);
	painter->fillRect(area, QApplication::palette().base());
	painter->setPen(QApplication::palette().color(QPalette::Text));
	QTextOption option;
	option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);		// long paths have no spaces
	painter->drawText(area, QString::fromUtf8(utf8), option);
}

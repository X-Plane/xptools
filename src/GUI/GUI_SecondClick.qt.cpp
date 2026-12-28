#include "GUI_SecondClick.qt.h"

#include <QApplication>
#include <QMouseEvent>
#include <QWidget>
#include <QWindow>
#include <utility>

GUI_SecondClick::GUI_SecondClick(QWidget * opener, QWidget * popup) : QObject(opener), mOpener(opener), mPopup(popup)
{
	opener->installEventFilter(this);
	popup->installEventFilter(this);
}

void	GUI_SecondClick::ClickedAt(quint64 time)
{
	mClicked = time;
	mSince.start();
}

bool	GUI_SecondClick::IsSecond(quint64 time) const
{
	return mSince.isValid() && (time && mClicked ? time - mClicked : quint64(mSince.elapsed())) < quint64(QApplication::doubleClickInterval());
}

bool	GUI_SecondClick::eventFilter(QObject * from, QEvent * e)
{
	const QEvent::Type type = e->type();
	const bool press = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick;
	if (from == mOpener)
	{
		if (press)							ClickedAt(static_cast<QMouseEvent *>(e)->timestamp());
		else if (type == QEvent::KeyPress)	mSince.invalidate();
	}
	else if (from == mPopup)
	{
		if (type != QEvent::Show) return false;
		mSecond = false;
		mPopup->windowHandle()->installEventFilter(this);		// it gets the mouse before any widget in the popup
	}
	else if (press)
	{
		QMouseEvent * m = static_cast<QMouseEvent *>(e);
		mSecond = m->button() == Qt::LeftButton && IsSecond(m->timestamp()) &&
				  mOpener->rect().contains(mOpener->mapFromGlobal(m->globalPosition()).toPoint());
		return mSecond;
	}
	else if (type == QEvent::MouseButtonRelease)
		return std::exchange(mSecond, false);
	return false;
}

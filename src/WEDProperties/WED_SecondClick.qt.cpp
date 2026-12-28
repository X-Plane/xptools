#include "WED_SecondClick.qt.h"

#include <QApplication>
#include <QMouseEvent>
#include <QStyleHints>
#include <QWidget>
#include <QWindow>
#include <utility>

WED_SecondClick::WED_SecondClick(QWidget * opener, QWidget * popup) : QObject(opener), mOpener(opener), mPopup(popup)
{
	opener->installEventFilter(this);
	popup->installEventFilter(this);
}

void	WED_SecondClick::Clicked(const QPointF& at, quint64 time)
{
	mAt = at;
	mClicked = time;
	mSince.start();
}

bool	WED_SecondClick::IsSecond(const QMouseEvent * press) const
{
	const quint64 time = press->timestamp();
	const QPointF by = press->globalPosition() - mAt;
	return mSince.isValid() && (time && mClicked ? time - mClicked : quint64(mSince.elapsed())) < quint64(QApplication::doubleClickInterval()) &&
		   qMax(qAbs(by.x()), qAbs(by.y())) <= QGuiApplication::styleHints()->mouseDoubleClickDistance();
}

bool	WED_SecondClick::eventFilter(QObject * from, QEvent * e)
{
	const QEvent::Type type = e->type();
	const bool press = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick;
	if (from == mOpener)
	{
		if (press)							Clicked(static_cast<QMouseEvent *>(e)->globalPosition(), static_cast<QMouseEvent *>(e)->timestamp());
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
		mSecond = m->button() == Qt::LeftButton && IsSecond(m);
		return mSecond;
	}
	else if (type == QEvent::MouseButtonRelease)
		return std::exchange(mSecond, false);
	return false;
}

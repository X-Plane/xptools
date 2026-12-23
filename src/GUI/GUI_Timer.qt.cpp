#include "GUI_Timer.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <QTimer>

// The timer also runs in nested event loops, such as those of popup menus and drags. It never starts an XWinQtBusy: see XWin.qt.h.

GUI_Timer::GUI_Timer(void) : mTimer(nullptr)
{
}

GUI_Timer::~GUI_Timer(void)
{
	if (!mTimer) return;
	mTimer->disconnect();
	mTimer->stop();
	mTimer->deleteLater();			// we may be inside TimerFired
}

void	GUI_Timer::Start(float seconds)
{
	if (!mTimer)
	{
		mTimer = new QTimer;
		QObject::connect(mTimer, &QTimer::timeout, mTimer, [this] { TimerFired(); });
	}
	mTimer->start((int) (seconds * 1000.0f));		// 0 = as often as possible
}

void	GUI_Timer::Stop(void)
{
	if (mTimer) mTimer->stop();
}

double	GUI_DoubleClickTime(void)
{
	return QGuiApplication::styleHints()->mouseDoubleClickInterval() * 0.001;
}

#ifndef NEEDPOPUPS_H
#define NEEDPOPUPS_H

#include <QtTest>
#include <QApplication>
#include <QWidget>

// On Wayland Qt opens no popup before the program has had real input, and what QTest sends doesn't count. One that the program shows itself makes it crash.
inline bool	CanOpenPopups(void)
{
#if LIN
	const auto * wayland = qApp->nativeInterface<QNativeInterface::QWaylandApplication>();
	if (!wayland || wayland->lastInputSeat()) return true;
	QWidget under_the_mouse;
	under_the_mouse.showMaximized();
	return QTest::qWaitFor([&] { return wayland->lastInputSeat() != nullptr; });
#else
	return true;
#endif
}
#define NEED_POPUPS() QVERIFY2(CanOpenPopups(), "no real input device in this session; popups can't open (see fake_pointer.c)")

#endif

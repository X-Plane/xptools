#ifndef ACTIVEWINDOW_H
#define ACTIVEWINDOW_H

#include <QGuiApplication>
#include <QWindow>
#if LIN
#include <private/qtx11extras_p.h>
#include <cstdlib>
#endif

// Before a synthetic key or click after which WED activates another of its windows. A real one tells Qt the time of the X server, and Qt activates with that. If it
// is older than the last change of the focus, the server ignores it.
inline void	TellTimeOnX11(void)
{
#if LIN
	if (QGuiApplication::platformName() == "xcb") QX11Info::setAppTime(QX11Info::getTimestamp());
#endif
}

// For Qt and, on X11, for the window manager too. That one hears of it later, and if the next change comes before, it can take that back.
inline bool	IsActiveForAll(const QWindow * window)
{
	if (QGuiApplication::focusWindow() != window) return false;
#if LIN
	if (QGuiApplication::platformName() != "xcb") return true;
	xcb_connection_t * x = QX11Info::connection();
	const char name[] = "_NET_ACTIVE_WINDOW";
	xcb_intern_atom_reply_t * atom = xcb_intern_atom_reply(x, xcb_intern_atom(x, 0, sizeof(name) - 1, name), nullptr);
	if (!atom) return false;
	xcb_get_property_reply_t * active = xcb_get_property_reply(x, xcb_get_property(x, 0, QX11Info::appRootWindow(), atom->atom, XCB_ATOM_WINDOW, 0, 1), nullptr);
	const bool is = active && xcb_get_property_value_length(active) == 4 && *static_cast<xcb_window_t *>(xcb_get_property_value(active)) == window->winId();
	free(atom);
	free(active);
	return is;
#else
	return true;
#endif
}

#endif

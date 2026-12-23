// A static Qt finds its run-time plugins only if they are linked in and imported here. Without a platform plugin
// the app does not start; without the Wayland ones Qt silently falls back to X11. cmake/Qt.cmake links them.

#include <QtPlugin>

#if LIN
	Q_IMPORT_PLUGIN(QWaylandIntegrationPlugin)
	Q_IMPORT_PLUGIN(QWaylandXdgShellIntegrationPlugin)
	Q_IMPORT_PLUGIN(QWaylandEglClientBufferPlugin)
	Q_IMPORT_PLUGIN(QWaylandBradientDecorationPlugin)
	Q_IMPORT_PLUGIN(QXcbIntegrationPlugin)
	Q_IMPORT_PLUGIN(QXcbEglIntegrationPlugin)		// never the GLX one: GL goes through EGL on both platforms
	Q_IMPORT_PLUGIN(QComposePlatformInputContextPlugin)
#elif APL
	Q_IMPORT_PLUGIN(QCocoaIntegrationPlugin)
	Q_IMPORT_PLUGIN(QMacStylePlugin)
#elif IBM
	Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)
	Q_IMPORT_PLUGIN(QModernWindowsStylePlugin)
#else
	#error No platform define: LIN, APL or IBM must be 1
#endif

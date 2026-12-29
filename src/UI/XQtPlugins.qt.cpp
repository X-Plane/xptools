// A static Qt finds its run-time plugins only if they are linked in and imported here. Without a platform plugin
// the app does not start; without the Wayland ones Qt silently falls back to X11. cmake/Qt.cmake links them.

#include <QtPlugin>

#if LIN
	#include <QGuiApplication>
	#include <EGL/egl.h>
	#include <EGL/eglext.h>
	#include <cstring>
#endif

#if LIN
	Q_IMPORT_PLUGIN(QWaylandIntegrationPlugin)
	Q_IMPORT_PLUGIN(QWaylandXdgShellIntegrationPlugin)
	Q_IMPORT_PLUGIN(QWaylandEglClientBufferPlugin)
	Q_IMPORT_PLUGIN(QWaylandBradientDecorationPlugin)
	Q_IMPORT_PLUGIN(QXcbIntegrationPlugin)
	Q_IMPORT_PLUGIN(QXcbEglIntegrationPlugin)		// never the GLX one: GL goes through EGL on both platforms
	Q_IMPORT_PLUGIN(QComposePlatformInputContextPlugin)
	Q_IMPORT_PLUGIN(QXdgDesktopPortalThemePlugin)		// the desktop's own file dialogs; XQt_Init chooses it
#elif APL
	Q_IMPORT_PLUGIN(QCocoaIntegrationPlugin)
	Q_IMPORT_PLUGIN(QMacStylePlugin)
#elif IBM
	Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)
	Q_IMPORT_PLUGIN(QModernWindowsStylePlugin)
#else
	#error No platform define: LIN, APL or IBM must be 1
#endif

#if LIN
// Qt 6.12 gives EGL a pointer to its 32-bit window id on X11, but EGL_EXT_platform_x11 wants one to a Window, which has
// 64. Mesa ignores the upper half. NVIDIA's driver refuses the window, Qt says nothing, and all our windows stay black.
// Qt asks eglGetProcAddress for the function, so cmake/Qt.cmake has the linker send those calls here (--wrap).
extern "C" __eglMustCastToProperFunctionPointerType __real_eglGetProcAddress(const char * name);

static EGLSurface EGLAPIENTRY	CreateWindowSurface(EGLDisplay display, EGLConfig config, void * window, const EGLint * attribs)
{
	static auto create = (PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC) __real_eglGetProcAddress("eglCreatePlatformWindowSurfaceEXT");
	unsigned long id = 0;
	memcpy(&id, window, 4);
	return create(display, config, &id, attribs);
}

extern "C" __eglMustCastToProperFunctionPointerType __wrap_eglGetProcAddress(const char * name)
{
	if (strcmp(name, "eglCreatePlatformWindowSurfaceEXT") == 0 && QGuiApplication::platformName() == "xcb")
		return (__eglMustCastToProperFunctionPointerType) CreateWindowSurface;
	return __real_eglGetProcAddress(name);
}
#endif

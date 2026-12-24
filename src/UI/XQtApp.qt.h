#ifndef XQTAPP_QT_H
#define XQTAPP_QT_H

// Application start-up on Qt. No Qt headers in here, so that main() files can include it.
// Main thread only.

class QMimeData;

struct XQtCallbacks {
	std::function<void()>						try_quit;		// Dock quit, logout, session end. Calls XQt_Quit if the app agrees.
	std::function<void(const vector<string>&)>	open_files;		// Mac file-open events; UTF-8 paths
};

// Call once, before any XWin is made. Creates the QApplication and the shared GL context. argc and argv must live as
// long as the app does; Qt takes its own options out of them. If GL fails this still returns: ask XQt_CheckGL.
void	XQt_Init(int& argc, char ** argv);

// Call last in main(), after XQt_Run has returned, when no more GL is used. Deletes what XQt_Init made, and what Qt still has
// of windows whose XWin is gone. If an XWin still exists, its window is deleted too; all you can do with it then is delete it.
void	XQt_Shutdown(void);

// The arguments without the program's name and without Qt's own options, in UTF-8. On Windows those of main() aren't UTF-8.
vector<string>	XQt_Arguments(void);

// Without try_quit, a quit request from the system quits. Without open_files, file-open events are ignored.
void	XQt_SetCallbacks(const XQtCallbacks& cb);

#if LIN
// The icon of all windows; a PNG file in memory. The other systems take it from the program file or the bundle.
void	XQt_SetIcon(const char * begin, const char * end);
#endif

int		XQt_Run(void);					// returns after XQt_Quit
void	XQt_QuitAfterLastWindow(void);	// XQt_Run also returns once Closed() was true for the last visible window. Not for WED.
void	XQt_Quit(void);					// doesn't ask. Safe from a timer callback, and before XQt_Run, which then returns at once.
bool	XQt_IsQuitting(void);			// XQt_Run is about to return. Until then every nested event loop ends at once, so no dialog can be shown.

// Makes the offscreen context current. It is in the share group of all windows, so textures and buffers made in it can
// be used in every window, and it exists when no window does.
//
// GL calls outside of drawing need a current context. Qt leaves none after the last GL widget is deleted: call this
// then. After Qt has shown a frame (QOpenGLWidget::frameSwapped) another context is current; calling this there too is
// a precaution. Does nothing if the context is current already, so call it as often as you like. Also does nothing if
// there is no context.
//
// It is for making and deleting textures, buffers and the like, and for asking GL. To draw, clear or read pixels, bind a
// framebuffer object first: on Linux this context has no framebuffer of its own, and these calls fail with
// GL_INVALID_FRAMEBUFFER_OPERATION.
void	XQt_MakeSharedCurrent(void);

// The clipboard and drags. WED's own types all start with this; only WED knows what is in them.
#define XQT_PRIVATE_MIME "application/x-wed-"
bool	XQt_HasMime(const QMimeData * data, const string& mime);		// false if data is null
string	XQt_GetMime(const QMimeData * data, const string& mime);		// "" if it isn't there. "text/plain" is UTF-8.

// False, with a text for the user, if we didn't get the OpenGL we need: fixed-function drawing, and framebuffer
// objects for Qt's GL widgets. Leaves the shared context current.
bool	XQt_CheckGL(string& outError);

#endif

// Apart from XQtApp.qt.cpp because Qt's GL headers undo part of glew.h, with a warning, when one file includes both.

#if !APL

#include <GL/glew.h>		// Conan's, as that is the GLEW we link

// Needs a current GL context. Returns an error text, or "" if all is well.
string	XQt_InitGlew(void)
{
	GLenum err = glewInit();
	return err == GLEW_OK ? string() : string((const char *) glewGetErrorString(err));
}

#endif

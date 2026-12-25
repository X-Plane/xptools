#ifndef XWINQTTEST_H
#define XWINQTTEST_H

// Each task has its test class in its own test_<name>.cpp, which ends with
//
//		REGISTER_QT_TEST(MyTests)
//		#include "test_<name>.moc"
//
// and is listed in cmake/Qt.cmake. All classes run in one process and share one QApplication, made by XQt_Init, so
// a test must delete its windows and take back its callbacks. Don't rely on the order of the classes.

#include <QObject>

typedef QObject * (* QtTestMaker_f)(void);

inline vector<QtTestMaker_f>&	QtTests(void)
{
	static vector<QtTestMaker_f> tests;
	return tests;
}

struct QtTestRegistrar { QtTestRegistrar(QtTestMaker_f f) { QtTests().push_back(f); } };

#define REGISTER_QT_TEST(CLASS) \
	static QtTestRegistrar s##CLASS##Registrar([]() -> QObject * { return new CLASS; });

// Opens an OpenGL window, quits, deletes the window at the given time, shuts down. Returns the exit code for the process: what
// matters is that it gets there, and that the exit itself doesn't crash. Run as XWinQtTest --exit-test <when>
int		XWinExitTest(const string& when);		// in test_xwin.cpp
int		XWinGLExitTest(const string& when);		// in test_xwingl.cpp: --gl-exit-test <when>

// One test of test_xwingl.cpp, in a process that ends after 20 seconds even if it hangs: --gl-test <function>[:<row>]
int		XWinGLTest(const string& what);

// Prints the colours and the style that Qt took from the desktop: --print-look
int		PrintLook(void);						// in test_app.cpp

// The other program in tests with two: XWinQtTest --services-child <mode>
int		ServicesChild(const string& mode);		// in test_services.cpp

#endif

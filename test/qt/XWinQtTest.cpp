// Tests of the Qt platform layer (src/UI/*.qt.*) without the rest of WED. Runs all test classes; the exit code is 0
// only if every test passed.

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include <QtTest>

FILE * gLogFile = stdout;		// for LOG_MSG

int main(int argc, char ** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);		// else what LOG_MSG wrote last is lost when a test that hangs is killed
	qputenv("QT_FORCE_STDERR_LOGGING", "1");	// else a Windows run without a console, as from ctest, shows no results
	XQt_Init(argc, argv);
	if (argc == 2 && !strcmp(argv[1], "--print-look")) return PrintLook();
	if (argc == 3 && !strcmp(argv[1], "--exit-test")) return XWinExitTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--gl-exit-test")) return XWinGLExitTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--gl-test")) return XWinGLTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--services-child")) return ServicesChild(argv[2]);

	int failed = 0;
	for (QtTestMaker_f make : QtTests())
	{
		std::unique_ptr<QObject> test(make());
		if (QTest::qExec(test.get(), argc, argv) != 0)
			++failed;
	}
	printf("%d test classes, %d failed\n", (int) QtTests().size(), failed);

	XQt_Shutdown();
	return failed || QtTests().empty() ? 1 : 0;
}

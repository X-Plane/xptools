// Tests of the Qt platform layer (src/UI/*.qt.*) without the rest of WED. Runs all test classes; the exit code is 0
// only if every test passed.

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include <QtTest>
#include <QApplication>
#include <QProcess>
#include <QTimer>
#include <QWidget>
#if !IBM
#include <execinfo.h>
#include <unistd.h>
#endif

FILE * gLogFile = stdout;		// for LOG_MSG

static bool	sAllTests = false;		// no choice on the command line
static int	sHangs = 0;				// so far, in the processes before this one

static void	PrintWaiting(void)
{
	auto print = [](const char * what, const QWidget * w)
	{
		if (w) fprintf(stderr, "HANG: %s: %s \"%s\"\n", what, w->metaObject()->className(), qPrintable(w->windowTitle()));
		else   fprintf(stderr, "HANG: %s: none\n", what);
	};
	print("active window", QApplication::activeWindow());
	print("modal window", QApplication::activeModalWidget());
	print("popup", QApplication::activePopupWidget());
	print("focus", QApplication::focusWidget());
#if !IBM
	void * frames[100];
	const int count = backtrace(frames, 100);
	char ** names = backtrace_symbols(frames, count);
	for (int n = 0; names && n < count; ++n) fprintf(stderr, "HANG: %s\n", names[n]);
	free(names);
#endif
}

void	WatchForHangs(QTimer& watchdog, QObject * test)
{
	QObject::connect(&watchdog, &QTimer::timeout, test, [test, &watchdog]
	{
		const char * name = test->metaObject()->className(), * function = QTest::currentTestFunction();
		fprintf(stderr, "FAIL!  : %s::%s(%s) takes longer than %d s\n", name, function, QTest::currentDataTag() ? QTest::currentDataTag() : "", watchdog.interval() / 1000);
		PrintWaiting();
		const bool go_on = sAllTests && ++sHangs < 4;
		fprintf(stderr, "HANG: not run: the rest of %s::%s and its other rows%s\n", name, function, go_on ? "" : ", and all tests after it");
		fflush(nullptr);
		if (go_on)
		{
			const QByteArray program = QCoreApplication::applicationFilePath().toLocal8Bit(), hangs = QByteArray::number(sHangs);
#if IBM
			for (QWidget * w : QApplication::topLevelWidgets()) w->hide();		// a popup would take the mouse from the other process
			QProcess::execute(QString::fromLocal8Bit(program), { "--after", name, function, hangs });
#else
			// In place of this process, so its windows, its popups and the time limit of QTest for this function are gone
			execl(program.constData(), program.constData(), "--after", name, function, hangs.constData(), nullptr);
			perror("HANG: can't start again");
#endif
		}
		_Exit(1);
	});
}

// The tests behind function, as arguments for QTest
static QStringList	TestsAfter(const QMetaObject& test, const QByteArray& function)
{
	QStringList names;
	bool behind = false;
	for (int n = test.methodOffset(); n < test.methodCount(); ++n)
	{
		const QMetaMethod m = test.method(n);
		const QByteArray name = m.name();
		if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private || m.parameterCount() || name.endsWith("_data") ||
			name == "initTestCase" || name == "cleanupTestCase" || name == "init" || name == "cleanup") continue;
		if (behind) names << QString::fromLatin1(name);
		behind |= name == function;
	}
	return names;
}

int main(int argc, char ** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);		// else what LOG_MSG wrote last is lost when a test that hangs is killed
	qputenv("QT_FORCE_STDERR_LOGGING", "1");	// else a Windows run without a console, as from ctest, shows no results
#if LIN
	if (argc == 3 && !strcmp(argv[1], "--fake-portal")) return RunFakePortal(argc, argv);
#endif
	XQt_Init(argc, argv);
#if LIN
	if (argc == 3 && !strcmp(argv[1], "--portal-client")) return PortalClient(argv[2]);
#endif
	if (argc == 2 && !strcmp(argv[1], "--print-look")) return PrintLook();
	if (argc == 3 && !strcmp(argv[1], "--exit-test")) return XWinExitTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--gl-exit-test")) return XWinGLExitTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--gl-test")) return XWinGLTest(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--services-child")) return ServicesChild(argv[2]);

	const bool after = argc == 5 && !strcmp(argv[1], "--after");		// from WatchForHangs
	sAllTests = argc == 1 || after;
	if (after) sHangs = atoi(argv[4]);
	bool skip = after;
	int failed = 0;
	for (QtTestMaker_f make : QtTests())
	{
		std::unique_ptr<QObject> test(make());
		QStringList args = QCoreApplication::arguments();
		if (after) args = args.mid(0, 1);
		if (skip)
		{
			if (strcmp(test->metaObject()->className(), argv[2])) continue;
			skip = false;
			const QStringList rest = TestsAfter(*test->metaObject(), argv[3]);
			if (rest.isEmpty()) continue;
			args += rest;
		}
		if (QTest::qExec(test.get(), args) != 0)
			++failed;
	}
	if (sHangs)	printf("%d tests hang, see above. The classes after the last one of them: %d failed\n", sHangs, failed);
	else		printf("%d test classes, %d failed\n", (int) QtTests().size(), failed);

	XQt_Shutdown();
	return failed || sHangs || QtTests().empty() ? 1 : 0;
}

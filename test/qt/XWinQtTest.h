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

#endif

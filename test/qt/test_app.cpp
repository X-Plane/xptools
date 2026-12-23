// Application start-up, quitting and the shared GL context (src/UI/XQtApp.qt.cpp)

#if !APL
	#include <GL/glew.h>		// before any other GL header
#endif
#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include <QtTest>
#include <QApplication>
#include <QFileOpenEvent>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QWidget>
#include <locale.h>

class AppTests : public QObject {
	Q_OBJECT

private Q_SLOTS:

	void cleanup() { XQt_SetCallbacks(XQtCallbacks()); }

	void sharedContextBeforeAnyWindow()
	{
		QVERIFY(QApplication::topLevelWidgets().isEmpty());
		XQt_MakeSharedCurrent();
		QVERIFY(glGetString(GL_EXTENSIONS) != nullptr);
		glBegin(GL_TRIANGLES); glEnd();
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
		string err; QVERIFY2(XQt_CheckGL(err), err.c_str());
	}

	void sharedContextFormat()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * ctx = QOpenGLContext::currentContext();
		QVERIFY(ctx != nullptr);
		QVERIFY(!ctx->isOpenGLES());
		QVERIFY(QOpenGLContext::areSharing(ctx, QOpenGLContext::globalShareContext()));		// as all QOpenGLWidgets do
		QSurfaceFormat want = QSurfaceFormat::defaultFormat();
		QCOMPARE(want.renderableType(), QSurfaceFormat::OpenGL);
		QCOMPARE(want.depthBufferSize(), 24);
		QCOMPARE(want.stencilBufferSize(), 8);
		GLint align = 0;
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);		// WED uploads tightly packed RGB images
		QCOMPARE(align, 1);
	}

	void makeSharedCurrentAfterDoneCurrent()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * shared = QOpenGLContext::currentContext();
		QVERIFY(shared != nullptr);
		shared->doneCurrent();
		QVERIFY(QOpenGLContext::currentContext() == nullptr);

		XQt_MakeSharedCurrent();
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QVERIFY(glGetString(GL_VERSION) != nullptr);
		XQt_MakeSharedCurrent();		// again, now that it is current
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	}

	void makeSharedCurrentAfterAnotherContext()
	{
		XQt_MakeSharedCurrent();
		QOpenGLContext * shared = QOpenGLContext::currentContext();
		QOffscreenSurface surface;
		surface.create();
		QOpenGLContext other;
		other.setShareContext(QOpenGLContext::globalShareContext());
		QVERIFY(other.create());
		QVERIFY(other.makeCurrent(&surface));

		GLuint tex = 0;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glFlush();
		XQt_MakeSharedCurrent();
		QCOMPARE(QOpenGLContext::currentContext(), shared);
		QVERIFY(glIsTexture(tex));
		glDeleteTextures(1, &tex);
	}

	void numericLocaleIsC()
	{
		QCOMPARE(atof("1.5"), 1.5);
		QCOMPARE(string(setlocale(LC_ALL, nullptr)), string("C"));
	}

	void quitBeforeRunIsNotLost()
	{
		QTimer watchdog;
		connect(&watchdog, &QTimer::timeout, [] { QCoreApplication::exit(99); });
		watchdog.start(5000);
		XQt_Quit();
		QCOMPARE(XQt_Run(), 0);		// must return at once
		watchdog.stop();

		// The early quit must not leave Qt in a state where nested loops end at once, or hit the next XQt_Run.
		QEventLoop loop;
		QTimer::singleShot(0, &loop, [&] { loop.exit(7); });
		QCOMPARE(loop.exec(), 7);
		bool ran = false;
		QTimer::singleShot(0, [&] { ran = true; XQt_Quit(); });
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(ran);
	}

	void quitFromTimerInNestedLoop()
	{
		bool nested_ended = false;
		QTimer::singleShot(0, [&]
		{
			QEventLoop loop;
			QTimer::singleShot(0, [] { XQt_Quit(); });
			loop.exec();
			nested_ended = true;
		});
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(nested_ended);
	}

	void quitEventAsksFirst()
	{
		int asked = 0;
		bool still_running = false;
		XQtCallbacks cb;
		cb.try_quit = [&] { ++asked; };		// the app refuses
		XQt_SetCallbacks(cb);
		QWidget w;							// Qt's own handling would close it
		w.show();
		QTimer::singleShot(0, [] { QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit)); });
		QTimer::singleShot(200, [&] { still_running = asked == 1 && w.isVisible(); XQt_Quit(); });
		QCOMPARE(XQt_Run(), 0);
		QVERIFY(still_running);
		QCOMPARE(asked, 1);
	}

	void quitEventReply()		// what the Mac's Dock gets to see
	{
		XQtCallbacks cb;
		cb.try_quit = [] { };
		XQt_SetCallbacks(cb);
		QEvent refused(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &refused);
		QVERIFY(!refused.isAccepted());

		cb.try_quit = [] { XQt_Quit(); };
		XQt_SetCallbacks(cb);
		QEvent agreed(QEvent::Quit);
		QCoreApplication::sendEvent(qApp, &agreed);
		QVERIFY(agreed.isAccepted());
		QCOMPARE(XQt_Run(), 0);
	}

	void quitEventWithoutCallbackQuits()
	{
		QTimer::singleShot(0, [] { QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit)); });
		QCOMPARE(XQt_Run(), 0);
	}

#if IBM
	void sessionEndAsksFirst()		// logging out of Windows
	{
		int asked = 0;
		bool agree = false;
		XQtCallbacks cb;
		cb.try_quit = [&] { ++asked; if (agree) XQt_Quit(); };
		XQt_SetCallbacks(cb);
		QWidget w;							// Qt must not close it on its own
		w.show();
		HWND wnd = (HWND) w.winId();
		QCOMPARE(SendMessageW(wnd, WM_QUERYENDSESSION, 0, 0), LRESULT(FALSE));
		QCOMPARE(asked, 1);
		QVERIFY(w.isVisible());
		SendMessageW(wnd, WM_ENDSESSION, FALSE, 0);		// Windows tells that the logout is off

		agree = true;
		QCOMPARE(SendMessageW(wnd, WM_QUERYENDSESSION, 0, 0), LRESULT(TRUE));
		QCOMPARE(asked, 2);
		QVERIFY(w.isVisible());
		QCOMPARE(XQt_Run(), 0);
	}
#endif

	void fileOpenEvent()
	{
		vector<string> got;
		QFileOpenEvent e(QString::fromUtf8("/tmp/\xC3\xBC \xE6\xBC\xA2.xml"));
		QCoreApplication::sendEvent(qApp, &e);			// no callback: ignored
		XQtCallbacks cb;
		cb.open_files = [&](const vector<string>& files) { got.insert(got.end(), files.begin(), files.end()); };
		XQt_SetCallbacks(cb);
		QCoreApplication::sendEvent(qApp, &e);
		QCOMPARE(got.size(), size_t(1));
		QCOMPARE(got[0], string("/tmp/\xC3\xBC \xE6\xBC\xA2.xml"));
	}

	void lastWindowDoesNotQuit() { QVERIFY(!QApplication::quitOnLastWindowClosed()); }
};

REGISTER_QT_TEST(AppTests)
#include "test_app.moc"

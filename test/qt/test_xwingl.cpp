// OpenGL windows (src/UI/XWinGL.qt.cpp)

#include "XWinQtTest.h"
#include "XQtApp.qt.h"
#include "XQtKeys.qt.h"
#include "XWin.qt.h"
#include "XWinQtCanvas.qt.h"
#include "XMenuModel.h"
#include "GUI_Defs.h"
#include "GUI_PixelScale.h"
#include "PlatformUtils.h"
#include <QtTest>
#include <QApplication>
#include <QDialog>
#include <QDockWidget>
#include <QLabel>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#include <QPointer>
#include <QProcess>
#include <QToolBar>
#include <QWindow>
#include <stdlib.h>
#if APL
#include <CoreFoundation/CoreFoundation.h>
#include <execinfo.h>
#include <objc/message.h>
#include <unistd.h>
#endif
#include "XWinGL.h"			// after Qt's OpenGL headers

static const int kStyle = xwin_style_resizable | xwin_style_visible;

static QOpenGLFunctions *	GL(void) { return QOpenGLContext::currentContext()->functions(); }

static int	GetInt(GLenum what)
{
	GLint v = -1;
	glGetIntegerv(what, &v);
	return v;
}

static bool	SharedIsCurrent(void)
{
	QOpenGLContext * now = QOpenGLContext::currentContext();
	if (!now || now->surface()->surfaceClass() != QSurface::Offscreen) return false;
	XQt_MakeSharedCurrent();
	return QOpenGLContext::currentContext() == now;
}

// What the framebuffer that is bound now really has
struct Framebuffer {
	int		id = 0, width = 0, height = 0, depth = 0, stencil = 0, samples = 0;
	void	Read(void)
	{
		id = GetInt(GL_FRAMEBUFFER_BINDING);
		samples = GetInt(GL_SAMPLES);
		depth = GetInt(GL_DEPTH_BITS);
		stencil = GetInt(GL_STENCIL_BITS);
		GLint type = 0, name = 0, old = GetInt(GL_TEXTURE_BINDING_2D);
		GL()->glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
		GL()->glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
		if (type != GL_TEXTURE) return;			// multisampled
		glBindTexture(GL_TEXTURE_2D, name);
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
		glBindTexture(GL_TEXTURE_2D, old);
	}
};

class GLWin : public XWinGL {
public:
	GLWin(int style = kStyle, int w = 400, int h = 300) : XWinGL(1, "GLWin", style, 50, 50, w, h, nullptr) { }
	GLWin(XWinGL * share) : XWinGL(1, share) { }

	int						draws = 0;
	int						ups = 0;
	vector<QSize>			reshaped;
	Framebuffer				fbo;			// of the last frame
	GLenum					error = GL_NO_ERROR;
	std::function<void()>	on_draw;

	void	GLReshaped(int w, int h) override			{ reshaped.push_back(QSize(w, h)); }
	void	GLDraw(void) override
	{
		++draws;
		fbo.Read();
		glClearColor(0, 0, 1, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		if (auto f = on_draw) f();
		if (GLenum e = glGetError()) error = e;
	}
	void	Timer(void) override						{ }
	bool	Closed(void) override						{ return false; }
	void	ClickDown(int, int, int) override			{ }
	void	ClickUp(int, int, int) override				{ ++ups; }
	void	ClickDrag(int, int, int) override			{ }
	void	ClickMove(int, int) override				{ }
	void	MouseWheel(int, int, int, int) override		{ }
	void	DragEnter(int, int) override				{ }
	void	DragOver(int, int) override					{ }
	void	DragLeave(void) override					{ }
	void	ReceiveFiles(const vector<string>&, int, int) override		{ }
	int		KeyPressed(uint32_t, long, long, long) override				{ return 0; }

	QOpenGLWidget *	Widget(void)	{ return static_cast<QOpenGLWidget *>(mImpl->content); }

	// On the screen, and the start-up frames are done. A busy system may take long to show a window; that is no fault of ours.
	bool	Open(void)		{ return QTest::qWaitForWindowExposed(mImpl->windowHandle(), 20000) && QTest::qWaitFor([this] { return draws > 0; }) && Quiet(); }
	bool	Quiet(void)
	{
		for (int n = 0; n < 50; ++n)
		{
			int before = draws;
			QTest::qWait(60);
			if (draws == before) return true;
		}
		return false;
	}
	bool	Redraw(void)
	{
		int before = draws;
		ForceRefresh();
		return QTest::qWaitFor([&] { return draws > before; });
	}
};

int		XWinGLExitTest(const string& when)
{
	static std::unique_ptr<GLWin> w;		// "never": deleted by the C++ runtime after main()
	w.reset(new GLWin);
	QPointer<QWidget> widget(w->mImpl->content);
	QTimer::singleShot(300, qApp, [&]
	{
		if (when == "before quit") w.reset();
		XQt_Quit();
	});
	XQt_Run();
	if (when == "after XQt_Run") w.reset();
	XQt_Shutdown();
	if (when == "after XQt_Shutdown") w.reset();
	return widget ? 3 : 0;
}

static bool	sOwnProcess = false;		// started with --gl-test

#if APL
extern decltype(&CFUserNotificationDisplayAlert)	gDisplayAlert;		// PlatformUtils.qt.cpp

static int		sAlerts = 0;
static SInt32	sAlertError = 0;

// The real one, but it goes away by itself. The system also gets the time limit, so that holds even if this process ends first.
static SInt32	DisplayAlertFor1s(CFTimeInterval timeout, CFOptionFlags flags, CFURLRef icon, CFURLRef sound, CFURLRef localization,
					CFStringRef header, CFStringRef message, CFStringRef button, CFStringRef button2, CFStringRef button3, CFOptionFlags * response)
{
	++sAlerts;
	return sAlertError = CFUserNotificationDisplayAlert(1, flags, icon, sound, localization, header, message, button, button2, button3, response);
}

// Did AppKit ask for this frame, and not Qt?
static bool	InDisplayPass(void)
{
	void * frames[200] = { };
	const int count = backtrace(frames, 200);
	char ** names = backtrace_symbols(frames, count);
	bool found = false;
	for (int n = 0; n < count; ++n) found |= strstr(names[n], "[QNSView(Drawing) displayLayer:]") != nullptr;
	if (found) for (int n = 0; n < count; ++n) printf("%s\n", names[n]);
	free(names);
	return found;
}

// Has AppKit draw w in its next display pass. Only then is there something to draw, so that Qt doesn't do it first.
class SystemFrame : public QObject {
public:
	SystemFrame(GLWin& w) : mWin(w) { w.mImpl->windowHandle()->installEventFilter(this); }

	void	Ask(void)
	{
		((void (*)(id, SEL, BOOL)) objc_msgSend)((id) mWin.mImpl->windowHandle()->winId(), sel_registerName("setNeedsDisplay:"), YES);
	}

protected:
	bool	eventFilter(QObject *, QEvent * e) override
	{
		if (e->type() == QEvent::Expose) mWin.Widget()->update();
		return false;
	}

private:
	GLWin&	mWin;
};
#endif

static QColor	PixelAt(QPoint p)
{
	unsigned char c[4] = { };
	glReadPixels(p.x(), p.y(), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c);
	return QColor(c[0], c[1], c[2], c[3]);
}

class XWinGLTests : public QObject {
	Q_OBJECT

	QTimer	mWatchdog;

	static void Loop(int ms)
	{
		XWinQtBusy busy;
		QEventLoop loop;
		QTimer::singleShot(ms, &loop, [&] { loop.quit(); });
		loop.exec();
	}

	static void Expose(XWinQtImpl * im)
	{
		QExposeEvent e(im->rect());
		QCoreApplication::sendEvent(im->windowHandle(), &e);
	}

	// Runs what in GLDraw of w, on the Mac also in a frame that AppKit asks for. The drawing must be able to go on after it.
	static void CheckInDraw(GLWin& w, const std::function<void()>& what, bool by_system = false)
	{
		QVERIFY(w.Open());
		bool done = false, same = false;
		int before = 0, after = 0, status = 0;
		QColor pixel;
		w.on_draw = [&]
		{
			if (done || before) return;				// a frame inside this one
#if APL
			if (by_system && !InDisplayPass()) return;
#endif
			QOpenGLContext * c = QOpenGLContext::currentContext();
			before = GetInt(GL_FRAMEBUFFER_BINDING);
			what();
			same = QOpenGLContext::currentContext() == c;
			after = GetInt(GL_FRAMEBUFFER_BINDING);
			status = GL()->glCheckFramebufferStatus(GL_FRAMEBUFFER);
			glClearColor(1, 0, 0, 1);
			glClear(GL_COLOR_BUFFER_BIT);
			unsigned char p[4] = { };
			glReadPixels(5, 5, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
			pixel = QColor(p[0], p[1], p[2]);
			done = true;
		};
#if APL
		if (by_system)
		{
			SystemFrame frame(w);
			QVERIFY2(QTest::qWaitFor([&] { if (!done) frame.Ask(); return done; }, 10000), "AppKit asked for no frame");
		}
#endif
		if (!by_system) w.ForceRefresh();
		QTRY_VERIFY(done);
		QTest::qWait(60);
		w.on_draw = nullptr;
		QVERIFY(same);
		QCOMPARE(after, before);
		QCOMPARE(status, GL_FRAMEBUFFER_COMPLETE);
		QCOMPARE(pixel, QColor(255, 0, 0));
		QCOMPARE(w.error, GLenum(GL_NO_ERROR));
		XQt_MakeSharedCurrent();
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	}

private Q_SLOTS:

	void initTestCase()
	{
#if APL
		gDisplayAlert = DisplayAlertFor1s;
#endif
		WatchForHangs(mWatchdog, this);
	}
	void init()		{ mWatchdog.start(HANG_TIME); }
	void cleanup()
	{
		mWatchdog.stop();
		GUI_SetPixelScale(1);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		const bool all_gone = QTest::qWaitFor([]
		{
			for (QWidget * w : QApplication::topLevelWidgets())
				if (dynamic_cast<XWinQtImpl *>(w)) return false;
			return true;
		});
		XWinQtImpl::DeleteAll();				// else the tests after this one fail too
		QVERIFY(all_gone);
		XQt_MakeSharedCurrent();
		QCOMPARE(glGetError(), GLenum(GL_NO_ERROR));
	}

	//-------------------------------------------------------------------------------------------------- contexts

	void glInConstructor()
	{
		struct Win : public GLWin {
			Win(int style) : GLWin(style)
			{
				if (QOpenGLContext * c = QOpenGLContext::currentContext()) c->doneCurrent();
				SetGLContext();
				glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
				ctor_error = glGetError();
			}
			GLint	max_size = 0;
			GLenum	ctor_error = GL_NO_ERROR;
		};
		for (int style : { kStyle, int(xwin_style_resizable) })		// a hidden window has no context of its own yet
		{
			Win w(style);
			QVERIFY(w.max_size >= 1024);
			QCOMPARE(w.ctor_error, GLenum(GL_NO_ERROR));
			QCOMPARE(w.draws, 0);
			QCOMPARE(w.reshaped.size(), size_t(0));
		}
	}

	void defaultConstructor()
	{
		GLWin w(nullptr);
		QVERIFY(w.GetVisible());
		QVERIFY(w.Open());
	}

	void maximisedFillsScreen()							// like a new document window: hidden at first
	{
		GLWin w(xwin_style_resizable | xwin_style_fullscreen);
		XMenuModel menu;
		menu.title = "File";
		w.SetMenuBarModel({ &menu }, true);
		w.SetVisible(true);
		QVERIFY(w.Open());
		QTRY_VERIFY(w.mImpl->isActiveWindow());
		QTest::qWait(300);
		QVERIFY(w.mImpl->isMaximized());
		const QSize now = w.mImpl->QWidget::size(), screen = w.mImpl->screen()->availableGeometry().size();
		QVERIFY2(now.width() >= screen.width() - 2 && now.height() > screen.height() * 3 / 4, qPrintable(QString("%1 x %2").arg(now.width()).arg(now.height())));
		QCOMPARE(w.reshaped.back(), w.Widget()->size());
	}

	// KWin 5.24 (Ubuntu 22.04) believes the first frame, not what the window says about its size, and tells the window so once it is active
	void maximisedWindowTakesSize_data()
	{
		QTest::addColumn<bool>("painted");
		QTest::newRow("while it opens") << false;
		QTest::newRow("later") << true;
	}
	void maximisedWindowTakesSize()
	{
		QFETCH(bool, painted);
		GLWin w(kStyle | xwin_style_fullscreen);
		QVERIFY(w.mImpl->isMaximized());
		if (painted) QVERIFY(w.Open());
		w.Resize(500, 350);
		QVERIFY(w.Open());
		QTRY_VERIFY(w.mImpl->isActiveWindow());
		QTest::qWait(300);
		QCOMPARE(w.mImpl->QWidget::size(), QSize(500, 350));
		QCOMPARE(w.Widget()->size(), QSize(500, 350));
		QVERIFY(!w.mImpl->isMaximized());
		QVERIFY(w.Redraw());
		QCOMPARE(w.reshaped.back(), QSize(500, 350));
		QCOMPARE(w.error, GLenum(GL_NO_ERROR));
	}

	void setGLContextOfOpenWindow()
	{
		GLWin w;
		QVERIFY(w.Open());
		int drawn_into = w.fbo.id;
		QVERIFY(drawn_into != 0);
		XQt_MakeSharedCurrent();
		QOpenGLContext * shared = QOpenGLContext::currentContext();
		w.SetGLContext();
		QVERIFY(QOpenGLContext::currentContext() != shared);
		QVERIFY(QOpenGLContext::areSharing(QOpenGLContext::currentContext(), shared));
		QCOMPARE(GetInt(GL_FRAMEBUFFER_BINDING), drawn_into);
		QCOMPARE(GetInt(GL_UNPACK_ALIGNMENT), 1);
		QCOMPARE(GetInt(GL_PACK_ALIGNMENT), 1);
	}

	void sharedContextAfterFrameAndDelete()
	{
		std::unique_ptr<GLWin> w(new GLWin);
		QVERIFY(w->Open());
		QVERIFY(w->Redraw());
		QTest::qWait(50);
		QVERIFY(SharedIsCurrent());

		w->SetGLContext();
		w.reset();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QVERIFY(SharedIsCurrent());
	}

	void texturesShared()
	{
		struct TexWin : public GLWin {
			TexWin()
			{
				SetGLContext();
				glGenTextures(1, &tex);
				glBindTexture(GL_TEXTURE_2D, tex);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
				const unsigned char orange[4] = { 255, 128, 0, 255 };
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, orange);
			}
			GLuint tex = 0;
		};
		std::unique_ptr<TexWin> a(new TexWin);
		GLuint tex = a->tex;
		QVERIFY(tex != 0);
		GLWin b;
		unsigned char got[4] = { 0 };
		b.on_draw = [&]
		{
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, tex);
			glDisable(GL_BLEND);
			glColor3f(1, 1, 1);
			glBegin(GL_TRIANGLE_STRIP);
			glTexCoord2f(0, 0); glVertex2f(-1, -1);
			glTexCoord2f(1, 0); glVertex2f( 1, -1);
			glTexCoord2f(0, 1); glVertex2f(-1,  1);
			glTexCoord2f(1, 1); glVertex2f( 1,  1);
			glEnd();
			glDisable(GL_TEXTURE_2D);
			glReadBuffer(GL_COLOR_ATTACHMENT0);		// as GUI_Window's screen capture
			glReadPixels(20, 20, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, got);
		};
		QVERIFY(a->Open());
		QVERIFY(b.Open());
		QCOMPARE(QColor(got[0], got[1], got[2]), QColor(255, 128, 0));

		a.reset();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		memset(got, 0, sizeof(got));
		QVERIFY(b.Redraw());
		QCOMPARE(QColor(got[0], got[1], got[2]), QColor(255, 128, 0));
		QCOMPARE(b.error, GLenum(GL_NO_ERROR));
		b.SetGLContext();
		glDeleteTextures(1, &tex);
	}

	//-------------------------------------------------------------------------------------------------- drawing

	void clearsBeforeReady()
	{
		GLWin w;
		QImage image = w.Widget()->grabFramebuffer();
		QCOMPARE(w.draws, 0);
		QVERIFY(!image.isNull());
		QCOMPARE(image.pixelColor(5, 5).rgb(), w.Widget()->palette().color(QPalette::Window).rgb());
		QVERIFY(w.Open());
	}

	void forceRefreshIsAsync()
	{
		GLWin w;
		QVERIFY(w.Open());
		w.draws = 0;
		w.ForceRefresh();
		w.ForceRefresh();
		w.Update(nullptr);
		QCOMPARE(w.draws, 0);
		QTRY_COMPARE(w.draws, 1);
		QTest::qWait(100);
		QCOMPARE(w.draws, 1);
		w.SwapBuffer();
		QCOMPARE(w.draws, 1);
	}

	void updateNowDraws()
	{
		GLWin w;
		w.UpdateNow();						// a new window, as the start window does it
		QVERIFY(w.draws > 0 || !w.mImpl->windowHandle()->isExposed());
		QVERIFY(w.Open());
		w.draws = 0;
		w.UpdateNow();
		// On Wayland Qt takes a window for hidden while the compositor is slow; then the frame comes later.
		if (w.draws == 0 && !w.mImpl->windowHandle()->isExposed())
			QTRY_VERIFY_WITH_TIMEOUT(w.draws > 0, 15000);
		else
			QCOMPARE(w.draws, 1);
	}

	void windowIsOpaque()				// else Wayland compositors show what is behind it
	{
		GLWin w;
		QVERIFY(w.Open());
		w.on_draw = [&]
		{
			glClearColor(0.2f, 0.4f, 0.6f, 0);
			glClear(GL_COLOR_BUFFER_BIT);
			glColorMask(GL_TRUE, GL_FALSE, GL_TRUE, GL_FALSE);
			glEnable(GL_SCISSOR_TEST);
			glScissor(10, 10, 20, 20);
			glClearColor(0.5f, 0.25f, 0.75f, 0);
		};
		// Not a real frame: Qt doesn't promise to keep the state between frames, and on Windows it doesn't.
		struct Access : QOpenGLWidget { static void Paint(QOpenGLWidget * w) { (w->*&Access::paintGL)(); } };
		w.SetGLContext();
		Access::Paint(w.Widget());
		w.on_draw = nullptr;
		GLboolean mask[4] = { };
		float color[4] = { };
		glGetBooleanv(GL_COLOR_WRITEMASK, mask);
		glGetFloatv(GL_COLOR_CLEAR_VALUE, color);
		bool scissor = glIsEnabled(GL_SCISSOR_TEST);
		glDisable(GL_SCISSOR_TEST);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

		QVERIFY(mask[0] && !mask[1] && mask[2] && !mask[3]);
		QVERIFY(scissor);
		QCOMPARE(QColor::fromRgbF(color[0], color[1], color[2]), QColor::fromRgbF(0.5f, 0.25f, 0.75f));
		for (QPoint p : { QPoint(5, 5), QPoint(20, 20), QPoint(300, 200) })
			QCOMPARE(PixelAt(p), QColor(51, 102, 153, 255));

		w.on_draw = []						// a real frame that leaves another context current
		{
			glClearColor(0.2f, 0.4f, 0.6f, 0);
			glClear(GL_COLOR_BUFFER_BIT);
			XQt_MakeSharedCurrent();
		};
		QVERIFY(w.Redraw());
		w.SetGLContext();
		QCOMPARE(PixelAt(QPoint(300, 200)), QColor(51, 102, 153, 255));
	}

	// The picture that the MCP server takes: rows from the bottom up, in window points on every screen
	void grabWithPanel()
	{
		GLWin w;
		w.on_draw = []
		{
			glEnable(GL_SCISSOR_TEST);
			glScissor(0, 0, 10000, 20);						// a green edge at the bottom
			glClearColor(0, 1, 0, 1);
			glClear(GL_COLOR_BUFFER_BIT);
			glDisable(GL_SCISSOR_TEST);
		};
		QLabel * red = new QLabel;
		red->setStyleSheet("background: #ff0000");
		w.AddPanel("red", "Red", xwin_panel_left, 100, red);
		QVERIFY(w.Open());

		int width, height, at[4];
		vector<unsigned char> rgba;
		w.GrabWindow(width, height, rgba);
		QVERIFY(SharedIsCurrent());
		QCOMPARE(w.error, GLenum(GL_NO_ERROR));
		QCOMPARE(QSize(width, height), w.mImpl->QWidget::size());
		QCOMPARE(rgba.size(), size_t(width * height * 4));
		int window[2];
		w.GetContentRect(at, window[0], window[1]);
		QCOMPARE(window[0], width);
		QCOMPARE(window[1], height);
		QCOMPARE(QRect(QPoint(at[0], at[1]), QPoint(at[2] - 1, at[3] - 1)), QRect(w.mImpl->content->mapTo(w.mImpl, QPoint(0, 0)), w.mImpl->content->size()));
		QVERIFY(at[0] > 100);
		auto colour = [&](int x, int y)
		{
			const unsigned char * p = &rgba[((height - 1 - y) * width + x) * 4];
			return QColor(p[0], p[1], p[2]).name();
		};
		QCOMPARE(colour(at[0] + 2, at[1] + 2), QString("#0000ff"));
		QCOMPARE(colour(at[2] - 3, at[3] - 3), QString("#00ff00"));
		const QPoint in_red = red->mapTo(w.mImpl, red->rect().center());
		QCOMPARE(colour(in_red.x(), in_red.y()), QString("#ff0000"));
	}

	void grabWithTools_data()
	{
		QTest::addColumn<int>("style");
		QTest::newRow("visible") << kStyle;
		QTest::newRow("hidden") << (int) xwin_style_resizable;		// as a document adds them
	}
	void grabWithTools()									// Widgets round the content and over it. All are drawn, and the content as large as it is.
	{
		QFETCH(int, style);
		GLWin w(style);
		w.on_draw = []
		{
			glEnable(GL_SCISSOR_TEST);
			glScissor(0, 0, 10000, 20);						// a green edge at the bottom
			glClearColor(0, 1, 0, 1);
			glClear(GL_COLOR_BUFFER_BIT);
			glDisable(GL_SCISSOR_TEST);
		};
		auto box = [](const char * colour, int width, int height)
		{
			QLabel * label = new QLabel;
			label->setStyleSheet(QString("background: ") + colour);
			label->setMinimumSize(width, height);
			return label;
		};
		QToolBar * bar = new QToolBar;
		bar->addWidget(box("#ffff00", 100, 34));
		QWidget * left = box("#ff0000", 64, 0);
		w.AddContentTools(left, box("#ff00ff", 60, 60));
		w.AddTopBar("options", bar);
		w.AddPanel("a", "A", xwin_panel_left, 120, new QWidget);
		w.AddPanel("b", "B", xwin_panel_right, 120, new QWidget);
		w.SetVisible(true);
		QVERIFY(w.Open());
		for (int width : { 700, 800 })
		{
			w.Resize(width, 300);
			QVERIFY(w.Quiet() && w.Redraw());
			int size[2], window[2], at[4];
			vector<unsigned char> rgba;
			w.GetContentRect(at, window[0], window[1]);
			QVERIFY(at[2] - at[0] > 200 && at[2] < width - 120);
			QCOMPARE(at[0] - left->mapTo(w.mImpl, QPoint(0, 0)).x(), 64);
			QCOMPARE(w.reshaped.back(), QSize(at[2] - at[0], at[3] - at[1]));
			QCOMPARE(w.fbo.width, qRound((at[2] - at[0]) * w.GetPixelScale()));
			QCOMPARE(w.fbo.height, qRound((at[3] - at[1]) * w.GetPixelScale()));
			w.GrabWindow(size[0], size[1], rgba);
			QCOMPARE(w.error, GLenum(GL_NO_ERROR));
			auto colour = [&](int x, int y)
			{
				const unsigned char * p = &rgba[((size[1] - 1 - y) * size[0] + x) * 4];
				return QColor(p[0], p[1], p[2]).name();
			};
			QCOMPARE(colour(at[0] + 2, at[1] + 2), QString("#0000ff"));
			QCOMPARE(colour(at[2] - 3, at[3] - 3), QString("#00ff00"));
			QCOMPARE(colour(at[0] - 3, at[1] + 2), QString("#ff0000"));
			QCOMPARE(colour(at[0] - 3, at[3] - 3), QString("#ff0000"));
			QCOMPARE(colour(at[2] - 3, at[1] + 2), QString("#ff00ff"));
			QCOMPARE(colour(at[2] - 63, at[1] + 2), QString("#0000ff"));
			QCOMPARE(colour(at[2] - 3, at[1] + 63), QString("#0000ff"));
			QCOMPARE(colour(60, at[1] - 10), QString("#ffff00"));
		}
	}

	//-------------------------------------------------------------------------------------------------- event loops inside GLDraw

	void noDrawingInLayoutCode()							// Qt draws inside resizeEvent. The drawing of a widget in a panel can run an event loop, for an alert say
	{
		struct Canvas : public XWinQtCanvas {
			bool	in_resize = false;
			int		resized = 0, inside = 0, draws = 0;
			QSize	drawn;
			void	Draw(void) override
			{
				if (in_resize) { ++inside; return; }
				Loop(1);
				glClearColor(1, 0, 0, 1);
				glClear(GL_COLOR_BUFFER_BIT);
				drawn = size();
				++draws;
			}
			void	resizeEvent(QResizeEvent * e) override
			{
				in_resize = true;
				XWinQtCanvas::resizeEvent(e);
				in_resize = false;
				resized += isValid() && !e->size().isEmpty();
			}
		};
		GLWin w(kStyle, 500, 400);
		Canvas * canvas = new Canvas;
		w.AddPanel("canvas", "Canvas", xwin_panel_left, 150, canvas);
		w.AddPanel("other", "Other", xwin_panel_left, 150, new QWidget, 0.5);
		QVERIFY(w.Open());
		QTRY_VERIFY(canvas->draws > 0);
		QDockWidget * other = w.mImpl->findChild<QDockWidget *>("other");
		for (bool shown : { false, true })
		{
			QTest::qWait(100);
			const int height = canvas->height(), draws = canvas->draws;
			canvas->resized = 0;
			other->setVisible(shown);
			QTRY_VERIFY(shown ? canvas->height() < height - 100 : canvas->height() > height + 100);
			QVERIFY(canvas->resized > 0);
			QCOMPARE(canvas->inside, 0);
			QTRY_VERIFY(canvas->draws > draws && canvas->drawn == canvas->size());		// a real frame follows, without anybody asking for it
		}
	}

	void nestedLoopInDraw_data()
	{
		QTest::addColumn<QString>("event");
		for (const char * s : { "nothing", "other draws", "other is resized", "other is deleted", "same draws" })
			QTest::newRow(s) << s;
	}
	void nestedLoopInDraw()
	{
		QFETCH(QString, event);
		GLWin a;
		std::unique_ptr<GLWin> b(new GLWin);
		QVERIFY(b->Open());
		QPointer<QObject> b_host(b->mImpl);
		int b_draws = b->draws, a_draws = 0;
		CheckInDraw(a, [&]
		{
			QTimer::singleShot(10, qApp, [&]
			{
				if (event == "other draws")				b->ForceRefresh();
				else if (event == "other is resized")	b->Resize(500, 350);
				else if (event == "other is deleted")	b.reset();
				else if (event == "same draws")			a.ForceRefresh();
			});
			a_draws = a.draws;
			Loop(200);
			for (int n = 0; event == "same draws" && a.draws == a_draws && n < 25; ++n) Loop(200);
			a_draws = a.draws - a_draws;
		});
		if (event == "other draws" || event == "other is resized")	QVERIFY(b->draws > b_draws);
		if (event == "other is deleted")							QVERIFY(b_host.isNull());
		if (event == "same draws")									QVERIFY(a_draws > 0);
	}

	void exposeInDraw()
	{
		GLWin w;
		CheckInDraw(w, [&]
		{
			QTimer::singleShot(10, qApp, [&] { Expose(w.mImpl); });
			Loop(60);
		});
	}

	void updateNowInDraw_data()
	{
		QTest::addColumn<bool>("other");
		QTest::newRow("same window") << false;
		QTest::newRow("other window") << true;
	}
	void updateNowInDraw()
	{
		QFETCH(bool, other);
		GLWin a, b;
		QVERIFY(b.Open());
		CheckInDraw(a, [&] { (other ? b : a).UpdateNow(); });
	}

	void alertInDraw()
	{
		const bool had = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
		GLWin w;
		int shown = 0;
#if APL
		sAlerts = 0;
#endif
		CheckInDraw(w, [&]
		{
			QTimer t;
			connect(&t, &QTimer::timeout, [&]
			{
				if (QDialog * d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) { ++shown; t.stop(); d->accept(); }
			});
			t.start(50);
			DoUserAlert("In GLDraw");
		});
		QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, had);
#if APL
		QCOMPARE(shown, 0);					// the system shows it
		QCOMPARE(sAlerts, 1);
		QCOMPARE(sAlertError, 0);
#else
		QCOMPARE(shown, 1);
#endif
	}

	void dialogInSystemFrame_data()
	{
		QTest::addColumn<QString>("what");
		for (const char * s : { "alert", "alert like rich text", "question", "save or discard", "file", "files" })
			QTest::newRow(s) << s;
	}
	void dialogInSystemFrame()				// needs its own process: a dialog of Qt's own never ends in there
	{
#if APL
		QFETCH(QString, what);
		const bool is_alert = what.startsWith("alert");
		if (!sOwnProcess)
		{
			QProcess p;
			p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
			p.start(QCoreApplication::applicationFilePath(), { "--gl-test", "dialogInSystemFrame:" + what });
			const bool ended = p.waitForFinished(25000);
			const QByteArray out = p.readAllStandardOutput();
			const bool logged = is_alert ? out.contains("I/Alert In a system frame")
												: out.contains("W/Dialog can't be shown while drawing, and counts as cancelled: ");
			if (!ended || p.exitStatus() != QProcess::NormalExit || p.exitCode() || !logged) fprintf(stderr, "%s\n", out.constData());
			QVERIFY(ended);
			QVERIFY2(p.exitStatus() == QProcess::NormalExit, "hangs or crashes");
			QCOMPARE(p.exitCode(), 0);
			QVERIFY(logged);
			return;
		}
		GLWin w;
		qint64 ms = 0;
		bool cancelled = false, key_was_down = false, key_down = false;
		int ups = 0;
		sAlerts = 0;
		CheckInDraw(w, [&]
		{
			QTest::mousePress(w.Widget(), Qt::LeftButton);
			QTest::keyPress(w.Widget(), Qt::Key_A);
			key_was_down = XQtKeyTracker::Get().IsDown(GUI_VK_A);
			char path[100] = "x";
			QElapsedTimer t;
			t.start();
			if (what == "alert")				DoUserAlert("In a system frame \xC3\xBC");
			else if (is_alert)					DoUserAlert("In a system frame: vector<b> is empty");		// Qt would not use the native alert
			else if (what == "question")		cancelled = ConfirmMessage("In a system frame", "Yes", "No") == 0;
			else if (what == "save or discard")	cancelled = DoSaveDiscardDialog("In a system frame", "Save?") == close_Cancel;
			else if (what == "file")			cancelled = !GetFilePathFromUser(getFile_Open, "In a system frame", "Open", 0, path, sizeof(path)) && !path[0];
			else								cancelled = !GetMultiFilePathFromUser("In a system frame", "Open", 0);
			ms = t.elapsed();
			ups = w.ups;
			key_down = XQtKeyTracker::Get().IsDown(GUI_VK_A);
			QTest::keyRelease(w.Widget(), Qt::Key_A);
			QTest::mouseRelease(w.Widget(), Qt::LeftButton);
		}, true);
		if (QTest::currentTestFailed()) return;
		QVERIFY(key_was_down);
		if (is_alert)
		{
			QCOMPARE(sAlerts, 1);
			QCOMPARE(sAlertError, 0);
			QVERIFY2(ms >= 900, qPrintable(QString::number(ms)));		// it was open, and we waited
			QCOMPARE(ups, 1);
			QVERIFY(!key_down);
		}
		else
		{
			QCOMPARE(sAlerts, 0);
			QVERIFY(cancelled);
		}
		QCOMPARE(w.ups, 1);
		QVERIFY(w.Redraw());
#else
		QSKIP("only the Mac draws in here");
#endif
	}

	void pixelStoreInEveryFrame()		// Qt changes it between frames, and WED uploads tightly packed RGB images
	{
		GLWin w;
		QVERIFY(w.Open());
		int pack = 0, unpack = 0;
		w.on_draw = [&]
		{
			unpack = GetInt(GL_UNPACK_ALIGNMENT);
			pack = GetInt(GL_PACK_ALIGNMENT);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
			glPixelStorei(GL_PACK_ALIGNMENT, 4);
		};
		for (int n = 0; n < 2; ++n)
		{
			QVERIFY(w.Redraw());
			QCOMPARE(unpack, 1);
			QCOMPARE(pack, 1);
		}
	}

	void throwInDraw()					// WED's assert handler throws, and some callers catch
	{
		if (APL) QSKIP("macOS lets no exception out of a draw callback: a throw or a failed assert in GLDraw ends native WED too");
		GLWin * w = new GLWin;
		QVERIFY(w->Open());
		QPointer<XWinQtImpl> host(w->mImpl);
		bool caught = false;
		w->on_draw = [] { throw 1; };
		QVERIFY(QTest::qWaitForWindowExposed(host->windowHandle(), 20000));		// or Qt draws nothing now
		try { w->UpdateNow(); } catch (int) { caught = true; }
		w->on_draw = nullptr;
		delete w;
		QVERIFY(caught);
		QVERIFY(!XWinQtBusy::drawing);
		QTRY_VERIFY(host.isNull());
		{ XWinQtBusy busy; }				// must not use the deleted window
		QVERIFY(SharedIsCurrent());
	}

	void keepInExpose()					// Qt then draws without going through the event() of the window, which has an XWinQtKeep
	{
		GLWin * w = new GLWin;
		QVERIFY(w->Open());
		QPointer<XWinQtImpl> host(w->mImpl);
		bool drawn = false, freed = false;
		w->on_draw = [&]
		{
			auto self = std::move(w->on_draw);		// outlives the window
			w->on_draw = nullptr;
			drawn = true;
			QTimer::singleShot(20, qApp, [&] { delete w; });
			Loop(60);
			Loop(20);
			freed = host.isNull();
		};
		QVERIFY(QTest::qWaitForWindowExposed(host->windowHandle(), 20000));		// or Qt draws nothing now
		host->content->update();
		Expose(host);
		QVERIFY(drawn);
		QVERIFY(!freed);
		QTRY_VERIFY(host.isNull());
	}

	void reshapedBeforeDrawing()			// never a frame with the panes still at their old places
	{
		GLWin w;
		vector<QSize> drawn_for;
		w.on_draw = [&]
		{
			int x = 0, y = 0;
			w.GetBounds(&x, &y);
			if (w.reshaped.empty() || w.reshaped.back() != QSize(x, y)) drawn_for.push_back(QSize(x, y));
		};
		QVERIFY(w.Open());
		QCOMPARE(w.reshaped.size(), size_t(1));
		QCOMPARE(w.reshaped[0], QSize(400, 300));		// logical, at any scale

		w.draws = 0;
		w.Resize(450, 320);
		QCOMPARE(w.draws, 0);
		QTRY_VERIFY(w.draws > 0);
		QVERIFY(w.Quiet());
		w.mImpl->resize(500, 350);						// by the user
		QCOMPARE(w.draws > 0 && w.reshaped.back() == QSize(500, 350), true);
		QVERIFY(w.Quiet());
		QCOMPARE(w.reshaped.back(), QSize(500, 350));
		QCOMPARE(w.reshaped.size(), size_t(3));
		QCOMPARE(QSize(w.fbo.width, w.fbo.height), QSize(500, 350) * w.Widget()->devicePixelRatioF());
		QCOMPARE(drawn_for.size(), size_t(0));
	}

	//-------------------------------------------------------------------------------------------------- framebuffer

	void framebuffer_data()
	{
		QTest::addColumn<float>("scale");
		QTest::addColumn<QSize>("size");
		for (float s : { 0.0f, 1.0f, 1.25f, 1.5f, 2.0f })
			for (QSize z : { QSize(400, 300), QSize(401, 301), QSize(402, 302), QSize(403, 303) })		// some end at half a pixel
				QTest::addRow("%s %g, %d x %d", s ? "scale" : "real scale", s, z.width(), z.height()) << s << z;
		QTest::newRow("smaller than GUI_ToDevice") << 1.13f << QSize(450, 350);
	}
	void framebuffer()
	{
		QFETCH(float, scale);
		QFETCH(QSize, size);
		GLWin w(kStyle, size.width(), size.height());
		if (scale) w.SetPixelScaleForTest(scale);
		QVERIFY(w.Open());
		if (scale) QCOMPARE(w.GetPixelScale(), scale);
		else if (qEnvironmentVariableIsSet("XWINQT_EXPECT_SCALE"))
			QTRY_COMPARE(w.GetPixelScale(), qEnvironmentVariable("XWINQT_EXPECT_SCALE").toFloat());
		QVERIFY(w.Redraw());

		int x = 0, y = 0;
		w.GetBounds(&x, &y);
		QCOMPARE(QSize(x, y), size);
		GUI_SetPixelScale(w.GetPixelScale());
		const QSize ours(GUI_ToDevice(x), GUI_ToDevice(y)), fb(w.fbo.width, w.fbo.height);
		QCOMPARE(fb, size * (double) w.GetPixelScale());
		if (scale == 1.13f)	QCOMPARE(fb, ours - QSize(1, 1));		// Qt multiplies more exactly
		else				QCOMPARE(fb, ours);
		QVERIFY(w.fbo.id != 0);
		QVERIFY2(w.fbo.depth >= 24, qPrintable(QString::number(w.fbo.depth)));
		QCOMPARE(w.fbo.stencil, 8);
		QVERIFY2(w.fbo.samples <= 1, qPrintable(QString::number(w.fbo.samples)));		// else pane edges mix with the background
		QCOMPARE(w.error, GLenum(GL_NO_ERROR));
	}

	void scaleChangeRedraws()				// the window moves to another screen
	{
		GLWin w;
		QVERIFY(w.Open());
		const float real = w.GetPixelScale();
		w.reshaped.clear();
		for (float s : { 2.0f, 1.5f, 1.0f, 0.0f })
		{
			w.draws = 0;
			w.SetPixelScaleForTest(s);
			QTRY_VERIFY(w.draws > 0);
			QCOMPARE(w.GetPixelScale(), s ? s : real);
			QCOMPARE(QSize(w.fbo.width, w.fbo.height), QSize(400, 300) * w.GetPixelScale());
		}
		QCOMPARE(w.reshaped.size(), size_t(0));
	}

	//-------------------------------------------------------------------------------------------------- lifetime

	void deleteThisInsideCallbacks_data()
	{
		QTest::addColumn<QString>("where");
		QTest::addColumn<bool>("nested");
		for (const char * s : { "draw", "update now", "repaint", "reshaped", "resize call" })
		{
			QTest::newRow(s) << s << false;
			QTest::addRow("%s, nested", s) << s << true;
		}
	}
	void deleteThisInsideCallbacks()
	{
		QFETCH(QString, where);
		QFETCH(bool, nested);
		struct Doomed : public GLWin {
			QString		where;
			bool		nested = false;
			bool *		freed = nullptr;			// the Qt window was gone while its callback was still running
			bool *		died = nullptr;
			void Die(void)
			{
				where.clear();
				*died = true;
				if (!nested) { delete this; return; }
				QPointer<QObject> host(mImpl);
				bool * result = freed;
				XWinQtBusy busy;
				for (int n = 0; n < 2; ++n)
				{
					QEventLoop loop;
					QTimer::singleShot(30, &loop, [&] { if (n == 0) delete this; loop.exit(); });
					loop.exec();
				}
				*result = host.isNull();
			}
			void GLDraw(void) override					{ if (where == "draw" || where == "update now" || where == "repaint") Die(); else GLWin::GLDraw(); }
			void GLReshaped(int w, int h) override		{ if (where == "reshaped" || where == "resize call") Die(); else GLWin::GLReshaped(w, h); }
		};
		bool freed = false, died = false;
		Doomed * w = new Doomed;
		w->nested = nested;
		w->freed = &freed;
		w->died = &died;
		QPointer<XWinQtImpl> host(w->mImpl);
		QVERIFY(w->Open());
		w->where = where;
		if (where == "draw")				w->ForceRefresh();
		else if (where == "update now")		w->UpdateNow();
		else if (where == "repaint")		host->content->repaint();		// not through the window's event()
		else if (where == "reshaped")		host->resize(500, 350);
		else								w->Resize(500, 350);
		QTRY_VERIFY(died);
		QTRY_VERIFY(host.isNull());
		QVERIFY(!freed);
		QTest::qWait(50);
		QVERIFY(SharedIsCurrent());
	}

	void cleanExit_data()
	{
		QTest::addColumn<QString>("when");
		for (const char * s : { "before quit", "after XQt_Run", "after XQt_Shutdown", "never" })
			QTest::newRow(s) << s;
	}
	void cleanExit()						// needs its own process
	{
		QFETCH(QString, when);
		QProcess p;
		p.setProcessChannelMode(QProcess::ForwardedChannels);
		p.start(QCoreApplication::applicationFilePath(), { "--gl-exit-test", when });
		QVERIFY(p.waitForFinished(15000));
		QTest::qWait(200);			// it took the activation from us on the Mac, and the next test must not get those events
		QCOMPARE(p.exitStatus(), QProcess::NormalExit);
		QCOMPARE(p.exitCode(), 0);
	}
};

int		XWinGLTest(const string& what)
{
#if APL
	alarm(20);			// ends the process even if the main thread is stuck
#endif
	sOwnProcess = true;
	XWinGLTests test;
	return QTest::qExec(&test, { QCoreApplication::applicationFilePath(), QString::fromStdString(what) });
}

REGISTER_QT_TEST(XWinGLTests)
#include "test_xwingl.moc"

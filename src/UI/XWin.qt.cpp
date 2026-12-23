// SPIKE, thrown away: XWin and XWinGL on a QOpenGLWidget in a QMainWindow.
//
// SPIKE_LOG=1       log every callback into WED ("cb name {" ... "}") and the raw Qt events behind them
// SPIKE_SWAP=<n>    swap interval (default: Qt's, 1)
// SPIKE_ASYNC_SIZE=1  Resize() waits for the event loop to report the size
// SPIKE_NO_RESTORE=1  do not make the shared context current again after a frame

#include "XWinGL.h"
#include "GUI_Defs.h"
#include "AssertUtils.h"

#include <QtWidgets>
#include <QOpenGLWidget>
#include <QOpenGLContext>
#include <QOffscreenSurface>
#include <chrono>
#include <locale.h>
#include <stdarg.h>

static int	sDepth = 0;				// callbacks into WED and nested loops on the stack
static int	sIndent = 0;
static QOpenGLContext *		sSharedCtx = nullptr;
static QOffscreenSurface *	sSharedSurf = nullptr;
static std::function<void()>	sTryQuit;
static bool		sQuit = false;
static bool		sQuitPending = false;
static QSet<int>	sKeysDown;

static bool	log_on(void) { static bool on = getenv("SPIKE_LOG") != nullptr; return on; }

void	XQt_Log(const char * fmt, ...)
{
	if (!log_on()) return;
	static auto t0 = std::chrono::steady_clock::now();
	fprintf(stderr, "%9.1f %*s", std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now() - t0).count(), sIndent * 2, "");
	va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a);
	fputc('\n', stderr);
}

struct	StCallback {
	 StCallback(const char * n, int a = 0, int b = 0, int c = 0) { XQt_Log("cb %s %d,%d,%d {", n, a, b, c); ++sDepth; ++sIndent; }
	~StCallback() { --sDepth; --sIndent; XQt_Log("}"); }
};

struct	XWinQtImpl {
	XWin *			owner = nullptr;		// cleared by ~XWin; check it after every callback
	XWinGL *		gl_owner = nullptr;
	QMainWindow *	host = nullptr;
	QOpenGLWidget *	gl = nullptr;
	bool			ready = false;			// false until the event loop runs: no virtual calls into a half-built object
	int				w = 0, h = 0;			// logical size, as last requested or received
	int				sent_w = 0, sent_h = 0;
	int				mx = 0, my = 0;
	int				btn = -1;				// the gesture's button
	bool			in_cb = false;			// inside ClickDown or ClickDrag
	bool			release_seen = false, fake_up = false, close_pending = false;
	QEventLoop *	drag_loop = nullptr;	// TrackDragClick is waiting
	int				press_x = 0, press_y = 0;
	int				wheel[2] = { 0, 0 };
	QTimer *		timer = nullptr;
	int				tip[4] = { 0, 0, 0, 0 };
	QList<QAction*>	bare_actions;

	int		MenuHeight(void) { QMenuBar * m = qobject_cast<QMenuBar *>(host->menuWidget()); return m && !m->isNativeMenuBar() ? m->sizeHint().height() : 0; }
	void	SendSize(void)
	{
		if (!owner || (w == sent_w && h == sent_h)) return;
		sent_w = w; sent_h = h;
		StCallback c("Resized", w, h);
		owner->Resized(w, h);
	}
	void	Finish(void)
	{
		int b = btn;
		btn = -1; release_seen = fake_up = false;
		StCallback c("ClickUp", mx, my, b);
		owner->ClickUp(mx, my, b);
	}
	void	Settle(void)
	{
		if (owner && btn != -1 && (release_seen || fake_up))
		{
			XQt_Log("settle: release_seen %d fake_up %d", release_seen, fake_up);
			Finish();
		}
	}
	void	Press(int x, int y, int b)
	{
		mx = x; my = y;
		if (b < 0 || XWin::IsBusy()) { XQt_Log("press %d swallowed", b); return; }
		btn = b; press_x = x; press_y = y;
		in_cb = true;
		{ StCallback c("ClickDown", x, y, b); owner->ClickDown(x, y, b); }
		in_cb = false;
		Settle();
	}
	void	Move(int x, int y)
	{
		mx = x; my = y;
		if (drag_loop)
		{
			if ((QPoint(x, y) - QPoint(press_x, press_y)).manhattanLength() > QApplication::startDragDistance()) drag_loop->exit(1);
			return;
		}
		if (in_cb) return;
		if (btn != -1)
		{
			in_cb = true;
			{ StCallback c("ClickDrag", x, y, btn); owner->ClickDrag(x, y, btn); }
			in_cb = false;
			Settle();
		}
		else if (sDepth == 0)
			owner->ClickMove(x, y);
	}
	void	Release(int x, int y, int b)
	{
		mx = x; my = y;
		if (b != btn || b < 0) { XQt_Log("release %d swallowed (gesture %d)", b, btn); return; }
		if (in_cb)
		{
			release_seen = true;
			XQt_Log("release %d inside callback: remembered", b);
			if (drag_loop) drag_loop->exit(0);
		}
		else
			Finish();
	}
	void	Close(void)
	{
		if (!owner) return;
		if (XWin::IsBusy())
		{
			if (!close_pending) XQt_Log("close: busy, waits");
			close_pending = true;
			QTimer::singleShot(20, host, [this] { Close(); });
			return;
		}
		close_pending = false;
		bool r;
		{ StCallback c("Closed"); r = owner->Closed(); }
		XQt_Log("Closed returned %d, XWin %s", r, owner ? "alive" : "deleted");
		if (r && owner) host->hide();			// as Linux does today
	}
};

//---------------------------------------------------------------------------------------------------------------------
// KEYS

static int	map_mods(Qt::KeyboardModifiers m)
{
	int f = 0;
	if (m & Qt::ShiftModifier)		f |= gui_ShiftFlag;
	if (m & Qt::ControlModifier)	f |= gui_ControlFlag;
#if APL
	if (m & Qt::MetaModifier)		f |= gui_ControlFlag;
#endif
	if (m & Qt::AltModifier)		f |= gui_OptionAltFlag;
	return f;
}

static int	map_vk(int k)
{
	if ((k >= Qt::Key_0 && k <= Qt::Key_9) || (k >= Qt::Key_A && k <= Qt::Key_Z)) return k;
	switch(k) {
	case Qt::Key_Return: case Qt::Key_Enter:	return GUI_VK_RETURN;
	case Qt::Key_Escape:	return GUI_VK_ESCAPE;		case Qt::Key_Tab: case Qt::Key_Backtab:	return GUI_VK_TAB;
	case Qt::Key_Backspace:	return GUI_VK_BACK;			case Qt::Key_Delete:	return GUI_VK_DELETE;
	case Qt::Key_PageUp:	return GUI_VK_PRIOR;		case Qt::Key_PageDown:	return GUI_VK_NEXT;
	case Qt::Key_Home:		return GUI_VK_HOME;			case Qt::Key_End:		return GUI_VK_END;
	case Qt::Key_Left:		return GUI_VK_LEFT;			case Qt::Key_Right:		return GUI_VK_RIGHT;
	case Qt::Key_Up:		return GUI_VK_UP;			case Qt::Key_Down:		return GUI_VK_DOWN;
	case Qt::Key_Comma:		return (unsigned char) GUI_VK_COMMA;	case Qt::Key_Period:	return (unsigned char) GUI_VK_PERIOD;
	case Qt::Key_Space:		return GUI_VK_SPACE;
	}
	return 0;
}

static uint32_t	map_char(int k, const QString& text)
{
	switch(k) {
	case Qt::Key_Return: case Qt::Key_Enter:	return GUI_KEY_RETURN;
	case Qt::Key_Escape:	return GUI_KEY_ESCAPE;	case Qt::Key_Tab: case Qt::Key_Backtab:	return GUI_KEY_TAB;
	case Qt::Key_Backspace:	return GUI_KEY_BACK;	case Qt::Key_Delete:	return GUI_KEY_DELETE;
	case Qt::Key_Left:		return GUI_KEY_LEFT;	case Qt::Key_Right:		return GUI_KEY_RIGHT;
	case Qt::Key_Up:		return GUI_KEY_UP;		case Qt::Key_Down:		return GUI_KEY_DOWN;
	}
	QList<uint> u = text.toUcs4();
	return u.isEmpty() || u[0] < 32 ? 0 : u[0];
}

//---------------------------------------------------------------------------------------------------------------------
// WINDOW AND GL WIDGET

static int	map_button(Qt::MouseButton b)
{
	return b == Qt::LeftButton ? 0 : b == Qt::RightButton ? 1 : b == Qt::MiddleButton ? 2 : -1;
}

class	Host : public QMainWindow {
public:
	XWinQtImpl im;
	void	closeEvent(QCloseEvent * e) override { XQt_Log("qt closeEvent"); e->ignore(); im.Close(); }
	void	changeEvent(QEvent * e) override
	{
		if (e->type() == QEvent::ActivationChange && im.ready && im.owner)
		{
			StCallback c("Activate", isActiveWindow());
			im.owner->Activate(isActiveWindow());
		}
		QMainWindow::changeEvent(e);
	}
};

static const char * ctx_name(void)
{
	QOpenGLContext * c = QOpenGLContext::currentContext();
	return !c ? "none" : c == sSharedCtx ? "shared" : c == QOpenGLContext::globalShareContext() ? "global" : "another";
}

class	GLHost : public QOpenGLWidget {
public:
	XWinQtImpl * im;
	GLHost(XWinQtImpl * i) : im(i)
	{
		setMouseTracking(true); setFocusPolicy(Qt::StrongFocus); setAcceptDrops(true); setAttribute(Qt::WA_InputMethodEnabled);
		connect(this, &QOpenGLWidget::frameSwapped, this, [] {
			static int n = 0;
			if (n++ < 3) XQt_Log("frameSwapped: current context is %s", ctx_name());
			if (!getenv("SPIKE_NO_RESTORE")) XQt_MakeSharedCurrent();
		});
	}
	void	initializeGL() override
	{
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		QSurfaceFormat f = context()->format();
		LOG_MSG("I/WGL widget %p: %s, %s, gles %d, depth %d stencil %d samples %d swap %d fbo %u dpr %.2f\n", this, glGetString(GL_VERSION),
				glGetString(GL_RENDERER), context()->isOpenGLES(), f.depthBufferSize(), f.stencilBufferSize(), f.samples(), f.swapInterval(),
				defaultFramebufferObject(), devicePixelRatioF()); LOG_FLUSH();
		XQt_Log("initializeGL %s, swap %d fbo %u dpr %.2f shares with shared: %d", glGetString(GL_RENDERER), f.swapInterval(),
				defaultFramebufferObject(), devicePixelRatioF(), QOpenGLContext::areSharing(context(), sSharedCtx));
	}
	void	paintGL() override
	{
		if (im->gl_owner && im->ready) im->gl_owner->GLDraw();
		else XQt_Log("paintGL before ready");
		if (GLenum e = glGetError()) XQt_Log("GL ERROR %x after GLDraw", e);
	}
	void	resizeEvent(QResizeEvent * e) override
	{
		QOpenGLWidget::resizeEvent(e);
		im->w = width(); im->h = height();
		if (im->ready) im->SendSize(); else XQt_Log("size %d %d held until ready", width(), height());
	}
	bool	event(QEvent * e) override
	{
		if (!im->owner) return QOpenGLWidget::event(e);
		switch(e->type()) {
		case QEvent::MouseButtonPress:
		case QEvent::MouseButtonDblClick:
			{
				QMouseEvent * m = (QMouseEvent *) e; QPoint p = m->position().toPoint();
				int b = map_button(m->button());
#if APL
				if (b == 0 && (m->modifiers() & Qt::MetaModifier)) b = 1;
				mac_b = b;
#endif
				XQt_Log("qt press %d%s ctx %s", b, e->type() == QEvent::MouseButtonDblClick ? " (dbl)" : "", ctx_name());
				setFocus();
				im->Press(p.x(), p.y(), b);
				e->accept();
			}
			return true;
		case QEvent::MouseButtonRelease:
			{
				QMouseEvent * m = (QMouseEvent *) e; QPoint p = m->position().toPoint();
				int b = map_button(m->button());
#if APL
				if (b == 0 && mac_b == 1) b = 1;
#endif
				XQt_Log("qt release %d", b);
				im->Release(p.x(), p.y(), b);
				e->accept();
			}
			return true;
		case QEvent::MouseMove:
			{
				QMouseEvent * m = (QMouseEvent *) e; QPoint p = m->position().toPoint();
				im->Move(p.x(), p.y());
				if (im->owner && im->btn == -1 && sDepth == 0) Tip(p, m->globalPosition().toPoint());
			}
			return true;
		case QEvent::Wheel:
			{
				QWheelEvent * w = (QWheelEvent *) e; QPoint p = w->position().toPoint();
				int d[2] = { w->angleDelta().y(), w->angleDelta().x() };
				for(int a = 0; a < 2; ++a)
				{
					im->wheel[a] += d[a];
					int n = im->wheel[a] / 120;
					im->wheel[a] -= n * 120;
					if (n && im->owner && sDepth == 0) { StCallback c("MouseWheel", n, a); im->owner->MouseWheel(p.x(), p.y(), n, a); }
				}
			}
			return true;
		case QEvent::KeyPress:
			{
				QKeyEvent * k = (QKeyEvent *) e;
				if (im->drag_loop) { if (k->key() == Qt::Key_Escape) { XQt_Log("escape ends drag click"); im->fake_up = true; im->drag_loop->exit(0); } return true; }
				if (k->key() == Qt::Key_Shift || k->key() == Qt::Key_Control || k->key() == Qt::Key_Alt || k->key() == Qt::Key_Meta)
					{ im->Move(im->mx, im->my); return true; }
				uint32_t ch = map_char(k->key(), k->text());
				Key(ch, map_vk(k->key()), map_mods(k->modifiers()) | gui_DownFlag);
			}
			return true;
		case QEvent::KeyRelease:
			{
				QKeyEvent * k = (QKeyEvent *) e;
				if (k->key() == Qt::Key_Shift || k->key() == Qt::Key_Control || k->key() == Qt::Key_Alt || k->key() == Qt::Key_Meta) im->Move(im->mx, im->my);
			}
			return true;
		case QEvent::InputMethod:
			for(uint c : ((QInputMethodEvent *) e)->commitString().toUcs4()) Key(c, 0, gui_DownFlag);
			return true;
		case QEvent::WindowDeactivate:
			XQt_Log("qt WindowDeactivate");
			if (im->drag_loop) { im->fake_up = true; im->drag_loop->exit(0); }
			break;
		case QEvent::DragEnter:
		case QEvent::DragMove:
		case QEvent::Drop:
			{
				QDropEvent * d = (QDropEvent *) e; QPoint p = d->position().toPoint();
				int phase = e->type() == QEvent::DragEnter ? 0 : e->type() == QEvent::Drop ? 3 : 1;
				int r;
				if (phase != 1) XQt_Log("qt %s", phase ? "Drop" : "DragEnter");
				{ ++sDepth; r = im->owner->DataDrag(phase, d->mimeData(), p.x(), p.y()); --sDepth; }
				if (r) d->acceptProposedAction(); else e->ignore();
				if (phase == 0) e->accept();			// keep the moves coming; a later pane may take it
			}
			return true;
		case QEvent::DragLeave:
			XQt_Log("qt DragLeave");
			im->owner->DataDrag(2, nullptr, 0, 0);
			return true;
		default: break;
		}
		return QOpenGLWidget::event(e);
	}
	void	Key(uint32_t ch, int vk, int flags)
	{
		if (!im->owner) return;
		int r;
		{ StCallback c("KeyPressed", ch, vk, flags); r = im->owner->KeyPressed(ch, vk, flags, 0); }
		if (!r && im->owner && (ch == '=' || ch == '-')) im->owner->MouseWheel(im->mx, im->my, ch == '=' ? 1 : -1, 0);
	}
	void	Tip(QPoint p, QPoint g)
	{
		int * b = im->tip;
		if (p.x() >= b[0] && p.x() <= b[2] && p.y() >= b[1] && p.y() <= b[3]) return;
		string msg;
		b[0] = b[1] = b[2] = b[3] = 0;
		if (im->owner->CalcHelpTip(p.x(), p.y(), b, msg) && !msg.empty())
			QToolTip::showText(g, QString::fromStdString(msg), this, QRect(QPoint(b[0], b[1]), QPoint(b[2], b[3])));
		else
			QToolTip::hideText();
	}
#if APL
	int mac_b = 0;
#endif
};

//---------------------------------------------------------------------------------------------------------------------
// APPLICATION

class	AppFilter : public QObject {
public:
	static void	TryQuit(void)
	{
		if (XWin::IsBusy())
		{
			if (!sQuitPending) XQt_Log("quit: busy, waits");
			sQuitPending = true;
			QTimer::singleShot(20, qApp, TryQuit);
			return;
		}
		sQuitPending = false;
		StCallback c("try_quit");
		if (sTryQuit) sTryQuit();
	}
	bool	eventFilter(QObject * o, QEvent * e) override
	{
		switch(e->type()) {
		case QEvent::Quit:
			if (o == qApp) { XQt_Log("qt Quit event"); e->ignore(); if (!sQuitPending) TryQuit(); return true; }
			break;
		case QEvent::ShortcutOverride:
		case QEvent::KeyPress:
		case QEvent::KeyRelease:
			{
				QKeyEvent * k = (QKeyEvent *) e;
				if (o->isWidgetType() && !k->isAutoRepeat())
				{
					XQt_Log("filter %s key %x mods %x at %s", e->type() == QEvent::ShortcutOverride ? "ShortcutOverride" : e->type() == QEvent::KeyPress ? "KeyPress" : "KeyRelease",
							k->key(), (int) k->modifiers(), o->metaObject()->className());
					int vk = map_vk(k->key());
					if (vk) { if (e->type() == QEvent::KeyRelease) sKeysDown.remove(vk); else sKeysDown.insert(vk); }
				}
			}
			break;
		case QEvent::ApplicationStateChange:
			if (((QApplicationStateChangeEvent *) e)->applicationState() != Qt::ApplicationActive) sKeysDown.clear();
			break;
		default: break;
		}
		return false;
	}
};

void	XQt_Init(int& argc, char ** argv)
{
#if LIN
	if (!qEnvironmentVariableIsSet("FONTCONFIG_PATH"))			qputenv("FONTCONFIG_PATH", "/etc/fonts");
	if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))			qputenv("QT_QPA_PLATFORM", "wayland;xcb");
	if (!qEnvironmentVariableIsSet("QT_XCB_GL_INTEGRATION"))	qputenv("QT_XCB_GL_INTEGRATION", "xcb_egl");
#endif
	QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
	QSurfaceFormat f;
	f.setRenderableType(QSurfaceFormat::OpenGL);
#if APL
	f.setVersion(2, 1);
#else
	f.setProfile(QSurfaceFormat::CompatibilityProfile);
#endif
	f.setDepthBufferSize(24);
	f.setStencilBufferSize(8);
	if (const char * s = getenv("SPIKE_SWAP")) f.setSwapInterval(atoi(s));
	QSurfaceFormat::setDefaultFormat(f);
	new QApplication(argc, argv);
	setlocale(LC_ALL, "C");
	QApplication::setQuitOnLastWindowClosed(false);
	QGuiApplication::setDesktopFileName("WED");
	qApp->installEventFilter(new AppFilter);

	sSharedSurf = new QOffscreenSurface; sSharedSurf->setFormat(f); sSharedSurf->create();
	sSharedCtx = new QOpenGLContext; sSharedCtx->setFormat(f); sSharedCtx->setShareContext(QOpenGLContext::globalShareContext());
	bool ok = sSharedCtx->create();
	XQt_MakeSharedCurrent();
#if !APL
	GLenum err = glewInit();
	if (err) LOG_MSG("E/WGL glewInit: %s\n", glewGetErrorString(err));
#endif
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	LOG_MSG("I/WGL Qt %s on %s, shared context %d: %s, %s\n", qVersion(), qPrintable(QGuiApplication::platformName()), ok, glGetString(GL_VERSION), glGetString(GL_RENDERER));
	XQt_Log("Qt %s on %s, locale %s, shared context: %s", qVersion(), qPrintable(QGuiApplication::platformName()), setlocale(LC_ALL, nullptr), glGetString(GL_RENDERER));
}

void	XQt_MakeSharedCurrent(void)
{
	if (sSharedCtx && !sSharedCtx->makeCurrent(sSharedSurf)) XQt_Log("shared makeCurrent FAILED");
}
int		XQt_Run(void)	{ return sQuit ? 0 : QApplication::exec(); }
void	XQt_Quit(void)	{ sQuit = true; QCoreApplication::exit(0); }
void	XQt_SetTryQuit(std::function<void()> f) { sTryQuit = f; }
void	XQt_OpenURL(const char * url) { QDesktopServices::openUrl(QUrl(QString::fromUtf8(url))); }

//---------------------------------------------------------------------------------------------------------------------
// XWIN

XWin::XWin(int dnd) : XWin(dnd, "", 0, 0, 0, 100, 100) { }

XWin::XWin(int, const char * title, int attr, int x, int y, int w, int h)
{
	Host * host = new Host;
	mImpl = &host->im;
	mImpl->owner = this;
	mImpl->host = host;
	mImpl->w = mImpl->sent_w = w;
	mImpl->h = mImpl->sent_h = h;
	host->setWindowTitle(QString::fromUtf8(title));
	host->resize(w, h);
	if (attr & xwin_style_modal) host->setWindowModality(Qt::ApplicationModal);
	if (attr & xwin_style_centered) host->move(QGuiApplication::primaryScreen()->availableGeometry().center() - QPoint(w/2, h/2));
	XWinQtImpl * im = mImpl;
	XQt_Log("XWin %p '%s' created", this, title);
	QTimer::singleShot(0, host, [im] {
		if (!im->owner) return;
		im->ready = true;
		XQt_Log("XWin %p ready", im->owner);
		im->SendSize();
		if (im->host->isActiveWindow()) { StCallback c("Activate", 1); im->owner->Activate(1); }
		if (im->gl) im->gl->update();
	});
}

XWin::~XWin()
{
	XQt_Log("~XWin %p, depth %d", this, sDepth);
	mImpl->owner = nullptr; mImpl->gl_owner = nullptr;
	if (mImpl->drag_loop) mImpl->drag_loop->exit(0);
	mImpl->host->hide();
	mImpl->host->deleteLater();
}

void	XWin::SetTitle(const char * t)				{ mImpl->host->setWindowTitle(QString::fromUtf8(t)); }
void	XWin::SetFilePath(const char * p, bool m)	{ mImpl->host->setWindowFilePath(QString::fromUtf8(p)); }
void	XWin::MoveTo(int x, int y)					{ mImpl->host->move(x, y); }
void	XWin::Resize(int w, int h)
{
	mImpl->w = w; mImpl->h = h;
	mImpl->host->resize(w, h + mImpl->MenuHeight());
	mImpl->w = w; mImpl->h = h;
	if (!getenv("SPIKE_ASYNC_SIZE"))
	mImpl->SendSize();			// at once, as the native versions do: callers place panes right after it
}
void	XWin::ForceRefresh(void)	{ if (mImpl->gl) mImpl->gl->update(); }
void	XWin::UpdateNow(void)
{
	QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
	if (mImpl->gl) mImpl->gl->repaint();
}
void	XWin::SetTimerInterval(double s)
{
	if (!mImpl->timer)
	{
		mImpl->timer = new QTimer(mImpl->host);
		XWinQtImpl * im = mImpl;
		QObject::connect(im->timer, &QTimer::timeout, [im] { if (im->owner) im->owner->Timer(); });
	}
	if (s) mImpl->timer->start((int) (s * 1000)); else mImpl->timer->stop();
}
void	XWin::GetBounds(int * x, int * y)		{ if (x) *x = mImpl->w; if (y) *y = mImpl->h; }
void	XWin::GetWindowLoc(int * x, int * y)	{ if (x) *x = mImpl->host->x(); if (y) *y = mImpl->host->y(); }
void	XWin::GetMouseLoc(int * x, int * y)		{ if (x) *x = mImpl->mx; if (y) *y = mImpl->my; }
void	XWin::SetVisible(bool v)
{
	if (v) { mImpl->host->show(); mImpl->host->raise(); mImpl->host->activateWindow(); }
	else mImpl->host->hide();
}
bool	XWin::GetVisible(void) const			{ return mImpl->host->isVisible(); }
bool	XWin::GetActive(void) const				{ return mImpl->host->isActiveWindow(); }
void	XWin::GetDesktop(int b[4])
{
	QRect r;
	for(QScreen * s : QGuiApplication::screens()) r |= s->availableGeometry();
	b[0] = r.left(); b[1] = r.top(); b[2] = r.right() + 1; b[3] = r.bottom() + 1;
}
#if APL
float	XWin::GetRetinaBounds(int b[4])			{ b[0] = b[1] = 0; b[2] = mImpl->w; b[3] = mImpl->h; return mImpl->host->devicePixelRatioF(); }
#endif

bool	XWin::IsBusy(void)
{
	if (sDepth) return true;
	for(QWidget * w : QApplication::topLevelWidgets())
		if (Host * h = dynamic_cast<Host *>(w)) if (h->im.btn != -1) return true;
	return false;
}
bool	XWin::IsKeyDown(int vk)			{ return sKeysDown.contains(vk) || sKeysDown.contains(vk & 0xFF); }
int		XWin::LiveModifiers(void)		{ return map_mods(QGuiApplication::queryKeyboardModifiers()); }
void	XWin::SetCursorShape(int c)
{
	mImpl->gl->setCursor(c == gui_Cursor_Resize_H ? Qt::SizeHorCursor : c == gui_Cursor_Resize_V ? Qt::SizeVerCursor : Qt::ArrowCursor);
}

bool	XWin::TrackDragClick(int button)
{
	if (mImpl->btn != button) { XQt_Log("TrackDragClick: no real button down"); return false; }	// synthetic (MCP) click
	QEventLoop loop;
	mImpl->drag_loop = &loop;
	XQt_Log("TrackDragClick loop {"); ++sIndent;
	int r = loop.exec();
	--sIndent; XQt_Log("} = %d", r);
	mImpl->drag_loop = nullptr;
	return r == 1;
}

int		XWin::TrackPopupModel(const XMenuModel& menu, int x, int y, int button, int current)
{
	QMenu m(mImpl->host);
	QList<QAction *> acts;
	for(auto& i : menu.items)
	{
		QAction * a = i.separator ? m.addSeparator() : m.addAction(QString::fromStdString(i.label));
		if (i.checked) { a->setCheckable(true); a->setChecked(true); }
		a->setEnabled(!i.disabled);
		acts.append(a);
	}
	XQt_Log("popup loop {"); ++sIndent; ++sDepth;
	QAction * a = m.exec(mImpl->gl->mapToGlobal(QPoint(x, y)));
	--sDepth; --sIndent;
	int r = a ? acts.indexOf(a) : -1;
	XQt_Log("} = %d, buttons now %x", r, (int) QGuiApplication::mouseButtons());
	if (mImpl->btn == button) mImpl->fake_up = true;
	return r;
}

int		XWin::StartDrag(const char * mime, const void * data, int size, int button)
{
	QMimeData * md = new QMimeData;
	md->setData(mime, QByteArray((const char *) data, size));
	QDrag * d = new QDrag(mImpl->gl);
	d->setMimeData(md);
	XQt_Log("drag loop {"); ++sIndent; ++sDepth;
	Qt::DropAction a = d->exec(Qt::MoveAction);
	--sDepth; --sIndent;
	XQt_Log("} = %d, buttons now %x, target %p", (int) a, (int) QGuiApplication::mouseButtons(), d->target());
	if (mImpl->btn != -1) mImpl->fake_up = true;
	return a == Qt::MoveAction ? gui_Drag_Move : gui_Drag_None;
}

//---------------------------------------------------------------------------------------------------------------------
// MENUS

static void	pick(XWinQtImpl * im, const XMenuEntry e)
{
	if (!im->owner) return;
	string name; int check = 0;
	bool ok = im->owner->MenuQuery(e.cmd, name, check);
	XQt_Log("menu/shortcut cmd %d '%s' allowed %d", e.cmd, e.label.c_str(), ok);
	if (ok) { StCallback c("MenuPicked", e.cmd); im->owner->MenuPicked(e.cmd); }
	else if (e.key >= GUI_KEY_LEFT && e.key <= GUI_KEY_DOWN)
		((GLHost *) im->gl)->Key(e.key, e.key == GUI_KEY_LEFT ? GUI_VK_LEFT : e.key == GUI_KEY_RIGHT ? GUI_VK_RIGHT : e.key == GUI_KEY_UP ? GUI_VK_UP : GUI_VK_DOWN, e.flags | gui_DownFlag);
}

static QKeySequence	shortcut(const XMenuEntry& e)
{
	if (!e.key) return QKeySequence();
	int k = toupper(e.key);
	switch(e.key) {
	case GUI_KEY_UP: k = Qt::Key_Up; break;			case GUI_KEY_DOWN: k = Qt::Key_Down; break;
	case GUI_KEY_LEFT: k = Qt::Key_Left; break;		case GUI_KEY_RIGHT: k = Qt::Key_Right; break;
	case GUI_KEY_BACK: k = Qt::Key_Backspace; break;	case GUI_KEY_RETURN: k = Qt::Key_Return; break;
	}
	Qt::KeyboardModifiers m;
	if (e.flags & gui_ControlFlag) m |= Qt::ControlModifier;
	if (e.flags & gui_ShiftFlag) m |= Qt::ShiftModifier;
	if (e.flags & gui_OptionAltFlag) m |= Qt::AltModifier;
	return QKeySequence(QKeyCombination(m, (Qt::Key) k));
}

static void	fill_menu(QMenu * m, const XMenuModel& model, XWinQtImpl * im)
{
	vector<pair<QAction *, int> > cmds;
	for(auto& e : model.items)
	{
		if (e.separator) { m->addSeparator(); continue; }
		if (e.submenu) { fill_menu(m->addMenu(QString::fromStdString(e.label)), *e.submenu, im); continue; }
		QAction * a = m->addAction(QString::fromStdString(e.label));
		a->setShortcut(shortcut(e));
		a->setMenuRole(e.cmd == 1 ? QAction::NoRole : QAction::NoRole);
		QObject::connect(a, &QAction::triggered, m, [im, e] { pick(im, e); });
		if (e.cmd) cmds.push_back(make_pair(a, e.cmd));
	}
	QObject::connect(m, &QMenu::aboutToShow, m, [im, cmds] {
		for(auto& c : cmds)
		{
			string name; int check = 0;
			bool ok = im->owner && im->owner->MenuQuery(c.second, name, check);
			if (!name.empty()) c.first->setText(QString::fromStdString(name));
			c.first->setEnabled(ok); c.first->setCheckable(check != 0); c.first->setChecked(check != 0);
		}
	});
	QObject::connect(m, &QMenu::aboutToHide, m, [cmds] { for(auto& c : cmds) c.first->setEnabled(true); });
}

void	XWin::SetMenuBarModel(const vector<XMenuModel *>& menus, bool visible)
{
	QMenuBar * bar = new QMenuBar(mImpl->host);
	for(auto m : menus) fill_menu(bar->addMenu(QString::fromStdString(m->title)), *m, mImpl);
#if APL
	visible = true;
#endif
	if (visible)
		mImpl->host->setMenuBar(bar);
	else
	{
		// Shortcuts only: hang the actions on the window itself.
		bar->hide();
		for(QAction * a : bar->findChildren<QAction *>()) if (!a->shortcut().isEmpty()) mImpl->host->addAction(a);
	}
	mImpl->host->resize(mImpl->w, mImpl->h + mImpl->MenuHeight());
}

//---------------------------------------------------------------------------------------------------------------------
// XWINGL

XWinGL::XWinGL(int dnd, XWinGL * share) : XWinGL(dnd, "", 0, 0, 0, 100, 100, share) { }

XWinGL::XWinGL(int dnd, const char * title, int attr, int x, int y, int w, int h, XWinGL *) : XWin(dnd, title, attr, x, y, w, h)
{
	GLHost * g = new GLHost(mImpl);
	mImpl->gl = g;
	mImpl->gl_owner = this;
	mImpl->host->setCentralWidget(g);
	mImpl->w = w; mImpl->h = h;
	g->setFocus();
	QObject::connect(g, &QObject::destroyed, [] { XQt_Log("GL widget gone, current context is %s", ctx_name()); XQt_MakeSharedCurrent(); });
	XQt_MakeSharedCurrent();
}
XWinGL::~XWinGL()						{ mImpl->gl_owner = nullptr; }
void	XWinGL::Resized(int w, int h)	{ GLReshaped(w, h); }
void	XWinGL::SetGLContext(void)		{ if (mImpl->gl->isValid()) mImpl->gl->makeCurrent(); else XQt_MakeSharedCurrent(); }
void	XWinGL::SwapBuffer(void)		{ }
void	XWinGL::Update(XContext)		{ mImpl->gl->update(); }
float	XWinGL::GetPixelScale(void) const	{ return mImpl->gl->devicePixelRatioF(); }
unsigned XWinGL::DefaultFBO(void) const		{ return mImpl->gl->defaultFramebufferObject(); }

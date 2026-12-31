#include "XWin.qt.h"
#include "XQtKeys.qt.h"
#include "XQtMenus.qt.h"
#include "GUI_Defs.h"

#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QDrag>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHelpEvent>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPointer>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScreen>
#include <QStyle>
#include <QThread>
#include <QToolTip>
#include <QUrl>
#include <QWindow>
#include <limits.h>

static set<XWinQtImpl *>	sWindows;				// those with an XWin
static int					sBusy = 0;				// number of XWinQtBusy
static int					sLoops = 0;				// number of XWinQtLoop
static XWinQtImpl *			sDragClick = nullptr;	// the window that waits in TrackDragClick
static bool					sQuitPending = false;

//---------------------------------------------------------------------------------------------------------------------------------------
// CLOSE AND QUIT REQUESTS THAT HAVE TO WAIT
//---------------------------------------------------------------------------------------------------------------------------------------

static void	RunPending(void)
{
	if (XWin::IsBusy()) return;			// the end of that brings us back

	vector<QPointer<XWinQtImpl> > windows(sWindows.begin(), sWindows.end());		// closing one may delete others
	for (auto& w : windows)
		if (w && w->close_pending)
			w->RequestClose();

	if (sQuitPending)
	{
		sQuitPending = false;
		QCoreApplication::postEvent(qApp, new QEvent(QEvent::Quit));
	}
}

// From the event loop, never directly: the code that was busy may still be on the stack.
static void	SchedulePending(void)
{
	bool any = sQuitPending;
	for (XWinQtImpl * w : sWindows)
		any |= w->close_pending;
	if (any)
		QMetaObject::invokeMethod(qApp, [] { RunPending(); }, Qt::QueuedConnection);
}

QOpenGLWidget *	XWinQtBusy::drawing = nullptr;

XWinQtBusy::XWinQtBusy(void)	{ ++sBusy; }
XWinQtBusy::~XWinQtBusy(void)
{
	--sBusy;
	if (drawing) drawing->makeCurrent();		// other windows were drawn, resized or deleted
	SchedulePending();
	// If an outer loop was told to end while an inner one was handling events, the inner one took the wake-up, and the outer
	// one would sleep on. Seen on X11 and the Mac. Waking a loop of Qt for nothing does no harm, but on the Mac this also ends
	// a native panel, as if cancelled. See the rule in XWin.qt.h.
	if (sBusy) QAbstractEventDispatcher::instance()->interrupt();
}

XWinQtLoop::XWinQtLoop(void)	{ ++sLoops; }
XWinQtLoop::~XWinQtLoop(void)	{ --sLoops; }
bool	XWinQtLoop::IsRunning(void)	{ return sLoops; }

void	XWinQt_QuitLater(void)	{ sQuitPending = true; }

// The window with the current gesture, if any
static XWinQtImpl *	GestureWindow(void)
{
	for (XWinQtImpl * w : sWindows)
		if (w->state != XWinQtImpl::idle) return w;
	return nullptr;
}

#define BLOCKED_SINCE_PRESS	"blocked_since_press"		// property of a QWindow

bool	XQt_IsReleaseLost(const QWidget * widget, const QMouseEvent * press)
{
	// An event of sendEvent hasn't come through the QWindow
	return press->spontaneous() && widget->window()->windowHandle()->property(BLOCKED_SINCE_PRESS).toBool();
}

// Watches the application's own events: holds back a quit while something is busy, and ends the gesture when the user is sent
// to another program or to a lock screen, as the release may go there, or when a popup opens, as Qt gives the release to that. For
// XQt_IsReleaseLost it sees each press before Qt moves the focus, and each modal dialog, also those of the system.
class XWinQtAppFilter : public QObject {
public:
	XWinQtAppFilter(void) : QObject(qApp) { qApp->installEventFilter(this); }
	bool	eventFilter(QObject * object, QEvent * e) override
	{
		if (object->isWindowType())
		{
			const QEvent::Type t = e->type();
			if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonDblClick || t == QEvent::WindowBlocked)
				object->setProperty(BLOCKED_SINCE_PRESS, t == QEvent::WindowBlocked);
			if (t == QEvent::Show && static_cast<QWindow *>(object)->type() == Qt::Popup)
				QMetaObject::invokeMethod(qApp, &XWinQtImpl::LoseAnyGrab, Qt::QueuedConnection);	// not a tool tip. Not at once: commands that waited for it would run inside show
		}
		if (object->isWidgetType())
			switch(e->type()) {
			case QEvent::MouseButtonPress:
			case QEvent::MouseButtonDblClick:
			case QEvent::ShortcutOverride:			// a key that is a shortcut comes only as this
			case QEvent::KeyPress:
				if (XWinQtImpl * im = XQt_WindowAround(static_cast<QWidget *>(object))) im->had_input = true;
				break;
			default:
				break;
			}
		if (object != qApp) return false;
		if (e->type() == QEvent::ApplicationStateChange)
		{
			XWinQtImpl * w = GestureWindow();
			if (w && static_cast<QApplicationStateChangeEvent *>(e)->applicationState() != Qt::ApplicationActive) w->LoseGrab();
			return false;
		}
		if (e->type() != QEvent::Quit || !XWin::IsBusy()) return false;
		sQuitPending = true;
		e->ignore();
		return true;
	}
};

//---------------------------------------------------------------------------------------------------------------------------------------
// WINDOW
//---------------------------------------------------------------------------------------------------------------------------------------

// The content of a plain XWin. XWinGL brings its own.
class XWinQtPlain : public QWidget {
protected:
	void	paintEvent(QPaintEvent *) override
	{
		XWinQtImpl * im = static_cast<XWinQtImpl *>(window());
		if (!im->owner || !im->ready) return;
		XWinQtKeep keep(im);
		QPainter painter(this);
		im->owner->Update(&painter);
	}
};

XWinQtImpl::XWinQtImpl(XWin * inOwner, int default_dnd, const char * title, int attributes, int width, int height) :
	owner(inOwner),
	file_drops(default_dnd != 0),
	resizable(attributes & xwin_style_resizable),
	size { width, height }
{
	static QPointer<XWinQtAppFilter> app_filter;
	if (!app_filter) app_filter = new XWinQtAppFilter;
	XQtKeyTracker::Get();				// must see all keys from now on
	sWindows.insert(this);

	connect(&timer, &QTimer::timeout, this, [this] { XWinQtKeep keep(this); if (owner && ready) owner->Timer(); });

	setDockOptions(dockOptions() | QMainWindow::AllowNestedDocks);		// panels can be dropped beside each other too
	SetContent(new XWinQtPlain);
	SetSize(width, height);
	if (attributes & xwin_style_modal)
		setWindowModality(Qt::ApplicationModal);
	if (attributes & xwin_style_centered)
		move(QGuiApplication::primaryScreen()->availableGeometry().center() - QPoint(width / 2, height / 2));
	if (attributes & xwin_style_fullscreen)
		setWindowState(Qt::WindowMaximized);

	QMetaObject::invokeMethod(this, [this] { Begin(); }, Qt::QueuedConnection);
}

void	XWinQtImpl::SetContent(QWidget * widget)
{
	content = widget;
	content->setMouseTracking(true);
	content->setFocusPolicy(Qt::StrongFocus);
	content->setAcceptDrops(true);
	content->setAttribute(Qt::WA_InputMethodEnabled);
	content->installEventFilter(this);
	setCentralWidget(content);			// deletes the previous one
	content->setFocus();
}

void	XWinQtImpl::SetWidget(QWidget * widget)
{
	has_widget = true;
	content = widget;
	content->installEventFilter(this);	// for its size
	setCentralWidget(content);			// deletes the previous one
	if (!isActiveWindow()) return;
	// Qt gives the focus to the first field when a window becomes active. On the Mac it can be that already in the constructor.
	content->show();					// else Qt does it later, and what is hidden gets no focus
	focusNextPrevChild(true);
}

// Just after a dialog has closed, or while the user is in another program, no window of ours is active. A dialog without a parent
// can then end up behind the window that it blocks.
QWidget *	XWinQtImpl::DialogParent(void)
{
	if (QWidget * active = QApplication::activeWindow()) return active;
	XWinQtImpl * best = nullptr;
	for (XWinQtImpl * w : sWindows)
		if (w->isVisible() && (!best || w->last_active > best->last_active)) best = w;
	return best;
}

// On Wayland, the first picture of a window with OpenGL still has the size that the window had when Qt made its surface. KWin 5.24 (Ubuntu 22.04)
// then gives the window that size, also a maximised one. A new surface has no such picture. Newer KWins, 6.8 for one, don't need this.
static void	RenewSurface(QWindow * window)
{
	QWindowList children;					// Qt closes them when the surface goes, floating panels for example
	for (QWindow * w : QGuiApplication::topLevelWindows())
		if (w->transientParent() == window) { w->setTransientParent(nullptr); children << w; }
	window->destroy();						// showing it makes a new one
	for (QWindow * w : children) w->setTransientParent(window);
}

void	XWinQtImpl::ShowWindow(void)
{
	XWinQtKeep keep(this);
	// Keeps a dialog in front of the window that it blocks
	QWidget * parent = isModal() ? DialogParent() : nullptr;
	if (parent && parent != this && !isVisible())
	{
		winId();						// makes the QWindow
		windowHandle()->setTransientParent(parent->windowHandle());
	}
	// This can call back into other windows at once. If one of those runs a nested loop, we may still be in our constructor, so
	// nothing must be sent to our XWin in there.
	showing = true;
	// Qt shows a floating panel of a stored layout at once. On Wayland it then doesn't belong to us, and stays behind us.
	// Only there: elsewhere it does, and on X11 KWin takes a window that is hidden and shown again at once off the screen for good.
	const bool wayland = QGuiApplication::platformName().startsWith("wayland");
	QList<QDockWidget *> floating;
	for (const Panel& p : panels)
		if (wayland && !isVisible() && p.dock->isFloating() && p.dock->isVisible()) { p.dock->hide(); floating << p.dock; }
	if (wayland && !isVisible() && windowHandle()) RenewSurface(windowHandle());
	show();
	// Windows has maximized it by now, but Qt tells us only from the event loop. Until then, panels that need more width than the stored window has
	// would make the maximized window that small (QWidget::setMinimumSize).
	if (owner && isMaximized() && windowHandle()->size() != QWidget::size())
	{
		QResizeEvent known(windowHandle()->size(), QWidget::size());
		QCoreApplication::sendEvent(windowHandle(), &known);
	}
	if (owner)						// else they are gone with it
		for (QDockWidget * dock : floating) dock->show();
	raise();
	activateWindow();
	showing = false;
	if (!ready) QMetaObject::invokeMethod(this, [this] { Begin(); }, Qt::QueuedConnection);
}

void	XWinQtImpl::SetSize(int width, int height)
{
	height += BarHeight(width);
	if (resizable)	resize(width, height);
	else			setFixedSize(width, height);
}

void	XWinQtImpl::Detach(void)
{
	XWinQtKeep keep(this);				// its end, or that of an earlier one, calls deleteLater()
	owner = nullptr;
	sWindows.erase(this);
	state = idle;
	timer.stop();
	if (drag_click) drag_click->exit(0);
	if (popup) popup->close();
	EndPanelDrags();
	hide();
	for (const Panel& p : panels)
		if (p.dock->isFloating()) p.dock->hide();		// a window of its own
	SchedulePending();
}

// Without an event loop nobody carries out a deleteLater(), and OpenGL widgets can't be deleted without the QApplication.
void	XWinQtImpl::DeleteAll(void)
{
	while (!sWindows.empty())
	{
		XWinQtImpl * im = *sWindows.begin();
		im->owner->mImpl = nullptr;		// the XWin may still be deleted later, by the C++ runtime for example
		im->Detach();
	}
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void	XWinQtImpl::Begin(void)
{
	XWinQtKeep keep(this);
	if (ready || showing || !owner) return;
	ready = true;
	if (!has_widget) content->setAttribute(Qt::WA_InputMethodEnabled, owner->HasTextInput());		// not before: owner was under construction
	content->update();
	SendSize();
	// Qt may have said it before. On Wayland and Windows this can also be true too early; Qt then still sends WindowActivate.
	if (owner && isActiveWindow()) owner->Activate();
	SchedulePending();
}

void	XWinQtImpl::SendSize(void)
{
	XWinQtKeep keep(this);
	if (!owner || (size[0] == sent_size[0] && size[1] == sent_size[1])) return;
	sent_size[0] = size[0];
	sent_size[1] = size[1];
	owner->Resized(size[0], size[1]);
}

void	XWinQtImpl::RequestClose(void)
{
	XWinQtKeep keep(this);
	if (!owner || in_closed) return;	// it is asking already
	close_pending = XWin::IsBusy() || !ready;
	if (close_pending) return;

	bool hide_it;
	{
		XWinQtBusy busy;				// it may ask whether to save: no other close or quit inside that
		in_closed = true;
		hide_it = owner->Closed();
		in_closed = false;
	}
	if (!owner || !hide_it) return;
	hide();
	// Qt itself does this only for windows that it closes
	if (QApplication::quitOnLastWindowClosed() &&
		std::none_of(sWindows.begin(), sWindows.end(), [](XWinQtImpl * w) { return w->isVisible(); }))
		XQt_Quit();
}

bool	XWinQtImpl::event(QEvent * e)
{
	if (e->type() == QEvent::DeferredDelete) return QMainWindow::event(e);		// deletes us
	XWinQtKeep keep(this);
	switch(e->type()) {
	case QEvent::WindowActivate: {		// tell it each time: what isActiveWindow() says in between needn't be what Qt has told us
		static int sCount = 0;
		last_active = ++sCount;
		if (owner && ready) owner->Activate();
		break; }
	case QEvent::Resize:				// the layout has resized the content by now
		if (ready) SendSize();
		break;
	case QEvent::ThemeChange:			// Qt tells only windows, and a docked panel would keep the buttons of its title: black ones on black
		for (const Panel& p : panels)
			if (!p.dock->isWindow())
			{
				QEvent change(QEvent::StyleChange);
				QCoreApplication::sendEvent(p.dock, &change);
			}
		break;
	case QEvent::LayoutRequest:			// Qt has moved the panels by now, and draws them right after this
		if (!panels.empty()) SettlePanels();
		break;
	case QEvent::Hide:
		if (popup) popup->close();		// Qt leaves it open
		LoseGrab();
		break;
	case QEvent::WindowDeactivate:		// not in a normal drag, wherever the mouse goes: tried on Wayland and X11
	case QEvent::WindowBlocked:			// by a modal window
		LoseGrab();
		break;
	default:
		break;
	}
	return QMainWindow::event(e);
}

void	XWinQtImpl::closeEvent(QCloseEvent * e)
{
	e->ignore();						// we hide the window ourselves, if at all
	RequestClose();
}

#if IBM
// Alt+F4 and the title bar. Qt drops these while a mouse button is down or a popup is open, and the close would be lost.
bool	XWinQtImpl::nativeEvent(const QByteArray& type, void * message, qintptr * result)
{
	const MSG * m = static_cast<const MSG *>(message);
	if (m->message == WM_SYSCOMMAND && (m->wParam & 0xFFF0) == SC_CLOSE && (XWin::IsBusy() || popup))
	{
		RequestClose();
		*result = 0;
		return true;
	}
	return QMainWindow::nativeEvent(type, message, result);
}
#endif

//---------------------------------------------------------------------------------------------------------------------------------------
// MOUSE GESTURES
//---------------------------------------------------------------------------------------------------------------------------------------

void	XWinQtImpl::Press(const QPoint& where, Qt::MouseButton inQtButton, int inButton, bool is_double, bool release_lost, quint64 time)
{
	XWinQtKeep keep(this);
	// Qt also counts a first press that WED never got: one that was refused below, or that only closed a popup
	is_double = is_double && inQtButton == first_button && time - first_time < quint64(QApplication::doubleClickInterval());
	first_button = Qt::NoButton;
	XWinQtImpl * w = GestureWindow();
	if (w && w->qt_button == inQtButton) w->LoseGrab();			// pressed again, so its release was lost
	if (!owner) return;
	mouse[0] = where.x();
	mouse[1] = where.y();
	if (inButton < 0 || XWin::IsBusy()) return;

	if (!is_double) first_button = inQtButton;
	first_time = time;
	state = pressing;
	button = inButton;
	qt_button = inQtButton;
	fake_up = release_lost;
	{
		XWinQtBusy busy;				// still counts if the window is deleted in there
		owner->SendClickDown(mouse[0], mouse[1], button, is_double);
	}
	if (!owner) return;
	state = active;
	Settle();
}

void	XWinQtImpl::Move(const QPoint& where)
{
	XWinQtKeep keep(this);
	mouse[0] = where.x();
	mouse[1] = where.y();
	if (drag_click)
	{
		if ((where - drag_start).manhattanLength() > QApplication::startDragDistance()) drag_click->exit(1);
	}
	else if (state == active && !in_drag)
	{
		in_drag = true;
		{
			XWinQtBusy busy;
			owner->ClickDrag(mouse[0], mouse[1], button);
		}
		if (!owner) return;
		in_drag = false;
		Settle();
	}
	else if (!XWin::IsBusy())
		owner->ClickMove(mouse[0], mouse[1]);
}

void	XWinQtImpl::Release(const QPoint& where, Qt::MouseButton inQtButton)
{
	mouse[0] = where.x();
	mouse[1] = where.y();
	if (state == idle || inQtButton != qt_button) return;

	if (InCallback())
	{
		release_seen = true;
		if (drag_click) drag_click->exit(0);
	}
	else
		Finish();
}

void	XWinQtImpl::LoseGrab(void)
{
	if (state == idle) return;
	if (InCallback())
	{
		fake_up = true;
		if (drag_click) drag_click->exit(0);
	}
	else
		Finish();
}

void	XWinQtImpl::LoseAnyGrab(void)
{
	XWinQtImpl * w = GestureWindow();
	if (w) w->LoseGrab();
}

void	XWinQtImpl::Settle(void)
{
	if (release_seen || fake_up) Finish();
}

// The only place that calls ClickUp
void	XWinQtImpl::Finish(void)
{
	XWinQtKeep keep(this);
	int was = button;
	state = idle;
	button = -1;
	qt_button = Qt::NoButton;
	release_seen = fake_up = false;
	XWinQtBusy busy;					// its end lets pending closes and quits go ahead
	owner->ClickUp(mouse[0], mouse[1], was);
}

bool	XWin::TrackDragClick(int x, int y, int button)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	// Our own notes, not QGuiApplication::mouseButtons(): after a popup or drag that is wrong, on Wayland and on Windows.
	if (!im->InCallback() || im->button != button || im->release_seen || im->fake_up || im->drag_click) return false;

	QEventLoop loop;
	im->drag_click = &loop;
	im->drag_start = QPoint(x, y);
	sDragClick = im;
	int result;
	{
		XWinQtLoop running;
		result = loop.exec();
	}
	sDragClick = nullptr;
	im->drag_click = nullptr;
	if (result == 1) return true;
	im->fake_up = true;
	return false;
}

void	XWin::SetMenuBarModel(const vector<XMenuModel *>& menus, bool visible)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	XQtMenuHandler handler;
	handler.query = [im](int cmd, string& ioName, int& ioCheck)
	{
		XWinQtKeep keep(im);
		return im->owner && im->ready && !XWinQtLoop::IsRunning() && im->owner->MenuQuery(cmd, ioName, ioCheck);
	};
	handler.picked = [im](int cmd)
	{
		XWinQtKeep keep(im);
		if (im->owner) im->owner->MenuPicked(cmd);
	};
	handler.refused_arrow = [im](const XKey& key)
	{
		if (im->owner && im->ready && !XWinQtLoop::IsRunning() && im->owner->WantsRefusedArrows()) im->SendKey(key.ch, key.vk, key.flags);
	};
	int width, height;
	GetClientSize(&width, &height);
	XQt_SetMenus(im, menus, visible, handler);		// takes the room for the bar from the content
	if (!im->isMaximized())
		im->SetSize(width, height);
}

int		XWin::TrackPopupModel(const XMenuModel& model, int x, int y, int current)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (XWinQtLoop::IsRunning()) return -1;
	int result = -1;
	{
		XWinQtLoop running;
		QMenu menu(im);
		QList<QAction *> items;			// the index counts separators
		for (const XMenuEntry& e : model.items)
		{
			QAction * a = e.separator ? menu.addSeparator() : menu.addAction(QString::fromStdString(e.label));
			a->setCheckable(e.checked);
			a->setChecked(e.checked);
			a->setEnabled(!e.disabled);
			items.append(a);
		}
		QAction * at = nullptr;
#if APL									// as natively: the current item over the click, and a click outside does nothing else
		if (!items.empty()) at = items.at(current >= 0 && current < items.size() ? current : 0);
		menu.setAttribute(Qt::WA_NoMouseReplay);
#endif
		im->popup = &menu;
		result = items.indexOf(menu.exec(im->content->mapToGlobal(QPoint(x, y)), at));
		im->popup = nullptr;
	}
	im->LoseGrab();						// the popup got the release
	return im->owner ? result : -1;
}

int		XWin::TrackPopupCommands(xmenu in_menu, int mouse_x, int mouse_y, int, int current)
{
	return TrackPopupModel(*static_cast<XMenuModel *>(in_menu), mouse_x, mouse_y, current);
}

bool	XWin::IsDoubleClick(void) const
{
	return mImpl->double_click;
}

static int	sPresses = 0;

int		XWin::CountPresses(void)
{
	return sPresses;
}

void	XWin::SendClickDown(int x, int y, int button, bool is_double)
{
	++sPresses;
	XWinQtKeep keep(mImpl);				// this may be deleted in there
	QScopedValueRollback<bool> now(mImpl->double_click, is_double);
	ClickDown(x, y, button);
}

bool	XWin::IsBusy(void)
{
	return sBusy || GestureWindow();
}

std::shared_ptr<void>	XWin::HoldBusy(void)
{
	return std::make_shared<XWinQtBusy>();
}

bool	XWin::IsDialogActive(void)
{
	return qobject_cast<QDialog *>(QApplication::activeWindow());
}

//---------------------------------------------------------------------------------------------------------------------------------------
// EVENTS OF THE CONTENT
//---------------------------------------------------------------------------------------------------------------------------------------

static int	MapButton(const QMouseEvent * e)
{
	switch(e->button()) {
	case Qt::LeftButton:
#if APL
		if (e->modifiers() & Qt::MetaModifier) return 1;		// Qt's name for the Control key
#endif
		return 0;
	case Qt::RightButton:	return 1;
	case Qt::MiddleButton:	return 2;
	default:				return -1;
	}
}

// On scaled screens the position is a fraction, and can be a little below the whole number that is meant: by rounding errors, or
// by 1/256 on Wayland. The nearest real fractions are much further away.
static QPoint	PixelAt(const QPointF& p) { return QPoint(floor(p.x() + 0.01), floor(p.y() + 0.01)); }

QPoint	XQt_WheelDelta(const QWheelEvent * e)
{
	QPoint delta = e->angleDelta();
#if APL
	// angleDelta is at most one notch per event, and small for a trackpad. But a wheel that is turned slowly gives a full notch there,
	// and only a pixel or two in pixelDelta.
	const int kPixelsPerNotch = 20;		// Qt's Cocoa plugin counts a line of a mouse wheel as 20 pixels
	const QPoint by_pixels = e->pixelDelta() * QWheelEvent::DefaultDeltasPerStep / kPixelsPerNotch;
	if (abs(by_pixels.x()) > abs(delta.x())) delta.setX(by_pixels.x());
	if (abs(by_pixels.y()) > abs(delta.y())) delta.setY(by_pixels.y());
#endif
	return delta;
}

bool	XWinQtImpl::eventFilter(QObject * object, QEvent * e)
{
	XWinQtKeep keep(this);
	if (object == content)
	{
		if (e->type() == QEvent::Resize) ContentResized();
		else if (!has_widget && ContentEvent(e)) return true;
	}
	return QMainWindow::eventFilter(object, e);
}

void	XWinQtImpl::ContentResized(void)
{
	size[0] = content->width();
	size[1] = content->height();
	// Not now: we are inside Qt's layout code, which breaks if Resized runs a nested event loop. If the window itself was
	// resized, event() sends it in a moment. This is for the other cases, such as a menu bar that appears.
	QMetaObject::invokeMethod(this, [this] { if (ready) SendSize(); }, Qt::QueuedConnection);
}

bool	XWinQtImpl::ContentEvent(QEvent * e)
{
	if (!owner || !ready) return false;

	switch(e->type()) {
	case QEvent::MouseButtonPress:
	case QEvent::MouseButtonDblClick:
		{
			QMouseEvent * m = static_cast<QMouseEvent *>(e);
			Press(PixelAt(m->position()), m->button(), MapButton(m), e->type() == QEvent::MouseButtonDblClick, XQt_IsReleaseLost(content, m), m->timestamp());
		}
		return true;
	case QEvent::MouseButtonRelease:
		{
			QMouseEvent * m = static_cast<QMouseEvent *>(e);
			Release(PixelAt(m->position()), m->button());
		}
		return true;
	case QEvent::MouseMove:
		Move(PixelAt(static_cast<QMouseEvent *>(e)->position()));
		return true;
	case QEvent::Wheel:
		{
			QWheelEvent * w = static_cast<QWheelEvent *>(e);
			if (XWin::IsBusy() && (state != active || in_drag)) return true;
			QPoint where = PixelAt(w->position());
			const QPoint by = XQt_WheelDelta(w);
			const int delta[2] = { by.y(), by.x() };
			for (int axis = 0; axis < 2 && owner; ++axis)
			{
				if (w->phase() == Qt::ScrollBegin || wheel[axis] * delta[axis] < 0) wheel[axis] = 0;
				wheel[axis] += delta[axis];
				int notches = wheel[axis] / QWheelEvent::DefaultDeltasPerStep;
				wheel[axis] -= notches * QWheelEvent::DefaultDeltasPerStep;
				if (notches) owner->MouseWheel(where.x(), where.y(), notches, axis);
			}
		}
		return true;
	case QEvent::ShortcutOverride:
		if (!sDragClick) return false;
		e->accept();					// makes it a normal key, which we then swallow: no menu commands now
		return true;
	case QEvent::KeyPress:
	case QEvent::KeyRelease:
		KeyEvent(static_cast<QKeyEvent *>(e));
		return true;
	case QEvent::InputMethod:
		if (!sDragClick)
			for (uint c : static_cast<QInputMethodEvent *>(e)->commitString().toUcs4())
				SendKey(c, 0, gui_DownFlag);
		e->accept();
		return true;
	case QEvent::DragEnter:
		// On Wayland the user moves a panel with a drag. If the content refuses it, the main window gets it and docks the panel.
		if (static_cast<QDropEvent *>(e)->mimeData()->hasFormat("application/x-qt-mainwindowdrag-window"))
		{
			e->ignore();
			return true;
		}
		[[fallthrough]];
	case QEvent::DragMove:
	case QEvent::DragLeave:
	case QEvent::Drop:
		if (file_drops)	FileDrag(e);
		else			DataDrag(e);
		return true;
	case QEvent::ToolTip:
		{
			QHelpEvent * h = static_cast<QHelpEvent *>(e);
			HelpTip(h->pos(), h->globalPos());
		}
		return true;
	default:
		return false;
	}
}

void	XWinQtImpl::KeyEvent(QKeyEvent * e)
{
	bool down = e->type() == QEvent::KeyPress;
	if (sDragClick)
	{
		if (down && e->key() == Qt::Key_Escape) sDragClick->LoseGrab();
		return;
	}
	switch(e->key()) {
	case Qt::Key_Shift:
	case Qt::Key_Control:
	case Qt::Key_Alt:
	case Qt::Key_AltGr:
	case Qt::Key_Meta:
		Move(QPoint(mouse[0], mouse[1]));		// tools look at the modifiers when the mouse moves
		return;
	}
	if (down && e->isAutoRepeat() && e->key() == Qt::Key_Escape) return;		// can be held since it was in a panel, see XWinQtDock. A map tool would drop its shape.
	if (down)									// ups would act twice: most of WED ignores the up flag
		for (const XKey& k : XQt_MapKey(*e))
			SendKey(k.ch, k.vk, k.flags);
}

void	XWinQtImpl::SendKey(uint32_t ch, int vk, int flags)
{
	XWinQtKeep keep(this);
	if (!owner || owner->KeyPressed(ch, vk, flags, 0) || !owner) return;
	if (ch == '=')		owner->MouseWheel(mouse[0], mouse[1], 1, 0);
	else if (ch == '-')	owner->MouseWheel(mouse[0], mouse[1], -1, 0);
	else				LeaveContent(vk, flags);
}

bool	XWinQtImpl::LeaveContent(int vk, int flags)
{
	return vk == GUI_VK_TAB && !(flags & (gui_ControlFlag | gui_OptionAltFlag)) && focusNextPrevChild(!(flags & gui_ShiftFlag));		// as in QWidget::event
}

static vector<string>	LocalFiles(const QMimeData * data)
{
	vector<string> files;
	for (const QUrl& url : data->urls())
		if (url.isLocalFile())
			files.push_back(QDir::toNativeSeparators(url.toLocalFile()).toStdString());
	return files;
}

void	XWinQtImpl::FileDrag(QEvent * e)
{
	XWinQtKeep keep(this);
	QDropEvent * d = e->type() == QEvent::DragLeave ? nullptr : static_cast<QDropEvent *>(e);
	vector<string> files;
	// We only open the files. If the sender offers no copy, Qt would tell it that we moved them, and it may delete them.
	if (d && (d->possibleActions() & Qt::CopyAction)) files = LocalFiles(d->mimeData());
	if (files.empty())
	{
		if (d) d->ignore();
		if (drag_inside)
		{
			drag_inside = false;
			owner->DragLeave();
		}
		return;
	}

	d->setDropAction(Qt::CopyAction);
	d->accept();
	QPoint where = PixelAt(d->position());
	mouse[0] = where.x();
	mouse[1] = where.y();
	drag_inside = e->type() != QEvent::Drop;
	switch(e->type()) {
	case QEvent::DragEnter:	owner->DragEnter(mouse[0], mouse[1]);				break;
	case QEvent::DragMove:	owner->DragOver(mouse[0], mouse[1]);				break;
	default:				owner->ReceiveFiles(files, mouse[0], mouse[1]);		break;
	}
}

class XWinQtDragData : public XDragData {
public:
	XWinQtDragData(const QDropEvent * e, QWidget * content) : data(e->mimeData()), ours(e->source() == content) { }
	// The selection of another document or another WED isn't ours: we would move our own objects
	bool			Has(const string& mime) const override
	{
		return (ours || mime.compare(0, strlen(XQT_PRIVATE_MIME), XQT_PRIVATE_MIME) != 0) && XQt_HasMime(data, mime);
	}
	vector<char>	Get(const string& mime) const override
	{
		string bytes = Has(mime) ? XQt_GetMime(data, mime) : string();
		return vector<char>(bytes.begin(), bytes.end());
	}
	vector<string>	Files() const override { return LocalFiles(data); }
private:
	const QMimeData *	data;
	bool				ours;			// from this window
};

void	XWinQtImpl::DataDrag(QEvent * e)
{
	XWinQtKeep keep(this);
	if (e->type() == QEvent::DragLeave)
	{
		if (drag_inside)
		{
			drag_inside = false;
			owner->DataDragLeave();
		}
		return;
	}

	QDropEvent * d = static_cast<QDropEvent *>(e);
	XWinQtDragData data(d, content);
	QPoint where = PixelAt(d->position());
	int x = mouse[0] = where.x();
	int y = mouse[1] = where.y();
	int allowed = (d->possibleActions() & Qt::MoveAction ? gui_Drag_Move : 0) | (d->possibleActions() & Qt::CopyAction ? gui_Drag_Copy : 0);
	int op = gui_Drag_None;
	if (e->type() == QEvent::DragEnter || !drag_inside)
	{
		drag_inside = true;
		op = owner->DataDragEnter(data, x, y, allowed);
	}
	if (owner && e->type() == QEvent::DragMove)
		op = owner->DataDragOver(data, x, y, allowed);
	if (owner && e->type() == QEvent::Drop)
	{
		drag_inside = false;
		op = owner->DataDrop(data, x, y, allowed);
	}

	Qt::DropAction action = Qt::IgnoreAction;
	if (op & allowed & gui_Drag_Move)		action = Qt::MoveAction;
	else if (op & allowed & gui_Drag_Copy)	action = Qt::CopyAction;
	else if (op && e->type() == QEvent::Drop)			// it is done, so it must not look like a failure
	{
		// A move that needs nothing more from the sender. Only a sender in this program or on Windows hears that: on X11 and
		// Wayland another program hears a plain move, and may delete its data. No pane takes drags from other programs today.
		if (allowed & gui_Drag_Move)		action = Qt::TargetMoveAction;
		else if (allowed & gui_Drag_Copy)	action = Qt::CopyAction;
	}
	d->setDropAction(action);
	// If the enter is refused, Qt doesn't send the moves and the drop, but another place in the window may want them. A move
	// follows at once, and that gives the real answer.
	d->setAccepted(action != Qt::IgnoreAction || e->type() == QEvent::DragEnter);
}

int		XWin::StartDrag(const vector<XDragItem>& items, int allowed_ops)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	// Without a button that is down, the drag would go on until the next click
	if (!im->InCallback() || im->release_seen || im->fake_up) return gui_Drag_None;

	QMimeData * data = new QMimeData;
	for (const XDragItem& i : items)
		data->setData(QString::fromStdString(i.mime), QByteArray(i.data.data(), i.data.size()));
	QDrag * drag = new QDrag(im->content);		// deletes itself
	drag->setMimeData(data);
	Qt::DropActions ops;
	if (allowed_ops & gui_Drag_Move) ops |= Qt::MoveAction;
	if (allowed_ops & gui_Drag_Copy) ops |= Qt::CopyAction;
	Qt::DropAction result;
	{
		XWinQtLoop running;
		result = drag->exec(ops);
	}
	XQtKeyTracker::Get().Clear();				// Qt keeps the keys of the drag to itself
	im->LoseGrab();								// and the release
	switch(result) {
	case Qt::MoveAction:
	case Qt::TargetMoveAction:	return gui_Drag_Move;
	case Qt::CopyAction:		return gui_Drag_Copy;
	default:					return gui_Drag_None;
	}
}

void	XWinQtImpl::HelpTip(const QPoint& where, const QPoint& global)
{
	XWinQtKeep keep(this);
	if (XWin::IsBusy()) return;
	int b[4] = { 0, 0, 0, 0 };
	string msg;
	if (owner->CalcHelpTip(where.x(), where.y(), b, msg) && !msg.empty())
		QToolTip::showText(global, QString::fromStdString(msg), content, QRect(QPoint(b[0], b[1]), QPoint(b[2], b[3])), INT_MAX);
	else
		QToolTip::hideText();
}

//---------------------------------------------------------------------------------------------------------------------------------------
// XWIN
//---------------------------------------------------------------------------------------------------------------------------------------
//
// The menu functions that go by index (GetMenuBar, CreateMenu and so on) are in XWinTools.qt.cpp.

XWin::XWin(int default_dnd) : XWin(default_dnd, "", xwin_style_resizable | xwin_style_visible | xwin_style_fullscreen, 0, 0, 512, 384)
{
}

// The position is ignored, as on Windows: the system knows better where a new window should go.
XWin::XWin(int default_dnd, const char * inTitle, int inAttributes, int, int, int inWidth, int inHeight)
{
	mImpl = new XWinQtImpl(this, default_dnd, inTitle, inAttributes, inWidth, inHeight);
	SetTitle(inTitle);
	if (inAttributes & xwin_style_visible)
		mImpl->ShowWindow();
}

XWin::~XWin()
{
	if (mImpl) mImpl->Detach();			// null after XQt_Shutdown
}

void	XWin::SetTitle(const char * inTitle)
{
	// Qt shows the unsaved mark at [*], and [*] itself if it is doubled.
	mImpl->setWindowTitle(QString::fromUtf8(inTitle).replace("[*]", "[*][*]") + "[*]");
}

void	XWin::SetFilePath(const char * inFilePath, bool modified)
{
	if (inFilePath) mImpl->setWindowFilePath(QString::fromUtf8(inFilePath));
	mImpl->setWindowModified(modified);
}

// The Mac counts y from the top of the screen to the window's bottom edge, the others to its top edge. Scenery files
// store these numbers.
void	XWin::MoveTo(int inX, int inY)
{
#if APL
	// By the content, which ends at the same edge: the height of the title bar is not known before the window is shown.
	mImpl->setGeometry(inX, inY - mImpl->height(), mImpl->width(), mImpl->height());
	// QMenuBar has already made the system's window of a hidden one. Qt tells it the new geometry only in show(), and takes what the system
	// says of the old one until then for ours.
	if (!mImpl->isVisible() && mImpl->windowHandle())
		mImpl->windowHandle()->setGeometry(mImpl->geometry());
#else
	mImpl->move(inX, inY);
#if LIN
	// On X11 a window that was just shown has no frame yet. move() then places the content there, one title bar too high.
	if (mImpl->isVisible() && HasKnownPosition())
		mImpl->windowHandle()->setFramePosition(QPoint(inX, inY));
#endif
#endif
}

void	XWin::GetWindowLoc(int * outX, int * outY)
{
#if APL
	if (outX) *outX = mImpl->geometry().x();
	if (outY) *outY = mImpl->geometry().y() + mImpl->height();
#else
	if (outX) *outX = mImpl->x();
	if (outY) *outY = mImpl->y();
#endif
}

bool	XWin::HasKnownPosition(void) const
{
	return !QGuiApplication::platformName().startsWith("wayland");
}

void	XWin::LimitToScreen(int& x, int& y, int& width, int& height) const
{
	// A window learns its frame only once it is on the screen, so take that of the others.
	QMargins frame;
	for (XWinQtImpl * w : sWindows)
	{
		QRect in = w->geometry(), out = w->frameGeometry();
		frame = frame | QMargins(in.left() - out.left(), in.top() - out.top(), out.right() - in.right(), out.bottom() - in.bottom());
	}
	if (frame.isNull()) frame.setTop(mImpl->style()->pixelMetric(QStyle::PM_TitleBarHeight));
	frame.setTop(frame.top() + mImpl->BarHeight(width));

	QRect all;
	for (QScreen * s : QGuiApplication::screens())
		all |= s->availableGeometry();
	const QSize around(frame.left() + frame.right(), frame.top() + frame.bottom());
	if (!HasKnownPosition())
	{
		width = min(width, all.width() - around.width());
		height = min(height, all.height() - around.height());
		return;
	}
#if APL
	QRect want(QPoint(x, y - height) - QPoint(frame.left(), frame.top()), QSize(width, height) + around);		// see MoveTo
#else
	QRect want(QPoint(x, y), QSize(width, height) + around);
#endif
	int on = 0;
	QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
	for (QScreen * s : QGuiApplication::screens())
	{
		QRect part = s->availableGeometry() & want;
		if (part.width() < 100 || part.height() < 100) continue;
		++on;
		screen = s->availableGeometry();
	}
#if IBM		// The borders are invisible. A maximized window has them outside the screen.
	screen += QMargins(frame.left(), frame.bottom(), frame.right(), frame.bottom());
#endif
	QSize fits = want.size().boundedTo(screen.size());
	if (on > 1 || screen.contains(want)) return;
	x = max(screen.left(), min(want.left(), screen.left() + screen.width() - fits.width()));
	y = max(screen.top(), min(want.top(), screen.top() + screen.height() - fits.height()));
	width = fits.width() - around.width();
	height = fits.height() - around.height();
#if APL
	x += frame.left();
	y += frame.top() + height;
#endif
}

void	XWin::Resize(int inWidth, int inHeight)
{
	XWinQtImpl * im = mImpl;			// each step can end in a callback that deletes us
	XWinQtKeep keep(im);
	// On Wayland a visible window stays maximised, or goes back to its earlier size instead of ours. So hide it for a moment.
	bool reshow = im->isMaximized() && im->isVisible() && !HasKnownPosition();
	if (reshow) im->hide();
	if (im->isMaximized())
		im->setWindowState(im->windowState() & ~Qt::WindowMaximized);
	im->SetSize(inWidth, inHeight);
	if (reshow && im->owner) im->ShowWindow();
	im->size[0] = inWidth;				// a hidden window hears it from Qt only when it is shown
	im->size[1] = inHeight;
	if (im->HasMoreThanContent() || im->has_widget) im->PanelsChanged();		// they take some of it, and a widget may need more
	im->SendSize();						// callers place their panes right after this
}

void	XWin::Maximize(void)			{ mImpl->setWindowState(mImpl->windowState() | Qt::WindowMaximized); }
bool	XWin::IsFullScreen(void) const	{ return mImpl->isFullScreen(); }
// Not on the Mac: QCocoaWindow::setVisible zooms a window before it is on the screen, so it has its size by then, even if that is narrower than the screen.
// There the size of a full screen comes while the window is still maximized for Qt, so nobody may take that for the answer.
bool	XWin::WaitsForMaximize(void) const	{ return !APL && mImpl->isMaximized() && !mImpl->isFullScreen() && mImpl->width() < mImpl->screen()->availableGeometry().width() - 2; }
bool	XWin::HadInput(void) const		{ return mImpl->had_input; }
bool	XWin::IsMaximized(void) const	{ return mImpl->isMaximized() || mImpl->isFullScreen(); }

void	XWin::GetBounds(int * outX, int * outY)
{
	if (outX) *outX = mImpl->size[0];
	if (outY) *outY = mImpl->size[1];
}

#if APL
float	XWin::GetRetinaBounds(int fbuf[4])
{
	float scale = mImpl->devicePixelRatioF();
	fbuf[0] = fbuf[1] = 0;
	fbuf[2] = mImpl->size[0] * scale;
	fbuf[3] = mImpl->size[1] * scale;
	return scale;
}
#endif

void	XWin::GetDesktop(int bounds[4])
{
	QRect all;
	for (QScreen * s : QGuiApplication::screens())
		all |= s->geometry();
	bounds[0] = all.x();
	bounds[1] = all.y();
	bounds[2] = all.x() + all.width();
	bounds[3] = all.y() + all.height();
}

void	XWin::ForceRefresh(void)
{
	mImpl->content->update();			// later, from the event loop
}

void	XWin::UpdateNow(void)
{
	XWinQtImpl * im = mImpl;			// the events below may delete us
	XWinQtKeep keep(im);
	if (!im->isVisible() || im->isMinimized()) return;
	bool was_busy = IsBusy();
	// If XQt_Quit was called in here, our processEvents() took the wake-up of the main loop. (Not in a loop yet: nothing to wake.)
	struct StWake {
		bool on;
		~StWake() { if (on && QThread::currentThread()->loopLevel() > 0) QAbstractEventDispatcher::instance()->interrupt(); }
	} wake = { !was_busy };
	XWinQtBusy busy;

	// A new window can't be drawn before the system has put it on the screen. Don't wait forever for that.
	QElapsedTimer waited;
	waited.start();
	while (!im->exposed && waited.elapsed() < 1000)
	{
		QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		if (!im->owner) return;
		im->exposed = im->windowHandle()->isExposed();
		if (!im->exposed) QThread::msleep(5);
	}
	im->Begin();
	if (!im->owner) return;
	// Places a text that was just set. Each layout asks the one around it for more room only when it is done itself, so go on until none is
	// out of date. Limited, as a widget could ask for another size each time.
	bool more = im->has_widget;
	for (int pass = 0; more && pass < 20; ++pass)
	{
		more = false;
		for (QLayout * layout : im->content->findChildren<QLayout *>())
			more |= layout->activate();
	}
	if (!im->owner) return;
	// Draws nothing if the window isn't on the screen at the moment; the frame then comes later. Waiting for it
	// could stop the program for up to a second in every call.
	im->content->repaint();
	if (!was_busy)
		QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);		// sends the picture to the screen
}

void	XWin::SetTimerInterval(double seconds)
{
	if (seconds)	mImpl->timer.start(max(1, (int) (seconds * 1000.0)));
	else			mImpl->timer.stop();
}

void	XWin::GetMouseLoc(int * outX, int * outY)
{
	if (outX) *outX = mImpl->mouse[0];
	if (outY) *outY = mImpl->mouse[1];
}

void	XWin::SetVisible(bool visible)
{
	if (visible)	mImpl->ShowWindow();
	else			mImpl->hide();
}

bool	XWin::GetVisible(void) const	{ return mImpl->isVisible(); }
bool	XWin::GetActive(void) const		{ return mImpl->isActiveWindow(); }

bool	XWin::IsKeyDown(int vk)			{ return XQtKeyTracker::Get().IsDown(vk); }
int		XWin::LiveModifiers(void)		{ return XQt_LiveModifiers(); }

void	XWin::SetWidget(QWidget * widget)	{ mImpl->SetWidget(widget); }

void	XWin::SetCursorShape(int cursor)
{
	switch(cursor) {
	case gui_Cursor_Resize_H:	mImpl->content->setCursor(Qt::SizeHorCursor);	break;
	case gui_Cursor_Resize_V:	mImpl->content->setCursor(Qt::SizeVerCursor);	break;
	default:					mImpl->content->setCursor(Qt::ArrowCursor);		break;
	}
}

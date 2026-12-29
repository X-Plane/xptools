// The panels of an XWin: QDockWidgets round the content, their layout, and the size of the window with them.

#include "XWin.qt.h"
#include "XQtKeys.qt.h"
#include "GUI_Defs.h"
#include "AssertUtils.h"

#include <QAbstractEventDispatcher>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QImage>
#include <QKeyEvent>
#include <QLayout>
#include <QMenuBar>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPixmap>
#include <QPointer>
#include <QStyleHints>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>

// Tab for a window with panels, else as Qt's own. That one
// - also stops at a container with a focus proxy. Our panels have one, for clicks: their list. So Tab would go to the list at once, past the search field above it.
// - goes through the widgets of floating panels too, but the keyboard stays with the window that has it. So the next Tab would begin at the same widget again.
static bool	FocusNextIn(QWidget * window, bool next)
{
	const int policy = QGuiApplication::styleHints()->tabFocusBehavior() == Qt::TabFocusAllControls ? Qt::TabFocus : Qt::StrongFocus;		// as Qt
	QWidget * from = window->focusWidget() ? window->focusWidget() : window;
	for (QWidget * w = from; (w = next ? w->nextInFocusChain() : w->previousInFocusChain()) != from; )
		if (w->window() == window && (w->focusPolicy() & policy) == policy && !w->focusProxy() && w->isVisibleTo(window) && w->isEnabled())
		{
			w->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
			return true;
		}
	return false;
}

// On Wayland, Qt moves a panel with a drag, so a nested event loop runs inside one of these events. Elsewhere this does no harm.
class XWinQtDock : public QDockWidget {
public:
	XWinQtDock(XWinQtImpl * im) : QDockWidget(im), mImpl(im) { }
protected:
	bool	event(QEvent * e) override
	{
		if (e->type() != QEvent::MouseMove || !(static_cast<QMouseEvent *>(e)->buttons() & Qt::LeftButton))
			return QDockWidget::event(e);
		XWinQtKeep keep(mImpl);			// also keeps us, a child
		XWinQtLoop running;
		bool looped = false;
		auto wakes = QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, [&looped] { looped = true; });
		bool result = QDockWidget::event(e);
		QObject::disconnect(wakes);
		if (looped)											// a drag
		{
			XQtKeyTracker::Get().Clear();					// Qt keeps its keys to itself
			// Qt then grabs the mouse as if the drag only began, and the next click, wherever it is, would do no more than end that
			if (QGuiApplication::platformName().startsWith("wayland")) releaseMouse();
		}
		return result;
	}
	bool	focusNextPrevChild(bool next) override		{ return isWindow() ? FocusNextIn(this, next) : QDockWidget::focusNextPrevChild(next); }
private:
	XWinQtImpl *	mImpl;
};

bool	XWinQtImpl::focusNextPrevChild(bool next)
{
	return panels.empty() ? QMainWindow::focusNextPrevChild(next) : FocusNextIn(this, next);
}

XWinQtImpl *	XQt_WindowAround(QWidget * widget)
{
	for (; widget; widget = widget->parentWidget())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(widget)) return im;
	return nullptr;
}

int		XWinQtImpl::BarHeight(int width) const
{
	QMenuBar * bar = qobject_cast<QMenuBar *>(menuWidget());
	if (!bar) return 0;
	bar->ensurePolished();				// else a new one doesn't know its font yet
	return bar->heightForWidth(width);	// 0 on the Mac
}

void	XWinQtImpl::PanelsChanged(void)
{
	XWinQtKeep keep(this);
	for (const Panel& p : panels)
		PlaceButton(p);
	// Else Qt does it later, and for a hidden window only when it is shown
	layout()->invalidate();
	layout()->activate();
	size[0] = content->width();
	size[1] = content->height();
	if (ready) SendSize();
}

// Another tab is in front of it. Qt moves it out of sight then, and that is also how Qt itself knows it. (A floating one can really be there.)
static bool	IsCovered(const QDockWidget * dock)
{
	return !dock->isHidden() && !dock->isFloating() && dock->geometry().right() < 0;
}

// Qt leaves a covered panel visible and the focus where it was, so keys would go to what nobody can see, and Tab would walk in there. Here its
// widget is hidden, and the panel in front gets the focus. If a tab bar of Qt's had it that is no use any more, the content does.
// Never call this from visibilityChanged itself: Qt is in the middle of its layout there, and an editor that loses the focus saves.
void	XWinQtImpl::SettlePanels(bool restored)
{
	XWinQtKeep keep(this);
	if (!owner) return;
	for (const Panel& p : panels)
		if (!IsCovered(p.dock))
		{
			p.dock->widget()->setVisible(true);			// first, as only then it can take the focus
			p.dock->setFocusProxy(p.dock->widget());
		}

	QWidget * focus = focusWidget();
	QTabBar * bar = qobject_cast<QTabBar *>(focus);
	QWidget * next = !focus || (bar && bar->parentWidget() == this && (restored || bar->count() < 2)) ? content : nullptr;
	for (const Panel& p : panels)
		if (IsCovered(p.dock) && p.dock->isAncestorOf(focus))
		{
			next = content;
			for (QDockWidget * dock : tabifiedDockWidgets(p.dock))
				if (!dock->isHidden() && !IsCovered(dock)) next = dock;
		}
	if (next) next->setFocus();
	if (!owner) return;

	for (const Panel& p : panels)
		if (IsCovered(p.dock))
		{
			p.dock->widget()->setVisible(false);
			p.dock->setFocusProxy(nullptr);				// it stays visible for Qt, so Tab would go through it to a list or field in there
		}
}

void	XWin::AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, double share, const char * behind)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// the windows become active and inactive in here, and the XWin hears that
	QDockWidget * front = nullptr;
	for (const XWinQtImpl::Panel& p : im->panels)
		if (behind && p.dock->objectName() == QString::fromUtf8(behind)) front = p.dock;
	DebugAssert(!behind || front);
	const Qt::DockWidgetArea area = front ? im->dockWidgetArea(front) : side == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
	QDockWidget * dock = new XWinQtDock(im);
	dock->setObjectName(QString::fromUtf8(id));		// the layout knows it by this
	dock->setWindowTitle(QString::fromUtf8(title));
	dock->setWidget(widget);
	// A click on what takes no focus itself, the title too, gives it to the panel. So it also ends an edit in WED's own panes.
	dock->setFocusPolicy(Qt::ClickFocus);
	dock->setFocusProxy(widget);
	QSizePolicy policy = widget->sizePolicy();
	policy.setRetainSizeWhenHidden(true);			// SettlePanels hides it, and the panel must not change its size with that
	widget->setSizePolicy(policy);
	// Docked, it can get less than its least size if there is no more, see SetMinContentSize. Else it would lie on the next panel, or end outside of the window.
	auto constrain = [dock](bool floating)
	{
		dock->layout()->setSizeConstraint(floating ? QLayout::SetMinimumSize : QLayout::SetNoConstraint);
		if (!floating) dock->setMinimumSize(0, 0);		// that was set for it
	};
	QObject::connect(dock, &QDockWidget::topLevelChanged, dock, constrain);
	constrain(false);
	im->addDockWidget(area, dock);
	dock->show();						// now, as a hidden one gets no room
	if (front)
	{
		im->tabifyDockWidget(front, dock);
		front->raise();
	}
	if (im->panels.empty())
		QObject::connect(im, &QMainWindow::tabifiedDockWidgetActivated, im, [im] { im->SettlePanels(); });		// now, before the next key
	// For what comes without a LayoutRequest to the window, see event()
	QObject::connect(dock, &QDockWidget::visibilityChanged, im, [im] { im->SettlePanels(); }, Qt::QueuedConnection);
	im->panels.push_back({ dock, im->AddPanelButton(dock), width ? width : dock->sizeHint().width(), share, front != nullptr });
	im->SizePanels();
	im->PanelsChanged();
	im->first_layout = im->saveState(XWinQtImpl::layout_version);
}

void	XWin::SetMinContentSize(int width, int height)
{
	mImpl->content->setMinimumSize(width, height);
	mImpl->setMinimumHeight(height + mImpl->BarHeight(mImpl->width()));		// else Qt takes that of all panels together, and makes the window higher
}

void	XWinQtImpl::SizePanels(void)
{
	for (Qt::DockWidgetArea area : { Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea })
	{
		QList<QDockWidget *> docks;
		QList<int> heights;
		int width = 0, others = 0;
		double rest = 1;
		for (const Panel& p : panels)
			if (!p.behind && dockWidgetArea(p.dock) == area)
			{
				docks << p.dock;
				width = max(width, p.width);
				rest -= p.share;
				others += !p.share;
			}
		for (const Panel& p : panels)
			if (docks.contains(p.dock)) heights << max(1, int((p.share ? p.share : rest / others) * content->height()));
		resizeDocks(docks, QList<int>(docks.size(), width), Qt::Horizontal);
		resizeDocks(docks, heights, Qt::Vertical);
	}
}

void	XWinQtImpl::ShowAsAtFirst(void)
{
	restoreState(first_layout, layout_version);
	SizePanels();
}

void	XWin::LeaveRoomForContent(int side, int least)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	struct Side { QList<QDockWidget *> docks; QRect all; int first = 0; } sides[2];
	for (const XWinQtImpl::Panel& p : im->panels)
		if (!p.dock->isHidden() && !p.dock->isFloating() && !IsCovered(p.dock))
			for (int s : { xwin_panel_left, xwin_panel_right })
				if (im->dockWidgetArea(p.dock) == (s == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea))
				{
					Side& to = sides[s != side];
					to.docks << p.dock;
					to.all |= p.dock->geometry();
					to.first = max(to.first, p.width);
				}
	const int width = sides[0].all.width(), other = sides[1].all.width();
	int both = width + im->content->width();
	if (width * 2 <= both) return;
	int gives = max(0, min(2 * least - both, other - sides[1].first));
	if (both + gives < 2 * least) gives = 0;				// not enough even so
	both += gives;
	const int gets[2] = { least * 2 <= both ? max(least, both * 2 / 5) : both * 2 / 5, other - gives };
	QList<QDockWidget *> docks;
	QList<int> widths;
	for (int s = 0; s < 2; ++s)
		for (QDockWidget * dock : sides[s].docks)
		{
			docks << dock;
			widths << dock->width() * gets[s] / sides[s].all.width();		// they can also be beside each other
		}
	im->resizeDocks(docks, widths, Qt::Horizontal);
	im->PanelsChanged();
}

void	XWin::ShowAllPanels(void)
{
	XWinQtImpl * im = mImpl;			// an editor that loses the focus saves, and this XWin may be gone then
	XWinQtKeep keep(im);
	im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
}

string	XWin::GetPanelLayout(void) const
{
	return mImpl->saveState(XWinQtImpl::layout_version).toBase64().toStdString();
}

bool	XWin::SetPanelLayout(const string& layout)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (!im->restoreState(QByteArray::fromBase64(QByteArray::fromStdString(layout), QByteArray::AbortOnBase64DecodingErrors), XWinQtImpl::layout_version)) return false;
	// Qt also takes data that ends too early, if that is between two of its parts. It then forgets the panels or strips.
	bool complete = true;
	for (const XWinQtImpl::Panel& p : im->panels)	complete &= im->dockWidgetArea(p.dock) != Qt::NoDockWidgetArea;
	for (QToolBar * strip : im->strips)				complete &= !strip || im->toolBarArea(strip) != Qt::NoToolBarArea;
	if (!complete) im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
	return complete;
}

void	XWin::GetClientSize(int * w, int * h)
{
	int width = mImpl->size[0], height = mImpl->size[1];
	if (!mImpl->panels.empty())
	{
		width = mImpl->width();
		height = mImpl->height() - mImpl->BarHeight(width);
	}
	if (w) *w = width;
	if (h) *h = height;
}

//---------------------------------------------------------------------------------------------------------------------------------------
// AUTOMATION
//---------------------------------------------------------------------------------------------------------------------------------------

void	XWin::GetContentRect(int bounds[4], int& w, int& h)
{
	const QRect r = mImpl->content->geometry();
	bounds[0] = r.x();
	bounds[1] = r.y();
	bounds[2] = r.x() + r.width();
	bounds[3] = r.y() + r.height();
	w = mImpl->width();
	h = mImpl->height();
}

void	XWin::GrabWindow(int& w, int& h, vector<unsigned char>& rgba)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// this calls GLDraw
	const QImage image = im->grab().toImage()
		.scaled(im->width(), im->height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
		.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);
	XQt_MakeSharedCurrent();			// frameSwapped doesn't come here
	w = image.width();
	h = image.height();
	rgba.assign(image.constBits(), image.constBits() + image.sizeInBytes());
}

static Qt::KeyboardModifiers	QtModifiers(int flags)
{
	Qt::KeyboardModifiers modifiers;
	modifiers.setFlag(Qt::ShiftModifier,	flags & gui_ShiftFlag);
	modifiers.setFlag(Qt::ControlModifier,	flags & gui_ControlFlag);
	modifiers.setFlag(Qt::AltModifier,		flags & gui_OptionAltFlag);
	return modifiers;
}

// A popup gets the mouse and the keys from then on, and that of a menu can run an event loop inside the click. A new kind of widget that opens a popup or drags has to be added here.
static bool	OpensPopup(const QWidget * widget)
{
	for (const QWidget * w = widget; w; w = w->parentWidget())
	{
		if (qobject_cast<const QComboBox *>(w) || qobject_cast<const QMenuBar *>(w)) return true;
		const QToolButton * button = qobject_cast<const QToolButton *>(w);
		if (!button) continue;
		const QAction * action = button->defaultAction();
		if (button->menu() || (action && action->menu()) || button->actions().size() > (action ? 1 : 0)) return true;	// Qt makes a menu of the other actions
	}
	return false;
}

// Qt's window gets the events, as from the system. So Qt finds the widget, moves the focus and keeps track of the button by itself.
bool	XWin::MousePanel(const vector<pair<int, int> >& points, int button, int flags)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (points.empty() || !im->windowHandle() || QApplication::activePopupWidget() || QApplication::activeModalWidget()) return false;
	QWidget * first = im->childAt(points[0].first, points[0].second);
	// Elsewhere a drag can start a drag and drop, and the right button opens a menu. Both can run an event loop in here.
	if ((points.size() > 1 || button) && (first == im->content || !qobject_cast<QOpenGLWidget *>(first))) return false;
	if (OpensPopup(first)) return false;

	const Qt::KeyboardModifiers modifiers = QtModifiers(flags);
	const Qt::MouseButton pressed = button ? Qt::RightButton : Qt::LeftButton;
	auto send = [&](QEvent::Type type, const pair<int, int>& p, Qt::MouseButtons down)
	{
		if (!im->windowHandle()) return;			// an event before this one can have closed the window
		const QPoint where(p.first, p.second);
		QMouseEvent e(type, where, im->mapToGlobal(where), type == QEvent::MouseMove ? Qt::NoButton : pressed, down, modifiers);
		QCoreApplication::sendEvent(im->windowHandle(), &e);
	};
	// A real mouse gets there first. Without that, Qt sends the menu event of a right press to the widget where the last click was.
	send(QEvent::MouseMove, points.front(), Qt::NoButton);
	send(QEvent::MouseButtonPress, points.front(), pressed);
	for (size_t n = 1; n < points.size(); ++n)
		send(QEvent::MouseMove, points[n], pressed);
	send(QEvent::MouseButtonRelease, points.back(), Qt::NoButton);
	return true;
}

// Qt's application looks for a shortcut first with such an event, and then sends the key on to the parents of the widget, as for a real one.
int		XWin::KeyPanel(uint32_t key, int vk, int flags)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	QPointer<QWidget> target(im->focusWidget());
	if (!target || target == im->content) return xwin_key_no_panel;
	const bool types = key >= ' ' && key != GUI_KEY_DELETE;
	if (QApplication::activePopupWidget() || QApplication::activeModalWidget() || OpensPopup(target)) return xwin_key_refused;
	if (types && flags & gui_OptionAltFlag) return xwin_key_refused;		// opens a menu of the menu bar. With Control it is AltGr, and types a character that nobody asked for
	// Qt runs the shortcut of the window that is active, or that a floating panel belongs to which is active (qshortcut_widgets.cpp)
	const QWidget * active = QApplication::activeWindow();
	if (active && active->windowType() == Qt::Tool && active->parentWidget()) active = active->parentWidget()->window();
	if (flags & gui_ControlFlag && active != im) return xwin_key_refused;

	static const struct { int vk; Qt::Key key; } keys[] = {
		{ GUI_VK_RETURN,	Qt::Key_Return },	{ GUI_VK_ESCAPE,	Qt::Key_Escape },	{ GUI_VK_TAB,	Qt::Key_Tab },
		{ GUI_VK_BACK,		Qt::Key_Backspace },{ GUI_VK_DELETE,	Qt::Key_Delete },	{ GUI_VK_F2,	Qt::Key_F2 },
		{ GUI_VK_LEFT,		Qt::Key_Left },		{ GUI_VK_RIGHT,		Qt::Key_Right },	{ GUI_VK_UP,	Qt::Key_Up },
		{ GUI_VK_DOWN,		Qt::Key_Down },		{ GUI_VK_HOME,		Qt::Key_Home },		{ GUI_VK_END,	Qt::Key_End },
		{ GUI_VK_PRIOR,		Qt::Key_PageUp },	{ GUI_VK_NEXT,		Qt::Key_PageDown },
	};
	QString text;
	int code = 0;
	if (types)
	{
		const char32_t c = key;
		text = QString::fromUcs4(&c, 1);
		code = text.toUpper().at(0).unicode();			// so Qt names them
	}
	else
		for (const auto& k : keys)
			if (k.vk == vk) code = k.key;
	if (code == Qt::Key_Tab && flags & gui_ShiftFlag) code = Qt::Key_Backtab;
	if (!code) return xwin_key_unused;

	QKeyEvent down(QEvent::KeyPress, code, QtModifiers(flags), text);
	QCoreApplication::sendEvent(target, &down);
	if (target)
	{
		QKeyEvent up(QEvent::KeyRelease, code, QtModifiers(flags), text);
		QCoreApplication::sendEvent(target, &up);
	}
	else
		XQtKeyTracker::Get().Clear();
	return down.isAccepted() ? xwin_key_used : xwin_key_unused;
}

void	XWin::FocusContent(void)
{
	XWinQtKeep keep(mImpl);				// GUI_QtFocus hears it
	mImpl->content->setFocus(Qt::MouseFocusReason);
}

// What an XWin has round its content: panels, which are QDockWidgets, tools and a bar. Their layout, and the size of the window with them.

#include "XWin.qt.h"
#include "XQtKeys.qt.h"
#include "GUI_Defs.h"
#include "AssertUtils.h"

#include <QAbstractEventDispatcher>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDataStream>
#include <QDockWidget>
#include <QGridLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLayout>
#include <QLineEdit>
#include <QMenuBar>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPixmap>
#include <QPointer>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>
#include <algorithm>
#include <utility>
#if APL
#include <CoreGraphics/CoreGraphics.h>
#endif

// On Wayland, Qt moves a panel with a drag, so a nested event loop runs inside one of these events. Elsewhere this does no harm.
class XWinQtDock : public QDockWidget {
public:
	XWinQtDock(XWinQtImpl * im) : QDockWidget(im), mImpl(im) { }

	QPointer<QWidget>	takes_focus;		// when we get it. Not a focus proxy of Qt: Tab would stop there too, and miss what is before this one
protected:
	bool	event(QEvent * e) override
	{
		// A floating panel that is active for the first time. Qt would choose the first widget for Tab.
		if (e->type() == QEvent::WindowActivate && QApplication::activeWindow() == this && !focusWidget() && takes_focus) takes_focus->setFocus(Qt::ActiveWindowFocusReason);
		if (e->type() == QEvent::NonClientAreaMouseButtonPress) mTitleHeld = true;
		if (e->type() != QEvent::MouseMove || !(static_cast<QMouseEvent *>(e)->buttons() & Qt::LeftButton))
		{
			if (!e->isInputEvent()) return QDockWidget::event(e);
			XWinQtKeep keep(mImpl);
			return QDockWidget::event(e);
		}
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
#if APL
	// The Mac holds a window back at the edges of the screen, so the button can go up beside the title that it went down on. Qt doesn't tell us then, and
	// the drag would never end (6.12.1, QNSWindow's sendEvent).
	bool	nativeEvent(const QByteArray& type, void * message, qintptr * result) override
	{
		if (mTitleHeld && !CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft))
		{
			mTitleHeld = false;
			QMetaObject::invokeMethod(this, [this]
			{
				QMouseEvent up(QEvent::NonClientAreaMouseButtonRelease, QPointF(), QCursor::pos(), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
				QCoreApplication::sendEvent(this, &up);
			}, Qt::QueuedConnection);
		}
		return QDockWidget::nativeEvent(type, message, result);
	}
#endif
	void	focusInEvent(QFocusEvent * e) override		{ if (takes_focus) takes_focus->setFocus(e->reason()); }
	// Escape goes back to the content. It comes here only if no widget in the panel has a use for it, so an open editor, list or popup has it first.
	void	keyPressEvent(QKeyEvent * e) override
	{
		if (!e->matches(QKeySequence::Cancel))
		{
			QDockWidget::keyPressEvent(e);
			return;
		}
		if (e->isAutoRepeat() || !mImpl->owner) return;		// a held one has closed an editor, say
		if (QGuiApplication::mouseButtons() != Qt::NoButton) return;		// a drag would end as if the button was up
		QLineEdit * field = qobject_cast<QLineEdit *>(focusWidget());
		if (field && field->isClearButtonEnabled() && !field->text().isEmpty())		// a search
		{
			field->clear();
			return;
		}
		const bool floats = isFloating();
		mImpl->owner->FocusContent();
		if (floats) mImpl->activateWindow();				// Qt then gives the keyboard to what has the focus in there
	}
private:
	XWinQtImpl *	mImpl;
	bool			mTitleHeld = false;		// that of the system, of a floating one
};

void	XQt_SetPanelFocus(QWidget * panel, QWidget * takes)
{
	if (XWinQtDock * dock = dynamic_cast<XWinQtDock *>(panel->parentWidget())) dock->takes_focus = takes;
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
	if (centralWidget() != content) centralWidget()->layout()->setGeometry(centralWidget()->rect());
	size[0] = content->width();
	size[1] = content->height();
	if (ready) SendSize();
}

bool	XWinQtImpl::HasMoreThanContent(void) const
{
	return !panels.empty() || top_bar || centralWidget() != content;
}

void	XWinQtImpl::SetLeastHeight(void)
{
	const int least = content->minimumHeight();
	centralWidget()->setMinimumHeight(least);			// else what is beside the content could ask for more, and lie on what is below it
	setMinimumHeight(least + BarHeight(width()) + (top_bar ? top_bar->sizeHint().height() : 0));		// else Qt takes that of all panels together, and makes the window higher
}

void	XWin::AddContentTools(QWidget * left, QWidget * corner)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	DebugAssert(im->centralWidget() == im->content);
	const bool had_focus = im->focusWidget() == im->content;
	QWidget * box = new QWidget;
	QGridLayout * grid = new QGridLayout(box);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(0);
	grid->setColumnStretch(1, 1);
	im->takeCentralWidget();							// else setCentralWidget deletes it
	grid->addWidget(im->content, 0, 1);
	if (left)
	{
		QSizePolicy policy = left->sizePolicy();
		policy.setHorizontalPolicy(QSizePolicy::Fixed);	// else a wide panel leaves it only its least width, and that isn't what it wants
		left->setSizePolicy(policy);
		grid->addWidget(left, 0, 0);
	}
	if (corner)
	{
		grid->addWidget(corner, 0, 1, Qt::AlignTop | Qt::AlignRight);
		corner->raise();
	}
	im->setCentralWidget(box);
	box->show();										// now, as a hidden one gets no room
	if (had_focus) im->content->setFocus();
	if (im->content->minimumHeight()) im->SetLeastHeight();
	im->PanelsChanged();
}

void	XWin::AddTopBar(const char * id, QToolBar * bar)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	DebugAssert(!im->top_bar && im->panels.empty());	// first_layout has to name it
	im->AddFixedBar(id, Qt::TopToolBarArea, im->top_bar = bar);
	bar->show();
	if (im->content->minimumHeight()) im->SetLeastHeight();
	im->PanelsChanged();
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
	if (restored) moved = nullptr;			// all has the size that was stored
	if (!owner) return;
	for (const Panel& p : panels)
		if (!IsCovered(p.dock)) p.dock->widget()->setVisible(true);		// first, as only then it can take the focus

	QWidget * focus = focusWidget();
	QTabBar * bar = qobject_cast<QTabBar *>(focus);
	QWidget * next = !focus || (bar && bar->parentWidget() == this && (restored || bar->count() < 2)) ? content : nullptr;
	for (const Panel& p : panels)
		if (IsCovered(p.dock) && p.dock->isAncestorOf(focus))
		{
			next = content;
			for (QDockWidget * dock : tabifiedDockWidgets(p.dock))
				if (!dock->isHidden() && !IsCovered(dock)) next = static_cast<XWinQtDock *>(dock)->takes_focus;
		}
	if (next) next->setFocus();
	if (!owner) return;

	for (const Panel& p : panels)
		if (IsCovered(p.dock)) p.dock->widget()->setVisible(false);
}

// During a drag Qt's layout has the panel twice, and deletes it twice if the window goes or gets another layout. QDockWidget ends a drag when it is told to close.
void	XWinQtImpl::EndPanelDrags(void)
{
	for (const Panel& p : panels)
		if (p.dock->isFloating())
		{
			QCloseEvent e;
			QCoreApplication::sendEvent(p.dock, &e);
		}
}

// The user has docked a panel. Beside another one Qt gives it half of that one's width. If the properties then have less than they want, they get that,
// the other one what both have now, about its own width before, and the map pays.
void	XWinQtImpl::SettleMove(void)
{
	QDockWidget * const dock = std::exchange(moved, nullptr);
	if (!owner || !dock) return;
	dock->raise();										// docked by its title or button, Qt has it behind the tab that is in front
	if (!tabifiedDockWidgets(dock).isEmpty()) return;
	const QRect at = dock->geometry();
	QList<QDockWidget *> docks;
	QList<int> widths;
	bool narrow = false;
	for (const Panel& p : panels)
	{
		const QRect r = p.dock->geometry();
		if (!IsAtSide(p) || dockWidgetArea(p.dock) != dockWidgetArea(dock) || p.dock->isHidden() || p.dock->isFloating() || IsCovered(p.dock)) continue;
		const bool beside = r.top() <= at.bottom() && at.top() <= r.bottom() && (r.left() > at.right() || at.left() > r.right());
		if (p.dock != dock && !beside) continue;
		const int wants = p.keeps_width ? p.width : 0;
		narrow |= r.width() < wants;
		docks << p.dock;
		widths << max((r | at).width(), wants);
	}
	if (narrow && docks.size() > 1) resizeDocks(docks, widths, Qt::Horizontal);
}

void	XWin::AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, double share, const char * behind, bool keeps_width)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// the windows become active and inactive in here, and the XWin hears that
	QDockWidget * front = nullptr;
	for (const XWinQtImpl::Panel& p : im->panels)
		if (behind && p.dock->objectName() == QString::fromUtf8(behind)) front = p.dock;
	DebugAssert(!behind || front);
	const Qt::DockWidgetArea area = front ? im->dockWidgetArea(front) : side == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
	XWinQtDock * dock = new XWinQtDock(im);
	dock->setObjectName(QString::fromUtf8(id));		// the layout knows it by this
	dock->setWindowTitle(QString::fromUtf8(title));
	dock->setWidget(widget);
	// A click on what takes no focus itself, the title too, gives it to the panel. Then the arrows work in its list (test: titleGivesFocusToTheList).
	dock->setFocusPolicy(Qt::ClickFocus);
	dock->takes_focus = widget;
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
	QObject::connect(dock, &QDockWidget::topLevelChanged, im, [im, dock](bool floating)
	{
		im->moved = floating ? nullptr : dock;
		QMetaObject::invokeMethod(im, [im] { im->SettleMove(); }, Qt::QueuedConnection);		// Qt isn't done with it yet
	});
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
	im->panels.push_back({ dock, im->AddPanelButton(dock), width ? width : dock->sizeHint().width(), share, front != nullptr, keeps_width });
	im->SizePanels();
	im->first_layout = im->saveState(XWinQtImpl::layout_version);		// before a small window makes them narrower
	im->PanelsChanged();
}

void	XWin::SetMinContentSize(int width, int height)
{
	mImpl->content->setMinimumSize(width, height);
	mImpl->SetLeastHeight();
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

// If a hidden window is to be maximized and is too small for its layout, Qt keeps a copy for when it is larger. restoreState deletes what the copy points to,
// and so does a drag of a panel on the Mac, so Qt would crash with it later. This is the only public call that has Qt forget the copy. A panel without a place
// changes nothing else, but it must be gone right after this: Qt makes it a child, and shows it from the event loop if the window is visible.
void	XWinQtImpl::ForgetLayoutCopy(void)
{
	layout_copy = false;
	QDockWidget none;
	splitDockWidget(&none, &none, Qt::Horizontal);
}

bool	XWinQtImpl::RestoreLayout(const QByteArray& layout)
{
	EndPanelDrags();
	ForgetLayoutCopy();
	layout_copy = !isVisible();
	return restoreState(layout, layout_version);
}

void	XWinQtImpl::ShowAsAtFirst(void)
{
	RestoreLayout(first_layout);
	SizePanels();
}

void	XWin::ShowAllPanels(void)
{
	XWinQtImpl * im = mImpl;			// an editor that loses the focus saves, and this XWin may be gone then
	XWinQtKeep keep(im);
	im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
}

// Qt's state, and what it doesn't know: "|id" for each panel at the top or bottom that has its button at the right
string	XWin::GetPanelLayout(void) const
{
	string layout = mImpl->saveState(XWinQtImpl::layout_version).toBase64().toStdString();
	for (const XWinQtImpl::Panel& p : mImpl->panels)
		if (!mImpl->IsAtSide(p) && mImpl->strips[1]->actions().contains(p.button)) layout += "|" + p.dock->objectName().toStdString();
	return layout;
}

// Not the layout to store: in that there is also the least size of each panel, and it grows with what is in there
QByteArray	XWinQtImpl::PanelPlaces(void) const
{
	QByteArray all;
	QDataStream to(&all, QIODevice::WriteOnly);
	for (const Panel& p : panels)
		to << int(dockWidgetArea(p.dock)) << p.dock->isHidden() << p.dock->isFloating() << p.dock->geometry() << (!IsAtSide(p) && strips[1]->actions().contains(p.button));
	for (const QTabBar * bar : findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))		// the user can also change the order of the tabs
		for (int n = 0; !bar->isHidden() && n < bar->count(); ++n) to << bar->tabText(n);
	return all;
}

bool	XWin::HasUserLayout(void) const
{
	return !mImpl->shown_places.isEmpty() && mImpl->PanelPlaces() != mImpl->shown_places;
}

bool	XWin::SetPanelLayout(const string& layout)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	const QStringList parts = QString::fromStdString(layout).split('|');
	if (!im->RestoreLayout(QByteArray::fromBase64(parts[0].toLatin1(), QByteArray::AbortOnBase64DecodingErrors))) return false;
	for (const XWinQtImpl::Panel& p : im->panels)
		if (!im->IsAtSide(p)) im->PutButton(p, parts.indexOf(p.dock->objectName(), 1) > 0);
	// Qt also takes data that ends too early, if that is between two of its parts. It then forgets the panels or bars.
	bool complete = true;
	for (const XWinQtImpl::Panel& p : im->panels)	complete &= im->dockWidgetArea(p.dock) != Qt::NoDockWidgetArea;
	for (QToolBar * strip : im->strips)				complete &= !strip || im->toolBarArea(strip) != Qt::NoToolBarArea;
	if (im->top_bar)								complete &= im->toolBarArea(im->top_bar) == Qt::TopToolBarArea;
	if (!complete) im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
	return complete;
}

void	XWin::GetClientSize(int * w, int * h)
{
	int width = mImpl->size[0], height = mImpl->size[1];
	if (mImpl->HasMoreThanContent())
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
	const QRect r(mImpl->content->mapTo(mImpl, QPoint(0, 0)), mImpl->content->size());
	bounds[0] = r.x();
	bounds[1] = r.y();
	bounds[2] = r.x() + r.width();
	bounds[3] = r.y() + r.height();
	w = mImpl->width();
	h = mImpl->height();
}

bool	XWin::IsContentAt(int x, int y)
{
	return mImpl->childAt(x, y) == mImpl->content;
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

static bool	sSynthetic = false;

bool	XWin::IsSynthetic(void)
{
	return sSynthetic;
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
	QScopedValueRollback<bool> now(sSynthetic, true);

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
	// In a window that isn't active, a panel hears only later that it has got the focus
	if (XWinQtDock * dock = dynamic_cast<XWinQtDock *>(im->focusWidget()))
		if (dock->takes_focus) dock->takes_focus->setFocus(Qt::MouseFocusReason);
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

	QScopedValueRollback<bool> now(sSynthetic, true);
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

bool	XWin::LeaveContent(int vk, int flags)
{
	return mImpl->LeaveContent(vk, flags);
}

void	XWin::FocusContent(void)
{
	XWinQtKeep keep(mImpl);				// GUI_QtFocus hears it
	mImpl->content->setFocus(Qt::MouseFocusReason);
}
